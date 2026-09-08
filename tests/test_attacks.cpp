// ============================================================================
// test_attacks.cpp — Unit tests for Phase 3: Attack Generation
// ============================================================================
// Tests: sliding piece ray attacks (bishop, rook, queen), is_square_attacked,
// in_check, attackers_to, edge cases (pins, discovered attacks, empty board).
// ============================================================================

#include <gtest/gtest.h>
#include "board/position.hpp"
#include "board/bitboard.hpp"

using namespace chess;

// ─────────────────────────────────────────────────────────────────────────────
// Sliding piece attacks (standalone functions)
// ─────────────────────────────────────────────────────────────────────────────

// ── Bishop ──────────────────────────────────────────────────────────────────

TEST(BishopAttackTest, EmptyBoardCenter) {
    // Bishop on d4, empty board → 13 attacked squares (all diagonals)
    Bitboard occ = BB_EMPTY;
    Bitboard att = bishop_attacks(SQ_D4, occ);
    EXPECT_EQ(popcount(att), 13);

    // Specific diagonals from d4
    EXPECT_NE(att & square_bb(SQ_E5), BB_EMPTY);  // NE
    EXPECT_NE(att & square_bb(SQ_G7), BB_EMPTY);  // NE far
    EXPECT_NE(att & square_bb(SQ_H8), BB_EMPTY);  // NE corner
    EXPECT_NE(att & square_bb(SQ_C5), BB_EMPTY);  // NW
    EXPECT_NE(att & square_bb(SQ_A7), BB_EMPTY);  // NW far
    EXPECT_NE(att & square_bb(SQ_E3), BB_EMPTY);  // SE
    EXPECT_NE(att & square_bb(SQ_C3), BB_EMPTY);  // SW
    EXPECT_NE(att & square_bb(SQ_A1), BB_EMPTY);  // SW far
}

TEST(BishopAttackTest, EmptyBoardCorner) {
    // Bishop on a1, empty board → 7 attacked squares (NE diagonal only)
    Bitboard att = bishop_attacks(SQ_A1, BB_EMPTY);
    EXPECT_EQ(popcount(att), 7);
    EXPECT_NE(att & square_bb(SQ_H8), BB_EMPTY);  // Full diagonal
}

TEST(BishopAttackTest, BlockedByPiece) {
    // Bishop on d4, blocker on f6 → NE ray stops at f6 (included as capture sq)
    Bitboard occ = square_bb(SQ_F6);
    Bitboard att = bishop_attacks(SQ_D4, occ);

    EXPECT_NE(att & square_bb(SQ_E5), BB_EMPTY);  // Before blocker
    EXPECT_NE(att & square_bb(SQ_F6), BB_EMPTY);  // Blocker square itself
    EXPECT_EQ(att & square_bb(SQ_G7), BB_EMPTY);  // After blocker — blocked
    EXPECT_EQ(att & square_bb(SQ_H8), BB_EMPTY);  // After blocker — blocked
    // Other diagonals should be unaffected
    EXPECT_NE(att & square_bb(SQ_A1), BB_EMPTY);
}

TEST(BishopAttackTest, MultipleBlockers) {
    // Bishop on e4, blockers on c2 (SW), g6 (NE)
    Bitboard occ = square_bb(SQ_C2) | square_bb(SQ_G6);
    Bitboard att = bishop_attacks(SQ_E4, occ);

    // SW ray: f3 not on SW ray from e4, d3→c2(blocker)→stop
    EXPECT_NE(att & square_bb(SQ_D3), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_C2), BB_EMPTY);  // blocker included
    EXPECT_EQ(att & square_bb(SQ_B1), BB_EMPTY);  // blocked

    // NE ray: f5→g6(blocker)→stop
    EXPECT_NE(att & square_bb(SQ_F5), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_G6), BB_EMPTY);  // blocker included
    EXPECT_EQ(att & square_bb(SQ_H7), BB_EMPTY);  // blocked
}

// ── Rook ────────────────────────────────────────────────────────────────────

TEST(RookAttackTest, EmptyBoardCenter) {
    // Rook on d4, empty board → 14 attacked squares
    Bitboard att = rook_attacks(SQ_D4, BB_EMPTY);
    EXPECT_EQ(popcount(att), 14);

    // Check all four rays
    EXPECT_NE(att & square_bb(SQ_D8), BB_EMPTY);  // North
    EXPECT_NE(att & square_bb(SQ_D1), BB_EMPTY);  // South
    EXPECT_NE(att & square_bb(SQ_A4), BB_EMPTY);  // West
    EXPECT_NE(att & square_bb(SQ_H4), BB_EMPTY);  // East
}

TEST(RookAttackTest, EmptyBoardCorner) {
    Bitboard att = rook_attacks(SQ_A1, BB_EMPTY);
    EXPECT_EQ(popcount(att), 14);
    EXPECT_NE(att & square_bb(SQ_A8), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_H1), BB_EMPTY);
}

TEST(RookAttackTest, BlockedByPiece) {
    // Rook on d4, blocker on d6 → North ray stops at d6
    Bitboard occ = square_bb(SQ_D6);
    Bitboard att = rook_attacks(SQ_D4, occ);

    EXPECT_NE(att & square_bb(SQ_D5), BB_EMPTY);  // Before blocker
    EXPECT_NE(att & square_bb(SQ_D6), BB_EMPTY);  // Blocker itself
    EXPECT_EQ(att & square_bb(SQ_D7), BB_EMPTY);  // After — blocked
    EXPECT_EQ(att & square_bb(SQ_D8), BB_EMPTY);  // After — blocked
    // Other rays unaffected
    EXPECT_NE(att & square_bb(SQ_D1), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_A4), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_H4), BB_EMPTY);
}

// ── Queen ───────────────────────────────────────────────────────────────────

TEST(QueenAttackTest, EmptyBoardCenter) {
    // Queen on d4, empty board = bishop (13) + rook (14) = 27
    Bitboard att = queen_attacks(SQ_D4, BB_EMPTY);
    EXPECT_EQ(popcount(att), 27);
}

TEST(QueenAttackTest, CombinesBishopAndRook) {
    Bitboard occ = square_bb(SQ_D6) | square_bb(SQ_F6);
    Bitboard q_att = queen_attacks(SQ_D4, occ);
    Bitboard b_att = bishop_attacks(SQ_D4, occ);
    Bitboard r_att = rook_attacks(SQ_D4, occ);
    EXPECT_EQ(q_att, b_att | r_att);
}

// ─────────────────────────────────────────────────────────────────────────────
// is_square_attacked (Position method)
// ─────────────────────────────────────────────────────────────────────────────

class AttackDetectionTest : public ::testing::Test {
protected:
    Position pos;
};

TEST_F(AttackDetectionTest, StartPosKingNotInCheck) {
    pos.set_startpos();
    EXPECT_FALSE(pos.in_check(WHITE));
    EXPECT_FALSE(pos.in_check(BLACK));
}

TEST_F(AttackDetectionTest, PawnAttacksSquare) {
    // White pawn on e4 attacks d5 and f5
    pos.set_fen("4k3/8/8/8/4P3/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_D5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F5, WHITE));
    EXPECT_FALSE(pos.is_square_attacked(SQ_E5, WHITE));  // pawns don't attack forward
}

TEST_F(AttackDetectionTest, BlackPawnAttacksSquare) {
    // Black pawn on e5 attacks d4 and f4
    pos.set_fen("4k3/8/8/4p3/8/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_D4, BLACK));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F4, BLACK));
    EXPECT_FALSE(pos.is_square_attacked(SQ_E4, BLACK));
}

TEST_F(AttackDetectionTest, KnightAttacks) {
    // Knight on d4 attacks c2, e2, b3, f3, b5, f5, c6, e6
    pos.set_fen("4k3/8/8/8/3N4/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_C2, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_E2, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_B3, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F3, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_B5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_C6, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_E6, WHITE));
    EXPECT_FALSE(pos.is_square_attacked(SQ_D5, WHITE));  // not a knight move
}

TEST_F(AttackDetectionTest, BishopAttacks) {
    // Clear board, bishop on e4 — clean test without interference
    pos.set_fen("4k3/8/8/8/4B3/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_D5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_H7, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_A8, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_D3, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_B1, WHITE));  // not blocked (king is on e1)
    EXPECT_FALSE(pos.is_square_attacked(SQ_E5, WHITE));  // not diagonal
}

TEST_F(AttackDetectionTest, RookAttacks) {
    pos.set_fen("4k3/8/8/8/4R3/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_E5, WHITE));  // north
    EXPECT_TRUE(pos.is_square_attacked(SQ_E8, WHITE));  // far north (hits king)
    EXPECT_TRUE(pos.is_square_attacked(SQ_E3, WHITE));  // south
    EXPECT_TRUE(pos.is_square_attacked(SQ_E1, WHITE));  // far south (hits king)
    EXPECT_TRUE(pos.is_square_attacked(SQ_A4, WHITE));  // west
    EXPECT_TRUE(pos.is_square_attacked(SQ_H4, WHITE));  // east
    EXPECT_FALSE(pos.is_square_attacked(SQ_D5, WHITE)); // not a rook move
}

TEST_F(AttackDetectionTest, RookBlockedByFriendly) {
    // Rook on a1, own pawn on a2 → a3 not attacked
    pos.set_fen("4k3/8/8/8/8/8/P7/R3K3 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_A2, WHITE));   // a2 is attacked (rook sees it)
    EXPECT_FALSE(pos.is_square_attacked(SQ_A3, WHITE));  // blocked by pawn on a2
}

TEST_F(AttackDetectionTest, QueenAttacksCombined) {
    pos.set_fen("4k3/8/8/8/4Q3/8/8/4K3 w - - 0 1");
    // Diagonal (bishop-like)
    EXPECT_TRUE(pos.is_square_attacked(SQ_D5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_H7, WHITE));
    // Straight (rook-like)
    EXPECT_TRUE(pos.is_square_attacked(SQ_E8, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_A4, WHITE));
}

TEST_F(AttackDetectionTest, KingAttacks) {
    pos.set_fen("4k3/8/8/8/4K3/8/8/8 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_D3, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_E3, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F3, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_D4, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F4, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_D5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_E5, WHITE));
    EXPECT_TRUE(pos.is_square_attacked(SQ_F5, WHITE));
    EXPECT_FALSE(pos.is_square_attacked(SQ_E6, WHITE));  // too far
}

// ─────────────────────────────────────────────────────────────────────────────
// in_check tests
// ─────────────────────────────────────────────────────────────────────────────

TEST_F(AttackDetectionTest, SimpleCheck) {
    // White king on e1, black rook on e8 → white is in check
    pos.set_fen("4r3/8/8/8/8/8/8/4K2k w - - 0 1");
    EXPECT_TRUE(pos.in_check(WHITE));
    EXPECT_FALSE(pos.in_check(BLACK));
}

TEST_F(AttackDetectionTest, DiagonalCheck) {
    // White king on e1, black bishop on h4 → check via diagonal
    pos.set_fen("7k/8/8/8/7b/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.in_check(WHITE));
}

TEST_F(AttackDetectionTest, KnightCheck) {
    // White king on e1, black knight on d3 → check
    pos.set_fen("7k/8/8/8/8/3n4/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.in_check(WHITE));
}

TEST_F(AttackDetectionTest, PawnCheck) {
    // White king on e4, black pawn on d5 → check
    pos.set_fen("7k/8/8/3p4/4K3/8/8/8 w - - 0 1");
    EXPECT_TRUE(pos.in_check(WHITE));
}

TEST_F(AttackDetectionTest, BlockedCheck) {
    // White king on e1, black rook on e8, but white rook on e4 blocks
    pos.set_fen("4r2k/8/8/8/4R3/8/8/4K3 w - - 0 1");
    EXPECT_FALSE(pos.in_check(WHITE));
}

TEST_F(AttackDetectionTest, DoubleCheck) {
    // White king on e1 attacked by black rook on e8 AND black bishop on a5
    // (need to clear intervening pieces)
    pos.set_fen("4r2k/8/8/b7/8/8/8/4K3 w - - 0 1");
    EXPECT_TRUE(pos.in_check(WHITE));
    // attackers_to should show both attackers
    Bitboard att = pos.attackers_to(SQ_E1);
    EXPECT_GE(popcount(att & pos.pieces(BLACK)), 2);
}

TEST_F(AttackDetectionTest, NoCheckDefaultInCheck) {
    pos.set_startpos();
    EXPECT_FALSE(pos.in_check());  // no-argument version uses side_to_move
}

// ─────────────────────────────────────────────────────────────────────────────
// attackers_to tests
// ─────────────────────────────────────────────────────────────────────────────

TEST_F(AttackDetectionTest, AttackersToStartPosE4) {
    // In starting position, e4 is not attacked by anyone (all pawns/pieces blocked)
    // Actually: no piece can reach e4 in the starting position
    // Wait — d2 pawn attacks e3 not e4, f2 pawn attacks e3 not e4
    // Knights on b1/g1: b1 attacks a3,c3; g1 attacks f3,h3 — not e4.
    // So e4 is not attacked.
    pos.set_startpos();
    Bitboard att = pos.attackers_to(SQ_E4);
    EXPECT_EQ(att, BB_EMPTY);
}

TEST_F(AttackDetectionTest, AttackersToD5) {
    // Position with multiple attackers on d5
    // White: pawn on c4 and e4 both attack d5; knight on f4 attacks d5
    pos.set_fen("4k3/8/8/8/2P1Pn2/8/8/4K3 w - - 0 1");
    Bitboard att = pos.attackers_to(SQ_D5);

    // White pawns c4 and e4 attack d5
    EXPECT_NE(att & square_bb(SQ_C4), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_E4), BB_EMPTY);

    // Black knight on f4 also attacks d5? f4→d5 = (-2,+1) → yes!
    EXPECT_NE(att & square_bb(SQ_F4), BB_EMPTY);
}

TEST_F(AttackDetectionTest, AttackersToBothSides) {
    // White bishop on c3 attacks e5 (diagonal NE).
    // Black knight on d3 attacks e5: d3→e5 is delta (file+1, rank+2) = valid knight jump.
    pos.set_fen("4k3/8/8/8/8/2Bn4/8/4K3 w - - 0 1");
    Bitboard att = pos.attackers_to(SQ_E5);

    // White bishop c3 → e5: yes (diagonal NE)
    EXPECT_NE(att & square_bb(SQ_C3), BB_EMPTY);

    // Black knight d3 → e5: delta=(1,2) is a valid knight jump
    EXPECT_NE(att & square_bb(SQ_D3), BB_EMPTY);
}

// ─────────────────────────────────────────────────────────────────────────────
// Sliding attack edge cases
// ─────────────────────────────────────────────────────────────────────────────

TEST(SlidingEdgeCases, BishopH1) {
    Bitboard att = bishop_attacks(SQ_H1, BB_EMPTY);
    EXPECT_EQ(popcount(att), 7);
    EXPECT_NE(att & square_bb(SQ_A8), BB_EMPTY);  // full anti-diagonal
}

TEST(SlidingEdgeCases, RookA8) {
    Bitboard att = rook_attacks(SQ_A8, BB_EMPTY);
    EXPECT_EQ(popcount(att), 14);
    EXPECT_NE(att & square_bb(SQ_A1), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_H8), BB_EMPTY);
}

TEST(SlidingEdgeCases, RookFullyBlocked) {
    // Rook on d4, surrounded on all 4 sides by blockers
    Bitboard occ = square_bb(SQ_D5) | square_bb(SQ_D3) |
                   square_bb(SQ_C4) | square_bb(SQ_E4);
    Bitboard att = rook_attacks(SQ_D4, occ);
    // Only the 4 blocker squares are in the attack set
    EXPECT_EQ(popcount(att), 4);
    EXPECT_NE(att & square_bb(SQ_D5), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_D3), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_C4), BB_EMPTY);
    EXPECT_NE(att & square_bb(SQ_E4), BB_EMPTY);
}

TEST(SlidingEdgeCases, BishopFullyBlocked) {
    Bitboard occ = square_bb(SQ_C3) | square_bb(SQ_E3) |
                   square_bb(SQ_C5) | square_bb(SQ_E5);
    Bitboard att = bishop_attacks(SQ_D4, occ);
    EXPECT_EQ(popcount(att), 4);
}

// ─────────────────────────────────────────────────────────────────────────────
// X-ray / blocking interaction tests
// ─────────────────────────────────────────────────────────────────────────────

TEST_F(AttackDetectionTest, RookBehindRook) {
    // Two white rooks on e-file: Re1 is blocked by Re4
    pos.set_fen("4k3/8/8/8/4R3/8/8/4RK2 w - - 0 1");
    // e8 attacked by Re4 (clear path north)
    EXPECT_TRUE(pos.is_square_attacked(SQ_E8, WHITE));
    // e5 attacked by Re4 (one square north)
    EXPECT_TRUE(pos.is_square_attacked(SQ_E5, WHITE));
    // Re1 is blocked by Re4, so Re1 cannot attack e5+ directly
    // But e3 is attacked by Re1 (between e1 and e4)
    EXPECT_TRUE(pos.is_square_attacked(SQ_E3, WHITE));
}

TEST_F(AttackDetectionTest, QueenSeenThroughEmptyDiagonal) {
    // Queen on a1, attacks h8 on empty diagonal
    pos.set_fen("4k3/8/8/8/8/8/8/Q3K3 w - - 0 1");
    EXPECT_TRUE(pos.is_square_attacked(SQ_H8, WHITE));   // diagonal a1-h8
    EXPECT_TRUE(pos.is_square_attacked(SQ_D4, WHITE));   // diagonal
    EXPECT_TRUE(pos.is_square_attacked(SQ_A8, WHITE));   // file
    // Rank: Qa1 east ray is blocked by Ke1 → d1 attacked, e1 attacked, but f1-h1 blocked
    EXPECT_TRUE(pos.is_square_attacked(SQ_D1, WHITE));   // rank (before king)
    EXPECT_FALSE(pos.is_square_attacked(SQ_H1, WHITE));  // rank (blocked by king on e1)
}
