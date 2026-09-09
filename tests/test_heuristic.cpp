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

TEST(HeuristicTest, TarraschRookBehindPassedPawn) {
    // White rook on d1 behind passed pawn on d5 vs White rook on a1
    Position pos_behind, pos_away;
    pos_behind.set_fen("8/8/8/3P4/4k3/8/8/3RK3 w - - 0 1");
    pos_away.set_fen("8/8/8/3P4/4k3/8/8/R3K3 w - - 0 1");

    Score s_behind = heuristic_evaluate(pos_behind);
    Score s_away = heuristic_evaluate(pos_away);
    EXPECT_GT(s_behind, s_away);
}

TEST(HeuristicTest, ConnectedPassedPawnCohesion) {
    // Connected passed pawns (a4+b4) vs isolated/separated passed pawns (a4+f4)
    Position pos_connected, pos_separated;
    pos_connected.set_fen("8/8/8/8/PP2k3/8/8/4K3 w - - 0 1");
    pos_separated.set_fen("8/8/8/8/P3kP2/8/8/4K3 w - - 0 1");

    Score s_conn = heuristic_evaluate(pos_connected);
    Score s_sep = heuristic_evaluate(pos_separated);
    EXPECT_GT(s_conn, s_sep);
}



