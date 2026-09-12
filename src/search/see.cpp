// ============================================================================
// see.cpp — Static Exchange Evaluation (SEE) Implementation
// ============================================================================

#include "search/see.hpp"
#include "board/bitboard.hpp"
#include <algorithm>

namespace chess {

namespace {

/// Check if moving `from` to `to` leaves `side`'s King in check by an enemy slider.
/// If `from` is pinned to the King along a line that does not contain `to`, the move is illegal.
inline bool is_pinned_away(const Position& pos, Square from, Square to, Color side, Bitboard occupied) {
    Square ksq = pos.king_square(side);
    int df = std::abs(file_of(from) - file_of(ksq));
    int dr = std::abs(rank_of(from) - rank_of(ksq));
    // A piece can only be pinned to the king if it lies on the same rank, file, or diagonal
    if (df != 0 && dr != 0 && df != dr) {
        return false;
    }

    Bitboard occupied_after = (occupied ^ square_bb(from)) | square_bb(to);

    // Check diagonal pinners (Bishop, Queen)
    if (df == dr) {
        Bitboard diag_sliders = (pos.pieces(~side, BISHOP) | pos.pieces(~side, QUEEN)) & occupied_after;
        if (diag_sliders && (bishop_attacks(ksq, occupied_after) & diag_sliders)) {
            return true;
        }
    }

    // Check orthogonal pinners (Rook, Queen)
    if (df == 0 || dr == 0) {
        Bitboard ortho_sliders = (pos.pieces(~side, ROOK) | pos.pieces(~side, QUEEN)) & occupied_after;
        if (ortho_sliders && (rook_attacks(ksq, occupied_after) & ortho_sliders)) {
            return true;
        }
    }

    return false;
}

/// Find the least valuable piece of `side` that attacks `to` through `occupied`.
/// If found, returns true and sets `from_sq` and `pt`.
/// For King attackers, ensures the square `to` is not attacked by the opponent.
bool get_least_valuable_attacker(const Position& pos, Square to, Color side,
                                 Bitboard occupied, Square& from_sq, PieceType& pt) {
    // 1. Pawn
    // A pawn of 'side' on 'sq' attacks 'to' iff 'sq' is in attacks::pawn_attacks(~side, to)
    Bitboard pawns = attacks::pawn_attacks(~side, to) & pos.pieces(side, PAWN) & occupied;
    while (pawns) {
        Square sq = pop_lsb(pawns);
        if (!is_pinned_away(pos, sq, to, side, occupied)) {
            from_sq = sq;
            pt = PAWN;
            return true;
        }
    }

    // 2. Knight
    Bitboard knights = attacks::knight_attacks(to) & pos.pieces(side, KNIGHT) & occupied;
    while (knights) {
        Square sq = pop_lsb(knights);
        if (!is_pinned_away(pos, sq, to, side, occupied)) {
            from_sq = sq;
            pt = KNIGHT;
            return true;
        }
    }

    // 3. Bishop
    Bitboard bishops = bishop_attacks(to, occupied) & pos.pieces(side, BISHOP) & occupied;
    while (bishops) {
        Square sq = pop_lsb(bishops);
        if (!is_pinned_away(pos, sq, to, side, occupied)) {
            from_sq = sq;
            pt = BISHOP;
            return true;
        }
    }

    // 4. Rook
    Bitboard rooks = rook_attacks(to, occupied) & pos.pieces(side, ROOK) & occupied;
    while (rooks) {
        Square sq = pop_lsb(rooks);
        if (!is_pinned_away(pos, sq, to, side, occupied)) {
            from_sq = sq;
            pt = ROOK;
            return true;
        }
    }

    // 5. Queen
    Bitboard queens = (bishop_attacks(to, occupied) | rook_attacks(to, occupied))
                      & pos.pieces(side, QUEEN) & occupied;
    while (queens) {
        Square sq = pop_lsb(queens);
        if (!is_pinned_away(pos, sq, to, side, occupied)) {
            from_sq = sq;
            pt = QUEEN;
            return true;
        }
    }

    // 6. King
    Bitboard kings = attacks::king_attacks(to) & pos.pieces(side, KING) & occupied;
    if (kings) {
        // King can only capture if opponent has NO attackers to 'to' (cannot move into check)
        Color opp = ~side;
        Bitboard opp_pawns = attacks::pawn_attacks(~opp, to) & pos.pieces(opp, PAWN) & occupied;
        if (opp_pawns) return false;

        Bitboard opp_knights = attacks::knight_attacks(to) & pos.pieces(opp, KNIGHT) & occupied;
        if (opp_knights) return false;

        Bitboard opp_diag = bishop_attacks(to, occupied)
                          & (pos.pieces(opp, BISHOP) | pos.pieces(opp, QUEEN)) & occupied;
        if (opp_diag) return false;

        Bitboard opp_ortho = rook_attacks(to, occupied)
                           & (pos.pieces(opp, ROOK) | pos.pieces(opp, QUEEN)) & occupied;
        if (opp_ortho) return false;

        Bitboard opp_kings = attacks::king_attacks(to) & pos.pieces(opp, KING) & occupied;
        if (opp_kings) return false;

        from_sq = pop_lsb(kings);
        pt = KING;
        return true;
    }

    return false;
}

} // namespace

Score see(const Position& pos, Move m) noexcept {
    if (m.is_none() || m.is_castle()) {
        return 0;
    }

    Square to = m.to();
    Square from = m.from();
    Color us = pos.side_to_move();
    Color them = ~us;

    Bitboard occupied = pos.all_pieces();

    Score gain[32];
    PieceType next_victim_pt;

    if (m.is_en_passant()) {
        Square ep_sq = make_square(file_of(to), rank_of(from));
        occupied ^= (1ULL << from) ^ (1ULL << ep_sq);
        occupied |= (1ULL << to);
        gain[0] = PAWN_VALUE;
        next_victim_pt = PAWN;
    } else if (m.is_promotion()) {
        Piece victim = pos.piece_on(to);
        PieceType victim_pt = (victim != NO_PIECE) ? piece_type(victim) : NO_PIECE_TYPE;
        gain[0] = (victim_pt != NO_PIECE_TYPE ? piece_value(victim_pt) : 0)
                + piece_value(m.promotion_piece_type()) - PAWN_VALUE;
        occupied ^= (1ULL << from);
        occupied |= (1ULL << to);
        next_victim_pt = m.promotion_piece_type();
    } else {
        Piece victim = pos.piece_on(to);
        PieceType victim_pt = (victim != NO_PIECE) ? piece_type(victim) : NO_PIECE_TYPE;
        gain[0] = (victim_pt != NO_PIECE_TYPE) ? piece_value(victim_pt) : 0;
        occupied ^= (1ULL << from);
        occupied |= (1ULL << to);
        Piece attacker = pos.piece_on(from);
        next_victim_pt = (attacker != NO_PIECE) ? piece_type(attacker) : PAWN;
    }

    int d = 1;
    Color side = them;
    Square from_sq;
    PieceType pt;

    while (d < 32 && get_least_valuable_attacker(pos, to, side, occupied, from_sq, pt)) {
        gain[d] = piece_value(next_victim_pt);
        next_victim_pt = pt;
        occupied ^= (1ULL << from_sq);
        side = ~side;
        d++;
    }

    // Minimax reduction:
    // At each ply from d-2 down to 0, player decides whether to capture:
    // score[i] = gain[i] - max(0, score[i+1])
    Score score[32];
    score[d - 1] = gain[d - 1];
    for (int i = d - 2; i >= 0; --i) {
        score[i] = gain[i] - std::max(0, static_cast<int>(score[i + 1]));
    }

    return score[0];
}

} // namespace chess
