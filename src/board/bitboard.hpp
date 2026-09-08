// ============================================================================
// bitboard.hpp — 64-bit bitboard type, operations, and precomputed masks
// ============================================================================
//
// INPUTS:   Square indices from types.hpp.
// OUTPUTS:  Bitboard type, manipulation functions, file/rank/zone masks.
// RESPONSIBILITY: All bit-level board operations used by move generation,
//           attack detection, and heuristic feature extraction.
// DOES NOT: Contain position state, move generation logic, or evaluation.
//
// A Bitboard is a uint64_t where bit i corresponds to Square i.
// Bit 0 = a1, Bit 63 = h8 (matches LERF square indexing).
//
// ============================================================================
#pragma once

#include "types.hpp"
#include <array>
#include <bit>
#include <cstdint>

namespace chess {

using Bitboard = uint64_t;

// ── Constants ───────────────────────────────────────────────────────────────

constexpr Bitboard BB_EMPTY = 0ULL;
constexpr Bitboard BB_ALL   = ~0ULL;

// ── Single-square bitboard ──────────────────────────────────────────────────

[[nodiscard]] constexpr Bitboard square_bb(Square sq) noexcept {
    return 1ULL << static_cast<int>(sq);
}

// ── Bit manipulation ────────────────────────────────────────────────────────

/// Number of set bits (piece count, mobility count, etc.).
[[nodiscard]] inline int popcount(Bitboard b) noexcept {
    return std::popcount(b);
}

/// Index of the least significant set bit (lowest-index occupied square).
[[nodiscard]] inline Square lsb(Bitboard b) noexcept {
    assert(b != 0);
    return static_cast<Square>(std::countr_zero(b));
}

/// Index of the most significant set bit (highest-index occupied square).
[[nodiscard]] inline Square msb(Bitboard b) noexcept {
    assert(b != 0);
    return static_cast<Square>(63 - std::countl_zero(b));
}

/// Pop the least significant bit and return its square index.
/// This is the standard iteration primitive for bitboard loops:
///   while (bb) { Square sq = pop_lsb(bb); ... }
inline Square pop_lsb(Bitboard& b) noexcept {
    Square s = lsb(b);
    b &= b - 1;
    return s;
}

/// Check if more than one bit is set.
[[nodiscard]] constexpr bool more_than_one(Bitboard b) noexcept {
    return b & (b - 1);
}

// ── File masks ──────────────────────────────────────────────────────────────

constexpr Bitboard FILE_A_BB = 0x0101010101010101ULL;
constexpr Bitboard FILE_B_BB = FILE_A_BB << 1;
constexpr Bitboard FILE_C_BB = FILE_A_BB << 2;
constexpr Bitboard FILE_D_BB = FILE_A_BB << 3;
constexpr Bitboard FILE_E_BB = FILE_A_BB << 4;
constexpr Bitboard FILE_F_BB = FILE_A_BB << 5;
constexpr Bitboard FILE_G_BB = FILE_A_BB << 6;
constexpr Bitboard FILE_H_BB = FILE_A_BB << 7;

/// File mask array indexed by file (0..7).
constexpr Bitboard FILE_BB[8] = {
    FILE_A_BB, FILE_B_BB, FILE_C_BB, FILE_D_BB,
    FILE_E_BB, FILE_F_BB, FILE_G_BB, FILE_H_BB
};

/// File mask for a given square.
[[nodiscard]] constexpr Bitboard file_bb(Square s) noexcept {
    return FILE_BB[file_of(s)];
}

// ── Rank masks ──────────────────────────────────────────────────────────────

constexpr Bitboard RANK_1_BB = 0x00000000000000FFULL;
constexpr Bitboard RANK_2_BB = RANK_1_BB << 8;
constexpr Bitboard RANK_3_BB = RANK_1_BB << 16;
constexpr Bitboard RANK_4_BB = RANK_1_BB << 24;
constexpr Bitboard RANK_5_BB = RANK_1_BB << 32;
constexpr Bitboard RANK_6_BB = RANK_1_BB << 40;
constexpr Bitboard RANK_7_BB = RANK_1_BB << 48;
constexpr Bitboard RANK_8_BB = RANK_1_BB << 56;

/// Rank mask array indexed by rank (0..7).
constexpr Bitboard RANK_BB[8] = {
    RANK_1_BB, RANK_2_BB, RANK_3_BB, RANK_4_BB,
    RANK_5_BB, RANK_6_BB, RANK_7_BB, RANK_8_BB
};

/// Rank mask for a given square.
[[nodiscard]] constexpr Bitboard rank_bb(Square s) noexcept {
    return RANK_BB[rank_of(s)];
}

// ── Evaluation zone masks (docs/13 §Center Control) ─────────────────────────

/// Core center: d4, e4, d5, e5
constexpr Bitboard CENTER_CORE =
    square_bb(SQ_D4) | square_bb(SQ_E4) |
    square_bb(SQ_D5) | square_bb(SQ_E5);

/// Extended center: c3–f6 (4 files × 4 ranks = 16 squares)
constexpr Bitboard CENTER_EXTENDED =
    // Files c–f on ranks 3–6
    (FILE_C_BB | FILE_D_BB | FILE_E_BB | FILE_F_BB) &
    (RANK_3_BB | RANK_4_BB | RANK_5_BB | RANK_6_BB);

// ── Pawn-structure helper masks ─────────────────────────────────────────────

/// Adjacent files (for isolated pawn detection).
constexpr Bitboard adjacent_files(int file) noexcept {
    Bitboard adj = BB_EMPTY;
    if (file > 0) adj |= FILE_BB[file - 1];
    if (file < 7) adj |= FILE_BB[file + 1];
    return adj;
}

// ── Shift operations (safe: bits falling off the edge disappear) ────────────

[[nodiscard]] constexpr Bitboard shift_north(Bitboard b) noexcept { return b << 8; }
[[nodiscard]] constexpr Bitboard shift_south(Bitboard b) noexcept { return b >> 8; }
[[nodiscard]] constexpr Bitboard shift_east (Bitboard b) noexcept { return (b << 1) & ~FILE_A_BB; }
[[nodiscard]] constexpr Bitboard shift_west (Bitboard b) noexcept { return (b >> 1) & ~FILE_H_BB; }
[[nodiscard]] constexpr Bitboard shift_ne   (Bitboard b) noexcept { return (b << 9) & ~FILE_A_BB; }
[[nodiscard]] constexpr Bitboard shift_nw   (Bitboard b) noexcept { return (b << 7) & ~FILE_H_BB; }
[[nodiscard]] constexpr Bitboard shift_se   (Bitboard b) noexcept { return (b >> 7) & ~FILE_A_BB; }
[[nodiscard]] constexpr Bitboard shift_sw   (Bitboard b) noexcept { return (b >> 9) & ~FILE_H_BB; }

/// Pawn attack targets from a set of pawns.
[[nodiscard]] constexpr Bitboard pawn_attacks_bb(Color c, Bitboard pawns) noexcept {
    if (c == WHITE)
        return shift_ne(pawns) | shift_nw(pawns);
    else
        return shift_se(pawns) | shift_sw(pawns);
}

// ── Sliding piece attacks (Phase 3) ─────────────────────────────────────────
// Classical ray-loop approach: walk each ray direction one square at a time,
// stopping when we hit a blocker or the board edge. Correct and readable;
// can be replaced with magic bitboards later if profiling demands it.

/// Bishop attacks from `sq` given `occupied` blocker board.
[[nodiscard]] inline Bitboard bishop_attacks(Square sq, Bitboard occupied) noexcept {
    Bitboard attacks = BB_EMPTY;
    int r = rank_of(sq), f = file_of(sq);

    // NE
    for (int rr = r+1, ff = f+1; rr < 8 && ff < 8; ++rr, ++ff) {
        Bitboard b = square_bb(make_square(ff, rr));
        attacks |= b;
        if (occupied & b) break;
    }
    // NW
    for (int rr = r+1, ff = f-1; rr < 8 && ff >= 0; ++rr, --ff) {
        Bitboard b = square_bb(make_square(ff, rr));
        attacks |= b;
        if (occupied & b) break;
    }
    // SE
    for (int rr = r-1, ff = f+1; rr >= 0 && ff < 8; --rr, ++ff) {
        Bitboard b = square_bb(make_square(ff, rr));
        attacks |= b;
        if (occupied & b) break;
    }
    // SW
    for (int rr = r-1, ff = f-1; rr >= 0 && ff >= 0; --rr, --ff) {
        Bitboard b = square_bb(make_square(ff, rr));
        attacks |= b;
        if (occupied & b) break;
    }
    return attacks;
}

/// Rook attacks from `sq` given `occupied` blocker board.
[[nodiscard]] inline Bitboard rook_attacks(Square sq, Bitboard occupied) noexcept {
    Bitboard attacks = BB_EMPTY;
    int r = rank_of(sq), f = file_of(sq);

    // North
    for (int rr = r+1; rr < 8; ++rr) {
        Bitboard b = square_bb(make_square(f, rr));
        attacks |= b;
        if (occupied & b) break;
    }
    // South
    for (int rr = r-1; rr >= 0; --rr) {
        Bitboard b = square_bb(make_square(f, rr));
        attacks |= b;
        if (occupied & b) break;
    }
    // East
    for (int ff = f+1; ff < 8; ++ff) {
        Bitboard b = square_bb(make_square(ff, r));
        attacks |= b;
        if (occupied & b) break;
    }
    // West
    for (int ff = f-1; ff >= 0; --ff) {
        Bitboard b = square_bb(make_square(ff, r));
        attacks |= b;
        if (occupied & b) break;
    }
    return attacks;
}

/// Queen attacks = bishop + rook from same square and occupied.
[[nodiscard]] inline Bitboard queen_attacks(Square sq, Bitboard occupied) noexcept {
    return bishop_attacks(sq, occupied) | rook_attacks(sq, occupied);
}

// ── Precomputed non-sliding attack tables ───────────────────────────────────

namespace attacks {

/// Knight attack mask for each square. Computed at compile time.
constexpr Bitboard compute_knight_attacks(Square sq) noexcept {
    Bitboard b = BB_EMPTY;
    int r = rank_of(sq), f = file_of(sq);
    constexpr int dr[] = {-2, -2, -1, -1,  1,  1,  2,  2};
    constexpr int df[] = {-1,  1, -2,  2, -2,  2, -1,  1};
    for (int i = 0; i < 8; ++i) {
        int nr = r + dr[i], nf = f + df[i];
        if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8)
            b |= square_bb(make_square(nf, nr));
    }
    return b;
}

/// King attack mask for each square. Computed at compile time.
constexpr Bitboard compute_king_attacks(Square sq) noexcept {
    Bitboard b = BB_EMPTY;
    int r = rank_of(sq), f = file_of(sq);
    for (int dr = -1; dr <= 1; ++dr)
        for (int df = -1; df <= 1; ++df) {
            if (dr == 0 && df == 0) continue;
            int nr = r + dr, nf = f + df;
            if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8)
                b |= square_bb(make_square(nf, nr));
        }
    return b;
}

/// Pawn attack mask for a single pawn square.
constexpr Bitboard compute_pawn_attacks(Color c, Square sq) noexcept {
    Bitboard pawn = square_bb(sq);
    return pawn_attacks_bb(c, pawn);
}

// Lookup tables — initialized via constexpr lambda at compile time.
inline constexpr auto KNIGHT_ATTACKS = []() {
    std::array<Bitboard, 64> table{};
    for (int sq = 0; sq < 64; ++sq)
        table[sq] = compute_knight_attacks(static_cast<Square>(sq));
    return table;
}();

inline constexpr auto KING_ATTACKS = []() {
    std::array<Bitboard, 64> table{};
    for (int sq = 0; sq < 64; ++sq)
        table[sq] = compute_king_attacks(static_cast<Square>(sq));
    return table;
}();

inline constexpr auto PAWN_ATTACKS = []() {
    std::array<std::array<Bitboard, 64>, 2> table{};
    for (int sq = 0; sq < 64; ++sq) {
        table[WHITE][sq] = compute_pawn_attacks(WHITE, static_cast<Square>(sq));
        table[BLACK][sq] = compute_pawn_attacks(BLACK, static_cast<Square>(sq));
    }
    return table;
}();

/// Look up knight attacks for a square.
[[nodiscard]] constexpr Bitboard knight_attacks(Square sq) noexcept {
    return KNIGHT_ATTACKS[static_cast<int>(sq)];
}

/// Look up king attacks for a square.
[[nodiscard]] constexpr Bitboard king_attacks(Square sq) noexcept {
    return KING_ATTACKS[static_cast<int>(sq)];
}

/// Look up pawn attacks for a single pawn square.
[[nodiscard]] constexpr Bitboard pawn_attacks(Color c, Square sq) noexcept {
    return PAWN_ATTACKS[c][static_cast<int>(sq)];
}

} // namespace attacks

// ── Distance helpers (for king safety tropism, passed pawn evaluation) ───────

/// Chebyshev distance between two squares (max of rank/file distance).
[[nodiscard]] constexpr int chebyshev_distance(Square a, Square b) noexcept {
    int dr = rank_of(a) - rank_of(b);
    int df = file_of(a) - file_of(b);
    if (dr < 0) dr = -dr;
    if (df < 0) df = -df;
    return dr > df ? dr : df;
}

/// Manhattan distance between two squares.
[[nodiscard]] constexpr int manhattan_distance(Square a, Square b) noexcept {
    int dr = rank_of(a) - rank_of(b);
    int df = file_of(a) - file_of(b);
    if (dr < 0) dr = -dr;
    if (df < 0) df = -df;
    return dr + df;
}

} // namespace chess
