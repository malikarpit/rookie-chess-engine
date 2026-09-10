// ============================================================================
// book.hpp — Built-in Master Opening Book
// ============================================================================
//
// Provides classical grandmaster opening repertoire for both White and Black.
// Replays verified UCI move sequences from startpos to generate exact Zobrist
// hash keys, ensuring 100% legal, sound, and instant moves in the opening.
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/move.hpp"

namespace chess {

/// Look up a book move for the given position.
/// Returns Move::none() if no book move exists for this position.
[[nodiscard]] Move get_book_move(Position& pos);

/// Initialize the internal book table (called once on startup or lazily).
void init_opening_book();

} // namespace chess
