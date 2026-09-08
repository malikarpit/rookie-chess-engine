// ============================================================================
// position.cpp — Position implementation: FEN, Zobrist, debug, consistency
// ============================================================================
#include "board/position.hpp"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <sstream>
#include <string>

namespace chess {

// ── Clear ───────────────────────────────────────────────────────────────────

void Position::clear() {
    board_.fill(NO_PIECE);
    for (auto& side : piece_bb_) side.fill(BB_EMPTY);
    color_bb_.fill(BB_EMPTY);
    king_sq_ = {SQ_NONE, SQ_NONE};
    side_to_move_ = WHITE;
    castling_rights_ = NO_CASTLING;
    ep_square_ = SQ_NONE;
    halfmove_clock_ = 0;
    fullmove_number_ = 1;
    zobrist_key_ = 0;
    history_.clear();
}

// ── Piece placement ─────────────────────────────────────────────────────────

void Position::put_piece(Piece pc, Square sq) {
    assert(pc != NO_PIECE);
    assert(board_[static_cast<int>(sq)] == NO_PIECE);

    Color c = piece_color(pc);
    PieceType pt = piece_type(pc);

    board_[static_cast<int>(sq)] = pc;
    Bitboard bb = square_bb(sq);
    piece_bb_[c][pt] |= bb;
    color_bb_[c] |= bb;

    if (pt == KING)
        king_sq_[c] = sq;

    zobrist_key_ ^= zobrist::piece_key(pc, sq);
}

void Position::remove_piece(Square sq) {
    Piece pc = board_[static_cast<int>(sq)];
    assert(pc != NO_PIECE);

    Color c = piece_color(pc);
    PieceType pt = piece_type(pc);

    board_[static_cast<int>(sq)] = NO_PIECE;
    Bitboard bb = square_bb(sq);
    piece_bb_[c][pt] &= ~bb;
    color_bb_[c] &= ~bb;

    // Note: we do NOT clear king_sq_ on remove, since king removal
    // only happens transiently during make/unmake.

    zobrist_key_ ^= zobrist::piece_key(pc, sq);
}

void Position::move_piece(Square from, Square to) {
    Piece pc = board_[static_cast<int>(from)];
    assert(pc != NO_PIECE);
    assert(board_[static_cast<int>(to)] == NO_PIECE);

    Color c = piece_color(pc);
    PieceType pt = piece_type(pc);

    Bitboard from_to = square_bb(from) | square_bb(to);
    board_[static_cast<int>(from)] = NO_PIECE;
    board_[static_cast<int>(to)] = pc;
    piece_bb_[c][pt] ^= from_to;
    color_bb_[c] ^= from_to;

    if (pt == KING)
        king_sq_[c] = to;

    zobrist_key_ ^= zobrist::piece_key(pc, from) ^ zobrist::piece_key(pc, to);
}

// ── Castling rights update table ────────────────────────────────────────────
// When a piece moves FROM or TO one of these squares, AND out the mask.
// This handles king moves, rook moves, and rook captures in one lookup.

static constexpr auto CASTLING_MASK = []() {
    std::array<CastlingRights, 64> m{};
    for (int i = 0; i < 64; ++i)
        m[i] = ANY_CASTLING;

    // White king or rook moving from home squares
    m[static_cast<int>(SQ_E1)] = static_cast<CastlingRights>(~WHITE_BOTH & 0xF);
    m[static_cast<int>(SQ_A1)] = static_cast<CastlingRights>(~WHITE_OOO & 0xF);
    m[static_cast<int>(SQ_H1)] = static_cast<CastlingRights>(~WHITE_OO & 0xF);

    // Black king or rook moving from home squares
    m[static_cast<int>(SQ_E8)] = static_cast<CastlingRights>(~BLACK_BOTH & 0xF);
    m[static_cast<int>(SQ_A8)] = static_cast<CastlingRights>(~BLACK_OOO & 0xF);
    m[static_cast<int>(SQ_H8)] = static_cast<CastlingRights>(~BLACK_OO & 0xF);

    return m;
}();

// ── Make Move ───────────────────────────────────────────────────────────────

void Position::make_move(Move m) {
    // Save undo state
    UndoInfo undo;
    undo.castling = castling_rights_;
    undo.ep_square = ep_square_;
    undo.halfmove_clock = halfmove_clock_;
    undo.zobrist_key = zobrist_key_;
    undo.captured = NO_PIECE;

    Square from = m.from();
    Square to   = m.to();
    MoveFlag flags = m.flags();
    Piece moving = board_[static_cast<int>(from)];
    Color us = side_to_move_;
    Color them = ~us;

    assert(moving != NO_PIECE);
    assert(piece_color(moving) == us);

    PieceType pt = piece_type(moving);

    // ── Remove old EP from hash ─────────────────────────────────────────
    if (ep_square_ != SQ_NONE)
        zobrist_key_ ^= zobrist::ep_key(file_of(ep_square_));
    ep_square_ = SQ_NONE;

    // ── Remove old castling from hash ───────────────────────────────────
    zobrist_key_ ^= zobrist::castling_key(castling_rights_);

    // ── Handle by move type ─────────────────────────────────────────────

    if (flags == MF_QUIET || flags == MF_DOUBLE_PAWN_PUSH) {
        move_piece(from, to);

        if (flags == MF_DOUBLE_PAWN_PUSH) {
            // Set EP square (between from and to)
            ep_square_ = static_cast<Square>((static_cast<int>(from) + static_cast<int>(to)) / 2);
        }
    }
    else if (flags == MF_CAPTURE) {
        Piece captured = board_[static_cast<int>(to)];
        assert(captured != NO_PIECE);
        assert(piece_color(captured) == them);
        undo.captured = captured;

        remove_piece(to);
        move_piece(from, to);

        // Captured rook on home square → update castling
        castling_rights_ &= CASTLING_MASK[static_cast<int>(to)];
    }
    else if (flags == MF_EP_CAPTURE) {
        // The captured pawn is NOT on 'to'; it's on the same rank as 'from',
        // same file as 'to'
        Square cap_sq = make_square(file_of(to), rank_of(from));
        undo.captured = board_[static_cast<int>(cap_sq)];
        assert(undo.captured != NO_PIECE);
        assert(piece_type(undo.captured) == PAWN);

        remove_piece(cap_sq);
        move_piece(from, to);
    }
    else if (flags == MF_KING_CASTLE) {
        // Move king e→g, rook h→f
        Square rook_from = (us == WHITE) ? SQ_H1 : SQ_H8;
        Square rook_to   = (us == WHITE) ? SQ_F1 : SQ_F8;
        move_piece(from, to);          // King
        move_piece(rook_from, rook_to); // Rook
    }
    else if (flags == MF_QUEEN_CASTLE) {
        // Move king e→c, rook a→d
        Square rook_from = (us == WHITE) ? SQ_A1 : SQ_A8;
        Square rook_to   = (us == WHITE) ? SQ_D1 : SQ_D8;
        move_piece(from, to);          // King
        move_piece(rook_from, rook_to); // Rook
    }
    else if (m.is_promotion()) {
        PieceType promo_pt = m.promotion_piece_type();
        Piece promo_piece = make_piece(us, promo_pt);

        if (m.is_capture()) {
            Piece captured = board_[static_cast<int>(to)];
            assert(captured != NO_PIECE);
            assert(piece_color(captured) == them);
            undo.captured = captured;
            remove_piece(to);
            // Captured rook on home square → update castling
            castling_rights_ &= CASTLING_MASK[static_cast<int>(to)];
        }

        // Remove pawn from source
        remove_piece(from);
        // Place promoted piece on destination
        put_piece(promo_piece, to);
    }

    // ── Update castling rights (moving piece) ───────────────────────────
    castling_rights_ &= CASTLING_MASK[static_cast<int>(from)];

    // ── Castling rights hash ────────────────────────────────────────────
    zobrist_key_ ^= zobrist::castling_key(castling_rights_);

    // ── EP hash ─────────────────────────────────────────────────────────
    if (ep_square_ != SQ_NONE)
        zobrist_key_ ^= zobrist::ep_key(file_of(ep_square_));

    // ── Clocks ──────────────────────────────────────────────────────────
    if (pt == PAWN || m.is_capture())
        halfmove_clock_ = 0;
    else
        ++halfmove_clock_;

    if (us == BLACK)
        ++fullmove_number_;

    // ── Side to move ────────────────────────────────────────────────────
    side_to_move_ = them;
    zobrist_key_ ^= zobrist::side_key();

    // ── Push undo info ──────────────────────────────────────────────────
    history_.push_back(undo);
}

// ── Unmake Move ─────────────────────────────────────────────────────────────

void Position::unmake_move(Move m) {
    assert(!history_.empty());
    UndoInfo undo = history_.back();
    history_.pop_back();

    // ── Restore side ────────────────────────────────────────────────────
    side_to_move_ = ~side_to_move_;
    Color us = side_to_move_;

    Square from = m.from();
    Square to   = m.to();
    MoveFlag flags = m.flags();

    // ── Reverse by move type ────────────────────────────────────────────

    if (flags == MF_QUIET || flags == MF_DOUBLE_PAWN_PUSH) {
        move_piece(to, from);
    }
    else if (flags == MF_CAPTURE) {
        move_piece(to, from);
        put_piece(undo.captured, to);
    }
    else if (flags == MF_EP_CAPTURE) {
        move_piece(to, from);
        Square cap_sq = make_square(file_of(to), rank_of(from));
        put_piece(undo.captured, cap_sq);
    }
    else if (flags == MF_KING_CASTLE) {
        Square rook_from = (us == WHITE) ? SQ_H1 : SQ_H8;
        Square rook_to   = (us == WHITE) ? SQ_F1 : SQ_F8;
        move_piece(rook_to, rook_from); // Rook back
        move_piece(to, from);            // King back
    }
    else if (flags == MF_QUEEN_CASTLE) {
        Square rook_from = (us == WHITE) ? SQ_A1 : SQ_A8;
        Square rook_to   = (us == WHITE) ? SQ_D1 : SQ_D8;
        move_piece(rook_to, rook_from); // Rook back
        move_piece(to, from);            // King back
    }
    else if (m.is_promotion()) {
        // Remove promoted piece from destination
        remove_piece(to);
        // Restore pawn on source
        put_piece(make_piece(us, PAWN), from);

        if (m.is_capture()) {
            put_piece(undo.captured, to);
        }
    }

    // ── Restore saved state ─────────────────────────────────────────────
    castling_rights_ = undo.castling;
    ep_square_ = undo.ep_square;
    halfmove_clock_ = undo.halfmove_clock;
    zobrist_key_ = undo.zobrist_key;

    // Fullmove number
    if (us == BLACK)
        --fullmove_number_;
}

void Position::make_null_move() {
    UndoInfo undo;
    undo.castling = castling_rights_;
    undo.ep_square = ep_square_;
    undo.halfmove_clock = halfmove_clock_;
    undo.zobrist_key = zobrist_key_;
    undo.captured = NO_PIECE;

    if (ep_square_ != SQ_NONE) {
        zobrist_key_ ^= zobrist::ep_key(file_of(ep_square_));
        ep_square_ = SQ_NONE;
    }

    side_to_move_ = ~side_to_move_;
    zobrist_key_ ^= zobrist::side_key();
    ++halfmove_clock_;

    history_.push_back(undo);
}

void Position::unmake_null_move() {
    assert(!history_.empty());
    UndoInfo undo = history_.back();
    history_.pop_back();

    ep_square_ = undo.ep_square;
    halfmove_clock_ = undo.halfmove_clock;
    zobrist_key_ = undo.zobrist_key;
    side_to_move_ = ~side_to_move_;
}

// ── FEN Parsing ─────────────────────────────────────────────────────────────

bool Position::set_fen(std::string_view fen) {
    clear();

    std::istringstream ss{std::string(fen)};
    std::string token;

    // --- Field 1: piece placement (rank 8 down to rank 1) ---
    if (!(ss >> token)) return false;

    int rank = 7, file = 0;
    for (char ch : token) {
        if (ch == '/') {
            if (file != 8) return false;  // rank must have exactly 8 squares
            --rank;
            file = 0;
            if (rank < 0) return false;
        } else if (ch >= '1' && ch <= '8') {
            file += (ch - '0');
            if (file > 8) return false;
        } else {
            Piece pc = char_to_piece(ch);
            if (pc == NO_PIECE) return false;
            if (file >= 8) return false;
            put_piece(pc, make_square(file, rank));
            ++file;
        }
    }
    if (rank != 0 || file != 8) return false;

    // --- Field 2: active color ---
    if (!(ss >> token)) return false;
    if (token == "w")      side_to_move_ = WHITE;
    else if (token == "b") side_to_move_ = BLACK;
    else return false;

    if (side_to_move_ == BLACK)
        zobrist_key_ ^= zobrist::side_key();

    // --- Field 3: castling availability ---
    if (!(ss >> token)) return false;
    castling_rights_ = NO_CASTLING;
    if (token != "-") {
        for (char ch : token) {
            switch (ch) {
                case 'K': castling_rights_ |= WHITE_OO;  break;
                case 'Q': castling_rights_ |= WHITE_OOO; break;
                case 'k': castling_rights_ |= BLACK_OO;  break;
                case 'q': castling_rights_ |= BLACK_OOO; break;
                default: return false;
            }
        }
    }
    zobrist_key_ ^= zobrist::castling_key(castling_rights_);

    // --- Field 4: en passant target square ---
    if (!(ss >> token)) return false;
    if (token == "-") {
        ep_square_ = SQ_NONE;
    } else {
        if (token.size() != 2) return false;
        int f = token[0] - 'a';
        int r = token[1] - '1';
        if (f < 0 || f > 7 || r < 0 || r > 7) return false;
        ep_square_ = make_square(f, r);
        zobrist_key_ ^= zobrist::ep_key(f);
    }

    // --- Field 5: halfmove clock ---
    if (!(ss >> token)) {
        halfmove_clock_ = 0;  // optional field
    } else {
        halfmove_clock_ = std::stoi(token);
    }

    // --- Field 6: fullmove number ---
    if (!(ss >> token)) {
        fullmove_number_ = 1;  // optional field
    } else {
        fullmove_number_ = std::stoi(token);
    }

    return true;
}

// ── FEN Serialization ───────────────────────────────────────────────────────

std::string Position::to_fen() const {
    std::ostringstream fen;

    // Field 1: piece placement
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            Piece pc = board_[static_cast<int>(make_square(file, rank))];
            if (pc == NO_PIECE) {
                ++empty;
            } else {
                if (empty > 0) { fen << empty; empty = 0; }
                fen << piece_to_char(pc);
            }
        }
        if (empty > 0) fen << empty;
        if (rank > 0) fen << '/';
    }

    // Field 2: active color
    fen << ' ' << (side_to_move_ == WHITE ? 'w' : 'b');

    // Field 3: castling
    fen << ' ';
    if (castling_rights_ == NO_CASTLING) {
        fen << '-';
    } else {
        if (castling_rights_ & WHITE_OO)  fen << 'K';
        if (castling_rights_ & WHITE_OOO) fen << 'Q';
        if (castling_rights_ & BLACK_OO)  fen << 'k';
        if (castling_rights_ & BLACK_OOO) fen << 'q';
    }

    // Field 4: en passant
    fen << ' ';
    if (ep_square_ == SQ_NONE) {
        fen << '-';
    } else {
        fen << static_cast<char>('a' + file_of(ep_square_))
            << static_cast<char>('1' + rank_of(ep_square_));
    }

    // Field 5–6: clocks
    fen << ' ' << halfmove_clock_ << ' ' << fullmove_number_;

    return fen.str();
}

// ── Zobrist recomputation from scratch ──────────────────────────────────────

uint64_t Position::recompute_zobrist() const {
    uint64_t key = 0;

    for (int sq = 0; sq < 64; ++sq) {
        Piece pc = board_[sq];
        if (pc != NO_PIECE)
            key ^= zobrist::piece_key(pc, static_cast<Square>(sq));
    }

    if (side_to_move_ == BLACK)
        key ^= zobrist::side_key();

    key ^= zobrist::castling_key(castling_rights_);

    if (ep_square_ != SQ_NONE)
        key ^= zobrist::ep_key(file_of(ep_square_));

    return key;
}

// ── Attack detection (Phase 3) ──────────────────────────────────────────────

bool Position::is_square_attacked(Square sq, Color by) const {
    Bitboard occ = all_pieces();

    // Pawn attacks: from sq, look at squares that *could* attack it via pawns.
    // A pawn on square X attacks sq if sq is in pawn_attacks(by, X).
    // Equivalently: X is in pawn_attacks(~by, sq).  (reverse perspective)
    if (attacks::pawn_attacks(~by, sq) & pieces(by, PAWN))
        return true;

    // Knight attacks
    if (attacks::knight_attacks(sq) & pieces(by, KNIGHT))
        return true;

    // King attacks
    if (attacks::king_attacks(sq) & pieces(by, KING))
        return true;

    // Bishop / Queen (diagonal rays)
    Bitboard bq = pieces(by, BISHOP) | pieces(by, QUEEN);
    if (bishop_attacks(sq, occ) & bq)
        return true;

    // Rook / Queen (straight rays)
    Bitboard rq = pieces(by, ROOK) | pieces(by, QUEEN);
    if (rook_attacks(sq, occ) & rq)
        return true;

    return false;
}

Bitboard Position::attackers_to(Square sq) const {
    Bitboard occ = all_pieces();
    Bitboard att = BB_EMPTY;

    // Pawns from both sides
    att |= attacks::pawn_attacks(BLACK, sq) & pieces(WHITE, PAWN);
    att |= attacks::pawn_attacks(WHITE, sq) & pieces(BLACK, PAWN);

    // Knights from both sides
    att |= attacks::knight_attacks(sq) & (pieces(WHITE, KNIGHT) | pieces(BLACK, KNIGHT));

    // Kings from both sides
    att |= attacks::king_attacks(sq) & (pieces(WHITE, KING) | pieces(BLACK, KING));

    // Bishops + Queens (diagonal)
    Bitboard diag = bishop_attacks(sq, occ);
    att |= diag & (pieces(WHITE, BISHOP) | pieces(BLACK, BISHOP) |
                    pieces(WHITE, QUEEN)  | pieces(BLACK, QUEEN));

    // Rooks + Queens (straight)
    Bitboard straight = rook_attacks(sq, occ);
    att |= straight & (pieces(WHITE, ROOK)   | pieces(BLACK, ROOK) |
                       pieces(WHITE, QUEEN)  | pieces(BLACK, QUEEN));

    return att;
}

// ── Consistency check ───────────────────────────────────────────────────────

bool Position::is_consistent() const {
    // Invariant 1–4: bitboards match piece array
    for (int sq = 0; sq < 64; ++sq) {
        Square s = static_cast<Square>(sq);
        Piece pc = board_[sq];
        Bitboard bb = square_bb(s);

        if (pc == NO_PIECE) {
            // Must not appear in any bitboard
            if (color_bb_[WHITE] & bb) return false;
            if (color_bb_[BLACK] & bb) return false;
            for (int pt = 0; pt < 6; ++pt) {
                if (piece_bb_[WHITE][pt] & bb) return false;
                if (piece_bb_[BLACK][pt] & bb) return false;
            }
        } else {
            Color c = piece_color(pc);
            PieceType pt = piece_type(pc);
            // Must be in correct bitboards
            if (!(color_bb_[c] & bb)) return false;
            if (!(piece_bb_[c][pt] & bb)) return false;
            // Must NOT be in opponent's bitboards
            if (color_bb_[~c] & bb) return false;
        }
    }

    // Invariant 5: exactly one king per side
    if (popcount(piece_bb_[WHITE][KING]) != 1) return false;
    if (popcount(piece_bb_[BLACK][KING]) != 1) return false;

    // King square cache matches
    if (king_sq_[WHITE] != lsb(piece_bb_[WHITE][KING])) return false;
    if (king_sq_[BLACK] != lsb(piece_bb_[BLACK][KING])) return false;

    // Invariant 6: side_to_move is valid
    if (side_to_move_ != WHITE && side_to_move_ != BLACK) return false;

    // Color occupancy is union of piece bitboards
    for (int c = 0; c < 2; ++c) {
        Bitboard expected = BB_EMPTY;
        for (int pt = 0; pt < 6; ++pt)
            expected |= piece_bb_[c][pt];
        if (color_bb_[c] != expected) return false;
    }

    // No overlap between sides
    if (color_bb_[WHITE] & color_bb_[BLACK]) return false;

    // Invariant 7: Zobrist key matches
    if (zobrist_key_ != recompute_zobrist()) return false;

    return true;
}

// ── Debug print ─────────────────────────────────────────────────────────────

void Position::print(std::ostream& os) const {
    os << "\n";
    for (int rank = 7; rank >= 0; --rank) {
        os << "  " << (rank + 1) << "  ";
        for (int file = 0; file < 8; ++file) {
            Piece pc = board_[static_cast<int>(make_square(file, rank))];
            os << ' ' << piece_to_char(pc);
        }
        os << '\n';
    }
    os << "\n      a b c d e f g h\n\n";

    os << "  Side:      " << (side_to_move_ == WHITE ? "White" : "Black") << '\n';
    os << "  Castling:  ";
    if (castling_rights_ == NO_CASTLING) os << '-';
    else {
        if (castling_rights_ & WHITE_OO)  os << 'K';
        if (castling_rights_ & WHITE_OOO) os << 'Q';
        if (castling_rights_ & BLACK_OO)  os << 'k';
        if (castling_rights_ & BLACK_OOO) os << 'q';
    }
    os << '\n';
    os << "  EP:        " << square_to_string(ep_square_) << '\n';
    os << "  Halfmove:  " << halfmove_clock_ << '\n';
    os << "  Fullmove:  " << fullmove_number_ << '\n';
    os << "  Zobrist:   0x" << std::hex << zobrist_key_ << std::dec << '\n';
    os << '\n';
}

std::string Position::print_string() const {
    std::ostringstream os;
    print(os);
    return os.str();
}

bool Position::is_repetition(int count) const noexcept {
    int matches = 0;
    int limit = static_cast<int>(history_.size()) - halfmove_clock_;
    if (limit < 0) limit = 0;
    // Step backwards by 2 because repetition requires the same side to move
    for (int i = static_cast<int>(history_.size()) - 2; i >= limit; i -= 2) {
        if (history_[i].zobrist_key == zobrist_key_) {
            ++matches;
            if (matches >= count) return true;
        }
    }
    return false;
}

} // namespace chess
