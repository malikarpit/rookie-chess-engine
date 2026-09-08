// ============================================================================
// uci.hpp — Universal Chess Interface (UCI) Protocol Handler
// ============================================================================
//
// RESPONSIBILITY: Parse and dispatch standard UCI commands (docs/16),
//                 format UCI moves, manage game position, calculate time controls,
//                 and report search results through the standard protocol channel.
// DOES NOT: Perform Alpha-Beta search directly (delegates to search::search),
//           compute heuristic features, or handle network sockets.
//
// Supported Commands:
//   - uci, isready, ucinewgame, setoption
//   - position [startpos | fen <fen>] [moves ...]
//   - go [depth N] [movetime N] [wtime N btime N winc N binc N] [nodes N] [infinite]
//   - stop, quit, d (display)
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/move.hpp"
#include "search/search.hpp"

#include <string>
#include <iostream>
#include <sstream>

namespace chess {

// ── Coordinate and UCI Move Format (docs/16 §8) ─────────────────────────────

/// Parse a 2-character coordinate string to a Square (e.g. "e4" -> SQ_E4).
[[nodiscard]] Square parse_square(const std::string& str);

/// Convert a Move to UCI string representation (e.g. "e2e4", "e7e8q").
[[nodiscard]] std::string move_to_uci(Move m);

/// Parse a UCI move string in the context of the current position.
/// Returns Move::none() if invalid or illegal.
[[nodiscard]] Move parse_uci_move(Position& pos, const std::string& uci_str);

// ── UCI Engine Controller (docs/16 §3–§18) ──────────────────────────────────

class UCIEngine {
public:
    /// Construct engine handler with target output stream (defaults to std::cout).
    explicit UCIEngine(std::ostream& out = std::cout);

    /// Main command loop reading lines from input stream until 'quit' or EOF.
    void run(std::istream& in);

    /// Process a single UCI command line. Returns false if 'quit' was received.
    bool process_command(const std::string& line);

    /// Access current position (useful for inspection/tests).
    [[nodiscard]] const Position& position() const noexcept { return pos_; }
    [[nodiscard]] Position& position() noexcept { return pos_; }

    /// Access configured threads (capped for thermal safety)
    [[nodiscard]] int threads() const noexcept { return threads_; }

private:
    Position      pos_;
    std::ostream& out_;

    // Command handlers
    void handle_uci();
    void handle_isready();
    void handle_ucinewgame();
    void handle_setoption(std::istringstream& ss);
    void handle_position(std::istringstream& ss);
    void handle_go(std::istringstream& ss);
    void handle_display();

    // Hardware safety
    int           threads_{1};
};

} // namespace chess
