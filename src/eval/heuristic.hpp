// ============================================================================
// heuristic.hpp — Full tapered evaluation system
// ============================================================================
//
// INPUTS:   Position from position.hpp.
// OUTPUTS:  Score from the side-to-move's perspective (centipawn scale).
// RESPONSIBILITY: Static position evaluation using all features:
//           Material, PST, Mobility, King Safety, Pawn Structure,
//           Center Control, Development, Piece Activity, Passed Pawns.
// DOES NOT: Search, generate moves, or handle terminal positions.
//
// Architecture (docs/12-14):
//   White-centric computation → phase interpolation → side-to-move flip
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/bitboard.hpp"

namespace chess {

// ── Game phase (0=opening, 1=endgame) ───────────────────────────────────────

/// Compute game phase as a float in [0, 1].
/// 0 = opening (all material), 1 = endgame (no non-pawn material).
[[nodiscard]] float compute_phase(const Position& pos);

// ── Piece-Square Tables ────────────────────────────────────────────────────

/// PST value for a piece on a square, for middlegame or endgame.
/// Tables are defined from White's perspective; flip for Black.
namespace pst {

// Midgame tables [PieceType][Square] — from White's perspective (a1=0)
extern const Score MG_TABLE[6][64];

// Endgame tables [PieceType][Square]
extern const Score EG_TABLE[6][64];

} // namespace pst

// ── Full evaluation ────────────────────────────────────────────────────────

/// Full tapered evaluation from the side-to-move's perspective.
/// Replaces the simple material evaluator in search.cpp.
[[nodiscard]] Score heuristic_evaluate(const Position& pos);

} // namespace chess
