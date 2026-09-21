#!/usr/bin/env python3
"""
models.py — Immutable data classes for Rookie Analytics.

These are the structured data types that flow through the analytics pipeline.
All classes use frozen dataclasses for safety and hashability.
"""

from dataclasses import dataclass, field
from typing import Optional
from analytics.constants import MoveIntent, StoppingReason, MoveQuality, GamePhase


@dataclass
class IterationInfo:
    """One completed iteration of iterative deepening."""
    depth: int = 0
    score_cp: Optional[int] = None
    is_mate: bool = False
    mate_in: int = 0
    nodes: int = 0
    time_ms: int = 0
    nps: int = 0
    pv: list[str] = field(default_factory=list)

    @property
    def score_display(self) -> str:
        if self.is_mate:
            return f"M{self.mate_in}"
        if self.score_cp is not None:
            return f"{self.score_cp / 100:+.2f}"
        return "?"


@dataclass
class MoveEvent:
    """Complete telemetry data for a single move decision."""
    game_id: str = ""
    ply: int = 0
    bestmove: str = ""
    final_depth: int = 0
    final_score_cp: Optional[int] = None
    is_mate: bool = False
    mate_in: int = 0
    total_nodes: int = 0
    total_time_ms: int = 0
    nps: int = 0
    pv: list[str] = field(default_factory=list)
    iterations: list[IterationInfo] = field(default_factory=list)
    clock_remaining_ms: int = 0
    clock_increment_ms: int = 0
    opponent_last_move: Optional[str] = None
    moves: list[str] = field(default_factory=list)
    opponent: str = ""
    rookie_color: str = ""
    opp_clock_ms: int = 0
    initial_fen: str = "startpos"

    @property
    def score_display(self) -> str:
        if self.is_mate:
            return f"M{self.mate_in}"
        if self.final_score_cp is not None:
            return f"{self.final_score_cp / 100:+.2f}"
        return "?"

    @property
    def is_book_move(self) -> bool:
        return (self.final_depth <= 1 and self.total_nodes <= 1
                and self.total_time_ms == 0 and self.ply <= 24)

    @property
    def is_forced_move(self) -> bool:
        return (self.final_depth <= 1 and self.total_nodes <= 1
                and self.total_time_ms == 0 and self.ply > 24)


@dataclass
class MoveAnalysis:
    """Enriched analysis result for a move, produced by the explainer."""
    event: MoveEvent
    intent: MoveIntent = MoveIntent.POSITIONAL
    stopping_reason: StoppingReason = StoppingReason.UNKNOWN
    intent_detail: str = ""
    stopping_detail: str = ""
    projected_next_depth_ms: int = 0
    effective_branching_factor: float = 0.0
    eval_delta_cp: int = 0
    clock_health: str = "Healthy"
    phase: GamePhase = GamePhase.MIDDLEGAME


@dataclass
class MoveQualityResult:
    """Quality classification for a single move in post-game analysis."""
    ply: int = 0
    move: str = ""
    quality: MoveQuality = MoveQuality.GOOD
    cp_loss: float = 0.0
    eval_before: Optional[int] = None
    eval_after: Optional[int] = None


@dataclass
class CriticalMoment:
    """A significant turning point in the game."""
    ply: int = 0
    move: str = ""
    eval_before: Optional[int] = None
    eval_after: Optional[int] = None
    delta_cp: int = 0
    description: str = ""
    is_opponent_error: bool = False


@dataclass
class PhaseStats:
    """Aggregate statistics for a game phase (opening/middlegame/endgame)."""
    phase: GamePhase = GamePhase.OPENING
    ply_start: int = 0
    ply_end: int = 0
    move_count: int = 0
    avg_depth: float = 0.0
    avg_time_ms: float = 0.0
    avg_nps: float = 0.0
    acpl: float = 0.0
    notes: str = ""


@dataclass
class GameRecord:
    """Complete record of a finished game with all analytics data."""
    game_id: str = ""
    opponent: str = ""
    time_control: str = ""
    result: str = ""         # "1-0", "0-1", "1/2-1/2"
    winner: str = ""         # "white", "black", "draw"
    rookie_color: str = ""   # "white" or "black"
    total_plies: int = 0
    move_events: list[MoveEvent] = field(default_factory=list)
    move_analyses: list[MoveAnalysis] = field(default_factory=list)
    move_qualities: list[MoveQualityResult] = field(default_factory=list)
    critical_moments: list[CriticalMoment] = field(default_factory=list)
    phase_stats: list[PhaseStats] = field(default_factory=list)
    acpl: float = 0.0
    accuracy_pct: float = 0.0
    book_depth: int = 0
    avg_depth: float = 0.0
    avg_nps: int = 0
    time_used_pct: float = 0.0
    final_clock_ms: int = 0
    start_time: str = ""
    end_time: str = ""
    opening_name: str = ""
    opening_eco: str = ""

    def to_career_dict(self) -> dict:
        """Serialize to lightweight dict for career ledger (JSONL)."""
        quality_counts = {}
        for mq in self.move_qualities:
            label = mq.quality.name.lower()
            quality_counts[label] = quality_counts.get(label, 0) + 1

        phase_acpl = {}
        for ps in self.phase_stats:
            phase_acpl[ps.phase.name.lower()] = round(ps.acpl, 1)

        return {
            "game_id": self.game_id,
            "timestamp": self.end_time,
            "opponent": self.opponent,
            "time_control": self.time_control,
            "result": self.result,
            "winner": self.winner,
            "rookie_color": self.rookie_color,
            "total_plies": self.total_plies,
            "acpl": round(self.acpl, 1),
            "accuracy_pct": round(self.accuracy_pct, 1),
            "book_depth": self.book_depth,
            "opening_name": self.opening_name,
            "opening_eco": self.opening_eco,
            "avg_depth": round(self.avg_depth, 1),
            "avg_nps": self.avg_nps,
            "time_used_pct": round(self.time_used_pct, 1),
            "final_clock_ms": self.final_clock_ms,
            "critical_moments": len(self.critical_moments),
            "phase_acpl": phase_acpl,
            "move_quality": quality_counts,
        }
