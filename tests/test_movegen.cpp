// ============================================================================
// test_movegen.cpp — Unit tests for Phase 4: Make/Unmake + Move Generation
// ============================================================================
// Tests: make/unmake reversibility for all move types, move generation
// correctness via perft on standard test positions.
// ============================================================================

#include <gtest/gtest.h>
#include "board/position.hpp"
#include "board/movegen.hpp"
#include "board/bitboard.hpp"

using namespace chess;

// ─────────────────────────────────────────────────────────────────────────────
// Make/Unmake reversibility tests
// ─────────────────────────────────────────────────────────────────────────────

class MakeUnmakeTest : public ::testing::Test {
protected:
    Position pos;

    // Helper: verify make/unmake round-trip preserves all state
    void verify_round_trip(Move m) {
        auto fen_before = pos.to_fen();
        auto key_before = pos.zobrist_key();

        pos.make_move(m);
        // Position should be different after make
        EXPECT_NE(pos.to_fen(), fen_before) << "Make didn't change position";
        EXPECT_TRUE(pos.is_consistent()) << "Inconsistent after make";
        EXPECT_EQ(pos.zobrist_key(), pos.recompute_zobrist())
            << "Zobrist mismatch after make";

        pos.unmake_move(m);
        EXPECT_EQ(pos.to_fen(), fen_before)
            << "Unmake didn't restore FEN";
        EXPECT_EQ(pos.zobrist_key(), key_before)
            << "Unmake didn't restore Zobrist";
        EXPECT_TRUE(pos.is_consistent())
            << "Inconsistent after unmake";
    }
};

TEST_F(MakeUnmakeTest, QuietPawnPush) {
    pos.set_startpos();
    Move m(SQ_E2, SQ_E3, MF_QUIET);
    verify_round_trip(m);
}

TEST_F(MakeUnmakeTest, DoublePawnPush) {
    pos.set_startpos();
    Move m(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    verify_round_trip(m);

    // Verify EP square is set after make
    pos.make_move(m);
    EXPECT_EQ(pos.ep_square(), SQ_E3);
    pos.unmake_move(m);
    EXPECT_EQ(pos.ep_square(), SQ_NONE);
}

TEST_F(MakeUnmakeTest, QuietKnightMove) {
    pos.set_startpos();
    Move m(SQ_G1, SQ_F3, MF_QUIET);
    verify_round_trip(m);
}

TEST_F(MakeUnmakeTest, NormalCapture) {
    pos.set_fen("rnbqkbnr/ppp1pppp/8/3p4/4P3/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 2");
    Move m(SQ_E4, SQ_D5, MF_CAPTURE);
    verify_round_trip(m);

    // After make, d5 should be white pawn, e4 empty
    pos.make_move(m);
    EXPECT_EQ(pos.piece_on(SQ_D5), W_PAWN);
    EXPECT_EQ(pos.piece_on(SQ_E4), NO_PIECE);
    pos.unmake_move(m);
}

TEST_F(MakeUnmakeTest, EnPassantCapture) {
    // After 1.e4 d5 2.e5 f5 → white can play exf6 e.p.
    pos.set_fen("rnbqkbnr/ppppp1pp/8/4Pp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3");
    Move m(SQ_E5, SQ_F6, MF_EP_CAPTURE);
    verify_round_trip(m);

    // After make, f5 should be empty (captured pawn removed), e5 empty, f6 has white pawn
    pos.make_move(m);
    EXPECT_EQ(pos.piece_on(SQ_F6), W_PAWN);
    EXPECT_EQ(pos.piece_on(SQ_E5), NO_PIECE);
    EXPECT_EQ(pos.piece_on(SQ_F5), NO_PIECE);  // captured pawn removed
    pos.unmake_move(m);
    EXPECT_EQ(pos.piece_on(SQ_F5), B_PAWN);   // restored
    EXPECT_EQ(pos.piece_on(SQ_E5), W_PAWN);   // restored
}

TEST_F(MakeUnmakeTest, KingsideCastling) {
    pos.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    Move m(SQ_E1, SQ_G1, MF_KING_CASTLE);
    verify_round_trip(m);

    pos.make_move(m);
    EXPECT_EQ(pos.piece_on(SQ_G1), W_KING);
    EXPECT_EQ(pos.piece_on(SQ_F1), W_ROOK);
    EXPECT_EQ(pos.piece_on(SQ_E1), NO_PIECE);
    EXPECT_EQ(pos.piece_on(SQ_H1), NO_PIECE);
    // Castling rights should lose WHITE_OO and WHITE_OOO
    EXPECT_EQ(pos.castling_rights() & WHITE_BOTH, NO_CASTLING);
    pos.unmake_move(m);
}

TEST_F(MakeUnmakeTest, QueensideCastling) {
    pos.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    Move m(SQ_E1, SQ_C1, MF_QUEEN_CASTLE);
    verify_round_trip(m);

    pos.make_move(m);
    EXPECT_EQ(pos.piece_on(SQ_C1), W_KING);
    EXPECT_EQ(pos.piece_on(SQ_D1), W_ROOK);
    EXPECT_EQ(pos.piece_on(SQ_E1), NO_PIECE);
    EXPECT_EQ(pos.piece_on(SQ_A1), NO_PIECE);
    pos.unmake_move(m);
}

TEST_F(MakeUnmakeTest, BlackKingsideCastling) {
    pos.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R b KQkq - 0 1");
    Move m(SQ_E8, SQ_G8, MF_KING_CASTLE);
    verify_round_trip(m);
}

TEST_F(MakeUnmakeTest, QueenPromotion) {
    pos.set_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");
    Move m(SQ_A7, SQ_A8, MF_QUEEN_PROMO);
    verify_round_trip(m);

    pos.make_move(m);
    EXPECT_EQ(pos.piece_on(SQ_A8), W_QUEEN);
    EXPECT_EQ(pos.piece_on(SQ_A7), NO_PIECE);
    pos.unmake_move(m);
    EXPECT_EQ(pos.piece_on(SQ_A7), W_PAWN);
}

TEST_F(MakeUnmakeTest, KnightPromotionCapture) {
    pos.set_fen("1n2k3/P7/8/8/8/8/8/4K3 w - - 0 1");
    Move m(SQ_A7, SQ_B8, MF_KNIGHT_PROMO_CAP);
    verify_round_trip(m);

    pos.make_move(m);
    EXPECT_EQ(pos.piece_on(SQ_B8), W_KNIGHT);
    EXPECT_EQ(pos.piece_on(SQ_A7), NO_PIECE);
    pos.unmake_move(m);
    EXPECT_EQ(pos.piece_on(SQ_A7), W_PAWN);
    EXPECT_EQ(pos.piece_on(SQ_B8), B_KNIGHT);
}

TEST_F(MakeUnmakeTest, RookMoveRevokesKingsideCastling) {
    pos.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    Move m(SQ_H1, SQ_G1, MF_QUIET);  // Rook from h1
    verify_round_trip(m);

    pos.make_move(m);
    EXPECT_EQ(pos.castling_rights() & WHITE_OO, NO_CASTLING);
    EXPECT_NE(pos.castling_rights() & WHITE_OOO, NO_CASTLING);  // still has queenside
    pos.unmake_move(m);
    EXPECT_NE(pos.castling_rights() & WHITE_OO, NO_CASTLING);   // restored
}

TEST_F(MakeUnmakeTest, KingMoveRevokesAllCastling) {
    pos.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    Move m(SQ_E1, SQ_D1, MF_QUIET);
    verify_round_trip(m);

    pos.make_move(m);
    EXPECT_EQ(pos.castling_rights() & WHITE_BOTH, NO_CASTLING);
    pos.unmake_move(m);
}

TEST_F(MakeUnmakeTest, RookCapturedRevokesOpponentCastling) {
    // White captures black's h8 rook → black loses kingside castling
    pos.set_fen("r3k2r/pppppppp/8/8/8/7R/PPPPPPPP/4K3 w kq - 0 1");
    Move m(SQ_H3, SQ_H8, MF_CAPTURE);
    verify_round_trip(m);

    pos.make_move(m);
    EXPECT_EQ(pos.castling_rights() & BLACK_OO, NO_CASTLING);
    pos.unmake_move(m);
    EXPECT_NE(pos.castling_rights() & BLACK_OO, NO_CASTLING);
}

TEST_F(MakeUnmakeTest, HalfmoveClockResets) {
    pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 5 10");

    // Pawn move resets clock
    Move m(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    pos.make_move(m);
    EXPECT_EQ(pos.halfmove_clock(), 0);
    pos.unmake_move(m);
    EXPECT_EQ(pos.halfmove_clock(), 5);

    // Knight move increments clock
    Move m2(SQ_G1, SQ_F3, MF_QUIET);
    pos.make_move(m2);
    EXPECT_EQ(pos.halfmove_clock(), 6);
    pos.unmake_move(m2);
}

TEST_F(MakeUnmakeTest, FullmoveNumber) {
    pos.set_startpos();

    // After white's move, fullmove stays 1
    Move m1(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    pos.make_move(m1);
    EXPECT_EQ(pos.fullmove_number(), 1);

    // After black's move, fullmove increments to 2
    Move m2(SQ_E7, SQ_E5, MF_DOUBLE_PAWN_PUSH);
    pos.make_move(m2);
    EXPECT_EQ(pos.fullmove_number(), 2);

    pos.unmake_move(m2);
    EXPECT_EQ(pos.fullmove_number(), 1);
    pos.unmake_move(m1);
    EXPECT_EQ(pos.fullmove_number(), 1);
}

// ─────────────────────────────────────────────────────────────────────────────
// Move generation basic tests
// ─────────────────────────────────────────────────────────────────────────────

TEST(MoveGenTest, StartPositionMoveCount) {
    Position pos;
    pos.set_startpos();
    MoveList moves;
    generate_legal_moves(pos, moves);
    // Starting position has exactly 20 legal moves
    EXPECT_EQ(moves.size(), 20u);
}

TEST(MoveGenTest, StartPositionNoCaptures) {
    Position pos;
    pos.set_startpos();
    MoveList captures;
    generate_legal_captures(pos, captures);
    EXPECT_EQ(captures.size(), 0u);
}

TEST(MoveGenTest, CastlingAvailableWhenLegal) {
    Position pos;
    pos.set_fen("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1");
    MoveList moves;
    generate_legal_moves(pos, moves);

    // Should include both castling moves
    bool has_oo = false, has_ooo = false;
    for (auto m : moves) {
        if (m.flags() == MF_KING_CASTLE) has_oo = true;
        if (m.flags() == MF_QUEEN_CASTLE) has_ooo = true;
    }
    EXPECT_TRUE(has_oo) << "Missing kingside castling";
    EXPECT_TRUE(has_ooo) << "Missing queenside castling";
}

TEST(MoveGenTest, NoCastlingInCheck) {
    Position pos;
    // King on e1 in check from e8 rook — no castling
    pos.set_fen("4r2k/8/8/8/8/8/8/R3K2R w KQ - 0 1");
    MoveList moves;
    generate_legal_moves(pos, moves);

    for (auto m : moves) {
        EXPECT_FALSE(m.is_castle()) << "Castling generated while in check";
    }
}

TEST(MoveGenTest, NoCastlingThroughCheck) {
    Position pos;
    // Black rook on f8 attacks f1 → can't castle kingside (king passes through f1)
    pos.set_fen("5r1k/8/8/8/8/8/8/R3K2R w KQ - 0 1");
    MoveList moves;
    generate_legal_moves(pos, moves);

    for (auto m : moves) {
        if (m.flags() == MF_KING_CASTLE) {
            FAIL() << "Kingside castling generated through attacked f1";
        }
    }
}

TEST(MoveGenTest, CheckmateNoMoves) {
    Position pos;
    // Scholar's mate: white mated
    pos.set_fen("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
    MoveList moves;
    generate_legal_moves(pos, moves);
    EXPECT_EQ(moves.size(), 0u);
}

TEST(MoveGenTest, StalemateNoMoves) {
    Position pos;
    // Stalemate: black king on a8, white queen on b6, white king on c8
    // Actually let's use a known stalemate: Ka1 vs Qb3 Kc1 with black to move
    pos.set_fen("8/8/8/8/8/8/1q6/K1k5 w - - 0 1");
    MoveList moves;
    generate_legal_moves(pos, moves);
    EXPECT_EQ(moves.size(), 0u);
}

TEST(MoveGenTest, PromotionMoves) {
    Position pos;
    // White pawn on a7, can promote to 4 pieces (no capture available)
    pos.set_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");
    MoveList moves;
    generate_legal_moves(pos, moves);

    int promo_count = 0;
    for (auto m : moves) {
        if (m.is_promotion()) ++promo_count;
    }
    EXPECT_EQ(promo_count, 4);  // Q, R, B, N promotions
}

TEST(MoveGenTest, EnPassantGenerated) {
    Position pos;
    pos.set_fen("rnbqkbnr/ppppp1pp/8/4Pp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3");
    MoveList moves;
    generate_legal_moves(pos, moves);

    bool has_ep = false;
    for (auto m : moves) {
        if (m.is_en_passant()) has_ep = true;
    }
    EXPECT_TRUE(has_ep) << "En passant not generated";
}

// ─────────────────────────────────────────────────────────────────────────────
// Perft tests (the gold standard for move generation correctness)
// Reference: https://www.chessprogramming.org/Perft_Results
// ─────────────────────────────────────────────────────────────────────────────

class PerftTest : public ::testing::Test {
protected:
    Position pos;
};

// ── Initial position ────────────────────────────────────────────────────────

TEST_F(PerftTest, StartPos_Depth1) {
    pos.set_startpos();
    EXPECT_EQ(perft(pos, 1), 20u);
}

TEST_F(PerftTest, StartPos_Depth2) {
    pos.set_startpos();
    EXPECT_EQ(perft(pos, 2), 400u);
}

TEST_F(PerftTest, StartPos_Depth3) {
    pos.set_startpos();
    EXPECT_EQ(perft(pos, 3), 8902u);
}

TEST_F(PerftTest, StartPos_Depth4) {
    pos.set_startpos();
    EXPECT_EQ(perft(pos, 4), 197281u);
}

TEST_F(PerftTest, StartPos_Depth5) {
    pos.set_startpos();
    EXPECT_EQ(perft(pos, 5), 4865609u);
}

// ── Kiwipete (famous tricky position) ───────────────────────────────────────
// FEN: r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -

TEST_F(PerftTest, Kiwipete_Depth1) {
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    EXPECT_EQ(perft(pos, 1), 48u);
}

TEST_F(PerftTest, Kiwipete_Depth2) {
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    EXPECT_EQ(perft(pos, 2), 2039u);
}

TEST_F(PerftTest, Kiwipete_Depth3) {
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    EXPECT_EQ(perft(pos, 3), 97862u);
}

// ── Position 3 (endgame with promotions) ────────────────────────────────────
// FEN: 8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - -

TEST_F(PerftTest, Pos3_Depth1) {
    pos.set_fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    EXPECT_EQ(perft(pos, 1), 14u);
}

TEST_F(PerftTest, Pos3_Depth2) {
    pos.set_fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    EXPECT_EQ(perft(pos, 2), 191u);
}

TEST_F(PerftTest, Pos3_Depth3) {
    pos.set_fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    EXPECT_EQ(perft(pos, 3), 2812u);
}

TEST_F(PerftTest, Pos3_Depth4) {
    pos.set_fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
    EXPECT_EQ(perft(pos, 4), 43238u);
}

// ── Position 4 (complex middlegame) ─────────────────────────────────────────
// FEN: r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq -

TEST_F(PerftTest, Pos4_Depth1) {
    pos.set_fen("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
    EXPECT_EQ(perft(pos, 1), 6u);
}

TEST_F(PerftTest, Pos4_Depth2) {
    pos.set_fen("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
    EXPECT_EQ(perft(pos, 2), 264u);
}

TEST_F(PerftTest, Pos4_Depth3) {
    pos.set_fen("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
    EXPECT_EQ(perft(pos, 3), 9467u);
}

// ── Position 5 ──────────────────────────────────────────────────────────────
// FEN: rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ -

TEST_F(PerftTest, Pos5_Depth1) {
    pos.set_fen("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
    EXPECT_EQ(perft(pos, 1), 44u);
}

TEST_F(PerftTest, Pos5_Depth2) {
    pos.set_fen("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
    EXPECT_EQ(perft(pos, 2), 1486u);
}

TEST_F(PerftTest, Pos5_Depth3) {
    pos.set_fen("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
    EXPECT_EQ(perft(pos, 3), 62379u);
}

// ─────────────────────────────────────────────────────────────────────────────
// Bulk make/unmake stress test
// ─────────────────────────────────────────────────────────────────────────────

TEST(MakeUnmakeStress, AllLegalMovesFromStartPos) {
    Position pos;
    pos.set_startpos();
    std::string fen_before = pos.to_fen();
    uint64_t key_before = pos.zobrist_key();

    MoveList moves;
    generate_legal_moves(pos, moves);

    for (auto m : moves) {
        pos.make_move(m);
        EXPECT_TRUE(pos.is_consistent());
        EXPECT_EQ(pos.zobrist_key(), pos.recompute_zobrist());
        pos.unmake_move(m);
        EXPECT_EQ(pos.to_fen(), fen_before);
        EXPECT_EQ(pos.zobrist_key(), key_before);
    }
}

TEST(MakeUnmakeStress, AllLegalMovesKiwipete) {
    Position pos;
    pos.set_fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
    std::string fen_before = pos.to_fen();
    uint64_t key_before = pos.zobrist_key();

    MoveList moves;
    generate_legal_moves(pos, moves);

    for (auto m : moves) {
        pos.make_move(m);
        EXPECT_TRUE(pos.is_consistent());
        EXPECT_EQ(pos.zobrist_key(), pos.recompute_zobrist());
        pos.unmake_move(m);
        EXPECT_EQ(pos.to_fen(), fen_before);
        EXPECT_EQ(pos.zobrist_key(), key_before);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 5 exit criteria: "Thousands of randomized make/unmake tests restore
// exact state." This test recursively makes every legal move from 6 diverse
// positions to depth 3, verifying FEN + Zobrist + consistency at EVERY node.
// ─────────────────────────────────────────────────────────────────────────────

namespace {
    int verify_make_unmake_recursive(Position& pos, int depth) {
        if (depth == 0) return 1;

        std::string fen_before = pos.to_fen();
        uint64_t key_before = pos.zobrist_key();
        int count = 0;

        MoveList moves;
        generate_legal_moves(pos, moves);

        for (auto m : moves) {
            pos.make_move(m);

            // Verify consistency after make
            EXPECT_TRUE(pos.is_consistent())
                << "Inconsistent after make from " << fen_before;
            EXPECT_EQ(pos.zobrist_key(), pos.recompute_zobrist())
                << "Zobrist mismatch after make from " << fen_before;

            count += verify_make_unmake_recursive(pos, depth - 1);

            pos.unmake_move(m);

            // Verify exact restoration after unmake
            EXPECT_EQ(pos.to_fen(), fen_before)
                << "FEN not restored after unmake";
            EXPECT_EQ(pos.zobrist_key(), key_before)
                << "Zobrist not restored after unmake";
        }
        return count;
    }
}

TEST(MakeUnmakeStress, DeepRecursiveVerification) {
    // 6 diverse positions covering all move types
    const char* fens[] = {
        // Start position (quiet moves, double pushes)
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        // Kiwipete (captures, castling, all piece types)
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        // Position 3 (endgame, promotions possible)
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        // Position 4 (promotion captures, castling)
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        // Position 5 (promotions in d-file)
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        // EP position (en passant captures)
        "rnbqkbnr/ppppp1pp/8/4Pp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3",
    };

    int total_nodes = 0;
    for (const char* fen : fens) {
        Position pos;
        pos.set_fen(fen);
        total_nodes += verify_make_unmake_recursive(pos, 3);
    }

    // Expect thousands of nodes verified
    EXPECT_GT(total_nodes, 5000)
        << "Not enough nodes tested: " << total_nodes;
}

// ─────────────────────────────────────────────────────────────────────────────
// Phase 6 exit criteria: "Known FEN positions load correctly and round-trip
// where expected." Explicit FEN round-trip for all standard perft positions.
// ─────────────────────────────────────────────────────────────────────────────

TEST(FENRoundTrip, AllPerftPositions) {
    const char* fens[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
        "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/3P1N1P/PPP1NPP1/R2Q1RK1 w - - 0 10",
    };

    for (const char* fen : fens) {
        Position pos;
        EXPECT_TRUE(pos.set_fen(fen)) << "Failed to parse: " << fen;
        EXPECT_EQ(pos.to_fen(), std::string(fen))
            << "FEN round-trip failed for: " << fen;
        EXPECT_TRUE(pos.is_consistent())
            << "Inconsistent after loading: " << fen;
        EXPECT_EQ(pos.zobrist_key(), pos.recompute_zobrist())
            << "Zobrist mismatch for: " << fen;
    }
}

TEST(FENRoundTrip, AfterMakeMoveStillRoundTrips) {
    // Load a position, make a move, verify the resulting FEN round-trips
    Position pos;
    pos.set_startpos();

    MoveList moves;
    generate_legal_moves(pos, moves);

    for (auto m : moves) {
        pos.make_move(m);
        std::string fen_after = pos.to_fen();

        // Load the generated FEN into a fresh position and compare
        Position pos2;
        EXPECT_TRUE(pos2.set_fen(fen_after));
        EXPECT_EQ(pos2.to_fen(), fen_after)
            << "FEN round-trip failed after make_move";
        EXPECT_EQ(pos2.zobrist_key(), pos.zobrist_key())
            << "Zobrist mismatch between make_move and set_fen";

        pos.unmake_move(m);
    }
}
