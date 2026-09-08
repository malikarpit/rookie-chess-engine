// ============================================================================
// test_move.cpp — Unit tests for move.hpp
// ============================================================================
// Phase 1 exit criteria: move encoding/decoding, flag queries, promotion
// piece type mapping, sizeof guarantee.
// ============================================================================

#include <gtest/gtest.h>
#include "board/move.hpp"

using namespace chess;

// ── Size ────────────────────────────────────────────────────────────────────

TEST(MoveTest, SizeIs16Bits) {
    EXPECT_EQ(sizeof(Move), 2u);
}

// ── Quiet move ──────────────────────────────────────────────────────────────

TEST(MoveTest, QuietMove) {
    Move m(SQ_E2, SQ_E4);
    EXPECT_EQ(m.from(), SQ_E2);
    EXPECT_EQ(m.to(), SQ_E4);
    EXPECT_EQ(m.flags(), MF_QUIET);
    EXPECT_FALSE(m.is_capture());
    EXPECT_FALSE(m.is_promotion());
    EXPECT_FALSE(m.is_castle());
    EXPECT_FALSE(m.is_en_passant());
    EXPECT_FALSE(m.is_double_pawn_push());
    EXPECT_FALSE(m.is_none());
}

// ── Double pawn push ────────────────────────────────────────────────────────

TEST(MoveTest, DoublePawnPush) {
    Move m(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    EXPECT_EQ(m.from(), SQ_E2);
    EXPECT_EQ(m.to(), SQ_E4);
    EXPECT_TRUE(m.is_double_pawn_push());
    EXPECT_FALSE(m.is_capture());
}

// ── Capture ─────────────────────────────────────────────────────────────────

TEST(MoveTest, Capture) {
    Move m(SQ_E4, SQ_D5, MF_CAPTURE);
    EXPECT_EQ(m.from(), SQ_E4);
    EXPECT_EQ(m.to(), SQ_D5);
    EXPECT_TRUE(m.is_capture());
    EXPECT_FALSE(m.is_promotion());
    EXPECT_FALSE(m.is_en_passant());
}

// ── En passant ──────────────────────────────────────────────────────────────

TEST(MoveTest, EnPassant) {
    Move m(SQ_E5, SQ_D6, MF_EP_CAPTURE);
    EXPECT_TRUE(m.is_en_passant());
    EXPECT_TRUE(m.is_capture());
    EXPECT_FALSE(m.is_promotion());
}

// ── Castling ────────────────────────────────────────────────────────────────

TEST(MoveTest, KingsideCastle) {
    Move m(SQ_E1, SQ_G1, MF_KING_CASTLE);
    EXPECT_TRUE(m.is_castle());
    EXPECT_EQ(m.flags(), MF_KING_CASTLE);
    EXPECT_FALSE(m.is_capture());
}

TEST(MoveTest, QueensideCastle) {
    Move m(SQ_E1, SQ_C1, MF_QUEEN_CASTLE);
    EXPECT_TRUE(m.is_castle());
    EXPECT_EQ(m.flags(), MF_QUEEN_CASTLE);
}

// ── Promotion ───────────────────────────────────────────────────────────────

TEST(MoveTest, QueenPromotion) {
    Move m(SQ_A7, SQ_A8, MF_QUEEN_PROMO);
    EXPECT_TRUE(m.is_promotion());
    EXPECT_FALSE(m.is_capture());
    EXPECT_EQ(m.promotion_piece_type(), QUEEN);
}

TEST(MoveTest, KnightPromotion) {
    Move m(SQ_A7, SQ_A8, MF_KNIGHT_PROMO);
    EXPECT_TRUE(m.is_promotion());
    EXPECT_EQ(m.promotion_piece_type(), KNIGHT);
}

TEST(MoveTest, BishopPromotion) {
    Move m(SQ_A7, SQ_A8, MF_BISHOP_PROMO);
    EXPECT_TRUE(m.is_promotion());
    EXPECT_EQ(m.promotion_piece_type(), BISHOP);
}

TEST(MoveTest, RookPromotion) {
    Move m(SQ_A7, SQ_A8, MF_ROOK_PROMO);
    EXPECT_TRUE(m.is_promotion());
    EXPECT_EQ(m.promotion_piece_type(), ROOK);
}

// ── Promotion capture ───────────────────────────────────────────────────────

TEST(MoveTest, QueenPromotionCapture) {
    Move m(SQ_A7, SQ_B8, MF_QUEEN_PROMO_CAP);
    EXPECT_TRUE(m.is_promotion());
    EXPECT_TRUE(m.is_capture());
    EXPECT_EQ(m.promotion_piece_type(), QUEEN);
}

TEST(MoveTest, KnightPromotionCapture) {
    Move m(SQ_A7, SQ_B8, MF_KNIGHT_PROMO_CAP);
    EXPECT_TRUE(m.is_promotion());
    EXPECT_TRUE(m.is_capture());
    EXPECT_EQ(m.promotion_piece_type(), KNIGHT);
}

// ── Null move ───────────────────────────────────────────────────────────────

TEST(MoveTest, NoneMove) {
    Move m = Move::none();
    EXPECT_TRUE(m.is_none());
    EXPECT_EQ(m.raw(), 0u);
}

// ── Equality ────────────────────────────────────────────────────────────────

TEST(MoveTest, Equality) {
    Move a(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    Move b(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    Move c(SQ_D2, SQ_D4, MF_DOUBLE_PAWN_PUSH);
    EXPECT_EQ(a, b);
    EXPECT_NE(a, c);
}

// ── Round trip: encode all 64 × 64 from/to pairs ────────────────────────────

TEST(MoveTest, RoundTripAllSquares) {
    for (int from = 0; from < 64; ++from) {
        for (int to = 0; to < 64; ++to) {
            Move m(static_cast<Square>(from), static_cast<Square>(to));
            EXPECT_EQ(static_cast<int>(m.from()), from);
            EXPECT_EQ(static_cast<int>(m.to()), to);
        }
    }
}

// ── Round trip: all flag values ─────────────────────────────────────────────

TEST(MoveTest, RoundTripAllFlags) {
    constexpr MoveFlag all_flags[] = {
        MF_QUIET, MF_DOUBLE_PAWN_PUSH, MF_KING_CASTLE, MF_QUEEN_CASTLE,
        MF_CAPTURE, MF_EP_CAPTURE,
        MF_KNIGHT_PROMO, MF_BISHOP_PROMO, MF_ROOK_PROMO, MF_QUEEN_PROMO,
        MF_KNIGHT_PROMO_CAP, MF_BISHOP_PROMO_CAP, MF_ROOK_PROMO_CAP, MF_QUEEN_PROMO_CAP
    };

    for (auto flag : all_flags) {
        Move m(SQ_E2, SQ_E4, flag);
        EXPECT_EQ(m.from(), SQ_E2);
        EXPECT_EQ(m.to(), SQ_E4);
        EXPECT_EQ(m.flags(), flag);
    }
}
