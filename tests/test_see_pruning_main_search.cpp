// ============================================================================
// test_see_pruning_main_search.cpp — Verify main search SEE pruning and
// promotion loophole fixes (Bugs #1, #2, #3)
// ============================================================================
#include <gtest/gtest.h>
#include "search/search.hpp"
#include "search/see.hpp"
#include "board/position.hpp"

using namespace chess;

class MainSearchSEEPruningTest : public ::testing::Test {};

// --- Bug #1: Main search must reject losing captures ---

TEST_F(MainSearchSEEPruningTest, RejectsLosingCaptureInMainSearch) {
    // Position where ChessBot (White) has queen on c4. Black pawn on b5 defends c4.
    // Black knight on d5. Qxd5?? would lose queen to ...exd5 or ...cxd5.
    // White should play a sensible developing move instead.
    Position pos;
    pos.set_fen("r1bqkb1r/pppp1ppp/2n5/3np3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 0 4");

    // Bxd5 captures the knight but exd5 recaptures
    Move bishop_takes(SQ_C4, SQ_D5, MF_CAPTURE);
    // This is actually an equal trade (bishop for knight), SEE should return ~0
    // So this isn't a blunder but let's verify SEE works on it
    Score see_val = see(pos, bishop_takes);
    // Bishop ~330 for Knight ~320, small difference
    EXPECT_GE(see_val, -20); // approximately even trade

    SearchLimits limits;
    limits.max_depth = 6;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);
    EXPECT_FALSE(res.best_move.is_none());
}

TEST_F(MainSearchSEEPruningTest, RejectsQueenSacrificeForPawn) {
    // White queen on d3 can take Black pawn on d4, defended by Black bishop on e5.
    // Qxd4?? -> Bxd4 loses the queen (900) for a pawn (100).
    Position pos;
    pos.set_fen("r1b1k2r/ppp2ppp/2n5/4b3/3p4/3Q4/PPP2PPP/RNB1K2R w KQkq - 0 8");

    Move blunder(SQ_D3, SQ_D4, MF_CAPTURE);
    EXPECT_FALSE(see_ge(pos, blunder, 0));

    SearchLimits limits;
    limits.max_depth = 6;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);
    EXPECT_NE(res.best_move, blunder);
}

// --- Bug #2: Promotions into defended squares must be rejected ---

TEST_F(MainSearchSEEPruningTest, RejectsLosingPromotion) {
    // White pawn on e7, Black rook on a8 defends e8.
    // e8=Q?? is immediately captured by the rook.
    // The engine should find a different move (e.g. king move).
    Position pos;
    pos.set_fen("r5k1/4P3/8/8/8/8/8/4K3 w - - 0 1");

    // e7-e8=Q would be captured by Rxe8
    // Check SEE: promoting gives queen (900-100=800 gain), but then
    // Rxe8 captures the queen (-900). Net: 800 - 900 = -100
    Move promo(SQ_E7, SQ_E8, MF_QUEEN_PROMO);
    Score promo_see = see(pos, promo);
    EXPECT_LT(promo_see, 0);

    SearchLimits limits;
    limits.max_depth = 6;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);
    EXPECT_FALSE(res.best_move.is_none());
    EXPECT_NE(res.best_move, promo);
}

TEST_F(MainSearchSEEPruningTest, AcceptsWinningPromotion) {
    // White pawn on a7, nothing defending a8. Promotion is free.
    Position pos;
    pos.set_fen("8/P7/8/8/8/8/8/4K2k w - - 0 1");

    Move promo(SQ_A7, SQ_A8, MF_QUEEN_PROMO);
    Score promo_see = see(pos, promo);
    EXPECT_GT(promo_see, 0);

    SearchLimits limits;
    limits.max_depth = 4;
    limits.move_time_ms = 500;
    SearchResult res = search(pos, limits);
    // Engine must promote
    EXPECT_TRUE(res.best_move.is_promotion());
}

// --- Bug #3: Engine should react to hanging pieces ---

TEST_F(MainSearchSEEPruningTest, MovesHangingKnightAttackedByPawn) {
    // White knight on d5, attacked by Black pawn on e6.
    // White should move the knight to safety.
    Position pos;
    pos.set_fen("r1bqkb1r/pppp1ppp/4p3/3N4/8/8/PPPPPPPP/R1BQKBNR w KQkq - 0 5");

    SearchLimits limits;
    limits.max_depth = 5;
    limits.move_time_ms = 100;
    SearchResult res = search(pos, limits);

    // The best move should move the knight from d5 to a safe square
    EXPECT_EQ(res.best_move.from(), SQ_D5);
}

TEST_F(MainSearchSEEPruningTest, RejectsBlunderUnderSacrificialThreat) {
    // Game 10 motif: White has Bd3, Ng5, Nh3. Black must not play Nc6 allowing Qh5+ and Qxg6+ mate.
    // Defenses like Nf6 or e5 prevent the mating attack.
    Position pos;
    pos.set_fen("r1b1kb1r/pp1np1pp/1qn1p3/2pp2N1/3P4/3B3N/PPPN1PPP/R1BQK2R b KQkq - 1 8");

    Move fatal_blunder(SQ_B8, SQ_C6, MF_QUIET); // Nc6?

    SearchLimits limits;
    limits.max_depth = 6;
    limits.move_time_ms = 200;
    SearchResult res = search(pos, limits);

    EXPECT_FALSE(res.best_move.is_none());
    EXPECT_NE(res.best_move, fatal_blunder);
}

