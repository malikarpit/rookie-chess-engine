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

