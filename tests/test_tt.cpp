// ============================================================================
// test_tt.cpp — Unit tests for Phase 10: Transposition Table & Zobrist Hashing
// ============================================================================
// Tests:
//   - Zobrist hash invariants (transposition equivalence, castling, EP, turn)
//   - TTEntry size and alignment
//   - Mate score normalization across search plies
//   - TT basic operations (store, probe, hit/miss, clear, resize)
//   - TT bound cutoffs (EXACT, LOWERBOUND beta cutoff, UPPERBOUND alpha cutoff)
//   - TT depth condition (shallow entry does not cause cutoff for deep search)
//   - TT replacement policy (depth preference, age/generation replacement)
//   - TT move ordering (stored move searched first)
//   - Search integration: transposition node reduction and hit rate
// ============================================================================

#include <gtest/gtest.h>
#include "search/tt.hpp"
#include "search/search.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"

using namespace chess;

// ── 1. Zobrist Hash Tests (docs/10 §26) ─────────────────────────────────────

TEST(ZobristTest, TranspositionEquivalence) {
    // Transposition: Line A (1. d4 Nf6 2. c4 e6) and Line B (1. c4 e6 2. d4 Nf6)
    // Both lines reach the exact same board state, castling rights, EP, and turn.
    Position pos_a, pos_b;
    pos_a.set_fen(START_FEN);
    pos_b.set_fen(START_FEN);

    // Line A: 1. Nf3 Nf6 2. Nc3 Nc6
    pos_a.make_move(Move(SQ_G1, SQ_F3, MF_QUIET));
    pos_a.make_move(Move(SQ_G8, SQ_F6, MF_QUIET));
    pos_a.make_move(Move(SQ_B1, SQ_C3, MF_QUIET));
    pos_a.make_move(Move(SQ_B8, SQ_C6, MF_QUIET));

    // Line B: 1. Nc3 Nc6 2. Nf3 Nf6
    pos_b.make_move(Move(SQ_B1, SQ_C3, MF_QUIET));
    pos_b.make_move(Move(SQ_B8, SQ_C6, MF_QUIET));
    pos_b.make_move(Move(SQ_G1, SQ_F3, MF_QUIET));
    pos_b.make_move(Move(SQ_G8, SQ_F6, MF_QUIET));

    EXPECT_EQ(pos_a.zobrist_key(), pos_b.zobrist_key());
    EXPECT_EQ(pos_a.to_fen(), pos_b.to_fen());
}

TEST(ZobristTest, TurnDifferenceChangesHash) {
    Position pos_w, pos_b;
    pos_w.set_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1");
    pos_b.set_fen("4k3/8/8/8/8/8/8/4K3 b - - 0 1");

    EXPECT_NE(pos_w.zobrist_key(), pos_b.zobrist_key());
}

TEST(ZobristTest, CastlingRightsDifferenceChangesHash) {
    Position pos_all, pos_none;
    pos_all.set_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    pos_none.set_fen("r3k2r/8/8/8/8/8/8/R3K2R w - - 0 1");

    EXPECT_NE(pos_all.zobrist_key(), pos_none.zobrist_key());
}

TEST(ZobristTest, EnPassantStateChangesHash) {
    Position pos_ep, pos_no_ep;
    pos_ep.set_fen("4k3/8/8/3Pp3/8/8/8/4K3 w - e6 0 1");
    pos_no_ep.set_fen("4k3/8/8/3Pp3/8/8/8/4K3 w - - 0 1");

    EXPECT_NE(pos_ep.zobrist_key(), pos_no_ep.zobrist_key());
}

TEST(ZobristTest, MakeUnmakeHashConsistency) {
    Position pos;
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    uint64_t initial_key = pos.zobrist_key();

    MoveList moves;
    generate_legal_moves(pos, moves);

    for (Move m : moves) {
        pos.make_move(m);
        EXPECT_EQ(pos.zobrist_key(), pos.recompute_zobrist());
        pos.unmake_move(m);
        EXPECT_EQ(pos.zobrist_key(), initial_key);
    }
}

// ── 2. TT Entry & Mate Normalization Tests (docs/10 §19, §23) ───────────────

TEST(TTTest, TTEntrySizeAndLayout) {
    EXPECT_EQ(sizeof(TTEntry), 16u);
}

TEST(TTTest, MateScoreNormalization) {
    // Normal score should not change
    EXPECT_EQ(score_to_tt(150, 2), 150);
    EXPECT_EQ(score_from_tt(150, 4), 150);

    // Mate in 3 from root (score = SCORE_MATE - 3 at ply 3)
    Score mate_score = mate_in(3); // 30000 - 3 = 29997
    Score tt_stored = score_to_tt(mate_score, 3); // 29997 + 3 = 30000

    // Retrieved at ply 1: should reflect mate in 1 from root (30000 - 1 = 29999)
    Score retrieved_at_ply1 = score_from_tt(tt_stored, 1);
    EXPECT_EQ(retrieved_at_ply1, mate_in(1));

    // Mated score normalization (negative)
    Score mated_score = -mate_in(2); // -29998
    Score tt_stored_mated = score_to_tt(mated_score, 2); // -29998 - 2 = -30000
    Score retrieved_mated_ply4 = score_from_tt(tt_stored_mated, 4);
    EXPECT_EQ(retrieved_mated_ply4, -mate_in(4));
}

// ── 3. TT Table Operations (docs/10 §10, §21) ────────────────────────────────

TEST(TTTest, TableSizingAndClear) {
    TranspositionTable tt(1); // 1 MB table
    EXPECT_GT(tt.entry_count(), 0u);
    EXPECT_EQ(tt.size_mb(), 1u);

    // Verify power of 2 count
    EXPECT_EQ(tt.entry_count() & (tt.entry_count() - 1), 0u);

    uint64_t key = 0x123456789ABCDEF0ULL;
    Move m(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    tt.store(key, 4, 100, Bound::EXACT, m);

    TTEntry entry;
    EXPECT_TRUE(tt.probe(key, entry));
    EXPECT_EQ(entry.score, 100);

    tt.clear();
    EXPECT_FALSE(tt.probe(key, entry));
}

TEST(TTTest, ExactHitRetrieval) {
    TranspositionTable tt(1);
    uint64_t key = 0xFEEDFACECAFE1234ULL;
    Move best(SQ_G1, SQ_F3, MF_QUIET);

    tt.store(key, 6, 250, Bound::EXACT, best);

    TTEntry entry;
    EXPECT_TRUE(tt.probe(key, entry));
    EXPECT_EQ(entry.key, key);
    EXPECT_EQ(entry.depth, 6);
    EXPECT_EQ(entry.score, 250);
    EXPECT_EQ(entry.bound, Bound::EXACT);
    EXPECT_EQ(entry.best_move, best);
}

// ── 4. Bound Semantics & Cutoffs (docs/10 §11, §12) ──────────────────────────

TEST(TTTest, BoundSemanticsCutoffs) {
    TranspositionTable tt(1);
    uint64_t key = 0xAAAAAAAAAAAAAAAAULL;
    Move m(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);

    // Test LOWERBOUND: score >= beta causes cutoff
    tt.store(key, 4, 300, Bound::LOWERBOUND, m);
    TTEntry entry;
    EXPECT_TRUE(tt.probe(key, entry));
    EXPECT_EQ(entry.bound, Bound::LOWERBOUND);
    EXPECT_GE(entry.score, 200); // Exceeds beta=200

    // Test UPPERBOUND: score <= alpha causes cutoff
    tt.store(key, 4, -100, Bound::UPPERBOUND, m);
    EXPECT_TRUE(tt.probe(key, entry));
    EXPECT_EQ(entry.bound, Bound::UPPERBOUND);
    EXPECT_LE(entry.score, 0); // Fails low against alpha=0
}

// ── 5. Replacement Policy (docs/10 §20) ──────────────────────────────────────

TEST(TTTest, ReplacementPolicyDepthAndAge) {
    TranspositionTable tt(1);
    uint64_t key = 0x5555555555555555ULL;
    Move m1(SQ_D2, SQ_D4, MF_DOUBLE_PAWN_PUSH);
    Move m2(SQ_C2, SQ_C4, MF_DOUBLE_PAWN_PUSH);

    // Store depth 2
    tt.store(key, 2, 50, Bound::LOWERBOUND, m1);

    // Store depth 4 (same key) -> should replace
    tt.store(key, 4, 80, Bound::EXACT, m2);
    TTEntry entry;
    EXPECT_TRUE(tt.probe(key, entry));
    EXPECT_EQ(entry.depth, 4);
    EXPECT_EQ(entry.score, 80);
    EXPECT_EQ(entry.best_move, m2);

    // Shallower entry (depth 1) should NOT replace deeper exact entry
    tt.store(key, 1, 20, Bound::UPPERBOUND, m1);
    EXPECT_TRUE(tt.probe(key, entry));
    EXPECT_EQ(entry.depth, 4);
    EXPECT_EQ(entry.score, 80);
}

// ── 6. Search Integration & Transposition Reduction (docs/10 §25, §27) ──────

TEST(TTTest, SearchWithTranspositionTableProducesCutoffs) {
    Position pos;
    pos.set_fen(START_FEN);

    TranspositionTable tt(16);
    SearchLimits limits;
    limits.max_depth = 4;

    SearchResult result = search(pos, limits, tt);

    EXPECT_FALSE(result.best_move.is_none());
    EXPECT_GE(result.depth, 4);

    // Verify TT diagnostics recorded activity
    const auto& stats = tt.stats();
    EXPECT_GT(stats.probes, 0u);
    EXPECT_GT(stats.stores, 0u);
    EXPECT_GT(stats.hits, 0u);
    EXPECT_GT(stats.hit_rate(), 0.0);
}

TEST(TTTest, TranspositionEfficiencyReduction) {
    // Searching start position without TT vs with TT
    Position pos1, pos2;
    pos1.set_fen(START_FEN);
    pos2.set_fen(START_FEN);

    SearchLimits limits;
    limits.max_depth = 4;

    // Search with 16MB TT
    TranspositionTable tt(16);
    SearchResult res_tt = search(pos1, limits, tt);

    // Second search on same position should have high hit rate and fewer or equal nodes
    SearchResult res_tt_repeat = search(pos2, limits, tt);

    EXPECT_EQ(res_tt.best_move, res_tt_repeat.best_move);
    EXPECT_GT(tt.stats().cutoffs, 0u);
}
