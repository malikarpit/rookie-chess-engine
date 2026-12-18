#!/usr/bin/env python3
"""
test_analytics.py — Comprehensive Unit & Integration Tests for Analytics Suite.

Verifies:
  1. Models & Data Classes
  2. Level 1: Async Event Bus & Telemetry Pipeline
  3. Level 2: Intent Classification & Depth Reasoner
  4. Level 3: Match Pulse, Advantage Bar, Blunder Radar & Momentum
  5. Level 4: Report Generator (ACPL, Accuracy %, Markdown) & PGN Exporter
  6. Level 5: Career Tracker & Weakness Radar
"""

import os
import sys
import json
import time
import shutil
import tempfile
import unittest

# Ensure project root is in sys.path
repo_root = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if repo_root not in sys.path:
    sys.path.insert(0, repo_root)

from analytics.constants import (
    MoveIntent, StoppingReason, MoveQuality, GamePhase, Advantage,
    classify_advantage, classify_move_quality,
    BLUNDER_THRESHOLD_CP, MISTAKE_THRESHOLD_CP, INACCURACY_THRESHOLD_CP,
)
from analytics.models import (
    IterationInfo, MoveEvent, MoveAnalysis, MoveQualityResult,
    CriticalMoment, PhaseStats, GameRecord,
)
from analytics.explainer import MoveExplainer
from analytics.match_pulse import MatchPulse
from analytics.report_generator import ReportGenerator
from analytics.pgn_exporter import PGNExporter
from analytics.career_tracker import CareerTracker
from analytics.telemetry import AnalyticsEngine


class TestModels(unittest.TestCase):
    """Test data class construction, default values, and computed properties."""

    def test_iteration_info(self):
        it = IterationInfo(depth=8, score_cp=150, nodes=10000, time_ms=100, nps=100000, pv=["e2e4", "e7e5"])
        self.assertEqual(it.depth, 8)
        self.assertEqual(it.score_display, "+1.50")

        it_mate = IterationInfo(depth=5, is_mate=True, mate_in=3)
        self.assertEqual(it_mate.score_display, "M3")

    def test_move_event_properties(self):
        book_event = MoveEvent(
            game_id="game1", ply=4, bestmove="e2e4",
            final_depth=1, total_nodes=1, total_time_ms=0
        )
        self.assertTrue(book_event.is_book_move)
        self.assertFalse(book_event.is_forced_move)

        forced_event = MoveEvent(
            game_id="game1", ply=30, bestmove="e1f1",
            final_depth=1, total_nodes=1, total_time_ms=0
        )
        self.assertFalse(forced_event.is_book_move)
        self.assertTrue(forced_event.is_forced_move)

    def test_game_record_to_career_dict(self):
        rec = GameRecord(
            game_id="XYZ123",
            opponent="TestBot",
            time_control="3+0",
            result="1-0",
            rookie_color="white",
            total_plies=40,
            acpl=15.5,
            accuracy_pct=92.3,
            avg_depth=12.0,
            avg_nps=500000,
            time_used_pct=85.0,
            final_clock_ms=25000,
        )
        cd = rec.to_career_dict()
        self.assertEqual(cd["game_id"], "XYZ123")
        self.assertEqual(cd["opponent"], "TestBot")
        self.assertEqual(cd["result"], "1-0")
        self.assertEqual(cd["acpl"], 15.5)
        self.assertEqual(cd["accuracy_pct"], 92.3)


class TestExplainer(unittest.TestCase):
    """Test Level 2: Move Intent & Stopping Reason Inference."""

    def setUp(self):
        self.explainer = MoveExplainer()

    def test_intent_book_move(self):
        event = MoveEvent(ply=2, bestmove="e2e4", final_depth=1, total_nodes=1, total_time_ms=0)
        analysis = self.explainer.analyze(event)
        self.assertEqual(analysis.intent, MoveIntent.BOOK_THEORY)
        self.assertEqual(analysis.stopping_reason, StoppingReason.BOOK_HIT)

    def test_intent_forced_reply(self):
        event = MoveEvent(ply=32, bestmove="g8h8", final_depth=1, total_nodes=1, total_time_ms=0)
        analysis = self.explainer.analyze(event)
        self.assertEqual(analysis.intent, MoveIntent.FORCED_REPLY)
        self.assertEqual(analysis.stopping_reason, StoppingReason.SINGLE_LEGAL)

    def test_intent_mate_announced(self):
        event = MoveEvent(ply=40, bestmove="d1h5", final_depth=6, is_mate=True, mate_in=2)
        analysis = self.explainer.analyze(event)
        self.assertEqual(analysis.intent, MoveIntent.MATE_ANNOUNCED)
        self.assertEqual(analysis.stopping_reason, StoppingReason.MATE_FOUND)

    def test_intent_king_safety_castling(self):
        event = MoveEvent(ply=12, bestmove="e1g1", final_depth=8, final_score_cp=50, total_time_ms=200)
        analysis = self.explainer.analyze(event)
        self.assertEqual(analysis.intent, MoveIntent.KING_SAFETY)

    def test_intent_tactical_strike(self):
        event = MoveEvent(ply=24, bestmove="c3d5", final_depth=10, final_score_cp=250, total_time_ms=500)
        analysis = self.explainer.analyze(event, prev_score_cp=100)
        self.assertEqual(analysis.intent, MoveIntent.TACTICAL_STRIKE)

    def test_intent_defensive_retreat(self):
        event = MoveEvent(ply=24, bestmove="f3e1", final_depth=10, final_score_cp=-50, total_time_ms=500)
        analysis = self.explainer.analyze(event, prev_score_cp=120)
        self.assertEqual(analysis.intent, MoveIntent.DEFENSIVE_RETREAT)

    def test_intent_endgame_mopup(self):
        event = MoveEvent(ply=60, bestmove="d4e5", final_depth=12, final_score_cp=600, total_time_ms=300)
        analysis = self.explainer.analyze(event, prev_score_cp=580, estimated_piece_count=6)
        self.assertEqual(analysis.intent, MoveIntent.ENDGAME_MOPUP)

    def test_stopping_reason_emergency_scramble(self):
        event = MoveEvent(
            ply=50, bestmove="a2a3", final_depth=4,
            total_time_ms=30, clock_remaining_ms=3000
        )
        analysis = self.explainer.analyze(event)
        self.assertEqual(analysis.stopping_reason, StoppingReason.EMERGENCY_SCRAMBLE)

    def test_stopping_reason_stable_consensus(self):
        iters = [
            IterationInfo(depth=6, score_cp=100, nodes=1000, time_ms=50, pv=["d2d4"]),
            IterationInfo(depth=7, score_cp=105, nodes=2500, time_ms=120, pv=["d2d4"]),
            IterationInfo(depth=8, score_cp=102, nodes=6000, time_ms=280, pv=["d2d4"]),
            IterationInfo(depth=9, score_cp=104, nodes=15000, time_ms=650, pv=["d2d4"]),
        ]
        event = MoveEvent(
            ply=20, bestmove="d2d4", final_depth=9, final_score_cp=104,
            total_nodes=15000, total_time_ms=650, iterations=iters,
            clock_remaining_ms=60000
        )
        analysis = self.explainer.analyze(event)
        self.assertEqual(analysis.stopping_reason, StoppingReason.STABLE_CONSENSUS)

    def test_stopping_reason_panic_extension(self):
        iters = [
            IterationInfo(depth=6, score_cp=50, nodes=1000, time_ms=50, pv=["e2e4"]),
            IterationInfo(depth=7, score_cp=-150, nodes=5000, time_ms=2500, pv=["c2c4"]),
        ]
        event = MoveEvent(
            ply=20, bestmove="c2c4", final_depth=7, final_score_cp=-150,
            total_nodes=5000, total_time_ms=2500, iterations=iters,
            clock_remaining_ms=10000  # time_ms (2500) > 10000 * 0.15 (1500)
        )
        analysis = self.explainer.analyze(event)
        self.assertEqual(analysis.stopping_reason, StoppingReason.PANIC_EXTENSION)

    def test_formatting_card_and_compact(self):
        event = MoveEvent(
            game_id="test_game", ply=16, bestmove="g1f3", final_depth=10,
            final_score_cp=45, total_nodes=120000, total_time_ms=450,
            nps=266666, pv=["g1f3", "d7d5", "d2d4"],
            clock_remaining_ms=45000, clock_increment_ms=1000,
        )
        analysis = self.explainer.analyze(event)
        card = self.explainer.format_terminal_card(analysis)
        self.assertIn("g1f3", card)
        self.assertIn("Depth 10", card)

        compact = self.explainer.format_compact_line(analysis)
        self.assertIn("g1f3", compact)
        self.assertIn("D10", compact)


class TestMatchPulse(unittest.TestCase):
    """Test Level 3: Live Advantage Bar, Opponent Blunder Detection, Momentum."""

    def test_advantage_bar(self):
        pulse = MatchPulse(bar_width=40)
        bar_decisive = pulse.render_advantage_bar(350)
        self.assertIn("█", bar_decisive)
        self.assertIn("Decisive Advantage", bar_decisive)

        bar_winning = pulse.render_advantage_bar(750)
        self.assertIn("White Winning", bar_winning)

        bar_black = pulse.render_advantage_bar(-350)
        self.assertIn("Decisive Advantage", bar_black)

        bar_equal = pulse.render_advantage_bar(10)
        self.assertIn("Equal", bar_equal)

    def test_opponent_blunder_detection(self):
        pulse = MatchPulse()
        # Ply 10: Rookie moves, eval is +50
        event1 = MoveEvent(ply=10, final_score_cp=50, bestmove="e2e4")
        pulse.update(event1)

        # Ply 12: Opponent made a blunder, eval jumped to +380 (+330 gain for Rookie)
        event2 = MoveEvent(ply=12, final_score_cp=380, bestmove="d1h5", opponent_last_move="f7f6")
        res = pulse.update(event2, prev_score_cp=50)

        self.assertIsNotNone(res["blunder_alert"])
        self.assertEqual(res["blunder_alert"]["severity"], "💥 Blunder (??)")
        self.assertEqual(res["blunder_alert"]["classification"], "💥 Blunder (??)")
        self.assertEqual(res["blunder_alert"]["swing_cp"], 330)
        self.assertEqual(len(pulse.critical_moments), 1)

    def test_momentum_tracker(self):
        pulse = MatchPulse()
        # Feed improving evals: 0, 50, 100, 160, 220, 280
        for i, sc in enumerate([0, 50, 100, 160, 220, 280]):
            ev = MoveEvent(ply=i * 2, final_score_cp=sc)
            res = pulse.update(ev)

        self.assertIn("Surging", res["momentum"])


class TestReportGenerator(unittest.TestCase):
    """Test Level 4: ACPL, Accuracy %, Post-Game Markdown & Terminal Report."""

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp()
        self.generator = ReportGenerator(reports_dir=self.temp_dir)

    def tearDown(self):
        shutil.rmtree(self.temp_dir, ignore_errors=True)

    def test_acpl_and_accuracy_formula(self):
        # ACPL 0 -> 100%
        self.assertEqual(ReportGenerator._acpl_to_accuracy(0.0), 100.0)
        # ACPL 5 -> ~80%
        acc5 = ReportGenerator._acpl_to_accuracy(5.0)
        self.assertTrue(75.0 <= acc5 <= 85.0)
        # ACPL 15 -> ~50.5%
        acc15 = ReportGenerator._acpl_to_accuracy(15.0)
        self.assertTrue(45.0 <= acc15 <= 55.0)
        # Large ACPL -> 0%
        self.assertEqual(ReportGenerator._acpl_to_accuracy(500.0), 0.0)

    def test_report_generation_and_saving(self):
        events = [
            MoveEvent(ply=2, bestmove="e2e4", final_depth=1, total_nodes=1, total_time_ms=0, final_score_cp=20),
            MoveEvent(ply=4, bestmove="g1f3", final_depth=8, total_nodes=5000, total_time_ms=200, final_score_cp=25),
            MoveEvent(ply=6, bestmove="f1c4", final_depth=9, total_nodes=12000, total_time_ms=350, final_score_cp=40),
            MoveEvent(ply=8, bestmove="d2d3", final_depth=10, total_nodes=25000, total_time_ms=500, final_score_cp=35),
        ]
        rec = GameRecord(
            game_id="TEST01",
            opponent="OpponentGM",
            time_control="3+0",
            result="1-0",
            rookie_color="white",
            move_events=events,
        )

        md = self.generator.generate(rec)
        self.assertIn("Rookie Post-Game Analysis: Game TEST01", md)
        self.assertIn("OpponentGM", md)
        self.assertIn("Accuracy", md)

        report_file = os.path.join(self.temp_dir, "game_TEST01.md")
        self.assertTrue(os.path.isfile(report_file))

        summary = self.generator.format_terminal_summary(rec)
        self.assertIn("POST-GAME ANALYSIS SUMMARY", summary)
        self.assertIn("Accuracy", summary)


class TestPGNExporter(unittest.TestCase):
    """Test Level 4: Annotated PGN Generation."""

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp()
        self.exporter = PGNExporter(reports_dir=self.temp_dir)

    def tearDown(self):
        shutil.rmtree(self.temp_dir, ignore_errors=True)

    def test_pgn_export(self):
        events = [
            MoveEvent(ply=0, bestmove="e2e4", final_score_cp=20, clock_remaining_ms=179000),
            MoveEvent(ply=2, bestmove="g1f3", final_score_cp=35, clock_remaining_ms=176000),
        ]
        rec = GameRecord(
            game_id="PGN01",
            opponent="Challenger",
            time_control="3+0",
            result="1-0",
            rookie_color="white",
            total_plies=4,
            move_events=events,
        )

        pgn_text = self.exporter.export(rec)
        self.assertIn('[Event "Lichess Game"]', pgn_text)
        self.assertIn('[White "Rooky01"]', pgn_text)
        self.assertIn('[Black "Challenger"]', pgn_text)
        self.assertIn("[%eval +0.20]", pgn_text)
        self.assertIn("[%clk 2:59]", pgn_text)

        pgn_file = os.path.join(self.temp_dir, "game_PGN01.pgn")
        self.assertTrue(os.path.isfile(pgn_file))


class TestCareerTracker(unittest.TestCase):
    """Test Level 5: Career Ledger, Summary & Weakness Radar."""

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp()
        self.ledger_file = os.path.join(self.temp_dir, "test_ledger.jsonl")
        self.tracker = CareerTracker(ledger_path=self.ledger_file)

    def tearDown(self):
        shutil.rmtree(self.temp_dir, ignore_errors=True)

    def test_record_and_summary(self):
        rec1 = GameRecord(
            game_id="G1", opponent="BotA", time_control="3+0", result="1-0",
            rookie_color="white", total_plies=30, acpl=12.0, accuracy_pct=95.0,
            opening_name="Sicilian Defense", opening_eco="B20"
        )
        rec2 = GameRecord(
            game_id="G2", opponent="BotB", time_control="3+0", result="0-1",
            rookie_color="black", total_plies=45, acpl=28.0, accuracy_pct=82.0,
            opening_name="Ruy Lopez", opening_eco="C60", final_clock_ms=2000
        )
        self.tracker.record_game(rec1)
        self.tracker.record_game(rec2)

        ledger = self.tracker.load_ledger()
        self.assertEqual(len(ledger), 2)
        self.assertEqual(ledger[0]["game_id"], "G1")
        self.assertEqual(ledger[1]["game_id"], "G2")

        summary = self.tracker.get_summary()
        self.assertIn("ROOKIE CAREER STATISTICS", summary)
        self.assertIn("Games Played", summary)

    def test_weakness_radar_time_trouble(self):
        # 3 losses with low clock
        for i in range(3):
            rec = GameRecord(
                game_id=f"TT_{i}", opponent="SpeedBot", time_control="1+0", result="0-1",
                final_clock_ms=1500, acpl=35.0,
            )
            self.tracker.record_game(rec)

        weaknesses = self.tracker.identify_weaknesses()
        self.assertTrue(any("Time trouble" in w for w in weaknesses))


class TestTelemetryLifecycle(unittest.TestCase):
    """Test Level 1: Async Event Bus & Engine Lifecycle (zero engine impact)."""

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp()
        self.cfg = {
            "enabled": True,
            "terminal_cards": {"enabled": False},  # quiet during tests
            "advantage_bar": {"enabled": False},
            "post_game_report": {
                "enabled": True,
                "save_markdown": True,
                "save_pgn": True,
                "print_summary": False,
                "reports_dir": os.path.join(self.temp_dir, "reports"),
            },
            "career_tracking": {
                "enabled": True,
                "ledger_path": os.path.join(self.temp_dir, "career.jsonl"),
            },
        }
        self.engine = AnalyticsEngine(self.cfg)

    def tearDown(self):
        self.engine.stop()
        shutil.rmtree(self.temp_dir, ignore_errors=True)

    def test_engine_start_stop(self):
        self.engine.start()
        self.assertTrue(self.engine._worker_thread.is_alive())
        self.engine.stop()
        self.assertFalse(self.engine._worker_thread.is_alive())

    def test_full_game_telemetry_flow(self):
        self.engine.start()

        # Simulate 3 moves
        self.engine.record_move(
            game_id="ASYNC_G1", ply=0, bestmove="e2e4",
            depth=1, score_cp=20, nodes=1, time_ms=0
        )
        self.engine.record_move(
            game_id="ASYNC_G1", ply=2, bestmove="g1f3",
            depth=8, score_cp=35, nodes=6000, time_ms=150,
            pv=["g1f3", "d7d5"]
        )
        self.engine.record_move(
            game_id="ASYNC_G1", ply=4, bestmove="d2d4",
            depth=9, score_cp=50, nodes=18000, time_ms=300,
            pv=["d2d4", "e7e6"]
        )

        # End game
        self.engine.record_game_end(
            game_id="ASYNC_G1",
            result="1-0",
            opponent="TestRival",
            time_control="3+0",
            rookie_color="white",
        )

        # Allow worker thread time to process
        time.sleep(0.5)

        # Verify artifacts written
        report_file = os.path.join(self.temp_dir, "reports", "game_ASYNC_G1.md")
        pgn_file = os.path.join(self.temp_dir, "reports", "game_ASYNC_G1.pgn")
        ledger_file = os.path.join(self.temp_dir, "career.jsonl")

        self.assertTrue(os.path.isfile(report_file), f"Missing report {report_file}")
        self.assertTrue(os.path.isfile(pgn_file), f"Missing pgn {pgn_file}")
        self.assertTrue(os.path.isfile(ledger_file), f"Missing ledger {ledger_file}")

        self.engine.stop()

    def test_live_game_lifecycle_snapshots(self):
        """Verifies live_game.json updates throughout the game lifecycle (start, state, move, end)."""
        live_json = os.path.join(repo_root, "analytics", "data", "live_game.json")
        self.engine.start()

        # 1. Game Start
        self.engine.record_game_start(
            game_id="LIVE_TEST_99",
            opponent="MagnusBot",
            rookie_color="black",
            time_control="3+2",
            my_clock_ms=180000,
            opp_clock_ms=180000,
        )
        time.sleep(0.3)
        self.assertTrue(os.path.isfile(live_json))
        with open(live_json, "r", encoding="utf-8") as f:
            d = json.load(f)
        self.assertEqual(d.get("game_id"), "LIVE_TEST_99")
        self.assertEqual(d.get("status"), "started")
        self.assertEqual(d.get("opponent"), "MagnusBot")
        self.assertEqual(d.get("rookie_color"), "black")

        # 2. Opponent plays e2e4 (state update before Rookie responds)
        self.engine.record_state_update(
            game_id="LIVE_TEST_99",
            moves=["e2e4"],
            opp_clock_ms=178000,
        )
        time.sleep(0.3)
        with open(live_json, "r", encoding="utf-8") as f:
            d = json.load(f)
        self.assertEqual(d.get("moves"), ["e2e4"])
        self.assertEqual(d.get("ply"), 1)

        # 3. Rookie responds with c7c5 (move event)
        self.engine.record_move(
            game_id="LIVE_TEST_99",
            ply=2,
            bestmove="c7c5",
            depth=12,
            score_cp=15,
            nodes=50000,
            time_ms=250,
            nps=200000,
            pv=["c7c5", "g1f3"],
            moves=["e2e4", "c7c5"],
            opponent="MagnusBot",
            rookie_color="black",
            clock_remaining_ms=179500,
            opp_clock_ms=178000,
        )
        time.sleep(0.3)
        with open(live_json, "r", encoding="utf-8") as f:
            d = json.load(f)
        self.assertEqual(d.get("bestmove"), "c7c5")
        self.assertEqual(d.get("depth"), 12)
        self.assertEqual(d.get("score_cp"), 15)
        self.assertEqual(d.get("moves"), ["e2e4", "c7c5"])

        # 4. Game End
        self.engine.record_game_end(
            game_id="LIVE_TEST_99",
            result="0-1",
            winner="black",
            opponent="MagnusBot",
            rookie_color="black",
        )
        time.sleep(0.3)
        with open(live_json, "r", encoding="utf-8") as f:
            d = json.load(f)
        self.assertIn(d.get("status"), ("0-1", "finished"))

        self.engine.stop()


if __name__ == "__main__":
    unittest.main(verbosity=2)
