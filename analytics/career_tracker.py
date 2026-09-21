#!/usr/bin/env python3
"""
career_tracker.py — Career & Meta-Evolution Analytics (Level 5).

Persistent, append-only game ledger enabling:
  1. Multi-game campaign tracking
  2. Opening repertoire performance matrix
  3. Time control stress analysis
  4. Weakness radar (systematic pattern identification)
  5. Career summary statistics
"""

import json
import os
import logging
from analytics.models import GameRecord

logger = logging.getLogger("Analytics.Career")


class CareerTracker:
    """Maintains a persistent career ledger and computes trend analytics."""

    def __init__(self, ledger_path: str = "analytics/data/career_ledger.jsonl"):
        self.ledger_path = ledger_path

    def record_game(self, record: GameRecord):
        """Append a completed game to the career ledger."""
        entry = record.to_career_dict()
        os.makedirs(os.path.dirname(self.ledger_path), exist_ok=True)
        try:
            with open(self.ledger_path, "a", encoding="utf-8") as f:
                f.write(json.dumps(entry) + "\n")
            logger.info(f"Career ledger updated: {self.ledger_path}")
        except Exception as e:
            logger.warning(f"Could not write to career ledger: {e}")

    def load_ledger(self) -> list[dict]:
        """Load all game records from the career ledger."""
        if not os.path.isfile(self.ledger_path):
            return []
        entries = []
        try:
            with open(self.ledger_path, "r", encoding="utf-8") as f:
                for line in f:
                    line = line.strip()
                    if line:
                        try:
                            entries.append(json.loads(line))
                        except json.JSONDecodeError:
                            continue
        except Exception as e:
            logger.warning(f"Could not read career ledger: {e}")
        return entries

    def get_summary(self) -> str:
        """Generate a career summary for terminal display."""
        ledger = self.load_ledger()
        if not ledger:
            return "📊 No career data yet. Play some games first!"

        total = len(ledger)
        wins = sum(1 for g in ledger if self._is_win(g))
        draws = sum(1 for g in ledger if self._is_draw(g))
        losses = total - wins - draws
        win_pct = (wins + 0.5 * draws) / total * 100 if total > 0 else 0

        acpls = [g["acpl"] for g in ledger if "acpl" in g]
        avg_acpl = sum(acpls) / len(acpls) if acpls else 0

        accuracies = [g["accuracy_pct"] for g in ledger if "accuracy_pct" in g]
        avg_accuracy = sum(accuracies) / len(accuracies) if accuracies else 0

        # Best game
        best_game = None
        if acpls:
            best_idx = acpls.index(min(acpls))
            best_game = ledger[best_idx] if best_idx < len(ledger) else None

        lines = []
        lines.append("")
        lines.append("┌" + "─" * 58 + "┐")
        lines.append("│" + "📊 ROOKIE CAREER STATISTICS".center(58) + "│")
        lines.append("├" + "─" * 58 + "┤")
        lines.append(f"│ Games Played    : {total:<39}│")
        lines.append(f"│ Win/Draw/Loss   : {wins}W / {draws}D / {losses}L ({win_pct:.1f}%){' ' * max(0, 22 - len(f'{wins}W / {draws}D / {losses}L ({win_pct:.1f}%)'))}│")
        lines.append(f"│ Avg Accuracy    : {avg_accuracy:.1f}%{' ' * max(0, 38 - len(f'{avg_accuracy:.1f}%'))}│")
        lines.append(f"│ Avg ACPL        : {avg_acpl:.1f} cp{' ' * max(0, 35 - len(f'{avg_acpl:.1f} cp'))}│")

        if best_game:
            bg_id = best_game.get("game_id", "?")[:12]
            bg_acpl = best_game.get("acpl", 0)
            bg_acc = best_game.get("accuracy_pct", 0)
            best_str = f"Game {bg_id} (ACPL {bg_acpl:.1f}, {bg_acc:.1f}% acc)"
            lines.append(f"│ Best Performance: {best_str:<39}│")

        # Opening performance
        opening_stats = self._opening_stats(ledger)
        if opening_stats:
            lines.append("├" + "─" * 58 + "┤")
            lines.append("│ Opening Performance:".ljust(59) + "│")
            for eco, stats in list(opening_stats.items())[:5]:
                w, d, l = stats["wins"], stats["draws"], stats["losses"]
                total_g = w + d + l
                pct = (w + 0.5 * d) / total_g * 100 if total_g > 0 else 0
                label = f"  {eco}: {w}W/{d}D/{l}L ({pct:.0f}%)"
                lines.append(f"│{label:<58}│")

        # Weaknesses
        weaknesses = self.identify_weaknesses(ledger)
        if weaknesses:
            lines.append("├" + "─" * 58 + "┤")
            lines.append("│ ⚠️ Weakness Radar:".ljust(59) + "│")
            for w in weaknesses[:3]:
                w_display = w[:56]
                lines.append(f"│  • {w_display:<54}│")

        lines.append("└" + "─" * 58 + "┘")

        return "\n".join(lines)

    # ── Opening Stats ────────────────────────────────────────────────────────

    def _opening_stats(self, ledger: list[dict]) -> dict:
        """Group games by opening and compute win/draw/loss."""
        stats = {}
        for g in ledger:
            eco = g.get("opening_eco", "Unknown")
            if eco not in stats:
                stats[eco] = {"wins": 0, "draws": 0, "losses": 0}
            if self._is_win(g):
                stats[eco]["wins"] += 1
            elif g.get("result") == "1/2-1/2":
                stats[eco]["draws"] += 1
            else:
                stats[eco]["losses"] += 1

        # Sort by total games descending
        return dict(sorted(stats.items(),
                           key=lambda x: sum(x[1].values()), reverse=True))

    # ── Weakness Radar ───────────────────────────────────────────────────────

    def identify_weaknesses(self, ledger: list[dict] = None) -> list[str]:
        """Scan career ledger for systematic weakness patterns."""
        if ledger is None:
            ledger = self.load_ledger()
        if not ledger:
            return []

        weaknesses = []

        # Opening weakness: any opening with < 50% score and >= 4 games
        opening_stats = self._opening_stats(ledger)
        for eco, stats in opening_stats.items():
            total = sum(stats.values())
            if total >= 4:
                pct = (stats["wins"] + 0.5 * stats["draws"]) / total * 100
                if pct < 50:
                    weaknesses.append(
                        f"Opening {eco}: {pct:.0f}% win rate over {total} games"
                    )

        # Time trouble: games lost/drawn with < 5s on clock
        time_trouble = [g for g in ledger
                        if not self._is_win(g)
                        and g.get("final_clock_ms", 99999) < 5000]
        if len(time_trouble) >= 3:
            weaknesses.append(
                f"Time trouble: {len(time_trouble)} losses/draws with < 5s remaining"
            )

        # Phase weakness: consistently high ACPL in one phase
        phase_acpls = {"opening": [], "middlegame": [], "endgame": []}
        for g in ledger:
            for phase, acpl in g.get("phase_acpl", {}).items():
                if phase in phase_acpls:
                    phase_acpls[phase].append(acpl)
        for phase, acpls in phase_acpls.items():
            if acpls and sum(acpls) / len(acpls) > 25:
                avg = sum(acpls) / len(acpls)
                weaknesses.append(
                    f"{phase.title()} ACPL averaging {avg:.1f} cp — consider tuning"
                )

        return weaknesses

    # ── Helpers ───────────────────────────────────────────────────────────────

    @staticmethod
    def _is_win(game: dict) -> bool:
        """Check if Rookie won this game."""
        result = str(game.get("result", "")).strip().lower()
        winner = str(game.get("winner", "")).strip().lower()
        color = str(game.get("rookie_color", "")).strip().lower()

        # 1. Direct winner field
        if winner in ("white", "black"):
            return winner == color

        # 2. Standard PGN result
        if result == "1-0":
            return color == "white"
        if result == "0-1":
            return color == "black"

        # 3. Status string check
        if result == "win":
            return True
        if result == "loss":
            return False
        if result == "mate":
            # If result is "mate", whoever moved last delivered checkmate
            plies = game.get("total_plies", 0)
            if plies > 0:
                last_mover = "white" if plies % 2 == 1 else "black"
                return last_mover == color

        return False

    @staticmethod
    def _is_draw(game: dict) -> bool:
        """Check if this game was a draw."""
        result = str(game.get("result", "")).strip().lower()
        winner = str(game.get("winner", "")).strip().lower()
        if winner == "draw":
            return True
        if result in ("1/2-1/2", "draw", "stalemate"):
            return True
        return False
