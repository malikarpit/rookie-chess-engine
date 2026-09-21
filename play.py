#!/usr/bin/env python3
"""
Interactive Terminal Chess Game against Rookie.
Allows you to play as White or Black in your terminal against ./build/chess_bot.
"""

import os
import sys
import subprocess

UNICODE_PIECES = {
    'P': '♙', 'N': '♘', 'B': '♗', 'R': '♖', 'Q': '♕', 'K': '♔',
    'p': '♟', 'n': '♞', 'b': '♝', 'r': '♜', 'q': '♛', 'k': '♚',
    '.': '·'
}


def create_initial_board():
    return [
        ['r', 'n', 'b', 'q', 'k', 'b', 'n', 'r'],
        ['p', 'p', 'p', 'p', 'p', 'p', 'p', 'p'],
        ['.', '.', '.', '.', '.', '.', '.', '.'],
        ['.', '.', '.', '.', '.', '.', '.', '.'],
        ['.', '.', '.', '.', '.', '.', '.', '.'],
        ['.', '.', '.', '.', '.', '.', '.', '.'],
        ['P', 'P', 'P', 'P', 'P', 'P', 'P', 'P'],
        ['R', 'N', 'B', 'Q', 'K', 'B', 'N', 'R'],
    ]


def print_board(board, pov_white=True):
    print("\n      a   b   c   d   e   f   g   h")
    print("    +---+---+---+---+---+---+---+---+")
    ranks = range(8) if pov_white else range(7, -1, -1)
    for r in ranks:
        rank_num = 8 - r
        row_str = f"  {rank_num} |"
        files = range(8) if pov_white else range(7, -1, -1)
        for f in files:
            piece = board[r][f]
            symbol = UNICODE_PIECES.get(piece, piece)
            row_str += f" {symbol} |"
        row_str += f"  {rank_num}"
        print(row_str)
        print("    +---+---+---+---+---+---+---+---+")
    print("      a   b   c   d   e   f   g   h\n")


def apply_move(board, move_str):
    """Updates board representation with UCI move e.g. 'e2e4', 'e7e8q'."""
    from_file = ord(move_str[0]) - ord('a')
    from_rank = 8 - int(move_str[1])
    to_file = ord(move_str[2]) - ord('a')
    to_rank = 8 - int(move_str[3])

    piece = board[from_rank][from_file]
    board[from_rank][from_file] = '.'

    # Promotion
    if len(move_str) == 5:
        promo = move_str[4]
        piece = promo.upper() if piece.isupper() else promo.lower()

    # Castling rook movement
    if piece in ('K', 'k') and abs(to_file - from_file) == 2:
        if to_file == 6:  # Kingside
            board[to_rank][5] = board[to_rank][7]
            board[to_rank][7] = '.'
        elif to_file == 2:  # Queenside
            board[to_rank][3] = board[to_rank][0]
            board[to_rank][0] = '.'

    # En passant capture
    if piece in ('P', 'p') and from_file != to_file and board[to_rank][to_file] == '.':
        board[from_rank][to_file] = '.'

    board[to_rank][to_file] = piece


def main():
    root_dir = os.path.dirname(os.path.abspath(__file__))
    engine_bin = os.path.join(root_dir, "build", "chess_bot")

    if not os.path.isfile(engine_bin):
        print(f"Error: Engine binary not found at {engine_bin}")
        print("Please build it first: cmake --build build --parallel")
        sys.exit(1)

    print("=" * 60)
    print("      Welcome to Rookie Interactive Terminal Match!")
    print("=" * 60)

    # Prompt user for side
    try:
        side_choice = input("Choose your side ([W]hite / [b]lack, default White): ").strip().lower()
    except (EOFError, KeyboardInterrupt):
        return
    user_is_white = not (side_choice.startswith('b'))

    # Prompt user for thinking time / depth
    try:
        mode_choice = input("Engine strength: [1] Quick (depth 4)  [2] Tournament (1 sec/move) [default: 2]: ").strip()
    except (EOFError, KeyboardInterrupt):
        return

    if mode_choice == "1":
        go_cmd = "go depth 4"
    else:
        go_cmd = "go movetime 1000"

    # Launch engine
    proc = subprocess.Popen(
        [engine_bin],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        bufsize=1
    )

    def send_cmd(cmd):
        proc.stdin.write(cmd + "\n")
        proc.stdin.flush()

    send_cmd("uci")
    while True:
        line = proc.stdout.readline().strip()
        if line == "uciok":
            break

    send_cmd("setoption name Hash value 64")
    send_cmd("isready")
    while True:
        line = proc.stdout.readline().strip()
        if line == "readyok":
            break

    send_cmd("ucinewgame")
    send_cmd("isready")
    while True:
        line = proc.stdout.readline().strip()
        if line == "readyok":
            break

    board = create_initial_board()
    moves_history = []

    print_board(board, pov_white=user_is_white)
    print("Type your moves in UCI format (e.g. 'e2e4', 'g1f3', 'e7e8q').")
    print("Type 'd' to display FEN, or 'quit' to exit.\n")

    white_to_move = True

    try:
        while True:
            is_user_turn = (user_is_white and white_to_move) or (not user_is_white and not white_to_move)

            if is_user_turn:
                prompt = "Your move (White): " if white_to_move else "Your move (Black): "
                user_input = input(prompt).strip()

                if user_input.lower() in ("quit", "exit", "q"):
                    break
                if user_input.lower() == "d":
                    pos_cmd = "position startpos"
                    if moves_history:
                        pos_cmd += " moves " + " ".join(moves_history)
                    send_cmd(pos_cmd)
                    send_cmd("d")
                    continue

                if len(user_input) not in (4, 5):
                    print("Invalid move format! Use UCI format like 'e2e4', 'e7e5', or 'e7e8q'.")
                    continue

                move = user_input.lower()
                apply_move(board, move)
                moves_history.append(move)
                white_to_move = not white_to_move
                print_board(board, pov_white=user_is_white)

            else:
                side_str = "White" if white_to_move else "Black"
                print(f"Rookie ({side_str}) is thinking...")

                pos_cmd = "position startpos moves " + " ".join(moves_history) if moves_history else "position startpos"
                send_cmd(pos_cmd)
                send_cmd(go_cmd)

                bestmove = ""
                last_info = ""
                depth = 0
                score_cp = None
                while True:
                    line = proc.stdout.readline().strip()
                    if line.startswith("info "):
                        last_info = line
                        tokens = line.split()
                        if "depth" in tokens:
                            try:
                                depth = int(tokens[tokens.index("depth") + 1])
                            except (ValueError, IndexError):
                                pass
                        if "score" in tokens:
                            try:
                                s_idx = tokens.index("score")
                                if tokens[s_idx + 1] == "cp":
                                    score_cp = int(tokens[s_idx + 2])
                                elif tokens[s_idx + 1] == "mate":
                                    m = int(tokens[s_idx + 2])
                                    score_cp = 10000 if m > 0 else -10000
                            except (ValueError, IndexError):
                                pass
                    elif line.startswith("bestmove "):
                        tokens = line.split()
                        if len(tokens) >= 2:
                            bestmove = tokens[1]
                        break

                if not bestmove or bestmove == "(none)":
                    print(f"\nGame Over! No legal moves available for {side_str}.")
                    break

                depth_str = f" (depth {depth})" if depth > 0 else ""
                eval_str = f" [eval {score_cp/100:+.2f}]" if score_cp is not None else ""
                print(f"Rookie plays: {bestmove}{depth_str}{eval_str}\n")

                apply_move(board, bestmove)
                moves_history.append(bestmove)
                white_to_move = not white_to_move
                print_board(board, pov_white=user_is_white)

    except (KeyboardInterrupt, EOFError):
        print("\nExiting game.")
    finally:
        send_cmd("quit")
        try:
            proc.wait(timeout=1.0)
        except Exception:
            proc.kill()


if __name__ == "__main__":
    main()
