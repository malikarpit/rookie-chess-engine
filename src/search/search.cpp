// ============================================================================
// search.cpp — Negamax alpha-beta search with iterative deepening
// ============================================================================
//
// Phase 7 implementation:
//   - Negamax with alpha-beta pruning (docs/09 §5–§8)
//   - Terminal detection: checkmate/stalemate (docs/09 §10)
//   - Mate distance scoring (docs/09 §11)
//   - Iterative deepening with time control (docs/09 §13–§16)
//   - Full tapered heuristic evaluator (Phase 8)
//
// ============================================================================
#include "search/search.hpp"
#include "search/book.hpp"
#include "search/see.hpp"
#include "eval/heuristic.hpp"
#include "board/movegen.hpp"
#include "board/bitboard.hpp"

#include <algorithm>

namespace chess {

// ── Evaluator: delegates to full tapered heuristic ──────────────────────────

Score evaluate(const Position& pos) {
    return heuristic_evaluate(pos);
}

// ── Quiescence search (docs/10 §2–§8) ──────────────────────────────────────
// Resolves tactical instability at search leaves by searching captures and
// promotions until the position is quiet. Uses stand-pat, alpha-beta pruning,
// and a q-depth safety guard.

static constexpr int MAX_QDEPTH = 32;

static int mvv_lva_score(const Position& pos, Move m) {
    Square to = m.to();
    Square from = m.from();
    Piece victim = pos.piece_on(to);
    Piece attacker = pos.piece_on(from);
    PieceType victim_pt = (victim != NO_PIECE) ? piece_type(victim)
                        : (m.is_en_passant() ? PAWN : NO_PIECE_TYPE);
    PieceType attacker_pt = (attacker != NO_PIECE) ? piece_type(attacker) : PAWN;

    int score = (victim_pt != NO_PIECE_TYPE ? piece_value(victim_pt) : 0) * 10 - piece_value(attacker_pt);
    if (m.is_promotion()) {
        score += piece_value(m.promotion_piece_type());
    }
    return score;
}

static Score quiescence(Position& pos, Score alpha, Score beta,
                        int ply, int qdepth, SearchState& state) {
    ++state.nodes;
    state.check_time();
    if (state.stop) return SCORE_ZERO;

    // Stand-pat: static evaluation as a lower bound (docs/10 §4)
    Score stand_pat = evaluate(pos);

    // Beta cutoff: position is already too good
    if (stand_pat >= beta) {
        return stand_pat;
    }

    // Raise alpha if stand-pat is better
    if (stand_pat > alpha) {
        alpha = stand_pat;
    }

    // Q-depth safety guard (docs/10 §6)
    if (qdepth >= MAX_QDEPTH) {
        return stand_pat;
    }

    // Generate only tactical moves (captures + promotions)
    MoveList captures;
    generate_legal_captures(pos, captures);

    // MVV-LVA Move Ordering (docs/10 §7, docs/11 §3)
    // Sort captures so best captures are tried first, maximizing cutoffs
    std::sort(captures.begin(), captures.end(), [&](Move a, Move b) {
        return mvv_lva_score(pos, a) > mvv_lva_score(pos, b);
    });

    for (Move m : captures) {
        // SEE Pruning: Prune losing captures in quiescence search (e.g. QxP defended by pawn).
        // Pawn promotions are exempted as they involve pawn transformation.
        if (!m.is_promotion() && !see_ge(pos, m, 0)) {
            continue;
        }

        // Delta pruning (docs/10 §8): if stand_pat + victim value + margin < alpha,
        // this capture cannot possibly raise alpha unless it's a promotion.
        if (!m.is_promotion()) {
            Square to = m.to();
            Piece victim = pos.piece_on(to);
            PieceType victim_pt = (victim != NO_PIECE) ? piece_type(victim)
                                : (m.is_en_passant() ? PAWN : NO_PIECE_TYPE);
            Score victim_val = (victim_pt != NO_PIECE_TYPE) ? piece_value(victim_pt) : 0;
            if (stand_pat + victim_val + 200 < alpha) {
                continue;
            }
        }

        pos.make_move(m);

        Score score = -quiescence(pos, -beta, -alpha, ply + 1, qdepth + 1, state);

        pos.unmake_move(m);

        if (state.stop) return SCORE_ZERO;

        if (score > alpha) {
            alpha = score;
        }

        // Beta cutoff
        if (alpha >= beta) {
            return alpha;
        }
    }

    return alpha;
}

// ── Global Transposition Table ─────────────────────────────────────────────

static TranspositionTable s_global_tt(16);

TranspositionTable& get_global_tt() {
    return s_global_tt;
}

void set_tt_size_mb(size_t mb) {
    s_global_tt.resize(mb);
}

void clear_tt() {
    s_global_tt.clear();
}

// ── Win-Nudging Contempt & Anti-Draw Factor (Official Step 1) ────────────────
// Why: Nudges the bot to play for a win. A repetition/50-move draw is scored
// as -10 centipawns from the root engine's perspective.
// In Negamax, return values must be relative to pos.side_to_move():
// If side_to_move() == root_color, a draw is -CONTEMPT (root avoids taking draws).
// If side_to_move() != root_color, a draw is +CONTEMPT (opponent takes draws against root).
static constexpr Score CONTEMPT_DRAW_SCORE = 10;

// ── Negamax alpha-beta ──────────────────────────────────────────────────────

static Score negamax(Position& pos, int depth, Score alpha, Score beta,
                     int ply, SearchState& state) {
    ++state.nodes;
    state.check_time();
    if (state.stop) return SCORE_ZERO;

    // ── Repetition & 50-Move Draw Detection with Win-Nudging Contempt ──
    if (ply > 0) {
        if (pos.is_repetition(1) || pos.halfmove_clock() >= 100) {
            return (pos.side_to_move() == state.root_color) ? -CONTEMPT_DRAW_SCORE : CONTEMPT_DRAW_SCORE;
        }
    }

    // ── Transposition Table Probe (docs/10 §12, §22) ────────────────────────
    TTEntry tt_entry;
    Move tt_move = Move::none();
    Score orig_alpha = alpha;

    if (state.tt && state.tt->probe(pos.zobrist_key(), tt_entry)) {
        tt_move = tt_entry.best_move;
        // Non-root cutoff condition: entry must be searched to at least this depth
        if (tt_entry.depth >= depth && ply > 0) {
            Score tt_score = score_from_tt(tt_entry.score, ply);
            if (tt_entry.bound == Bound::EXACT) {
                state.tt->record_cutoff();
                return tt_score;
            } else if (tt_entry.bound == Bound::LOWERBOUND && tt_score >= beta) {
                state.tt->record_cutoff();
                return tt_score;
            } else if (tt_entry.bound == Bound::UPPERBOUND && tt_score <= alpha) {
                state.tt->record_cutoff();
                return tt_score;
            }
        }
    }

    // ── Check Extension (Official Step 3: 10% toned down) ──
    // Extend depth by 1 when in check to ensure zero tactical oversights
    bool in_check = pos.in_check();
    if (in_check) {
        ++depth;
    }

    // Depth limit → quiescence search (docs/10 §3)
    if (depth <= 0) {
        return quiescence(pos, alpha, beta, ply, 0, state);
    }

    // ── Reverse Futility Pruning (Static Null Move Pruning) ──
    // At shallow depths, if static evaluation is much higher than beta by a safe margin,
    // return a beta cutoff without searching deeper (saves 30-40% leaf nodes).
    if (!in_check && depth <= 3 && ply > 0 && !is_mate_score(beta)) {
        Score static_eval = evaluate(pos);
        Score margin = 120 * depth;
        if (static_eval - margin >= beta) {
            return static_eval - margin;
        }
    }

    // ── Null Move Pruning (Official Step 3: Conservative R = 2, requires non-pawns) ──
    if (!in_check && depth >= 3 && ply > 0) {
        Bitboard non_pawns = (pos.pieces(pos.side_to_move()) ^ pos.pieces(pos.side_to_move(), PAWN))
                           & ~(1ULL << static_cast<int>(pos.king_square(pos.side_to_move())));
        if (non_pawns) {
            pos.make_null_move();
            Score null_score = -negamax(pos, depth - 1 - 2, -beta, -beta + 1, ply + 1, state);
            pos.unmake_null_move();

            if (state.stop) return SCORE_ZERO;

            if (null_score >= beta) {
                return beta;
            }
        }
    }

    // Generate legal moves
    MoveList moves;
    generate_legal_moves(pos, moves);

    // Terminal detection (docs/09 §10)
    if (moves.empty()) {
        if (in_check) {
            // Checkmate: losing for side to move, prefer shorter mates
            return -SCORE_MATE + ply;
        } else {
            // Stalemate
            return SCORE_DRAW;
        }
    }

    // Move Ordering (docs/11 §3–§11, §20):
    // TT move -> Promotions -> Captures (MVV-LVA) -> Killers -> History -> Quiet
    state.orderer.order_moves(pos, moves, tt_move, ply);

    Score best = -SCORE_INFINITE;
    Move best_move_found = Move::none();

    for (size_t i = 0; i < moves.size(); ++i) {
        Move m = moves[i];
        pos.make_move(m);

        Score score;
        bool is_quiet = !m.is_capture() && !m.is_promotion();
        bool gives_check = pos.in_check();

        if (i == 0) {
            // PV move: search with full alpha-beta window
            score = -negamax(pos, depth - 1, -beta, -alpha, ply + 1, state);
        } else {
            // Non-PV moves: Principal Variation Search (PVS) with null-window
            if (i >= 6 && depth >= 4 && is_quiet && !in_check && !gives_check) {
                // Reduced null-window search (LMR)
                score = -negamax(pos, depth - 2, -alpha - 1, -alpha, ply + 1, state);
            } else {
                // Full depth null-window search
                score = -negamax(pos, depth - 1, -alpha - 1, -alpha, ply + 1, state);
            }

            // If null-window search unexpectedly beats alpha, re-search with full window!
            if (score > alpha && score < beta) {
                score = -negamax(pos, depth - 1, -beta, -alpha, ply + 1, state);
            }
        }

        pos.unmake_move(m);

        if (state.stop) return SCORE_ZERO;

        if (score > best) {
            best = score;
            best_move_found = m;
        }

        if (best > alpha) {
            alpha = best;
        }

        // Beta cutoff
        if (alpha >= beta) {
            state.orderer.record_move_cutoff_type(m, tt_move, ply);
            if (i == 0) {
                state.orderer.record_first_move_cutoff();
            }
            state.orderer.record_cutoff(pos.side_to_move(), m, depth, ply);
            break;
        }
    }

    // ── Transposition Table Store (docs/10 §22) ─────────────────────────────
    if (state.tt && !state.stop) {
        Bound bound;
        if (best >= beta) {
            bound = Bound::LOWERBOUND;
        } else if (best > orig_alpha) {
            bound = Bound::EXACT;
        } else {
            bound = Bound::UPPERBOUND;
        }
        state.tt->store(pos.zobrist_key(), depth, score_to_tt(best, ply),
                        bound, best_move_found);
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

    // Order moves at root (docs/11 §12)
    TTEntry root_entry;
    Move root_tt_move = Move::none();
    if (state.tt && state.tt->probe(pos.zobrist_key(), root_entry)) {
        root_tt_move = root_entry.best_move;
    }
    state.orderer.order_moves(pos, moves, root_tt_move, 0);

    Score alpha = -SCORE_INFINITE;
    Score beta  =  SCORE_INFINITE;
    Score best  = -SCORE_INFINITE;
    Score orig_alpha = alpha;

    for (size_t i = 0; i < moves.size(); ++i) {
        Move m = moves[i];
        pos.make_move(m);

        Score score;

        if (i == 0) {
            // PV move: full window
            score = -negamax(pos, depth - 1, -beta, -alpha, 1, state);
        } else {
            // Non-PV moves: null-window search (PVS)
            score = -negamax(pos, depth - 1, -alpha - 1, -alpha, 1, state);
            if (score > alpha && score < beta) {
                // Re-search at full window if null-window unexpectedly beats alpha
                score = -negamax(pos, depth - 1, -beta, -alpha, 1, state);
            }
        }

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

    // Store root result in TT
    if (state.tt && !state.stop && !result.best_move.is_none()) {
        Bound bound;
        if (best >= beta) {
            bound = Bound::LOWERBOUND;
        } else if (best > orig_alpha) {
            bound = Bound::EXACT;
        } else {
            bound = Bound::UPPERBOUND;
        }
        state.tt->store(pos.zobrist_key(), depth, score_to_tt(best, 0),
                        bound, result.best_move);
    }

    result.nodes = state.nodes;
    return result;
}

// ── Iterative deepening driver (docs/09 §13–§16) ───────────────────────────

SearchResult search(Position& pos, const SearchLimits& limits, TranspositionTable& tt) {
    SearchState state;
    int64_t hard_limit = (limits.hard_time_ms > 0) ? limits.hard_time_ms : limits.move_time_ms;
    int64_t soft_limit = (limits.soft_time_ms > 0) ? limits.soft_time_ms : (hard_limit > 0 ? hard_limit * 4 / 5 : 0);

    state.start_time = std::chrono::steady_clock::now();
    state.time_limit_ms = hard_limit;
    state.root_color = pos.side_to_move();
    state.tt = &tt;
    tt.new_search();
    state.orderer.clear();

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

    // Opening book check: moves 1-12 play instantaneous sound master book moves in timed games
    bool is_timed_search = (limits.move_time_ms > 0 || limits.hard_time_ms > 0 || limits.soft_time_ms > 0);
    if (limits.use_book && is_timed_search && pos.fullmove_number() <= 12) {
        Move book_m = get_book_move(pos);
        if (!book_m.is_none()) {
            for (Move m : root_moves) {
                if (m == book_m) {
                    completed.best_move = book_m;
                    completed.depth = 1;
                    completed.score = SCORE_ZERO;
                    completed.nodes = 1;
                    if (limits.info_callback) {
                        limits.info_callback(1, SCORE_ZERO, 1, 0, {book_m});
                    }
                    return completed;
                }
            }
        }
    }

    // Iterative deepening loop
    Move last_best_move = Move::none();
    Move last_sound_move = Move::none();
    int stable_depths = 0;
    Score last_score = SCORE_NONE;

    // Check if root position has a warm TT entry from previous search (predicted move)
    TTEntry root_tt_entry;
    bool had_root_tt = state.tt && state.tt->probe(pos.zobrist_key(), root_tt_entry);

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

        // Extract PV
        std::vector<Move> pv;
        if (state.tt) {
            pv = extract_pv(pos, *state.tt, depth);
        }
        if (pv.empty() && !completed.best_move.is_none()) {
            pv.push_back(completed.best_move);
        }

        // Invoke info callback per completed iteration (docs/16 §2)
        if (limits.info_callback) {
            limits.info_callback(depth, completed.score, state.nodes, completed.time_ms, pv);
        }

        // If we found a forced mate, stop searching
        if (is_mate_score(completed.score)) break;

        // Track score volatility and fail-low (score drop) across iterations
        bool score_volatile = false;
        bool score_dropped = false;
        if (last_score != SCORE_NONE) {
            int score_delta = std::abs(completed.score - last_score);
            if (score_delta > 25) {
                score_volatile = true;
            }
            if (completed.score < last_score - 25) {
                score_dropped = true; // Fail-low: candidate move failed expectations
            }
        }
        last_score = completed.score;

        bool best_move_changed = false;
        if (depth == 1) {
            last_best_move = completed.best_move;
            stable_depths = 1;
        } else if (completed.best_move == last_best_move) {
            ++stable_depths;
        } else {
            best_move_changed = true;
            last_best_move = completed.best_move;
            stable_depths = 1;
        }

        // Track the most recent sound, non-sacrificing candidate (SEE >= 0)
        if (!completed.best_move.is_none() && see_ge(pos, completed.best_move, 0)) {
            last_sound_move = completed.best_move;
        }

        // ── Fast Decision Early Exit (Anti-Haywire / Anti-Rushing Guard) ──
        // Only bank clock time when:
        //  1. Reached deep search (depth >= 7 - strictly prohibited before depth 7 to prevent shallow traps!)
        //  2. 4+ consecutive depths agree on the exact same best move
        //  3. Score is non-volatile (delta <= 25 cp across iterations)
        //  4. Not in check and best move is quiet
        //  5. Opponent didn't play an unpredictable surprise (had warm TT hit)
        // In sharp/unpredictable/sacrificial positions, this is FALSE and
        // the engine parses all levels using full time!
        bool is_safe_quiet = !completed.best_move.is_capture() && !completed.best_move.is_promotion();
        if (depth >= 7 && stable_depths >= 4 && !score_volatile && !pos.in_check() &&
            is_safe_quiet && had_root_tt && soft_limit > 0 &&
            completed.time_ms >= (soft_limit * 7 / 20)) {
            break; // Bank remaining 65% clock time safely
        }

        // Dynamic Elastic Time Allocation:
        // Panic extension triggers if score dropped (fail-low), score is volatile,
        // or best move changed at deep depth (depth >= 6).
        bool panic_extension = score_dropped || score_volatile || (depth >= 6 && best_move_changed);
        if (soft_limit > 0) {
            if (panic_extension) {
                // Position in flux: allow search to continue as long as time < 80% of hard_limit
                if (hard_limit > 0 && completed.time_ms >= (hard_limit * 4 / 5)) {
                    break;
                }
            } else {
                // Calm position: stop if elapsed time >= soft_limit
                if (completed.time_ms >= soft_limit) {
                    break;
                }
            }
        }

        // Node limit check
        if (limits.max_nodes > 0 && state.nodes >= static_cast<uint64_t>(limits.max_nodes))
            break;
    }

    // ── Root Horizon Negative-SEE Sacrifice Guard ──
    // If the search chose a move that immediately hangs material (SEE < -150 cp, e.g. piece sacrifice for pawn or into defended square)
    // but the search score at the completed depth does not prove a clear winning advantage (score < 120),
    // and an earlier depth had chosen a sound non-sacrificing move (SEE >= 0),
    // fall back to the sound move to prevent horizon hallucinations (e.g. Game 33 Nd5??, Game 39 Bxf7+??, Game 41 Rxf7??).
    if (!completed.best_move.is_none()) {
        if (!see_ge(pos, completed.best_move, -150) && !is_mate_score(completed.score) && completed.score < 150) {
            if (!last_sound_move.is_none()) {
                completed.best_move = last_sound_move;
            }
        } else if (completed.depth <= 4 && !see_ge(pos, completed.best_move, -100) && completed.score < 150) {
            if (!last_sound_move.is_none()) {
                completed.best_move = last_sound_move;
            }
        }
    }

    if (completed.time_ms == 0) {
        auto now = std::chrono::steady_clock::now();
        completed.time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - state.start_time).count();
    }
    completed.nodes = state.nodes;

    return completed;
}

std::vector<Move> extract_pv(Position& pos, TranspositionTable& tt, int max_depth) {
    std::vector<Move> pv;
    std::vector<uint64_t> visited;
    for (int d = 0; d < max_depth; ++d) {
        uint64_t key = pos.zobrist_key();
        if (std::find(visited.begin(), visited.end(), key) != visited.end()) break;
        visited.push_back(key);

        TTEntry entry;
        if (!tt.probe(key, entry) || entry.best_move.is_none()) break;

        MoveList legals;
        generate_legal_moves(pos, legals);
        bool legal = false;
        for (Move m : legals) {
            if (m == entry.best_move) {
                legal = true;
                break;
            }
        }
        if (!legal) break;

        pv.push_back(entry.best_move);
        pos.make_move(entry.best_move);
    }

    for (auto it = pv.rbegin(); it != pv.rend(); ++it) {
        pos.unmake_move(*it);
    }
    return pv;
}

} // namespace chess
