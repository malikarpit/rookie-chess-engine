// ============================================================================
// test_book.cpp — Unit tests for built-in master opening book
// ============================================================================

#include <gtest/gtest.h>
#include "search/book.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"
#include "uci/uci.hpp"

using namespace chess;

TEST(BookTest, StartposReturnsLegalOpeningMove) {
    Position pos;
    pos.set_startpos();

    Move book_move = get_book_move(pos);
    EXPECT_FALSE(book_move.is_none());

    MoveList legals;
    generate_legal_moves(pos, legals);
    bool found = false;
    for (Move m : legals) {
        if (m == book_move) {
            found = true;
            break;
        }
    }
    EXPECT_TRUE(found);
}

TEST(BookTest, RepertoireFollowsMasterLines) {
    Position pos;
    pos.set_startpos();

    // 1. e4
    Move e4 = parse_uci_move(pos, "e2e4");
    ASSERT_FALSE(e4.is_none());
    pos.make_move(e4);

    // Black against 1. e4
    Move black_move = get_book_move(pos);
    EXPECT_FALSE(black_move.is_none());

    MoveList legals;
    generate_legal_moves(pos, legals);
    bool found = false;
    for (Move m : legals) {
        if (m == black_move) {
            found = true;
            break;
        }
    }
    EXPECT_TRUE(found);
}

TEST(BookTest, OutOfBookReturnsNone) {
    Position pos;
    // An obscure / weird position that is certainly not in classical opening book
    pos.set_fen("rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2"); // normal
    Move weird = parse_uci_move(pos, "g1h3");
    ASSERT_FALSE(weird.is_none());
    pos.make_move(weird); // 2. Nh3 (not in book)
    Move weird2 = parse_uci_move(pos, "a7a5");
    ASSERT_FALSE(weird2.is_none());
    pos.make_move(weird2); // 2... a5
    Move weird3 = parse_uci_move(pos, "h1g1");
    ASSERT_FALSE(weird3.is_none());
    pos.make_move(weird3); // 3. Rg1

    Move book_move = get_book_move(pos);
    EXPECT_TRUE(book_move.is_none());
}

TEST(BookTest, RetiOpeningRespondsLegally) {
    Position pos;
    pos.set_startpos();
    // 1. Nf3 d5
    Move nf3 = parse_uci_move(pos, "g1f3");
    ASSERT_FALSE(nf3.is_none());
    pos.make_move(nf3);
    Move d5 = parse_uci_move(pos, "d7d5");
    ASSERT_FALSE(d5.is_none());
    pos.make_move(d5);

    // ChessBot should have a book move for White in 1. Nf3 d5
    Move book_move = get_book_move(pos);
    EXPECT_FALSE(book_move.is_none());

    // 2. e3
    Move e3 = parse_uci_move(pos, "e2e3");
    ASSERT_FALSE(e3.is_none());
    pos.make_move(e3);

    // ChessBot as Black against 1. Nf3 d5 2. e3 should play solid Nf6
    Move black_response = get_book_move(pos);
    EXPECT_FALSE(black_response.is_none());
    EXPECT_EQ(move_to_uci(black_response), "g8f6");
}

TEST(BookTest, RuyLopezExchangeReturnsF6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "e1g1"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f7f6");
}

TEST(BookTest, ItalianWingExpansionReturnsBb6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "a2a3", "g8f6", "b2b4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c5b6");
}

TEST(BookTest, RuyLopezBlackAlwaysPlaysA6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a7a6");
}

TEST(BookTest, CaroKannAdvanceVsBg4FollowsGMBook) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c6", "g1f3", "d7d5", "e4e5", "c8g4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d2d4");
}

TEST(BookTest, CaroKannExchangeVsBf4FollowsGMBook) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c6", "c2c3", "d7d5", "e4d5", "c6d5", "d2d4", "b8c6", "c1f4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g8f6");
}

TEST(BookTest, BalticDefense3Nf6ReturnsQa4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "g8f6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d1a4");
}

TEST(BookTest, RetiBlackVs2c4ReturnsC6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c6");
}

TEST(BookTest, NimzoRubinsteinVs4d5ReturnsNf3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "e2e3", "d7d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g1f3");
}

TEST(BookTest, EnglishVs2h6Bc5ReturnsBg2) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"c2c4", "e7e5", "b1c3", "h7h6", "g2g3", "f8c5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1g2");
}

TEST(BookTest, ClosedSicilian3Bb5ReturnsG6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c5", "b1c3", "b8c6", "f1b5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g7g6");
}

TEST(BookTest, ElephantGambit4Nd7ReturnsDxe5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "f8d6", "d2d4", "b8d7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d4e5");
}

TEST(BookTest, CaroKannAdvance4c3ReturnsE6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "c2c3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, RetiLarsen3b3ReturnsC5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "e2e3", "g8f6", "b2b3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c5");
}

TEST(BookTest, OpenSicilianAcceleratedDragonReturnsNxd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "g7g6", "d2d4", "c5d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f3d4");
}

TEST(BookTest, RuyLopezDeferredExchange6Qe2ReturnsBd6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "a4c6", "d7c6", "d1e2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f8d6");
}

TEST(BookTest, QGD3Be7ReturnsNf3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "f8e7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g1f3");
}

TEST(BookTest, SemiSlavMeran6Bxc4ReturnsNbd7) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "e2e3", "e7e6", "f1d3", "d5c4", "d3c4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8d7");
}

TEST(BookTest, RetiSlavExchangeReturnsCxd5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "c7c6", "c4d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c6d5");
}

TEST(BookTest, QueenPawn2Nf3ReturnsNf6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "g1f3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g8f6");
}

TEST(BookTest, RuyLopezMorphy8a4ReturnsA5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c4", "f8c5", "e1g1", "g8f6", "f1e1", "d7d6", "c2c3", "c8g4", "a2a4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a6a5");
}

TEST(BookTest, FrenchDefenseWhite3Nc3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b1c3");
}

TEST(BookTest, FrenchDefenseBlackTarrasch3c5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1d2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c5");
}

TEST(BookTest, OpenGameNc3G6White6Be3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "b1c3", "g7g6", "d2d4", "e5d4", "f3d4", "f8g7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c1e3");
}

TEST(BookTest, KingsIndianWhite4Nf3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "g8f6", "c2c4", "d7d6", "b1c3", "e7e5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g1f3");
}

TEST(BookTest, StartposDiversificationLegality) {
    Position pos;
    pos.set_startpos();
    std::unordered_map<std::string, int> move_counts;
    for (int i = 0; i < 100; ++i) {
        Move m = get_book_move(pos);
        EXPECT_FALSE(m.is_none());
        std::string uci = move_to_uci(m);
        EXPECT_TRUE(uci == "e2e4" || uci == "d2d4" || uci == "c2c4" || uci == "g1f3");
        move_counts[uci]++;
    }
    // Verify diversity across 100 draws
    EXPECT_GT(move_counts["e2e4"], 20);
    EXPECT_GT(move_counts["d2d4"], 10);
}

TEST(BookTest, ViennaGame3d4ReturnsExd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "b1c3", "g8f6", "d2d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e5d4");
}

TEST(BookTest, FrenchAdvance5c3ReturnsNge7) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "g1f3", "d7d5", "e4e5", "c7c5", "b1a3", "b8c6", "c2c3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g8e7");
}

TEST(BookTest, Sicilian3Nf3Nf64d4ReturnsCxd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c5", "b1c3", "b8c6", "g1f3", "g8f6", "d2d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c5d4");
}

TEST(BookTest, RetiAccepted3e3E6ReturnsBxc4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "e7e6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1c4");
}

TEST(BookTest, SlavAccepted6a4ReturnsB4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "e2e3", "b7b5", "a2a4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b5b4");
}

TEST(BookTest, English4Nf3H6ReturnsBg2) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"c2c4", "e7e5", "b1c3", "b8c6", "g2g3", "g8f6", "g1f3", "h7h6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1g2");
}

TEST(BookTest, ItalianTwoKnightsReturnsD3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d2d3");
}

TEST(BookTest, QPSlav2e33c4ReturnsC6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "e2e3", "g8f6", "c2c4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c6");
}

TEST(BookTest, FrenchWinawer4c5ReturnsA3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4", "e4e5", "c7c5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a2a3");
}

TEST(BookTest, OpenGameBlackFaces2Nf3ReturnsNc6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8c6");
}

TEST(BookTest, SlavBlackPlays5Qb6WhiteReturnsQb3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "g8f6", "d2d4", "d7d5", "c2c4", "c7c6", "b1c3", "g7g6", "c1f4", "d8b6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d1b3");
}

TEST(BookTest, FrenchClassical5exd5ReturnsExd5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "c1g5", "f8e7", "e4d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e6d5");
}

TEST(BookTest, RetiBenoni3e3C5ReturnsExd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "d5d4", "e2e3", "c7c5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e3d4");
}

TEST(BookTest, SlavBlackFaces4Qb3ReturnsE6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "d1b3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, LondonWhitePlays4Nc3ReturnsA6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "b1c3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a7a6");
}

TEST(BookTest, RuyLopezExchange5a4ReturnsF6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "a2a4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f7f6");
}

TEST(BookTest, Gruenfeld4cxd5ReturnsNxd5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "g8f6", "c2c4", "g7g6", "g1f3", "d7d5", "c4d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f6d5");
}

TEST(BookTest, StaffordGambit3Nc6ReturnsNxc6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "b8c6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e5c6");
}

TEST(BookTest, RuyLopezWhitePlays4Ba4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b5a4");
}

TEST(BookTest, FrenchClassical4exd5ReturnsExd5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "e4d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e6d5");
}

TEST(BookTest, SlavBlackFaces6Qb3ReturnsQc8) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "d2d4", "c8g4", "c4d5", "c6d5", "d1b3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d8c8");
}

TEST(BookTest, ItalianBlackFaces8a4ReturnsA6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "b2b4", "c5b6", "d1c2", "e8g8", "e1g1", "d7d6", "a2a4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a7a6");
}

TEST(BookTest, ViennaGambit4exd5ReturnsE4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "b1c3", "g8f6", "f2f4", "d7d5", "e4d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e5e4");
}

TEST(BookTest, RuyLopezExchange5d3ReturnsF6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "d2d3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f7f6");
}

TEST(BookTest, ScotchGameBlack3d5WhiteReturnsBd2) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "d7d5", "e4d5", "d8d5", "b1c3", "f8b4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c1d2");
}

TEST(BookTest, FrenchBishopRetreat12a3ReturnsBe7) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "b1c3", "d7d5", "d2d4", "g8f6", "e4e5", "f6d7", "f2f4", "c7c5", "c3e2", "b8c6", "c2c3", "c5d4", "e2d4", "c6d4", "c3d4", "f8b4", "e1f2", "e8g8", "a2a3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b4e7");
}

TEST(BookTest, SicilianVs4Bc4ReturnsE6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f1c4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, RetiBlackVs6Nh4ReturnsBg4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "g2g3", "g8f6", "d2d4", "c7c6", "c2c3", "c8f5", "f1g2", "e7e6", "f3h4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f5g4");
}

TEST(BookTest, SlavExchangeWhiteVs4Qb6ReturnsQc2) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "d8b6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d1c2");
}

TEST(BookTest, SlavExchangeWhiteAuxiliaryVsQb6ReturnsQb3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "g8f6", "b1c3", "d8b6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d1b3");
}

TEST(BookTest, RuyLopezArkhangelskWhiteReturnsC3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "b7b5", "a4b3", "c8b7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c2c3");
}

TEST(BookTest, English4exd4WhiteReturnsNxd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "d7d6", "d2d4", "e5d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f3d4");
}

TEST(BookTest, RetiExchange3exd5WhiteReturnsD4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "e7e6", "c4d5", "e6d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d2d4");
}

TEST(BookTest, RuyLopezDeferredExchange6d3ReturnsBd6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "a4c6", "d7c6", "d2d3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f8d6");
}

TEST(BookTest, FrenchClassicalWhiteReturnsE5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e4e5");
}

TEST(BookTest, CaroKannAdvance4Nf3ReturnsE6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "g1f3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, ScotchBlackVs3d4ReturnsExd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "d2d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e5d4");
}

TEST(BookTest, ItalianBlackVs6OoReturnsD6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "a2a3", "g8f6", "b2b4", "c5b6", "e1g1"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d7d6");
}

TEST(BookTest, ItalianMaxLangeVs5d4ReturnsExd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "e1g1", "g8f6", "d2d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e5d4");
}

TEST(BookTest, SicilianVs5d4ReturnsCxd4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1e2", "b8c6", "b1c3", "g8f6", "g2g3", "d7d6", "d2d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c5d4");
}

TEST(BookTest, QueensPawnVs2e6ReturnsC4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "g8f6", "g1f3", "e7e6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c2c4");
}

TEST(BookTest, QGAVs6b5ReturnsBb3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "d5c4", "e2e3", "g8f6", "f1c4", "c7c5", "g1f3", "a7a6", "e1g1", "b7b5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c4b3");
}

TEST(BookTest, FrenchAdvanceBlackVs3e5ReturnsC5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "e4e5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c5");
}

TEST(BookTest, CaroKannVsQueenSortie3Qb6ReturnsBc3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c6", "d2d4", "d8a5", "c1d2", "a5b6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d2c3");
}

TEST(BookTest, QPCaroVsQb6ReturnsQd3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c6", "d2d4", "g7g6", "b1c3", "f8g7", "g1f3", "d7d5", "e4e5", "c8g4", "h2h3", "g4f3", "d1f3", "d8b6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f3d3");
}

TEST(BookTest, SlavBlack8Qb6WhiteReturnsQc2) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "b1c3", "a7a6", "g1f3", "e7e6", "f3e5", "b8d7", "c1f4", "d7e5", "f4e5", "d8b6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d1c2");
}

TEST(BookTest, BalticBlack4cxd5WhiteReturnsBf4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "c7c6", "b1c3", "c6d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c1f4");
}

TEST(BookTest, RetiQGAVs6b5ReturnsBb3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "e7e6", "f1c4", "a7a6", "d2d4", "c7c5", "e1g1", "b7b5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c4b3");
}

TEST(BookTest, ItalianVs3d4Be7WhiteReturnsOo) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "d7d6", "d2d4", "f8e7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e1g1");
}

TEST(BookTest, ItalianBlackVs6Bg5ReturnsA6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "c1g5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a7a6");
}

TEST(BookTest, FrenchBlackVs2c33e5ReturnsC5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "c2c3", "d7d5", "e4e5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c5");
}

TEST(BookTest, SlavBlackVs6Be2ReturnsE6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "g8f6", "g1f3", "d7d5", "c2c4", "c7c6", "b1c3", "d5c4", "e2e4", "b7b5", "f1e2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, RetiBlackVs6Nh4ReturnsBg6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e3", "g8f6", "g1f3", "d7d5", "c2c4", "c7c6", "b1c3", "c8f5", "f1e2", "e7e6", "f3h4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f5g6");
}

TEST(BookTest, SicilianWhiteVsFlankH5ReturnsBe3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "h7h5", "b1c3", "a7a6", "f1c4", "e7e6", "d2d4", "f8e7", "d4c5", "d8c7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c1e3");
}

TEST(BookTest, PetroffWhiteVs3Qe7ReturnsD4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d8e7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d2d4");
}

TEST(BookTest, PetroffWhiteVs4Qe7ReturnsQe2) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6", "e5f3", "d8e7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d1e2");
}

TEST(BookTest, FrenchWhiteVs2Be7ReturnsBd3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "f8e7", "b1c3", "d7d5", "g1f3", "a7a5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1d3");
}

TEST(BookTest, ItalianWhiteVs6a6ReturnsRe1) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "d2d3", "g8f6", "e1g1", "d7d6", "c2c3", "a7a6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1e1");
}

TEST(BookTest, SlavMeranBlackVs5Qc2ReturnsNbd7) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "g1f3", "e7e6", "d1c2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8d7");
}

TEST(BookTest, FrenchExchangeBlackVs4g3ReturnsNf6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "g1f3", "d7d5", "e4d5", "e6d5", "g2g3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g8f6");
}

TEST(BookTest, RuyLopezMorphyWhiteVs5Nge7ReturnsOo) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "f8c5", "c2c3", "g8e7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e1g1");
}

TEST(BookTest, FrenchClampingWhiteVs5Nd5ReturnsBd3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "h7h6", "b1c3", "f8e7", "g1f3", "g8f6", "e4e5", "f6d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1d3");
}

TEST(BookTest, ItalianGiuocoPianoBlackVs4Bc4ReturnsNf6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c4", "f8c5", "c2c3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g8f6");
}

TEST(BookTest, RetiBlackVs4Be2ReturnsBf5) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "f1e2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c8f5");
}

TEST(BookTest, SlavAcceptedBlackVs6Nh4ReturnsBg6) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "f3h4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f5g6");
}

TEST(BookTest, ViennaBlackVs5Nxd5ReturnsNxe4) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e5", "b1c3", "g8f6", "g1e2", "d7d5", "d2d4", "e5d4", "c3d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f6e4");
}

TEST(BookTest, FrenchExchangeBlackVs7Nge2ReturnsOo) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"e2e4", "e7e6", "b1c3", "d7d5", "e4d5", "e6d5", "d2d4", "g8f6", "c1g5", "c7c6", "f1d3", "f8e7", "g1e2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e8g8");
}

TEST(BookTest, EnglishWhiteVs7Re8ReturnsB3) {
    Position pos;
    pos.set_startpos();
    std::vector<std::string> moves = {"c2c4", "e7e5", "b1c3", "b8c6", "g2g3", "g8f6", "g1f3", "f8b4", "f1g2", "b4c3", "d2c3", "e8g8", "e1g1", "f8e8"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b2b3");
}

// ── Run 51 Priority Rule Tests ──

TEST(BookTest, RuyLopezMorphyWhite5OO_NotNc3) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bb5 a6 4.Ba4 Nf6
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e1g1");
}

TEST(BookTest, FrenchBb5BdBlack5exd5_NotNxd5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e6 2.d4 d5 3.Bb5+ Bd7 4.Bd3 Nf6 5.exd5
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "f1b5", "c8d7", "b5d3", "g8f6", "e4d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e6d5");
}

TEST(BookTest, EnglishBlack3Nc6_NotE4) {
    Position pos;
    pos.set_startpos();
    // 1.c4 e5 2.e3 Nf6 3.Nf3
    std::vector<std::string> moves = {"c2c4", "e7e5", "e2e3", "g8f6", "g1f3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8c6");
}

TEST(BookTest, RetiBenoniWhite3e3) {
    Position pos;
    pos.set_startpos();
    // 1.Nf3 d5 2.c4 d4
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "d5d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e2e3");
}

TEST(BookTest, ItalianBlack6OO_NotNd4) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 4.d3 Nf6 5.O-O d6 6.Nbd2
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "d2d3", "g8f6", "e1g1", "d7d6", "b1d2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e8g8");
}

TEST(BookTest, SicilianAccDragonWhite4dxc5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 Nc6 3.d4 g6
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "g7g6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d4c5");
}

TEST(BookTest, ScotchGoringGambitTransposition3Nc6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.d4 exd4 3.Nf3
    std::vector<std::string> moves = {"e2e4", "e7e5", "d2d4", "e5d4", "g1f3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8c6");
}

TEST(BookTest, SicilianClassicalScheveningen5e6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 d6 3.Nc3 Nf6 4.a4 Nc6 5.h3
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "b1c3", "g8f6", "a2a4", "b8c6", "h2h3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, ItalianTwoKnights4d3Be7White5c3) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bc4 Nf6 4.d3 Be7
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8e7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c2c3");
}

TEST(BookTest, ItalianGiuocoPianoClassical7Bd2Bxd2) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 4.c3 Nf6 5.d4 exd4 6.cxd4 Bb4+ 7.Bd2
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "c3d4", "c5b4", "c1d2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b4d2");
}

TEST(BookTest, QueensPawn3g3Bf54Bg2e6) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.Nf3 Nf6 3.g3 Bf5 4.Bg2
    std::vector<std::string> moves = {"d2d4", "d7d5", "g1f3", "g8f6", "g2g3", "c8f5", "f1g2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, SicilianMoscowAlapin7Re1Black7e6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 d6 3.c3 Nf6 4.Bb5+ Bd7 5.Bxd7+ Qxd7 6.O-O Nc6 7.Re1
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "c2c3", "g8f6", "f1b5", "c8d7", "b5d7", "d8d7", "e1g1", "b8c6", "f1e1"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, SicilianAntiSicilian3Bc4Scheveningen6e6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 d6 3.Bc4 Nf6 4.Nc3 Nc6 5.d4 cxd4 6.Nxd4
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "f1c4", "g8f6", "b1c3", "b8c6", "d2d4", "c5d4", "f3d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, SicilianMoscowCanal4Bb5Bd75Bxd7Qxd7) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 d6 3.d4 cxd4 4.Bb5+ Bd7 5.Bxd7+
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f1b5", "c8d7", "b5d7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d8d7");
}

TEST(BookTest, ItalianGiuocoPiano6e5Black6d5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 4.c3 Nf6 5.d4 exd4 6.e5
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "e4e5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d7d5");
}

TEST(BookTest, ViennaCenterGame6Be3BlackBxe3) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nc3 Nf6 3.d4 exd4 4.Qxd4 Nc6 5.Qd3 Bc5 6.Be3
    std::vector<std::string> moves = {"e2e4", "e7e5", "b1c3", "g8f6", "d2d4", "e5d4", "d1d4", "b8c6", "d4d3", "f8c5", "c1e3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c5e3");
}


TEST(BookTest, RetiQueensPawn3d4BlackBf5) {
    Position pos;
    pos.set_startpos();
    // 1.Nf3 d5 2.e3 Nf6 3.d4
    std::vector<std::string> moves = {"g1f3", "d7d5", "e2e3", "g8f6", "d2d4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c8f5");
}

TEST(BookTest, RetiQGAWhite7Qe2) {
    Position pos;
    pos.set_startpos();
    // 1.Nf3 d5 2.c4 dxc4 3.e3 e6 4.Bxc4 Be7 5.O-O a6 6.d4 Nf6
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "e7e6", "f1c4", "f8e7", "e1g1", "a7a6", "d2d4", "g8f6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d1e2");
}

TEST(BookTest, English2Nf3Black2Nc6) {
    Position pos;
    pos.set_startpos();
    // 1.c4 e5 2.Nf3
    std::vector<std::string> moves = {"c2c4", "e7e5", "g1f3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8c6");
}

TEST(BookTest, SicilianClassical4h3Black4e6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 d6 3.Nc3 Nf6 4.h3
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "b1c3", "g8f6", "h2h3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, ItalianGiuocoPiano6b4Black6Bb6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 4.c3 Nf6 5.d4 exd4 6.b4
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "b2b4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c5b6");
}

TEST(BookTest, Grunfeld6h4Black6c5) {
    Position pos;
    pos.set_startpos();
    // 1.d4 Nf6 2.c4 g6 3.Nc3 d5 4.Nf3 Bg7 5.cxd5 Nxd5 6.h4
    std::vector<std::string> moves = {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "g1f3", "f8g7", "c4d5", "f6d5", "h2h4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c5");
}

TEST(BookTest, English3Qc24e3Black4d5) {
    Position pos;
    pos.set_startpos();
    // 1.c4 e5 2.Nf3 Nc6 3.Qc2 Nf6 4.e3
    std::vector<std::string> moves = {"c2c4", "e7e5", "g1f3", "b8c6", "d1c2", "g8f6", "e2e3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d7d5");
}

TEST(BookTest, CaroKannAdvance5Nd2Black5c5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c6 2.d4 d5 3.e5 Bf5 4.c3 e6 5.Nd2
    std::vector<std::string> moves = {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "c2c3", "e7e6", "b1d2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c6c5");
}

TEST(BookTest, ViennaCenterGame6Qg3Black6Castles) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nc3 Nf6 3.d4 exd4 4.Qxd4 Nc6 5.Qd3 Bc5 6.Qg3
    std::vector<std::string> moves = {"e2e4", "e7e5", "b1c3", "g8f6", "d2d4", "e5d4", "d1d4", "b8c6", "d4d3", "f8c5", "d3g3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e8g8");
}

TEST(BookTest, CaroKann3a5White6Bf4) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c6 2.d4 d5 3.Nc3 a5 4.exd5 cxd5 5.Nf3 Nf6
    std::vector<std::string> moves = {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "a7a5", "e4d5", "c6d5", "g1f3", "g8f6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c1f4");
}

TEST(BookTest, FrenchDefense4Bd3Black4c5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e6 2.d4 d5 3.Nc3 Nf6 4.Bd3
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "f1d3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c7c5");
}

TEST(BookTest, SlavExchange4Nc6White5e3) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.c4 c6 3.cxd5 cxd5 4.Bf4 Nc6
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "b8c6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e2e3");
}

TEST(BookTest, RetiQP4Be2Black4e6) {
    Position pos;
    pos.set_startpos();
    // 1.Nf3 d5 2.d4 Nf6 3.e3 Bf5 4.Be2
    std::vector<std::string> moves = {"g1f3", "d7d5", "d2d4", "g8f6", "e2e3", "c8f5", "f1e2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, EnglishFourKnights4Bc5White5Bg2) {
    Position pos;
    pos.set_startpos();
    // 1.c4 e5 2.Nc3 Nc6 3.g3 Nf6 4.Nf3 Bc5
    std::vector<std::string> moves = {"c2c4", "e7e5", "b1c3", "b8c6", "g2g3", "g8f6", "g1f3", "f8c5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1g2");
}

TEST(BookTest, RetiQGA4a6White5Castles) {
    Position pos;
    pos.set_startpos();
    // 1.Nf3 d5 2.c4 dxc4 3.e3 c5 4.Bxc4 a6
    std::vector<std::string> moves = {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "c7c5", "f1c4", "a7a6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e1g1");
}

TEST(BookTest, Sicilian4Qxd45Qd1Nf6Black6e6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 d6 3.d4 cxd4 4.Qxd4 Nc6 5.Qd1 Nf6 6.Bc4
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "d1d4", "b8c6", "d4d1", "g8f6", "f1c4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, London5Bb5Black6e6) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.Bf4 Nf6 3.e3 c5 4.Nf3 Bf5 5.Bb5+ Nc6 6.O-O
    std::vector<std::string> moves = {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "g1f3", "c8f5", "f1b5", "b8c6", "e1g1"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e7e6");
}

TEST(BookTest, London5Nc3Black5a6) {
    Position pos;
    pos.set_startpos();
    // 1.d4 Nf6 2.Bf4 d5 3.e3 c5 4.Nf3 Bf5 5.Nc3
    std::vector<std::string> moves = {"d2d4", "g8f6", "c1f4", "d7d5", "e2e3", "c7c5", "g1f3", "c8f5", "b1c3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a7a6");
}

TEST(BookTest, Italian6Bd5Black6Castles) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 4.c3 Nf6 5.d4 exd4 6.Bd5
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "c4d5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e8g8");
}

TEST(BookTest, BalticWhite10Castles) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.c4 Bf5 3.cxd5 Bxb1 4.Qa4+ c6 5.Rxb1 Qxd5 6.Nf3 g6 7.e3 Bg7 8.Bc4 Qf5 9.Qb3 Nd7
    std::vector<std::string> moves = {
        "d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "f5b1", "d1a4", "c7c6",
        "a1b1", "d8d5", "g1f3", "g7g6", "e2e3", "f8g7", "f1c4", "d5f5",
        "a4b3", "b8d7"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e1g1");
}

TEST(BookTest, SlavWhite4Nc3) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.c4 c6 3.cxd5 Nf6
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "g8f6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b1c3");
}

TEST(BookTest, OldBenoniWhite2d5) {
    Position pos;
    pos.set_startpos();
    // 1.d4 c5
    std::vector<std::string> moves = {"d2d4", "c7c5"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d4d5");
}

TEST(BookTest, SlavBlack5Bg6) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.c4 c6 3.Nf3 Nf6 4.Nbd2 Bf5 5.Nh4
    std::vector<std::string> moves = {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1d2", "c8f5", "f3h4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f5g6");
}

TEST(BookTest, RetiBlack4Bf5) {
    Position pos;
    pos.set_startpos();
    // 1.Nf3 d5 2.e3 Nf6 3.c4 c6 4.a3
    std::vector<std::string> moves = {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "a2a3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c8f5");
}

TEST(BookTest, RuyLopezWhite6Re1) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bb5 a6 4.Ba4 Nf6 5.O-O Be7
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1e1");
}

TEST(BookTest, RuyLopezWhite8c3) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bb5 a6 4.Ba4 Nf6 5.O-O Be7 6.Re1 b5 7.Bb3 d6
    std::vector<std::string> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "f1e1", "b7b5", "a4b3", "d7d6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c2c3");
}

TEST(BookTest, LondonBlack4Nc6) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.Bf4 Nf6 3.e3 c5 4.Be2
    std::vector<std::string> moves = {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "f1e2"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8c6");
}

TEST(BookTest, CaroKannBlack8Bh5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c6 2.c3 d5 3.exd5 cxd5 4.d4 Nc6 5.Bd3 Nf6 6.Nf3 Bg4 7.Bf4 e6 8.h3
    std::vector<std::string> moves = {"e2e4", "c7c6", "c2c3", "d7d5", "e4d5", "c6d5", "d2d4", "b8c6", "f1d3", "g8f6", "g1f3", "c8g4", "c1f4", "e7e6", "h2h3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g4h5");
}

TEST(BookTest, CaroKannWhite10c4) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c6 2.d4 d5 3.Nc3 dxe4 4.Nxe4 Nf6 5.Nxf6+ gxf6 6.Bc4 Qd6 7.Nf3 a6 8.O-O Be6 9.Bxe6 fxe6
    std::vector<std::string> moves = {
        "e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4",
        "c3e4", "g8f6", "e4f6", "g7f6", "f1c4", "d8d6",
        "g1f3", "a7a6", "e1g1", "c8e6", "c4e6", "f7e6"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c2c4");
}

TEST(BookTest, SicilianWhite12Re1) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 Nc6 3.d4 Qa5+ 4.Bd2 Qc7 5.d5 Nd8 6.Nc3 f6 7.Bc4 e5 8.dxe6 dxe6 9.Nb5 Qc6 10.O-O a6 11.Na3 Ne7
    std::vector<std::string> moves = {
        "e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "d8a5",
        "c1d2", "a5c7", "d4d5", "c6d8", "b1c3", "f7f6",
        "f1c4", "e7e5", "d5e6", "d7e6", "c3b5", "c7c6",
        "e1g1", "a7a6", "b5a3", "g8e7"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f1e1");
}

TEST(BookTest, EnglishWhite4d4) {
    Position pos;
    pos.set_startpos();
    // 1.c4 c5 2.Nf3 Nf6 3.Nc3 e6
    std::vector<std::string> moves = {"c2c4", "c7c5", "g1f3", "g8f6", "b1c3", "e7e6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d2d4");
}

TEST(BookTest, NajdorfWhite9Be2) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c5 2.Nf3 d6 3.d4 cxd4 4.Nxd4 Nf6 5.Nc3 a6 6.Be3 e5 7.Nf3 Nc6 8.Bc4 Na5
    std::vector<std::string> moves = {
        "e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4",
        "f3d4", "g8f6", "b1c3", "a7a6", "c1e3", "e7e5",
        "d4f3", "b8c6", "f1c4", "c6a5"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c4e2");
}

TEST(BookTest, PetroffWhite7c3) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nf6 3.Nxe5 d6 4.Nf3 Nxe4 5.d4 d5 6.Bd3 Bb4+
    std::vector<std::string> moves = {
        "e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6",
        "e5f3", "f6e4", "d2d4", "d6d5", "f1d3", "f8b4"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c2c3");
}

TEST(BookTest, OldIndianBlack6g6) {
    Position pos;
    pos.set_startpos();
    // 1.d4 Nf6 2.c4 d6 3.Nc3 e5 4.e4 exd4 5.Qxd4 Nc6 6.Qd2
    std::vector<std::string> moves = {
        "d2d4", "g8f6", "c2c4", "d7d6", "b1c3", "e7e5",
        "e2e4", "e5d4", "d1d4", "b8c6", "d4d2"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "g7g6");
}

TEST(BookTest, LondonBlack6Nbd7) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.Nf3 Nf6 3.Bf4 c5 4.e3 Bf5 5.Nbd2 e6 6.Ne5
    std::vector<std::string> moves = {
        "d2d4", "d7d5", "g1f3", "g8f6", "c1f4", "c7c5",
        "e2e3", "c8f5", "b1d2", "e7e6", "f3e5"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "b8d7");
}

TEST(BookTest, GrunfeldBlack7Bd7) {
    Position pos;
    pos.set_startpos();
    // 1.d4 Nf6 2.c4 g6 3.Nf3 d5 4.cxd5 Nxd5 5.Qb3 Nc6 6.e4 Nf6 7.Bb5
    std::vector<std::string> moves = {
        "d2d4", "g8f6", "c2c4", "g7g6", "g1f3", "d7d5",
        "c4d5", "f6d5", "d1b3", "b8c6", "e2e4", "d5f6", "f1b5"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "c8d7");
}

TEST(BookTest, SlavBlack7Qb6) {
    Position pos;
    pos.set_startpos();
    // 1.Nf3 d5 2.d4 Nf6 3.c4 c6 4.cxd5 cxd5 5.Bf4 Nc6 6.e3 Bf5 7.Qb3
    std::vector<std::string> moves = {
        "g1f3", "d7d5", "d2d4", "g8f6", "c2c4", "c7c6",
        "c4d5", "c6d5", "c1f4", "b8c6", "e2e3", "c8f5", "d1b3"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d8b6");
}

TEST(BookTest, QGAWhite6Oo) {
    Position pos;
    pos.set_startpos();
    // 1.d4 d5 2.c4 dxc4 3.e3 a6 4.Bxc4 Nf6 5.Nf3 Nbd7
    std::vector<std::string> moves = {
        "d2d4", "d7d5", "c2c4", "d5c4", "e2e3", "a7a6",
        "f1c4", "g8f6", "g1f3", "b8d7"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "e1g1");
}

TEST(BookTest, GiuocoPianoBlack6a6) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 4.O-O Nf6 5.d3 d6 6.Nc3
    std::vector<std::string> moves = {
        "e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5",
        "e1g1", "g8f6", "d2d3", "d7d6", "b1c3"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "a7a6");
}

TEST(BookTest, CaroKannBlack4h5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 c6 2.d4 d5 3.e5 Bf5 4.h4
    std::vector<std::string> moves = {
        "e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "h2h4"
    };
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "h7h5");
}

TEST(BookTest, WebExtendedFrenchWinawer) {
    Position pos;
    pos.set_startpos();
    // French Defense Winawer: 1. e4 e6 2. d4 d5 3. Nc3 Bb4
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
}

TEST(BookTest, WebExtendedSicilianNajdorf) {
    Position pos;
    pos.set_startpos();
    // Sicilian Najdorf: 1. e4 c5 2. Nf3 d6 3. d4 cxd4 4. Nxd4 Nf6 5. Nc3 a6
    std::vector<std::string> moves = {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
}

TEST(BookTest, WebExtendedKingsIndian) {
    Position pos;
    pos.set_startpos();
    // King's Indian: 1. d4 Nf6 2. c4 g6 3. Nc3 Bg7
    std::vector<std::string> moves = {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
}

TEST(BookTest, BookEnableDisableControl) {
    Position pos;
    pos.set_startpos();

    set_book_enabled(true);
    EXPECT_TRUE(is_book_enabled());
    Move m_enabled = get_book_move(pos);
    EXPECT_FALSE(m_enabled.is_none());

    set_book_enabled(false);
    EXPECT_FALSE(is_book_enabled());
    Move m_disabled = get_book_move(pos);
    EXPECT_TRUE(m_disabled.is_none());

    // Re-enable
    set_book_enabled(true);
    EXPECT_TRUE(is_book_enabled());
}

TEST(BookTest, PolyglotIntegrationInBookMove) {
    Position pos;
    pos.set_startpos();

    // Verify loading Polyglot book via API
    bool loaded = set_polyglot_book_path("books/web_book.bin") ||
                  set_polyglot_book_path("../books/web_book.bin") ||
                  set_polyglot_book_path("reference/books/web_book.bin") ||
                  set_polyglot_book_path("../reference/books/web_book.bin");
    ASSERT_TRUE(loaded);
    EXPECT_TRUE(has_polyglot_book());

    Move m = get_book_move(pos);
    EXPECT_FALSE(m.is_none());

    // Clean up
    set_polyglot_book_path("");
    EXPECT_FALSE(has_polyglot_book());
}

TEST(BookTest, DanishCenterGambitBlack3d5) {
    Position pos;
    pos.set_startpos();
    // 1.e4 e5 2.d4 exd4 3.c3
    std::vector<std::string> moves = {"e2e4", "e7e5", "d2d4", "e5d4", "c2c3"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "d7d5");
}

TEST(BookTest, FrenchSteinitzWhite5f4) {
    Position pos;
    pos.set_startpos();
    // 1. e4 e6 2. d4 d5 3. Nc3 Nf6 4. e5 Nfd7
    std::vector<std::string> moves = {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "e4e5", "f6d7"};
    for (const auto& uci : moves) {
        Move m = parse_uci_move(pos, uci);
        ASSERT_FALSE(m.is_none());
        pos.make_move(m);
    }
    Move response = get_book_move(pos);
    EXPECT_FALSE(response.is_none());
    EXPECT_EQ(move_to_uci(response), "f2f4");
}









