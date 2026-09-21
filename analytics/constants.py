#!/usr/bin/env python3
"""
constants.py — Thresholds, enums, and classification bands for Rookie Analytics.

All tunable parameters are defined here as named constants.
No magic numbers anywhere in the analytics codebase.
"""

from enum import Enum, auto


# ═══════════════════════════════════════════════════════════════════════════════
# MOVE INTENT CLASSIFICATION
# ═══════════════════════════════════════════════════════════════════════════════

class MoveIntent(Enum):
    """Classification of why a move was chosen."""
    BOOK_THEORY = auto()        # Polyglot opening book hit
    FORCED_REPLY = auto()       # Single legal move (no choice)
    MATE_ANNOUNCED = auto()     # Forced checkmate discovered
    TACTICAL_STRIKE = auto()    # Capture/sacrifice with eval gain
    POSITIONAL = auto()         # Quiet improvement, stable eval
    KING_SAFETY = auto()        # Castling or king-related defense
    ENDGAME_MOPUP = auto()      # Cornering opponent king in won endgame
    DEFENSIVE_RETREAT = auto()  # Under pressure, eval dropping
    PROPHYLAXIS = auto()        # Quiet consolidation move

INTENT_SYMBOLS = {
    MoveIntent.BOOK_THEORY:      "📖",
    MoveIntent.FORCED_REPLY:     "⚡",
    MoveIntent.MATE_ANNOUNCED:   "🏁",
    MoveIntent.TACTICAL_STRIKE:  "⚔️",
    MoveIntent.POSITIONAL:       "🧩",
    MoveIntent.KING_SAFETY:      "🛡️",
    MoveIntent.ENDGAME_MOPUP:    "👑",
    MoveIntent.DEFENSIVE_RETREAT:"🔄",
    MoveIntent.PROPHYLAXIS:      "🧱",
}

INTENT_LABELS = {
    MoveIntent.BOOK_THEORY:      "Book Theory",
    MoveIntent.FORCED_REPLY:     "Forced Reply",
    MoveIntent.MATE_ANNOUNCED:   "Mate Announced",
    MoveIntent.TACTICAL_STRIKE:  "Tactical Strike",
    MoveIntent.POSITIONAL:       "Positional Improvement",
    MoveIntent.KING_SAFETY:      "King Safety",
    MoveIntent.ENDGAME_MOPUP:    "Endgame Mop-Up",
    MoveIntent.DEFENSIVE_RETREAT:"Defensive Retreat",
    MoveIntent.PROPHYLAXIS:      "Prophylaxis",
}


# ═══════════════════════════════════════════════════════════════════════════════
# DEPTH STOPPING REASON
# ═══════════════════════════════════════════════════════════════════════════════

class StoppingReason(Enum):
    """Why the engine stopped searching at a particular depth."""
    BOOK_HIT = auto()           # Polyglot book move (0ms)
    SINGLE_LEGAL = auto()       # Only one legal move existed
    MATE_FOUND = auto()         # Forced checkmate discovered
    SOFT_LIMIT = auto()         # Standard time budget exhausted cleanly
    HARD_LIMIT = auto()         # Ran out of hard time limit
    STABLE_CONSENSUS = auto()   # Same move for 4+ depths, banked clock
    EMERGENCY_SCRAMBLE = auto() # Flag-fall avoidance (< 5s remaining)
    PANIC_EXTENSION = auto()    # Extended due to tactical flux
    DEPTH_LIMIT = auto()        # Reached max depth limit
    UNKNOWN = auto()            # Could not determine

STOPPING_SYMBOLS = {
    StoppingReason.BOOK_HIT:           "📖",
    StoppingReason.SINGLE_LEGAL:       "⚡",
    StoppingReason.MATE_FOUND:         "🏁",
    StoppingReason.SOFT_LIMIT:         "⏱️",
    StoppingReason.HARD_LIMIT:         "🚨",
    StoppingReason.STABLE_CONSENSUS:   "✅",
    StoppingReason.EMERGENCY_SCRAMBLE: "🆘",
    StoppingReason.PANIC_EXTENSION:    "⚠️",
    StoppingReason.DEPTH_LIMIT:        "📏",
    StoppingReason.UNKNOWN:            "❓",
}

STOPPING_LABELS = {
    StoppingReason.BOOK_HIT:           "Polyglot Book",
    StoppingReason.SINGLE_LEGAL:       "Forced Reply (1 legal move)",
    StoppingReason.MATE_FOUND:         "Checkmate Discovered",
    StoppingReason.SOFT_LIMIT:         "Soft Limit (budget exhausted)",
    StoppingReason.HARD_LIMIT:         "Hard Limit (time ran out)",
    StoppingReason.STABLE_CONSENSUS:   "Stable Consensus (banked clock)",
    StoppingReason.EMERGENCY_SCRAMBLE: "Emergency Scramble (< 5s)",
    StoppingReason.PANIC_EXTENSION:    "Panic Extension (tactical flux)",
    StoppingReason.DEPTH_LIMIT:        "Depth Limit Reached",
    StoppingReason.UNKNOWN:            "Unknown",
}


# ═══════════════════════════════════════════════════════════════════════════════
# MOVE QUALITY TIERS (for post-game analysis)
# ═══════════════════════════════════════════════════════════════════════════════

class MoveQuality(Enum):
    """Quality classification based on centipawn loss."""
    BEST = auto()
    EXCELLENT = auto()
    GOOD = auto()
    INACCURACY = auto()
    MISTAKE = auto()
    BLUNDER = auto()

# Centipawn loss thresholds (upper bound, exclusive)
QUALITY_THRESHOLDS = {
    MoveQuality.BEST:       10,     # 0-10 cp loss
    MoveQuality.EXCELLENT:  30,     # 10-30 cp loss
    MoveQuality.GOOD:       50,     # 30-50 cp loss
    MoveQuality.INACCURACY: 100,    # 50-100 cp loss
    MoveQuality.MISTAKE:    250,    # 100-250 cp loss
    MoveQuality.BLUNDER:    99999,  # 250+ cp loss
}

QUALITY_SYMBOLS = {
    MoveQuality.BEST:       "⭐",
    MoveQuality.EXCELLENT:  "👍",
    MoveQuality.GOOD:       "✓",
    MoveQuality.INACCURACY: "⚠️",
    MoveQuality.MISTAKE:    "❌",
    MoveQuality.BLUNDER:    "💥",
}

QUALITY_LABELS = {
    MoveQuality.BEST:       "Best Move",
    MoveQuality.EXCELLENT:  "Excellent",
    MoveQuality.GOOD:       "Good",
    MoveQuality.INACCURACY: "Inaccuracy",
    MoveQuality.MISTAKE:    "Mistake",
    MoveQuality.BLUNDER:    "Blunder",
}

def classify_move_quality(cp_loss: float) -> MoveQuality:
    """Classify a centipawn loss into a quality tier."""
    for quality in MoveQuality:
        if cp_loss < QUALITY_THRESHOLDS[quality]:
            return quality
    return MoveQuality.BLUNDER


# ═══════════════════════════════════════════════════════════════════════════════
# OPPONENT BLUNDER DETECTION THRESHOLDS
# ═══════════════════════════════════════════════════════════════════════════════

BLUNDER_THRESHOLD_CP = 300      # |Δcp| >= 300 → Blunder (??)
MISTAKE_THRESHOLD_CP = 150      # |Δcp| >= 150 → Mistake (?)
INACCURACY_THRESHOLD_CP = 80    # |Δcp| >= 80  → Inaccuracy (?!)


# ═══════════════════════════════════════════════════════════════════════════════
# GAME PHASE DETECTION
# ═══════════════════════════════════════════════════════════════════════════════

class GamePhase(Enum):
    OPENING = auto()
    MIDDLEGAME = auto()
    ENDGAME = auto()

PHASE_LABELS = {
    GamePhase.OPENING:    "Opening",
    GamePhase.MIDDLEGAME: "Middlegame",
    GamePhase.ENDGAME:    "Endgame",
}

# Phase boundary constants
OPENING_MAX_PLY = 20            # Plies 1-20 are considered opening
ENDGAME_PIECE_THRESHOLD = 10   # <= 10 pieces remaining = endgame


# ═══════════════════════════════════════════════════════════════════════════════
# ADVANTAGE CLASSIFICATION
# ═══════════════════════════════════════════════════════════════════════════════

class Advantage(Enum):
    EQUAL = auto()
    SLIGHT = auto()
    CLEAR = auto()
    DECISIVE = auto()
    WINNING = auto()

def classify_advantage(score_cp: int) -> Advantage:
    """Classify the position advantage from the leading side's perspective."""
    abs_cp = abs(score_cp)
    if abs_cp < 50:
        return Advantage.EQUAL
    elif abs_cp < 150:
        return Advantage.SLIGHT
    elif abs_cp < 300:
        return Advantage.CLEAR
    elif abs_cp < 700:
        return Advantage.DECISIVE
    else:
        return Advantage.WINNING

ADVANTAGE_LABELS = {
    Advantage.EQUAL:    "Equal",
    Advantage.SLIGHT:   "Slight Advantage",
    Advantage.CLEAR:    "Clear Advantage",
    Advantage.DECISIVE: "Decisive Advantage",
    Advantage.WINNING:  "Winning",
}


# ═══════════════════════════════════════════════════════════════════════════════
# MOMENTUM TRACKER
# ═══════════════════════════════════════════════════════════════════════════════

MOMENTUM_WINDOW = 6             # Rolling window size for momentum calculation
MOMENTUM_SURGE_THRESHOLD = 0.25 # cp/ply average to classify as "surging"
MOMENTUM_SLIP_THRESHOLD = -0.25 # cp/ply average to classify as "slipping"


# ═══════════════════════════════════════════════════════════════════════════════
# CLOCK HEALTH
# ═══════════════════════════════════════════════════════════════════════════════

CLOCK_CRITICAL_MS = 5000        # < 5s remaining = critical
CLOCK_LOW_MS = 15000            # < 15s remaining = low
CLOCK_HEALTHY_MS = 30000        # >= 30s remaining = healthy


# ═══════════════════════════════════════════════════════════════════════════════
# SEARCH DEPTH INFERENCE CONSTANTS
# ═══════════════════════════════════════════════════════════════════════════════

STABLE_CONSENSUS_MIN_DEPTHS = 4  # Consecutive depths with same bestmove
SCORE_VOLATILITY_THRESHOLD = 25  # cp delta between iterations = volatile
DEFAULT_BRANCHING_FACTOR = 3.0   # Fallback EBF when < 2 iterations available


# ═══════════════════════════════════════════════════════════════════════════════
# CASTLING MOVE PATTERNS (UCI notation)
# ═══════════════════════════════════════════════════════════════════════════════

CASTLING_MOVES = {"e1g1", "e1c1", "e8g8", "e8c8"}


# ═══════════════════════════════════════════════════════════════════════════════
# ACPL OUTLIER CAP
# ═══════════════════════════════════════════════════════════════════════════════

ACPL_OUTLIER_CAP = 500  # Cap single-move loss at 500cp to avoid distortion


# ═══════════════════════════════════════════════════════════════════════════════
# TERMINAL CARD FORMATTING
# ═══════════════════════════════════════════════════════════════════════════════

CARD_WIDTH = 82  # Width of terminal decision card in characters
