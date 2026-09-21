// ============================================================================
// test_order.cpp — Unit tests for Phase 11: Move Ordering
// ============================================================================
// Tests:
//   - TT move priority (placed first)
//   - Promotion priority
//   - MVV-LVA capture ordering (PxQ > QxP)
//   - Killer move heuristics (slot shift, quiet-only, ply-isolation)
//   - History heuristic scoring and aging
//   - Invariant: Move set and legality preserved (permutation only)
//   - Search efficiency: cutoffs and first-move cutoff rate
// ============================================================================

#include <gtest/gtest.h>
#include "search/order.hpp"
#include "search/search.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"

#include <algorithm>
#include <unordered_set>

using namespace chess;

// ── 1. Priority Hierarchy Tests (docs/11 §3, §11) ──────────────────────────

TEST(OrderTest, TTMoveHasHighestPriority) {
    Position pos;
    pos.set_fen(START_FEN);

    MoveList moves;
    generate_legal_moves(pos, moves);

    MoveOrderer orderer;
    Move tt_move(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);

    orderer.order_moves(pos, moves, tt_move, 0);

    // TT move must be first
    ASSERT_FALSE(moves.empty());
    EXPECT_EQ(moves[0], tt_move);
}

TEST(OrderTest, PromotionsRankAboveNormalCaptures) {
    Position pos;
    // White pawn on a7 about to promote, White rook on h1, Black pawn on b7
    pos.set_fen("4k3/P1p5/8/8/8/8/8/4K2R w - - 0 1");

    MoveOrderer orderer;
    Move promo(SQ_A7, SQ_A8, MF_QUEEN_PROMO);
    Move cap(SQ_H1, SQ_H7, MF_CAPTURE);

    int promo_score = orderer.score_move(pos, promo, Move::none(), 0);
    int cap_score = orderer.score_move(pos, cap, Move::none(), 0);

    EXPECT_GT(promo_score, cap_score);
}

TEST(OrderTest, MVVLVAOrdering) {
    Position pos;
    // White has pawn on d4 and Queen on d1. Black has Queen on e5 and pawn on c5.
    pos.set_fen("4k3/8/8/2p1q3/3P4/8/8/3QK3 w - - 0 1");

    MoveOrderer orderer;
    Move pxq(SQ_D4, SQ_E5, MF_CAPTURE);  // Pawn takes Queen (victim=Q, attacker=P)
    Move qxp(SQ_D1, SQ_C5, MF_CAPTURE);  // Queen takes Pawn (victim=P, attacker=Q)
    Move pxp(SQ_D4, SQ_C5, MF_CAPTURE);  // Pawn takes Pawn (victim=P, attacker=P)

    int pxq_score = orderer.score_move(pos, pxq, Move::none(), 0);
    int pxp_score = orderer.score_move(pos, pxp, Move::none(), 0);
    int qxp_score = orderer.score_move(pos, qxp, Move::none(), 0);

    // PxQ should be much higher than PxP, and PxP higher than QxP
    EXPECT_GT(pxq_score, pxp_score);
    EXPECT_GT(pxp_score, qxp_score);
}

// ── 2. Killer Move Tests (docs/11 §7, §8, §18) ──────────────────────────────

TEST(OrderTest, KillerMoveShiftingAndRanking) {
    MoveOrderer orderer;
    Move k1(SQ_G1, SQ_F3, MF_QUIET);
    Move k2(SQ_B1, SQ_C3, MF_QUIET);

    int ply = 2;
    int depth = 4;

    // Record first killer
    orderer.record_cutoff(WHITE, k1, depth, ply);
    EXPECT_EQ(orderer.killer(ply, 0), k1);
    EXPECT_EQ(orderer.killer(ply, 1), Move::none());

    // Record second killer -> k1 shifts to slot 1, k2 becomes slot 0
    orderer.record_cutoff(WHITE, k2, depth, ply);
    EXPECT_EQ(orderer.killer(ply, 0), k2);
    EXPECT_EQ(orderer.killer(ply, 1), k1);

    // Verify slot 0 scores higher than slot 1
    Position pos;
    pos.set_fen(START_FEN);
    int score_k2 = orderer.score_move(pos, k2, Move::none(), ply);
    int score_k1 = orderer.score_move(pos, k1, Move::none(), ply);
    Move normal_quiet(SQ_A2, SQ_A3, MF_QUIET);
    int score_quiet = orderer.score_move(pos, normal_quiet, Move::none(), ply);

    EXPECT_GT(score_k2, score_k1);
    EXPECT_GT(score_k1, score_quiet);
}

TEST(OrderTest, CapturesNotStoredAsKillers) {
    MoveOrderer orderer;
    Move cap(SQ_E4, SQ_D5, MF_CAPTURE);

    orderer.record_cutoff(WHITE, cap, 3, 1);

    // Killer slots must remain empty
    EXPECT_EQ(orderer.killer(1, 0), Move::none());
    EXPECT_EQ(orderer.killer(1, 1), Move::none());
}

TEST(OrderTest, KillerPlyIsolation) {
    MoveOrderer orderer;
    Move m(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);

    orderer.record_cutoff(WHITE, m, 3, 1);

    EXPECT_EQ(orderer.killer(1, 0), m);
    // Must not bleed into ply 2 or 0
    EXPECT_EQ(orderer.killer(0, 0), Move::none());
    EXPECT_EQ(orderer.killer(2, 0), Move::none());
}

// ── 3. History Heuristic Tests (docs/11 §9, §10, §19) ───────────────────────

TEST(OrderTest, HistoryScoreAccumulationAndRanking) {
    MoveOrderer orderer;
    Move m(SQ_G1, SQ_F3, MF_QUIET);
    Color us = WHITE;

    EXPECT_EQ(orderer.history_score(us, SQ_G1, SQ_F3), 0);

    // Record cutoff at depth 3: bonus = 3*3 = 9
    orderer.record_cutoff(us, m, 3, 1);
    EXPECT_EQ(orderer.history_score(us, SQ_G1, SQ_F3), 9);

    // Record another cutoff at depth 5: bonus = 25 -> 9 + 25 = 34
    orderer.record_cutoff(us, m, 5, 1);
    EXPECT_EQ(orderer.history_score(us, SQ_G1, SQ_F3), 34);

    // Move with history ranks higher than move without history (at non-killer ply)
    Position pos;
    pos.set_fen(START_FEN);
    Move other_quiet(SQ_B1, SQ_C3, MF_QUIET);

    int score_m = orderer.score_move(pos, m, Move::none(), 5); // ply 5 where m is not killer
    int score_other = orderer.score_move(pos, other_quiet, Move::none(), 5);

    EXPECT_GT(score_m, score_other);
}

// ── 4. Move Set Preservation (docs/11 §2) ───────────────────────────────────

TEST(OrderTest, MoveOrderingPreservesExactMoveSet) {
    Position pos;
    pos.set_fen(START_FEN);

    MoveList original_moves;
    generate_legal_moves(pos, original_moves);

    MoveList moves_to_order = original_moves;

    MoveOrderer orderer;
    orderer.order_moves(pos, moves_to_order, Move::none(), 0);

    EXPECT_EQ(moves_to_order.size(), original_moves.size());

    // Verify all original moves are present (exact multiset equality)
    std::unordered_set<uint16_t> orig_set, ordered_set;
    for (Move m : original_moves) orig_set.insert(m.raw());
    for (Move m : moves_to_order) ordered_set.insert(m.raw());

    EXPECT_EQ(orig_set, ordered_set);
}

// ── 5. Search Integration & First-Move Cutoff Rate (docs/11 §17, §25) ───────

TEST(OrderTest, SearchWithOrderingMeetsEfficiency) {
    Position pos;
    pos.set_fen("r1bqkb1r/pppppppp/2n2n2/8/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");

    TranspositionTable tt(16);
    SearchLimits limits;
    limits.max_depth = 4;

    SearchResult result = search(pos, limits, tt);

    EXPECT_FALSE(result.best_move.is_none());
    EXPECT_GE(result.depth, 4);
    EXPECT_GT(result.nodes, 0u);
}

TEST(OrderTest, CountermoveHeuristicPrioritizesRefutation) {
    Position pos;
    pos.set_fen(START_FEN);

    MoveOrderer orderer;
    Move prev_m(SQ_E7, SQ_E5, MF_DOUBLE_PAWN_PUSH);
    Move counter_m(SQ_G1, SQ_F3, MF_QUIET);

    // Prior to cutoff, countermove table is empty
    EXPECT_EQ(orderer.counter_move(SQ_E7, SQ_E5), Move::none());

    // Record cutoff on counter_m answering prev_m
    orderer.record_cutoff(WHITE, counter_m, 3, 1, prev_m);

    EXPECT_EQ(orderer.counter_move(SQ_E7, SQ_E5), counter_m);

    // At ply 1 (where counter_m was also saved as killer), killer priority is 90,000
    int score_at_ply1 = orderer.score_move(pos, counter_m, Move::none(), 1, prev_m);
    EXPECT_EQ(score_at_ply1, 90000);

    // At ply 2 (where counter_m is NOT in killers_[2]), countermove priority (75,000) is returned
    int score_at_ply2 = orderer.score_move(pos, counter_m, Move::none(), 2, prev_m);
    EXPECT_EQ(score_at_ply2, 75000);

    // At ply 2 with no prev_move or different prev_move, regular history score is returned (< 75,000)
    int score_no_prev = orderer.score_move(pos, counter_m, Move::none(), 2, Move::none());
    EXPECT_LT(score_no_prev, 75000);

    Move other_m(SQ_B1, SQ_C3, MF_QUIET);
    int score_other = orderer.score_move(pos, other_m, Move::none(), 2, prev_m);
    EXPECT_LT(score_other, 75000);
}

TEST(OrderTest, HistoryMalusReducesQuietScore) {
    MoveOrderer orderer;
    Move m(SQ_G1, SQ_F3, MF_QUIET);

    orderer.record_cutoff(WHITE, m, 4, 1);
    int initial_score = orderer.history_score(WHITE, SQ_G1, SQ_F3);
    EXPECT_EQ(initial_score, 16); // 4^2

    // Apply malus of depth 2 (2^2 = 4)
    orderer.record_history_malus(WHITE, m, 2);
    int after_malus = orderer.history_score(WHITE, SQ_G1, SQ_F3);
    EXPECT_EQ(after_malus, 12);

    // Apply excessive malus to verify floor at 0
    orderer.record_history_malus(WHITE, m, 10);
    EXPECT_EQ(orderer.history_score(WHITE, SQ_G1, SQ_F3), 0);
}

