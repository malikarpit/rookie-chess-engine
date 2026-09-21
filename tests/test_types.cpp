// ============================================================================
// test_types.cpp — Unit tests for types.hpp
// ============================================================================
// Phase 1 exit criteria: color inversion, square conversion, piece
// classification, castling rights bitwise ops, material/phase values.
// ============================================================================

#include <gtest/gtest.h>
#include "board/types.hpp"

using namespace chess;

// ── Color ───────────────────────────────────────────────────────────────────

TEST(ColorTest, Values) {
    EXPECT_EQ(static_cast<int>(WHITE), 0);
    EXPECT_EQ(static_cast<int>(BLACK), 1);
}

TEST(ColorTest, Inversion) {
    EXPECT_EQ(~WHITE, BLACK);
    EXPECT_EQ(~BLACK, WHITE);
}

// ── PieceType ───────────────────────────────────────────────────────────────

TEST(PieceTypeTest, Values) {
    EXPECT_EQ(static_cast<int>(PAWN),   0);
    EXPECT_EQ(static_cast<int>(KNIGHT), 1);
    EXPECT_EQ(static_cast<int>(BISHOP), 2);
    EXPECT_EQ(static_cast<int>(ROOK),   3);
    EXPECT_EQ(static_cast<int>(QUEEN),  4);
    EXPECT_EQ(static_cast<int>(KING),   5);
    EXPECT_EQ(static_cast<int>(PIECE_TYPE_COUNT), 6);
}

// ── Piece ───────────────────────────────────────────────────────────────────

TEST(PieceTest, MakePiece) {
    EXPECT_EQ(make_piece(WHITE, PAWN),   W_PAWN);
    EXPECT_EQ(make_piece(WHITE, KING),   W_KING);
    EXPECT_EQ(make_piece(BLACK, PAWN),   B_PAWN);
    EXPECT_EQ(make_piece(BLACK, QUEEN),  B_QUEEN);
    EXPECT_EQ(make_piece(BLACK, KING),   B_KING);
}

TEST(PieceTest, PieceColor) {
    EXPECT_EQ(piece_color(W_PAWN),   WHITE);
    EXPECT_EQ(piece_color(W_KING),   WHITE);
    EXPECT_EQ(piece_color(B_PAWN),   BLACK);
    EXPECT_EQ(piece_color(B_QUEEN),  BLACK);
    EXPECT_EQ(piece_color(B_KING),   BLACK);
}

TEST(PieceTest, PieceType) {
    EXPECT_EQ(piece_type(W_PAWN),   PAWN);
    EXPECT_EQ(piece_type(W_KNIGHT), KNIGHT);
    EXPECT_EQ(piece_type(W_BISHOP), BISHOP);
    EXPECT_EQ(piece_type(W_ROOK),   ROOK);
    EXPECT_EQ(piece_type(W_QUEEN),  QUEEN);
    EXPECT_EQ(piece_type(W_KING),   KING);
    EXPECT_EQ(piece_type(B_PAWN),   PAWN);
    EXPECT_EQ(piece_type(B_KING),   KING);
}

TEST(PieceTest, RoundTrip) {
    for (int c = 0; c < 2; ++c) {
        for (int pt = 0; pt < 6; ++pt) {
            Piece p = make_piece(static_cast<Color>(c), static_cast<PieceType>(pt));
            EXPECT_EQ(piece_color(p), static_cast<Color>(c));
            EXPECT_EQ(piece_type(p), static_cast<PieceType>(pt));
        }
    }
}

// ── Square ──────────────────────────────────────────────────────────────────

TEST(SquareTest, CornerValues) {
    EXPECT_EQ(static_cast<int>(SQ_A1), 0);
    EXPECT_EQ(static_cast<int>(SQ_H1), 7);
    EXPECT_EQ(static_cast<int>(SQ_A8), 56);
    EXPECT_EQ(static_cast<int>(SQ_H8), 63);
}

TEST(SquareTest, FileOf) {
    EXPECT_EQ(file_of(SQ_A1), 0);
    EXPECT_EQ(file_of(SQ_H1), 7);
    EXPECT_EQ(file_of(SQ_E4), 4);
    EXPECT_EQ(file_of(SQ_A8), 0);
    EXPECT_EQ(file_of(SQ_H8), 7);
}

TEST(SquareTest, RankOf) {
    EXPECT_EQ(rank_of(SQ_A1), 0);
    EXPECT_EQ(rank_of(SQ_A2), 1);
    EXPECT_EQ(rank_of(SQ_E4), 3);
    EXPECT_EQ(rank_of(SQ_H8), 7);
}

TEST(SquareTest, MakeSquare) {
    EXPECT_EQ(make_square(0, 0), SQ_A1);
    EXPECT_EQ(make_square(7, 0), SQ_H1);
    EXPECT_EQ(make_square(0, 7), SQ_A8);
    EXPECT_EQ(make_square(7, 7), SQ_H8);
    EXPECT_EQ(make_square(4, 3), SQ_E4);
}

TEST(SquareTest, FileRankRoundTrip) {
    for (int sq = 0; sq < 64; ++sq) {
        Square s = static_cast<Square>(sq);
        EXPECT_EQ(make_square(file_of(s), rank_of(s)), s);
    }
}

TEST(SquareTest, FlipSquare) {
    // Vertical mirror: a1 ↔ a8
    EXPECT_EQ(flip_square(SQ_A1), SQ_A8);
    EXPECT_EQ(flip_square(SQ_A8), SQ_A1);
    EXPECT_EQ(flip_square(SQ_E2), SQ_E7);
    EXPECT_EQ(flip_square(SQ_E7), SQ_E2);
    // Double flip is identity
    for (int sq = 0; sq < 64; ++sq) {
        Square s = static_cast<Square>(sq);
        EXPECT_EQ(flip_square(flip_square(s)), s);
    }
}

TEST(SquareTest, MirrorSquare) {
    // Horizontal mirror: a1 ↔ h1
    EXPECT_EQ(mirror_square(SQ_A1), SQ_H1);
    EXPECT_EQ(mirror_square(SQ_H1), SQ_A1);
    EXPECT_EQ(mirror_square(SQ_D4), SQ_E4);
    // Double mirror is identity
    for (int sq = 0; sq < 64; ++sq) {
        Square s = static_cast<Square>(sq);
        EXPECT_EQ(mirror_square(mirror_square(s)), s);
    }
}

TEST(SquareTest, RelativeRank) {
    EXPECT_EQ(relative_rank(WHITE, SQ_A1), 0);
    EXPECT_EQ(relative_rank(WHITE, SQ_A8), 7);
    EXPECT_EQ(relative_rank(BLACK, SQ_A1), 7);
    EXPECT_EQ(relative_rank(BLACK, SQ_A8), 0);
    EXPECT_EQ(relative_rank(WHITE, SQ_E4), 3);
    EXPECT_EQ(relative_rank(BLACK, SQ_E4), 4);
}

TEST(SquareTest, IsValidSquare) {
    EXPECT_TRUE(is_valid_square(0));
    EXPECT_TRUE(is_valid_square(63));
    EXPECT_FALSE(is_valid_square(-1));
    EXPECT_FALSE(is_valid_square(64));
}

TEST(SquareTest, Arithmetic) {
    EXPECT_EQ(SQ_A1 + 8, SQ_A2);    // north
    EXPECT_EQ(SQ_A2 - 8, SQ_A1);    // south
    EXPECT_EQ(SQ_A1 + 1, SQ_B1);    // east
}

// ── Directions ──────────────────────────────────────────────────────────────

TEST(DirectionTest, Values) {
    EXPECT_EQ(NORTH,  8);
    EXPECT_EQ(SOUTH, -8);
    EXPECT_EQ(EAST,   1);
    EXPECT_EQ(WEST,  -1);
    EXPECT_EQ(NORTH_EAST, 9);
    EXPECT_EQ(NORTH_WEST, 7);
    EXPECT_EQ(SOUTH_EAST, -7);
    EXPECT_EQ(SOUTH_WEST, -9);
}

TEST(DirectionTest, PawnPush) {
    EXPECT_EQ(pawn_push(WHITE),  8);
    EXPECT_EQ(pawn_push(BLACK), -8);
}

// ── Castling Rights ─────────────────────────────────────────────────────────

TEST(CastlingTest, Flags) {
    EXPECT_EQ(static_cast<int>(WHITE_OO),    1);
    EXPECT_EQ(static_cast<int>(WHITE_OOO),   2);
    EXPECT_EQ(static_cast<int>(BLACK_OO),    4);
    EXPECT_EQ(static_cast<int>(BLACK_OOO),   8);
    EXPECT_EQ(static_cast<int>(ANY_CASTLING), 15);
}

TEST(CastlingTest, BitwiseOps) {
    CastlingRights cr = WHITE_OO | BLACK_OOO;
    EXPECT_EQ(static_cast<int>(cr), 1 | 8);
    EXPECT_EQ(cr & WHITE_OO, WHITE_OO);
    EXPECT_EQ(static_cast<int>(cr & BLACK_OO), 0);

    cr &= ~WHITE_OO;
    EXPECT_EQ(cr, BLACK_OOO);
}

// ── Score ───────────────────────────────────────────────────────────────────

TEST(ScoreTest, MateScore) {
    EXPECT_TRUE(is_mate_score(mate_in(0)));
    EXPECT_TRUE(is_mate_score(mate_in(10)));
    EXPECT_TRUE(is_mate_score(-mate_in(5)));
    EXPECT_FALSE(is_mate_score(100));
    EXPECT_FALSE(is_mate_score(0));
    EXPECT_FALSE(is_mate_score(-500));
    EXPECT_FALSE(is_mate_score(SCORE_INFINITE));
    EXPECT_FALSE(is_mate_score(-SCORE_INFINITE));
    EXPECT_FALSE(is_mate_score(SCORE_NONE));
}

TEST(ScoreTest, MateInOrdering) {
    // Closer mate scores higher
    EXPECT_GT(mate_in(0), mate_in(1));
    EXPECT_GT(mate_in(1), mate_in(5));
}

// ── Material values ─────────────────────────────────────────────────────────

TEST(MaterialTest, BaselineValues) {
    EXPECT_EQ(PAWN_VALUE,   100);
    EXPECT_EQ(KNIGHT_VALUE, 320);
    EXPECT_EQ(BISHOP_VALUE, 330);
    EXPECT_EQ(ROOK_VALUE,   500);
    EXPECT_EQ(QUEEN_VALUE,  900);
}

TEST(MaterialTest, PieceValueLookup) {
    EXPECT_EQ(piece_value(PAWN),   100);
    EXPECT_EQ(piece_value(KNIGHT), 320);
    EXPECT_EQ(piece_value(BISHOP), 330);
    EXPECT_EQ(piece_value(ROOK),   500);
    EXPECT_EQ(piece_value(QUEEN),  900);
    EXPECT_EQ(piece_value(KING),     0);
}

// ── Phase weights ───────────────────────────────────────────────────────────

TEST(PhaseTest, Weights) {
    EXPECT_EQ(phase_weight(PAWN),   0);
    EXPECT_EQ(phase_weight(KNIGHT), 1);
    EXPECT_EQ(phase_weight(BISHOP), 1);
    EXPECT_EQ(phase_weight(ROOK),   2);
    EXPECT_EQ(phase_weight(QUEEN),  4);
    EXPECT_EQ(phase_weight(KING),   0);
}

TEST(PhaseTest, TotalPhase) {
    // Starting position total: 2*(N+B+R+Q) per side = 2*(1+1+2+4) = 16 per side
    // Wait: each side has 2N, 2B, 2R, 1Q = 2*1 + 2*1 + 2*2 + 1*4 = 12
    // Both sides: 12 + 12 = 24 = PHASE_TOTAL
    EXPECT_EQ(PHASE_TOTAL, 24);
}
