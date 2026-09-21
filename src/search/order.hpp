// ============================================================================
// order.hpp — Move Ordering System
// ============================================================================
//
// INPUTS:   Position from position.hpp, MoveList from movegen.hpp,
//           cached TT move from tt.hpp, search ply, search depth.
// OUTPUTS:  Permuted MoveList with highest-priority moves at the front.
// RESPONSIBILITY: Score and rank candidate moves to maximize Alpha-Beta
//                 pruning efficiency without adding, removing, or altering moves.
// DOES NOT: Validate move legality (assumes input moves are legal) or
//           perform board state make/unmake.
//
// Ordering Priority Hierarchy (docs/11 §3, §11, §26):
//   1. Transposition Table best move   (score ~1,000,000)
//   2. Promotions                      (score ~900,000 + promo value)
//   3. Good / equal captures (MVV-LVA) (score ~100,000 + MVV-LVA)
//   4. Killer moves (slot 0: ~90,000, slot 1: ~80,000)
//   5. History heuristic quiet moves   (score 0 .. 50,000)
//   6. Other quiet moves               (score 0)
//
// ============================================================================
#pragma once

#include "board/types.hpp"
#include "board/move.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"

#include <array>
#include <cstdint>
#include <cstddef>

namespace chess {

// Maximum ply supported for ply-indexed heuristics (killers)
constexpr int MAX_SEARCH_PLY = 128;

// ── Move Ordering Statistics (docs/11 §17) ──────────────────────────────────

struct OrderStats {
    uint64_t total_cutoffs{0};
    uint64_t first_move_cutoffs{0};
    uint64_t tt_cutoffs{0};
    uint64_t capture_cutoffs{0};
    uint64_t killer_cutoffs{0};
    uint64_t history_cutoffs{0};

    void reset() noexcept {
        total_cutoffs = 0;
        first_move_cutoffs = 0;
        tt_cutoffs = 0;
        capture_cutoffs = 0;
        killer_cutoffs = 0;
        history_cutoffs = 0;
    }

    [[nodiscard]] double first_move_cutoff_rate() const noexcept {
        return total_cutoffs > 0 ? static_cast<double>(first_move_cutoffs) / static_cast<double>(total_cutoffs) : 0.0;
    }
};

// ── Move Orderer Class (docs/11 §7–§11, §18–§20) ────────────────────────────

class MoveOrderer {
public:
    MoveOrderer();

    /// Reset all killer moves and history scores (called at start of a new search).
    void clear() noexcept;

    /// Score a single candidate move according to the ordering hierarchy.
    [[nodiscard]] int score_move(const Position& pos, Move m, Move tt_move, int ply, Move prev_move = Move::none()) const noexcept;

    /// Sort the given move list in descending order of priority in-place.
    /// Preserves exact move set and legality (docs/11 §2).
    void order_moves(const Position& pos, MoveList& moves, Move tt_move, int ply, Move prev_move = Move::none()) const noexcept;

    /// Record a beta cutoff caused by a quiet move to update killer, countermove, and history tables.
    void record_cutoff(Color us, Move m, int depth, int ply, Move prev_move = Move::none()) noexcept;

    /// Record a history malus for a quiet move that was searched but failed to cause a beta cutoff.
    void record_history_malus(Color us, Move m, int depth) noexcept;

    /// Access killer moves for inspection/tests.
    [[nodiscard]] Move killer(int ply, int slot) const noexcept {
        if (ply >= 0 && ply < MAX_SEARCH_PLY && slot >= 0 && slot < 2)
            return killers_[ply][slot];
        return Move::none();
    }

    /// Access countermove for inspection/tests.
    [[nodiscard]] Move counter_move(Square from, Square to) const noexcept {
        return counter_moves_[static_cast<int>(from)][static_cast<int>(to)];
    }

    /// Access history score for inspection/tests.
    [[nodiscard]] int history_score(Color us, Square from, Square to) const noexcept {
        return history_[static_cast<int>(us)][static_cast<int>(from)][static_cast<int>(to)];
    }

    /// Diagnostic statistics.
    [[nodiscard]] const OrderStats& stats() const noexcept { return stats_; }
    void reset_stats() noexcept { stats_.reset(); }
    void record_first_move_cutoff() noexcept { ++stats_.first_move_cutoffs; }
    void record_move_cutoff_type(Move m, Move tt_move, int ply) noexcept;

private:
    // Killer table: 2 slots per search ply (docs/11 §18)
    Move killers_[MAX_SEARCH_PLY][2];

    // Countermove table: [from_sq][to_sq] of previous move -> refuting countermove
    Move counter_moves_[64][64];

    // History table: [Color][from_sq][to_sq] (docs/11 §19)
    int history_[2][64][64];

    // Diagnostic performance counters
    mutable OrderStats stats_{};

    // Age / decay history scores when approaching saturation threshold
    void age_history() noexcept;
};

} // namespace chess
