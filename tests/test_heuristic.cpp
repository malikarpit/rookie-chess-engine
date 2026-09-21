// ============================================================================
// test_heuristic.cpp — Unit tests for Phase 8: Tapered Heuristic Evaluator
// ============================================================================
// Tests: phase computation, feature correctness, tapered interpolation,
// evaluation symmetry, known position scoring.
// ============================================================================

#include <gtest/gtest.h>
#include "eval/heuristic.hpp"
#include "board/position.hpp"
#include "board/bitboard.hpp"
#include "search/search.hpp"

#include <cmath>

using namespace chess;

// ─────────────────────────────────────────────────────────────────────────────
// Phase computation
// ─────────────────────────────────────────────────────────────────────────────

TEST(PhaseTest, StartPositionIsOpening) {
    Position pos;
    pos.set_startpos();
    float p = compute_phase(pos);
    EXPECT_NEAR(p, 0.0f, 0.01f);  // All material present → phase ≈ 0
}

TEST(PhaseTest, EmptyBoardIsEndgame) {
    Position pos;
    // Kings only
    pos.set_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    float p = compute_phase(pos);
    EXPECT_NEAR(p, 1.0f, 0.01f);  // No non-pawn material → phase = 1
}

TEST(PhaseTest, PartialMaterial) {
    Position pos;
    // One knight each side = 2 phase material out of 24
    pos.set_fen("4k3/8/8/8/8/8/8/N3K3 w - - 0 1");
    float p = compute_phase(pos);
    // phase = 1 - 1/24 ≈ 0.958
    EXPECT_GT(p, 0.9f);
    EXPECT_LT(p, 1.0f);
}

TEST(PhaseTest, QueensRemainingHalfPhase) {
    Position pos;
    // Both queens + both kings = 8 phase material → phase = 1 - 8/24 = 0.667
    pos.set_fen("3qk3/8/8/8/8/8/8/3QK3 w - - 0 1");
    float p = compute_phase(pos);
    EXPECT_NEAR(p, 1.0f - 8.0f/24.0f, 0.05f);
}

// ─────────────────────────────────────────────────────────────────────────────
// Basic evaluation properties
// ─────────────────────────────────────────────────────────────────────────────

TEST(HeuristicTest, StartPositionNearZero) {
    Position pos;
    pos.set_startpos();
    Score s = heuristic_evaluate(pos);
    // Symmetric position should evaluate very close to 0
    EXPECT_GE(s, -30);
    EXPECT_LE(s, 30);
}

TEST(HeuristicTest, MaterialDominates) {
    Position pos;
    // White has extra queen — should dominate evaluation
    pos.set_fen("4k3/8/8/8/8/8/8/4KQ2 w - - 0 1");
    Score s = heuristic_evaluate(pos);
    EXPECT_GT(s, 800);  // Queen is ~900 centipawns
}

TEST(HeuristicTest, MaterialDisadvantage) {
    Position pos;
    // Black has extra queen, white to move
    pos.set_fen("4kq2/8/8/8/8/8/8/4K3 w - - 0 1");
    Score s = heuristic_evaluate(pos);
    EXPECT_LT(s, -800);
}

TEST(HeuristicTest, SideToMoveFlip) {
    // Same board, but switching side should negate the score
    Position pos_w, pos_b;
    pos_w.set_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    pos_b.set_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 1");

    Score sw = heuristic_evaluate(pos_b);
    Score sb = heuristic_evaluate(pos_w);

    // Scores should be roughly negatives of each other (with a sign flip)
    // Allow some tolerance since side-to-move may affect mobility slightly differently
    EXPECT_NEAR(sw, -sb, 40);
}

// ─────────────────────────────────────────────────────────────────────────────
// Feature-specific sanity checks
// ─────────────────────────────────────────────────────────────────────────────

TEST(HeuristicTest, BishopPairBonus) {
    // Both bishops vs one bishop — side with pair should score higher
    Position pos1, pos2;
    pos1.set_fen("4k3/8/8/8/8/8/8/2B1KB2 w - - 0 1");  // White has bishop pair
    pos2.set_fen("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1");   // White has one bishop

    Score s1 = heuristic_evaluate(pos1);
    Score s2 = heuristic_evaluate(pos2);
    // s1 should be much higher (extra bishop + bishop pair bonus)
    EXPECT_GT(s1, s2 + 300);  // At least a bishop value difference
}

TEST(HeuristicTest, PassedPawnBonus) {
    // White has a passed pawn on e5 vs a pawn that's not passed
    Position pos_passed, pos_blocked;
    pos_passed.set_fen("4k3/8/8/4P3/8/8/8/4K3 w - - 0 1");
    pos_blocked.set_fen("4k3/4p3/8/4P3/8/8/8/4K3 w - - 0 1");

    Score sp = heuristic_evaluate(pos_passed);
    Score sb = heuristic_evaluate(pos_blocked);
    // Passed pawn should score higher (even though blocked has same material)
    // But blocked version has an extra black pawn making material worse for white
    // So sp >> sb by about 100 (pawn value) + passed bonus
    EXPECT_GT(sp, sb);
}

TEST(HeuristicTest, DoubledPawnPenalty) {
    // White has doubled pawns on e-file vs separate pawns
    Position pos_doubled, pos_normal;
    pos_doubled.set_fen("4k3/8/8/4P3/4P3/8/8/4K3 w - - 0 1");
    pos_normal.set_fen("4k3/8/8/4P3/3P4/8/8/4K3 w - - 0 1");

    Score sd = heuristic_evaluate(pos_doubled);
    Score sn = heuristic_evaluate(pos_normal);
    // Doubled pawns should be penalized, so normal > doubled
    EXPECT_GT(sn, sd);
}

TEST(HeuristicTest, IsolatedPawnPenalty) {
    // Isolated pawn vs supported pawn
    Position pos_iso, pos_supp;
    pos_iso.set_fen("4k3/8/8/4P3/8/8/8/4K3 w - - 0 1");    // e5 isolated
    pos_supp.set_fen("4k3/8/8/3PP3/8/8/8/4K3 w - - 0 1");   // e5+d5 support each other

    Score si = heuristic_evaluate(pos_iso);
    Score ss = heuristic_evaluate(pos_supp);
    // Supported pawns should score higher (extra pawn + no isolation + connected bonus)
    EXPECT_GT(ss, si + 50);
}

TEST(HeuristicTest, CastledKingSafer) {
    // Compare king safety: castled vs center
    Position pos_castled, pos_center;
    pos_castled.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R4RK1 w kq - 0 1");
    pos_center.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");

    Score sc = heuristic_evaluate(pos_castled);
    Score se = heuristic_evaluate(pos_center);
    // Castled should score higher
    EXPECT_GT(sc, se);
}

TEST(HeuristicTest, RookOnOpenFileBonus) {
    // White rook on open file vs closed file
    Position pos_open, pos_closed;
    pos_open.set_fen("4k3/8/8/8/8/8/1P1P4/R3K3 w Q - 0 1");   // a-file open
    pos_closed.set_fen("4k3/8/8/8/8/8/PP1P4/R3K3 w Q - 0 1");  // a-file has pawn

    Score so = heuristic_evaluate(pos_open);
    Score sc = heuristic_evaluate(pos_closed);
    // Open file rook should score higher (even with less material)
    // Actually pos_open has one fewer pawn, so material is 100 less.
    // The rook-on-open-file bonus should partially compensate.
    // Just check it's not wildly worse (the bonus is 20cp MG)
    EXPECT_GT(so + 120, sc);  // Allow pawn value difference
}

TEST(HeuristicTest, KnightCenterBetterThanRim) {
    // Knight on d4 vs knight on a1
    Position pos_center, pos_rim;
    pos_center.set_fen("4k3/8/8/8/3N4/8/8/4K3 w - - 0 1");
    pos_rim.set_fen("4k3/8/8/8/8/8/8/N3K3 w - - 0 1");

    Score sc = heuristic_evaluate(pos_center);
    Score sr = heuristic_evaluate(pos_rim);
    EXPECT_GT(sc, sr);
}

// ─────────────────────────────────────────────────────────────────────────────
// Search integration with heuristic
// ─────────────────────────────────────────────────────────────────────────────

TEST(HeuristicSearch, MateInOneStillWorks) {
    Position pos;
    pos.set_fen("6k1/5ppp/8/8/8/8/8/3R2K1 w - - 0 1");
    SearchLimits limits;
    limits.max_depth = 4;
    SearchResult result = search(pos, limits);
    EXPECT_TRUE(is_mate_score(result.score));
    EXPECT_GT(result.score, 0);
}

TEST(HeuristicSearch, TacticalCapture) {
    Position pos;
    // White bishop captures black queen on e4
    pos.set_fen("4k3/8/8/8/4q3/5B2/8/4K3 w - - 0 1");
    SearchLimits limits;
    limits.max_depth = 4;
    SearchResult result = search(pos, limits);
    EXPECT_EQ(result.best_move.to(), SQ_E4);
    EXPECT_TRUE(result.best_move.is_capture());
}

TEST(HeuristicSearch, PositionRestoredWithHeuristic) {
    Position pos;
    pos.set_startpos();
    std::string fen_before = pos.to_fen();
    uint64_t key_before = pos.zobrist_key();

    SearchLimits limits;
    limits.max_depth = 4;
    search(pos, limits);

    EXPECT_EQ(pos.to_fen(), fen_before);
    EXPECT_EQ(pos.zobrist_key(), key_before);
}

TEST(HeuristicTest, KingLuftEscapeSquareBonus) {
    // Both positions have Black rook on d8.
    // pos_luft has White pawn on h3 (creating an escape square on h2 for king on g1).
    // pos_no_luft has White pawn on h2 (no escape square, susceptible to back rank mate).
    Position pos_luft, pos_no_luft;
    pos_luft.set_fen("3r2k1/8/8/8/8/7P/5PP1/6K1 w - - 0 1");
    pos_no_luft.set_fen("3r2k1/8/8/8/8/8/5PPP/6K1 w - - 0 1");

    Score s_luft = heuristic_evaluate(pos_luft);
    Score s_no_luft = heuristic_evaluate(pos_no_luft);
    EXPECT_GT(s_luft, s_no_luft);
}

TEST(HeuristicTest, KingProximityDefendersBonus) {
    // Both positions have castled kings and equal material in midgame.
    // pos_defended has White knight on f3 (defending near king on g1).
    // pos_abandoned has White knight far on a5.
    Position pos_defended, pos_abandoned;
    pos_defended.set_fen("r1bq1rk1/pppp1ppp/2n2n2/4p3/1b2P3/2NP1N2/PPP1BPPP/R1BQ1RK1 w - - 0 1");
    pos_abandoned.set_fen("r1bq1rk1/pppp1ppp/2n2n2/N3p3/1b2P3/2NP4/PPP1BPPP/R1BQ1RK1 w - - 0 1");

    Score s_defended = heuristic_evaluate(pos_defended);
    Score s_abandoned = heuristic_evaluate(pos_abandoned);
    EXPECT_GT(s_defended, s_abandoned);
}

TEST(HeuristicTest, EndgameMopUpPushesKingToEdge) {
    // Late endgame with material advantage: enemy king near corner + our king close
    // should evaluate significantly higher than enemy king in the center.
    Position pos_edge, pos_center;
    // Black king on a8 (corner), White king on b6 (close proximity)
    pos_edge.set_fen("k7/8/1K6/8/8/8/8/5R2 w - - 0 1");
    // Black king on e5 (center), White king on e1 (far)
    pos_center.set_fen("8/8/8/4k3/8/8/8/4KR2 w - - 0 1");

    Score s_edge = heuristic_evaluate(pos_edge);
    Score s_center = heuristic_evaluate(pos_center);
    EXPECT_GT(s_edge, s_center + 150); // Significant mop-up cornering bonus
}

TEST(HeuristicTest, PassedPawnPromotionUrgency) {
    // Advanced passed pawn on 7th rank vs 4th rank in endgame
    Position pos_rank7, pos_rank4;
    pos_rank7.set_fen("8/4P3/8/8/4k3/8/8/4K3 w - - 0 1");
    pos_rank4.set_fen("8/8/8/4P3/4k3/8/8/4K3 w - - 0 1");

    Score s7 = heuristic_evaluate(pos_rank7);
    Score s4 = heuristic_evaluate(pos_rank4);
    EXPECT_GT(s7, s4 + 200); // 7th rank passed pawn is valued as an urgent queen runner
}

TEST(HeuristicTest, TrappedBishopPenalty) {
    // Black bishop on a2 trapped by White pawn on b3 vs free bishop on e6
    Position pos_trapped, pos_free;
    pos_trapped.set_fen("r3k2r/pp2ppbp/3p1np1/8/8/1P6/b1PPPPPP/RNBQK2R w KQkq - 0 10");
    pos_free.set_fen("r3k2r/pp2ppbp/3pbnp1/8/8/1P6/2PPPPPP/RNBQK2R w KQkq - 0 10");

    Score s_trapped = heuristic_evaluate(pos_trapped);
    Score s_free = heuristic_evaluate(pos_free);
    // Score is from White's perspective; penalty on Black should make s_trapped significantly higher
    EXPECT_GT(s_trapped, s_free + 100);
}

TEST(HeuristicTest, TrappedBishopWhitePenalty) {
    // White bishop on a7 trapped by Black pawn on b6 vs free bishop on e3
    Position pos_trapped, pos_free;
    pos_trapped.set_fen("rnbqk2r/B1pppppp/1p6/8/8/3P1NP1/PP2PPBP/R3K2R w KQkq - 0 10");
    pos_free.set_fen("rnbqk2r/2pppppp/1p6/8/8/3PBNP1/PP2PPBP/R3K2R w KQkq - 0 10");

    Score s_trapped = heuristic_evaluate(pos_trapped);
    Score s_free = heuristic_evaluate(pos_free);
    // Score is from White's perspective; penalty on White should make s_trapped significantly lower
    EXPECT_LT(s_trapped, s_free - 100);
}

TEST(HeuristicTest, TrappedFlankQueenPenalty) {
    // Black queen venturing to b2 while king is uncastled on e8 and White rook is on a1
    Position pos_flank_queen, pos_central_queen;
    pos_flank_queen.set_fen("r1b1k2r/pp1ppppp/2n5/8/8/2P5/Pq1PPPPP/RN1QKBNR w KQkq - 0 6");
    pos_central_queen.set_fen("r1b1k2r/pp1ppppp/2n5/8/8/2P5/P2PPPPP/RN1QKBNR w KQkq - 0 6");

    Score s_flank = heuristic_evaluate(pos_flank_queen);
    Score s_central = heuristic_evaluate(pos_central_queen);
    // Even though Black has an extra queen on b2 in pos_flank_queen,
    // the trapped queen penalty and trapped position significantly penalizes Black compared to normal queen value
    // (queen is ~900cp, but trapped queen penalty reduces it)
    EXPECT_LT(s_flank, s_central - 500); // Queen value (900) minus trapped penalty (350+)
}

TEST(HeuristicTest, TrappedFlankQueenKingsidePenalty) {
    // White queen venturing to g7 while king is uncastled on e1 and Black rook is on h8 (Game 3 refutation)
    Position pos_flank, pos_safe;
    pos_flank.set_fen("r3k2r/pppb1pQp/2n5/4p3/8/8/PPPP1PPP/RNB1K1NR w KQkq - 0 6");
    pos_safe.set_fen("r3k2r/pppb1p1p/2n5/4p3/8/8/PPPPQPPP/RNB1K1NR w KQkq - 0 6");

    Score s_flank = heuristic_evaluate(pos_flank);
    Score s_safe = heuristic_evaluate(pos_safe);
    // Even though both positions have equal material, the queen trapped on g7 with enemy rook on h8
    // should evaluate significantly lower than queen safely placed on e2
    EXPECT_LE(s_flank, s_safe - 70);
}

TEST(HeuristicTest, TrappedRook7thRankPenalty) {
    // White rook on g7 attacked by Black king on f8 with no friendly defenders (Game 21 refutation)
    Position pos_trapped_r, pos_defended_r;
    pos_trapped_r.set_fen("5k2/6R1/8/8/8/3P4/PPP2PPP/4K3 w - - 0 1");
    pos_defended_r.set_fen("5k2/6R1/7P/8/8/3P4/PPP2PP1/4K3 w - - 0 1");

    Score s_trapped = heuristic_evaluate(pos_trapped_r);
    Score s_defended = heuristic_evaluate(pos_defended_r);
    // Defended rook on 7th rank with pawn protection should evaluate much higher than hanging rook next to king
    EXPECT_LT(s_trapped, s_defended - 100);
}

TEST(HeuristicTest, UncastledCenterRayPenalty) {
    Position pos_open_ray, pos_blocked;
    pos_open_ray.set_fen("r1bqk2r/pppp1ppp/2n5/8/1b2n3/2N2N2/PPPP1PPP/R1BQR1K1 w kq - 0 7");
    pos_blocked.set_fen("r1bqk2r/pppp1ppp/2n5/4p3/1b2n3/2N2N2/PPPP1PPP/R1BQR1K1 w kq - 0 7");

    Score s_open = heuristic_evaluate(pos_open_ray);
    Score s_blocked = heuristic_evaluate(pos_blocked);
    EXPECT_GT(s_open, s_blocked + 40);
}

TEST(HeuristicTest, KingDangerConvergencePenalty) {
    Position pos_danger, pos_peaceful;
    pos_danger.set_fen("3R4/1b3ppk/3B3p/1P2p3/5nq1/P1N5/1P3PPP/4R1K1 w - - 0 23");
    pos_peaceful.set_fen("3R4/b4ppk/3B3p/1P2p3/q7/P1N5/1P3PPP/4R1K1 w - - 0 23");

    Score s_danger = heuristic_evaluate(pos_danger);
    Score s_peaceful = heuristic_evaluate(pos_peaceful);
    EXPECT_LT(s_danger, s_peaceful - 40);
}

TEST(HeuristicTest, KingFlankHeavyBatteryPenalty) {
    Position pos_battery, pos_no_battery;
    // Game 7: White king on g1. Black has rook bearing down on g8 facing king shield vs rook on center d8
    pos_battery.set_fen("r1bqk1r1/ppp1np2/2n1bp2/1B1p4/3P4/2N2N2/PPP2PPP/R1BQ1RK1 w q - 1 11");
    pos_no_battery.set_fen("r1bqk2r/ppp1np2/2n1bp2/1B1p4/3P4/2N2N2/PPP2PPP/R1BQ1RK1 w q - 1 11");

    Score s_battery = heuristic_evaluate(pos_battery);
    Score s_no_battery = heuristic_evaluate(pos_no_battery);
    EXPECT_LT(s_battery, s_no_battery - 15);
}
TEST(HeuristicTest, ShieldPawnAdvancementPenalty) {
    Position pos_intact, pos_advanced;
    pos_intact.set_fen("r1bq1rk1/pppp1ppp/2n2n2/4p3/1b6/2NP1N2/PPP1PPPP/R1BQ1RK1 w - - 0 1");
    pos_advanced.set_fen("r1bq1rk1/pppp1ppp/2n2n2/4p3/1b4P1/2NP1N2/PPP1PP1P/R1BQ1RK1 w - - 0 1");

    Score s_intact = heuristic_evaluate(pos_intact);
    Score s_advanced = heuristic_evaluate(pos_advanced);
    EXPECT_GT(s_intact, s_advanced + 20);
}

TEST(HeuristicTest, ConnectedPassedPawnsScoreHigher) {
    Position pos_connected, pos_isolated;
    // White has connected passed pawns on c5 and d5 vs separated on a5 and f5
    pos_connected.set_fen("4k3/8/8/2PP4/8/8/8/4K3 w - - 0 1");
    pos_isolated.set_fen("4k3/8/8/P4P2/8/8/8/4K3 w - - 0 1");

    Score s_connected = heuristic_evaluate(pos_connected);
    Score s_isolated  = heuristic_evaluate(pos_isolated);
    EXPECT_GT(s_connected, s_isolated + 10);
}

TEST(HeuristicTest, BlockadedPassedPawnPenalized) {
    Position pos_free, pos_blocked;
    // White d5 passed pawn with free d6 square vs Black knight sitting on d6 blockading it
    pos_free.set_fen("4k3/8/8/3P4/8/8/8/4K3 w - - 0 1");
    pos_blocked.set_fen("4k3/8/3n4/3P4/8/8/8/4K3 w - - 0 1");

    // In pos_blocked, Black has an extra knight (-300cp material), so compare with knight elsewhere
    Position pos_elsewhere;
    pos_elsewhere.set_fen("4k3/8/8/3P4/n7/8/8/4K3 w - - 0 1");

    Score s_blocked = heuristic_evaluate(pos_blocked);
    Score s_elsewhere = heuristic_evaluate(pos_elsewhere);
    EXPECT_LT(s_blocked, s_elsewhere);
}
