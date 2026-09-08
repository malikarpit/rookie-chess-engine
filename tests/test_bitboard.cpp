// ============================================================================
// test_bitboard.cpp — Unit tests for bitboard.hpp
// ============================================================================
// Phase 1 exit criteria: bitboard basics, file/rank masks, center zones,
// attack tables, shifts, distance functions.
// ============================================================================

#include <gtest/gtest.h>
#include "board/bitboard.hpp"

using namespace chess;

// ── square_bb ───────────────────────────────────────────────────────────────

TEST(BitboardTest, SquareBB) {
    EXPECT_EQ(square_bb(SQ_A1), 1ULL);
    EXPECT_EQ(square_bb(SQ_B1), 2ULL);
    EXPECT_EQ(square_bb(SQ_H8), 1ULL << 63);
}

TEST(BitboardTest, SquareBBUniqueness) {
    // Every square produces a unique single-bit bitboard
    for (int i = 0; i < 64; ++i) {
        Bitboard bb = square_bb(static_cast<Square>(i));
        EXPECT_EQ(popcount(bb), 1);
        EXPECT_EQ(lsb(bb), static_cast<Square>(i));
    }
}

// ── popcount ────────────────────────────────────────────────────────────────

TEST(BitboardTest, Popcount) {
    EXPECT_EQ(popcount(BB_EMPTY), 0);
    EXPECT_EQ(popcount(BB_ALL), 64);
    EXPECT_EQ(popcount(0x00FF00FF00FF00FFULL), 32);
    EXPECT_EQ(popcount(square_bb(SQ_E4)), 1);
}

// ── lsb / msb ───────────────────────────────────────────────────────────────

TEST(BitboardTest, LSB) {
    EXPECT_EQ(lsb(square_bb(SQ_A1)), SQ_A1);
    EXPECT_EQ(lsb(square_bb(SQ_H8)), SQ_H8);
    EXPECT_EQ(lsb(RANK_2_BB), SQ_A2);
}

TEST(BitboardTest, MSB) {
    EXPECT_EQ(msb(square_bb(SQ_A1)), SQ_A1);
    EXPECT_EQ(msb(square_bb(SQ_H8)), SQ_H8);
    EXPECT_EQ(msb(RANK_2_BB), SQ_H2);
}

// ── pop_lsb ─────────────────────────────────────────────────────────────────

TEST(BitboardTest, PopLSB) {
    Bitboard bb = square_bb(SQ_A1) | square_bb(SQ_E4) | square_bb(SQ_H8);
    EXPECT_EQ(popcount(bb), 3);

    Square s1 = pop_lsb(bb);
    EXPECT_EQ(s1, SQ_A1);
    EXPECT_EQ(popcount(bb), 2);

    Square s2 = pop_lsb(bb);
    EXPECT_EQ(s2, SQ_E4);
    EXPECT_EQ(popcount(bb), 1);

    Square s3 = pop_lsb(bb);
    EXPECT_EQ(s3, SQ_H8);
    EXPECT_EQ(bb, BB_EMPTY);
}

// ── more_than_one ───────────────────────────────────────────────────────────

TEST(BitboardTest, MoreThanOne) {
    EXPECT_FALSE(more_than_one(BB_EMPTY));
    EXPECT_FALSE(more_than_one(square_bb(SQ_E4)));
    EXPECT_TRUE(more_than_one(square_bb(SQ_A1) | square_bb(SQ_H8)));
}

// ── File masks ──────────────────────────────────────────────────────────────

TEST(BitboardTest, FileMasks) {
    EXPECT_EQ(popcount(FILE_A_BB), 8);
    EXPECT_EQ(popcount(FILE_H_BB), 8);

    // a1 is on file A
    EXPECT_NE(FILE_A_BB & square_bb(SQ_A1), BB_EMPTY);
    EXPECT_NE(FILE_A_BB & square_bb(SQ_A8), BB_EMPTY);
    // a1 is NOT on file B
    EXPECT_EQ(FILE_B_BB & square_bb(SQ_A1), BB_EMPTY);
}

TEST(BitboardTest, FileBBLookup) {
    EXPECT_EQ(file_bb(SQ_A1), FILE_A_BB);
    EXPECT_EQ(file_bb(SQ_H8), FILE_H_BB);
    EXPECT_EQ(file_bb(SQ_E4), FILE_E_BB);
}

// ── Rank masks ──────────────────────────────────────────────────────────────

TEST(BitboardTest, RankMasks) {
    EXPECT_EQ(popcount(RANK_1_BB), 8);
    EXPECT_EQ(popcount(RANK_8_BB), 8);

    EXPECT_NE(RANK_1_BB & square_bb(SQ_A1), BB_EMPTY);
    EXPECT_NE(RANK_1_BB & square_bb(SQ_H1), BB_EMPTY);
    EXPECT_EQ(RANK_1_BB & square_bb(SQ_A2), BB_EMPTY);
}

TEST(BitboardTest, RankBBLookup) {
    EXPECT_EQ(rank_bb(SQ_A1), RANK_1_BB);
    EXPECT_EQ(rank_bb(SQ_H8), RANK_8_BB);
    EXPECT_EQ(rank_bb(SQ_E4), RANK_4_BB);
}

// ── Center zone masks ───────────────────────────────────────────────────────

TEST(BitboardTest, CenterCore) {
    EXPECT_EQ(popcount(CENTER_CORE), 4);
    EXPECT_NE(CENTER_CORE & square_bb(SQ_D4), BB_EMPTY);
    EXPECT_NE(CENTER_CORE & square_bb(SQ_E4), BB_EMPTY);
    EXPECT_NE(CENTER_CORE & square_bb(SQ_D5), BB_EMPTY);
    EXPECT_NE(CENTER_CORE & square_bb(SQ_E5), BB_EMPTY);
    EXPECT_EQ(CENTER_CORE & square_bb(SQ_C3), BB_EMPTY);
}

TEST(BitboardTest, CenterExtended) {
    EXPECT_EQ(popcount(CENTER_EXTENDED), 16);
    // Corners of extended center
    EXPECT_NE(CENTER_EXTENDED & square_bb(SQ_C3), BB_EMPTY);
    EXPECT_NE(CENTER_EXTENDED & square_bb(SQ_F6), BB_EMPTY);
    EXPECT_NE(CENTER_EXTENDED & square_bb(SQ_C6), BB_EMPTY);
    EXPECT_NE(CENTER_EXTENDED & square_bb(SQ_F3), BB_EMPTY);
    // Outside extended center
    EXPECT_EQ(CENTER_EXTENDED & square_bb(SQ_B3), BB_EMPTY);
    EXPECT_EQ(CENTER_EXTENDED & square_bb(SQ_C2), BB_EMPTY);
    EXPECT_EQ(CENTER_EXTENDED & square_bb(SQ_G6), BB_EMPTY);
    EXPECT_EQ(CENTER_EXTENDED & square_bb(SQ_C7), BB_EMPTY);
}

// ── Shift operations ────────────────────────────────────────────────────────

TEST(BitboardTest, ShiftNorth) {
    EXPECT_EQ(shift_north(square_bb(SQ_A1)), square_bb(SQ_A2));
    EXPECT_EQ(shift_north(RANK_8_BB), BB_EMPTY);  // falls off
}

TEST(BitboardTest, ShiftSouth) {
    EXPECT_EQ(shift_south(square_bb(SQ_A2)), square_bb(SQ_A1));
    EXPECT_EQ(shift_south(RANK_1_BB), BB_EMPTY);
}

TEST(BitboardTest, ShiftEast) {
    EXPECT_EQ(shift_east(square_bb(SQ_A1)), square_bb(SQ_B1));
    // h-file should not wrap to a-file
    EXPECT_EQ(shift_east(square_bb(SQ_H1)), BB_EMPTY);
}

TEST(BitboardTest, ShiftWest) {
    EXPECT_EQ(shift_west(square_bb(SQ_B1)), square_bb(SQ_A1));
    EXPECT_EQ(shift_west(square_bb(SQ_A1)), BB_EMPTY);
}

TEST(BitboardTest, ShiftDiagonals) {
    EXPECT_EQ(shift_ne(square_bb(SQ_A1)), square_bb(SQ_B2));
    EXPECT_EQ(shift_nw(square_bb(SQ_B2)), square_bb(SQ_A3));
    EXPECT_EQ(shift_se(square_bb(SQ_B2)), square_bb(SQ_C1));
    EXPECT_EQ(shift_sw(square_bb(SQ_B2)), square_bb(SQ_A1));

    // Edge wrapping prevention
    EXPECT_EQ(shift_ne(square_bb(SQ_H1)), BB_EMPTY);
    EXPECT_EQ(shift_nw(square_bb(SQ_A1)), BB_EMPTY);
}

// ── Pawn attack bitboard ────────────────────────────────────────────────────

TEST(BitboardTest, PawnAttacksBB) {
    Bitboard wpawns = square_bb(SQ_E4);
    Bitboard attacks = pawn_attacks_bb(WHITE, wpawns);
    EXPECT_NE(attacks & square_bb(SQ_D5), BB_EMPTY);
    EXPECT_NE(attacks & square_bb(SQ_F5), BB_EMPTY);
    EXPECT_EQ(popcount(attacks), 2);

    Bitboard bpawns = square_bb(SQ_E5);
    attacks = pawn_attacks_bb(BLACK, bpawns);
    EXPECT_NE(attacks & square_bb(SQ_D4), BB_EMPTY);
    EXPECT_NE(attacks & square_bb(SQ_F4), BB_EMPTY);
}

// ── Knight attack table ─────────────────────────────────────────────────────

TEST(AttackTableTest, KnightCenter) {
    Bitboard atk = attacks::knight_attacks(SQ_E4);
    EXPECT_EQ(popcount(atk), 8);  // 8 knight moves from center
    EXPECT_NE(atk & square_bb(SQ_D6), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_F6), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_C5), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_G5), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_C3), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_G3), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_D2), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_F2), BB_EMPTY);
}

TEST(AttackTableTest, KnightCorner) {
    Bitboard atk = attacks::knight_attacks(SQ_A1);
    EXPECT_EQ(popcount(atk), 2);  // only b3, c2
    EXPECT_NE(atk & square_bb(SQ_B3), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_C2), BB_EMPTY);
}

// ── King attack table ───────────────────────────────────────────────────────

TEST(AttackTableTest, KingCenter) {
    Bitboard atk = attacks::king_attacks(SQ_E4);
    EXPECT_EQ(popcount(atk), 8);
}

TEST(AttackTableTest, KingCorner) {
    Bitboard atk = attacks::king_attacks(SQ_A1);
    EXPECT_EQ(popcount(atk), 3);  // a2, b1, b2
    EXPECT_NE(atk & square_bb(SQ_A2), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_B1), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_B2), BB_EMPTY);
}

TEST(AttackTableTest, KingEdge) {
    Bitboard atk = attacks::king_attacks(SQ_A4);
    EXPECT_EQ(popcount(atk), 5);
}

// ── Pawn attack table ───────────────────────────────────────────────────────

TEST(AttackTableTest, PawnAttacks) {
    // White pawn on e4 attacks d5, f5
    Bitboard atk = attacks::pawn_attacks(WHITE, SQ_E4);
    EXPECT_EQ(popcount(atk), 2);
    EXPECT_NE(atk & square_bb(SQ_D5), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_F5), BB_EMPTY);

    // Black pawn on e5 attacks d4, f4
    atk = attacks::pawn_attacks(BLACK, SQ_E5);
    EXPECT_EQ(popcount(atk), 2);
    EXPECT_NE(atk & square_bb(SQ_D4), BB_EMPTY);
    EXPECT_NE(atk & square_bb(SQ_F4), BB_EMPTY);

    // Edge: white pawn on a2 attacks only b3
    atk = attacks::pawn_attacks(WHITE, SQ_A2);
    EXPECT_EQ(popcount(atk), 1);
    EXPECT_NE(atk & square_bb(SQ_B3), BB_EMPTY);
}

// ── Distance helpers ────────────────────────────────────────────────────────

TEST(DistanceTest, Chebyshev) {
    EXPECT_EQ(chebyshev_distance(SQ_A1, SQ_A1), 0);
    EXPECT_EQ(chebyshev_distance(SQ_A1, SQ_B2), 1);
    EXPECT_EQ(chebyshev_distance(SQ_A1, SQ_H8), 7);
    EXPECT_EQ(chebyshev_distance(SQ_E4, SQ_E4), 0);
    EXPECT_EQ(chebyshev_distance(SQ_A1, SQ_A8), 7);
    EXPECT_EQ(chebyshev_distance(SQ_A1, SQ_H1), 7);
}

TEST(DistanceTest, Manhattan) {
    EXPECT_EQ(manhattan_distance(SQ_A1, SQ_A1), 0);
    EXPECT_EQ(manhattan_distance(SQ_A1, SQ_B2), 2);
    EXPECT_EQ(manhattan_distance(SQ_A1, SQ_H8), 14);
    EXPECT_EQ(manhattan_distance(SQ_A1, SQ_H1), 7);
}

// ── Adjacent files ──────────────────────────────────────────────────────────

TEST(BitboardTest, AdjacentFiles) {
    // File A (0): only file B adjacent
    Bitboard adj = adjacent_files(0);
    EXPECT_EQ(adj, FILE_B_BB);

    // File D (3): files C and E
    adj = adjacent_files(3);
    EXPECT_EQ(adj, FILE_C_BB | FILE_E_BB);

    // File H (7): only file G
    adj = adjacent_files(7);
    EXPECT_EQ(adj, FILE_G_BB);
}
