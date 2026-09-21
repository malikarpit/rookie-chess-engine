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

/// Set external Polyglot opening book path. Pass empty string to unload.
/// Returns true if successfully loaded or unloaded.
bool set_polyglot_book_path(const std::string& path);

/// Check if a Polyglot book is currently loaded.
[[nodiscard]] bool has_polyglot_book();

/// Enable or disable opening book globally (both built-in and polyglot).
void set_book_enabled(bool enabled);

/// Check if opening book is enabled.
[[nodiscard]] bool is_book_enabled();

} // namespace chess
