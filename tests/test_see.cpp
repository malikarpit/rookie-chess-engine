#include <gtest/gtest.h>
#include "search/see.hpp"
#include "board/position.hpp"

using namespace chess;

class SEETest : public ::testing::Test {};

TEST_F(SEETest, UndefendedPawnCaptureByQueen) {
    // White Queen on d1, Black pawn on d4 undefended
    Position pos;
    pos.set_fen("4k3/8/8/8/3p4/8/8/3QKB2 w - - 0 1");
    Move m(SQ_D1, SQ_D4, MF_CAPTURE); // Qxd4
    EXPECT_EQ(see(pos, m), PAWN_VALUE);
    EXPECT_TRUE(see_ge(pos, m, 0));
    EXPECT_TRUE(see_ge(pos, m, PAWN_VALUE));
}

TEST_F(SEETest, PawnDefendedPawnCaptureByQueenIsLosing) {
    // White Queen on d1, Black pawn on d4 defended by Black pawn on c5
    Position pos;
    pos.set_fen("4k3/8/8/2p5/3p4/8/8/3QKB2 w - - 0 1");
    Move m(SQ_D1, SQ_D4, MF_CAPTURE); // Qxd4
    // White takes pawn (+100), Black takes queen (+900) -> net -800
    EXPECT_EQ(see(pos, m), PAWN_VALUE - QUEEN_VALUE);
    EXPECT_FALSE(see_ge(pos, m, 0));
}

TEST_F(SEETest, PawnDefendedPieceCaptureByQueenIsLosing) {
    // White Queen on g4, Black bishop on g5 defended by pawn on h6
    Position pos;
    pos.set_fen("4k3/8/7p/6b1/6Q1/8/8/4K3 w - - 0 1");
    Move m(SQ_G4, SQ_G5, MF_CAPTURE); // Qxg5
    // White takes bishop (+330), Black takes queen (+900) -> net -570
    EXPECT_EQ(see(pos, m), BISHOP_VALUE - QUEEN_VALUE);
    EXPECT_FALSE(see_ge(pos, m, 0));
}

TEST_F(SEETest, EqualTradeBishopForKnight) {
    // White bishop on c4 captures Black knight on d5, defended by Black pawn on e6
    Position pos;
    pos.set_fen("4k3/8/4p3/3n4/2B5/8/8/4K3 w - - 0 1");
    Move m(SQ_C4, SQ_D5, MF_CAPTURE); // Bxd5
    // White takes knight (320), Black takes bishop (330) -> net -10
    EXPECT_EQ(see(pos, m), KNIGHT_VALUE - BISHOP_VALUE);
    EXPECT_FALSE(see_ge(pos, m, 0));
    EXPECT_TRUE(see_ge(pos, m, -50));
}

TEST_F(SEETest, WinningExchangeWithRecapture) {
    // White Rook on d1, White Bishop on c4 both attack d5 (held by Black Knight on d5, defended by Black Bishop on e6)
    // White plays Rxd5, Black plays Bxd5, White plays Bxd5
    Position pos;
    pos.set_fen("4k3/8/4b3/3n4/2B5/8/8/3RKB2 w - - 0 1");
    Move m(SQ_D1, SQ_D5, MF_CAPTURE); // Rxd5
    // White loses R (500), gains N (320) + B (330) = 650 -> net +150
    EXPECT_EQ(see(pos, m), (KNIGHT_VALUE + BISHOP_VALUE) - ROOK_VALUE);
    EXPECT_TRUE(see_ge(pos, m, 0));
    EXPECT_TRUE(see_ge(pos, m, 100));
}

TEST_F(SEETest, XRayBatteryThroughRook) {
    // White Queen on d1, White Rook on d2 both attack d7 (held by Black Rook on d7, defended by Black Rook on d8)
    Position pos;
    pos.set_fen("3r2k1/3r4/8/8/8/8/3R4/3QKB2 w - - 0 1");
    Move m(SQ_D2, SQ_D7, MF_CAPTURE); // Rxd7
    // White takes R (500), Black takes R (500), White takes R with Queen (500) -> net +500
    EXPECT_EQ(see(pos, m), ROOK_VALUE);
    EXPECT_TRUE(see_ge(pos, m, ROOK_VALUE));
}

TEST_F(SEETest, QuietMoveIntoPawnAttackIsLosing) {
    // White Queen on e1 moves to e5, where Black has pawn on d6
    Position pos;
    pos.set_fen("4k3/8/3p4/8/8/8/8/4QK2 w - - 0 1");
    Move m(SQ_E1, SQ_E5, MF_QUIET); // Qe5
    // White gets 0, Black takes Queen with pawn -> net -900
    EXPECT_EQ(see(pos, m), -QUEEN_VALUE);
    EXPECT_FALSE(see_ge(pos, m, 0));
}

TEST_F(SEETest, EnPassantCapture) {
    // White pawn on e5, Black pawn on d5 (just played d7-d5)
    Position pos;
    pos.set_fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
    Move m(SQ_E5, SQ_D6, MF_EP_CAPTURE);
    EXPECT_EQ(see(pos, m), PAWN_VALUE);
    EXPECT_TRUE(see_ge(pos, m, 0));
}

TEST_F(SEETest, UndefendedPromotion) {
    // White pawn on e7, promotes to queen on e8 uncontested
    Position pos;
    pos.set_fen("8/4P3/8/8/8/8/8/4K2k w - - 0 1");
    Move m(SQ_E7, SQ_E8, MF_QUEEN_PROMO);
    // Gain = QUEEN_VALUE - PAWN_VALUE = 900 - 100 = 800
    EXPECT_EQ(see(pos, m), QUEEN_VALUE - PAWN_VALUE);
    EXPECT_TRUE(see_ge(pos, m, 0));
}

TEST_F(SEETest, DefendedPromotionIsLosing) {
    // White pawn on e7 promotes to queen on e8, where Black king on d8 or rook on e1 defends
    // White pawn on e7, Black rook on a8 defends e8
    Position pos;
    pos.set_fen("r7/4P3/8/8/8/8/8/4K2k w - - 0 1");
    Move m(SQ_E7, SQ_E8, MF_QUEEN_PROMO);
    // White gains queen (800 net over pawn), then Black rook captures queen (-900) -> net -100
    EXPECT_EQ(see(pos, m), QUEEN_VALUE - PAWN_VALUE - QUEEN_VALUE); // -100
    EXPECT_FALSE(see_ge(pos, m, 0));
}

TEST_F(SEETest, PinnedPawnCannotRecaptureAwayFromRay) {
    // White King on g1, White pawn on g2, White pawn on h3.
    // Black Queen on g5 pins g2 pawn to g1.
    // Black Rook on a8 captures on h3 (a8-h3).
    // In un-pinned evaluation, White would think g2xh3 wins a Rook for a Pawn (+400).
    // But g2 is absolutely pinned along the g-file, so g2xh3 is illegal!
    // Black should win the h3 pawn cleanly with SEE = +100 (PAWN_VALUE).
    Position pos;
    pos.set_fen("r6k/8/8/6q1/8/7P/6P1/6K1 b - - 0 1");
    Move m(SQ_A8, SQ_H3, MF_CAPTURE);
    EXPECT_EQ(see(pos, m), PAWN_VALUE);
    EXPECT_TRUE(see_ge(pos, m, 0));
}


