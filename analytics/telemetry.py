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
    GamePhase, PHASE_LABELS, classify_move_quality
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

    def record_game_start(self, game_id: str, opponent: str = "",
                          rookie_color: str = "", time_control: str = "",
                          initial_fen: str = "startpos", my_clock_ms: int = 0,
                          opp_clock_ms: int = 0, moves: list[str] = None):
        """Enqueue a game-start event to initialize live tracking immediately."""
        if not self.enabled:
            return
        try:
            self._queue.put_nowait(("game_start", {
                "game_id": game_id,
                "opponent": opponent,
                "rookie_color": rookie_color,
                "time_control": time_control,
                "initial_fen": initial_fen,
                "my_clock_ms": my_clock_ms,
                "opp_clock_ms": opp_clock_ms,
                "moves": moves or [],
            }))
        except queue.Full:
            pass

    def record_state_update(self, game_id: str, moves: list[str] = None,
                            my_clock_ms: int = 0, opp_clock_ms: int = 0,
                            opponent: str = "", rookie_color: str = ""):
        """Enqueue state update (opponent move, clock update) to keep live board in sync."""
        if not self.enabled:
            return
        try:
            self._queue.put_nowait(("state_update", {
                "game_id": game_id,
                "moves": moves or [],
                "my_clock_ms": my_clock_ms,
                "opp_clock_ms": opp_clock_ms,
                "opponent": opponent,
                "rookie_color": rookie_color,
            }))
        except queue.Full:
            pass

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
                elif event_type == "game_start":
                    self._process_game_start(data)
                elif event_type == "state_update":
                    self._process_state_update(data)
                elif event_type == "game_end":
                    self._process_game_end(data)
            except Exception as e:
                logger.debug(f"Analytics worker error: {e}", exc_info=True)

    # ── Move Processing ──────────────────────────────────────────────────────

    def _process_game_start(self, data: dict):
        """Initialize live state when a game commences (even before moves occur)."""
        game_id = data.get("game_id", "")
        if not game_id:
            return
        gs = _GameState(
            game_id=game_id,
            pulse=MatchPulse(game_id=game_id, bar_width=self.bar_width),
        )
        gs.opponent = data.get("opponent", "")
        gs.rookie_color = data.get("rookie_color", "")
        gs.initial_fen = data.get("initial_fen", "startpos")
        gs.my_clock_ms = data.get("my_clock_ms", 0)
        gs.opp_clock_ms = data.get("opp_clock_ms", 0)
        gs.moves = data.get("moves", [])
        self._games[game_id] = gs
        self._write_live_state(gs, None, {}, status="started", current_moves=gs.moves)

    def _process_state_update(self, data: dict):
        """Update live game state with opponent moves and clock decrements."""
        game_id = data.get("game_id", "")
        if not game_id:
            return
        if game_id not in self._games:
            self._games[game_id] = _GameState(
                game_id=game_id,
                pulse=MatchPulse(game_id=game_id, bar_width=self.bar_width),
            )
        gs = self._games[game_id]
        if "moves" in data and data["moves"]:
            gs.moves = data["moves"]
        if "my_clock_ms" in data and data["my_clock_ms"]:
            gs.my_clock_ms = data["my_clock_ms"]
        if "opp_clock_ms" in data and data["opp_clock_ms"]:
            gs.opp_clock_ms = data["opp_clock_ms"]
        if "opponent" in data and data["opponent"]:
            gs.opponent = data["opponent"]
        if "rookie_color" in data and data["rookie_color"]:
            gs.rookie_color = data["rookie_color"]

        last_analysis = gs.move_analyses[-1] if gs.move_analyses else None
        last_event = gs.move_events[-1] if gs.move_events else None
        pulse_data = {"momentum": gs.pulse._compute_momentum()} if gs.pulse else {}
        self._write_live_state(gs, last_analysis, pulse_data, status="started", event=last_event, current_moves=gs.moves)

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
        if event.moves:
            gs.moves = event.moves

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
        gs.my_clock_ms = event.clock_remaining_ms
        gs.opp_clock_ms = event.opp_clock_ms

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
        self._write_live_state(gs, analysis, pulse_data, status="started", event=event, current_moves=event.moves)

    def _write_live_state(self, gs: '_GameState', analysis: Optional[MoveAnalysis], pulse_data: dict, status: str = "started", event: Optional[MoveEvent] = None, current_moves: Optional[list[str]] = None):
        try:
            live_path = os.path.join(os.path.dirname(__file__), "data", "live_game.json")
            os.makedirs(os.path.dirname(live_path), exist_ok=True)
            last_event = event or (gs.move_events[-1] if gs.move_events else None)
            moves_list = current_moves if current_moves is not None else (last_event.moves if last_event else gs.moves)

            iter_dicts = []
            if last_event and last_event.iterations:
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

            quality_counts = {"best": 0, "excellent": 0, "good": 0, "inaccuracy": 0, "mistake": 0, "blunder": 0}
            cpl_vals = []
            for a in gs.move_analyses:
                cpl = max(0, -a.eval_delta_cp) if a.eval_delta_cp is not None else 0
                cpl_vals.append(cpl)
                q = classify_move_quality(cpl)
                q_name = q.name.lower()
                if q_name in quality_counts:
                    quality_counts[q_name] += 1
            acpl = round(sum(cpl_vals) / len(cpl_vals), 1) if cpl_vals else 0.0

            payload = {
                "game_id": gs.game_id,
                "status": status,
                "ply": len(moves_list) if moves_list else (last_event.ply if last_event else 0),
                "bestmove": last_event.bestmove if last_event else (moves_list[-1] if moves_list else "—"),
                "depth": last_event.final_depth if last_event else 0,
                "score_cp": last_event.final_score_cp if last_event and last_event.final_score_cp is not None else 0,
                "is_mate": last_event.is_mate if last_event else False,
                "mate_in": last_event.mate_in if last_event else 0,
                "intent": analysis.intent.name if analysis and analysis.intent else "POSITIONAL",
                "intent_symbol": INTENT_SYMBOLS.get(analysis.intent, "🧩") if analysis and analysis.intent else "🧩",
                "intent_label": INTENT_LABELS.get(analysis.intent, "Positional") if analysis and analysis.intent else "Live Tournament",
                "intent_detail": analysis.intent_detail if analysis and analysis.intent_detail else f"Playing as {gs.rookie_color} vs @{gs.opponent}",
                "stopping_reason": analysis.stopping_reason.name if analysis and analysis.stopping_reason else "SEARCH_COMPLETE",
                "stopping_symbol": STOPPING_SYMBOLS.get(analysis.stopping_reason, "⏱️") if analysis and analysis.stopping_reason else "⏱️",
                "stopping_label": STOPPING_LABELS.get(analysis.stopping_reason, "Deep Search Active") if analysis and analysis.stopping_reason else "Deep Search Active",
                "stopping_detail": analysis.stopping_detail if analysis and analysis.stopping_detail else "Calculating best continuations...",
                "nodes": last_event.total_nodes if last_event else 0,
                "time_ms": last_event.total_time_ms if last_event else 0,
                "nps": last_event.nps if last_event else 0,
                "ebf": analysis.effective_branching_factor if analysis else 1.0,
                "pv": last_event.pv if last_event else [],
                "clock_remaining_ms": last_event.clock_remaining_ms if last_event else gs.my_clock_ms,
                "clock_increment_ms": last_event.clock_increment_ms if last_event else gs.my_inc_ms,
                "clock_health": analysis.clock_health if analysis else "Healthy",
                "phase": analysis.phase.name if analysis and analysis.phase else "OPENING",
                "momentum": pulse_data.get("momentum", "") if pulse_data else "",
                "eval_history": gs.pulse.eval_history if gs.pulse else [],
                "ply_history": gs.pulse.ply_history if gs.pulse else [],
                "latest_blunder": pulse_data.get("blunder_alert") if pulse_data else None,
                "critical_moments_count": len(gs.pulse.critical_moments) if gs.pulse else 0,
                "total_moves": len(gs.move_events),
                "opponent": (last_event.opponent if last_event and last_event.opponent else "") or gs.opponent,
                "rookie_color": (last_event.rookie_color if last_event and last_event.rookie_color else "") or gs.rookie_color,
                "moves": moves_list or [],
                "initial_fen": (last_event.initial_fen if last_event else "") or gs.initial_fen or "startpos",
                "opp_clock_ms": last_event.opp_clock_ms if last_event else gs.opp_clock_ms,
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
                curr["updated_at"] = time.time()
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
        self.moves: list[str] = []
        self.initial_fen: str = "startpos"
        self.my_clock_ms: int = 0
        self.my_inc_ms: int = 0
        self.opp_clock_ms: int = 0
