// ============================================================================
// heuristic.hpp — Custom static evaluation function
// ============================================================================
//
// INPUTS:   A fully-formed Position (board state only — no search).
// OUTPUTS:  A Score, from White's perspective:
//               positive -> White is better
//               negative -> Black is better
//               0        -> approximately equal
// RESPONSIBILITY: Statically judge how good a position is, without looking
//           at any future moves. Called at leaf/quiescence nodes.
// DOES NOT: Generate a search tree, detect checkmate/stalemate (the search
//           handles mate scores via distance-to-mate conventions, per
//           HEURISTIC_DESIGN_GUIDE.md §10), or mutate the Position.
//
// Weighted-sum model (see HEURISTIC_DESIGN_GUIDE.md §2, §4):
//
//   phase = tapered game-phase value in [0.0, 1.0]
//           (0.0 = opening/full material, 1.0 = bare endgame)
//
//   E(P) = Material(P)
//        + [ (1-phase)*PST_mg(P) + phase*PST_eg(P) ]
//        + w_mobility  * Mobility(P)
//        + KingSafety(P)                      -- already phase-agnostic;
//                                                 dominated by material left
//        + w_pawn      * PawnStructure(P)
//        + w_center    * CenterControl(P)
//        + (1-phase) * Development(P)          -- decays out with phase
//        + PieceActivity(P)
//        + PassedPawns(P)
//
// IMPORTANT — mobility is PSEUDO-legal, not fully legal:
//   The project originally called for "full legal move count" mobility.
//   generate_legal_moves() in movegen.hpp only generates for side_to_move(),
//   so getting a true legal count for the side NOT on move would require
//   either a null-move mechanism (not present in move.hpp) or re-deriving
//   legality filtering here — both add per-eval cost the guide explicitly
//   warns against (§12: evaluate() may run millions of times per search).
//   Mobility here is therefore computed directly from attack bitboards
//   (attacks minus own-occupied squares), which is what virtually every
//   classical engine (Stockfish included) actually uses for evaluation-time
//   mobility, for exactly this reason. It slightly overcounts moves that
//   would leave the king in check, but that's a rare, self-correcting edge
//   case search will catch a ply later — not worth the cost here.
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/types.hpp"

namespace chess::variant {

// ── Tunable weight table ─────────────────────────────────────────────────
//
// Every number the heuristic uses lives here so the A/B experiment log
// (HEURISTIC_DESIGN_GUIDE.md §8) can change one weight at a time without
// touching feature logic. These are *starting* values chosen to be
// reasonable and roughly balanced against each other and against material
// — they are explicitly not tuned yet. Piece values and phase weights are
// NOT duplicated here; they already live in types.hpp
// (PAWN_VALUE.../PHASE_KNIGHT...) and are used directly.

struct HeuristicWeights {
    // Mobility: centipawns per pseudo-legal move (see header note above).
    int mobility_knight = 4;
    int mobility_bishop = 5;
    int mobility_rook   = 2;
    int mobility_queen  = 1;

    // King safety
    int king_shield_missing_penalty = 10;   // per missing shield pawn
    int king_open_file_penalty      = 25;   // own king's file has no pawns at all
    int king_semi_open_file_penalty = 12;   // own king's file has only enemy pawns
    // Indexed by PieceType (PAWN..KING); cost per enemy piece of that type
    // whose attack reaches the king's zone (king square + its 8 neighbors).
    int king_attacker_weight[6] = {10, 20, 20, 40, 80, 0};
    int king_tropism_weight     = 2;        // per unit of (7 - chebyshev distance)

    // Pawn structure (passed pawns are their own feature, see below)
    int doubled_pawn_penalty  = 12;
    int isolated_pawn_penalty = 15;
    int backward_pawn_penalty = 8;
    int connected_pawn_bonus  = 6;

    // Center control — extended c3..f6 zone, extra weight on d4/e4/d5/e5
    int center_core_weight     = 8;
    int center_extended_weight = 2;

    // Development (opening-only; decays as phase -> 1)
    int dev_minor_developed_bonus = 12;   // per minor piece off its home square
    int dev_king_castled_bonus    = 30;
    int dev_uncastled_penalty     = 15;   // lost castling rights without castling
    int dev_early_queen_penalty   = 20;   // queen out while 2+ minors still home

    // Piece activity
    int rook_open_file_bonus      = 20;
    int rook_semi_open_file_bonus = 10;
    int rook_seventh_rank_bonus   = 20;
    int bishop_pair_bonus         = 30;
    int knight_outpost_bonus      = 18;

    // Passed pawns — bonus indexed by relative_rank (0 = own back rank,
    // 7 = promotion rank; ranks 1..6 are the reachable pawn positions).
    int passed_pawn_rank_bonus[8]        = {0, 5, 10, 20, 35, 60, 100, 0};
    int passed_pawn_protected_bonus      = 15;
    int passed_pawn_king_distance_weight = 4;  // per unit of (7 - king distance to promo sq)
    int passed_pawn_blocked_penalty      = 10; // stop square held by an enemy piece
};

// ── Public interface ─────────────────────────────────────────────────────

/// Evaluate `position` statically using the default weight table.
/// Positive = good for White. Must stay fast: called at every quiescence
/// leaf, potentially millions of times per search. No allocation inside,
/// no logging, no search recursion.
[[nodiscard]] int evaluate(const Position& position);

/// Evaluate with an explicit weight table — this is the entry point the
/// tuning harness should call so it can A/B test one weight change at a
/// time (HEURISTIC_DESIGN_GUIDE.md §8) without recompiling per experiment.
[[nodiscard]] int evaluate(const Position& position, const HeuristicWeights& weights);

/// Tapered game-phase value derived from remaining non-pawn material,
/// using the PHASE_KNIGHT/BISHOP/ROOK/QUEEN weights and PHASE_TOTAL already
/// defined in types.hpp. Returns 0.0 at full opening material, 1.0 once
/// only pawns and kings (or close to it) remain. Exposed publicly because
/// both the PST taper and the development decay are driven by it, and a
/// tuning/debug harness will likely want to inspect it directly.
[[nodiscard]] double game_phase(const Position& position);

} // namespace chess::variant
