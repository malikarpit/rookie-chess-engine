#!/usr/bin/env python3
"""
Lichess Tournament Bot Adapter for Rookie.
Translates between Lichess Bot API and UCI protocol over stdin/stdout.

Reference:
  - docs/16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md §20-§26
  - docs/17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md §17 (Phase 14)
"""

import os
import sys
import json
import time
import signal
import logging
import argparse
import subprocess
import threading
from urllib import request, error, parse

# Ensure project root is in sys.path so analytics, deployment, etc. can be imported
repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if repo_root not in sys.path:
    sys.path.insert(0, repo_root)

try:
    from deployment.personality import RookiePersonality
except ImportError:
    from personality import RookiePersonality

try:
    from deployment.draw_resign_advisory import ConsecutiveScoreTracker
except ImportError:
    try:
        from draw_resign_advisory import ConsecutiveScoreTracker
    except ImportError:
        ConsecutiveScoreTracker = None

try:
    from analytics import AnalyticsEngine
except ImportError:
    try:
        from analytics.telemetry import AnalyticsEngine
    except ImportError:
        AnalyticsEngine = None

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(name)s: %(message)s",
    datefmt="%H:%M:%S"
)
logger = logging.getLogger("LichessAdapter")


class UCIEngineWrapper:
    """Subprocess manager communicating with the Rookie binary over UCI stdin/stdout."""

    def __init__(self, engine_path: str, hash_mb: int = 64, book_path: str = ""):
        self.engine_path = engine_path
        self.hash_mb = hash_mb
        self.book_path = book_path
        self.proc: subprocess.Popen = None
        self._lock = threading.Lock()
        self.last_info: str = ""
        self.last_score_cp: int = 0
        self.last_depth: int = 0
        self.iteration_history: list = []

    def start(self):
        if not os.path.isfile(self.engine_path):
            raise FileNotFoundError(f"Engine binary not found at '{self.engine_path}'")

        logger.info(f"Launching engine process: {self.engine_path}")
        self.proc = subprocess.Popen(
            [self.engine_path],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            bufsize=1
        )

        # Handshake
        self.send("uci")
        while True:
            line = self.readline()
            if line == "uciok":
                break
            if not line:
                raise RuntimeError("Engine terminated unexpectedly during UCI handshake")

        # Set hash, book, and check readiness
        if self.hash_mb > 0:
            self.send(f"setoption name Hash value {self.hash_mb}")
        if self.book_path:
            resolved_book = self.book_path
            if not os.path.isabs(resolved_book):
                root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
                cand = os.path.join(root, resolved_book)
                if os.path.isfile(cand):
                    resolved_book = cand
            self.send(f"setoption name BookPath value {resolved_book}")
        self.send("isready")
        while True:
            line = self.readline()
            if line == "readyok":
                break
            if not line:
                raise RuntimeError("Engine failed to respond to 'isready'")

        logger.info("UCI engine initialized and ready.")

    def send(self, cmd: str):
        with self._lock:
            if not self.proc or self.proc.poll() is not None:
                raise RuntimeError("Engine process is not running")
            self.proc.stdin.write(cmd + "\n")
            self.proc.stdin.flush()

    def readline(self) -> str:
        if not self.proc or self.proc.poll() is not None:
            return ""
        line = self.proc.stdout.readline()
        if line:
            return line.strip()
        return ""

    def search_for_bestmove(self, position_cmd: str, go_cmd: str) -> str:
        """Sends position and go, then parses output until 'bestmove <m>'."""
        with self._lock:
            self.proc.stdin.write(position_cmd + "\n")
            self.proc.stdin.write(go_cmd + "\n")
            self.proc.stdin.flush()

            self.last_depth = 0
            self.last_score_cp = None
            self.iteration_history = []
            while True:
                line = self.proc.stdout.readline()
                if not line:
                    raise RuntimeError("Engine EOF while waiting for bestmove")
                line = line.strip()
                if line.startswith("info "):
                    self.last_info = line
                    tokens = line.split()
                    iter_entry = {
                        "depth": 0,
                        "score_cp": None,
                        "is_mate": False,
                        "mate_in": 0,
                        "nodes": 0,
                        "time_ms": 0,
                        "nps": 0,
                        "pv": []
                    }
                    if "depth" in tokens:
                        try:
                            d_idx = tokens.index("depth")
                            self.last_depth = int(tokens[d_idx + 1])
                            iter_entry["depth"] = self.last_depth
                        except (ValueError, IndexError):
                            pass
                    if "score" in tokens:
                        try:
                            score_idx = tokens.index("score")
                            if tokens[score_idx + 1] == "cp":
                                self.last_score_cp = int(tokens[score_idx + 2])
                                iter_entry["score_cp"] = self.last_score_cp
                            elif tokens[score_idx + 1] == "mate":
                                mate_m = int(tokens[score_idx + 2])
                                self.last_score_cp = 10000 if mate_m > 0 else -10000
                                iter_entry["is_mate"] = True
                                iter_entry["mate_in"] = mate_m
                                iter_entry["score_cp"] = self.last_score_cp
                        except (ValueError, IndexError):
                            pass
                    if "nodes" in tokens:
                        try:
                            n_idx = tokens.index("nodes")
                            iter_entry["nodes"] = int(tokens[n_idx + 1])
                        except (ValueError, IndexError):
                            pass
                    if "time" in tokens:
                        try:
                            t_idx = tokens.index("time")
                            iter_entry["time_ms"] = int(tokens[t_idx + 1])
                        except (ValueError, IndexError):
                            pass
                    if "nps" in tokens:
                        try:
                            nps_idx = tokens.index("nps")
                            iter_entry["nps"] = int(tokens[nps_idx + 1])
                        except (ValueError, IndexError):
                            pass
                    if "pv" in tokens:
                        try:
                            pv_idx = tokens.index("pv")
                            iter_entry["pv"] = tokens[pv_idx + 1:]
                        except (ValueError, IndexError):
                            pass
                    self.iteration_history.append(iter_entry)
                elif line.startswith("bestmove "):
                    tokens = line.split()
                    if len(tokens) >= 2:
                        return tokens[1]
                    return ""

    def stop(self):
        with self._lock:
            if self.proc and self.proc.poll() is None:
                try:
                    self.proc.stdin.write("quit\n")
                    self.proc.stdin.flush()
                    self.proc.wait(timeout=2.0)
                except Exception:
                    self.proc.kill()
                logger.info("UCI engine stopped.")


class LichessAdapter:
    """Manages connection to Lichess Bot API and bridges games to UCIEngineWrapper."""

    def __init__(self, engine_path: str, token: str, base_url: str = "https://lichess.org",
                 config: dict = None):
        self.engine_path = engine_path
        self.token = token
        self.base_url = base_url.rstrip("/")
        self.config = config or {}
        self.engine = UCIEngineWrapper(
            engine_path=self.engine_path,
            hash_mb=self.config.get("engine", {}).get("hash_mb", 64),
            book_path=self.config.get("engine", {}).get("book_path", "")
        )
        self.account_id = ""
        self.account_username = ""
        self.running = False
        self.active_games = {}
        self.active_games_lock = threading.Lock()
        self.game_personalities = {}
        self.last_scores = {}
        self.score_trackers = {}
        self.game_metadata = {}

        # Analytics Engine (zero-strain external observer)
        if AnalyticsEngine:
            analytics_cfg = self.config.get("analytics", {})
            self.analytics = AnalyticsEngine(analytics_cfg)
            self.analytics.start()
        else:
            self.analytics = None

    def _headers(self):
        return {
            "Authorization": f"Bearer {self.token}",
            "User-Agent": "Rookie-LichessAdapter/1.0.0"
        }

    def send_chat(self, game_id: str, message: str, room: str = "player"):
        """Sends a chat message to the game room (player or spectator)."""
        if not message:
            return
        url = f"{self.base_url}/api/bot/game/{game_id}/chat"
        payload = parse.urlencode({"room": room, "text": message}).encode("utf-8")
        headers = self._headers()
        headers["Content-Type"] = "application/x-www-form-urlencoded"
        req = request.Request(url, data=payload, headers=headers, method="POST")
        try:
            with request.urlopen(req, timeout=5) as resp:
                logger.info(f"Game {game_id} [{room}] Rookie: {message}")
        except Exception as e:
            logger.debug(f"Could not send chat to game {game_id}: {e}")

    def resign_game(self, game_id: str):
        """Cleanly resigns an ongoing game."""
        url = f"{self.base_url}/api/bot/game/{game_id}/resign"
        req = request.Request(url, headers=self._headers(), method="POST")
        try:
            with request.urlopen(req, timeout=5) as resp:
                logger.info(f"Game {game_id} resigned cleanly.")
        except Exception as e:
            logger.debug(f"Could not resign game {game_id}: {e}")

    def handle_draw_response(self, game_id: str, accept: bool):
        """Accepts or declines a draw offer."""
        action = "yes" if accept else "no"
        url = f"{self.base_url}/api/bot/game/{game_id}/draw/{action}"
        req = request.Request(url, headers=self._headers(), method="POST")
        try:
            with request.urlopen(req, timeout=5) as resp:
                logger.info(f"Game {game_id} draw response '{action}' sent.")
        except Exception as e:
            logger.debug(f"Could not respond to draw in game {game_id}: {e}")

    def authenticate(self) -> dict:
        url = f"{self.base_url}/api/account"
        req = request.Request(url, headers=self._headers())
        try:
            with request.urlopen(req, timeout=10) as resp:
                if resp.status != 200:
                    raise RuntimeError(f"Authentication failed with HTTP {resp.status}")
                data = json.loads(resp.read().decode("utf-8"))
                self.account_id = data.get("id", "").lower()
                self.account_username = data.get("username", "")
                title = data.get("title", "")
                logger.info(f"Authenticated as '{self.account_username}' (id: {self.account_id}, title: {title or 'none'})")
                if title != "BOT" and not self.base_url.startswith("http://127.0.0.1"):
                    self.upgrade_to_bot()
                return data
        except error.HTTPError as e:
            raise RuntimeError(f"Authentication error {e.code}: {e.reason}") from e

    def upgrade_to_bot(self):
        """Upgrades a standard account to a Bot account via Lichess API."""
        url = f"{self.base_url}/api/bot/account/upgrade"
        req = request.Request(url, data=b"", headers=self._headers(), method="POST")
        try:
            with request.urlopen(req, timeout=10) as resp:
                logger.info("Account successfully upgraded to BOT status on Lichess!")
        except error.HTTPError as e:
            try:
                body = e.read().decode("utf-8")
            except Exception:
                body = str(e)
            if "bot:play" in body or "Missing scope" in body:
                logger.error("=" * 65)
                logger.error("CRITICAL ERROR: TOKEN MISSING 'bot:play' SCOPE!")
                logger.error("Your Lichess token does not have permission to play as a bot.")
                logger.error("1. Go to https://lichess.org/account/oauth/token")
                logger.error("2. Check 'Play games with the bot API' (bot:play)")
                logger.error("3. Generate and export the new token.")
                logger.error("=" * 65)
            else:
                logger.warning(f"Could not auto-upgrade to BOT status: {body}")
        except Exception as e:
            logger.warning(f"Could not auto-upgrade to BOT status: {e}")

    def accept_challenge(self, challenge_id: str):
        url = f"{self.base_url}/api/challenge/{challenge_id}/accept"
        req = request.Request(url, data=b"", headers=self._headers(), method="POST")
        try:
            with request.urlopen(req, timeout=10) as resp:
                logger.info(f"Accepted challenge {challenge_id} (status: {resp.status})")
        except Exception as e:
            logger.error(f"Failed to accept challenge {challenge_id}: {e}")

    def decline_challenge(self, challenge_id: str, reason: str = "generic"):
        url = f"{self.base_url}/api/challenge/{challenge_id}/decline"
        payload = json.dumps({"reason": reason}).encode("utf-8")
        headers = self._headers()
        headers["Content-Type"] = "application/json"
        req = request.Request(url, data=payload, headers=headers, method="POST")
        try:
            with request.urlopen(req, timeout=10) as resp:
                logger.info(f"Declined challenge {challenge_id}: {reason}")
        except Exception as e:
            logger.error(f"Failed to decline challenge {challenge_id}: {e}")

    def post_move(self, game_id: str, move: str):
        url = f"{self.base_url}/api/bot/game/{game_id}/move/{move}"
        req = request.Request(url, data=b"", headers=self._headers(), method="POST")
        try:
            with request.urlopen(req, timeout=10) as resp:
                logger.info(f"Game {game_id} -> Move {move} submitted (status: {resp.status})")
        except Exception as e:
            logger.error(f"Game {game_id} -> Failed to submit move {move}: {e}")

    def handle_game(self, game_id: str):
        """Processes events for a single ongoing game stream."""
        logger.info(f"Starting game stream loop for game {game_id}")
        url = f"{self.base_url}/api/bot/game/stream/{game_id}"
        req = request.Request(url, headers=self._headers())

        try:
            with request.urlopen(req, timeout=60) as resp:
                color = None
                initial_fen = "startpos"

                for line in resp:
                    if not self.running:
                        break
                    line_str = line.decode("utf-8").strip()
                    if not line_str:
                        continue

                    try:
                        event = json.loads(line_str)
                    except json.JSONDecodeError:
                        continue

                    event_type = event.get("type")

                    if event_type == "gameFull":
                        white = event.get("white", {})
                        black = event.get("black", {})
                        if white.get("id", "").lower() == self.account_id:
                            color = "white"
                        elif black.get("id", "").lower() == self.account_id:
                            color = "black"
                        else:
                            color = "white"  # Default assumption if mock/test

                        # Initialize personality for this game and send greeting
                        personality = RookiePersonality(bot_name="Rookie", bot_version="1.0.0-tournament")
                        self.game_personalities[game_id] = personality
                        opp = black if color == "white" else white
                        opp_name = opp.get("name", opp.get("id", ""))
                        greeting = personality.get_greeting(opp_name)
                        self.send_chat(game_id, greeting, "player")

                        # Store metadata for analytics
                        clock = event.get("clock", {})
                        init_s = clock.get("initial", 0)
                        inc_s = clock.get("increment", 0)
                        speed = event.get("speed", "")
                        tc_str = f"{init_s//60}+{inc_s}" if init_s else speed
                        self.game_metadata[game_id] = {
                            "opponent": opp_name,
                            "time_control": tc_str,
                            "color": color
                        }

                        initial_fen = event.get("initialFen", "startpos")
                        logger.info(f"Game {game_id} started. Playing as {color}.")
                        self.engine.send("ucinewgame")
                        self.engine.send("isready")

                        state = event.get("state", {})
                        if self.analytics and hasattr(self.analytics, "record_game_start"):
                            wtime = state.get("wtime", init_s * 1000)
                            btime = state.get("btime", init_s * 1000)
                            moves_str = state.get("moves", "").strip()
                            moves_list = moves_str.split() if moves_str else []
                            my_time = wtime if color == "white" else btime
                            opp_time = btime if color == "white" else wtime
                            self.analytics.record_game_start(
                                game_id=game_id,
                                opponent=opp_name,
                                rookie_color=color,
                                time_control=tc_str,
                                initial_fen=initial_fen,
                                my_clock_ms=my_time,
                                opp_clock_ms=opp_time,
                                moves=moves_list,
                            )

                        self._process_state(game_id, color, initial_fen, state)

                    elif event_type == "gameState":
                        self._process_state(game_id, color, initial_fen, event)

                    elif event_type == "chatLine":
                        text = event.get("text", "")
                        username = event.get("username", "")
                        room = event.get("room", "player")
                        if username != self.account_username and text.startswith("!"):
                            personality = self.game_personalities.get(game_id)
                            if personality:
                                reply = personality.handle_command(text, self.engine.last_info)
                                if reply:
                                    self.send_chat(game_id, reply, room)

        except error.HTTPError as e:
            try:
                msg = e.read().decode("utf-8")
            except Exception:
                msg = str(e)
            if "bot:play" in msg:
                logger.error(f"Cannot play game {game_id}: Token is missing 'bot:play' scope!")
            else:
                logger.info(f"Game {game_id} stream ended: HTTP {e.code} ({msg})")
        except Exception as e:
            logger.info(f"Game {game_id} stream ended: {e}")
        finally:
            with self.active_games_lock:
                self.active_games.pop(game_id, None)
            self.game_metadata.pop(game_id, None)
            logger.info(f"Game {game_id} finished and cleaned up.")

    def _process_state(self, game_id: str, color: str, initial_fen: str, state: dict):
        status = state.get("status", "started")
        if status != "started":
            logger.info(f"Game {game_id} ended with status: {status}")
            winner = state.get("winner", "")
            moves_str = state.get("moves", "").strip()
            moves_list = moves_str.split() if moves_str else []

            # Determine standard PGN result ("1-0", "0-1", "1/2-1/2")
            if winner == "white":
                pgn_result = "1-0"
            elif winner == "black":
                pgn_result = "0-1"
            elif status == "mate":
                # Checkmate: the side that moved last delivered mate
                if len(moves_list) % 2 == 1:
                    pgn_result = "1-0"
                    winner = "white"
                else:
                    pgn_result = "0-1"
                    winner = "black"
            elif status in ("resign", "outoftime"):
                # If someone resigned or flagged and winner wasn't explicit, other side won
                if color == "white":
                    pgn_result = "0-1"
                    winner = "black"
                else:
                    pgn_result = "1-0"
                    winner = "white"
            elif status in ("draw", "stalemate"):
                pgn_result = "1/2-1/2"
                winner = "draw"
            else:
                pgn_result = "*"

            personality = self.game_personalities.pop(game_id, None)
            if personality:
                farewell = personality.get_farewell(status, winner, color)
                self.send_chat(game_id, farewell, "player")

            # Finalize analytics
            if self.analytics:
                meta = self.game_metadata.pop(game_id, {})
                opp_name = meta.get("opponent", "Unknown")
                tc = meta.get("time_control", "")
                self.analytics.record_game_end(
                    game_id=game_id,
                    result=pgn_result,
                    opponent=opp_name,
                    time_control=tc,
                    rookie_color=color or meta.get("color", ""),
                    winner=winner,
                )
            return

        moves_str = state.get("moves", "").strip()
        moves_list = moves_str.split() if moves_str else []
        meta = self.game_metadata.get(game_id, {})
        opp_name = meta.get("opponent", "Unknown")

        wtime = state.get("wtime", 300000)
        btime = state.get("btime", 300000)
        my_time = wtime if color == "white" else btime
        opp_time = btime if color == "white" else wtime

        # Update live telemetry state immediately so external dashboard tracks opponent moves
        if self.analytics and hasattr(self.analytics, "record_state_update"):
            self.analytics.record_state_update(
                game_id=game_id,
                moves=moves_list,
                my_clock_ms=my_time,
                opp_clock_ms=opp_time,
                opponent=opp_name,
                rookie_color=color,
            )

        # Determine whose turn it is
        # White moves on even ply counts (0, 2, 4...), Black moves on odd ply counts (1, 3, 5...)
        ply = len(moves_list)
        is_my_turn = (color == "white" and ply % 2 == 0) or (color == "black" and ply % 2 == 1)

        if not is_my_turn:
            return

        # Prepare position command
        if initial_fen == "startpos":
            pos_cmd = "position startpos"
        else:
            pos_cmd = f"position fen {initial_fen}"

        if moves_str:
            pos_cmd += f" moves {moves_str}"

        wtime = state.get("wtime", 300000)
        btime = state.get("btime", 300000)
        winc = state.get("winc", 0)
        binc = state.get("binc", 0)

        time_overhead = self.config.get("time_overhead_ms", 150)
        my_time = wtime if color == "white" else btime
        my_inc = winc if color == "white" else binc

        # In extreme time scrambles (<= 5000ms and no increment), increase overhead buffer to 220ms
        if my_time <= 5000 and my_inc == 0:
            time_overhead = max(time_overhead, 220)

        adj_wtime = max(20, wtime - time_overhead)
        adj_btime = max(20, btime - time_overhead)

        move_num = (ply // 2) + 1
        turn_str = f"Move {move_num} (Ply {ply})"
        opp_move = moves_list[-1] if moves_list and ply > 0 else "—"
        side_badge = "⚪ White" if color == "white" else "⚫ Black"
        clock_mins = int(my_time // 60000)
        clock_secs = int((my_time % 60000) // 1000)
        clock_display = f"{clock_mins}:{clock_secs:02d}"

        # Clear visual boundary and spacing between moves in the terminal
        print(f"\n{'═' * 76}", flush=True)
        print(f"▶ {turn_str.upper()} | {side_badge} | ⏱️ Clock: {clock_display} | Opponent played: {opp_move}", flush=True)
        print(f"{'─' * 76}", flush=True)

        go_cmd = f"go wtime {adj_wtime} btime {adj_btime} winc {winc} binc {binc}"
        logger.info(f"Engine thinking ({color})...")

        bestmove = self.engine.search_for_bestmove(pos_cmd, go_cmd)
        if bestmove:
            depth_str = f" (depth {self.engine.last_depth})" if self.engine.last_depth > 0 else ""
            eval_str = f" [eval {self.engine.last_score_cp/100:+.2f}]" if self.engine.last_score_cp is not None else ""
            logger.info(f"Bestmove found: {bestmove}{depth_str}{eval_str}")
            self.post_move(game_id, bestmove)

            # Record telemetry asynchronously (fire-and-forget, zero engine impact)
            if self.analytics:
                last_iter = self.engine.iteration_history[-1] if self.engine.iteration_history else {}
                opp_move = moves_list[-1] if moves_list and ply > 0 else None
                self.analytics.record_move(
                    game_id=game_id,
                    ply=ply,
                    bestmove=bestmove,
                    depth=self.engine.last_depth,
                    score_cp=self.engine.last_score_cp,
                    is_mate=last_iter.get("is_mate", False),
                    mate_in=last_iter.get("mate_in", 0),
                    nodes=last_iter.get("nodes", 0),
                    time_ms=last_iter.get("time_ms", 0),
                    nps=last_iter.get("nps", 0),
                    pv=last_iter.get("pv", []),
                    iterations=self.engine.iteration_history,
                    clock_remaining_ms=my_time,
                    clock_increment_ms=my_inc,
                    opponent_last_move=opp_move,
                    moves=moves_list + [bestmove],
                    opponent=opp_name,
                    rookie_color=color,
                    opp_clock_ms=btime if color == "white" else wtime,
                    initial_fen=initial_fen,
                )

            # Evaluate contextual tactical reaction
            personality = self.game_personalities.get(game_id)
            if personality:
                score_cp = self.engine.last_score_cp if self.engine.last_score_cp is not None else 0
                prev_score = self.last_scores.get(game_id, 0)
                self.last_scores[game_id] = score_cp
                reaction = personality.evaluate_move_reaction(ply, score_cp, prev_score)
                if reaction:
                    self.send_chat(game_id, reaction, "player")

            # Closing delimiter line with blank space
            print(f"{'═' * 76}\n", flush=True)
        else:
            logger.error(f"Game {game_id} No bestmove returned by engine!")
            print(f"{'═' * 76}\n", flush=True)

    def stream_events(self):
        """Listens for incoming challenges and gameStart events."""
        url = f"{self.base_url}/api/stream/event"
        logger.info(f"Listening for events at {url}")
        req = request.Request(url, headers=self._headers())

        try:
            with request.urlopen(req, timeout=120) as resp:
                for line in resp:
                    if not self.running:
                        break
                    line_str = line.decode("utf-8").strip()
                    if not line_str:
                        continue

                    try:
                        event = json.loads(line_str)
                    except json.JSONDecodeError:
                        continue

                    event_type = event.get("type")
                    if event_type == "challenge":
                        challenge = event.get("challenge", {})
                        cid = challenge.get("id")
                        challenger_info = challenge.get("challenger", {})
                        c_challenger_name = challenger_info.get("name", "Unknown")
                        c_challenger_id = challenger_info.get("id", "").lower()

                        # If this challenge was initiated by us, do not attempt to accept it
                        if c_challenger_id == self.account_id:
                            dest_name = challenge.get("destUser", {}).get("name", "opponent")
                            logger.info(f"Outgoing challenge {cid} to @{dest_name} is awaiting their response...")
                            continue

                        logger.info(f"Incoming challenge {cid} from @{c_challenger_name}")
                        # Auto-accept challenge based on config
                        max_games = self.config.get("challenge_rules", {}).get("max_concurrent_games", 1)
                        with self.active_games_lock:
                            current_count = len(self.active_games)

                        if current_count < max_games:
                            self.accept_challenge(cid)
                        else:
                            self.decline_challenge(cid, reason="later")

                    elif event_type == "gameStart":
                        gid = event.get("game", {}).get("id")
                        logger.info(f"Game start event received: {gid}")
                        with self.active_games_lock:
                            if gid not in self.active_games:
                                t = threading.Thread(target=self.handle_game, args=(gid,), daemon=True)
                                self.active_games[gid] = t
                                t.start()

        except Exception as e:
            if self.running:
                logger.warning(f"Event stream disconnected: {e}")

    def run(self):
        """Starts engine, authenticates, and begins event loop."""
        self.running = True
        self.engine.start()
        self.authenticate()

        while self.running:
            try:
                self.stream_events()
            except Exception as e:
                logger.error(f"Error in main event loop: {e}")
                if self.running:
                    time.sleep(3)

    def stop(self):
        logger.info("Stopping Lichess adapter...")
        self.running = False
        self.engine.stop()
        if self.analytics:
            self.analytics.stop()


def main():
    parser = argparse.ArgumentParser(description="Rookie Lichess Tournament Adapter")
    parser.add_argument("--config", default="deployment/config.json",
                        help="Path to JSON configuration file")
    parser.add_argument("--engine", default="./build/chess_bot",
                        help="Path to chess_bot binary")
    parser.add_argument("--token", default="",
                        help="Lichess API OAuth token (or use LICHESS_TOKEN env var)")
    parser.add_argument("--base-url", default="https://lichess.org",
                        help="Lichess base API URL (default: https://lichess.org)")
    args = parser.parse_args()

    config = {}
    if os.path.exists(args.config):
        with open(args.config, "r", encoding="utf-8") as f:
            config = json.load(f)

    # Try loading .env from root, deployment dir, or current working directory
    def _try_load_env():
        search_paths = [
            os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".env")),
            os.path.abspath(os.path.join(os.path.dirname(__file__), ".env")),
            os.path.abspath(os.path.join(os.getcwd(), ".env")),
        ]
        for p in search_paths:
            if os.path.isfile(p):
                try:
                    with open(p, "r", encoding="utf-8") as env_f:
                        for line in env_f:
                            line = line.strip()
                            if not line or line.startswith("#"):
                                continue
                            if "=" in line:
                                k, v = line.split("=", 1)
                                k, v = k.strip(), v.strip().strip("'\"")
                                if k and k not in os.environ:
                                    os.environ[k] = v
                except Exception as e:
                    logger.warning(f"Could not read .env at {p}: {e}")

    _try_load_env()

    engine_path = config.get("engine", {}).get("path", args.engine)
    token_env = config.get("lichess", {}).get("token_env", "LICHESS_TOKEN")
    token = args.token or os.environ.get(token_env, "") or config.get("lichess", {}).get("token", "")
    base_url = config.get("lichess", {}).get("url", args.base_url)

    if not token:
        logger.error(f"Missing Lichess token! Provide via .env file, --token, or set '{token_env}'.")
        sys.exit(1)

    adapter = LichessAdapter(
        engine_path=engine_path,
        token=token,
        base_url=base_url,
        config=config
    )

    def handle_signal(sig, frame):
        logger.info(f"Received signal {sig}, terminating gracefully...")
        adapter.stop()
        sys.exit(0)

    signal.signal(signal.SIGINT, handle_signal)
    signal.signal(signal.SIGTERM, handle_signal)

    try:
        adapter.run()
    except KeyboardInterrupt:
        adapter.stop()


if __name__ == "__main__":
    main()
