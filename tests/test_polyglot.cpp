// ============================================================================
// test_polyglot.cpp — Unit tests for Polyglot binary opening book reader
// ============================================================================

#include <gtest/gtest.h>
#include "search/polyglot.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"
#include "uci/uci.hpp"

using namespace chess;

// ── Official HGM / Polyglot Test Vectors ────────────────────────────────────

TEST(PolyglotTest, OfficialTestVectorStartpos) {
    Position pos;
    pos.set_startpos();
    EXPECT_EQ(compute_polyglot_hash(pos), 0x463b96181691fc9cULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterE4) {
    Position pos;
    pos.set_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x823c9b50fd114196ULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterE4D5) {
    Position pos;
    pos.set_fen("rnbqkbnr/ppp1pppp/8/3p4/4P3/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 2");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x0756b94461c50fb0ULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterE4D5E5) {
    Position pos;
    pos.set_fen("rnbqkbnr/ppp1pppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR b KQkq - 0 2");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x662fafb965db29d4ULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterE4D5E5F5) {
    Position pos;
    pos.set_fen("rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x22a48b5a8e47ff78ULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterE4D5E5F5Ke2) {
    Position pos;
    pos.set_fen("rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPPKPPP/RNBQ1BNR b kq - 0 3");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x652a607ca3f242c1ULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterE4D5E5F5Ke2Kf7) {
    Position pos;
    pos.set_fen("rnbq1bnr/ppp1pkpp/8/3pPp2/8/8/PPPPKPPP/RNBQ1BNR w - - 0 4");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x00fdd303c946bdd9ULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterA4B5H4B4C4) {
    Position pos;
    pos.set_fen("rnbqkbnr/p1pppppp/8/8/PpP4P/8/1P1PPPP1/RNBQKBNR b KQkq c3 0 3");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x3c8123ea7b067637ULL);
}

TEST(PolyglotTest, OfficialTestVectorAfterA4B5H4B4C4Bxc3Ra3) {
    Position pos;
    pos.set_fen("rnbqkbnr/p1pppppp/8/8/P6P/R1p5/1P1PPPP1/1NBQKBNR b Kkq - 0 4");
    EXPECT_EQ(compute_polyglot_hash(pos), 0x5c3f9b829b279560ULL);
}

// ── Move Decoding Tests ─────────────────────────────────────────────────────

TEST(PolyglotTest, DecodeQuietMove) {
    Position pos;
    pos.set_startpos();
    // e2e4: from e2 (file 4, row 1), to e4 (file 4, row 3), promo 0
    // to_file: 4, to_row: 3, from_file: 4, from_row: 1
    // (4) | (3 << 3) | (4 << 6) | (1 << 9) = 4 | 24 | 256 | 512 = 796
    uint16_t raw_e2e4 = (4) | (3 << 3) | (4 << 6) | (1 << 9);
    Move m = decode_polyglot_move(pos, raw_e2e4);
    EXPECT_FALSE(m.is_none());
    EXPECT_EQ(move_to_uci(m), "e2e4");
}

TEST(PolyglotTest, DecodeCastlingMove) {
    Position pos;
    // Position ready for White kingside castle: 1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5
    pos.set_fen("r1bqk1nr/pppp1ppp/2n5/2b1p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4");
    // Polyglot encodes O-O as e1h1: from e1 (4, 0) to h1 (7, 0)
    uint16_t raw_e1h1 = (7) | (0 << 3) | (4 << 6) | (0 << 9);
    Move m = decode_polyglot_move(pos, raw_e1h1);
    EXPECT_FALSE(m.is_none());
    EXPECT_EQ(move_to_uci(m), "e1g1");
}

TEST(PolyglotTest, DecodePromotionMove) {
    Position pos;
    pos.set_fen("8/4P3/8/8/8/8/8/k1K5 w - - 0 1");
    // e7e8q: from e7 (4, 6) to e8 (4, 7), promo 4 (queen)
    uint16_t raw_e7e8q = (4) | (7 << 3) | (4 << 6) | (6 << 9) | (4 << 12);
    Move m = decode_polyglot_move(pos, raw_e7e8q);
    EXPECT_FALSE(m.is_none());
    EXPECT_EQ(move_to_uci(m), "e7e8q");
}

// ── Polyglot Book Loading & Querying Tests ───────────────────────────────────

TEST(PolyglotTest, LoadGeneratedBinaryBook) {
    PolyglotBook book;
    bool loaded = book.load("books/web_book.bin") || book.load("../books/web_book.bin") ||
                  book.load("reference/books/web_book.bin") || book.load("../reference/books/web_book.bin");
    ASSERT_TRUE(loaded);
    EXPECT_TRUE(book.is_loaded());
    EXPECT_GT(book.size(), 1000u);

    Position pos;
    pos.set_startpos();
    Move m = book.get_move(pos, true);
    EXPECT_FALSE(m.is_none());

    // Verify move legality
    MoveList legals;
    generate_legal_moves(pos, legals);
    bool found = false;
    for (Move lm : legals) {
        if (lm == m) { found = true; break; }
    }
    EXPECT_TRUE(found);

    book.close();
    EXPECT_FALSE(book.is_loaded());
    EXPECT_EQ(book.size(), 0u);
}
