#!/usr/bin/env python3
"""
Lichess Tournament Bot Adapter for ChessBot.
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
from urllib import request, error

logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s [%(levelname)s] %(name)s: %(message)s",
    datefmt="%H:%M:%S"
)
logger = logging.getLogger("LichessAdapter")


class UCIEngineWrapper:
    """Subprocess manager communicating with the ChessBot binary over UCI stdin/stdout."""

    def __init__(self, engine_path: str, hash_mb: int = 64):
        self.engine_path = engine_path
        self.hash_mb = hash_mb
        self.proc: subprocess.Popen = None
        self._lock = threading.Lock()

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

        # Set hash and check readiness
        if self.hash_mb > 0:
            self.send(f"setoption name Hash value {self.hash_mb}")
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

            while True:
                line = self.proc.stdout.readline()
                if not line:
                    raise RuntimeError("Engine EOF while waiting for bestmove")
                line = line.strip()
                if line.startswith("bestmove "):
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
            hash_mb=self.config.get("engine", {}).get("hash_mb", 64)
        )
        self.account_id = ""
        self.account_username = ""
        self.running = False
        self.active_games = {}
        self.active_games_lock = threading.Lock()

    def _headers(self):
        return {
            "Authorization": f"Bearer {self.token}",
            "User-Agent": "ChessBot-LichessAdapter/1.0.0"
        }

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

                        initial_fen = event.get("initialFen", "startpos")
                        logger.info(f"Game {game_id} started. Playing as {color}.")
                        self.engine.send("ucinewgame")
                        self.engine.send("isready")

                        state = event.get("state", {})
                        self._process_state(game_id, color, initial_fen, state)

                    elif event_type == "gameState":
                        self._process_state(game_id, color, initial_fen, event)

                    elif event_type == "chatLine":
                        continue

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
            logger.info(f"Game {game_id} finished and cleaned up.")

    def _process_state(self, game_id: str, color: str, initial_fen: str, state: dict):
        status = state.get("status", "started")
        if status != "started":
            logger.info(f"Game {game_id} ended with status: {status}")
            return

        moves_str = state.get("moves", "").strip()
        moves_list = moves_str.split() if moves_str else []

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

        go_cmd = f"go wtime {wtime} btime {btime} winc {winc} binc {binc}"
        logger.info(f"Game {game_id} [Ply {ply}] Engine thinking ({color})...")

        bestmove = self.engine.search_for_bestmove(pos_cmd, go_cmd)
        if bestmove:
            logger.info(f"Game {game_id} [Ply {ply}] Bestmove found: {bestmove}")
            self.post_move(game_id, bestmove)
        else:
            logger.error(f"Game {game_id} No bestmove returned by engine!")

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


def main():
    parser = argparse.ArgumentParser(description="ChessBot Lichess Tournament Adapter")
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

    engine_path = config.get("engine", {}).get("path", args.engine)
    token_env = config.get("lichess", {}).get("token_env", "LICHESS_TOKEN")
    token = args.token or os.environ.get(token_env, "")
    base_url = config.get("lichess", {}).get("url", args.base_url)

    if not token:
        logger.error(f"Missing Lichess token! Provide via --token or set environment variable '{token_env}'.")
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
