#!/usr/bin/env python3
"""
Automated Match & Elo Evaluation Tool for ChessBot.
Runs tournament matches between ChessBot and external baselines (like Stockfish),
using paired opening books and calculating Win/Loss/Draw and Elo ratings.

Usage:
  # Play 10 games against Stockfish calibrated to 1500 Elo:
  python3 tools/self_play.py --engine2 stockfish --stockfish-elo 1500 --games 10 --time 250

  # Play against Stockfish calibrated to 1700 Elo:
  python3 tools/self_play.py --engine2 stockfish --stockfish-elo 1700 --games 10 --time 250
"""

import os
import sys
import math
import time
import shutil
import argparse
import subprocess

STANDARD_OPENINGS = [
    "",                             # Standard startpos
    "e2e4 e7e5",                    # Open Game
    "e2e4 c7c5",                    # Sicilian Defense
    "e2e4 e7e6",                    # French Defense
    "e2e4 c7c6",                    # Caro-Kann Defense
    "d2d4 d7d5",                    # Queen's Pawn / Queen's Gambit
    "d2d4 g8f6",                    # Indian Defenses
    "c2c4 e7e5",                    # English Opening
    "g1f3 d7d5",                    # Reti Opening
    "e2e4 e7e5 g1f3 b8c6 f1c4",    # Italian Game
    "e2e4 e7e5 g1f3 b8c6 f1b5",    # Ruy Lopez
    "d2d4 d7d5 c2c4 c7c6",          # Slav Defense
    "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4",# Open Sicilian
    "d2d4 g8f6 c2c4 g7g6",          # King's Indian Defense
]


class EngineProcess:
    def __init__(self, path: str, name: str = "Engine", elo_limit: int = 0, hash_mb: int = 64, book_path: str = ""):
        self.path = path
        self.name = name
        self.elo_limit = elo_limit
        self.hash_mb = hash_mb
        self.book_path = book_path
        self.proc = None
        self.last_depth = 0
        self._start()

    def _start(self):
        self.proc = subprocess.Popen(
            [self.path],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            bufsize=1
        )
        self.send("uci")
        while True:
            raw = self.proc.stdout.readline()
            if not raw:
                raise RuntimeError(f"Engine {self.name} ({self.path}) terminated during UCI handshake")
            if raw.strip() == "uciok":
                break

        # Set hash table size if supported
        if self.hash_mb > 0:
            self.send(f"setoption name Hash value {self.hash_mb}")

        # Set Polyglot opening book if supported and file exists
        if self.book_path and os.path.isfile(self.book_path):
            self.send(f"setoption name BookPath value {os.path.abspath(self.book_path)}")

        # Configure Stockfish Elo limiting if requested
        if self.elo_limit > 0 and "stockfish" in self.path.lower():
            self.send("setoption name UCI_LimitStrength value true")
            self.send(f"setoption name UCI_Elo value {self.elo_limit}")

        self.sync_ready()

    def is_alive(self) -> bool:
        return self.proc is not None and self.proc.poll() is None

    def restart(self):
        self.stop()
        self._start()

    def send(self, cmd: str):
        if not self.is_alive():
            self._start()
        try:
            self.proc.stdin.write(cmd + "\n")
            self.proc.stdin.flush()
        except (BrokenPipeError, OSError):
            self._start()
            self.proc.stdin.write(cmd + "\n")
            self.proc.stdin.flush()

    def sync_ready(self):
        self.send("isready")
        while True:
            raw = self.proc.stdout.readline()
            if not raw:
                break
            if raw.strip() == "readyok":
                break

    def get_move(self, moves_str: str, time_ms: int = 0, depth: int = 0,
                 wtime: int = 0, btime: int = 0, winc: int = 0, binc: int = 0) -> str:
        if not self.is_alive():
            self._start()
        if moves_str:
            self.send(f"position startpos moves {moves_str}")
        else:
            self.send("position startpos")

        if wtime > 0 or btime > 0:
            self.send(f"go wtime {max(1, wtime)} btime {max(1, btime)} winc {winc} binc {binc}")
        elif depth > 0:
            self.send(f"go depth {depth}")
        elif time_ms > 0:
            self.send(f"go movetime {time_ms}")
        else:
            self.send("go movetime 250")

        bestmove = ""
        self.last_depth = 0
        self.last_score_cp = None
        while True:
            raw = self.proc.stdout.readline()
            if not raw:
                break
            line = raw.strip()
            if line.startswith("info "):
                tokens = line.split()
                if "depth" in tokens:
                    try:
                        d_idx = tokens.index("depth")
                        self.last_depth = int(tokens[d_idx + 1])
                    except (ValueError, IndexError):
                        pass
                if "score" in tokens:
                    try:
                        s_idx = tokens.index("score")
                        if tokens[s_idx + 1] == "cp":
                            self.last_score_cp = int(tokens[s_idx + 2])
                        elif tokens[s_idx + 1] == "mate":
                            m = int(tokens[s_idx + 2])
                            self.last_score_cp = 10000 if m > 0 else -10000
                    except (ValueError, IndexError):
                        pass
            elif line.startswith("bestmove "):
                tokens = line.split()
                if len(tokens) >= 2:
                    bestmove = tokens[1]
                break
        return bestmove

    def stop(self):
        try:
            if self.is_alive():
                self.proc.stdin.write("quit\n")
                self.proc.stdin.flush()
                self.proc.wait(timeout=0.5)
        except Exception:
            pass
        finally:
            try:
                if self.proc and self.proc.poll() is None:
                    self.proc.kill()
            except Exception:
                pass


def calculate_elo_diff(score_pct: float) -> str:
    """Calculates Elo difference using the standard logistic Elo formula."""
    if score_pct >= 0.999:
        return "+800 (Dominant)"
    elif score_pct <= 0.001:
        return "-800"
    diff = -400.0 * math.log10((1.0 / score_pct) - 1.0)
    sign = "+" if diff > 0 else ""
    return f"{sign}{diff:.1f}"


def play_game(engine_w: EngineProcess, engine_b: EngineProcess, time_ms: int = 0,
              depth: int = 0, initial_moves_str: str = "", max_plies: int = 150,
              base_ms: int = 0, inc_ms: int = 0, verbose: bool = True):
    moves = initial_moves_str.split() if initial_moves_str else []
    if not engine_w.is_alive():
        engine_w.restart()
    if not engine_b.is_alive():
        engine_b.restart()

    engine_w.send("ucinewgame")
    engine_w.sync_ready()
    engine_b.send("ucinewgame")
    engine_b.sync_ready()

    wtime = base_ms
    btime = base_ms

    for ply in range(len(moves), max_plies):
        moves_str = " ".join(moves)
        is_white = (ply % 2 == 0)
        current_engine = engine_w if is_white else engine_b

        t0 = time.time()
        move = current_engine.get_move(moves_str, time_ms=time_ms, depth=depth,
                                       wtime=wtime, btime=btime, winc=inc_ms, binc=inc_ms)
        elapsed_ms = int((time.time() - t0) * 1000)

        if base_ms > 0:
            if is_white:
                wtime = wtime - elapsed_ms + inc_ms
                if wtime <= 0:
                    return "Black", moves, f"White forfeited on time"
            else:
                btime = btime - elapsed_ms + inc_ms
                if btime <= 0:
                    return "White", moves, f"Black forfeited on time"

        if not move or move in ("(none)", "none", "0000", "null") or len(move) not in (4, 5):
            # No legal move -> checkmate or stalemate
            winner = "Black" if ply % 2 == 0 else "White"
            return winner, moves, f"mate/stalemate at ply {ply}"

        moves.append(move)

        depth_str = f", depth {current_engine.last_depth}" if current_engine.last_depth > 0 else ""
        clk_str = f" | Clocks: W={max(0, wtime)/1000:.1f}s B={max(0, btime)/1000:.1f}s" if base_ms > 0 else ""
        if verbose or (ply + 1) % 10 == 0 or (base_ms > 0 and (wtime < 10000 or btime < 10000)):
            print(f"    Ply {ply+1:3d}: {move} ({elapsed_ms}ms{depth_str}){clk_str}", flush=True)

        # 3-fold repetition / cycle detection heuristic
        if len(moves) >= 8:
            if moves[-4:] == moves[-8:-4]:
                return "Draw", moves, "repetition"

    return "Draw", moves, "max plies reached"


def resolve_binary_path(path: str) -> str:
    if os.path.isfile(path):
        return os.path.abspath(path)
    # Check PATH (e.g. for 'stockfish')
    which_path = shutil.which(path)
    if which_path:
        return which_path
    if path == "stockfish" and os.path.isfile("/opt/homebrew/bin/stockfish"):
        return "/opt/homebrew/bin/stockfish"
    return path


def main():
    parser = argparse.ArgumentParser(description="ChessBot Automated Match Runner & Elo Calculator")
    parser.add_argument("--engine1", default="./build/chess_bot", help="Path to Engine 1 (default: ChessBot)")
    parser.add_argument("--engine2", default="stockfish", help="Path to Engine 2 (default: stockfish)")
    parser.add_argument("--name1", default="ChessBot", help="Name for Engine 1")
    parser.add_argument("--name2", default="Stockfish", help="Name for Engine 2")
    parser.add_argument("--stockfish-elo", type=int, default=1800,
                        help="Calibrated Elo rating for Stockfish baseline (e.g. 1400, 1500, 1700, 2000, 2200)")
    parser.add_argument("--games", type=int, default=10, help="Number of games to play (default: 10)")
    parser.add_argument("--tc", default="", help="Clock time control in BASE+INC format (e.g. '60+1' for 1m+1s, '180+2' for 3m+2s)")
    parser.add_argument("--time", type=int, default=350, help="Move time in milliseconds (default: 350ms)")
    parser.add_argument("--depth", type=int, default=0, help="Fixed search depth limit (0 = use time instead)")
    parser.add_argument("--hash", type=int, default=64, help="Transposition Table size in MB (default: 64MB)")
    parser.add_argument("--book", default="", help="Path to Polyglot opening book (.bin)")
    parser.add_argument("--max-plies", type=int, default=150, help="Maximum plies per game before draw (default: 150)")
    parser.add_argument("--pgn-out", default="", help="Path to write PGN file of all games")
    parser.add_argument("--log-file", default="", help="Path to write detailed markdown match log")
    parser.add_argument("--quiet", action="store_true", default=False, help="Only print every 10 plies instead of every move")
    args = parser.parse_args()

    base_ms = 0
    inc_ms = 0
    if args.tc:
        parts = args.tc.split("+")
        base_sec = float(parts[0])
        inc_sec = float(parts[1]) if len(parts) > 1 else 0.0
        base_ms = int(base_sec * 1000)
        inc_ms = int(inc_sec * 1000)

    e1_path = resolve_binary_path(args.engine1)
    e2_path = resolve_binary_path(args.engine2)

    print("=" * 65)
    print("        ChessBot Automated Tournament & Elo Benchmark")
    print("=" * 65)
    print(f"Engine 1: {args.name1} ({e1_path})")
    name2_full = f"{args.name2} (Elo: {args.stockfish_elo})" if "stockfish" in e2_path.lower() else args.name2
    print(f"Engine 2: {name2_full} ({e2_path})")
    if args.tc:
        strength_info = f"Clock: {args.tc} ({base_ms/1000:.0f}s base + {inc_ms/1000:.1f}s inc)"
    elif args.depth > 0:
        strength_info = f"Depth: {args.depth} plies"
    else:
        strength_info = f"Thinking Time: {args.time} ms/move"
    print(f"Games: {args.games} | {strength_info} | Hash: {args.hash} MB")
    if args.book:
        print(f"Opening Book: {args.book}")
    print("-" * 65, flush=True)

    if not os.path.isfile(e1_path):
        print(f"\nError: Engine 1 binary not found at '{e1_path}'")
        print("Tip: Build the engine first with: cmake --build build --parallel")
        sys.exit(1)

    if not os.path.isfile(e2_path):
        print(f"\nError: Engine 2 binary not found at '{e2_path}'")
        print("Tip: Install Stockfish via 'brew install stockfish'")
        sys.exit(1)

    e1 = EngineProcess(e1_path, args.name1, hash_mb=args.hash, book_path=args.book)
    e2 = EngineProcess(e2_path, args.name2, elo_limit=args.stockfish_elo, hash_mb=args.hash)

    e1_wins = 0
    e2_wins = 0
    draws = 0
    records = []

    try:
        for g in range(1, args.games + 1):
            # Select opening from book (pairing games with same opening)
            opening_idx = ((g - 1) // 2) % len(STANDARD_OPENINGS)
            opening_str = STANDARD_OPENINGS[opening_idx]

            # Alternate colors: Game 1=E1 White, Game 2=E1 Black (same opening)
            e1_is_white = (g % 2 == 1)
            white_eng = e1 if e1_is_white else e2
            black_eng = e2 if e1_is_white else e1
            w_name = args.name1 if e1_is_white else args.name2
            b_name = args.name2 if e1_is_white else args.name1

            op_label = f"[{opening_str[:22]}...]" if opening_str else "[startpos]"
            print(f"\n--- Game {g:2d}/{args.games}: {w_name} (White) vs {b_name} (Black) {op_label} ---", flush=True)

            start_t = time.time()
            result, moves, reason = play_game(white_eng, black_eng, time_ms=args.time,
                                              depth=args.depth, initial_moves_str=opening_str,
                                              max_plies=args.max_plies,
                                              base_ms=base_ms, inc_ms=inc_ms,
                                              verbose=not args.quiet)
            dur = time.time() - start_t

            if result == "White":
                game_res = f"{w_name} won"
                if e1_is_white:
                    e1_wins += 1
                else:
                    e2_wins += 1
            elif result == "Black":
                game_res = f"{b_name} won"
                if not e1_is_white:
                    e1_wins += 1
                else:
                    e2_wins += 1
            else:
                game_res = "Draw"
                draws += 1

            records.append({
                "game": g,
                "white": w_name,
                "black": b_name,
                "result": result,
                "reason": reason,
                "opening": opening_str if opening_str else "startpos",
                "moves": moves,
                "plies": len(moves),
                "dur": dur
            })

            op_label = f"[{opening_str[:18]}...]" if opening_str else "[startpos]"
            print(f"Game {g:2d}/{args.games}: {game_res:16s} {op_label:22s} | Plies: {len(moves):3d} | Time: {dur:.1f}s ({reason})", flush=True)

    except KeyboardInterrupt:
        print("\nMatch aborted early by user.", flush=True)
    finally:
        e1.stop()
        e2.stop()

    total_completed = e1_wins + e2_wins + draws
    if total_completed == 0:
        return

    score1 = e1_wins + 0.5 * draws
    pct1 = score1 / total_completed

    elo_diff = ""
    est_bot_elo = None

    print("\n" + "=" * 65)
    print("                      FINAL MATCH RESULTS")
    print("=" * 65)
    print(f"{args.name1:15s}: {e1_wins} wins ({pct1 * 100:.1f}%)")
    print(f"{args.name2:15s}: {e2_wins} wins")
    print(f"Draws          : {draws}")
    print(f"Total Games    : {total_completed}")
    print("-" * 65)
    if e1_path != e2_path:
        elo_diff = calculate_elo_diff(pct1)
        print(f"Estimated Elo Difference ({args.name1} vs {args.name2}): {elo_diff} Elo")
        if "stockfish" in e2_path.lower():
            try:
                base_elo = float(args.stockfish_elo)
                num_diff = float(elo_diff.replace("+", "").replace(" ", "").split("(")[0])
                est_bot_elo = base_elo + num_diff
                print(f"Estimated {args.name1} Absolute Elo: ~{est_bot_elo:.0f} Elo (calibrated against Stockfish {args.stockfish_elo})")
            except Exception:
                pass
    print("=" * 65, flush=True)

    def format_pgn_moves(moves):
        parts = []
        for i in range(0, len(moves), 2):
            m_num = (i // 2) + 1
            w_mv = moves[i]
            b_mv = moves[i+1] if i + 1 < len(moves) else ""
            if b_mv:
                parts.append(f"{m_num}. {w_mv} {b_mv}")
            else:
                parts.append(f"{m_num}. {w_mv}")
        return " ".join(parts)

    if args.pgn_out:
        with open(args.pgn_out, "w") as f:
            for r in records:
                res_str = "1-0" if r["result"] == "White" else ("0-1" if r["result"] == "Black" else "1/2-1/2")
                f.write(f'[Event "ChessBot Tournament: {args.name1} vs {args.name2}"]\n')
                f.write(f'[Site "Local"]\n')
                f.write(f'[Date "{time.strftime("%Y.%m.%d")}"]\n')
                f.write(f'[Round "{r["game"]}"]\n')
                f.write(f'[White "{r["white"]}"]\n')
                f.write(f'[Black "{r["black"]}"]\n')
                f.write(f'[Result "{res_str}"]\n')
                f.write(f'[Termination "{r["reason"]}"]\n')
                f.write(f'[Opening "{r["opening"]}"]\n')
                f.write(f'[PlyCount "{r["plies"]}"]\n\n')
                f.write(format_pgn_moves(r["moves"]) + f" {res_str}\n\n")
        print(f"Full PGN written to: {args.pgn_out}", flush=True)

    if args.log_file:
        with open(args.log_file, "w") as f:
            f.write(f"# Tournament Match Log: {args.name1} vs {args.name2}\n\n")
            f.write(f"- **Date**: {time.strftime('%Y-%m-%d %H:%M:%S')}\n")
            f.write(f"- **Total Games**: {len(records)}\n")
            f.write(f"- **Score**: {args.name1} {e1_wins} wins, {args.name2} {e2_wins} wins, {draws} draws ({pct1 * 100:.1f}%)\n")
            if elo_diff:
                f.write(f"- **Relative Elo**: {elo_diff} Elo\n")
            if est_bot_elo is not None:
                f.write(f"- **Calibrated Absolute Elo**: ~{est_bot_elo:.0f} Elo\n")
            f.write("\n---\n\n")
            f.write("## Game-by-Game Summary\n\n")
            f.write("| Game | White | Black | Opening | Result | Plies | Duration | Termination Reason |\n")
            f.write("|:---:|:---|:---|:---|:---:|:---:|:---:|:---| \n")
            for r in records:
                res_icon = "1-0" if r["result"] == "White" else ("0-1" if r["result"] == "Black" else "1/2-1/2")
                f.write(f"| {r['game']} | {r['white']} | {r['black']} | `{r['opening']}` | **{res_icon}** | {r['plies']} | {r['dur']:.1f}s | {r['reason']} |\n")
            f.write("\n---\n\n")
            f.write("## Move-by-Move Game Records\n\n")
            for r in records:
                res_str = "1-0" if r["result"] == "White" else ("0-1" if r["result"] == "Black" else "1/2-1/2")
                f.write(f"### Game {r['game']}: {r['white']} vs {r['black']} ({res_str})\n")
                f.write(f"- **Opening**: `{r['opening']}`\n")
                f.write(f"- **Termination**: {r['reason']} ({r['plies']} plies, {r['dur']:.1f}s)\n\n")
                f.write("```text\n")
                f.write(format_pgn_moves(r["moves"]) + f" {res_str}\n")
                f.write("```\n\n")
        print(f"Detailed Markdown log written to: {args.log_file}", flush=True)



if __name__ == "__main__":
    main()
