// ============================================================================
// movegen.hpp — Legal move generation
// ============================================================================
//
// INPUTS:   Position state from position.hpp.
// OUTPUTS:  List of legal moves for the side to move.
// RESPONSIBILITY: Generate all pseudo-legal moves, then filter for legality
//           using make/unmake + king-safety check.
// DOES NOT: Order moves, search, or evaluate.
//
// Architecture (docs/06 §5):
//   generatePseudoLegal → make candidate → is own king in check? → keep/reject
//
// ============================================================================
#pragma once

#include "position.hpp"
#include "move.hpp"
#include "bitboard.hpp"

#include <vector>

namespace chess {

// ── Move list type ─────────────────────────────────────────────────────────

using MoveList = std::vector<Move>;

// ── Public interface ───────────────────────────────────────────────────────

/// Generate all legal moves for the side to move.
void generate_legal_moves(Position& pos, MoveList& moves);

/// Generate only legal capture moves (for quiescence search).
void generate_legal_captures(Position& pos, MoveList& moves);

// ── Perft ──────────────────────────────────────────────────────────────────

/// Count leaf nodes at the given depth (move generation correctness tool).
uint64_t perft(Position& pos, int depth);

} // namespace chess
