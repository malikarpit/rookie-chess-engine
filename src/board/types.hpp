// ============================================================================
// types.hpp — Core chess enumerations, coordinates, and constants
// ============================================================================
//
// INPUTS:   None (foundational header).
// OUTPUTS:  Color, PieceType, Piece, Square, CastlingRights enumerations
//           and conversion utilities.
// RESPONSIBILITY: Define the fundamental chess vocabulary used by every
//           other module in the engine.
// DOES NOT: Contain board state, move generation, search, or evaluation.
//
// Design decisions (see docs/03_DESIGN_DECISIONS.md):
//   DD-001  C++20
//   DD-002  Square indexing: Little-Endian Rank-File (a1=0, h8=63)
//   DD-003  Castling rights: 4-bit bitmask
//
// Square layout (docs/05_DATA_MODEL_AND_POSITION_REPRESENTATION.md §2–§3):
//
//   a1=0   b1=1   c1=2   d1=3   e1=4   f1=5   g1=6   h1=7
//   a2=8   b2=9   c2=10  d2=11  e2=12  f2=13  g2=14  h2=15
//   ...
//   a8=56  b8=57  c8=58  d8=59  e8=60  f8=61  g8=62  h8=63
//
// ============================================================================
#pragma once

#include <cstdint>
#include <cassert>

namespace chess {

// ── Colors ──────────────────────────────────────────────────────────────────

enum Color : uint8_t {
    WHITE = 0,
    BLACK = 1,
    COLOR_COUNT = 2
};

/// Toggle side: WHITE ↔ BLACK
[[nodiscard]] constexpr Color operator~(Color c) noexcept {
    return static_cast<Color>(c ^ 1);
}

// ── Piece Types (color-independent) ─────────────────────────────────────────

enum PieceType : uint8_t {
    PAWN   = 0,
    KNIGHT = 1,
    BISHOP = 2,
    ROOK   = 3,
    QUEEN  = 4,
    KING   = 5,
    PIECE_TYPE_COUNT = 6,
    NO_PIECE_TYPE = 7
};

// ── Pieces (color + type combined) ──────────────────────────────────────────
// Encoding: piece = color * 6 + pieceType   (WHITE pieces 0..5, BLACK 6..11)

enum Piece : uint8_t {
    W_PAWN   = 0,  W_KNIGHT = 1,  W_BISHOP = 2,
    W_ROOK   = 3,  W_QUEEN  = 4,  W_KING   = 5,
    B_PAWN   = 6,  B_KNIGHT = 7,  B_BISHOP = 8,
    B_ROOK   = 9,  B_QUEEN  = 10, B_KING   = 11,
    PIECE_COUNT = 12,
    NO_PIECE = 13
};

/// Construct a Piece from color and type.
[[nodiscard]] constexpr Piece make_piece(Color c, PieceType pt) noexcept {
    return static_cast<Piece>(static_cast<int>(c) * 6 + static_cast<int>(pt));
}

/// Extract color from a Piece.
[[nodiscard]] constexpr Color piece_color(Piece p) noexcept {
    assert(p != NO_PIECE);
    return static_cast<Color>(static_cast<int>(p) / 6);
}

/// Extract PieceType from a Piece.
[[nodiscard]] constexpr PieceType piece_type(Piece p) noexcept {
    assert(p != NO_PIECE);
    return static_cast<PieceType>(static_cast<int>(p) % 6);
}

// ── Squares ─────────────────────────────────────────────────────────────────
// Little-Endian Rank-File: index = rank * 8 + file
// rank 0 = rank 1, file 0 = file a

enum Square : int8_t {
    SQ_A1 =  0, SQ_B1, SQ_C1, SQ_D1, SQ_E1, SQ_F1, SQ_G1, SQ_H1,
    SQ_A2 =  8, SQ_B2, SQ_C2, SQ_D2, SQ_E2, SQ_F2, SQ_G2, SQ_H2,
    SQ_A3 = 16, SQ_B3, SQ_C3, SQ_D3, SQ_E3, SQ_F3, SQ_G3, SQ_H3,
    SQ_A4 = 24, SQ_B4, SQ_C4, SQ_D4, SQ_E4, SQ_F4, SQ_G4, SQ_H4,
    SQ_A5 = 32, SQ_B5, SQ_C5, SQ_D5, SQ_E5, SQ_F5, SQ_G5, SQ_H5,
    SQ_A6 = 40, SQ_B6, SQ_C6, SQ_D6, SQ_E6, SQ_F6, SQ_G6, SQ_H6,
    SQ_A7 = 48, SQ_B7, SQ_C7, SQ_D7, SQ_E7, SQ_F7, SQ_G7, SQ_H7,
    SQ_A8 = 56, SQ_B8, SQ_C8, SQ_D8, SQ_E8, SQ_F8, SQ_G8, SQ_H8,
    SQUARE_COUNT = 64,
    SQ_NONE = -1
};

/// File of a square (0 = a, 7 = h).
[[nodiscard]] constexpr int file_of(Square s) noexcept {
    return static_cast<int>(s) & 7;
}

/// Rank of a square (0 = rank 1, 7 = rank 8).
[[nodiscard]] constexpr int rank_of(Square s) noexcept {
    return static_cast<int>(s) >> 3;
}

/// Construct a Square from file and rank indices.
[[nodiscard]] constexpr Square make_square(int file, int rank) noexcept {
    assert(file >= 0 && file < 8 && rank >= 0 && rank < 8);
    return static_cast<Square>((rank << 3) | file);
}

/// Vertically flip a square (rank mirror: a1↔a8, e2↔e7, etc.).
/// Used to apply White's PST tables from Black's perspective.
[[nodiscard]] constexpr Square flip_square(Square s) noexcept {
    return static_cast<Square>(static_cast<int>(s) ^ 56);
}

/// Mirror a square horizontally (file mirror: a1↔h1, b3↔g3, etc.).
[[nodiscard]] constexpr Square mirror_square(Square s) noexcept {
    return static_cast<Square>(static_cast<int>(s) ^ 7);
}

/// Relative rank from a given color's perspective (rank 0 = home rank).
[[nodiscard]] constexpr int relative_rank(Color c, Square s) noexcept {
    return c == WHITE ? rank_of(s) : 7 - rank_of(s);
}

/// Check if a square index is valid (0..63).
[[nodiscard]] constexpr bool is_valid_square(int s) noexcept {
    return s >= 0 && s < 64;
}

// Square arithmetic helpers for move generation
[[nodiscard]] constexpr Square operator+(Square s, int d) noexcept {
    return static_cast<Square>(static_cast<int>(s) + d);
}
[[nodiscard]] constexpr Square operator-(Square s, int d) noexcept {
    return static_cast<Square>(static_cast<int>(s) - d);
}

// ── Directions ──────────────────────────────────────────────────────────────

constexpr int NORTH =  8;
constexpr int SOUTH = -8;
constexpr int EAST  =  1;
constexpr int WEST  = -1;
constexpr int NORTH_EAST = NORTH + EAST;
constexpr int NORTH_WEST = NORTH + WEST;
constexpr int SOUTH_EAST = SOUTH + EAST;
constexpr int SOUTH_WEST = SOUTH + WEST;

/// Pawn push direction for a given color.
[[nodiscard]] constexpr int pawn_push(Color c) noexcept {
    return c == WHITE ? NORTH : SOUTH;
}

// ── Castling Rights ─────────────────────────────────────────────────────────

enum CastlingRights : uint8_t {
    NO_CASTLING  = 0,
    WHITE_OO     = 1 << 0,   // White kingside
    WHITE_OOO    = 1 << 1,   // White queenside
    BLACK_OO     = 1 << 2,   // Black kingside
    BLACK_OOO    = 1 << 3,   // Black queenside
    WHITE_BOTH   = WHITE_OO  | WHITE_OOO,
    BLACK_BOTH   = BLACK_OO  | BLACK_OOO,
    ANY_CASTLING = WHITE_BOTH | BLACK_BOTH
};

// Bitwise operators for CastlingRights
[[nodiscard]] constexpr CastlingRights operator|(CastlingRights a, CastlingRights b) noexcept {
    return static_cast<CastlingRights>(static_cast<int>(a) | static_cast<int>(b));
}
[[nodiscard]] constexpr CastlingRights operator&(CastlingRights a, CastlingRights b) noexcept {
    return static_cast<CastlingRights>(static_cast<int>(a) & static_cast<int>(b));
}
[[nodiscard]] constexpr CastlingRights operator~(CastlingRights cr) noexcept {
    return static_cast<CastlingRights>(~static_cast<int>(cr) & 0xF);
}
constexpr CastlingRights& operator|=(CastlingRights& a, CastlingRights b) noexcept {
    return a = a | b;
}
constexpr CastlingRights& operator&=(CastlingRights& a, CastlingRights b) noexcept {
    return a = a & b;
}

// ── Score type ──────────────────────────────────────────────────────────────

using Score = int;

constexpr Score SCORE_ZERO     =  0;
constexpr Score SCORE_DRAW     =  0;
constexpr Score SCORE_MATE     =  30000;
constexpr Score SCORE_INFINITE =  31000;
constexpr Score SCORE_NONE     = -32000;

/// Mate score at a given ply depth (closer mates score higher).
[[nodiscard]] constexpr Score mate_in(int ply) noexcept {
    return SCORE_MATE - ply;
}

/// Check if a score represents a forced mate.
[[nodiscard]] constexpr bool is_mate_score(Score s) noexcept {
    return (s > SCORE_MATE - 200 && s <= SCORE_MATE) ||
           (s < -SCORE_MATE + 200 && s >= -SCORE_MATE);
}

// ── Material values (centipawn baseline, docs/13 §6) ────────────────────────

constexpr Score PAWN_VALUE   = 100;
constexpr Score KNIGHT_VALUE = 320;
constexpr Score BISHOP_VALUE = 330;
constexpr Score ROOK_VALUE   = 500;
constexpr Score QUEEN_VALUE  = 900;

/// Material value lookup by piece type.
[[nodiscard]] constexpr Score piece_value(PieceType pt) noexcept {
    constexpr Score values[] = {
        PAWN_VALUE, KNIGHT_VALUE, BISHOP_VALUE,
        ROOK_VALUE, QUEEN_VALUE, 0  // King has no material value
    };
    return values[static_cast<int>(pt)];
}

// ── Phase weights (docs/14 §Game Phase) ─────────────────────────────────────
// Knight=1, Bishop=1, Rook=2, Queen=4, Max=24

constexpr int PHASE_KNIGHT = 1;
constexpr int PHASE_BISHOP = 1;
constexpr int PHASE_ROOK   = 2;
constexpr int PHASE_QUEEN  = 4;
constexpr int PHASE_TOTAL  = 24;  // 4*(1+1+2+4) / 2 sides -> 2*(1+1+2+4) per side * 2 = wait
// Actually: 2N + 2B + 2R + 1Q per side = 2*1+2*1+2*2+1*4 = 2+2+4+4 = 12 per side, 24 total

/// Phase weight lookup by piece type.
[[nodiscard]] constexpr int phase_weight(PieceType pt) noexcept {
    constexpr int weights[] = { 0, PHASE_KNIGHT, PHASE_BISHOP, PHASE_ROOK, PHASE_QUEEN, 0 };
    return weights[static_cast<int>(pt)];
}

} // namespace chess
