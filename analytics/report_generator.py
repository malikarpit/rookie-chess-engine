#!/usr/bin/env python3
"""
report_generator.py — Post-Game GM Report Card Generator (Level 4).

Produces comprehensive Grandmaster-quality analysis when a game ends:
  1. ACPL & Accuracy percentage
  2. Move quality classification breakdown
  3. Phase-by-phase efficiency scorecard
  4. Evaluation trajectory ASCII chart
  5. Critical moments annotation table
  6. Time management health report
"""

import math
import os
import time
import logging
from analytics.constants import (
    MoveQuality, QUALITY_THRESHOLDS, QUALITY_SYMBOLS, QUALITY_LABELS,
    GamePhase, PHASE_LABELS,
    ACPL_OUTLIER_CAP, OPENING_MAX_PLY, ENDGAME_PIECE_THRESHOLD,
)
from analytics.models import (
    GameRecord, MoveEvent, MoveAnalysis, MoveQualityResult,
    CriticalMoment, PhaseStats,
)

logger = logging.getLogger("Analytics.Report")


class ReportGenerator:
    """Generates post-game analysis reports in Markdown format."""

    def __init__(self, reports_dir: str = "analytics/reports"):
        self.reports_dir = reports_dir

    def generate(self, record: GameRecord) -> str:
        """Generate a full GM report card and save to disk. Returns the report text."""
        # Compute all analytics
        self._compute_move_qualities(record)
        self._compute_phase_stats(record)
        self._compute_acpl(record)

        # Build markdown report
        report = self._build_markdown(record)

        # Save to file
        os.makedirs(self.reports_dir, exist_ok=True)
        filepath = os.path.join(self.reports_dir, f"game_{record.game_id}.md")
        try:
            with open(filepath, "w", encoding="utf-8") as f:
                f.write(report)
            logger.info(f"Post-game report saved: {filepath}")
        except Exception as e:
            logger.warning(f"Could not save report to {filepath}: {e}")

        return report

    # ── ACPL & Accuracy ──────────────────────────────────────────────────────

    def _compute_acpl(self, record: GameRecord):
        """Compute Average Centipawn Loss and Accuracy Percentage."""
        losses = [mq.cp_loss for mq in record.move_qualities]
        if losses:
            record.acpl = sum(losses) / len(losses)
        else:
            record.acpl = 0.0
        record.accuracy_pct = self._acpl_to_accuracy(record.acpl)

    @staticmethod
    def _acpl_to_accuracy(acpl: float) -> float:
        """Lichess-standard accuracy percentage from ACPL."""
        # Formula: accuracy = 103.1668 * exp(-0.04354 * ACPL) - 3.1668
        accuracy = 103.1668 * math.exp(-0.04354 * acpl) - 3.1668
        return max(0.0, min(100.0, round(accuracy, 1)))

    # ── Move Quality Classification ──────────────────────────────────────────

    def _compute_move_qualities(self, record: GameRecord):
        """Classify each of Rookie's moves by centipawn loss."""
        record.move_qualities = []
        evals = [(e.ply, e.final_score_cp) for e in record.move_events
                 if e.final_score_cp is not None]

        for i in range(1, len(evals)):
            prev_ply, prev_cp = evals[i - 1]
            curr_ply, curr_cp = evals[i]

            # Only classify Rookie's own moves (every other move)
            # The eval list should alternate between Rookie's perspective
            loss = max(0, prev_cp - curr_cp)
            loss = min(loss, ACPL_OUTLIER_CAP)  # Cap outliers

            quality = self._classify_loss(loss)
            event = next((e for e in record.move_events if e.ply == curr_ply), None)
            move_str = event.bestmove if event else "?"

            record.move_qualities.append(MoveQualityResult(
                ply=curr_ply,
                move=move_str,
                quality=quality,
                cp_loss=loss,
                eval_before=prev_cp,
                eval_after=curr_cp,
            ))

    @staticmethod
    def _classify_loss(cp_loss: float) -> MoveQuality:
        """Classify a centipawn loss into a quality tier."""
        for quality in MoveQuality:
            if cp_loss < QUALITY_THRESHOLDS[quality]:
                return quality
        return MoveQuality.BLUNDER

    # ── Phase Statistics ─────────────────────────────────────────────────────

    def _compute_phase_stats(self, record: GameRecord):
        """Compute per-phase aggregate statistics."""
        phases = {
            GamePhase.OPENING: [],
            GamePhase.MIDDLEGAME: [],
            GamePhase.ENDGAME: [],
        }

        # Group move events by phase
        estimated_pieces = 32
        for event in record.move_events:
            if event.ply <= 20:
                estimated_pieces = 32
            else:
                captures = max(0, (event.ply - 20)) // 3
                estimated_pieces = max(2, 32 - captures)

            if event.is_book_move or event.ply <= OPENING_MAX_PLY:
                phases[GamePhase.OPENING].append(event)
            elif estimated_pieces <= ENDGAME_PIECE_THRESHOLD:
                phases[GamePhase.ENDGAME].append(event)
            else:
                phases[GamePhase.MIDDLEGAME].append(event)

        record.phase_stats = []
        for phase, events in phases.items():
            if not events:
                continue

            depths = [e.final_depth for e in events if e.final_depth > 0]
            times = [e.total_time_ms for e in events if e.total_time_ms > 0]
            nps_vals = [e.nps for e in events if e.nps > 0]

            # Phase ACPL: from move qualities in this phase's ply range
            phase_plies = {e.ply for e in events}
            phase_losses = [mq.cp_loss for mq in record.move_qualities if mq.ply in phase_plies]
            phase_acpl = sum(phase_losses) / len(phase_losses) if phase_losses else 0.0

            book_count = sum(1 for e in events if e.is_book_move)
            notes = ""
            if phase == GamePhase.OPENING and book_count > 0:
                notes = f"{book_count}/{len(events)} book moves"
                record.book_depth = max(e.ply for e in events if e.is_book_move) if book_count else 0

            record.phase_stats.append(PhaseStats(
                phase=phase,
                ply_start=min(e.ply for e in events),
                ply_end=max(e.ply for e in events),
                move_count=len(events),
                avg_depth=sum(depths) / len(depths) if depths else 0.0,
                avg_time_ms=sum(times) / len(times) if times else 0.0,
                avg_nps=sum(nps_vals) / len(nps_vals) if nps_vals else 0.0,
                acpl=phase_acpl,
                notes=notes,
            ))

    # ── Markdown Report Builder ──────────────────────────────────────────────

    def _build_markdown(self, record: GameRecord) -> str:
        """Assemble the full markdown report."""
        lines = []

        # Header
        lines.append(f"# ♟️ Rookie Post-Game Analysis: Game {record.game_id}")
        lines.append("")
        lines.append(f"- **Opponent**: {record.opponent or 'Unknown'}")
        lines.append(f"- **Time Control**: {record.time_control or 'Unknown'}")
        lines.append(f"- **Result**: {record.result}")
        lines.append(f"- **Rookie Color**: {record.rookie_color}")
        lines.append(f"- **Total Plies**: {record.total_plies}")
        lines.append(f"- **Rookie Accuracy**: **{record.accuracy_pct}%** | "
                      f"**ACPL**: **{record.acpl:.1f} cp**")
        lines.append("")

        # Move Quality Breakdown
        lines.append("## 📊 Move Quality Breakdown")
        lines.append("")
        lines.append("| Category | Symbol | Count | Percentage |")
        lines.append("|---|:---:|:---:|:---:|")
        total_moves = len(record.move_qualities)
        quality_counts = {}
        for mq in record.move_qualities:
            quality_counts[mq.quality] = quality_counts.get(mq.quality, 0) + 1
        for q in MoveQuality:
            count = quality_counts.get(q, 0)
            pct = (count / total_moves * 100) if total_moves > 0 else 0.0
            sym = QUALITY_SYMBOLS.get(q, "")
            label = QUALITY_LABELS.get(q, "")
            lines.append(f"| {label} | {sym} | {count} | {pct:.1f}% |")
        lines.append("")

        # Phase Efficiency
        if record.phase_stats:
            lines.append("## ⏳ Phase Efficiency")
            lines.append("")
            lines.append("| Phase | Ply Range | Moves | Avg Depth | Avg Time/Move | Avg NPS | ACPL | Notes |")
            lines.append("|---|:---:|:---:|:---:|:---:|:---:|:---:|---|")
            for ps in record.phase_stats:
                phase_label = PHASE_LABELS.get(ps.phase, "?")
                nps_str = f"{ps.avg_nps/1000:.0f}k" if ps.avg_nps > 0 else "—"
                time_str = f"{ps.avg_time_ms:.0f}ms" if ps.avg_time_ms > 0 else "—"
                lines.append(
                    f"| **{phase_label}** | {ps.ply_start}–{ps.ply_end} | {ps.move_count} | "
                    f"{ps.avg_depth:.1f} | {time_str} | {nps_str} | {ps.acpl:.1f} | {ps.notes} |"
                )
            lines.append("")

        # Evaluation Trajectory Chart
        if len(record.move_events) >= 4:
            lines.append("## 📈 Evaluation Trajectory")
            lines.append("")
            lines.append("```")
            lines.append(self._render_eval_chart(record))
            lines.append("```")
            lines.append("")

        # Critical Moments
        if record.critical_moments:
            lines.append("## 🔑 Critical Moments")
            lines.append("")
            lines.append("| Ply | Move | Eval Before → After | Δcp | Description |")
            lines.append("|:---:|:---:|:---:|:---:|---|")
            for cm in record.critical_moments:
                before = f"{cm.eval_before/100:+.2f}" if cm.eval_before is not None else "?"
                after = f"{cm.eval_after/100:+.2f}" if cm.eval_after is not None else "?"
                lines.append(
                    f"| {cm.ply} | {cm.move} | {before} → {after} | "
                    f"{cm.delta_cp/100:+.2f} | {cm.description} |"
                )
            lines.append("")

        # Time Management
        lines.append("## ⏰ Time Management")
        lines.append("")
        if record.move_events:
            times = [e.total_time_ms for e in record.move_events if e.total_time_ms > 0]
            if times:
                fastest = min(times)
                slowest = max(times)
                avg_time = sum(times) / len(times)
                lines.append(f"- **Average Time/Move**: {avg_time:.0f}ms")
                lines.append(f"- **Fastest Move**: {fastest}ms")
                lines.append(f"- **Slowest Move**: {slowest}ms")
            if record.final_clock_ms > 0:
                lines.append(f"- **Final Clock**: {record.final_clock_ms/1000:.1f}s remaining")
        lines.append("")

        # Footer
        lines.append("---")
        lines.append(f"*Generated by Rookie Analytics Engine at "
                      f"{time.strftime('%Y-%m-%d %H:%M:%S')}*")

        return "\n".join(lines)

    # ── ASCII Evaluation Chart ───────────────────────────────────────────────

    def _render_eval_chart(self, record: GameRecord, width: int = 60, height: int = 12) -> str:
        """Render an ASCII sparkline of the eval trajectory."""
        evals = [(e.ply, e.final_score_cp) for e in record.move_events
                 if e.final_score_cp is not None]
        if not evals:
            return "  (No evaluation data available)"

        plies = [p for p, _ in evals]
        scores = [s for _, s in evals]

        # Clamp to display range
        clamped = [max(-500, min(500, s)) for s in scores]
        min_score = min(clamped)
        max_score = max(clamped)
        score_range = max(max_score - min_score, 100)  # Avoid division by zero

        # Build grid
        grid = [[" " for _ in range(width)] for _ in range(height)]

        # Map evals to grid positions
        for i, score in enumerate(clamped):
            x = int(i / max(1, len(clamped) - 1) * (width - 1))
            y = height - 1 - int((score - min_score) / score_range * (height - 1))
            x = max(0, min(width - 1, x))
            y = max(0, min(height - 1, y))
            grid[y][x] = "●"

        # Add zero line if visible
        if min_score <= 0 <= max_score:
            zero_y = height - 1 - int((0 - min_score) / score_range * (height - 1))
            zero_y = max(0, min(height - 1, zero_y))
            for x in range(width):
                if grid[zero_y][x] == " ":
                    grid[zero_y][x] = "┈"

        # Y-axis labels
        lines = []
        for row_idx, row in enumerate(grid):
            score_at_row = max_score - (row_idx / max(1, height - 1)) * score_range
            label = f"{score_at_row/100:+5.1f} ┤"
            lines.append(label + "".join(row))

        # X-axis
        x_axis = "      └" + "─" * width
        lines.append(x_axis)

        # X-axis labels
        if plies:
            first_ply = plies[0]
            last_ply = plies[-1]
            mid_ply = plies[len(plies) // 2]
            label_line = f"       {first_ply:<{width // 3}}{mid_ply:^{width // 3}}{last_ply:>{width // 3}}"
            lines.append(label_line)
            lines.append(f"{'':>30}Ply")

        return "\n".join(lines)

    # ── Terminal Summary ─────────────────────────────────────────────────────

    def format_terminal_summary(self, record: GameRecord) -> str:
        """Print a concise terminal summary at game end."""
        lines = []
        lines.append("")
        lines.append("=" * 70)
        lines.append("              ♟️  ROOKIE POST-GAME ANALYSIS SUMMARY")
        lines.append("=" * 70)
        lines.append(f"Game: {record.game_id} vs {record.opponent or '?'} | {record.result}")
        lines.append(f"Accuracy: {record.accuracy_pct}% | ACPL: {record.acpl:.1f} cp "
                      f"| Plies: {record.total_plies}")

        # Quality counts
        quality_counts = {}
        for mq in record.move_qualities:
            label = QUALITY_LABELS.get(mq.quality, "?")
            sym = QUALITY_SYMBOLS.get(mq.quality, "")
            quality_counts[f"{sym} {label}"] = quality_counts.get(f"{sym} {label}", 0) + 1
        if quality_counts:
            counts_str = " | ".join(f"{k}: {v}" for k, v in quality_counts.items())
            lines.append(f"Moves: {counts_str}")

        if record.critical_moments:
            lines.append(f"Critical Moments: {len(record.critical_moments)}")
        lines.append("-" * 70)

        if record.final_clock_ms > 0:
            lines.append(f"Clock: {record.final_clock_ms/1000:.1f}s remaining")

        filepath = os.path.join(self.reports_dir, f"game_{record.game_id}.md")
        lines.append(f"Full report: {filepath}")
        lines.append("=" * 70)

        return "\n".join(lines)
