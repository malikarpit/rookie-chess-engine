#!/usr/bin/env python3
"""
match_pulse.py — Live Match Pulse & Opponent Radar (Level 3).

Real-time game dynamics monitoring:
  1. Live advantage bar visualization
  2. Opponent blunder radar (eval swing detection)
  3. Momentum tracker (rolling window direction)
  4. Critical moment flagging
  5. Game phase detection
"""

from analytics.constants import (
    classify_advantage, Advantage, ADVANTAGE_LABELS,
    BLUNDER_THRESHOLD_CP, MISTAKE_THRESHOLD_CP, INACCURACY_THRESHOLD_CP,
    MOMENTUM_WINDOW, MOMENTUM_SURGE_THRESHOLD, MOMENTUM_SLIP_THRESHOLD,
    GamePhase, OPENING_MAX_PLY, ENDGAME_PIECE_THRESHOLD,
)
from analytics.models import MoveEvent, CriticalMoment


class MatchPulse:
    """Maintains running game state for live tactical monitoring."""

    def __init__(self, game_id: str = "", bar_width: int = 60):
        self.game_id = game_id
        self.bar_width = bar_width
        self.eval_history: list[int] = []       # All evals from Rookie's perspective
        self.ply_history: list[int] = []         # Corresponding ply numbers
        self.critical_moments: list[CriticalMoment] = []
        self.opponent_errors: list[dict] = []
        self._estimated_piece_count = 32

    def update(self, event: MoveEvent, prev_score_cp: int | None = None) -> dict:
        """
        Process a new move event and return live pulse data.
        Returns dict with keys: advantage_bar, blunder_alert, momentum, phase.
        """
        result = {
            "advantage_bar": "",
            "blunder_alert": None,
            "momentum": "",
            "phase": GamePhase.MIDDLEGAME,
        }

        # Track eval history
        if event.final_score_cp is not None:
            self.eval_history.append(event.final_score_cp)
            self.ply_history.append(event.ply)

        # Update estimated piece count (heuristic: captures reduce count)
        self._estimate_piece_count(event)

        # Generate advantage bar
        if event.final_score_cp is not None:
            result["advantage_bar"] = self.render_advantage_bar(event.final_score_cp)

        # Blunder detection (opponent's move quality)
        blunder = self._check_opponent_blunder(event, prev_score_cp)
        if blunder:
            result["blunder_alert"] = blunder
            self.opponent_errors.append(blunder)

        # Critical moment detection
        critical = self._check_critical_moment(event, prev_score_cp)
        if critical:
            self.critical_moments.append(critical)

        # Momentum
        result["momentum"] = self._compute_momentum()

        # Phase
        result["phase"] = self._detect_phase(event)

        return result

    # ── Advantage Bar ────────────────────────────────────────────────────────

    def render_advantage_bar(self, score_cp: int) -> str:
        """Render a Unicode advantage bar for the terminal."""
        advantage = classify_advantage(score_cp)
        adv_label = ADVANTAGE_LABELS.get(advantage, "")

        # Clamp score to display range [-500, +500] for bar scaling
        clamped = max(-500, min(500, score_cp))
        # Map to 0..bar_width (center = bar_width/2)
        center = self.bar_width // 2
        position = center + int(clamped / 500 * center)
        position = max(0, min(self.bar_width - 1, position))

        # Build bar
        bar_chars = list("░" * self.bar_width)
        if score_cp >= 0:
            for i in range(center, position + 1):
                bar_chars[i] = "█"
        else:
            for i in range(position, center + 1):
                bar_chars[i] = "█"

        bar_str = "".join(bar_chars)
        side = "White" if score_cp >= 0 else "Black"
        score_display = f"{score_cp/100:+.2f}"

        return (f"Black ◄{bar_str}► White\n"
                f"{'':>15}{score_display} ({side} {adv_label})")

    # ── Opponent Blunder Radar ───────────────────────────────────────────────

    def _check_opponent_blunder(self, event: MoveEvent, prev_score_cp: int | None) -> dict | None:
        """Detect opponent errors by measuring eval swing between Rookie's moves."""
        if prev_score_cp is None or event.final_score_cp is None:
            return None

        # Swing = how much Rookie gained. Positive = opponent blundered.
        swing = event.final_score_cp - prev_score_cp

        if swing >= BLUNDER_THRESHOLD_CP:
            severity = "💥 Blunder (??)"
        elif swing >= MISTAKE_THRESHOLD_CP:
            severity = "❌ Mistake (?)"
        elif swing >= INACCURACY_THRESHOLD_CP:
            severity = "⚠️ Inaccuracy (?!)"
        else:
            return None  # No significant error

        opp_move = event.opponent_last_move or "?"
        return {
            "ply": event.ply - 1,  # Opponent moved before this ply
            "opponent_move": opp_move,
            "severity": severity,
            "classification": severity,
            "swing_cp": swing,
            "eval_swing_cp": swing,
            "eval_before": prev_score_cp,
            "eval_after": event.final_score_cp,
        }

    def format_blunder_alert(self, blunder: dict) -> str:
        """Format a blunder alert for terminal display."""
        move_num = (blunder["ply"] + 1) // 2
        dots = "..." if blunder["ply"] % 2 == 1 else "."
        return (
            f"\n{blunder['severity']} OPPONENT ERROR at Ply {blunder['ply']}: "
            f"{move_num}{dots} {blunder['opponent_move']}\n"
            f"    Eval swing: {blunder['eval_before']/100:+.2f} → "
            f"{blunder['eval_after']/100:+.2f} "
            f"({blunder['swing_cp']/100:+.2f} gained by Rookie)"
        )

    # ── Critical Moment Detection ────────────────────────────────────────────

    def _check_critical_moment(self, event: MoveEvent, prev_score_cp: int | None) -> CriticalMoment | None:
        """Flag positions where evaluation swung significantly."""
        if prev_score_cp is None or event.final_score_cp is None:
            return None

        delta = event.final_score_cp - prev_score_cp
        if abs(delta) < 150:
            return None

        is_opp_error = delta > 0  # Positive swing = opponent made it worse for themselves
        if delta > 0:
            desc = f"Eval surged +{delta/100:.2f} — turning point in Rookie's favor"
        else:
            desc = f"Eval dropped {delta/100:.2f} — potential missed chance or error"

        return CriticalMoment(
            ply=event.ply,
            move=event.bestmove,
            eval_before=prev_score_cp,
            eval_after=event.final_score_cp,
            delta_cp=delta,
            description=desc,
            is_opponent_error=is_opp_error,
        )

    # ── Momentum Tracker ─────────────────────────────────────────────────────

    def _compute_momentum(self) -> str:
        """Compute rolling eval momentum direction."""
        if len(self.eval_history) < MOMENTUM_WINDOW:
            return "── Insufficient data"

        recent = self.eval_history[-MOMENTUM_WINDOW:]
        deltas = [recent[i] - recent[i - 1] for i in range(1, len(recent))]
        avg_delta_per_ply = sum(deltas) / len(deltas) / 100  # Convert to pawns

        if avg_delta_per_ply >= MOMENTUM_SURGE_THRESHOLD:
            arrows = "▲" * min(3, int(avg_delta_per_ply / MOMENTUM_SURGE_THRESHOLD))
            return f"{arrows} Surging ({avg_delta_per_ply:+.2f} pawns/ply)"
        elif avg_delta_per_ply <= MOMENTUM_SLIP_THRESHOLD:
            arrows = "▼" * min(3, int(abs(avg_delta_per_ply) / abs(MOMENTUM_SLIP_THRESHOLD)))
            return f"{arrows} Slipping ({avg_delta_per_ply:+.2f} pawns/ply)"
        else:
            return f"── Stable ({avg_delta_per_ply:+.2f} pawns/ply)"

    # ── Phase Detection ──────────────────────────────────────────────────────

    def _detect_phase(self, event: MoveEvent) -> GamePhase:
        """Detect the current game phase."""
        if event.is_book_move or event.ply <= OPENING_MAX_PLY:
            return GamePhase.OPENING
        if self._estimated_piece_count <= ENDGAME_PIECE_THRESHOLD:
            return GamePhase.ENDGAME
        return GamePhase.MIDDLEGAME

    def _estimate_piece_count(self, event: MoveEvent):
        """Rough piece count estimation from move patterns.
        A capture typically reduces count by 1. We detect captures by
        looking at moves targeting squares, but without board state we
        use a simple heuristic: assume ~1 capture every 3 plies after ply 20.
        """
        if event.ply <= 20:
            self._estimated_piece_count = 32
        else:
            # Heuristic: pieces reduce roughly linearly in middle/endgame
            captures_estimate = max(0, (event.ply - 20)) // 3
            self._estimated_piece_count = max(2, 32 - captures_estimate)

    @property
    def estimated_piece_count(self) -> int:
        return self._estimated_piece_count
