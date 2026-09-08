#!/usr/bin/env python3
"""
Mock Lichess API Server for testing and offline CI verification.
Simulates Lichess Bot API endpoints per docs/16 and docs/17 Phase 14.
"""

import json
import time
import queue
import threading
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse


class MockLichessHandler(BaseHTTPRequestHandler):
    """HTTP handler simulating Lichess Bot API responses."""

    def log_message(self, format, *args):
        # Suppress noisy standard HTTP logs during tests
        pass

    def do_GET(self):
        parsed = urlparse(self.path)
        path = parsed.path
        auth = self.headers.get("Authorization", "")
        mock = getattr(self.server, "mock_server", self.server)

        # Authentication check
        if mock.expected_token and auth != f"Bearer {mock.expected_token}":
            self.send_response(401)
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            self.wfile.write(json.dumps({"error": "Unauthorized"}).encode("utf-8"))
            return

        if path == "/api/account":
            mock.auth_verified = True
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            data = {
                "id": mock.bot_id,
                "username": mock.bot_username,
                "title": "BOT",
                "online": True
            }
            self.wfile.write(json.dumps(data).encode("utf-8"))

        elif path == "/api/stream/event":
            self.send_response(200)
            self.send_header("Content-Type", "application/x-ndjson")
            self.end_headers()

            # Stream challenge and subsequent gameStart
            challenge_event = {
                "type": "challenge",
                "challenge": {
                    "id": mock.challenge_id,
                    "challenger": {"id": "opponent_bot", "name": "OpponentBot"},
                    "timeControl": {"type": "clock", "limit": 180, "increment": 2},
                    "rated": True
                }
            }
            try:
                self.wfile.write((json.dumps(challenge_event) + "\n").encode("utf-8"))
                self.wfile.flush()

                # Wait for test to signal game start
                while mock.running:
                    try:
                        game_event = mock.event_queue.get(timeout=1.0)
                        self.wfile.write((json.dumps(game_event) + "\n").encode("utf-8"))
                        self.wfile.flush()
                    except queue.Empty:
                        continue
            except (BrokenPipeError, ConnectionResetError):
                pass

        elif path.startswith("/api/bot/game/stream/"):
            game_id = path.split("/")[-1]
            self.send_response(200)
            self.send_header("Content-Type", "application/x-ndjson")
            self.end_headers()

            # Send initial gameFull
            game_full = {
                "type": "gameFull",
                "id": game_id,
                "white": {"id": mock.bot_id, "name": mock.bot_username},
                "black": {"id": "opponent_bot", "name": "OpponentBot"},
                "initialFen": "startpos",
                "state": {
                    "type": "gameState",
                    "moves": "",
                    "wtime": 1000,
                    "btime": 1000,
                    "winc": 100,
                    "binc": 100,
                    "status": "started"
                }
            }
            try:
                self.wfile.write((json.dumps(game_full) + "\n").encode("utf-8"))
                self.wfile.flush()

                # Stream updates from the game state queue until game finishes
                while mock.running:
                    try:
                        update = mock.game_stream_queue.get(timeout=1.0)
                        if update is None:
                            break
                        self.wfile.write((json.dumps(update) + "\n").encode("utf-8"))
                        self.wfile.flush()
                        if update.get("status", "started") != "started":
                            break
                    except queue.Empty:
                        continue
            except (BrokenPipeError, ConnectionResetError):
                pass

        else:
            self.send_response(404)
            self.end_headers()

    def do_POST(self):
        parsed = urlparse(self.path)
        path = parsed.path
        mock = getattr(self.server, "mock_server", self.server)

        if path.startswith("/api/challenge/") and path.endswith("/accept"):
            cid = path.split("/")[3]
            mock.accepted_challenges.append(cid)
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            self.wfile.write(json.dumps({"ok": True}).encode("utf-8"))

            # Emit gameStart event to the stream
            mock.event_queue.put({
                "type": "gameStart",
                "game": {"id": mock.game_id}
            })

        elif path.startswith("/api/bot/game/") and "/move/" in path:
            tokens = path.split("/")
            gid = tokens[4]
            move = tokens[6]
            mock.received_moves.append(move)

            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            self.wfile.write(json.dumps({"ok": True}).encode("utf-8"))

            # Signal move received
            mock.move_received_event.set()

            # Trigger opponent reply if configured
            if mock.auto_reply_callback:
                mock.auto_reply_callback(gid, move)

        else:
            self.send_response(200)
            self.end_headers()


class MockLichessServer:
    """Mock Lichess HTTP server running in a background thread."""

    def __init__(self, port: int = 0, token: str = "secret_test_token"):
        self.port = port
        self.expected_token = token
        self.bot_id = "test_bot"
        self.bot_username = "TestBot"
        self.challenge_id = "chall_123"
        self.game_id = "game_abc"

        self.auth_verified = False
        self.accepted_challenges = []
        self.received_moves = []
        self.auto_reply_callback = None
        self.running = True

        self.event_queue = queue.Queue()
        self.game_stream_queue = queue.Queue()
        self.move_received_event = threading.Event()

        self.httpd = ThreadingHTTPServer(("127.0.0.1", port), MockLichessHandler)
        self.port = self.httpd.server_port
        self.httpd.mock_server = self

        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)

    @property
    def url(self) -> str:
        return f"http://127.0.0.1:{self.port}"

    def start(self):
        self.thread.start()

    def stop(self):
        self.running = False
        self.httpd.shutdown()
        self.httpd.server_close()
        self.thread.join(timeout=2.0)

