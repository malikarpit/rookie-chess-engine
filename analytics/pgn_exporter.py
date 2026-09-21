#!/usr/bin/env python3
"""
pgn_exporter.py — Annotated PGN Exporter (Level 4).

Exports games in standard PGN format with embedded evaluation
and clock annotations for import into Lichess, Chess.com, or any PGN viewer.
"""

import os
import time
import logging
from analytics.models import GameRecord, MoveEvent

logger = logging.getLogger("Analytics.PGN")


class PGNExporter:
    """Exports annotated PGN files with [%eval] and [%clk] tags."""

    def __init__(self, reports_dir: str = "analytics/reports"):
        self.reports_dir = reports_dir

    def export(self, record: GameRecord) -> str:
        """Generate annotated PGN and save to disk. Returns PGN text."""
        pgn = self._build_pgn(record)

        os.makedirs(self.reports_dir, exist_ok=True)
        filepath = os.path.join(self.reports_dir, f"game_{record.game_id}.pgn")
        try:
            with open(filepath, "w", encoding="utf-8") as f:
                f.write(pgn)
            logger.info(f"Annotated PGN saved: {filepath}")
        except Exception as e:
            logger.warning(f"Could not save PGN to {filepath}: {e}")

        return pgn

    def _build_pgn(self, record: GameRecord) -> str:
        """Build PGN string with headers and annotated moves."""
        lines = []

        # PGN headers
        lines.append(f'[Event "Lichess Game"]')
        lines.append(f'[Site "lichess.org"]')
        lines.append(f'[Date "{time.strftime("%Y.%m.%d")}"]')
        lines.append(f'[Round "?"]')

        if record.rookie_color == "white":
            lines.append(f'[White "Rooky01"]')
            lines.append(f'[Black "{record.opponent or "Unknown"}"]')
        else:
            lines.append(f'[White "{record.opponent or "Unknown"}"]')
            lines.append(f'[Black "Rooky01"]')

        lines.append(f'[Result "{record.result}"]')
        lines.append(f'[PlyCount "{record.total_plies}"]')
        lines.append(f'[Annotator "Rookie Analytics Engine"]')
        lines.append(f'[TimeControl "{record.time_control}"]')
        lines.append("")

        # Build event lookup by ply
        event_by_ply: dict[int, MoveEvent] = {}
        for event in record.move_events:
            event_by_ply[event.ply] = event

        # Collect all moves from events
        all_moves = []
        for event in record.move_events:
            all_moves.append((event.ply, event.bestmove))

        # Also include opponent moves that we know about
        # (from opponent_last_move fields — these arrive as context)
        opp_moves = {}
        for event in record.move_events:
            if event.opponent_last_move and event.ply > 0:
                opp_moves[event.ply - 1] = event.opponent_last_move

        # Merge and sort by ply
        move_list = {}
        for ply, move in all_moves:
            move_list[ply] = move
        for ply, move in opp_moves.items():
            if ply not in move_list:
                move_list[ply] = move

        sorted_plies = sorted(move_list.keys())

        # Format moves
        move_parts = []
        for ply in sorted_plies:
            move = move_list[ply]
            is_white_move = (ply % 2 == 0)
            move_num = ply // 2 + 1

            if is_white_move:
                prefix = f"{move_num}. "
            else:
                prefix = ""

            # Add annotations if this is a Rookie move with telemetry
            annotation = ""
            if ply in event_by_ply:
                ev = event_by_ply[ply]
                parts = []
                if ev.final_score_cp is not None:
                    if ev.is_mate:
                        parts.append(f"[%eval #{ev.mate_in}]")
                    else:
                        parts.append(f"[%eval {ev.final_score_cp/100:+.2f}]")
                if ev.clock_remaining_ms > 0:
                    clk_sec = ev.clock_remaining_ms // 1000
                    clk_min = clk_sec // 60
                    clk_rem = clk_sec % 60
                    parts.append(f"[%clk {clk_min}:{clk_rem:02d}]")
                if parts:
                    annotation = " {" + " ".join(parts) + "}"

            move_parts.append(f"{prefix}{move}{annotation}")

        # Join moves with wrapping at ~80 chars
        move_text = ""
        current_line = ""
        for part in move_parts:
            if len(current_line) + len(part) + 1 > 78:
                move_text += current_line + "\n"
                current_line = part
            else:
                if current_line:
                    current_line += " " + part
                else:
                    current_line = part
        if current_line:
            move_text += current_line

        lines.append(move_text + f" {record.result}")
        lines.append("")

        return "\n".join(lines)
