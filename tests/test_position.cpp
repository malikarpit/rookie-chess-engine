// ============================================================================
// test_position.cpp — Unit tests for Position (Phase 2)
// ============================================================================
// Exit criteria: initial position construction, internal consistency,
// FEN round-trip, piece counts, bitboard/array agreement, Zobrist
// incremental vs recomputed match, debug print.
// ============================================================================

#include <gtest/gtest.h>
#include "board/position.hpp"
#include <sstream>

using namespace chess;

// ── Start position ──────────────────────────────────────────────────────────

class StartPosTest : public ::testing::Test {
protected:
    Position pos;
    void SetUp() override { pos.set_startpos(); }
};

TEST_F(StartPosTest, SideToMove) {
    EXPECT_EQ(pos.side_to_move(), WHITE);
}

TEST_F(StartPosTest, CastlingRights) {
    EXPECT_EQ(pos.castling_rights(), ANY_CASTLING);
}

TEST_F(StartPosTest, NoEnPassant) {
    EXPECT_EQ(pos.ep_square(), SQ_NONE);
}

TEST_F(StartPosTest, Clocks) {
    EXPECT_EQ(pos.halfmove_clock(), 0);
    EXPECT_EQ(pos.fullmove_number(), 1);
}

// ── Piece placement verification ────────────────────────────────────────────

TEST_F(StartPosTest, WhiteBackRank) {
    EXPECT_EQ(pos.piece_on(SQ_A1), W_ROOK);
    EXPECT_EQ(pos.piece_on(SQ_B1), W_KNIGHT);
    EXPECT_EQ(pos.piece_on(SQ_C1), W_BISHOP);
    EXPECT_EQ(pos.piece_on(SQ_D1), W_QUEEN);
    EXPECT_EQ(pos.piece_on(SQ_E1), W_KING);
    EXPECT_EQ(pos.piece_on(SQ_F1), W_BISHOP);
    EXPECT_EQ(pos.piece_on(SQ_G1), W_KNIGHT);
    EXPECT_EQ(pos.piece_on(SQ_H1), W_ROOK);
}

TEST_F(StartPosTest, WhitePawns) {
    for (int f = 0; f < 8; ++f) {
        EXPECT_EQ(pos.piece_on(make_square(f, 1)), W_PAWN);
    }
}

TEST_F(StartPosTest, BlackBackRank) {
    EXPECT_EQ(pos.piece_on(SQ_A8), B_ROOK);
    EXPECT_EQ(pos.piece_on(SQ_B8), B_KNIGHT);
    EXPECT_EQ(pos.piece_on(SQ_C8), B_BISHOP);
    EXPECT_EQ(pos.piece_on(SQ_D8), B_QUEEN);
    EXPECT_EQ(pos.piece_on(SQ_E8), B_KING);
    EXPECT_EQ(pos.piece_on(SQ_F8), B_BISHOP);
    EXPECT_EQ(pos.piece_on(SQ_G8), B_KNIGHT);
    EXPECT_EQ(pos.piece_on(SQ_H8), B_ROOK);
}

TEST_F(StartPosTest, BlackPawns) {
    for (int f = 0; f < 8; ++f) {
        EXPECT_EQ(pos.piece_on(make_square(f, 6)), B_PAWN);
    }
}

TEST_F(StartPosTest, EmptyMiddleRanks) {
    for (int rank = 2; rank <= 5; ++rank)
        for (int file = 0; file < 8; ++file)
            EXPECT_EQ(pos.piece_on(make_square(file, rank)), NO_PIECE);
}

// ── Piece counts ────────────────────────────────────────────────────────────

TEST_F(StartPosTest, WhitePieceCounts) {
    EXPECT_EQ(pos.piece_count(WHITE, PAWN),   8);
    EXPECT_EQ(pos.piece_count(WHITE, KNIGHT), 2);
    EXPECT_EQ(pos.piece_count(WHITE, BISHOP), 2);
    EXPECT_EQ(pos.piece_count(WHITE, ROOK),   2);
    EXPECT_EQ(pos.piece_count(WHITE, QUEEN),  1);
    EXPECT_EQ(pos.piece_count(WHITE, KING),   1);
}

TEST_F(StartPosTest, BlackPieceCounts) {
    EXPECT_EQ(pos.piece_count(BLACK, PAWN),   8);
    EXPECT_EQ(pos.piece_count(BLACK, KNIGHT), 2);
    EXPECT_EQ(pos.piece_count(BLACK, BISHOP), 2);
    EXPECT_EQ(pos.piece_count(BLACK, ROOK),   2);
    EXPECT_EQ(pos.piece_count(BLACK, QUEEN),  1);
    EXPECT_EQ(pos.piece_count(BLACK, KING),   1);
}

TEST_F(StartPosTest, TotalOccupancy) {
    EXPECT_EQ(popcount(pos.all_pieces()), 32);
    EXPECT_EQ(popcount(pos.pieces(WHITE)), 16);
    EXPECT_EQ(popcount(pos.pieces(BLACK)), 16);
    EXPECT_EQ(popcount(pos.empty_squares()), 32);
}

// ── King squares ────────────────────────────────────────────────────────────

TEST_F(StartPosTest, KingSquares) {
    EXPECT_EQ(pos.king_square(WHITE), SQ_E1);
    EXPECT_EQ(pos.king_square(BLACK), SQ_E8);
}

// ── Bitboard ↔ array consistency ────────────────────────────────────────────

TEST_F(StartPosTest, Consistency) {
    EXPECT_TRUE(pos.is_consistent());
}

// ── Zobrist ─────────────────────────────────────────────────────────────────

TEST_F(StartPosTest, ZobristNonZero) {
    EXPECT_NE(pos.zobrist_key(), 0ULL);
}

TEST_F(StartPosTest, ZobristMatchesRecomputed) {
    EXPECT_EQ(pos.zobrist_key(), pos.recompute_zobrist());
}

TEST_F(StartPosTest, DifferentFENDifferentHash) {
    Position pos2;
    pos2.set_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    EXPECT_NE(pos.zobrist_key(), pos2.zobrist_key());
}

// ── FEN round-trip ──────────────────────────────────────────────────────────

TEST_F(StartPosTest, FENRoundTrip) {
    std::string fen = pos.to_fen();
    EXPECT_EQ(fen, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

TEST(FENTest, AfterE4) {
    Position pos;
    std::string fen = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1";
    EXPECT_TRUE(pos.set_fen(fen));
    EXPECT_EQ(pos.to_fen(), fen);
    EXPECT_TRUE(pos.is_consistent());
    EXPECT_EQ(pos.side_to_move(), BLACK);
    EXPECT_EQ(pos.ep_square(), SQ_E3);
    EXPECT_EQ(pos.piece_on(SQ_E4), W_PAWN);
    EXPECT_EQ(pos.piece_on(SQ_E2), NO_PIECE);
}

TEST(FENTest, MiddleGame) {
    Position pos;
    std::string fen = "r1bqkb1r/pppppppp/2n2n2/8/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3";
    EXPECT_TRUE(pos.set_fen(fen));
    EXPECT_EQ(pos.to_fen(), fen);
    EXPECT_TRUE(pos.is_consistent());
    EXPECT_EQ(pos.halfmove_clock(), 2);
    EXPECT_EQ(pos.fullmove_number(), 3);
}

TEST(FENTest, NoCastling) {
    Position pos;
    std::string fen = "r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w - - 0 1";
    EXPECT_TRUE(pos.set_fen(fen));
    EXPECT_EQ(pos.castling_rights(), NO_CASTLING);
    EXPECT_EQ(pos.to_fen(), fen);
    EXPECT_TRUE(pos.is_consistent());
}

TEST(FENTest, PartialCastling) {
    Position pos;
    std::string fen = "r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w Kq - 0 1";
    EXPECT_TRUE(pos.set_fen(fen));
    EXPECT_EQ(pos.castling_rights(), static_cast<CastlingRights>(WHITE_OO | BLACK_OOO));
    EXPECT_EQ(pos.to_fen(), fen);
    EXPECT_TRUE(pos.is_consistent());
}

TEST(FENTest, BlackToMove) {
    Position pos;
    std::string fen = "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1";
    EXPECT_TRUE(pos.set_fen(fen));
    EXPECT_EQ(pos.side_to_move(), BLACK);
    EXPECT_TRUE(pos.is_consistent());
}

TEST(FENTest, EndgameKPK) {
    Position pos;
    std::string fen = "8/8/8/8/8/3K4/4P3/4k3 w - - 0 1";
    EXPECT_TRUE(pos.set_fen(fen));
    EXPECT_EQ(pos.piece_count(WHITE, PAWN), 1);
    EXPECT_EQ(pos.piece_count(WHITE, KING), 1);
    EXPECT_EQ(pos.piece_count(BLACK, KING), 1);
    EXPECT_EQ(popcount(pos.all_pieces()), 3);
    EXPECT_TRUE(pos.is_consistent());
    EXPECT_EQ(pos.to_fen(), fen);
}

// ── Invalid FEN rejection ───────────────────────────────────────────────────

TEST(FENTest, RejectEmpty) {
    Position pos;
    EXPECT_FALSE(pos.set_fen(""));
}

TEST(FENTest, RejectInvalidPiece) {
    Position pos;
    EXPECT_FALSE(pos.set_fen("xnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"));
}

TEST(FENTest, RejectBadSide) {
    Position pos;
    EXPECT_FALSE(pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1"));
}

// ── put_piece / remove_piece ────────────────────────────────────────────────

TEST(PositionModTest, PutAndRemove) {
    Position pos;
    pos.set_fen("8/8/8/8/8/8/8/4K2k w - - 0 1");  // minimal valid position

    EXPECT_EQ(pos.piece_on(SQ_D4), NO_PIECE);

    pos.put_piece(W_KNIGHT, SQ_D4);
    EXPECT_EQ(pos.piece_on(SQ_D4), W_KNIGHT);
    EXPECT_EQ(pos.piece_count(WHITE, KNIGHT), 1);
    EXPECT_NE(pos.pieces(WHITE, KNIGHT) & square_bb(SQ_D4), BB_EMPTY);
    EXPECT_TRUE(pos.is_consistent());

    uint64_t key_with = pos.zobrist_key();

    pos.remove_piece(SQ_D4);
    EXPECT_EQ(pos.piece_on(SQ_D4), NO_PIECE);
    EXPECT_EQ(pos.piece_count(WHITE, KNIGHT), 0);
    EXPECT_TRUE(pos.is_consistent());

    // Zobrist should change after add/remove
    EXPECT_NE(pos.zobrist_key(), key_with);
}

// ── Debug print ─────────────────────────────────────────────────────────────

TEST_F(StartPosTest, PrintContainsExpectedContent) {
    std::string output = pos.print_string();
    // Should contain rank numbers, file letters, piece chars
    EXPECT_NE(output.find("R N B Q K B N R"), std::string::npos);
    EXPECT_NE(output.find("P P P P P P P P"), std::string::npos);
    EXPECT_NE(output.find("p p p p p p p p"), std::string::npos);
    EXPECT_NE(output.find("r n b q k b n r"), std::string::npos);
    EXPECT_NE(output.find("White"), std::string::npos);
    EXPECT_NE(output.find("KQkq"), std::string::npos);
}

// ── Multiple FEN loads: verify clean state reset ────────────────────────────

TEST(FENTest, ReloadCleansState) {
    Position pos;
    pos.set_startpos();
    uint64_t key1 = pos.zobrist_key();

    // Load something different
    pos.set_fen("8/8/8/8/8/8/8/4K2k w - - 0 1");
    EXPECT_NE(pos.zobrist_key(), key1);

    // Reload start position
    pos.set_startpos();
    EXPECT_EQ(pos.zobrist_key(), key1);
    EXPECT_TRUE(pos.is_consistent());
}

// ── Zobrist: same position from different parse paths yields same key ────────

TEST(ZobristTest, IdenticalPositionsSameKey) {
    Position pos1, pos2;
    pos1.set_startpos();
    pos2.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    EXPECT_EQ(pos1.zobrist_key(), pos2.zobrist_key());
}

TEST(ZobristTest, SideToMoveAffectsKey) {
    Position pos1, pos2;
    pos1.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    pos2.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1");
    EXPECT_NE(pos1.zobrist_key(), pos2.zobrist_key());
}

TEST(ZobristTest, CastlingAffectsKey) {
    Position pos1, pos2;
    pos1.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    pos2.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w Kq - 0 1");
    EXPECT_NE(pos1.zobrist_key(), pos2.zobrist_key());
}

TEST(ZobristTest, EPAffectsKey) {
    Position pos1, pos2;
    pos1.set_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    pos2.set_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    EXPECT_NE(pos1.zobrist_key(), pos2.zobrist_key());
}
