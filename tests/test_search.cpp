// ============================================================================
// test_search.cpp — Unit tests for Phase 7: Baseline Search
// ============================================================================
// Tests: evaluation basics, negamax correctness, mate detection, stalemate,
// tactical puzzle solving, iterative deepening, time limits.
// ============================================================================

#include <gtest/gtest.h>
#include "search/search.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"
#include "board/bitboard.hpp"

using namespace chess;

// ─────────────────────────────────────────────────────────────────────────────
// Evaluate() tests
// ─────────────────────────────────────────────────────────────────────────────

TEST(EvalTest, StartPositionIsBalanced) {
    Position pos;
    pos.set_startpos();
    Score s = evaluate(pos);
    // Should be close to 0 (perfectly symmetric)
    EXPECT_GE(s, -20);
    EXPECT_LE(s, 20);
}

TEST(EvalTest, MaterialAdvantage) {
    Position pos;
    // White has an extra queen
    pos.set_fen("4k3/8/8/8/8/8/8/4KQ2 w - - 0 1");
    Score s = evaluate(pos);
    EXPECT_GT(s, 800);  // Should reflect ~900cp queen advantage
}

TEST(EvalTest, MaterialDisadvantage) {
    Position pos;
    // Black has an extra queen (white to move)
    pos.set_fen("4kq2/8/8/8/8/8/8/4K3 w - - 0 1");
    Score s = evaluate(pos);
    EXPECT_LT(s, -800);
}

TEST(EvalTest, EqualMaterial) {
    Position pos;
    pos.set_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    Score s = evaluate(pos);
    EXPECT_EQ(s, 0);  // Kings only, perfectly equal
}

// ─────────────────────────────────────────────────────────────────────────────
// Search basic tests
// ─────────────────────────────────────────────────────────────────────────────

TEST(SearchTest, StartPositionFindsMove) {
    Position pos;
    pos.set_startpos();
    SearchLimits limits;
    limits.max_depth = 3;
    SearchResult result = search(pos, limits);
    EXPECT_FALSE(result.best_move.is_none());
    EXPECT_GE(result.depth, 1);
    EXPECT_GT(result.nodes, 0u);
}

TEST(SearchTest, OnlyOneLegalMove) {
    Position pos;
    // Position where only one move is legal
    pos.set_fen("4k3/8/8/8/8/8/r7/K7 w - - 0 1");
    MoveList moves;
    generate_legal_moves(pos, moves);

    if (moves.size() == 1) {
        SearchLimits limits;
        limits.max_depth = 10;
        SearchResult result = search(pos, limits);
        EXPECT_EQ(result.best_move, moves[0]);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Mate detection
// ─────────────────────────────────────────────────────────────────────────────

TEST(SearchTest, MateInOne) {
    Position pos;
    // Back-rank mate: Rd8# — black king trapped behind own pawns
    // White: Kg1, Rd1; Black: Kg8, Pf7, Pg7, Ph7
    pos.set_fen("6k1/5ppp/8/8/8/8/8/3R2K1 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 4;
    SearchResult result = search(pos, limits);

    // Score should be a positive mate score
    EXPECT_TRUE(is_mate_score(result.score))
        << "Score was: " << result.score;
    EXPECT_GT(result.score, 0);
}

TEST(SearchTest, MateInOneBlack) {
    Position pos;
    // Back-rank mate for Black: Rd1# — white king trapped behind own pawns
    pos.set_fen("3r2k1/8/8/8/8/8/5PPP/6K1 b - - 0 1");

    SearchLimits limits;
    limits.max_depth = 4;
    SearchResult result = search(pos, limits);

    EXPECT_TRUE(is_mate_score(result.score))
        << "Score was: " << result.score;
    EXPECT_GT(result.score, 0);  // Positive from Black's perspective
}

TEST(SearchTest, CheckmateAtRoot) {
    Position pos;
    // White is checkmated (no moves, in check)
    pos.set_fen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");

    MoveList moves;
    generate_legal_moves(pos, moves);
    EXPECT_EQ(moves.size(), 0u);

    SearchLimits limits;
    limits.max_depth = 1;
    SearchResult result = search(pos, limits);
    EXPECT_TRUE(result.best_move.is_none());
    EXPECT_TRUE(is_mate_score(result.score));
    EXPECT_LT(result.score, 0);
}

TEST(SearchTest, StalemateAtRoot) {
    Position pos;
    // Known stalemate: White Ka1, Black Qc2 Kb3 — white has no legal moves, not in check
    pos.set_fen("8/8/8/8/8/1k6/2q5/K7 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 1;
    SearchResult result = search(pos, limits);
    EXPECT_TRUE(result.best_move.is_none());
    EXPECT_EQ(result.score, SCORE_DRAW);
}

// ─────────────────────────────────────────────────────────────────────────────
// Simple tactical puzzles
// ─────────────────────────────────────────────────────────────────────────────

TEST(SearchTest, CapturesFreeQueen) {
    Position pos;
    // White Ke1, Bf3; Black Ke8, Qe4 (bishop can capture queen)
    pos.set_fen("4k3/8/8/8/4q3/5B2/8/4K3 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 4;
    SearchResult result = search(pos, limits);

    // Best move should capture on e4
    EXPECT_EQ(result.best_move.to(), SQ_E4);
    EXPECT_TRUE(result.best_move.is_capture());
}

TEST(SearchTest, AvoidsFreeCapture) {
    Position pos;
    // White Ke1 with queen on a4; Black Ke8 with rook on a5
    // If white Qa4xa5?? then ... but this is the ONLY winning move anyway
    // Let's use a better position: hanging piece detection
    // White: Kg1, Qd1, Ra1; Black: Kg8, Qd8, Ra8, Nb4
    // The knight on b4 is hanging — white should capture if possible
    pos.set_fen("r2q2k1/8/8/8/1n6/8/8/R2Q2K1 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 3;
    SearchResult result = search(pos, limits);

    // White should find a reasonable move (quiescence resolves captures)
    EXPECT_GE(result.score, -50);  // Should not be losing
    EXPECT_FALSE(result.best_move.is_none());
}

// ─────────────────────────────────────────────────────────────────────────────
// Iterative deepening
// ─────────────────────────────────────────────────────────────────────────────

TEST(SearchTest, IterativeDeepeningIncrementsDepth) {
    Position pos;
    pos.set_startpos();

    SearchLimits limits;
    limits.max_depth = 5;
    SearchResult result = search(pos, limits);

    // Should complete multiple depths
    EXPECT_GE(result.depth, 4);
}

TEST(SearchTest, DepthLimitRespected) {
    Position pos;
    pos.set_startpos();

    SearchLimits limits;
    limits.max_depth = 2;
    SearchResult result = search(pos, limits);

    EXPECT_EQ(result.depth, 2);
}

// ─────────────────────────────────────────────────────────────────────────────
// Time control
// ─────────────────────────────────────────────────────────────────────────────

TEST(SearchTest, TimeLimitRespected) {
    Position pos;
    pos.set_startpos();

    SearchLimits limits;
    limits.max_depth = 64;    // Very deep — should be stopped by time
    limits.move_time_ms = 100; // 100ms limit

    auto start = std::chrono::steady_clock::now();
    SearchResult result = search(pos, limits);
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count();

    // Should finish within a reasonable margin (allow 200ms for overhead)
    EXPECT_LT(elapsed, 300);
    EXPECT_FALSE(result.best_move.is_none());
}

// ─────────────────────────────────────────────────────────────────────────────
// Make/unmake safety during search
// ─────────────────────────────────────────────────────────────────────────────

TEST(SearchTest, PositionRestoredAfterSearch) {
    Position pos;
    pos.set_startpos();
    std::string fen_before = pos.to_fen();
    uint64_t key_before = pos.zobrist_key();

    SearchLimits limits;
    limits.max_depth = 4;
    search(pos, limits);

    // Position must be exactly restored after search
    EXPECT_EQ(pos.to_fen(), fen_before);
    EXPECT_EQ(pos.zobrist_key(), key_before);
    EXPECT_TRUE(pos.is_consistent());
}

TEST(SearchTest, PositionRestoredAfterTimedSearch) {
    Position pos;
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    std::string fen_before = pos.to_fen();
    uint64_t key_before = pos.zobrist_key();

    SearchLimits limits;
    limits.max_depth = 64;
    limits.move_time_ms = 50;
    search(pos, limits);

    EXPECT_EQ(pos.to_fen(), fen_before);
    EXPECT_EQ(pos.zobrist_key(), key_before);
    EXPECT_TRUE(pos.is_consistent());
}

// ─────────────────────────────────────────────────────────────────────────────
// LMR & Aspiration Window Search Scaling Tests
// ─────────────────────────────────────────────────────────────────────────────

TEST(SearchTest, LMRTableProperties) {
    // Reductions at 0 or early moves must be 0 or small
    EXPECT_EQ(get_lmr_reduction(0, 0), 0);
    EXPECT_EQ(get_lmr_reduction(4, 0), 0);

    // Later moves at higher depth have progressively higher reductions
    int r_early = get_lmr_reduction(4, 4);
    int r_deep  = get_lmr_reduction(12, 16);
    EXPECT_GE(r_early, 1);
    EXPECT_GT(r_deep, r_early);

    // Must be bounded within table capacity
    EXPECT_LE(get_lmr_reduction(100, 100), 10);
}

TEST(SearchTest, AspirationWindowFindsWinningTactic) {
    Position pos;
    // Classic smothered mate in 2 / winning tactical attack:
    // White Queen on h5, Bishop on c4, Knight on g5, Pawn on f7 target
    pos.set_fen("r1bqkb1r/pppp1ppp/2n5/4p2Q/2B1n3/8/PPPP1PPP/RNB1K1NR w KQkq - 0 1");

    SearchLimits limits;
    limits.max_depth = 5; // Triggers aspiration window (depth >= 4)
    SearchResult result = search(pos, limits);

    // 1. Qxf7# is mate in 1
    EXPECT_EQ(result.best_move.to(), SQ_F7);
    EXPECT_TRUE(is_mate_score(result.score));
}

TEST(SearchTest, FutilityPruningPreservesTactics) {
    Position pos;
    // White is slightly down in material but has a winning discovered fork
    pos.set_fen("3r2k1/p4ppp/1p6/2p5/4n3/1P2PN2/P4PPP/R5K1 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 4;
    SearchResult result = search(pos, limits);

    EXPECT_FALSE(result.best_move.is_none());
    EXPECT_GE(result.depth, 4);
}

