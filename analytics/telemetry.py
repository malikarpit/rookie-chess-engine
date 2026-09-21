#!/usr/bin/env python3
"""
telemetry.py — Asynchronous Event Bus & Analytics Engine (Level 1).

The foundation layer of the analytics system. Receives raw move events
from the Lichess adapter via a non-blocking queue, dispatches them to
all higher-level analytics modules, and coordinates game lifecycle.

ZERO ENGINE STRAIN: All processing happens on a separate daemon thread.
The queue.put_nowait() call takes < 1 microsecond and never blocks.
"""

import os
import json
import queue
import threading
import time
import logging
from typing import Optional

from analytics.constants import (
    INTENT_SYMBOLS, INTENT_LABELS, STOPPING_SYMBOLS, STOPPING_LABELS,
    GamePhase, PHASE_LABELS
)
from analytics.models import MoveEvent, MoveAnalysis, IterationInfo, GameRecord, CriticalMoment
from analytics.explainer import MoveExplainer
from analytics.match_pulse import MatchPulse
from analytics.report_generator import ReportGenerator
from analytics.pgn_exporter import PGNExporter
from analytics.career_tracker import CareerTracker

logger = logging.getLogger("Analytics")


# Sentinel value to signal the worker thread to shut down
_SHUTDOWN = object()


class AnalyticsEngine:
    """
    Main analytics engine. Runs asynchronously on a daemon thread.

    Usage in lichess_adapter.py:
        analytics = AnalyticsEngine(config)
        analytics.start()
        # On each move:
        analytics.record_move(game_id=..., ply=..., bestmove=..., ...)
        # On game end:
        analytics.record_game_end(game_id=..., result=..., ...)
        # On shutdown:
        analytics.stop()
    """

    def __init__(self, config: dict = None):
        config = config or {}
        self.enabled = config.get("enabled", True)

        # Terminal output configuration
        card_config = config.get("terminal_cards", {})
        self.show_cards = card_config.get("enabled", True)
        self.compact_mode = card_config.get("compact_mode", False)

        # Blunder radar configuration
        blunder_config = config.get("blunder_radar", {})
        self.show_blunders = blunder_config.get("enabled", True)

        # Advantage bar
        bar_config = config.get("advantage_bar", {})
        self.show_advantage_bar = bar_config.get("enabled", False)
        self.bar_width = bar_config.get("width", 60)

        # Post-game report configuration
        report_config = config.get("post_game_report", {})
        self.save_markdown = report_config.get("save_markdown", True)
        self.save_pgn = report_config.get("save_pgn", True)
        self.print_summary = report_config.get("print_summary", True)
        self.reports_dir = report_config.get("reports_dir", "analytics/reports")

        # Career tracking configuration
        career_config = config.get("career_tracking", {})
        self.track_career = career_config.get("enabled", True)
        self.ledger_path = career_config.get("ledger_path",
                                              "analytics/data/career_ledger.jsonl")

        # Internal components
        self._queue: queue.Queue = queue.Queue(maxsize=512)
        self._worker_thread: Optional[threading.Thread] = None
        self._explainer = MoveExplainer()
        self._report_gen = ReportGenerator(self.reports_dir)
        self._pgn_exporter = PGNExporter(self.reports_dir)
        self._career_tracker = CareerTracker(self.ledger_path)

        # Per-game state tracking
        self._games: dict[str, _GameState] = {}

    def start(self):
        """Start the analytics worker thread."""
        if not self.enabled:
            logger.info("Analytics engine disabled by configuration.")
            return
        self._worker_thread = threading.Thread(
            target=self._worker_loop,
            name="AnalyticsWorker",
            daemon=True,
        )
        self._worker_thread.start()
        logger.info("Analytics engine started (async worker thread).")

    def stop(self):
        """Signal the worker thread to shut down gracefully."""
        if not self.enabled or not self._worker_thread:
            return
        try:
            self._queue.put_nowait(_SHUTDOWN)
        except queue.Full:
            pass
        self._worker_thread.join(timeout=3.0)
        logger.info("Analytics engine stopped.")

    # ── Public API (non-blocking, fire-and-forget) ───────────────────────────

    def record_move(self, game_id: str, ply: int, bestmove: str,
                    depth: int = 0, score_cp: Optional[int] = None,
                    is_mate: bool = False, mate_in: int = 0,
                    nodes: int = 0, time_ms: int = 0, nps: int = 0,
                    pv: list[str] = None,
                    iterations: list[dict] = None,
                    clock_remaining_ms: int = 0, clock_increment_ms: int = 0,
                    opponent_last_move: Optional[str] = None,
                    moves: list[str] = None,
                    opponent: str = "",
                    rookie_color: str = "",
                    opp_clock_ms: int = 0,
                    initial_fen: str = "startpos"):
        """Enqueue a move event for async processing. Returns immediately."""
        if not self.enabled:
            return

        # Build iteration info list
        iter_list = []
        if iterations:
            for it in iterations:
                iter_list.append(IterationInfo(
                    depth=it.get("depth", 0),
                    score_cp=it.get("score_cp"),
                    is_mate=it.get("is_mate", False),
                    mate_in=it.get("mate_in", 0),
                    nodes=it.get("nodes", 0),
                    time_ms=it.get("time_ms", 0),
                    nps=it.get("nps", 0),
                    pv=it.get("pv", []),
                ))

        event = MoveEvent(
            game_id=game_id,
            ply=ply,
            bestmove=bestmove,
            final_depth=depth,
            final_score_cp=score_cp,
            is_mate=is_mate,
            mate_in=mate_in,
            total_nodes=nodes,
            total_time_ms=time_ms,
            nps=nps,
            pv=pv or [],
            iterations=iter_list,
            clock_remaining_ms=clock_remaining_ms,
            clock_increment_ms=clock_increment_ms,
            opponent_last_move=opponent_last_move,
            moves=moves or [],
            opponent=opponent,
            rookie_color=rookie_color,
            opp_clock_ms=opp_clock_ms,
            initial_fen=initial_fen,
        )

        try:
            self._queue.put_nowait(("move", event))
        except queue.Full:
            pass  # Silently drop if queue is full — zero engine impact

    def record_game_end(self, game_id: str, result: str = "",
                        opponent: str = "", time_control: str = "",
                        rookie_color: str = "", winner: str = ""):
        """Enqueue a game-end event for async report generation."""
        if not self.enabled:
            return
        try:
            self._queue.put_nowait(("game_end", {
                "game_id": game_id,
                "result": result,
                "opponent": opponent,
                "time_control": time_control,
                "rookie_color": rookie_color,
                "winner": winner,
            }))
        except queue.Full:
            pass

    # ── Worker Thread ────────────────────────────────────────────────────────

    def _worker_loop(self):
        """Main event processing loop running on the daemon thread."""
        while True:
            try:
                item = self._queue.get(timeout=1.0)
            except queue.Empty:
                continue

            if item is _SHUTDOWN:
                break

            try:
                event_type, data = item
                if event_type == "move":
                    self._process_move(data)
                elif event_type == "game_end":
                    self._process_game_end(data)
            except Exception as e:
                logger.debug(f"Analytics worker error: {e}", exc_info=True)

    # ── Move Processing ──────────────────────────────────────────────────────

    def _process_move(self, event: MoveEvent):
        """Process a single move event through all analytics levels."""
        game_id = event.game_id

        # Initialize game state if needed
        if game_id not in self._games:
            self._games[game_id] = _GameState(
                game_id=game_id,
                pulse=MatchPulse(game_id=game_id, bar_width=self.bar_width),
            )
        gs = self._games[game_id]
        if event.opponent:
            gs.opponent = event.opponent
        if event.rookie_color:
            gs.rookie_color = event.rookie_color

        # Get previous score for delta calculation
        prev_score = gs.last_score_cp

        # Level 2: Move Explainability
        analysis = self._explainer.analyze(
            event, prev_score_cp=prev_score,
            estimated_piece_count=gs.pulse.estimated_piece_count,
        )
        gs.move_analyses.append(analysis)

        # Level 3: Match Pulse
        pulse_data = gs.pulse.update(event, prev_score_cp=prev_score)

        # Store current score for next delta
        gs.last_score_cp = event.final_score_cp
        gs.move_events.append(event)

        # ── Terminal Output ──────────────────────────────────────────────

        # Print decision card or compact line
        if self.show_cards:
            if self.compact_mode:
                print(self._explainer.format_compact_line(analysis), flush=True)
            else:
                print(self._explainer.format_terminal_card(analysis), flush=True)

        # Print blunder alert
        if self.show_blunders and pulse_data.get("blunder_alert"):
            print(gs.pulse.format_blunder_alert(pulse_data["blunder_alert"]), flush=True)

        # Print advantage bar (optional, can be verbose)
        if self.show_advantage_bar and pulse_data.get("advantage_bar"):
            print(pulse_data["advantage_bar"], flush=True)

        # Write lightweight live snapshot for external dashboards/monitors (< 0.2ms)
        self._write_live_state(gs, analysis, pulse_data, status="started")

    def _write_live_state(self, gs: '_GameState', analysis: MoveAnalysis, pulse_data: dict, status: str = "started"):
        try:
            live_path = os.path.join(os.path.dirname(__file__), "data", "live_game.json")
            os.makedirs(os.path.dirname(live_path), exist_ok=True)
            iter_dicts = [
                {
                    "depth": it.depth,
                    "score_cp": it.score_cp,
                    "score_display": it.score_display,
                    "is_mate": it.is_mate,
                    "mate_in": it.mate_in,
                    "nodes": it.nodes,
                    "time_ms": it.time_ms,
                    "nps": it.nps,
                    "pv": it.pv,
                }
                for it in last_event.iterations
            ]
            quality_counts = {
                "best": sum(1 for a in gs.move_analyses if a.quality.name == "BEST"),
                "excellent": sum(1 for a in gs.move_analyses if a.quality.name == "EXCELLENT"),
                "good": sum(1 for a in gs.move_analyses if a.quality.name == "GOOD"),
                "inaccuracy": sum(1 for a in gs.move_analyses if a.quality.name == "INACCURACY"),
                "mistake": sum(1 for a in gs.move_analyses if a.quality.name == "MISTAKE"),
                "blunder": sum(1 for a in gs.move_analyses if a.quality.name == "BLUNDER"),
            }
            cpl_vals = [a.centipawn_loss for a in gs.move_analyses if a.centipawn_loss is not None]
            acpl = round(sum(cpl_vals) / len(cpl_vals), 1) if cpl_vals else 0.0

            payload = {
                "game_id": gs.game_id,
                "status": status,
                "ply": last_event.ply,
                "bestmove": last_event.bestmove,
                "depth": last_event.final_depth,
                "score_cp": last_event.final_score_cp,
                "is_mate": last_event.is_mate,
                "mate_in": last_event.mate_in,
                "intent": analysis.intent.name,
                "intent_symbol": INTENT_SYMBOLS.get(analysis.intent, ""),
                "intent_label": INTENT_LABELS.get(analysis.intent, ""),
                "intent_detail": analysis.intent_detail,
                "stopping_reason": analysis.stopping_reason.name,
                "stopping_symbol": STOPPING_SYMBOLS.get(analysis.stopping_reason, ""),
                "stopping_label": STOPPING_LABELS.get(analysis.stopping_reason, ""),
                "stopping_detail": analysis.stopping_detail,
                "nodes": last_event.total_nodes,
                "time_ms": last_event.total_time_ms,
                "nps": last_event.nps,
                "ebf": analysis.effective_branching_factor,
                "pv": last_event.pv,
                "clock_remaining_ms": last_event.clock_remaining_ms,
                "clock_increment_ms": last_event.clock_increment_ms,
                "clock_health": analysis.clock_health,
                "phase": analysis.phase.name,
                "momentum": pulse_data.get("momentum", ""),
                "eval_history": gs.pulse.eval_history,
                "ply_history": gs.pulse.ply_history,
                "latest_blunder": pulse_data.get("blunder_alert"),
                "critical_moments_count": len(gs.pulse.critical_moments),
                "total_moves": len(gs.move_events),
                "opponent": last_event.opponent or gs.opponent,
                "rookie_color": last_event.rookie_color or gs.rookie_color,
                "moves": last_event.moves,
                "initial_fen": last_event.initial_fen,
                "opp_clock_ms": last_event.opp_clock_ms,
                "iterations": iter_dicts,
                "quality_counts": quality_counts,
                "current_acpl": acpl,
                "updated_at": time.time(),
            }
            with open(live_path, "w", encoding="utf-8") as f:
                json.dump(payload, f, indent=2)
        except Exception as e:
            logger.debug(f"Could not write live_game.json: {e}")

    # ── Game End Processing ──────────────────────────────────────────────────

    def _process_game_end(self, data: dict):
        """Finalize a game: generate reports, update career ledger."""
        game_id = data.get("game_id", "")
        gs = self._games.pop(game_id, None)
        if not gs:
            logger.debug(f"No analytics state for game {game_id}")
            return

        # Build GameRecord
        record = GameRecord(
            game_id=game_id,
            opponent=data.get("opponent", ""),
            time_control=data.get("time_control", ""),
            result=data.get("result", ""),
            winner=data.get("winner", ""),
            rookie_color=data.get("rookie_color", ""),
            total_plies=len(gs.move_events) * 2 if gs.move_events else 0,
            move_events=gs.move_events,
            move_analyses=gs.move_analyses,
            critical_moments=gs.pulse.critical_moments,
            end_time=time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        )

        # Compute total plies from actual ply numbers
        if gs.move_events:
            record.total_plies = max(e.ply for e in gs.move_events) + 1

        # Compute aggregate stats
        depths = [e.final_depth for e in gs.move_events if e.final_depth > 0]
        nps_vals = [e.nps for e in gs.move_events if e.nps > 0]
        record.avg_depth = sum(depths) / len(depths) if depths else 0
        record.avg_nps = int(sum(nps_vals) / len(nps_vals)) if nps_vals else 0

        # Final clock
        if gs.move_events:
            record.final_clock_ms = gs.move_events[-1].clock_remaining_ms

        # Level 4: Post-game report
        if self.save_markdown:
            report = self._report_gen.generate(record)
            if self.print_summary:
                print(self._report_gen.format_terminal_summary(record), flush=True)

        if self.save_pgn:
            self._pgn_exporter.export(record)

        # Level 5: Career tracking
        if self.track_career:
            self._career_tracker.record_game(record)
            print(self._career_tracker.get_summary(), flush=True)

        # Update live_game.json to finished
        try:
            live_path = os.path.join(os.path.dirname(__file__), "data", "live_game.json")
            if os.path.isfile(live_path):
                with open(live_path, "r", encoding="utf-8") as f:
                    curr = json.load(f)
                curr["status"] = data.get("result", "finished")
                curr["result"] = data.get("result", "")
                with open(live_path, "w", encoding="utf-8") as f:
                    json.dump(curr, f, indent=2)
        except Exception:
            pass


class _GameState:
    """Internal per-game tracking state."""

    def __init__(self, game_id: str, pulse: MatchPulse):
        self.game_id = game_id
        self.pulse = pulse
        self.move_events: list[MoveEvent] = []
        self.move_analyses: list[MoveAnalysis] = []
        self.last_score_cp: Optional[int] = None
        self.opponent: str = ""
        self.rookie_color: str = ""
