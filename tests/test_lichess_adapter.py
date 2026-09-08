#!/usr/bin/env python3
"""
Automated Test Suite for Lichess Adapter (Phase 14 Exit Verification)
Per docs/17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md §17:
  - authentication
  - challenge/game flow
  - move transmission
  - opponent reply handling
  - game termination
  - Exit: Complete end-to-end game succeeds.
"""

import os
import sys
import time
import queue
import unittest
import threading

# Ensure deployment/ directory is importable
repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, repo_root)

from deployment.mock_lichess_server import MockLichessServer
from deployment.lichess_adapter import LichessAdapter, UCIEngineWrapper

ENGINE_PATH = os.path.join(repo_root, "build", "chess_bot")


class TestLichessAdapter(unittest.TestCase):

    @classmethod
    def setUpClass(cls):
        if not os.path.isfile(ENGINE_PATH):
            raise unittest.SkipTest(f"Engine binary not found at {ENGINE_PATH}")

    def setUp(self):
        self.server = MockLichessServer(port=0, token="test_token_12345")
        self.server.start()
        self.adapter = None

    def tearDown(self):
        if self.adapter:
            self.adapter.stop()
        self.server.stop()

    def test_1_authentication_valid_token(self):
        """Phase 14 Test 1: Authentication succeeds with correct token."""
        self.adapter = LichessAdapter(
            engine_path=ENGINE_PATH,
            token="test_token_12345",
            base_url=self.server.url
        )
        account = self.adapter.authenticate()
        self.assertTrue(self.server.auth_verified)
        self.assertEqual(account.get("id"), "test_bot")
        self.assertEqual(account.get("username"), "TestBot")

    def test_2_authentication_invalid_token(self):
        """Phase 14 Test 2: Authentication rejected on incorrect token."""
        self.adapter = LichessAdapter(
            engine_path=ENGINE_PATH,
            token="wrong_token",
            base_url=self.server.url
        )
        with self.assertRaises(RuntimeError) as ctx:
            self.adapter.authenticate()
        self.assertIn("401", str(ctx.exception))

    def test_3_uci_engine_wrapper_lifecycle(self):
        """Verifies engine subprocess starts, handshakes, and produces moves."""
        wrapper = UCIEngineWrapper(engine_path=ENGINE_PATH, hash_mb=16)
        wrapper.start()
        bestmove = wrapper.search_for_bestmove("position startpos", "go depth 2")
        self.assertTrue(len(bestmove) in [4, 5], f"Unexpected move format: {bestmove}")
        wrapper.stop()

    def test_4_challenge_flow(self):
        """Phase 14 Test 3: Incoming challenge acceptance flow."""
        self.adapter = LichessAdapter(
            engine_path=ENGINE_PATH,
            token="test_token_12345",
            base_url=self.server.url
        )
        self.adapter.accept_challenge("chall_123")
        self.assertIn("chall_123", self.server.accepted_challenges)

    def test_5_complete_end_to_end_game(self):
        """
        Phase 14 Exit Criterion:
        Complete end-to-end game with move transmission, opponent replies,
        and safe termination.
        """
        config = {
            "engine": {"hash_mb": 16},
            "challenge_rules": {"max_concurrent_games": 1}
        }
        self.adapter = LichessAdapter(
            engine_path=ENGINE_PATH,
            token="test_token_12345",
            base_url=self.server.url,
            config=config
        )

        # Setup opponent auto-reply simulation on the mock server
        # White moves first -> Server receives move -> Appends opponent move -> Sends gameState
        def auto_reply(game_id, white_move):
            moves_so_far = self.server.received_moves
            if len(moves_so_far) == 1:
                # First ply completed by White (e.g. d2d4). Black replies d7d5.
                all_moves = f"{white_move} d7d5"
                update = {
                    "type": "gameState",
                    "moves": all_moves,
                    "wtime": 1000,
                    "btime": 1000,
                    "winc": 100,
                    "binc": 100,
                    "status": "started"
                }
                self.server.game_stream_queue.put(update)
            elif len(moves_so_far) == 2:
                # Second ply completed by White. Conclude the game (status: mate).
                second_white_move = moves_so_far[1]
                all_moves = f"{moves_so_far[0]} d7d5 {second_white_move}"
                termination = {
                    "type": "gameState",
                    "moves": all_moves,
                    "wtime": 900,
                    "btime": 900,
                    "status": "mate",
                    "winner": "white"
                }
                self.server.game_stream_queue.put(termination)

        self.server.auto_reply_callback = auto_reply

        # Start adapter event loop in a thread
        adapter_thread = threading.Thread(target=self.adapter.run, daemon=True)
        adapter_thread.start()

        # Wait for the game to complete (up to 15 seconds)
        start_time = time.time()
        while time.time() - start_time < 15:
            if len(self.server.received_moves) >= 2:
                break
            time.sleep(0.2)

        # Assertions
        self.assertTrue(self.server.auth_verified, "Authentication was not verified")
        self.assertIn("chall_123", self.server.accepted_challenges, "Challenge was not accepted")
        self.assertGreaterEqual(len(self.server.received_moves), 2,
                                f"Expected at least 2 moves sent, got {self.server.received_moves}")

        # Check move validity
        for move in self.server.received_moves:
            self.assertTrue(len(move) in [4, 5], f"Invalid UCI move format: {move}")

        # Clean shutdown
        self.adapter.stop()


if __name__ == "__main__":
    unittest.main(verbosity=2)
