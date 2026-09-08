// ============================================================================
// test_uci.cpp — Unit tests for Phase 12: UCI Protocol Implementation
// ============================================================================
// Tests:
//   - Square parsing and coordinate conversion (e.g. SQ_E4 <-> "e4")
//   - UCI move formatting (normal moves, promotions to Q/R/B/N)
//   - UCI move parsing (valid moves, promotions, illegal moves)
//   - Protocol handshake: 'uci' -> 'uciok', 'isready' -> 'readyok'
//   - Game state commands: 'ucinewgame', 'position startpos moves ...'
//   - FEN position loading with moves: 'position fen ... moves ...'
//   - Options: 'setoption name Hash value 32'
//   - Search command: 'go depth 1', 'go movetime 50', clock-based search
//   - Robustness against malformed commands
// ============================================================================

#include <gtest/gtest.h>
#include "uci/uci.hpp"
#include "search/tt.hpp"

#include <sstream>

using namespace chess;

// ── 1. Coordinate & Move String Conversions (docs/16 §8) ────────────────────

TEST(UCITest, SquareConversion) {
    EXPECT_EQ(square_to_string(SQ_E4), "e4");
    EXPECT_EQ(square_to_string(SQ_A1), "a1");
    EXPECT_EQ(square_to_string(SQ_H8), "h8");

    EXPECT_EQ(parse_square("e4"), SQ_E4);
    EXPECT_EQ(parse_square("a1"), SQ_A1);
    EXPECT_EQ(parse_square("h8"), SQ_H8);
    EXPECT_EQ(parse_square("z9"), SQ_NONE);
    EXPECT_EQ(parse_square(""), SQ_NONE);
}

TEST(UCITest, MoveFormatting) {
    // Normal move
    Move m_quiet(SQ_E2, SQ_E4, MF_DOUBLE_PAWN_PUSH);
    EXPECT_EQ(move_to_uci(m_quiet), "e2e4");

    // Capture
    Move m_cap(SQ_E4, SQ_D5, MF_CAPTURE);
    EXPECT_EQ(move_to_uci(m_cap), "e4d5");

    // Promotions
    Move m_q_promo(SQ_A7, SQ_A8, MF_QUEEN_PROMO);
    EXPECT_EQ(move_to_uci(m_q_promo), "a7a8q");

    Move m_n_promo(SQ_B7, SQ_B8, MF_KNIGHT_PROMO);
    EXPECT_EQ(move_to_uci(m_n_promo), "b7b8n");

    Move m_r_promo(SQ_C7, SQ_C8, MF_ROOK_PROMO);
    EXPECT_EQ(move_to_uci(m_r_promo), "c7c8r");

    Move m_b_promo(SQ_D7, SQ_D8, MF_BISHOP_PROMO);
    EXPECT_EQ(move_to_uci(m_b_promo), "d7d8b");

    // None move
    EXPECT_EQ(move_to_uci(Move::none()), "0000");
}

TEST(UCITest, MoveParsing) {
    Position pos;
    pos.set_fen(START_FEN);

    Move m = parse_uci_move(pos, "e2e4");
    EXPECT_FALSE(m.is_none());
    EXPECT_EQ(m.from(), SQ_E2);
    EXPECT_EQ(m.to(), SQ_E4);

    // Illegal move
    Move bad = parse_uci_move(pos, "e2e5");
    EXPECT_TRUE(bad.is_none());

    // Promotion parsing
    Position promo_pos;
    promo_pos.set_fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");

    Move q_promo = parse_uci_move(promo_pos, "a7a8q");
    EXPECT_FALSE(q_promo.is_none());
    EXPECT_TRUE(q_promo.is_promotion());
    EXPECT_EQ(q_promo.promotion_piece_type(), QUEEN);

    Move n_promo = parse_uci_move(promo_pos, "a7a8n");
    EXPECT_FALSE(n_promo.is_none());
    EXPECT_TRUE(n_promo.is_promotion());
    EXPECT_EQ(n_promo.promotion_piece_type(), KNIGHT);
}

// ── 2. Protocol Handshake (docs/16 §4, §5) ─────────────────────────────────

TEST(UCITest, HandshakeUCI) {
    std::stringstream out;
    UCIEngine engine(out);

    bool cont = engine.process_command("uci");
    EXPECT_TRUE(cont);

    std::string response = out.str();
    EXPECT_NE(response.find("id name ChessBot"), std::string::npos);
    EXPECT_NE(response.find("id author DeepMind Pair"), std::string::npos);
    EXPECT_NE(response.find("option name Hash"), std::string::npos);
    EXPECT_NE(response.find("uciok"), std::string::npos);
}

TEST(UCITest, HandshakeIsReady) {
    std::stringstream out;
    UCIEngine engine(out);

    bool cont = engine.process_command("isready");
    EXPECT_TRUE(cont);

    std::string response = out.str();
    EXPECT_NE(response.find("readyok"), std::string::npos);
}

TEST(UCITest, QuitCommand) {
    std::stringstream out;
    UCIEngine engine(out);

    bool cont = engine.process_command("quit");
    EXPECT_FALSE(cont);
}

// ── 3. Position & Game Setup (docs/16 §6, §7) ───────────────────────────────

TEST(UCITest, PositionStartposAndMoves) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("position startpos moves e2e4 e7e5 g1f3 b8c6");

    // Board should reflect 1. e4 e5 2. Nf3 Nc6
    EXPECT_EQ(engine.position().side_to_move(), WHITE);
    EXPECT_EQ(engine.position().piece_on(SQ_E4), W_PAWN);
    EXPECT_EQ(engine.position().piece_on(SQ_E5), B_PAWN);
    EXPECT_EQ(engine.position().piece_on(SQ_F3), W_KNIGHT);
    EXPECT_EQ(engine.position().piece_on(SQ_C6), B_KNIGHT);
}

TEST(UCITest, PositionFENAndMoves) {
    std::stringstream out;
    UCIEngine engine(out);

    // Kiwipete FEN
    std::string fen = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    engine.process_command("position fen " + fen + " moves e5f7");

    // White Knight moved from e5 to f7
    EXPECT_EQ(engine.position().side_to_move(), BLACK);
    EXPECT_EQ(engine.position().piece_on(SQ_F7), W_KNIGHT);
}

TEST(UCITest, UCINewGameResetsPosition) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("position startpos moves e2e4");
    EXPECT_EQ(engine.position().side_to_move(), BLACK);

    engine.process_command("ucinewgame");
    EXPECT_EQ(engine.position().side_to_move(), WHITE);
    EXPECT_EQ(engine.position().to_fen(), START_FEN);
}

// ── 4. Options Configuration (docs/16 §4) ───────────────────────────────────

TEST(UCITest, SetOptionHash) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("setoption name Hash value 32");
    EXPECT_EQ(get_global_tt().size_mb(), 32u);

    // Restore to default 16
    engine.process_command("setoption name Hash value 16");
    EXPECT_EQ(get_global_tt().size_mb(), 16u);
}

TEST(UCITest, SetOptionThreadsClamping) {
    std::stringstream out;
    UCIEngine engine(out);

    EXPECT_EQ(engine.threads(), 1);

    // Requesting 8 threads should be safely clamped to 2 (Mac hardware protection)
    engine.process_command("setoption name Threads value 8");
    EXPECT_EQ(engine.threads(), 2);

    // Requesting 0 threads should be safely clamped to 1
    engine.process_command("setoption name Threads value 0");
    EXPECT_EQ(engine.threads(), 1);
}

TEST(UCITest, InstantForcedMoveSingleLegal) {
    std::stringstream out;
    UCIEngine engine(out);

    // In this position, White only has Ka1xb2 as the legal move
    engine.process_command("position fen k7/8/8/8/8/8/1r6/K7 w - - 0 1");
    engine.process_command("go depth 8");

    std::string response = out.str();
    EXPECT_NE(response.find("bestmove a1b2"), std::string::npos);
}

// ── 5. Search Execution (docs/16 §9–§16) ────────────────────────────────────

TEST(UCITest, GoDepthSearchEmitsBestmove) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("position startpos");
    engine.process_command("go depth 2");

    std::string response = out.str();
    EXPECT_NE(response.find("info depth 2"), std::string::npos);
    EXPECT_NE(response.find("bestmove "), std::string::npos);
}

TEST(UCITest, GoMoveTimeSearchEmitsBestmove) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("position startpos");
    engine.process_command("go movetime 50");

    std::string response = out.str();
    EXPECT_NE(response.find("bestmove "), std::string::npos);
}

TEST(UCITest, ClockBasedSearch) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("position startpos");
    engine.process_command("go wtime 5000 btime 5000 winc 50 binc 50");

    std::string response = out.str();
    EXPECT_NE(response.find("bestmove "), std::string::npos);
}

// ── 6. Robustness & Diagnostics (docs/16 §17) ───────────────────────────────

TEST(UCITest, MalformedCommandsDoNotCrash) {
    std::stringstream out;
    UCIEngine engine(out);

    EXPECT_NO_THROW(engine.process_command(""));
    EXPECT_NO_THROW(engine.process_command("   "));
    EXPECT_NO_THROW(engine.process_command("gibberish foo bar"));
    EXPECT_NO_THROW(engine.process_command("position invalid_arg"));
    EXPECT_NO_THROW(engine.process_command("position startpos moves z9z9 invalid_move"));
    EXPECT_NO_THROW(engine.process_command("go invalid_param"));
}

TEST(UCITest, DisplayCommand) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("d");
    std::string response = out.str();
    EXPECT_NE(response.find("FEN: "), std::string::npos);
}

// ── 7. Full Local Game & Time Management (docs/17 Phase 13 Exit) ───────────

TEST(UCITest, FullLocalUCIGame) {
    // Phase 13 Exit Criterion: Full local UCI game works end-to-end
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("uci");
    engine.process_command("ucinewgame");
    engine.process_command("isready");

    std::string moves_played;
    for (int ply = 0; ply < 20; ++ply) {
        out.str("");
        out.clear();
        std::string pos_cmd = "position startpos";
        if (!moves_played.empty()) pos_cmd += " moves " + moves_played;
        engine.process_command(pos_cmd);
        engine.process_command("go depth 2");

        std::string resp = out.str();
        size_t bm_pos = resp.find("bestmove ");
        ASSERT_NE(bm_pos, std::string::npos);
        std::string best_move = resp.substr(bm_pos + 9);
        // Trim newline and whitespace
        size_t end_pos = best_move.find_first_of(" \r\n");
        if (end_pos != std::string::npos) {
            best_move = best_move.substr(0, end_pos);
        }
        ASSERT_FALSE(best_move.empty());
        if (!moves_played.empty()) moves_played += " ";
        moves_played += best_move;
    }

    EXPECT_GE(engine.position().fullmove_number(), 10u);
    EXPECT_TRUE(engine.position().is_consistent());
}

TEST(UCITest, StreamingInfoIncludesPVAndNPS) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("position startpos");
    engine.process_command("go depth 3");

    std::string resp = out.str();
    EXPECT_NE(resp.find("info depth 1"), std::string::npos);
    EXPECT_NE(resp.find("info depth 2"), std::string::npos);
    EXPECT_NE(resp.find("info depth 3"), std::string::npos);
    EXPECT_NE(resp.find("score cp "), std::string::npos);
    EXPECT_NE(resp.find("nps "), std::string::npos);
    EXPECT_NE(resp.find("pv "), std::string::npos);
    EXPECT_NE(resp.find("bestmove "), std::string::npos);
}

TEST(UCITest, MovesToGoTimeAllocation) {
    std::stringstream out;
    UCIEngine engine(out);

    engine.process_command("position startpos");
    // With 1000ms left and 10 moves to go, budget should be ~100ms
    engine.process_command("go wtime 1000 btime 1000 movestogo 10");

    std::string resp = out.str();
    EXPECT_NE(resp.find("bestmove "), std::string::npos);
}
