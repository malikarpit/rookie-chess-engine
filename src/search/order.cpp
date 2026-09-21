// ============================================================================
// order.cpp — Move Ordering implementation
// ============================================================================

#include "search/order.hpp"
#include "search/see.hpp"

#include <cstring>
#include <algorithm>

namespace chess {

MoveOrderer::MoveOrderer() {
    clear();
}

void MoveOrderer::clear() noexcept {
    for (int p = 0; p < MAX_SEARCH_PLY; ++p) {
        killers_[p][0] = Move::none();
        killers_[p][1] = Move::none();
    }
    for (int f = 0; f < 64; ++f) {
        for (int t = 0; t < 64; ++t) {
            counter_moves_[f][t] = Move::none();
        }
    }
    std::memset(history_, 0, sizeof(history_));
    stats_.reset();
}

int MoveOrderer::score_move(const Position& pos, Move m, Move tt_move, int ply, Move prev_move) const noexcept {
    // 1. Transposition Table move (highest priority)
    if (!tt_move.is_none() && m == tt_move) {
        return 1'000'000;
    }

    // 2. Promotions — SEE-aware scoring (Bug #2 fix)
    // A promotion onto a defended square (e.g. f1=Q into Nxf1) is a losing
    // tactical move and must be demoted, not given top priority.
    if (m.is_promotion()) {
        if (see_ge(pos, m, 0)) {
            return 900'000 + piece_value(m.promotion_piece_type());
        } else {
            // Losing promotion: demote to losing-capture tier
            return -50'000 + piece_value(m.promotion_piece_type());
        }
    }

    // 3. Captures scored by MVV-LVA and partitioned by SEE
    if (m.is_capture()) {
        Square to = m.to();
        Square from = m.from();
        Piece victim = pos.piece_on(to);
        Piece attacker = pos.piece_on(from);
        PieceType victim_pt = (victim != NO_PIECE) ? piece_type(victim)
                            : (m.is_en_passant() ? PAWN : NO_PIECE_TYPE);
        PieceType attacker_pt = (attacker != NO_PIECE) ? piece_type(attacker) : PAWN;
        int mvv_lva = (victim_pt != NO_PIECE_TYPE ? piece_value(victim_pt) : 0) * 100 - piece_value(attacker_pt);
        if (see_ge(pos, m, 0)) {
            return 100'000 + mvv_lva;
        } else {
            // Losing captures (SEE < 0): demoted below quiet moves and killers
            return -50'000 + mvv_lva;
        }
    }

    // 4. Killer moves (quiet moves that recently caused cutoffs at this ply)
    if (ply >= 0 && ply < MAX_SEARCH_PLY) {
        if (m == killers_[ply][0]) return 90'000;
        if (m == killers_[ply][1]) return 80'000;
    }

    // 4b. Countermove heuristic: quiet refutation to opponent's previous move
    if (!prev_move.is_none()) {
        if (m == counter_moves_[static_cast<int>(prev_move.from())][static_cast<int>(prev_move.to())]) {
            return 75'000;
        }
    }

    // 5. History heuristic (quiet moves that caused cutoffs elsewhere in search)
    Color us = pos.side_to_move();
    return history_[static_cast<int>(us)][static_cast<int>(m.from())][static_cast<int>(m.to())];
}

void MoveOrderer::order_moves(const Position& pos, MoveList& moves, Move tt_move, int ply, Move prev_move) const noexcept {
    if (moves.size() <= 1) return;

    // Precompute scores on stack (zero heap allocations)
    int scores[256];
    const size_t n = moves.size();
    for (size_t i = 0; i < n; ++i) {
        scores[i] = score_move(pos, moves[i], tt_move, ply, prev_move);
    }

    // In-place insertion sort (cache-friendly, fast for N <= 40)
    for (size_t i = 1; i < n; ++i) {
        Move key_move = moves[i];
        int key_score = scores[i];
        size_t j = i;
        while (j > 0 && scores[j - 1] < key_score) {
            moves[j] = moves[j - 1];
            scores[j] = scores[j - 1];
            --j;
        }
        moves[j] = key_move;
        scores[j] = key_score;
    }
}

void MoveOrderer::record_cutoff(Color us, Move m, int depth, int ply, Move prev_move) noexcept {
    // Only quiet moves update killer and history tables (docs/11 §8)
    if (m.is_capture() || m.is_promotion()) return;

    // Update killer moves
    if (ply >= 0 && ply < MAX_SEARCH_PLY) {
        if (killers_[ply][0] != m) {
            killers_[ply][1] = killers_[ply][0];
            killers_[ply][0] = m;
        }
    }

    // Update countermove table
    if (!prev_move.is_none()) {
        counter_moves_[static_cast<int>(prev_move.from())][static_cast<int>(prev_move.to())] = m;
    }

    // Update history table with depth^2 bonus
    int bonus = depth * depth;
    int& hist_val = history_[static_cast<int>(us)][static_cast<int>(m.from())][static_cast<int>(m.to())];
    hist_val += bonus;

    // Saturation threshold guard (docs/11 §9, §10)
    if (hist_val > 50000) {
        age_history();
    }
}

void MoveOrderer::record_history_malus(Color us, Move m, int depth) noexcept {
    if (m.is_capture() || m.is_promotion()) return;
    int penalty = depth * depth;
    int& hist_val = history_[static_cast<int>(us)][static_cast<int>(m.from())][static_cast<int>(m.to())];
    hist_val = std::max(0, hist_val - penalty);
}

void MoveOrderer::record_move_cutoff_type(Move m, Move tt_move, int ply) noexcept {
    ++stats_.total_cutoffs;
    if (!tt_move.is_none() && m == tt_move) {
        ++stats_.tt_cutoffs;
    } else if (m.is_capture() || m.is_promotion()) {
        ++stats_.capture_cutoffs;
    } else if (ply >= 0 && ply < MAX_SEARCH_PLY && (m == killers_[ply][0] || m == killers_[ply][1])) {
        ++stats_.killer_cutoffs;
    } else {
        ++stats_.history_cutoffs;
    }
}

void MoveOrderer::age_history() noexcept {
    for (int c = 0; c < 2; ++c) {
        for (int from = 0; from < 64; ++from) {
            for (int to = 0; to < 64; ++to) {
                history_[c][from][to] /= 2;
            }
        }
    }
}

} // namespace chess
