// ============================================================================
// movegen.cpp — Legal move generation implementation
// ============================================================================
//
// Generates pseudo-legal moves for all piece types, then filters for
// legality by making each move and checking if the own king is in check.
//
// Piece generation order (docs/06 §5, docs/17 §7):
//   pawns → knights → bishops → rooks → queens → king → castling
//
// ============================================================================
#include "board/movegen.hpp"

#include <cassert>

namespace chess {

// ── Helper: add move to list ────────────────────────────────────────────────

static inline void add_move(MoveList& moves, Square from, Square to,
                            MoveFlag flag = MF_QUIET) {
    moves.emplace_back(from, to, flag);
}

// ── Pawn move generation ────────────────────────────────────────────────────

static void generate_pawn_moves(const Position& pos, MoveList& moves,
                                 bool captures_only) {
    Color us = pos.side_to_move();
    Color them = ~us;
    int push_dir  = pawn_push(us);
    int start_rank = (us == WHITE) ? 1 : 6;
    int promo_rank = (us == WHITE) ? 7 : 0;

    Bitboard pawns = pos.pieces(us, PAWN);
    Bitboard enemy = pos.pieces(them);

    while (pawns) {
        Square sq = pop_lsb(pawns);
        int r = rank_of(sq);

        // ── Captures ────────────────────────────────────────────────────
        Bitboard att = attacks::pawn_attacks(us, sq) & enemy;
        while (att) {
            Square to = pop_lsb(att);
            if (rank_of(to) == promo_rank) {
                // Promotion captures (all 4)
                add_move(moves, sq, to, MF_QUEEN_PROMO_CAP);
                add_move(moves, sq, to, MF_ROOK_PROMO_CAP);
                add_move(moves, sq, to, MF_BISHOP_PROMO_CAP);
                add_move(moves, sq, to, MF_KNIGHT_PROMO_CAP);
            } else {
                add_move(moves, sq, to, MF_CAPTURE);
            }
        }

        // ── En passant ──────────────────────────────────────────────────
        if (pos.ep_square() != SQ_NONE) {
            Bitboard ep_bb = attacks::pawn_attacks(us, sq) & square_bb(pos.ep_square());
            if (ep_bb) {
                add_move(moves, sq, pos.ep_square(), MF_EP_CAPTURE);
            }
        }

        // ── Non-capture promotions (also needed for quiescence) ─────────
        // In captures_only mode, generate queen promotions via push
        // (docs/10 §5: captures + promotions in quiescence)
        if (captures_only) {
            int pre_promo_rank = (us == WHITE) ? 6 : 1;
            if (r == pre_promo_rank) {
                Square one_sq = sq + push_dir;
                if (is_valid_square(static_cast<int>(one_sq)) &&
                    pos.piece_on(one_sq) == NO_PIECE) {
                    add_move(moves, sq, one_sq, MF_QUEEN_PROMO);
                }
            }
            continue;
        }

        // ── Single push ─────────────────────────────────────────────────
        Square one_sq = sq + push_dir;
        if (is_valid_square(static_cast<int>(one_sq)) &&
            pos.piece_on(one_sq) == NO_PIECE) {

            if (rank_of(one_sq) == promo_rank) {
                // Promotion (all 4)
                add_move(moves, sq, one_sq, MF_QUEEN_PROMO);
                add_move(moves, sq, one_sq, MF_ROOK_PROMO);
                add_move(moves, sq, one_sq, MF_BISHOP_PROMO);
                add_move(moves, sq, one_sq, MF_KNIGHT_PROMO);
            } else {
                add_move(moves, sq, one_sq, MF_QUIET);
            }

            // ── Double push ─────────────────────────────────────────────
            if (r == start_rank) {
                Square two_sq = one_sq + push_dir;
                if (pos.piece_on(two_sq) == NO_PIECE) {
                    add_move(moves, sq, two_sq, MF_DOUBLE_PAWN_PUSH);
                }
            }
        }
    }
}

// ── Knight move generation ──────────────────────────────────────────────────

static void generate_knight_moves(const Position& pos, MoveList& moves,
                                   bool captures_only) {
    Color us = pos.side_to_move();
    Bitboard knights = pos.pieces(us, KNIGHT);
    Bitboard own = pos.pieces(us);
    Bitboard enemy = pos.pieces(~us);

    while (knights) {
        Square sq = pop_lsb(knights);
        Bitboard att = attacks::knight_attacks(sq) & ~own;

        while (att) {
            Square to = pop_lsb(att);
            if (enemy & square_bb(to)) {
                add_move(moves, sq, to, MF_CAPTURE);
            } else if (!captures_only) {
                add_move(moves, sq, to, MF_QUIET);
            }
        }
    }
}

// ── Sliding piece move generation ───────────────────────────────────────────

static void generate_bishop_moves(const Position& pos, MoveList& moves,
                                    bool captures_only) {
    Color us = pos.side_to_move();
    Bitboard bishops = pos.pieces(us, BISHOP);
    Bitboard own = pos.pieces(us);
    Bitboard enemy = pos.pieces(~us);
    Bitboard occ = pos.all_pieces();

    while (bishops) {
        Square sq = pop_lsb(bishops);
        Bitboard att = bishop_attacks(sq, occ) & ~own;

        while (att) {
            Square to = pop_lsb(att);
            if (enemy & square_bb(to)) {
                add_move(moves, sq, to, MF_CAPTURE);
            } else if (!captures_only) {
                add_move(moves, sq, to, MF_QUIET);
            }
        }
    }
}

static void generate_rook_moves(const Position& pos, MoveList& moves,
                                  bool captures_only) {
    Color us = pos.side_to_move();
    Bitboard rooks = pos.pieces(us, ROOK);
    Bitboard own = pos.pieces(us);
    Bitboard enemy = pos.pieces(~us);
    Bitboard occ = pos.all_pieces();

    while (rooks) {
        Square sq = pop_lsb(rooks);
        Bitboard att = rook_attacks(sq, occ) & ~own;

        while (att) {
            Square to = pop_lsb(att);
            if (enemy & square_bb(to)) {
                add_move(moves, sq, to, MF_CAPTURE);
            } else if (!captures_only) {
                add_move(moves, sq, to, MF_QUIET);
            }
        }
    }
}

static void generate_queen_moves(const Position& pos, MoveList& moves,
                                   bool captures_only) {
    Color us = pos.side_to_move();
    Bitboard queens = pos.pieces(us, QUEEN);
    Bitboard own = pos.pieces(us);
    Bitboard enemy = pos.pieces(~us);
    Bitboard occ = pos.all_pieces();

    while (queens) {
        Square sq = pop_lsb(queens);
        Bitboard att = queen_attacks(sq, occ) & ~own;

        while (att) {
            Square to = pop_lsb(att);
            if (enemy & square_bb(to)) {
                add_move(moves, sq, to, MF_CAPTURE);
            } else if (!captures_only) {
                add_move(moves, sq, to, MF_QUIET);
            }
        }
    }
}

// ── King move generation (non-castling) ─────────────────────────────────────

static void generate_king_moves(const Position& pos, MoveList& moves,
                                  bool captures_only) {
    Color us = pos.side_to_move();
    Square ksq = pos.king_square(us);
    Bitboard own = pos.pieces(us);
    Bitboard enemy = pos.pieces(~us);

    Bitboard att = attacks::king_attacks(ksq) & ~own;

    while (att) {
        Square to = pop_lsb(att);
        if (enemy & square_bb(to)) {
            add_move(moves, ksq, to, MF_CAPTURE);
        } else if (!captures_only) {
            add_move(moves, ksq, to, MF_QUIET);
        }
    }
}

// ── Castling generation ─────────────────────────────────────────────────────

static void generate_castling(Position& pos, MoveList& moves) {
    Color us = pos.side_to_move();
    Color them = ~us;
    Square ksq = pos.king_square(us);

    // Don't generate castling if in check
    if (pos.is_square_attacked(ksq, them))
        return;

    CastlingRights rights = pos.castling_rights();

    if (us == WHITE) {
        // Kingside: e1→g1, requires f1 and g1 empty, e1/f1/g1 not attacked
        if ((rights & WHITE_OO) &&
            pos.piece_on(SQ_F1) == NO_PIECE &&
            pos.piece_on(SQ_G1) == NO_PIECE &&
            !pos.is_square_attacked(SQ_F1, them) &&
            !pos.is_square_attacked(SQ_G1, them)) {
            add_move(moves, SQ_E1, SQ_G1, MF_KING_CASTLE);
        }

        // Queenside: e1→c1, requires b1/c1/d1 empty, e1/d1/c1 not attacked
        if ((rights & WHITE_OOO) &&
            pos.piece_on(SQ_D1) == NO_PIECE &&
            pos.piece_on(SQ_C1) == NO_PIECE &&
            pos.piece_on(SQ_B1) == NO_PIECE &&
            !pos.is_square_attacked(SQ_D1, them) &&
            !pos.is_square_attacked(SQ_C1, them)) {
            add_move(moves, SQ_E1, SQ_C1, MF_QUEEN_CASTLE);
        }
    } else {
        // Kingside: e8→g8
        if ((rights & BLACK_OO) &&
            pos.piece_on(SQ_F8) == NO_PIECE &&
            pos.piece_on(SQ_G8) == NO_PIECE &&
            !pos.is_square_attacked(SQ_F8, them) &&
            !pos.is_square_attacked(SQ_G8, them)) {
            add_move(moves, SQ_E8, SQ_G8, MF_KING_CASTLE);
        }

        // Queenside: e8→c8
        if ((rights & BLACK_OOO) &&
            pos.piece_on(SQ_D8) == NO_PIECE &&
            pos.piece_on(SQ_C8) == NO_PIECE &&
            pos.piece_on(SQ_B8) == NO_PIECE &&
            !pos.is_square_attacked(SQ_D8, them) &&
            !pos.is_square_attacked(SQ_C8, them)) {
            add_move(moves, SQ_E8, SQ_C8, MF_QUEEN_CASTLE);
        }
    }
}

// ── Pseudo-legal generation ─────────────────────────────────────────────────

static void generate_pseudo_legal(Position& pos, MoveList& moves,
                                   bool captures_only) {
    generate_pawn_moves(pos, moves, captures_only);
    generate_knight_moves(pos, moves, captures_only);
    generate_bishop_moves(pos, moves, captures_only);
    generate_rook_moves(pos, moves, captures_only);
    generate_queen_moves(pos, moves, captures_only);
    generate_king_moves(pos, moves, captures_only);
    if (!captures_only)
        generate_castling(pos, moves);
}

// ── Legal filtering ─────────────────────────────────────────────────────────

static void filter_legal(Position& pos, MoveList& pseudo, MoveList& legal) {
    Color us = pos.side_to_move();
    for (Move m : pseudo) {
        pos.make_move(m);
        // After make, side_to_move is now 'them'. Check if 'us' king is safe.
        if (!pos.is_square_attacked(pos.king_square(us), pos.side_to_move())) {
            legal.push_back(m);
        }
        pos.unmake_move(m);
    }
}

// ── Public interface ───────────────────────────────────────────────────────

void generate_legal_moves(Position& pos, MoveList& moves) {
    MoveList pseudo;
    pseudo.reserve(256);
    generate_pseudo_legal(pos, pseudo, false);
    moves.reserve(pseudo.size());
    filter_legal(pos, pseudo, moves);
}

void generate_legal_captures(Position& pos, MoveList& moves) {
    MoveList pseudo;
    pseudo.reserve(64);
    generate_pseudo_legal(pos, pseudo, true);
    moves.reserve(pseudo.size());
    filter_legal(pos, pseudo, moves);
}

// ── Perft ──────────────────────────────────────────────────────────────────

uint64_t perft(Position& pos, int depth) {
    if (depth == 0) return 1;

    MoveList moves;
    generate_legal_moves(pos, moves);

    if (depth == 1) return moves.size();

    uint64_t nodes = 0;
    for (Move m : moves) {
        pos.make_move(m);
        nodes += perft(pos, depth - 1);
        pos.unmake_move(m);
    }
    return nodes;
}

} // namespace chess
