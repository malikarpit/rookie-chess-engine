// ============================================================================
// see.hpp — Static Exchange Evaluation (SEE)
// ============================================================================
//
// Static Exchange Evaluation determines the net material outcome of a series
// of captures on a single target square without doing a full alpha-beta search.
//
// Used for:
//   1. Quiescence Search Pruning: Pruning losing captures (SEE < 0).
//   2. Move Ordering: Prioritizing winning/equal captures (SEE >= 0) and
//      demoting losing captures (SEE < 0) below quiet moves.
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/move.hpp"
#include "board/types.hpp"

namespace chess {

/// Compute the static exchange evaluation score of move `m` in position `pos`.
/// Returns the net score in centipawns from the perspective of the moving side.
/// A positive score indicates a winning capture, 0 indicates an equal trade,
/// and a negative score indicates a losing capture.
[[nodiscard]] Score see(const Position& pos, Move m) noexcept;

/// Fast predicate checking whether the static exchange evaluation of `m`
/// is greater than or equal to `threshold` (default 0).
[[nodiscard]] inline bool see_ge(const Position& pos, Move m, Score threshold = 0) noexcept {
    return see(pos, m) >= threshold;
}

} // namespace chess
