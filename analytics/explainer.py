#!/usr/bin/env python3
"""
explainer.py — Move Intent Classifier & Depth Stopping Reasoner (Level 2).

Transforms raw UCI telemetry into human-understandable explanations:
  1. WHY was this move chosen (intent classification)
  2. WHY did the engine stop at this depth (stopping reason inference)
  3. Formatted terminal decision cards
"""

import math
from analytics.constants import (
    MoveIntent, StoppingReason, GamePhase,
    INTENT_SYMBOLS, INTENT_LABELS,
    STOPPING_SYMBOLS, STOPPING_LABELS,
    CASTLING_MOVES, CARD_WIDTH,
    STABLE_CONSENSUS_MIN_DEPTHS, SCORE_VOLATILITY_THRESHOLD,
    DEFAULT_BRANCHING_FACTOR,
    CLOCK_CRITICAL_MS, CLOCK_LOW_MS, CLOCK_HEALTHY_MS,
    OPENING_MAX_PLY, ENDGAME_PIECE_THRESHOLD,
    classify_advantage, ADVANTAGE_LABELS,
)
from analytics.models import MoveEvent, MoveAnalysis, IterationInfo


class MoveExplainer:
    """Classifies move intent, infers depth stopping reason, and formats terminal output."""

    def analyze(self, event: MoveEvent, prev_score_cp: int | None = None,
                estimated_piece_count: int = 32) -> MoveAnalysis:
        """Produce a complete MoveAnalysis from a MoveEvent."""
        intent, intent_detail = self._classify_intent(event, prev_score_cp, estimated_piece_count)
        reason, reason_detail, projected_ms = self._infer_stopping_reason(event)
        ebf = self._compute_ebf(event)
        delta = self._compute_eval_delta(event, prev_score_cp)
        clock_health = self._assess_clock_health(event)
        phase = self._detect_phase(event, estimated_piece_count)

        return MoveAnalysis(
            event=event,
            intent=intent,
            stopping_reason=reason,
            intent_detail=intent_detail,
            stopping_detail=reason_detail,
            projected_next_depth_ms=projected_ms,
            effective_branching_factor=ebf,
            eval_delta_cp=delta,
            clock_health=clock_health,
            phase=phase,
        )

    # ── Intent Classification ────────────────────────────────────────────────

    def _classify_intent(self, event: MoveEvent, prev_score_cp: int | None,
                         piece_count: int) -> tuple[MoveIntent, str]:
        """Classify why this move was chosen."""

        # Book theory: depth 1, 1 node, 0ms, early game
        if event.is_book_move:
            return MoveIntent.BOOK_THEORY, "Polyglot master opening book"

        # Forced reply: depth 1, 1 node, 0ms, not early game
        if event.is_forced_move:
            return MoveIntent.FORCED_REPLY, "Only 1 legal move available"

        # Mate announced
        if event.is_mate:
            if event.mate_in > 0:
                return MoveIntent.MATE_ANNOUNCED, f"Forced checkmate in {event.mate_in} moves"
            else:
                return MoveIntent.DEFENSIVE_RETREAT, f"Getting mated in {abs(event.mate_in)} moves"

        # Castling / king safety
        if event.bestmove in CASTLING_MOVES:
            return MoveIntent.KING_SAFETY, "Castling for king safety"

        # King move detection (starts from e1/e8 area for king, or is a king-related move)
        if event.bestmove[:2] in ("e1", "e8") and event.bestmove not in CASTLING_MOVES:
            if event.final_score_cp is not None and event.final_score_cp < -100:
                return MoveIntent.KING_SAFETY, "King relocation under pressure"

        # Endgame mop-up: few pieces, big advantage, approaching opponent king
        if (piece_count <= ENDGAME_PIECE_THRESHOLD
                and event.final_score_cp is not None
                and event.final_score_cp > 500):
            return MoveIntent.ENDGAME_MOPUP, "Cornering opponent king in won endgame"

        # Eval delta analysis (requires previous score)
        if prev_score_cp is not None and event.final_score_cp is not None:
            delta = event.final_score_cp - prev_score_cp

            # Defensive retreat: eval dropped significantly
            if delta <= -100:
                return MoveIntent.DEFENSIVE_RETREAT, f"Eval dropped {delta} cp; seeking resources"

            # Tactical strike: eval gained significantly (likely a capture or tactic)
            if delta >= 100:
                return MoveIntent.TACTICAL_STRIKE, f"Eval gained +{delta} cp; tactical conversion"

        # Prophylaxis: quiet pawn push, small depth, stable eval
        if (event.final_score_cp is not None
                and prev_score_cp is not None
                and abs(event.final_score_cp - prev_score_cp) < 30
                and event.ply > OPENING_MAX_PLY):
            return MoveIntent.PROPHYLAXIS, "Quiet consolidation; position stable"

        # Default: positional improvement
        return MoveIntent.POSITIONAL, "Standard positional improvement"

    # ── Depth Stopping Reason ────────────────────────────────────────────────

    def _infer_stopping_reason(self, event: MoveEvent) -> tuple[StoppingReason, str, int]:
        """Infer why the engine stopped at this depth. Returns (reason, detail, projected_next_ms)."""

        # Book hit
        if event.is_book_move:
            return StoppingReason.BOOK_HIT, "Instant Polyglot book move (0ms)", 0

        # Single legal move
        if event.is_forced_move:
            return StoppingReason.SINGLE_LEGAL, "Only 1 legal move; instant reply (0ms)", 0

        # Mate found
        if event.is_mate and event.mate_in > 0:
            return (StoppingReason.MATE_FOUND,
                    f"Forced checkmate in {event.mate_in}; no need to search deeper", 0)

        # Project next depth time
        projected_ms = self._project_next_iteration_ms(event.iterations)

        # Emergency scramble: very low clock, shallow depth
        if event.clock_remaining_ms > 0 and event.clock_remaining_ms < CLOCK_CRITICAL_MS:
            if event.final_depth >= 4 and event.total_time_ms < 100:
                return (StoppingReason.EMERGENCY_SCRAMBLE,
                        f"Clock at {event.clock_remaining_ms/1000:.1f}s; "
                        f"played safe at depth {event.final_depth}", projected_ms)

        # Analyze iteration stability for consensus detection
        if len(event.iterations) >= STABLE_CONSENSUS_MIN_DEPTHS:
            recent = event.iterations[-STABLE_CONSENSUS_MIN_DEPTHS:]
            bestmoves = [it.pv[0] if it.pv else "" for it in recent]
            scores = [it.score_cp for it in recent if it.score_cp is not None]

            same_move = len(set(bestmoves)) == 1 and bestmoves[0] != ""
            low_volatility = True
            if len(scores) >= 2:
                for i in range(1, len(scores)):
                    if abs(scores[i] - scores[i - 1]) > SCORE_VOLATILITY_THRESHOLD:
                        low_volatility = False
                        break

            if same_move and low_volatility and event.final_depth >= 8:
                return (StoppingReason.STABLE_CONSENSUS,
                        f"Same best move for {STABLE_CONSENSUS_MIN_DEPTHS}+ depths; "
                        f"banked remaining clock safely", projected_ms)

        # Check if score was volatile or move changed (panic extension indicator)
        if len(event.iterations) >= 2:
            last = event.iterations[-1]
            prev = event.iterations[-2]
            if (last.pv and prev.pv and last.pv[0] != prev.pv[0]
                    and event.final_depth >= 6):
                if (event.clock_remaining_ms > 0
                        and event.total_time_ms > event.clock_remaining_ms * 0.15):
                    return (StoppingReason.PANIC_EXTENSION,
                            f"Best move changed at depth {event.final_depth}; "
                            f"extended search under tactical flux", projected_ms)

        # Soft limit: time used is close to expected budget
        if event.total_time_ms > 0 and projected_ms > 0:
            # If next depth would significantly exceed current time, it's a soft limit stop
            if projected_ms > event.total_time_ms * 1.5:
                return (StoppingReason.SOFT_LIMIT,
                        f"D{event.final_depth} completed in {event.total_time_ms}ms; "
                        f"D{event.final_depth + 1} projected at ~{projected_ms}ms "
                        f"(exceeds budget)", projected_ms)

        # Hard limit: consumed nearly all available time
        if event.clock_remaining_ms > 0:
            budget_estimate = event.clock_remaining_ms // 30  # rough per-move estimate
            if event.total_time_ms > 0 and event.total_time_ms >= budget_estimate * 0.9:
                return (StoppingReason.HARD_LIMIT,
                        f"Used {event.total_time_ms}ms of ~{budget_estimate}ms budget",
                        projected_ms)

        # Default: soft limit (most common case)
        if event.total_time_ms > 0:
            return (StoppingReason.SOFT_LIMIT,
                    f"Completed D{event.final_depth} in {event.total_time_ms}ms",
                    projected_ms)

        return StoppingReason.UNKNOWN, "Could not determine stopping reason", projected_ms

    # ── Effective Branching Factor ───────────────────────────────────────────

    def _compute_ebf(self, event: MoveEvent) -> float:
        """Compute Effective Branching Factor from iteration history."""
        if len(event.iterations) < 2:
            return DEFAULT_BRANCHING_FACTOR
        last = event.iterations[-1]
        prev = event.iterations[-2]
        if prev.nodes <= 0:
            return DEFAULT_BRANCHING_FACTOR
        return round(last.nodes / max(1, prev.nodes), 2)

    def _project_next_iteration_ms(self, iterations: list[IterationInfo]) -> int:
        """Estimate time for depth D+1 using empirical branching factor."""
        if len(iterations) < 2:
            if iterations:
                return int(iterations[-1].time_ms * DEFAULT_BRANCHING_FACTOR)
            return 0
        last = iterations[-1]
        prev = iterations[-2]
        if prev.time_ms <= 0:
            return int(last.time_ms * DEFAULT_BRANCHING_FACTOR)
        ebf = last.nodes / max(1, prev.nodes)
        ebf = max(1.5, min(ebf, 10.0))  # Clamp to reasonable range
        return int(last.time_ms * ebf)

    # ── Eval Delta ───────────────────────────────────────────────────────────

    def _compute_eval_delta(self, event: MoveEvent, prev_score_cp: int | None) -> int:
        """Compute centipawn swing from previous move."""
        if prev_score_cp is None or event.final_score_cp is None:
            return 0
        return event.final_score_cp - prev_score_cp

    # ── Clock Health ─────────────────────────────────────────────────────────

    def _assess_clock_health(self, event: MoveEvent) -> str:
        """Classify the clock situation."""
        if event.clock_remaining_ms <= 0:
            return "N/A"
        if event.clock_remaining_ms < CLOCK_CRITICAL_MS:
            return "🚨 Critical"
        if event.clock_remaining_ms < CLOCK_LOW_MS:
            return "⚠️ Low"
        if event.clock_remaining_ms < CLOCK_HEALTHY_MS:
            return "⏰ Moderate"
        return "✅ Healthy"

    # ── Phase Detection ──────────────────────────────────────────────────────

    def _detect_phase(self, event: MoveEvent, piece_count: int) -> GamePhase:
        """Detect the current game phase."""
        if event.is_book_move or event.ply <= OPENING_MAX_PLY:
            return GamePhase.OPENING
        if piece_count <= ENDGAME_PIECE_THRESHOLD:
            return GamePhase.ENDGAME
        return GamePhase.MIDDLEGAME

    # ── Terminal Output Formatting ───────────────────────────────────────────

    def format_terminal_card(self, analysis: MoveAnalysis) -> str:
        """Generate a rich box-drawing terminal decision card."""
        e = analysis.event
        intent_sym = INTENT_SYMBOLS.get(analysis.intent, "")
        intent_lbl = INTENT_LABELS.get(analysis.intent, "Unknown")
        stop_sym = STOPPING_SYMBOLS.get(analysis.stopping_reason, "")
        stop_lbl = STOPPING_LABELS.get(analysis.stopping_reason, "Unknown")

        # Header line
        delta_str = ""
        if analysis.eval_delta_cp != 0:
            delta_str = f" | Δ: {analysis.eval_delta_cp/100:+.2f}"
        header = (f"[Ply {e.ply}] ♟️  Rookie plays: {e.bestmove}  "
                  f"(Depth {e.final_depth})  [Eval: {e.score_display}{delta_str}]")

        # Body lines
        lines = []
        lines.append(f"• Intent       : {intent_sym} {intent_lbl}")
        if analysis.intent_detail:
            lines[-1] += f" ({analysis.intent_detail})"

        lines.append(f"• Why Depth {e.final_depth:2d}?: {stop_sym} {stop_lbl}")
        if analysis.stopping_detail:
            lines.append(f"               {analysis.stopping_detail}")
        if analysis.projected_next_depth_ms > 0:
            lines.append(f"               D{e.final_depth+1} projected at "
                         f"~{analysis.projected_next_depth_ms:,}ms")

        if e.pv:
            pv_str = " ".join(e.pv[:5])
            if len(e.pv) > 5:
                pv_str += " ..."
            lines.append(f"• PV Forecast  : {pv_str}")

        # Search stats
        nps_k = f"{e.nps/1000:.0f}k" if e.nps > 0 else "—"
        ebf_str = f" | EBF: {analysis.effective_branching_factor:.2f}" if analysis.effective_branching_factor > 0 else ""
        lines.append(f"• Search Stats : {e.total_nodes:,} nodes | {nps_k} nps{ebf_str}")

        # Clock health
        if e.clock_remaining_ms > 0:
            inc_str = f" (+{e.clock_increment_ms/1000:.1f}s inc)" if e.clock_increment_ms > 0 else ""
            lines.append(f"• Clock Health : ⏰ {e.clock_remaining_ms/1000:.1f}s remaining{inc_str} "
                         f"| Time spent: {e.total_time_ms:,}ms | {analysis.clock_health}")

        # Depth history summary
        if len(e.iterations) >= 3:
            first_half = [it for it in e.iterations if it.depth <= e.final_depth // 2]
            second_half = [it for it in e.iterations if it.depth > e.final_depth // 2]
            if first_half and second_half:
                first_time = sum(it.time_ms for it in first_half)
                second_time = sum(it.time_ms for it in second_half)
                lines.append(f"• Depth History: D1→D{e.final_depth//2} in {first_time}ms, "
                             f"D{e.final_depth//2+1}→D{e.final_depth} in {second_time}ms")

        # Build card
        w = CARD_WIDTH
        top = "┌" + "─" * (w - 2) + "┐"
        bot = "└" + "─" * (w - 2) + "┘"
        sep = "├" + "─" * (w - 2) + "┤"

        def pad(text: str) -> str:
            # Strip ANSI and emoji for accurate padding is complex; use simple truncation
            visible = text[:w - 4]
            return f"│ {visible:<{w - 4}} │"

        result = [top, pad(header), sep]
        for line in lines:
            result.append(pad(line))
        result.append(bot)
        return "\n".join(result)

    def format_compact_line(self, analysis: MoveAnalysis) -> str:
        """Generate a single-line compact telemetry summary."""
        e = analysis.event
        intent_sym = INTENT_SYMBOLS.get(analysis.intent, "")
        intent_lbl = INTENT_LABELS.get(analysis.intent, "")

        nps_k = f"{e.nps/1000:.0f}k" if e.nps > 0 else "—"
        ebf_str = f" EBF{analysis.effective_branching_factor:.1f}" if analysis.effective_branching_factor > 1 else ""
        clock_str = f" | Clock:{e.clock_remaining_ms/1000:.1f}s" if e.clock_remaining_ms > 0 else ""
        health = analysis.clock_health.split(" ")[-1] if analysis.clock_health != "N/A" else ""

        return (f"[Ply {e.ply:3d}] {e.bestmove} D{e.final_depth} {e.score_display} "
                f"{intent_sym}{intent_lbl} | {e.total_time_ms}ms {nps_k}nps{ebf_str}"
                f"{clock_str} {health}")
