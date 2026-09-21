// ============================================================================
// test_quiescence.cpp — Unit tests for Phase 9: Quiescence Search
// ============================================================================
// Tests: horizon effect mitigation, capture resolution, stand-pat behavior,
// promotion in quiescence, q-search doesn't explode.
// ============================================================================

#include <gtest/gtest.h>
#include "search/search.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"

using namespace chess;

// ─────────────────────────────────────────────────────────────────────────────
// Horizon effect tests: quiescence should resolve hanging pieces
// ─────────────────────────────────────────────────────────────────────────────

TEST(QuiescenceTest, DoesntMissHangingQueen) {
    // White has Bf3, Black has unprotected Qe4. Without quiescence,
    // depth-1 might miss the capture. With quiescence, it's always found.
    Position pos;
    pos.set_fen("4k3/8/8/8/4q3/5B2/8/4K3 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 1;
    SearchResult result = search(pos, limits);

    // Quiescence should resolve that Bxe4 wins the queen
    EXPECT_GT(result.score, 300);
}

TEST(QuiescenceTest, DoesntMissRecapture) {
    // Position where a "free" capture leads to a recapture.
    // White Nf3 can take Pd4, but then Black Be5 recaptures.
    // Without quiescence at depth 1, engine might think it wins a pawn.
    // With quiescence, it sees the recapture and evaluates properly.
    Position pos;
    pos.set_fen("4k3/8/8/4b3/3p4/5N2/8/4K3 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 2;
    SearchResult result = search(pos, limits);

    // Score should reflect that Nxd4 gets recaptured by Bxd4
    // The net material change is: win pawn (100), lose knight (320), gain bishop (330)
    // Net: +110. But the engine also has positional factors.
    // Key: score should NOT be +320 (knight takes unprotected pawn illusion)
    EXPECT_LT(result.score, 250);
}

TEST(QuiescenceTest, PromotionInQuiescence) {
    // White pawn on a7 about to promote. At depth 0, quiescence should
    // see a8=Q as a tactical move and score it highly.
    Position pos;
    pos.set_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 1;
    SearchResult result = search(pos, limits);

    // Should find a8=Q and evaluate very highly
    EXPECT_GT(result.score, 700);
}

TEST(QuiescenceTest, QuietPositionStandPat) {
    // Completely quiet position with no captures available.
    // Quiescence should return stand-pat immediately.
    Position pos;
    pos.set_fen("4k3/8/8/3PP3/8/8/8/4K3 w - - 0 1");

    SearchLimits limits;
    limits.max_depth = 1;
    SearchResult result = search(pos, limits);

    // Should complete quickly — no captures to search
    EXPECT_GT(result.nodes, 0u);
    EXPECT_FALSE(result.best_move.is_none());
}

// ─────────────────────────────────────────────────────────────────────────────
// Q-search doesn't explode (time-bounded safety)
// ─────────────────────────────────────────────────────────────────────────────

TEST(QuiescenceTest, ComplexTacticalPosition) {
    // Kiwipete: lots of captures available. Q-search should not explode.
    Position pos;
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");

    SearchLimits limits;
    limits.max_depth = 3;
    limits.move_time_ms = 2000;  // 2 second safety net
    SearchResult result = search(pos, limits);

    // Should complete depth 3 within time
    EXPECT_GE(result.depth, 3);
    EXPECT_FALSE(result.best_move.is_none());
}

TEST(QuiescenceTest, ManyPiecesPosition) {
    // Full-like position with many potential captures
    Position pos;
    pos.set_fen("r1bqkb1r/pppppppp/2n2n2/8/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");

    SearchLimits limits;
    limits.max_depth = 4;
    limits.move_time_ms = 3000;
    limits.use_book = false;
    SearchResult result = search(pos, limits);

    EXPECT_GE(result.depth, 3);
    EXPECT_FALSE(result.best_move.is_none());
}

// ─────────────────────────────────────────────────────────────────────────────
// Position restoration after quiescence
// ─────────────────────────────────────────────────────────────────────────────

TEST(QuiescenceTest, PositionRestoredAfterSearch) {
    Position pos;
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    std::string fen_before = pos.to_fen();
    uint64_t key_before = pos.zobrist_key();

    SearchLimits limits;
    limits.max_depth = 4;
    limits.move_time_ms = 1000;
    search(pos, limits);

    EXPECT_EQ(pos.to_fen(), fen_before);
    EXPECT_EQ(pos.zobrist_key(), key_before);
    EXPECT_TRUE(pos.is_consistent());
}

// ─────────────────────────────────────────────────────────────────────────────
// Captures-only generator includes promotions
// ─────────────────────────────────────────────────────────────────────────────

TEST(QuiescenceTest, CapturesIncludePromotions) {
    // White pawn on a7, no captures — but queen promotion should still appear
    Position pos;
    pos.set_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");

    MoveList captures;
    generate_legal_captures(pos, captures);

    bool has_promo = false;
    for (auto m : captures) {
        if (m.is_promotion()) has_promo = true;
    }
    EXPECT_TRUE(has_promo) << "Captures-only gen should include promotions";
}
