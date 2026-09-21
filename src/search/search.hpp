// ============================================================================
// search.hpp — Search engine: negamax alpha-beta with iterative deepening
// ============================================================================
//
// INPUTS:   Position from position.hpp, legal moves from movegen.hpp.
// OUTPUTS:  Best move and score for the current position.
// RESPONSIBILITY: Tree search to find the best move within time/depth limits.
// DOES NOT: Evaluate positions (delegates to evaluate()), generate moves
//           (delegates to movegen), or handle UCI protocol.
//
// Architecture (docs/09):
//   Negamax alpha-beta → iterative deepening → time-bounded
//
// Phase 7: Baseline — negamax + alpha-beta + simple evaluator
// Phase 8: Iterative deepening added here
// Phase 9: Quiescence will extend leaf evaluation
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/move.hpp"
#include "search/tt.hpp"
#include "search/order.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <vector>

namespace chess {

// ── Search limits and callbacks ────────────────────────────────────────────

using SearchInfoCallback = std::function<void(int depth, Score score, uint64_t nodes,
                                              int64_t time_ms, const std::vector<Move>& pv)>;

struct SearchLimits {
    int max_depth = 64;                     // Maximum depth to search
    int64_t max_nodes = 0;                  // Node limit (0 = no limit)
    int move_time_ms = 0;                   // Time per move in ms (0 = no limit)
    int soft_time_ms = 0;                   // Soft time limit in ms (0 = derive from move_time_ms)
    int hard_time_ms = 0;                   // Hard time limit in ms (0 = derive from move_time_ms)
    bool is_fixed_time = false;             // True if fixed movetime game (disable clock banking)
    bool use_book = true;                   // Consult master opening book during timed search
    SearchInfoCallback info_callback{};     // Optional callback invoked per completed iteration
};

// ── Search result ──────────────────────────────────────────────────────────

struct SearchResult {
    Move best_move = Move::none();
    Score score = SCORE_NONE;
    int depth = 0;                          // Completed depth
    uint64_t nodes = 0;                     // Total nodes searched
    int64_t time_ms = 0;                    // Time taken in ms
};

// ── Search state (internal, reset per search call) ─────────────────────────

struct SearchState {
    uint64_t nodes = 0;
    bool stop = false;
    std::chrono::steady_clock::time_point start_time;
    int64_t time_limit_ms = 0;
    Color root_color = WHITE;
    Score root_static_eval = 0;
    TranspositionTable* tt = nullptr;
    MoveOrderer orderer;

    // Check time every N nodes to avoid syscall overhead
    static constexpr int TIME_CHECK_INTERVAL = 2048;

    void check_time() {
        if (time_limit_ms <= 0) return;
        if ((nodes & (TIME_CHECK_INTERVAL - 1)) != 0) return;

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - start_time).count();
        if (elapsed >= time_limit_ms)
            stop = true;
    }
};

// ── Public interface ───────────────────────────────────────────────────────

/// Access the global engine transposition table.
TranspositionTable& get_global_tt();

/// Set global transposition table size in megabytes.
void set_tt_size_mb(size_t mb);

/// Clear the global transposition table.
void clear_tt();

/// Run the search from the given position with the specified limits.
/// Returns the best move found and associated metadata.
SearchResult search(Position& pos, const SearchLimits& limits,
                    TranspositionTable& tt = get_global_tt());

/// Extract Principal Variation line from Transposition Table.
std::vector<Move> extract_pv(Position& pos, TranspositionTable& tt, int max_depth);

/// Get precomputed Late Move Reduction amount for a given depth and move index.
[[nodiscard]] int get_lmr_reduction(int depth, int move_count);

// ── Evaluation ─────────────────────────────────────────────────────────────

/// Evaluate the position from the side to move's perspective.
[[nodiscard]] Score evaluate(const Position& pos);

} // namespace chess
