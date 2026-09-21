#!/usr/bin/env python3
"""
draw_resign_advisory.py — Optional Draw Offer & Resignation Heuristics

================================================================================
STATUS: ARCHITECTURAL ADVISORY / NOT ACTIVELY INTEGRATED (OPT-IN ONLY)
================================================================================
Rookie currently plays all tournament games to decisive checkmate, stalemate,
or standard three-fold repetition / 50-move draws.

This module provides clean, tested evaluation-tracking logic for automatic
resignation and draw offering, ready to be plugged into lichess_adapter.py
if you ever wish to activate it in the future.
"""

from collections import deque
import logging

logger = logging.getLogger("DrawResignAdvisory")


class ConsecutiveScoreTracker:
    """
    Maintains a rolling window of recent engine evaluations (in centipawns)
    to detect sustained losing or dead-drawn positions.
    """

    def __init__(self, history_len: int = 15):
        self.scores: deque[int] = deque(maxlen=history_len)

    def record_score(self, score_cp: int):
        """Records the centipawn score of the engine's best move."""
        self.scores.append(score_cp)

    def clear(self):
        self.scores.clear()

    def should_resign(self, threshold_cp: int = -1200, min_consecutive: int = 4) -> bool:
        """
        Advises resignation ONLY if the engine has evaluated itself as down by
        at least `threshold_cp` (e.g. -1200 cp = down more than a queen)
        for at least `min_consecutive` consecutive plies.
        """
        if len(self.scores) < min_consecutive:
            return False
        recent = list(self.scores)[-min_consecutive:]
        return all(s <= threshold_cp for s in recent)

    def should_offer_draw(self, remaining_pieces: int,
                          threshold_cp: int = 15,
                          min_consecutive: int = 10,
                          max_pieces: int = 8) -> bool:
        """
        Advises offering a draw ONLY if:
          1. The position has entered a low-material endgame (pieces <= max_pieces).
          2. The evaluation has remained dead equal (|score| <= threshold_cp)
             for at least `min_consecutive` plies.
        """
        if remaining_pieces > max_pieces:
            return False
        if len(self.scores) < min_consecutive:
            return False
        recent = list(self.scores)[-min_consecutive:]
        return all(abs(s) <= threshold_cp for s in recent)

    def should_accept_draw_offer(self, current_score_cp: int, min_acceptable_cp: int = -50) -> bool:
        """
        Advises accepting an opponent's draw offer if our evaluation is <= 0 cp
        or only slightly worse (>= min_acceptable_cp). Never accepts a draw
        if Rookie holds a clear winning advantage.
        """
        return current_score_cp <= min_acceptable_cp
