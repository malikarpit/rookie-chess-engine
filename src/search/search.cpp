// ============================================================================
// search.cpp — Negamax alpha-beta search with iterative deepening
// ============================================================================
//
// Phase 7 implementation:
//   - Negamax with alpha-beta pruning (docs/09 §5–§8)
//   - Terminal detection: checkmate/stalemate (docs/09 §10)
//   - Mate distance scoring (docs/09 §11)
//   - Iterative deepening with time control (docs/09 §13–§16)
//   - Simple material evaluator (placeholder for Phase 8 heuristic)
//
// ============================================================================
#include "search/search.hpp"
#include "board/movegen.hpp"
#include "board/bitboard.hpp"

#include <algorithm>

namespace chess {

// ── Simple material evaluator (Phase 7 placeholder) ─────────────────────────
// Returns score from the side-to-move's perspective.
// Will be replaced by the full tapered heuristic in Phase 8.

Score evaluate(const Position& pos) {
    Score mg = SCORE_ZERO;

    // Material balance
    for (int pt = PAWN; pt <= QUEEN; ++pt) {
        PieceType ptype = static_cast<PieceType>(pt);
        int white_count = popcount(pos.pieces(WHITE, ptype));
        int black_count = popcount(pos.pieces(BLACK, ptype));
        mg += piece_value(ptype) * (white_count - black_count);
    }

    // Simple positional bonus: center pawns
    Bitboard white_center = pos.pieces(WHITE, PAWN) & CENTER_CORE;
    Bitboard black_center = pos.pieces(BLACK, PAWN) & CENTER_CORE;
    mg += 10 * (popcount(white_center) - popcount(black_center));

    // Return from side-to-move perspective
    return (pos.side_to_move() == WHITE) ? mg : -mg;
}

// ── Negamax alpha-beta ──────────────────────────────────────────────────────

static Score negamax(Position& pos, int depth, Score alpha, Score beta,
                     int ply, SearchState& state) {
    ++state.nodes;
    state.check_time();
    if (state.stop) return SCORE_ZERO;

    // Generate legal moves
    MoveList moves;
    generate_legal_moves(pos, moves);

    // Terminal detection (docs/09 §10)
    if (moves.empty()) {
        if (pos.in_check()) {
            // Checkmate: losing for side to move, prefer shorter mates
            return -SCORE_MATE + ply;
        } else {
            // Stalemate
            return SCORE_DRAW;
        }
    }

    // Depth limit → static evaluation
    if (depth <= 0) {
        return evaluate(pos);
    }

    // Node limit check
    if (state.stop) return SCORE_ZERO;

    Score best = -SCORE_INFINITE;

    for (Move m : moves) {
        pos.make_move(m);

        Score score = -negamax(pos, depth - 1, -beta, -alpha, ply + 1, state);

        pos.unmake_move(m);

        if (state.stop) return SCORE_ZERO;

        if (score > best) {
            best = score;
        }

        if (best > alpha) {
            alpha = best;
        }

        // Beta cutoff
        if (alpha >= beta) {
            break;
        }
    }

    return best;
}

// ── Root search at a fixed depth ────────────────────────────────────────────

static SearchResult root_search(Position& pos, int depth, SearchState& state) {
    SearchResult result;
    result.depth = depth;

    MoveList moves;
    generate_legal_moves(pos, moves);

    if (moves.empty()) {
        // Terminal at root
        result.score = pos.in_check() ? -SCORE_MATE : SCORE_DRAW;
        return result;
    }

    Score alpha = -SCORE_INFINITE;
    Score beta  =  SCORE_INFINITE;
    Score best  = -SCORE_INFINITE;

    for (Move m : moves) {
        pos.make_move(m);

        Score score = -negamax(pos, depth - 1, -beta, -alpha, 1, state);

        pos.unmake_move(m);

        if (state.stop) break;

        if (score > best) {
            best = score;
            result.best_move = m;
            result.score = score;
        }

        if (best > alpha) {
            alpha = best;
        }
    }

    result.nodes = state.nodes;
    return result;
}

// ── Iterative deepening driver (docs/09 §13–§16) ───────────────────────────

SearchResult search(Position& pos, const SearchLimits& limits) {
    SearchState state;
    state.start_time = std::chrono::steady_clock::now();
    state.time_limit_ms = limits.move_time_ms;

    SearchResult completed;
    completed.depth = 0;

    // Fallback: first legal move
    MoveList root_moves;
    generate_legal_moves(pos, root_moves);
    if (root_moves.empty()) {
        completed.score = pos.in_check() ? -SCORE_MATE : SCORE_DRAW;
        return completed;
    }
    completed.best_move = root_moves[0];

    // If only one legal move, return immediately
    if (root_moves.size() == 1) {
        completed.score = SCORE_ZERO;
        completed.depth = 1;
        return completed;
    }

    // Iterative deepening loop
    for (int depth = 1; depth <= limits.max_depth; ++depth) {
        SearchResult iteration = root_search(pos, depth, state);

        // If search was stopped mid-iteration, don't use partial results
        // (docs/09 §15: incomplete iteration must not overwrite last completed)
        if (state.stop) break;

        // Accept completed iteration
        completed = iteration;
        completed.depth = depth;

        auto now = std::chrono::steady_clock::now();
        completed.time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - state.start_time).count();

        // If we found a forced mate, stop searching
        if (is_mate_score(completed.score)) break;

        // Node limit check
        if (limits.max_nodes > 0 && state.nodes >= static_cast<uint64_t>(limits.max_nodes))
            break;
    }

    if (completed.time_ms == 0) {
        auto now = std::chrono::steady_clock::now();
        completed.time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - state.start_time).count();
    }
    completed.nodes = state.nodes;

    return completed;
}

} // namespace chess
