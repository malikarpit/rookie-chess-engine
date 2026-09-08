// ============================================================================
// position.hpp — Chess position: board state, FEN, Zobrist, debug print
// ============================================================================
//
// INPUTS:   FEN strings, piece/square/move types.
// OUTPUTS:  Complete queryable chess position state.
// RESPONSIBILITY: Maintain the hybrid board (piece array + bitboards),
//           castling rights, EP square, clocks, Zobrist key, and undo stack.
//           Provide FEN parsing/serialization and debug printing.
// DOES NOT: Generate moves, search, or evaluate (those are separate modules).
//
// Design references:
//   docs/05  §7–§15  (hybrid representation, invariants)
//   docs/07  §4      (state stack)
//   docs/07  §17–§23 (FEN)
//   docs/10  §15–§17 (Zobrist hashing)
//
// ============================================================================
#pragma once

#include "types.hpp"
#include "bitboard.hpp"
#include "move.hpp"
#include "zobrist.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>
#include <sstream>
#include <ostream>

namespace chess {

// ── Undo state saved before each make() ─────────────────────────────────────

struct UndoInfo {
    CastlingRights castling{NO_CASTLING};
    Square         ep_square{SQ_NONE};
    int            halfmove_clock{0};
    uint64_t       zobrist_key{0};
    Piece          captured{NO_PIECE};
};

// ── Starting position FEN ───────────────────────────────────────────────────

constexpr std::string_view START_FEN =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

// ── Position class ──────────────────────────────────────────────────────────

class Position {
public:
    // ── Construction ────────────────────────────────────────────────────

    Position() { clear(); }

    /// Set the starting position.
    void set_startpos() { set_fen(START_FEN); }

    /// Parse a FEN string and configure the position.
    /// Returns false if the FEN is malformed.
    bool set_fen(std::string_view fen);

    /// Serialize the current position to a FEN string.
    [[nodiscard]] std::string to_fen() const;

    // ── Queries (used by search, evaluation, and move generation) ───────

    [[nodiscard]] Color side_to_move() const noexcept { return side_to_move_; }

    [[nodiscard]] Piece piece_on(Square sq) const noexcept {
        return board_[static_cast<int>(sq)];
    }

    [[nodiscard]] Bitboard pieces(Color c, PieceType pt) const noexcept {
        return piece_bb_[static_cast<int>(c)][static_cast<int>(pt)];
    }

    [[nodiscard]] Bitboard pieces(Color c) const noexcept {
        return color_bb_[static_cast<int>(c)];
    }

    [[nodiscard]] Bitboard all_pieces() const noexcept {
        return color_bb_[WHITE] | color_bb_[BLACK];
    }

    [[nodiscard]] Bitboard empty_squares() const noexcept {
        return ~all_pieces();
    }

    [[nodiscard]] int piece_count(Color c, PieceType pt) const noexcept {
        return popcount(pieces(c, pt));
    }

    [[nodiscard]] Square king_square(Color c) const noexcept {
        return king_sq_[static_cast<int>(c)];
    }

    [[nodiscard]] CastlingRights castling_rights() const noexcept {
        return castling_rights_;
    }

    [[nodiscard]] Square ep_square() const noexcept {
        return ep_square_;
    }

    [[nodiscard]] int halfmove_clock() const noexcept {
        return halfmove_clock_;
    }

    [[nodiscard]] int fullmove_number() const noexcept {
        return fullmove_number_;
    }

    [[nodiscard]] uint64_t zobrist_key() const noexcept {
        return zobrist_key_;
    }

    /// Check if the current position has occurred previously in game history (repetition detection).
    [[nodiscard]] bool is_repetition(int count = 1) const noexcept;

    /// Recompute the Zobrist hash from scratch (for debug verification).
    [[nodiscard]] uint64_t recompute_zobrist() const;

    /// Verify that all internal invariants hold (debug assertion).
    [[nodiscard]] bool is_consistent() const;

    // ── Attack detection (Phase 3) ──────────────────────────────────────

    /// Is `sq` attacked by any piece of color `by`?
    /// Tests pawn, knight, king, bishop/queen diagonals, rook/queen lines.
    [[nodiscard]] bool is_square_attacked(Square sq, Color by) const;

    /// Is the side `c`'s king currently in check?
    [[nodiscard]] bool in_check(Color c) const {
        return is_square_attacked(king_square(c), ~c);
    }

    /// Is the side to move currently in check?
    [[nodiscard]] bool in_check() const {
        return in_check(side_to_move_);
    }

    /// Return a bitboard of all attackers of `sq` from both sides.
    [[nodiscard]] Bitboard attackers_to(Square sq) const;

    // ── Make / Unmake (Phase 4) ─────────────────────────────────────────

    /// Apply a move to the position. Saves undo state to history stack.
    void make_move(Move m);

    /// Undo the most recent make_move. Restores exact prior state.
    void unmake_move(Move m);

    /// Apply a null move (skip turn, toggles side to move and clears EP).
    void make_null_move();

    /// Undo a null move.
    void unmake_null_move();

    // ── Board modification (used by FEN parser and make/unmake) ─────────

    void put_piece(Piece pc, Square sq);
    void remove_piece(Square sq);

    /// Move a piece from one square to another (no capture handling).
    void move_piece(Square from, Square to);

    // ── Debug ───────────────────────────────────────────────────────────

    /// Print the board in human-readable format.
    void print(std::ostream& os) const;
    [[nodiscard]] std::string print_string() const;

private:
    void clear();

    // ── Internal state ──────────────────────────────────────────────────

    // Hybrid representation
    std::array<Piece, 64> board_{};                    // Square → Piece
    std::array<std::array<Bitboard, 6>, 2> piece_bb_{}; // [Color][PieceType]
    std::array<Bitboard, 2> color_bb_{};               // [Color] occupancy

    // King locations (cached for fast access)
    std::array<Square, 2> king_sq_{SQ_NONE, SQ_NONE};

    // Game state
    Color           side_to_move_{WHITE};
    CastlingRights  castling_rights_{NO_CASTLING};
    Square          ep_square_{SQ_NONE};
    int             halfmove_clock_{0};
    int             fullmove_number_{1};
    uint64_t        zobrist_key_{0};

    // Undo history (for make/unmake, populated in later phases)
    std::vector<UndoInfo> history_;
};

// ── FEN piece character helpers ─────────────────────────────────────────────

/// Convert a FEN piece character to a Piece enum.
[[nodiscard]] constexpr Piece char_to_piece(char c) noexcept {
    switch (c) {
        case 'P': return W_PAWN;   case 'N': return W_KNIGHT;
        case 'B': return W_BISHOP; case 'R': return W_ROOK;
        case 'Q': return W_QUEEN;  case 'K': return W_KING;
        case 'p': return B_PAWN;   case 'n': return B_KNIGHT;
        case 'b': return B_BISHOP; case 'r': return B_ROOK;
        case 'q': return B_QUEEN;  case 'k': return B_KING;
        default:  return NO_PIECE;
    }
}

/// Convert a Piece enum to its FEN character.
[[nodiscard]] constexpr char piece_to_char(Piece p) noexcept {
    constexpr char table[] = "PNBRQKpnbrqk";
    if (p == NO_PIECE) return '.';
    return table[static_cast<int>(p)];
}

/// Convert a Square to algebraic notation (e.g. SQ_E4 → "e4").
[[nodiscard]] inline std::string square_to_string(Square sq) {
    if (sq == SQ_NONE) return "-";
    char buf[3] = { static_cast<char>('a' + file_of(sq)),
                    static_cast<char>('1' + rank_of(sq)), '\0' };
    return std::string(buf);
}

} // namespace chess
