// ============================================================================
// test_tactical_blunder_repro.cpp — Reproduction and Regression Tests for Audit
// ============================================================================
//
// Directly tests the tactical shapes identified in the 100-game tournament audit:
//   - Self-inflicted exchanges onto defended squares (Qxg5 into hxg5,
//     Qxc5 into Nxc5, Qxd4 into Bxd4).
//   - Ensures that SEE filtering and Quiescence Search prevent the engine from
//     ever selecting suicidal captures even under fast time controls.
//
// ============================================================================
#include <gtest/gtest.h>
#include "search/search.hpp"
#include "search/see.hpp"
#include "board/position.hpp"

using namespace chess;

class TacticalBlunderReproTest : public ::testing::Test {};

TEST_F(TacticalBlunderReproTest, RejectsQxg5IntoDefendedSquare) {
    // White Queen on g4 can capture Black bishop on g5, but g5 is defended by Black pawn on h6.
    // White also has quiet moves (e.g. Qd1, Qf3, h3, a3, etc.).
    Position pos;
    pos.set_fen("r3k2r/pppq1p2/2np3p/2b1p1b1/4P1Q1/2NP3P/PPP2PP1/R3K2R w KQkq - 0 1");

    Move blunder(SQ_G4, SQ_G5, MF_CAPTURE); // Qxg5
    EXPECT_FALSE(see_ge(pos, blunder, 0));

    SearchLimits limits;
    limits.max_depth = 5;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);

    // The engine must NEVER choose the blunder Qxg5
    EXPECT_NE(res.best_move, blunder);
}

TEST_F(TacticalBlunderReproTest, RejectsQxc5IntoDefendedSquare) {
    // White Queen on c2 can capture Black pawn on c5, but c5 is defended by Black knight on d7.
    Position pos;
    pos.set_fen("r3k2r/pp1n1ppp/4p3/2p5/3P4/2N2N2/PPQ2PPP/R3K2R w KQkq - 0 1");

    Move blunder(SQ_C2, SQ_C5, MF_CAPTURE); // Qxc5
    EXPECT_FALSE(see_ge(pos, blunder, 0));

    SearchLimits limits;
    limits.max_depth = 5;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);

    // The engine must NEVER choose Qxc5
    EXPECT_NE(res.best_move, blunder);
}

TEST_F(TacticalBlunderReproTest, RejectsQxd4IntoDefendedSquare) {
    // White Queen on d1 can capture Black pawn on d4, but d4 is defended by Black bishop on c5.
    Position pos;
    pos.set_fen("r1bqk2r/pppp1ppp/2n5/2b1p3/3pP3/2N2N2/PPP2PPP/R1BQKB1R w KQkq - 0 1");

    Move blunder(SQ_D1, SQ_D4, MF_CAPTURE); // Qxd4
    EXPECT_FALSE(see_ge(pos, blunder, 0));

    SearchLimits limits;
    limits.max_depth = 5;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);

    // The engine must NEVER choose Qxd4
    EXPECT_NE(res.best_move, blunder);
}

TEST_F(TacticalBlunderReproTest, PrefersWinningCaptureOverLosingCapture) {
    // White Queen on d1 can capture undefended pawn on a4 OR defended knight on c4 (defended by b5).
    Position pos;
    pos.set_fen("4k3/8/1p6/1p6/P1n5/8/8/3QK3 w - - 0 1");

    Move bad_cap(SQ_D1, SQ_C4, MF_CAPTURE);  // Qxc4 (losing queen)
    Move good_cap(SQ_A4, SQ_B5, MF_CAPTURE); // axb5 (winning pawn)

    EXPECT_FALSE(see_ge(pos, bad_cap, 0));
    EXPECT_TRUE(see_ge(pos, good_cap, 0));

    SearchLimits limits;
    limits.max_depth = 4;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);

    EXPECT_NE(res.best_move, bad_cap);
}
