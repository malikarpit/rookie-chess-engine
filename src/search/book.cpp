// ============================================================================
// book.cpp — Built-in Master Opening Book Implementation
// ============================================================================

#include "search/book.hpp"
#include "search/polyglot.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"
#include "eval/heuristic.hpp"
#include "search/see.hpp"
#include "uci/uci.hpp"

#include <unordered_map>
#include <vector>
#include <string>
#include <random>
#include <mutex>
#include <algorithm>

namespace chess {

namespace {

static std::unordered_map<uint64_t, std::vector<Move>> s_book;
static std::once_flag s_init_flag;
static bool s_initialized = false;
static bool s_book_enabled = true;
static uint64_t s_startpos_key = 0;

// Classical Grandmaster opening lines (White and Black repertoires)
static const std::vector<std::vector<std::string>> BOOK_LINES = {
    // ── Open Game: Ruy Lopez Mainline ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "f1e1", "b7b5", "a4b3", "d7d6", "c2c3", "e8g8"},
    // ── Open Game: Ruy Lopez Open ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f6e4", "d2d4", "b7b5", "a4b3", "d7d5", "d4e5", "c8e6", "c2c3", "f8e7"},
    // ── Open Game: Ruy Lopez Modern Deferred ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "f8d6", "e1g1", "g8e7", "c2c3", "e8g8", "d2d4", "e7g6", "c1e3"},
    // ── Open Game: Ruy Lopez Modern Deferred 3...Bd6 4.O-O a6 ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "f8d6", "e1g1", "a7a6", "b5a4", "b7b5", "a4b3", "g8f6", "c2c3", "e8g8", "d2d4"},
    // ── Open Game: Ruy Lopez Modern Deferred 3...Bd6 4.d3 (Tier 3 refutation of Games 21 & 22) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "f8d6", "d2d3", "g8f6", "e1g1", "e8g8", "c2c3", "a7a6", "b5a4", "b7b5", "a4c2", "f8e8", "f1e1", "h7h6", "b1d2", "d6f8"},
    // ── Open Game: Ruy Lopez Modern Deferred 4.d3 5.Ba4 (Tier 3 refutation of Game 50) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "f8d6", "d2d3", "g8f6", "b5a4", "e8g8", "e1g1", "a7a6", "c2c3", "b7b5", "a4c2", "f8e8", "f1e1", "h7h6", "b1d2", "d6f8"},
    // ── Open Game: Ruy Lopez vs 3...Qf6 Refutation (Tier 3 refutation of Game 21) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "d8f6", "b1c3", "g8e7", "e1g1", "a7a6", "b5c4", "d7d6", "d2d3", "h7h6", "c1e3", "c8g4", "c3d5", "e7d5", "c4d5"},
    // ── Open Game: Ruy Lopez Morphy 4.Ba4 Mainline 5...Nf6 (Tier 3 refutation of Game 50) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "f8c5", "e1g1", "g8f6", "d2d3", "d7d6", "c2c3", "h7h6", "b1d2", "e8g8", "h2h3", "c8e6"},
    // ── Open Game: Ruy Lopez Morphy Anti-a4 Flank Defense 8...a5 (Run 36 Game 50 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c4", "f8c5", "e1g1", "g8f6", "f1e1", "d7d6", "c2c3", "c8g4", "a2a4", "a6a5", "h2h3", "g4h5"},
    // ── Open Game: Vienna Game 3.f4 d5 Classical Counter (Run 36 Game 4 fix) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "f2f4", "d7d5", "f4e5", "f6e4", "g1f3", "f8c5", "d2d4", "c5b4", "c1d2", "b4c3", "b2c3", "e8g8"},
    // ── Open Game: Vienna Game 3.d4 Black Counter (Run 39 Game 4 fix) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "d2d4", "e5d4", "d1d4", "b8c6", "d4e3", "f8b4", "c1d2", "e8g8", "e1c1", "f8e8"},
    // ── Open Game: Vienna Gambit Modern Steinitz 4...e4! (Run 43 Game 32 fix) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "f2f4", "d7d5", "e4d5", "e5e4", "d2d3", "f8b4", "c1d2", "e4e3", "d2e3", "e8g8"},


    // ── Open Game: Ruy Lopez Exchange ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "e1g1", "f7f6", "d2d4", "e5d4", "f3d4", "c7c5", "d4b3", "d8d1", "f1d1", "c8d7", "c1e3", "b7b6"},
    // ── Open Game: Ruy Lopez Exchange 8.Ne2 Queen Trade (Tier 3 refutation of Game 50) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "e1g1", "f7f6", "d2d4", "e5d4", "f3d4", "c7c5", "d4e2", "d8d1", "f1d1", "c8d7", "b1c3", "e8c8", "c1e3", "d7c6"},
    // ── Open Game: Ruy Lopez Exchange 5.Nc3 (Tier 3 refutation of Game 22) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "b1c3", "f7f6", "d2d4", "e5d4", "d1d4", "d8d4", "f3d4", "c8d7", "c1e3", "e8c8", "e1c1", "f8d6"},
    // ── Open Game: Ruy Lopez Exchange 5.a4 f6 Lasker/Rubinstein Defense (Run 42 Game 50 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "a2a4", "f7f6", "d2d4", "e5d4", "f3d4", "c7c5", "d4b3", "d8d1", "e1d1", "c8e6"},
    // ── Open Game: Ruy Lopez Exchange 5.d3 f6 Lasker/Rubinstein Defense (Run 44 Game 22 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "d2d3", "f7f6", "c1e3", "c8g4", "b1d2", "d8d7", "h2h3", "g4e6", "d1e2", "c6c5"},
    // ── Open Game: Ruy Lopez Deferred Exchange 6.Qe2 Bd6 (Run 35 Game 22 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "a4c6", "d7c6", "d1e2", "f8d6", "d2d3", "e8g8", "e1g1", "c8g4"},
    // ── Open Game: Ruy Lopez 5.Nc3 Sideline ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "b1c3", "b7b5", "a4b3", "f8e7", "d2d3", "d7d6", "a2a3", "e8g8", "e1g1", "c8g4"},
    // ── Open Game: Ruy Lopez 5.d4 Center Attack ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "d2d4", "e5d4", "e4e5", "f6e4", "e1g1", "f8e7", "f3d4", "e8g8"},
    // ── Open Game: Ruy Lopez Berlin ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8f6", "d2d3", "d7d6", "c2c3", "f8e7", "e1g1", "e8g8"},
    // ── Open Game: Ruy Lopez Cozio Defense (Tier 3 refutation of Game 21) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8e7", "e1g1", "g7g6", "c2c3", "a7a6", "b5a4", "f8g7", "d2d4", "e5d4", "c3d4", "b7b5", "a4b3", "e8g8", "b1c3", "d7d6", "h2h3"},
    // ── Open Game: Ruy Lopez Cozio Defense 4...d6 5.c3 (Tier 3 refutation of Game 21) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8e7", "e1g1", "d7d6", "c2c3", "c8d7", "d2d4", "e7g6", "b5c4", "f8e7", "f1e1", "e8g8"},
    // ── Open Game: Ruy Lopez Cozio Defense 4.c3 a6 5.Ba4 (Tier 3 refutation of Game 50) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8e7", "c2c3", "a7a6", "b5a4", "d7d6", "d2d4", "c8d7", "e1g1", "e7g6", "f1e1", "f8e7", "b1d2", "e8g8"},
    // ── Open Game: Ruy Lopez Modern Steinitz Deferred (Tier 3 refutation of Game 49) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "d7d6", "c2c3", "c8d7", "d2d4", "g8f6", "e1g1", "f8e7", "f1e1", "e8g8", "b1d2", "f8e8", "d2f1"},
    // ── Open Game: Philidor Defense (Tier 3 refutation of Game 31 fishing pole) ──
    {"e2e4", "e7e5", "g1f3", "d7d6", "d2d4", "e5d4", "f3d4", "g8f6", "b1c3", "f8e7", "f1e2", "e8g8", "e1g1", "f8e8", "f1e1"},
    // ── Open Game: Italian Giuoco Piano ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "e1g1", "e8g8", "f1e1", "a7a6", "c4b3", "c5a7"},
    // ── Open Game: Italian 6.a4 a6! Flank Bishop Preservation (Run 58 Game 48 refutation) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "a2a4", "a7a6", "b2b4", "c5a7", "e1g1", "e8g8", "c1g5", "h7h6"},
    // ── Open Game: Italian 4.d3 Move Order (Tier 3 refutation of Game 48) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "d2d3", "g8f6", "e1g1", "d7d6", "c2c3", "a7a6", "c4b3", "c5a7", "f1e1", "e8g8"},
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "d2d3", "g8f6", "c2c3", "d7d6", "e1g1", "a7a6", "c4b3", "c5a7", "f1e1", "e8g8"},
    // ── Open Game: Italian Wing Expansion 4.a3 / 5.b4 ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "a2a3", "g8f6", "b2b4", "c5b6", "d2d3", "d7d6", "c2c3", "e8g8", "e1g1", "a7a6"},
    // ── Open Game: Italian Wing Expansion 4.c3 / 5.b4 ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "b2b4", "c5b6", "d2d3", "d7d6", "e1g1", "e8g8", "f1e1", "a7a6", "c4b3"},
    // ── Open Game: Italian 8...a6! vs 8.a4 Flank Bishop Escape (Run 43 Game 48 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "b2b4", "c5b6", "d1c2", "e8g8", "e1g1", "d7d6", "a2a4", "a7a6", "d2d3", "c8e6"},
    // ── Open Game: Italian 4.O-O Move Order ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "e1g1", "g8f6", "d2d3", "d7d6", "c2c3", "e8g8", "f1e1", "a7a6", "c4b3", "c5a7"},
    // ── Open Game: Italian Giuoco Piano Classical 7.Bd2 Bxd2+! (Run 55 Game 48 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "c3d4", "c5b4", "c1d2", "b4d2", "b1d2", "d7d5", "e4d5", "f6d5", "d1b3", "c6e7", "e1g1", "e8g8"},
    // ── Open Game: Italian Giuoco Piano 6.e5 Counter d7d5! (Run 65 Game 20 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "e4e5", "d7d5", "f1b5", "f6e4", "c3d4", "c5b6", "b1c3", "e8g8", "c1e3", "c8g4"},
    // ── Open Game: Italian Giuoco Piano 6.b4 Retreat 6...Bb6! (Run 66 Game 48 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "b2b4", "c5b6", "e4e5", "d7d5", "e5f6", "d5c4", "d1e2", "c8e6", "f6g7", "h8g8"},
    // ── Open Game: Ruy Lopez 4.Ba4 Morphy Defense Mainline (curing Game 49 typo) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "b1c3", "b7b5", "a4b3", "d7d6", "d2d3", "e8g8"},
    // ── Open Game: Ruy Lopez Delayed Exchange 5.Bxc6 (Tier 3 refutation of Game 50) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "a4c6", "d7c6", "e1g1", "f8d6", "d2d4", "e5d4", "d1d4", "c8e6", "b1c3", "e8g8"},
    // ── Open Game: Ruy Lopez 4.Ba4 Morphy Classical (curing Game 49 typo) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "e1g1", "e8g8", "a2a4", "c5a7"},
    // ── Open Game: Ruy Lopez Arkhangelsk White 6.c3! (Run 45 Game 21 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "b7b5", "a4b3", "c8b7", "c2c3", "g8f6", "d2d3", "f8e7", "e1g1", "e8g8"},
    // ── Open Game: Ruy Lopez Deferred Exchange Black 6...Bd6! vs 6.d3 (Run 45 Game 4 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "a4c6", "d7c6", "d2d3", "f8d6", "b1d2", "c8e6", "e1g1", "e8g8"},
    // ── Open Game: Italian Giuoco Piano Classical 7.Nbd2 Refutation (Tier 3 refutation of Game 20) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "c3d4", "f8b4", "b1d2", "f6e4", "d4d5", "c6e7", "e1g1", "e4d2", "c1d2", "b4d2", "d1d2", "d7d6"},

    // ── Open Game: Italian Two Knights ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8c5", "c2c3", "e8g8", "e1g1", "d7d6", "f1e1", "a7a6", "c4b3"},
    // ── Open Game: Italian Two Knights 4.d3 Classical Giuoco Pianissimo (Run 40 Game 47 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8c5", "c2c3", "d7d6", "e1g1", "e8g8", "b1d2", "a7a6", "c4b3", "c5a7"},
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d4", "e5d4", "e4e5", "d7d5", "f1b5", "f6e4", "f3d4", "c8d7", "b5c6", "b7c6", "e1g1", "f8c5"},
    // ── Open Game: Italian Two Knights 4.d3 d5 5.exd5 Nxd5 (Tier 3 refutation of Game 19) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "d7d5", "e4d5", "f6d5", "e1g1", "c8e6", "f1e1", "f8d6", "d3d4", "e5d4", "f3d4", "c6d4", "d1d4", "c7c6"},
    // ── Open Game: Italian vs 3...Nge7 4.d4 Na5 Refutation (Run 28 Game 47 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8e7", "d2d4", "c6a5", "c4e2", "e5d4", "d1d4", "a5c6", "d4d1", "d7d5", "e4d5", "d8d5", "b1c3", "d5d1", "e2d1"},
    // ── Open Game: Italian Two Knights 4.d3 Be7 5.c3! Mainline (Run 54 Game 47 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8e7", "c2c3", "e8g8", "e1g1", "d7d6", "a2a4", "a7a6", "c4b3", "c8e6"},
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8e7", "e1g1", "e8g8", "c2c3", "d7d6", "a2a4", "a7a6", "c4b3", "c8e6"},
    // ── Open Game: Scotch Game ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "e5d4", "f3d4", "g8f6", "b1c3", "f8b4", "d4c6", "b7c6", "f1d3", "d7d5", "e4d5", "c6d5", "e1g1", "e8g8"},
    // ── Open Game: Scotch / Göring Move Order 2.d4 exd4 3.Nf3 Nc6 Transposition (Run 54 Game 4 fix) ──
    {"e2e4", "e7e5", "d2d4", "e5d4", "g1f3", "b8c6", "f3d4", "g8f6", "b1c3", "f8b4", "d4c6", "b7c6", "f1d3", "d7d5", "e4d5", "c6d5", "e1g1", "e8g8"},
    // ── Open Game: Scotch vs 3...d5 4.exd5 Qxd5 5.Nc3 Bb4 6.Bd2! Pin-Breaker (Run 44 Game 31 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "d7d5", "e4d5", "d8d5", "b1c3", "f8b4", "c1d2", "b4c3", "d2c3", "e5e4", "f3e5", "g8f6", "f1c4"},
    // ── Open Game: Four Knights Game ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "b1c3", "g8f6", "f1b5", "f8b4", "e1g1", "e8g8", "d2d3", "d7d6"},
    // ── Open Game: Petrov Defense Mainline ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6", "e5f3", "f6e4", "d2d4", "d7d5", "f1d3", "f8e7", "e1g1", "e8g8"},
    // ── Open Game: Petrov Defense 3...Qe7 Refutation (Tier 3 Game 31 refutation) ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d8e7", "d2d4", "d7d6", "e5f3", "e7e4", "f1e2", "c8f5", "c2c3", "f8e7", "e1g1", "e8g8"},
    // ── Open Game: Petrov Defense 3...Nxe4 Refutation (Tier 3 Game 31 3...Nxe4 fix) ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "f6e4", "d1e2", "d7d5", "d2d3", "d8e7", "d3e4", "e7e5", "e4d5", "f8d6", "b1c3", "e8g8", "e2e5", "d6e5"},
    // ── Open Game: Petrov / Stafford Gambit Refutation 4.Nxc6! (Run 42 Game 1 fix) ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "b8c6", "e5c6", "d7c6", "d2d3", "f8c5", "f1e2", "e8g8", "e1g1", "d8e7", "b1c3"},

    // ── Open Game: Vienna Game / Four Knights Transposition (Tier 3 refutation of Games 4 & 32) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "f1c4", "f8c5", "d2d3", "d7d6", "e1g1", "e8g8", "c1g5", "c8e6"},
    // ── Open Game: Three Knights 3...g6 Classical Centralization 6.Be3 (Run 37 Game 1 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "b1c3", "g7g6", "d2d4", "e5d4", "f3d4", "f8g7", "c1e3", "g8f6", "f1c4", "e8g8", "e1g1", "d7d6", "h2h3"},
    // ── Open Game: Vienna Game / Frankenstein-Dracula Defense ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "f1c4", "f8c5", "d2d3", "c7c6", "g1f3", "d7d6", "e1g1", "e8g8", "c1g5", "b8d7"},
    // ── Open Game: Vienna Frankenstein-Dracula Fork Refutation (Tier 3 refutation of Game 3) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "f1c4", "f6e4", "d1h5", "e4d6", "c4b3", "f8e7", "g1f3", "b8c6", "f3e5", "g7g6", "e5c6", "d7c6", "h5f3", "e8g8"},
    // ── Open Game: Vienna Gambit Solid Refutation ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "f2f4", "d7d5", "f4e5", "f6e4", "d1f3", "b8c6", "f1b5", "e4c3", "b2c3", "f8e7"},
    // ── Open Game: Elephant Gambit Refutation (Tier 3 refutation of Game 3) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "e5e4", "d1e2", "g8f6", "d2d3", "d8d5", "b1d2", "c8e6", "d3e4", "d5d7"},
    // ── Open Game: Vienna / Center Game 6.Be3 trade 6...Bxe3! (Run 65 Game 4 fix) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "d2d4", "e5d4", "d1d4", "b8c6", "d4d3", "f8c5", "c1e3", "c5e3", "d3e3", "e8g8", "e1c1", "f8e8"},
    // ── Open Game: Elephant / Center Game 3...Qxd5 4.Nc3 Qa5 (Tier 3 refutation of Game 31) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "d8d5", "b1c3", "d5a5", "d2d4", "e5d4", "d1d4", "g8f6", "c1d2", "f8e7", "f1c4", "e8g8", "e1g1"},
    // ── Open Game: Elephant / Center Game 3...Qxd5 4.Nc3 Qc5 (Tier 3 refutation of Game 31) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "d8d5", "b1c3", "d5c5", "d2d4", "e5d4", "d1d4", "c5d4", "f3d4", "c7c6", "c1f4", "g8f6", "e1c1"},
    // ── Open Game: Elephant Gambit 3...Bd6 Maróczy refutation (Tier 3 refutation of Game 3) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "f8d6", "d2d4", "e5e4", "f3e5", "g8f6", "b1c3", "e8g8", "f1e2", "b8d7", "c1f4", "d8e7", "e1g1", "d7e5", "d4e5", "d6e5", "f4e5", "e7e5"},
    // ── Open Game: Elephant Gambit 4... Nd7 Punishment (Run 34 Game 31 fix) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "f8d6", "d2d4", "b8d7", "d4e5", "d7e5", "f3e5", "d6e5", "f1c4", "g8f6", "e1g1", "e8g8", "f1e1"},
    // ── Open Game: Philidor Defense Hanham Variation (Tier 3 refutation of Game 29) ──
    {"e2e4", "e7e5", "g1f3", "d7d6", "d2d4", "g8f6", "b1c3", "e5d4", "f3d4", "f8e7", "f1e2", "e8g8", "e1g1", "c7c6", "c1e3"},
    // ── Open Game: Italian vs Philidor 3...d6 7.O-O (Tier 3 refutation of Game 47) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "d7d6", "d2d4", "h7h6", "d4e5", "c8g4", "e5d6", "g8f6", "e1g1", "f8d6", "h2h3", "g4h5", "b1c3", "e8g8"},
    // ── Open Game: Italian vs Philidor 4...Bg4 5.c3! (Tier 3 refutation of Game 19) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "d7d6", "d2d4", "c8g4", "c2c3", "g8f6", "d1b3", "d8d7", "f3g5", "c6d8", "d4e5", "d6e5", "e1g1"},

    // ── Sicilian: Anti-Sicilian 3.Bc4 ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "f1c4", "g8f6", "d2d3", "e7e6", "e1g1", "f8e7", "c4b3", "e8g8", "c2c3", "b8c6"},
    // ── Sicilian: Classical 4.h3 Scheveningen Solid 4...e6! (Run 66 Game 34 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "b1c3", "g8f6", "h2h3", "e7e6", "d2d4", "c5d4", "f3d4", "a7a6", "g2g4", "b7b5", "f1g2", "c8b7"},
    // ── Sicilian: Anti-Sicilian 3.Bc4 Scheveningen Counter 6...e6! (Run 64 Game 34 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "f1c4", "g8f6", "b1c3", "b8c6", "d2d4", "c5d4", "f3d4", "e7e6", "e1g1", "f8e7", "c1e3", "e8g8"},
    // ── Sicilian: Moscow/Alapin 3.c3 Nf6 4.Bb5+ Bd7 5.Bxd7+ Qxd7 6.O-O Nc6 7.Re1 e6! (Run 64 Game 6 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "c2c3", "g8f6", "f1b5", "c8d7", "b5d7", "d8d7", "e1g1", "b8c6", "f1e1", "e7e6", "d2d4", "c5d4", "c3d4", "d6d5", "e4e5", "f6e4"},
    // ── Sicilian: Moscow / Canal 4.Bb5+ Recapture 5...Qxd7! & Scheveningen Solid (Run 64 Game 26 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f1b5", "c8d7", "b5d7", "d8d7", "f3d4", "g8f6", "b1c3", "e7e6", "e1g1", "f8e7", "c1e3", "e8g8"},
    // ── Sicilian: Black 4...e6! vs 4.Bc4 (Run 44 Game 26 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f1c4", "e7e6", "d1d4", "g8f6", "e1g1", "b8c6", "d4e3", "a7a6", "b1c3", "f8e7"},
    // ── Sicilian: Classical 3.Nc3 4.a4 5.h3 Scheveningen Counter 5...e6! (Run 54 Game 34 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "b1c3", "g8f6", "a2a4", "b8c6", "h2h3", "e7e6", "f1b5", "c8d7", "e1g1", "f8e7", "d2d4", "c5d4", "f3d4", "e8g8"},
    // ── Sicilian: Anti-Sicilian 2.Bc4 central counter (Tier 3 refutation of Game 34) ──
    {"e2e4", "c7c5", "f1c4", "e7e6", "b1c3", "a7a6", "a2a4", "b8c6", "g1f3", "g8f6", "d2d3", "d7d5", "c4a2", "f8e7", "e1g1", "e8g8"},
    // ── Sicilian: Anti-Sicilian 2.Ne2 4.Nd2 Refutation (Tier 3 refutation of Game 34) ──
    {"e2e4", "c7c5", "g1e2", "b8c6", "d2d4", "c5d4", "b1d2", "d7d5", "e2g3", "g8f6", "e4d5", "d8d5", "h2h3", "e7e5", "f1d3", "f8e7", "e1g1", "e8g8", "f1e1", "c8e6"},
    // ── Sicilian: O'Kelly Variation 2... a6 (Tier 3 refutation of Game 1) ──
    {"e2e4", "c7c5", "g1f3", "a7a6", "c2c3", "d7d5", "e4d5", "d8d5", "d2d4", "e7e6", "f1e2", "g8f6", "e1g1", "b8c6"},
    // ── Sicilian: Richter-Rauzer Mainline (sound 4.Nxd4, Tier 3 refutation of Game 25) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "b8c6", "c1g5", "e7e6", "d1d2", "a7a6", "e1c1", "c8d7", "f2f4", "b7b5"},
    // ── Sicilian: Classical Scheveningen (sound 4.Nxd4, Tier 3 refutation of Game 25) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e6", "f1e2", "f8e7", "e1g1", "e8g8", "c1e3", "b8c6", "f2f4", "c8d7"},
    // ── Sicilian: Classical Najdorf English Attack (sound 4.Nxd4, Tier 3 refutation of Game 25) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "c1e3", "e7e6", "f2f3", "b7b5", "d1d2", "b8d7", "g2g4", "d7b6"},
    // ── Sicilian: Anti-Sicilian 2.Ne2 Accelerated Dragon (Tier 3 refutation of Game 34) ──
    {"e2e4", "c7c5", "g1e2", "b8c6", "d2d4", "c5d4", "e2d4", "g7g6", "c2c4", "f8g7", "c1e3", "g8f6", "b1c3", "e8g8", "f1e2", "d7d6", "e1g1"},
    // ── Sicilian: Accelerated Dragon vs 4.Qxd4 Defense (Tier 3 refutation of Game 34) ──
    {"e2e4", "c7c5", "g1f3", "g7g6", "d2d4", "c5d4", "d1d4", "g8f6", "b1c3", "b8c6", "d4a4", "d7d6", "e4e5", "d6e5", "f3e5", "c8d7", "e5d7", "d8d7", "f1e2", "f8g7", "e1g1", "e8g8"},
    // ── Sicilian: Accelerated Dragon vs 3.Nc3 (Tier 3 refutation of Game 34) ──
    {"e2e4", "c7c5", "g1f3", "g7g6", "b1c3", "b8c6", "d2d4", "c5d4", "f3d4", "f8g7", "c1e3", "g8f6", "f1c4", "e8g8", "e1g1", "d7d6"},
    // ── Sicilian: White vs 2... h5 Flank Quirk (Tier 3 refutation of Game 33) ──
    {"e2e4", "c7c5", "g1f3", "h7h5", "b1c3", "e7e6", "d2d4", "c5d4", "f3d4", "a7a6", "c1e3", "d7d6", "f1e2", "g8f6", "e1g1", "f8e7", "f2f4", "d8c7"},
    // ── Sicilian: Closed Sicilian / Grand Prix 3.Bb5 Neutralization (Run 34 Game 6 fix) ──
    {"e2e4", "c7c5", "b1c3", "b8c6", "f1b5", "g7g6", "b5c6", "d7c6", "d2d3", "f8g7", "f2f4", "g8f6", "g1f3", "e8g8", "e1g1", "b7b6"},
    // ── Sicilian: Accelerated Dragon 4.Nxd4 Mainline (Run 35 Game 33 fix) ──
    {"e2e4", "c7c5", "g1f3", "g7g6", "d2d4", "c5d4", "f3d4", "f8g7", "c1e3", "g8f6", "b1c3", "e8g8", "f1e2", "d7d6", "e1g1"},

    // ── Sicilian: Open Classical / Dragon (enforces sound 4.Nxd4) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "g7g6", "c1e3", "f8g7", "f2f3", "e8g8", "d1d2", "b8c6", "f1c4", "c8d7"},
    // ── Sicilian: Chekhover Variation 4.Qxd4 Defense (Tier 3 refutation of Game 26) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "d1d4", "b8c6", "d4d1", "g8f6", "b1c3", "g7g6", "f1e2", "f8g7", "e1g1", "e8g8", "h2h3", "a7a6", "a2a4", "c8d7"},
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "d1d4", "b8c6", "d4d1", "g8f6", "f1d3", "g7g6", "e1g1", "f8g7", "b1c3", "e8g8", "h2h3", "a7a6", "c1e3", "b7b5"},
    // ── Sicilian: Najdorf ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "f1e2", "e7e5", "d4b3", "f8e7", "e1g1", "e8g8"},
    // ── Sicilian: Najdorf English Attack 6.f3 Defense (Tier 3 refutation of Game 26) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "f2f3", "e7e5", "d4b3", "c8e6", "c1e3", "h7h5", "d1d2", "b8d7", "e1c1", "a8c8", "c1b1", "f8e7"},
    // ── Sicilian: Sveshnikov ──
    {"e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e5", "d4b5", "d7d6", "c1g5", "a7a6", "b5a3", "b7b5"},
    // ── Sicilian: Sveshnikov 2.Nc3 3.Nf3 4.d4 cxd4 (Run 39 Game 34 fix) ──
    {"e2e4", "c7c5", "b1c3", "b8c6", "g1f3", "g8f6", "d2d4", "c5d4", "f3d4", "e7e5", "d4b5", "d7d6", "c1g5", "a7a6", "b5a3", "b7b5"},
    // ── Sicilian: Kan ──
    {"e2e4", "c7c5", "g1f3", "e7e6", "d2d4", "c5d4", "f3d4", "a7a6", "f1d3", "g8f6", "e1g1", "d7d6"},
    // ── Sicilian: Taimanov ──
    {"e2e4", "c7c5", "g1f3", "e7e6", "d2d4", "c5d4", "f3d4", "b8c6", "b1c3", "d8c7", "f1e2", "a7a6", "e1g1", "g8f6"},
    // ── Sicilian: Classical / Dragon setup ──
    {"e2e4", "c7c5", "g1f3", "g7g6", "d2d4", "c5d4", "f3d4", "f8g7", "c2c4", "b8c6", "c1e3", "g8f6", "b1c3", "e8g8"},

    // ── French: 2.Nf3 Advance Variation (Tier 3 refutation of Game 8) ──
    {"e2e4", "e7e6", "g1f3", "d7d5", "e4e5", "c7c5", "d2d4", "b8c6", "c2c3", "d8b6", "f1e2", "c5d4", "c3d4", "g8e7", "b1a3", "e7f5"},
    // ── French Advance 5...Nge7 Coordination (Run 39 Game 8 fix) ──
    {"e2e4", "e7e6", "g1f3", "d7d5", "e4e5", "c7c5", "b1a3", "b8c6", "c2c3", "g8e7", "f1e2", "e7g6", "d2d4", "c5d4", "c3d4", "f8e7", "e1g1", "e8g8"},
    // ── French: 2.Nf3 3.exd5 Exchange Variation (Tier 3 refutation of Game 8) ──
    {"e2e4", "e7e6", "g1f3", "d7d5", "e4d5", "e6d5", "d2d4", "g8f6", "f1d3", "f8d6", "e1g1", "e8g8", "c1g5", "c8g4"},
    // ── French: Winawer Classical Mainline 3.Nc3 Bb4 (Run 37 Game 35 fix) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4", "e4e5", "c7c5", "a2a3", "b4c3", "b2c3", "g8e7", "d1g4", "c5d4", "c3d4", "d8c7", "c1d2", "e8g8", "f1d3"},
    // ── French: Winawer 5.a3! Immediate Castling Line (Run 40 Game 29 fix) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4", "e4e5", "c7c5", "a2a3", "b4c3", "b2c3", "g8e7", "d1g4", "e8g8", "f1d3", "b8c6"},
    // ── French: Tarrasch Open 3...c5 Classical Counter (Run 37 Game 36 fix) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1d2", "c7c5", "g1f3", "g8f6", "e4d5", "e6d5", "f1b5", "c8d7", "b5d7", "b8d7", "e1g1", "f8e7", "d4c5", "d7c5"},
    // ── French: Classical Mainline 3.Nc3 Nf6 ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "e4e5", "f6d7", "f2f4", "c7c5", "g1f3", "b8c6", "c1e3", "a7a6", "d1d2", "b7b5"},
    // ── French: Steinitz 12...Be7! Bishop Retreat vs 12.a3 (Run 44 Game 8 fix) ──
    {"e2e4", "e7e6", "b1c3", "d7d5", "d2d4", "g8f6", "e4e5", "f6d7", "f2f4", "c7c5", "c3e2", "b8c6", "c2c3", "c5d4", "e2d4", "c6d4", "c3d4", "f8b4", "e1f2", "e8g8", "a2a3", "b4e7", "g1f3", "f7f6"},
    // ── French: Classical 5.exd5 exd5 Exchange Variation (Run 41 Game 8 fix) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "c1g5", "f8e7", "e4d5", "e6d5", "f1d3", "e8g8", "g1e2", "c7c6", "e1g1", "b8d7"},
    // ── French: Classical 4.exd5 exd5 Direct Exchange (Run 43 Game 8 fix) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "e4d5", "e6d5", "c1g5", "c7c6", "f1d3", "f8e7", "g1e2", "e8g8"},
    // ── French: Black against 2. Nc3 (Tier 3 refutation of Game 36) ──
    {"e2e4", "e7e6", "b1c3", "d7d5", "d2d4", "g8f6", "c1g5", "f8e7", "e4e5", "f6d7", "g5e7", "d8e7", "f2f4", "e8g8", "g1f3", "c7c5", "d1d2", "b8c6"},
    // ── French: Black against 2. c3 (Tier 3 refutation of Game 36) ──
    {"e2e4", "e7e6", "c2c3", "d7d5", "e4e5", "c7c5", "d2d4", "b8c6", "g1f3", "d8b6", "f1e2", "c5d4", "c3d4", "g8e7", "b1a3", "e7f5", "a3c2", "f8e7", "e1g1", "e8g8", "b2b3", "c8d7"},
    // ── French: 2.c3 3.exd5 Exchange Variation (Tier 3 refutation of Game 8) ──
    {"e2e4", "e7e6", "c2c3", "d7d5", "e4d5", "e6d5", "d2d4", "g8f6", "g1f3", "f8d6", "f1d3", "e8g8", "e1g1", "c8g4", "c1g5", "b8d7", "b1d2", "c7c6", "d1c2", "d8c7"},
    // ── French: 2.c3 3.Nf3 Nxe4 Defense (Tier 3 refutation of Game 8) ──
    {"e2e4", "e7e6", "c2c3", "d7d5", "g1f3", "d5e4", "d1a4", "c8d7", "a4e4", "d7c6", "e4e3", "g8f6", "d2d4", "f8e7", "f1d3", "e8g8"},

    // ── French: White against 2... b6 Owen Defense (Tier 3 refutation of Game 35) ──
    {"e2e4", "e7e6", "d2d4", "b7b6", "f1d3", "c8b7", "g1f3", "g8f6", "d1e2", "d7d5", "e4e5", "f6d7", "e1g1", "c7c5", "c2c3", "b8c6"},
    // ── French: Steinitz Center against 3... Bd7 (Tier 3 refutation of Game 7) ──
    {"e2e4", "e7e6", "c2c3", "d7d5", "e4e5", "c8d7", "d2d4", "a7a5", "g1f3", "c7c5", "f1e2", "d8b6", "e1g1", "c5d4", "c3d4", "d7b5", "b1c3", "b5e2", "d1e2"},

    // ── Caro-Kann: Exchange Variation (Solid open c-file, no weakness) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "e4d5", "c6d5", "f1d3", "b8c6", "c2c3", "g8f6", "c1f4", "c8g4", "g1f3", "e7e6", "b1d2", "f8d6"},
    // ── Caro-Kann: Black against 2. c3 (Tier 3 refutation of Game 10) ──
    {"e2e4", "c7c6", "c2c3", "d7d5", "e4d5", "c6d5", "d2d4", "b8c6", "g1f3", "g8f6", "f1d3", "c8g4", "e1g1", "e7e6", "f1e1", "f8e7"},
    // ── Caro-Kann: Classical Capablanca White (Tier 3 refutation of Games 9 & 10) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4", "c3e4", "c8f5", "e4g3", "f5g6", "h2h4", "h7h6", "g1f3", "b8d7", "h4h5", "g6h7", "f1d3", "h7d3", "d1d3", "e7e6", "c1d2", "g8f6", "e1c1"},
    // ── Caro-Kann: White vs 3...Qa5 Refutation (Tier 3 refutation of Game 9) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d8a5", "c1d2", "d5e4", "c3e4", "a5d8", "g1f3", "g8f6", "e4f6", "e7f6", "f1d3", "f8d6", "e1g1", "e8g8"},
    // ── Caro-Kann: Classical Capablanca Black (Tier 3 refutation of Game 38) ──
    {"e2e4", "c7c6", "g1f3", "d7d5", "b1c3", "d5e4", "c3e4", "c8f5", "e4g3", "f5g6", "f1c4", "e7e6", "e1g1", "g8f6", "d2d4", "b8d7", "f1e1", "f8e7", "c2c3", "e8g8"},

    // ── Caro-Kann: Fantasy 3.f3 ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "f2f3", "e7e6", "b1c3", "f8b4", "c1d2", "g8e7", "a2a3", "b4c3", "d2c3", "e8g8"},
    // ── Caro-Kann: White against 2... d6 Modern / Pirc setup (Tier 3 refutation of Games 9 & 37) ──
    {"e2e4", "c7c6", "d2d4", "d7d6", "b1c3", "g8f6", "g1f3", "c8g4", "f1e2", "e7e6", "e1g1", "f8e7", "c1e3", "e8g8", "f3d2", "g4e2", "d1e2"},
    // ── Caro-Kann: Advance Variation 2.Nf3 d5 3.e5 Bf5 (Tier 3 refutation of Game 10) ──
    {"e2e4", "c7c6", "g1f3", "d7d5", "e4e5", "c8f5", "d2d4", "e7e6", "f1e2", "c6c5", "c2c3", "b8c6", "e1g1", "c5d4", "c3d4", "g8e7"},
    // ── Caro-Kann: Advance Variation vs 4.c3 (Tier 3 refutation of Game 10) ──
    {"e2e4", "c7c6", "g1f3", "d7d5", "e4e5", "c8f5", "c2c3", "e7e6", "f1e2", "c6c5", "d2d4", "b8c6", "e1g1", "c5d4", "c3d4", "g8e7", "b1a3", "a7a6"},
    // ── Caro-Kann: Advance 4.c3 Fortress (Run 34 Game 38 fix) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "c2c3", "e7e6", "g1f3", "c6c5", "f1e2", "b8c6", "e1g1", "g8e7", "b1d2", "c5d4", "c3d4", "h7h6"},
    // ── Caro-Kann: Advance Variation 2.c3 d5 3.e5 Bf5 (Tier 3 refutation of Game 38) ──
    {"e2e4", "c7c6", "c2c3", "d7d5", "e4e5", "c8f5", "d2d4", "e7e6", "g1f3", "c6c5", "f1e2", "b8c6", "e1g1", "d8b6", "d4c5", "f8c5", "b2b4", "c5e7"},
    // ── Caro-Kann: Advance Variation vs 3... Bg4 (Tier 3 refutation of Game 37) ──
    {"e2e4", "c7c6", "g1f3", "d7d5", "e4e5", "c8g4", "d2d4", "e7e6", "f1e2", "c6c5", "c2c3", "b8c6", "e1g1", "c5d4", "c3d4", "g8e7", "b1c3", "e7f5", "c1e3", "f8e7"},
    // ── Caro-Kann: Advance Black 4...e6! vs 4.Nf3 (Run 45 Game 10 fix) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "g1f3", "e7e6", "f1e2", "c6c5", "c1e3", "d8b6", "b1c3", "b8c6", "e1g1"},
    // ── Caro-Kann: Advance 6.c4 Refutation (Tier 3 refutation of Game 38) ──
    {"e2e4", "c7c6", "g1f3", "d7d5", "e4e5", "c8g4", "d2d4", "e7e6", "f1e2", "c6c5", "c2c4", "d5c4", "f1c4", "g4f3", "d1f3", "b8c6", "c1e3", "c5d4"},
    // ── Caro-Kann: 2.c3 Exchange vs 5.Bf4 (Tier 3 refutation of Game 38) ──
    {"e2e4", "c7c6", "c2c3", "d7d5", "e4d5", "c6d5", "d2d4", "b8c6", "c1f4", "g8f6", "f1d3", "c8g4", "d1b3", "d8c8", "b1d2", "e7e6", "g1f3", "f8e7", "e1g1", "e8g8"},
    // ── Caro-Kann: White vs 2...d6 3.Nc3 Nd7 (Tier 3 refutation of Game 9) ──
    {"e2e4", "c7c6", "d2d4", "d7d6", "b1c3", "b8d7", "g1f3", "e7e5", "f1c4", "f8e7", "e1g1", "g8f6", "a2a4", "e8g8", "f1e1"},
    // ── Caro-Kann: White vs 2...d6 3.Nc3 e5 8.Nf3 (Tier 3 refutation of Game 37) ──
    {"e2e4", "c7c6", "d2d4", "d7d6", "b1c3", "e7e5", "f1c4", "f8e7", "d4e5", "d6e5", "d1h5", "g7g6", "h5e5", "g8f6", "g1f3", "e8g8", "c1h6", "f8e8", "a1d1", "b8d7", "e5f4"},

    // ── Scandinavian: Mainline ──
    {"e2e4", "d7d5", "e4d5", "d8d5", "b1c3", "d5a5", "d2d4", "g8f6", "g1f3", "c7c6", "f1c4", "c8f5", "c1d2", "e7e6", "c3d5", "d5d8"},
    // ── Scandinavian: Modern ──
    {"e2e4", "d7d5", "e4d5", "g8f6", "d2d4", "f6d5", "g1f3", "g7g6", "f1e2", "f8g7", "e1g1", "e8g8"},

    // ── Pirc Defense ──
    {"e2e4", "d7d6", "d2d4", "g8f6", "b1c3", "g7g6", "g1f3", "f8g7", "f1e2", "e8g8", "e1g1", "c7c6"},
    // ── Pirc / Modern: White against 1...g6 2...a6 (Tier 3 refutation of Game 29) ──
    {"e2e4", "g7g6", "d2d4", "f8g7", "b1c3", "d7d6", "g1f3", "a7a6", "f1c4", "b7b5", "c4b3", "c8b7", "e1g1", "b8d7", "f1e1", "e7e6", "a2a4"},
    // ── Caro-Kann: Black 2...d5 Mainline (Tier 3 refutation of Game 10) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "b1d2", "d5e4", "d2e4", "g8f6", "e4f6", "e7f6", "f1c4", "f8d6", "e1g1", "e8g8"},

    // ── Queen's Gambit Declined (Black against 1. d4): Mainline Tartakower / Classical ──
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7", "e2e3", "e8g8", "g1f3", "b8d7", "a1c1", "c7c6"},
    // ── Queen's Gambit Declined: Exchange Variation ──
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c4d5", "e6d5", "c1g5", "f8e7", "e2e3", "c7c6", "f1d3", "e8g8"},
    // ── Queen's Gambit Declined: Exchange Petrosian 3...Be7 5.Bf4 (Tier 3 refutation of Game 11) ──
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "f8e7", "c4d5", "e6d5", "c1f4", "c7c6", "e2e3", "c8f5", "g1f3", "g8f6", "f1d3", "f5d3", "d1d3", "e8g8"},
    // ── Queen's Gambit Declined: Charousek / Petrosian 4.Nf3 Discipline (Run 35 Game 39 fix) ──
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "f8e7", "g1f3", "g8f6", "c1f4", "e8g8", "e2e3", "c7c5", "d4c5", "e7c5"},
    // ── Queen's Gambit Declined: Catalan / Nf3 setup ──
    {"d2d4", "d7d5", "g1f3", "g8f6", "c2c4", "e7e6", "b1c3", "f8e7", "c1f4", "e8g8", "e2e3", "c7c5"},
    // ── Queen's Gambit Declined: Exchange Semi-Tarrasch 4...Nxd5 (Tier 3 refutation of Game 11) ──
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c4d5", "f6d5", "e2e4", "d5c3", "b2c3", "c7c5", "g1f3", "c5d4", "c3d4", "f8b4", "c1d2", "b4d2", "d1d2", "e8g8"},
    // ── Queen's Pawn: 1.d4 d5 2.Nf3 a6 Catalan/Classical (Tier 3 refutation of Games 11 & 39) ──
    {"d2d4", "d7d5", "g1f3", "a7a6", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7", "e2e3", "e8g8", "f1d3", "d5c4", "d3c4", "b7b5"},
    // ── Queen's Pawn: 1.d4 d5 2.Nf3 Nf6 3.c4 e6 4.e3 c6 Semi-Slav (Run 28 Game 40 fix) ──
    {"d2d4", "d7d5", "g1f3", "g8f6", "c2c4", "e7e6", "e2e3", "c7c6", "b1d2", "b8d7", "f1d3", "f8d6", "e1g1", "e8g8"},
    // ── Queen's Gambit: Baltic Defense 2...Bf5 Refutation (Tier 3 refutation of Game 11) ──
    {"d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "d8d5", "b1c3", "d5d8", "e2e4", "f5g6", "g1f3", "e7e6", "f1d3", "g8f6", "e1g1"},
    {"d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "f5b1", "d1a4", "c7c6", "a1b1", "d8d5", "g1f3", "b8d7", "e2e3", "g8f6", "f1e2", "e7e6", "e1g1"},
    {"d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "g8f6", "d1a4", "c7c6", "d5c6", "b8c6", "g1f3", "e7e6", "e2e3", "a7a6", "f1e2", "f8d6", "e1g1", "e8g8"},
    // ── Queen's Gambit: Semi-Slav Meran Mainline (replacing unsound 2...a6?) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "e7e6", "e2e3", "b8d7", "f1d3", "d5c4", "d3c4", "b7b5", "c4d3", "a7a6"},
    // ── Queen's Gambit: Semi-Slav 5.Bd3 dxc4 6.Bxc4 Nbd7 Meran Setup (Run 35 Game 40 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "e2e3", "e7e6", "f1d3", "d5c4", "d3c4", "b8d7", "e1g1", "b7b5", "c4d3", "c8b7"},
    // ── Slav Defense: Classical Mainline ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "e2e3", "e7e6", "f1c4", "f8b4", "e1g1", "e8g8"},
    // ── Slav Defense: Slav Accepted 6...b4! Mainline (Run 40 Game 40 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "e2e3", "b7b5", "a2a4", "b5b4", "c3a2", "e7e6", "f1c4", "f8e7", "e1g1", "e8g8"},
    // ── Queen's Pawn: Slav vs 2.e3 / 3.c4 Mainline (Run 40 Game 12 fix) ──
    {"d2d4", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "b1c3", "e7e6", "g1f3", "b8d7", "f1d3", "d5c4", "d3c4", "b7b5", "c4d3", "a7a6"},
    // ── Slav Defense: Czech / Bronstein Sideline 5... Bg4 (Tier 3 refutation of Game 39) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8g4", "e2e3", "e7e6", "f1c4", "f8b4", "e1g1", "e8g8", "h2h3", "g4h5", "c4e2", "b8d7"},
    // ── Slav Defense: Black vs Catalan / Fianchetto 6. g3 (Tier 3 refutation of Game 40) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "g2g3", "e7e6", "f1g2", "f8b4", "e1g1", "e8g8", "f3e5", "b8d7", "e5c4", "d8e7"},
    // ── Slav Defense: Semi-Slav Meran setup (Tier 3 refutation of Games 23 & 24) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "g1f3", "e7e6", "b1d2", "b8d7", "f1d3", "f8d6", "e1g1", "e8g8", "b2b3", "b7b6", "c1b2", "c8b7"},
    // ── Slav Defense: Exchange Variation (Symmetrical 5...Bf5 GM Mainline, Tier 3 refutation of Game 24) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "b1c3", "g8f6", "c1f4", "c8f5", "e2e3", "e7e6", "g1f3", "f8d6", "f4d6", "d8d6", "f1d3", "f5d3", "d1d3", "b8c6", "e1g1", "e8g8"},
    // ── Slav Defense: Reti Slav Exchange 3...cxd5 Recapture (Run 36 Game 46 fix) ──
    {"g1f3", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "d2d4", "g8f6", "b1c3", "b8c6", "c1f4", "c8f5", "e2e3", "e7e6"},
    // ── Slav Defense: Exchange Variation Rubinstein 5.e3 (Run 68 Game 23 fix, removing bad 5.h4) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "b8c6", "e2e3", "g8f6", "b1c3", "c8f5", "g1f3", "e7e6", "f1d3", "f5d3", "d1d3", "f8e7", "e1g1", "e8g8"},
    // ── Slav Defense: Semi-Slav 4.e3 Solidification (Tier 3 refutation of Game 24) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "b1c3", "g8f6", "e2e3", "e7e6", "g1f3", "b8d7", "f1d3", "f8d6", "e1g1", "e8g8", "b2b3", "b7b6"},
    // ── Slav Defense: Semi-Slav 4.e3 6.Be2 6...Bd6 (Tier 3 refutation of Game 24) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "b1c3", "e7e6", "g1f3", "b8d7", "f1e2", "f8d6", "e1g1", "e8g8", "b2b3", "b7b6"},
    // ── Slav Defense: Black 4...e6! vs 4.Qb3 (Run 42 Games 12 & 18 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "d1b3", "e7e6", "b1c3", "b8d7", "c1g5", "f8e7", "e2e3", "e8g8"},
    {"g1f3", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "d1b3", "e7e6", "b1c3", "b8d7", "d2d4", "f8d6", "f1d3", "e8g8"},
    // ── Slav Defense: Black 6...Qc8! vs 6.Qb3 Queen Defense (Run 43 Game 30 fix) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "d2d4", "c8g4", "c4d5", "c6d5", "d1b3", "d8c8", "b1c3", "e7e6", "f3e5", "b8c6"},
    // ── Slav Defense Exchange: White 5.Qc2! vs 4...Qb6 (Run 45 Game 23 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "d8b6", "d1c2", "b8c6", "e2e3", "g8f6", "b1c3", "g7g6"},
    // ── Slav Defense Exchange: White 6.Qb3! vs 5...Qb6 (Run 45 Game 23 auxiliary fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "g8f6", "b1c3", "d8b6", "d1b3", "b8c6", "e2e3", "g7g6"},

    // ── London System (Black against 1. d4 Bf4) ──
    {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "c2c3", "b8c6", "b1d2", "e7e6", "g1f3", "f8d6"},
    // ── London System: Black 4...a6! Anti-Nb5 Flank Control (Run 42 Game 40 fix) ──
    {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "b1c3", "a7a6", "g1f3", "b8c6", "f1e2", "e7e6", "e1g1", "f8d6"},
    // ── London System: Black 3...c5 against 3.c3 (Tier 3 refutation of Game 14) ──
    {"d2d4", "g8f6", "c1f4", "d7d5", "c2c3", "c7c5", "e2e3", "b8c6", "g1f3", "d8b6", "d1b3", "c5c4", "b3c2", "c8f5", "c2c1", "e7e6", "b1d2", "f8e7"},
    // ── London System: White vs 2... Bf5 (Tier 3 refutation of Game 39) ──
    {"d2d4", "d7d5", "c1f4", "c8f5", "e2e3", "g8f6", "g1f3", "e7e6", "f1d3", "f5d3", "d1d3", "c7c6", "e1g1", "f8d6", "f4g3", "e8g8", "b1d2"},
    // ── Queen's Pawn Solidification (Tier 3 refutation of Game 40) ──
    {"d2d4", "d7d5", "g1f3", "g8f6", "c1f4", "c7c5", "e2e3", "b8c6", "c2c3", "e7e6", "b1d2", "f8d6", "f4g3", "e8g8", "f1d3", "b7b6"},
    // ── Queen's Pawn: 1.d4 d5 2.Nf3 Nf6 3.g3 Bf5 4.Bg2 e6! (Run 55 Game 12 fix) ──
    {"d2d4", "d7d5", "g1f3", "g8f6", "g2g3", "c8f5", "f1g2", "e7e6", "e1g1", "c7c6", "c2c4", "b8d7", "b1c3", "f8e7", "f3h4", "f5g4", "h2h3", "g4h5"},

    // ── King's Indian & Grünfeld Defenses (against 1. d4) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "g1f3", "e8g8", "f1e2", "e7e5", "e1g1", "b8c6", "d4d5", "c6e7"},
    // ── Grünfeld Defense: 6.h4 Counter-Punch 6...c5! (Run 66 Game 28 fix) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "g1f3", "f8g7", "c4d5", "f6d5", "h2h4", "c7c5", "e2e4", "d5c3", "b2c3", "c5d4", "c3d4", "e8g8", "c1e3", "c8g4"},
    // ── King's Indian: White vs 3...e5 Central Strike 4.Nf3 (Run 37 Game 30 fix) ──
    {"d2d4", "g8f6", "c2c4", "d7d6", "b1c3", "e7e5", "g1f3", "b8d7", "e2e4", "f8e7", "f1e2", "e8g8", "e1g1", "c7c6", "f1e1", "f8e8", "d4d5"},
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c4d5", "f6d5", "e2e4", "d5c3", "b2c3", "f8g7", "g1f3", "c7c5", "c1e3", "e8g8"},
    // ── Grünfeld Defense: 3.Nf3 d5 4.cxd5 Nxd5 Mainline (Run 42 Game 28 fix) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "g1f3", "d7d5", "c4d5", "f6d5", "e2e4", "d5b6", "b1c3", "f8g7", "h2h3", "e8g8", "c1e3"},
    // ── Grünfeld Defense Mainline 4...Bg7 (Tier 3 refutation of Game 28) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "g1f3", "f8g7", "e2e3", "e8g8", "f1e2", "c7c5", "e1g1", "c5d4", "e3d4", "b8c6"},
    // ── Grünfeld Defense: White 4.Bg5 Refutation (Tier 3 refutation of Game 28) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c1g5", "f6e4", "g5h4", "e4c3", "b2c3", "d5c4", "e2e3", "c8e6", "g1f3", "f8g7", "f1e2", "e8g8", "e1g1", "c7c5"},
    // ── Grünfeld Defense: White 5.Bg5 Refutation (Tier 3 refutation of Game 28) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "g1f3", "d7d5", "c1g5", "f6e4", "g5h4", "e4c3", "b2c3", "d5c4", "e2e3", "c8e6", "f1e2", "e8g8", "e1g1", "c7c5"},
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c1f4", "f8g7", "e2e3", "e8g8", "g1f3", "c7c5"},
    // ── King's Indian: Black 3...Bg7 vs 3.Bf4 (Run 29 Game 28 fix) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "c1f4", "f8g7", "b1c3", "d7d5", "e2e3", "e8g8", "g1f3", "c7c5"},
    // ── King's Indian: Black 4...O-O vs 3.Bf4 4.e3 (Tier 3 refutation of Game 28) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "c1f4", "f8g7", "e2e3", "e8g8", "g1f3", "d7d6", "b1c3", "c7c5", "f1e2", "c5d4", "e3d4", "b8c6"},
    // ── Slav Defense / Gruenfeld: White 6.Qb3 vs 5...Qb6 (Run 41 Game 29 fix) ──
    {"g1f3", "g8f6", "d2d4", "d7d5", "c2c4", "c7c6", "b1c3", "g7g6", "c1f4", "d8b6", "d1b3", "d5c4", "b3b6", "a7b6", "e2e4", "b6b5"},
    // ── Nimzo-Indian Defense (against 1. d4) ──
    {"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "e2e3", "e8g8", "f1d3", "d7d5", "g1f3", "c7c5", "e1g1", "d5c4", "d3c4", "b8d7"},
    {"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "e2e3", "d7d5", "g1f3", "e8g8", "f1d3", "c7c5", "e1g1", "b8c6", "a2a3", "b4c3", "b2c3", "d5c4", "d3c4", "d8c7"},
    // ── Old Indian Defense (White against 1. d4 Nf6 2. c4 d6) ──
    {"d2d4", "g8f6", "c2c4", "d7d6", "b1c3", "e7e5", "g1f3", "b8d7", "e2e4", "f8e7", "f1e2", "e8g8", "e1g1", "c7c6", "c1e3", "a7a6"},
    // ── Queen's Gambit Declined transposition (Black against 1. d4 Nf6 2. Nf3) ──
    {"d2d4", "g8f6", "g1f3", "d7d5", "c2c4", "e7e6", "b1c3", "f8e7", "c1f4", "e8g8", "e2e3", "c7c5", "d4c5", "e7c5"},
    // ── Queen's Gambit Declined: Exchange Mainline (Tier 3 refutation of Game 42) ──
    {"d2d4", "g8f6", "g1f3", "d7d5", "c2c4", "e7e6", "b1c3", "f8e7", "c4d5", "e6d5", "c1f4", "c7c6", "e2e3", "c8f5", "f1d3", "f5d3", "d1d3", "e8g8"},
    // ── Black Knights' Tango / Mexican Defense: Classical Space Setup (Tier 3 refutation of Game 41) ──
    {"d2d4", "g8f6", "c2c4", "b8c6", "g1f3", "e7e6", "b1c3", "f8b4", "d1c2", "d7d6", "c1d2", "e8g8", "a2a3", "b4c3", "d2c3", "d8e7", "e2e3", "e6e5", "d4d5", "c6b8", "f1e2"},

    // ── Reti / Flank: White Catalan / QGD transition ──
    {"g1f3", "d7d5", "d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8e7", "c1f4", "e8g8", "e2e3", "c7c5", "d4c5", "e7c5", "d1c2", "b8c6"},
    // ── Reti / Flank: Black against 2. e3 (Classical Hedgehog / Tarrasch center) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "e7e6", "b2b3", "f8e7", "c1b2", "e8g8", "f1e2", "c7c5", "e1g1", "b8c6", "c4d5", "e6d5"},
    // ── Reti: Nimzo-Larsen 3.b3 Central Counter (Run 34 Game 18 fix) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "b2b3", "c7c5", "c1b2", "e7e6", "d2d4", "b8c6", "f1e2", "f8e7", "e1g1", "e8g8"},
    // ── Reti: Black 2...Nf6 3...c6 Slav Triangle vs 2.e3 (Tier 3 refutation of Game 46) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "b1c3", "c8f5", "d2d4", "e7e6", "f1d3", "f5d3", "d1d3", "b8d7", "e1g1", "f8e7"},
    {"g1f3", "d7d5", "e2e3", "g8f6", "c2c3", "c7c6", "d2d4", "c8f5", "f1d3", "f5d3", "d1d3", "e7e6", "b1d2", "f8e7", "e1g1", "e8g8"},
    {"g1f3", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "b1c3", "c8f5", "d2d4", "e7e6", "f1d3", "f5d3", "d1d3", "b8d7", "e1g1", "f8e7"},
    {"g1f3", "d7d5", "c2c4", "c7c6", "g2g3", "g8f6", "f1g2", "c8f5", "e1g1", "e7e6", "d2d3", "f8e7", "b1d2", "e8g8"},
    // ── Reti / Catalan: Black 6...Bg4! vs 6.Nh4 (Run 44 Game 18 fix) ──
    {"g1f3", "d7d5", "g2g3", "g8f6", "d2d4", "c7c6", "c2c3", "c8f5", "f1g2", "e7e6", "f3h4", "f5g4", "h2h3", "g4h5", "g3g4", "f6d7", "h4f3", "h5g6"},
    // ── Reti / Flank: Black against 2. c4 (Space clamping 2... d4!) ──
    {"g1f3", "d7d5", "c2c4", "d5d4", "g2g3", "b8c6", "f1g2", "e7e5", "d2d3", "g8f6", "e1g1", "f8e7", "e2e3", "e8g8", "e3d4", "e5d4"},
    // ── Reti / Flank: Black against 2. g3 (Capablanca KIA Neutralizer) ──
    {"g1f3", "d7d5", "g2g3", "g8f6", "f1g2", "c7c6", "e1g1", "c8f5", "d2d3", "e7e6", "b1d2", "h7h6", "d1e1", "f8e7", "e2e4", "f5h7"},
    // ── Reti / Flank: White against 2...c5 King's Indian Attack (Tier 3 refutation of Game 45) ──
    {"g1f3", "d7d5", "g2g3", "c7c5", "f1g2", "b8c6", "e1g1", "e7e5", "d2d3", "g8f6", "c2c4", "d5d4", "e2e3", "f8e7", "e3d4", "c5d4"},
    // ── Reti / Flank: White against 2.c4 d4 (Tier 3 refutation of Game 17) ──
    {"g1f3", "d7d5", "c2c4", "d5d4", "e2e3", "b8c6", "e3d4", "c6d4", "f3d4", "d8d4", "b1c3", "c7c6", "d2d3", "g8f6", "c1e3", "d8d8", "d3d4", "g7g6", "f1e2", "f8g7", "e1g1", "e8g8"},
    // ── Reti / Flank: White against 2...c5 3...e5 4...d4 (Tier 3 refutation of Game 45) ──
    {"g1f3", "d7d5", "g2g3", "c7c5", "f1g2", "b8c6", "e1g1", "e7e5", "d2d3", "g8f6", "c2c4", "d5d4", "e2e3", "f8e7", "e3d4", "e5d4", "f1e1", "e8g8", "c1f4", "c8f5", "f3e5"},
    // ── Reti / Flank: Black against 2.g3 3.d4 (Tier 3 refutation of Game 46) ──
    {"g1f3", "d7d5", "g2g3", "g8f6", "d2d4", "c7c6", "f1g2", "c8f5", "e1g1", "e7e6", "c2c4", "f8e7", "b1c3", "h7h6", "d1b3", "d8b6"},
    // ── Queen's Pawn / Reti 1.Nf3 d5 2.e3 Nf6 3.d4 Bf5! (Run 65 Game 18 fix) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "d2d4", "c8f5", "f1d3", "e7e6", "e1g1", "f8d6", "c2c4", "c7c6", "b1c3", "e8g8"},
    // ── Reti / QGA 6...Nf6 7.Qe2! (Run 65 Game 45 fix) ──
    {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "e7e6", "f1c4", "f8e7", "e1g1", "a7a6", "d2d4", "g8f6", "d1e2", "b7b5", "c4d3", "c8b7", "f1d1", "e8g8", "b1c3"},
    // ── Reti: Benko Counter 2.c4 d4 3.b4 f6 (Tier 3 refutation of Game 46) ──
    {"g1f3", "d7d5", "c2c4", "d5d4", "b2b4", "f7f6", "e2e3", "e7e5", "c4c5", "a7a5", "f1c4", "a5b4", "d1b3", "g8h6", "e3d4", "e5d4"},
    // ── Reti / Flank: White against 2.c4 dxc4 (Tier 3 refutation of Game 45) ──
    {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "g8f6", "f1c4", "e7e6", "d2d4", "c7c5", "e1g1", "a7a6", "d1e2", "b7b5", "c4b3", "c8b7"},
    // ── Reti Accepted: White 4.Bxc4 vs 3...e6 (Run 39 Game 45 fix) ──
    {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "e7e6", "f1c4", "g8f6", "d2d4", "c7c5", "e1g1", "a7a6", "d1e2", "b7b5", "c4b3", "c8b7"},
    // ── Reti / Flank: White 5.O-O vs 3...a6 4.Bxc4 c5 (Run 29 Game 45 fix) ──
    {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "a7a6", "f1c4", "c7c5", "e1g1", "g8f6", "d2d4", "e7e6", "d1e2", "b7b5", "c4b3", "c8b7"},
    // ── Reti Benoni: White 4.exd4 Central Counter vs 3...c5 (Run 41 Game 45 fix) ──
    {"g1f3", "d7d5", "c2c4", "d5d4", "e2e3", "c7c5", "e3d4", "c5d4", "d2d3", "b8c6", "g2g3", "e7e5", "f1g2", "f8d6", "e1g1", "g8e7"},
    // ── Reti Opening: White 4.d4! vs 3...exd5 QGD Transition (Run 45 Game 45 fix) ──
    {"g1f3", "d7d5", "c2c4", "e7e6", "c4d5", "e6d5", "d2d4", "g8f6", "b1c3", "c7c6", "c1g5", "f8e7", "e2e3", "e8g8"},


    // ── English: Four Knights (White Catalan setup) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "f8b4", "f1g2", "e8g8", "e1g1", "f8e8", "d2d3", "h7h6", "c1d2"},
    // ── English Opening: 2.Nf3 Nc6! Four Knights Transposition (Run 66 Game 16 fix) ──
    {"c2c4", "e7e5", "g1f3", "b8c6", "b1c3", "g8f6", "g2g3", "f8b4", "f1g2", "e8g8", "e1g1", "f8e8", "d2d3", "h7h6"},
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2", "d5b6", "e1g1", "f8e7", "d2d3", "e8g8", "c1e3"},
    // ── English: Reverse Dragon (Tier 3 refutation of Game 44) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2", "c8e6", "g1f3", "b8c6", "e1g1", "f8e7", "d2d4", "e5d4", "f3d4", "c6d4", "d1d4", "d5c3", "b2c3", "d8d4", "c3d4", "c7c6"},
    // ── English: Reverse Dragon 5.h4 Refutation (Tier 3 refutation of Game 44) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g2g3", "d7d5", "c4d5", "f6d5", "h2h4", "c8e6", "f1g2", "b8c6", "g1f3", "f8e7", "d2d3", "h7h6", "e1g1", "e8g8"},
    // ── English: Reverse Dragon 6.h4 Refutation (Tier 3 refutation of Game 44) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g2g3", "d7d5", "c4d5", "f6d5", "g1f3", "b8c6", "h2h4", "c8e6", "f1g2", "f8e7", "d2d3", "h7h6", "e1g1", "e8g8"},
    {"c2c4", "e7e5", "b1c3", "g8f6", "g2g3", "d7d5", "c4d5", "f6d5", "g1f3", "b8c6", "h2h4", "f8e7", "f1g2", "c8e6", "d2d3", "h7h6", "e1g1", "e8g8"},
    // ── English: White 2.d3 Refutation (Tier 3 refutation of Game 16) ──
    {"c2c4", "e7e5", "d2d3", "g8f6", "g1f3", "b8c6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2", "f8e7", "e1g1", "e8g8", "b1c3", "c8e6"},
    // ── English: Four Knights / Center Defense against 3.e3 (Tier 3 refutation of Game 16) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "e2e3", "b8c6", "a2a3", "d7d5", "c4d5", "f6d5", "d1c2", "f8e7", "g1f3", "e8g8", "f1e2", "c8e6"},
    // ── English: Four Knights / Center Counter vs 4.d3 (Tier 3 refutation of Game 16) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "e2e3", "b8c6", "d2d3", "d7d5", "c4d5", "f6d5", "g1f3", "f8e7", "f1e2", "e8g8", "e1g1", "c8e6"},
    // ── English: Four Knights / Center Counter 5...e4! vs 5.Nd5 (Tier 3 refutation of Game 16) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "e2e3", "b8c6", "g1f3", "f8b4", "c3d5", "e5e4", "d5b4", "c6b4", "f3d4", "e8g8", "a2a3", "b4c6", "d4c6", "d7c6"},
    // ── English: White vs 2... Nf6 3... Qe7 ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "d8e7", "e2e4", "b8c6", "f1e2", "g7g6", "d2d4", "e5d4", "f3d4", "f8g7", "c1e3", "e8g8", "e1g1"},
    // ── English: White vs 2... Nf6 3... d6 (Old Indian structure) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "d7d6", "d2d4", "b8d7", "e2e4", "f8e7", "f1e2", "e8g8", "e1g1", "c7c6"},
    // ── English Opening: White 5.Nxd4! vs 4...exd4 (Run 45 Game 15 fix) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "d7d6", "d2d4", "e5d4", "f3d4", "b8c6", "g2g3", "f8e7", "f1g2", "c8d7", "e1g1", "e8g8"},
    // ── English: White vs 2... Nf6 3... Bd6 (Tier 3 refutation of Game 15) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "f8d6", "g2g3", "e8g8", "f1g2", "f8e8", "e1g1", "c7c6", "d2d4", "e5d4", "d1d4", "d6c7"},
    // ── English: White vs 2... h6 Fianchetto Refutation (Tier 3 refutation of Game 43) ──
    {"c2c4", "e7e5", "b1c3", "h7h6", "g2g3", "g8f6", "f1g2", "b8c6", "g1f3", "f8c5", "e1g1", "e8g8", "d2d3", "d7d6", "a2a3", "a7a6", "b2b4", "c5a7", "c1b2"},
    {"c2c4", "e7e5", "b1c3", "h7h6", "g2g3", "f8c5", "f1g2", "g8f6", "e2e3", "d7d6", "g1e2", "b8c6", "e1g1", "e8g8", "d2d4", "c5b6", "a2a3", "a7a5"},
    // ── English: White vs 2...Nc6 3...Nf6 4...h6 Defense 5.Bg2! (Run 40 Game 15 fix) ──
    {"c2c4", "e7e5", "b1c3", "b8c6", "g2g3", "g8f6", "g1f3", "h7h6", "f1g2", "f8c5", "e1g1", "e8g8", "d2d3", "d7d6", "a2a3", "a7a5", "a1b1", "f8e8"},
    // ── English: White vs 2...Nc6 Fianchetto (Run 29 Game 43 fix) ──
    {"c2c4", "e7e5", "b1c3", "b8c6", "g2g3", "g7g6", "f1g2", "f8g7", "e2e3", "d7d6", "g1e2", "g8e7", "e1g1", "e8g8", "d2d3", "c8e6"},

    // ── English: Symmetrical Classical ──
    {"c2c4", "c7c5", "g1f3", "g8f6", "b1c3", "d7d5", "c4d5", "f6d5", "g2g3", "b8c6", "f1g2", "e7e6", "e1g1", "f8e7"},
    // ── English: Symmetrical Rubinstein ──
    {"c2c4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e6", "g2g3", "d8b6", "d4b3", "c6e5"},

    // ── Scotch Game: Classical 4...Bc5 line (Run 46 Game 32 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "e5d4", "f3d4", "f8c5", "c1e3", "d8f6", "c2c3", "g8e7", "f1c4", "e8g8", "e1g1", "b7b6"},
    // ── Italian Game: Black 6...d6! vs 6.O-O (Run 46 Game 20 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "a2a3", "g8f6", "b2b4", "c5b6", "e1g1", "d7d6", "d2d3", "e8g8", "c2c3", "a7a6", "b1d2", "c6e7"},
    // ── Italian Max Lange / Gambit: Black 5...exd4! (Run 46 Game 48 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "e1g1", "g8f6", "d2d4", "e5d4", "e4e5", "d7d5", "e5f6", "d5xc4", "f1e1", "c8e6", "f3g5", "d8d5", "b1c3", "d5f5"},
    // ── Sicilian Defense: Black 5...cxd4! vs 5.d4 (Run 46 Game 34 fix) ──
    {"e2e4", "c7c5", "g1e2", "b8c6", "b1c3", "g8f6", "g2g3", "d7d6", "d2d4", "c5d4", "e2d4", "g7g6", "f1g2", "f8g7", "d4e2", "e8g8", "e1g1", "c8d7"},
    // ── Queen's Pawn: White 3.c4! vs 1.d4 Nf6 2.Nf3 e6 (Run 46 Game 13 fix) ──
    {"d2d4", "g8f6", "g1f3", "e7e6", "c2c4", "d7d5", "b1c3", "f8e7", "c1g5", "e8g8", "e2e3", "h7h6", "g5h4", "b7b6"},
    {"d2d4", "g8f6", "g1f3", "e7e6", "c2c4", "b7b6", "g2g3", "c8a6", "b2b3", "f8b4", "c1d2", "b4e7", "f1g2", "c7c6", "e1g1", "d7d5"},
    {"d2d4", "g8f6", "g1f3", "e7e6", "c2c4", "f8b4", "c1d2", "d8e7", "g2g3", "b8c6", "b1c3", "b4c3", "d2c3", "f6e4", "a1c1", "e8g8"},
    // ── Queen's Gambit Accepted: White 7.Bb3! vs 6...b5 (Run 46 Game 29 fix) ──
    {"d2d4", "d7d5", "c2c4", "d5c4", "e2e3", "g8f6", "f1c4", "c7c5", "g1f3", "a7a6", "e1g1", "b7b5", "c4b3", "c8b7", "d1e2", "e7e6", "f1d1", "b8d7"},

    // ── French Advance: Black 3...c5! Mainline (Run 47 Game 8 fix) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "e4e5", "c7c5", "c2c3", "b8c6", "g1f3", "d8b6", "a2a3", "g8h6", "b2b4", "c5d4", "c3d4", "h6f5", "c1b2", "c8d7"},
    // ── Caro-Kann vs Queen Sortie 2...Qa5+ 3.Bd2 Qb6: White 4.Bc3! (Run 47 Game 37 fix) ──
    {"e2e4", "c7c6", "d2d4", "d8a5", "c1d2", "a5b6", "d2c3", "d7d5", "b1d2", "d5e4", "d2e4", "g8f6", "e4f6", "e7f6", "g1f3", "f8d6", "f1d3", "e8g8", "e1g1"},
    // ── Baltic Defense: White 5.Bf4! vs 4...cxd5 (Run 47 Game 39 fix) ──
    {"d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "c7c6", "b1c3", "c6d5", "c1f4", "e7e6", "e2e3", "b8c6", "g1f3", "f8d6", "f4d6", "d8d6", "f1d3", "g8e7", "e1g1", "e8g8"},
    // ── Italian vs 3...d6 4.d4 Be7: White 5.O-O! (Run 47 Game 19 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "d7d6", "d2d4", "f8e7", "e1g1", "g8f6", "f1e1", "e8g8", "h2h3", "a7a6", "c2c3", "c8d7", "b1d2"},
    // ── QP / Caro hybrid vs ...Qb6: White 8.Qd3! (Run 47 Game 9 fix) ──
    {"e2e4", "c7c6", "d2d4", "g7g6", "b1c3", "f8g7", "g1f3", "d7d5", "e4e5", "c8g4", "h2h3", "g4f3", "d1f3", "d8b6", "f3d3", "e7e6", "f1e2", "g8e7", "e1g1", "b8d7"},
    // ── Slav Defense vs 8...Qb6: White 9.Qc2! (Run 47 Game 23 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "b1c3", "a7a6", "g1f3", "e7e6", "f3e5", "b8d7", "c1f4", "d7e5", "f4e5", "d8b6", "d1c2", "c8d7", "e2e3", "a8c8", "f1d3", "g8f6"},
    // ── Reti / QGA vs 6...b5: White 7.Bb3! (Run 47 Game 17 fix) ──
    {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "e7e6", "f1c4", "a7a6", "d2d4", "c7c5", "e1g1", "b7b5", "c4b3", "c8b7", "a2a4", "b5b4", "b1d2", "g8f6", "d2c4", "b8d7"},

    // ── Italian Game vs 6.Bg5: Black 6...a6! (Run 48 Game 32 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "c1g5", "a7a6", "b1d2", "h7h6", "g5h4", "c5a7", "e1g1", "e8g8", "f1e1", "c8e6"},
    // ── French Defense vs 2.c3 3.e5: Black 3...c5! (Run 48 Game 36 fix) ──
    {"e2e4", "e7e6", "c2c3", "d7d5", "e4e5", "c7c5", "d2d4", "b8c6", "g1f3", "c8d7", "f1e2", "g8e7", "e1g1", "e7f5"},
    // ── Slav Accepted vs 6.Be2: Black 6...e6! (Run 48 Game 42 fix) ──
    {"d2d4", "g8f6", "g1f3", "d7d5", "c2c4", "c7c6", "b1c3", "d5c4", "e2e4", "b7b5", "f1e2", "e7e6", "e1g1", "f8e7", "e4e5", "f6d5", "c3e4", "e8g8", "b2b3", "c4b3", "a2b3", "b8d7"},
    // ── Reti / Slav vs 6.Nh4: Black 6...Bg6! (Run 48 Game 2 fix) ──
    {"e2e3", "g8f6", "g1f3", "d7d5", "c2c4", "c7c6", "b1c3", "c8f5", "f1e2", "e7e6", "f3h4", "f5g6", "h4g6", "h7g6", "d2d4", "f8d6", "g2g3", "b8d7", "e1g1", "d8e7"},
    // ── Sicilian Defense vs 2...h5: White 7.Be3! (Run 48 Game 33 fix) ──
    {"e2e4", "c7c5", "g1f3", "h7h5", "b1c3", "a7a6", "f1c4", "e7e6", "d2d4", "f8e7", "d4c5", "d8c7", "c1e3", "e7c5", "e3c5", "c7c5", "c4b3", "b8c6", "e1g1", "g8f6", "f1e1"},

    // ── Petrov Defense vs 3...Qe7: White 4.d4! (Run 49 Game 3 fix) ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d8e7", "d2d4", "d7d6", "e5f3", "e7e4", "f1e2", "c8f5", "c2c4", "f8e7", "b1c3", "e4c2", "e1g1", "c2d1", "f1d1"},
    // ── Petrov Defense vs 4...Qe7: White 5.Qe2! (Run 49 Game 31 fix) ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6", "e5f3", "d8e7", "d1e2", "c8g4", "d2d3", "b8c6", "c1e3", "d6d5", "b1d2", "e8c8", "e1c1", "d5e4", "d3e4"},
    // ── French Defense vs 2...Be7: White 5.Bd3! (Run 49 Games 7 & 35 fix) ──
    {"e2e4", "e7e6", "d2d4", "f8e7", "b1c3", "d7d5", "g1f3", "a7a5", "f1d3", "g8f6", "e1g1", "e8g8", "c1f4", "c7c6", "f1e1", "b8d7", "h2h3"},
    {"e2e4", "e7e6", "d2d4", "f8e7", "b1c3", "d7d5", "g1f3", "h7h6", "f1d3", "g8f6", "e1g1", "e8g8", "c1f4", "c7c6", "f1e1", "b8d7", "h2h3"},
    // ── Italian Game vs 6...a6: White 7.Re1! (Run 49 Game 20 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "d2d3", "g8f6", "e1g1", "d7d6", "c2c3", "a7a6", "f1e1", "c5a7", "b1d2", "e8g8", "h2h3", "c8e6", "c4b3", "f8e8", "d2f1", "h7h6"},
    // ── Slav Meran vs 5.Qc2 / 5.Bd3: Black 5...Nbd7! (Run 49 Games 18, 24, 40 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "g1f3", "e7e6", "d1c2", "b8d7", "b1c3", "f8d6", "f1e2", "e8g8", "e1g1", "d5c4", "e2c4", "b7b5", "c4e2", "c8b7"},
    {"d2d4", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "g1f3", "e7e6", "f1d3", "b8d7", "b1d2", "f8d6", "e1g1", "e8g8", "e3e4", "d5e4", "d2e4", "f6e4", "d3e4"},
    // ── French Exchange vs 4.g3: Black 4...Nf6! (Run 49 Game 36 fix) ──
    {"e2e4", "e7e6", "g1f3", "d7d5", "e4d5", "e6d5", "g2g3", "g8f6", "f1g2", "f8d6", "e1g1", "e8g8", "d2d4", "f8e8", "c2c3", "c7c6", "b1d2", "b8d7"},

    // ── Ruy Lopez Morphy vs 4...Bc5 5.c3 Nge7: White 6.O-O! (Run 50 Game 21 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "f8c5", "c2c3", "g8e7", "e1g1", "e8g8", "d2d4", "e5d4", "c3d4", "c5b6", "d4d5", "c6b8", "d5d6", "c7d6"},
    // ── French Defense vs 1...e6 2.d4 h6: White 6.Bd3! (Run 50 Game 29 fix) ──
    {"e2e4", "e7e6", "d2d4", "h7h6", "b1c3", "f8e7", "g1f3", "g8f6", "e4e5", "f6d5", "f1d3", "d7d6", "e1g1", "e8g8", "d1e2", "b8c6", "e2e4", "f7f5", "e5f6", "d5f6", "e4g6"},
    // ── Italian Game Giuoco Piano: Black 5...Nf6! (Run 50 Game 32 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "e1g1", "e8g8", "h2h3", "c5a7", "c4b3", "h7h6", "f1e1"},
    // ── Reti Opening vs 4.Be2: Black 4...Bf5! (Run 50 Game 18 fix) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "f1e2", "c8f5", "c4d5", "c6d5", "e1g1", "e7e6", "b2b3", "f8d6", "c1b2", "e8g8", "b1c3", "a7a6"},
    // ── Slav Defense Accepted vs 6.Nh4: Black 6...Bg6! (Run 50 Game 24 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "f3h4", "f5g6", "h4g6", "h7g6", "e2e3", "e7e6", "f1c4", "f8b4", "e1g1", "b8d7"},
    // ── Vienna Game vs 3.Nge2: Black 5...Nxe4! (Run 50 Game 4 fix) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "g1e2", "d7d5", "d2d4", "e5d4", "c3d5", "f6e4", "d1d4", "e4d6", "c1f4", "b8c6", "d4e3", "c8e6", "e1c1", "f8e7"},
    // ── French Defense Exchange: Black 7...O-O! (Run 50 Game 36 fix) ──
    {"e2e4", "e7e6", "b1c3", "d7d5", "e4d5", "e6d5", "d2d4", "g8f6", "c1g5", "c7c6", "f1d3", "f8e7", "g1e2", "e8g8", "d1d2", "f8e8", "e1g1", "b8d7"},
    // ── English Opening: White 8.b3! (Run 50 Game 43 fix) ──
    {"c2c4", "e7e5", "b1c3", "b8c6", "g2g3", "g8f6", "g1f3", "f8b4", "f1g2", "b4c3", "d2c3", "e8g8", "e1g1", "f8e8", "b2b3", "d7d6", "c1b2", "a7a5", "a2a4", "h7h6"},
    // ── English Opening 3.Qc2: Black 4...d5! Central Domination (Run 67 Game 16 fix) ──
    {"c2c4", "e7e5", "g1f3", "b8c6", "d1c2", "g8f6", "e2e3", "d7d5", "c4d5", "f6d5", "a2a3", "f8d6", "f1e2", "e8g8"},
    // ── Caro-Kann Advance 5.Nd2: Black Counter-Strikes 5...c5! (Run 67 Game 10 fix) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "c2c3", "e7e6", "b1d2", "c6c5", "g1f3", "b8c6", "f1e2", "c5d4", "c3d4", "g8e7", "e1g1"},
    // ── Vienna / Center Game 6.Qg3: Black King Safety 6...O-O! (Run 67 Game 32 fix) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "d2d4", "e5d4", "d1d4", "b8c6", "d4d3", "f8c5", "d3g3", "e8g8", "c1g5", "f8e8", "e1c1", "d7d6"},
    // ── Caro-Kann 3...a5 5...Nf6: White Bishop Development 6.Bf4! (Run 67 Game 9 fix) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "a7a5", "e4d5", "c6d5", "g1f3", "g8f6", "c1f4", "c8d7", "f1d3", "e7e6", "e1g1", "f8e7", "f1e1", "e8g8"},
    // ── French Defense vs 4.Bd3: Black Counter-Strikes 4...c5! (Run 68 Games 8 & 36 fix) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "f1d3", "c7c5", "e4d5", "c5d4", "c3e2", "d8d5", "g1f3", "b8c6", "e1g1", "f8e7", "c2c3", "d4c3", "e2c3", "d5d8"},
    // ── Reti / Queen's Pawn vs 4.Be2: Black Solid 4...e6! (Run 68 Game 18 fix) ──
    {"g1f3", "d7d5", "d2d4", "g8f6", "e2e3", "c8f5", "f1e2", "e7e6", "e1g1", "f8d6", "c2c4", "c7c6", "b1c3", "b8d7", "b2b3", "e8g8", "c1b2", "h7h6"},
    // ── English Four Knights 4...Bc5: White Harmonious Development 5.Bg2! (Run 68 Game 43 fix) ──
    {"c2c4", "e7e5", "b1c3", "b8c6", "g2g3", "g8f6", "g1f3", "f8c5", "f1g2", "e8g8", "e1g1", "d7d6", "d2d3", "a7a6", "a2a3", "h7h6", "b2b4", "c5a7", "c1b2"},
    // ── Reti / QGA 4...a6: White Harmonious Castling 5.O-O! (Run 68 Game 45 fix) ──
    {"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "c7c5", "f1c4", "a7a6", "e1g1", "g8f6", "d2d4", "e7e6", "d1e2", "b7b5", "c4b3", "c8b7", "f1d1", "b8d7"},
    // ── Sicilian 4.Qxd4 5.Qd1 Nf6 6.Bc4: Black Solid Scheveningen 6...e6! (Run 68 Game 6 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "d1d4", "b8c6", "d4d1", "g8f6", "b1c3", "e7e6", "f1e2", "f8e7", "e1g1", "e8g8", "c1f4", "a7a6", "a2a4", "b7b6"},
    // ── London / Slav vs 5.Bb5+: Black Solid 6...e6! (Run 70 Game 12 fix) ──
    {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "g1f3", "c8f5", "f1b5", "b8c6", "e1g1", "e7e6", "c2c4", "f8e7", "b1c3", "e8g8"},
    // ── London vs 5.Nc3: Black Restrains Nb5 with 5...a6! (Run 70 Game 14 fix) ──
    {"d2d4", "g8f6", "c1f4", "d7d5", "e2e3", "c7c5", "g1f3", "c8f5", "b1c3", "a7a6", "f1e2", "e7e6", "e1g1", "b8c6"},
    // ── Italian Giuoco Piano vs 6.Bd5: Black Castles Safely 6...O-O! (Run 70 Game 48 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d4", "e5d4", "c4d5", "e8g8", "e1g1", "d4c3", "b1c3", "d7d6", "h2h3"},
    // ── Baltic Defense: White Castles Safely 10.O-O! (Run 71 Game 39 fix) ──
    {"d2d4", "d7d5", "c2c4", "c8f5", "c4d5", "f5b1", "d1a4", "c7c6", "a1b1", "d8d5", "g1f3", "g7g6", "e2e3", "f8g7", "f1c4", "d5f5", "a4b3", "b8d7", "e1g1", "g8f6", "c4f7", "e8f8", "f7e6"},
    // ── Slav Defense: White Plays Solid 4.Nc3! vs 3...Nf6 (Run 72 Game 23 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "g8f6", "b1c3", "c6d5", "c1f4", "b8c6", "e2e3", "a7a6", "f1d3", "c8g4", "g1f3", "e7e6", "e1g1"},
    // ── Old Benoni: White Establishes Central Space Clamp with 2.d5! (Run 72 Game 29 fix) ──
    {"d2d4", "c7c5", "d4d5", "g8f6", "b1c3", "d7d6", "e2e4", "g7g6", "g1f3", "f8g7", "f1e2", "e8g8", "e1g1"},
    // ── Slav Defense: Black Preserves Bishop 5...Bg6! vs 4.Nbd2 5.Nh4 (Run 72 Game 24 fix) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1d2", "c8f5", "f3h4", "f5g6", "h4g6", "h7g6", "e2e3", "e7e6", "f1e2", "b8d7", "e1g1", "f8d6"},
    // ── Reti / Queen's Pawn: Black Retains Harmony with 4...Bf5! vs 4.a3 (Run 72 Game 18 fix) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "c7c6", "a2a3", "c8f5", "f1e2", "e7e6", "d2d4", "f8d6", "b1c3", "b8d7", "e1g1", "e8g8"},
    // ── Ruy Lopez Morphy Mainline: White 6.Re1! and 8.c3! (Run 73 Game 21 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "f1e1", "b7b5", "a4b3", "d7d6", "c2c3", "e8g8", "h2h3"},
    // ── London vs 4.Be2: Black Develops Solidly 4...Nc6! (Run 73 Game 12 fix) ──
    {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "f1e2", "b8c6", "g1f3", "c8f5", "e1g1", "e7e6", "c2c3", "f8d6", "f4d6", "d8d6"},
    // ── Caro-Kann Exchange: Black Maintains Pin 8...Bh5! vs 8.h3 (Run 73 Game 10 fix) ──
    {"e2e4", "c7c6", "c2c3", "d7d5", "e4d5", "c6d5", "d2d4", "b8c6", "f1d3", "g8f6", "g1f3", "c8g4", "c1f4", "e7e6", "h2h3", "g4h5", "e1g1", "f8d6"},
    // ── Caro-Kann Classical: White Dominates Center 10.c4! (Run 73 Game 9 fix) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4", "c3e4", "g8f6", "e4f6", "g7f6", "f1c4", "d8d6", "g1f3", "a7a6", "e1g1", "c8e6", "c4e6", "f7e6", "c2c4"},
    // ── Sicilian vs 3...Qa5+: White Solidifies with 12.Re1! (Run 73 Game 5 fix) ──
    {"e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "d8a5", "c1d2", "a5c7", "d4d5", "c6d8", "b1c3", "f7f6", "f1c4", "e7e5", "d5e6", "d7e6", "c3b5", "c7c6", "e1g1", "a7a6", "b5a3", "g8e7", "f1e1"},
    // ── Sicilian Najdorf: White Retreats 9.Be2! vs 8...Na5 (Run 74 Game 25 fix) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "c1e3", "e7e5", "d4f3", "b8c6", "f1c4", "c6a5", "c4e2", "f8e7", "e1g1", "e8g8", "a2a4"},
    // ── Petroff Defense: White Plays Solid 7.c3! vs 6...Bb4+ (Run 74 Game 31 fix) ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6", "e5f3", "f6e4", "d2d4", "d6d5", "f1d3", "f8b4", "c2c3", "b4d6", "e1g1", "e8g8", "c3c4", "c7c6", "b1c3"},
    // ── Old Indian / Rat: Black Harmonious 6...g6! vs 6.Qd2 (Run 74 Game 42 fix) ──
    {"d2d4", "g8f6", "c2c4", "d7d6", "b1c3", "e7e5", "e2e4", "e5d4", "d1d4", "b8c6", "d4d2", "g7g6", "b2b3", "f8g7", "c1b2", "e8g8", "f1d3", "f8e8", "g1e2"},
    // ── London vs 6.Ne5: Black Plays Solid 6...Nbd7! (Run 74 Game 2 fix) ──
    {"d2d4", "d7d5", "g1f3", "g8f6", "c1f4", "c7c5", "e2e3", "c8f5", "b1d2", "e7e6", "f3e5", "b8d7", "g2g4", "f5g6", "h2h4", "h7h6", "e5g6", "f7g6", "f1d3", "e8f7"},
    // ── French vs 2...b6: White Builds Center 5.c3! (Run 74 Game 7 fix) ──
    {"e2e4", "e7e6", "d2d4", "b7b6", "f1d3", "c8b7", "g1f3", "c7c5", "c2c3", "g8f6", "d1e2", "f8e7", "e1g1", "e8g8", "b1d2"},
    // ── Grünfeld vs 7.Bb5: Black Solidifies 7...Bd7! (Run 75 Game 28 fix) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "g1f3", "d7d5", "c4d5", "f6d5", "d1b3", "b8c6", "e2e4", "d5f6", "f1b5", "c8d7", "e4e5", "f6e4", "e1g1", "e7e6"},
    // ── Slav vs 7.Qb3: Black Trades Queens 7...Qb6! (Run 75 Game 30 fix) ──
    {"g1f3", "d7d5", "d2d4", "g8f6", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "b8c6", "e2e3", "c8f5", "d1b3", "d8b6", "b3b6", "a7b6", "b1c3", "e7e6", "f1b5", "f8b4"},
    // ── QGA vs 5...Nbd7: White Castles Safely 6.O-O! (Run 75 Game 29 fix) ──
    {"d2d4", "d7d5", "c2c4", "d5c4", "e2e3", "a7a6", "f1c4", "g8f6", "g1f3", "b8d7", "e1g1", "e7e6", "b1c3", "b7b5", "c4b3", "c8b7", "d1e2"},
    // ── Giuoco Piano vs 6.Nc3: Black Preserves Bishop 6...a6! (Run 75 Game 48 fix) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "e1g1", "g8f6", "d2d3", "d7d6", "b1c3", "a7a6", "a2a4", "e8g8", "h2h3", "h7h6", "c1e3", "c5e3", "f2e3", "c8e6"},
    // ── Caro-Kann Advance vs 4.h4: Black plays 4...h5! (Run 76.5 Game 10 fix) ──
    {"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "h2h4", "h7h5", "f1d3", "f5d3", "d1d3", "e7e6", "g1f3", "d8a5", "c1d2", "a5a6", "d3e3", "g8e7", "b1c3", "e7f5"},
};

#if __has_include("search/book_data.inl")
#include "search/book_data.inl"
#endif

void build_book() {
    s_book.clear();
    Position start_pos;
    start_pos.set_startpos();
    s_startpos_key = start_pos.zobrist_key();

    auto insert_line = [](const std::vector<std::string>& line) {
        Position pos;
        pos.set_startpos();
        for (const auto& uci_str : line) {
            uint64_t key = pos.zobrist_key();
            Move m = parse_uci_move(pos, uci_str);
            if (m.is_none()) {
                break;
            }
            auto& candidates = s_book[key];
            if (std::find(candidates.begin(), candidates.end(), m) == candidates.end()) {
                candidates.push_back(m);
            }
            pos.make_move(m);
        }
    };

    for (const auto& line : BOOK_LINES) {
        insert_line(line);
    }
#if __has_include("search/book_data.inl")
    for (size_t i = 0; i < NUM_WEB_BOOK_LINES; ++i) {
        Position pos;
        pos.set_startpos();
        std::istringstream iss(WEB_BOOK_LINES[i]);
        std::string uci_str;
        while (iss >> uci_str) {
            uint64_t key = pos.zobrist_key();
            Move m = parse_uci_move(pos, uci_str);
            if (m.is_none()) break;
            auto& candidates = s_book[key];
            if (std::find(candidates.begin(), candidates.end(), m) == candidates.end()) {
                candidates.push_back(m);
            }
            pos.make_move(m);
        }
    }
#endif
    s_initialized = true;
}

} // namespace

void init_opening_book() {
    std::call_once(s_init_flag, []() {
        build_book();
    });
}

Move get_book_move(Position& pos) {
    if (!s_book_enabled) {
        return Move::none();
    }
    if (!s_initialized) {
        init_opening_book();
    }
    // ── Pre-book priority overrides (fire even for positions not in the book table) ──
    // Scotch / Göring Move Order: when Black faces 1. e4 e5 2. d4 exd4 3. Nf3,
    // always play 3... Nc6! transposing to mainline Scotch Game (Run 54 Game 4 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP)) {
        Move nc6 = parse_uci_move(pos, "b8c6");
        if (!nc6.is_none()) return nc6;
    }
    // Sicilian Classical 3.Nc3 4.a4 5.h3: always play 5... e6! (Scheveningen) instead of 5... e5?! (Run 54 Game 34 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_H3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Italian Two Knights 4.d3 Be7: White must play 5. c3! to control the center and secure b3 (Run 54 Game 47 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move c3 = parse_uci_move(pos, "c2c3");
        if (!c3.is_none()) return c3;
    }
    // Italian Giuoco Piano 7.Bd2: Black MUST play 7... Bxd2+! instead of 7... O-O?! (Run 55 Game 48 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_B4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bxd2 = parse_uci_move(pos, "b4d2");
        if (!bxd2.is_none()) return bxd2;
    }
    // Queen's Pawn 3.g3 Bf5 4.Bg2: Black plays 4... e6! solidifying center (Run 55 Game 12 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Sicilian Moscow/Alapin 7.Re1: Black MUST play 7... e6! securing center (Run 64 Game 6 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Sicilian 3.Bc4 4.Nc3 5.d4 cxd4 6.Nxd4: Black plays 6... e6! Scheveningen counter (Run 64 Game 34 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Sicilian Moscow / Canal 4.Bb5+ Bd7 5.Bxd7+: Black recaptures 5... Qxd7! (Run 64 Game 26 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D7) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D8) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move qxd7 = parse_uci_move(pos, "d8d7");
        if (!qxd7.is_none()) return qxd7;
    }
    // French 3.Bb5+ Bd7 4.Bd3 Nf6 5.exd5: always recapture 5... exd5! (Run 51 Game 8 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move exd5 = parse_uci_move(pos, "e6d5");
        if (!exd5.is_none()) return exd5;
    }
    // English Opening: always play 3... Nc6! instead of premature 3... e4?! (Run 51 Game 16 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING)) {
        Move nc6 = parse_uci_move(pos, "b8c6");
        if (!nc6.is_none()) return nc6;
    }
    // Italian Giuoco Piano 4.d3: always play 6... O-O! instead of 6... Nd4?! (Run 51 Game 48 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING)) {
        Move oo = parse_uci_move(pos, "e8g8");
        if (!oo.is_none()) return oo;
    }
    // Sicilian Accelerated Dragon: always play 4. dxc5! when Black skips ...cxd4 (Run 51 Game 5 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G6) == make_piece(BLACK, PAWN)) {
        Move dxc5 = parse_uci_move(pos, "d4c5");
        if (!dxc5.is_none()) return dxc5;
    }
    // Reti Benoni: when White faces 1. Nf3 d5 2. c4 d4 (Black's pawn has advanced),
    // play 3. e3! immediately breaking Black's center into standard Benoni (Run 65 Game 17 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D8) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e3 = parse_uci_move(pos, "e2e3");
        if (!e3.is_none()) return e3;
    }
    // Italian Giuoco Piano 6.e5: Black MUST counter-attack with 6... d5! (Run 65 Game 20 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move d5 = parse_uci_move(pos, "d7d5");
        if (!d5.is_none()) return d5;
    }
    // Reti / Queen's Pawn 1.Nf3 d5 2.e3 Nf6 3.d4: Black plays 3... Bf5! (Run 65 Game 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bf5 = parse_uci_move(pos, "c8f5");
        if (!bf5.is_none()) return bf5;
    }
    // Center Game / Vienna 6.Be3: Black trades bishop 6... Bxe3! (Run 65 Game 4 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bxe3 = parse_uci_move(pos, "c5e3");
        if (!bxe3.is_none()) return bxe3;
    }
    // Reti / QGA 6... Nf6: White plays 7. Qe2! preparing e4 or b3 (Run 65 Game 45 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move qe2 = parse_uci_move(pos, "d1e2");
        if (!qe2.is_none()) return qe2;
    }
    // English Opening: when Black faces 1. c4 e5 2. Nf3, always play 2... Nc6! (Run 66 Game 16 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move nc6 = parse_uci_move(pos, "b8c6");
        if (!nc6.is_none()) return nc6;
    }
    // Sicilian Classical 4.h3: Black plays 4... e6! Scheveningen solid (Run 66 Game 34 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_H3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Italian Giuoco Piano 6.b4: Black retreats 6... Bb6! (Run 66 Game 48 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_B4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bb6 = parse_uci_move(pos, "c5b6");
        if (!bb6.is_none()) return bb6;
    }
    // Grünfeld 6.h4: Black counter-punches with 6... c5! (Run 66 Game 28 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_H4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // English Opening 3.Qc2 Nf6 4.e3: Black strikes center with 4... d5! (Run 67 Game 16 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move d5 = parse_uci_move(pos, "d7d5");
        if (!d5.is_none()) return d5;
    }
    // Caro-Kann Advance 5.Nd2: Black counter-strikes center with 5... c5! (Run 67 Game 10 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move c5 = parse_uci_move(pos, "c6c5");
        if (!c5.is_none()) return c5;
    }
    // Vienna / Center Game 6.Qg3: Black castles safely 6... O-O! (Run 67 Game 32 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move o_o = parse_uci_move(pos, "e8g8");
        if (!o_o.is_none()) return o_o;
    }
    // Caro-Kann 3...a5 5...Nf6: White develops bishop actively 6. Bf4! (Run 67 Game 9 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_A5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bf4 = parse_uci_move(pos, "c1f4");
        if (!bf4.is_none()) return bf4;
    }
    // French Defense 4.Bd3: Black strikes center immediately with 4... c5! (Run 68 Games 8 & 36 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // Slav Defense Exchange 4...Nc6: White plays solid 5. e3! (Run 68 Game 23 fix, removing bad 5.h4)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING)) {
        Move e3 = parse_uci_move(pos, "e2e3");
        if (!e3.is_none()) return e3;
    }
    // Reti / Queen's Pawn 4.Be2: Black plays solid 4... e6! (Run 68 Game 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // English Four Knights 4...Bc5: White develops bishop smoothly 5. Bg2! (Run 68 Game 43 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING)) {
        Move bg2 = parse_uci_move(pos, "f1g2");
        if (!bg2.is_none()) return bg2;
    }
    // Reti / QGA 4...a6: White castles solidly 5. O-O! (Run 68 Game 45 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING)) {
        Move o_o = parse_uci_move(pos, "e1g1");
        if (!o_o.is_none()) return o_o;
    }
    // Sicilian 4.Qxd4 Nc6 5.Qd1 Nf6 6.Bc4: Black plays solid 6... e6! Scheveningen (Run 68 Game 6 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // London/Slav vs 5.Bb5+ 6.O-O: Black plays solid 6... e6! (Run 70 Game 12 fix, refuses poisoned Qxb2 trap)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // London vs 5.Nc3: Black restrains Nb5 with 5... a6! (Run 70 Game 14 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move a6 = parse_uci_move(pos, "a7a6");
        if (!a6.is_none()) return a6;
    }
    // Italian Giuoco Piano vs 6.Bd5: Black castles safely 6... O-O! (Run 70 Game 48 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move oo = parse_uci_move(pos, "e8g8");
        if (!oo.is_none()) return oo;
    }
    // Baltic Defense 8.Bc4 Qf5 9.Qb3 Nd7: White castles safely 10. O-O! (Run 71 Game 39 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_G7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move oo = parse_uci_move(pos, "e1g1");
        if (!oo.is_none()) return oo;
    }
    // Slav Defense 3...Nf6: White plays solid 4.Nc3! (Run 72 Game 23 fix, refuses gambit bait)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move nc3 = parse_uci_move(pos, "b1c3");
        if (!nc3.is_none()) return nc3;
    }
    // Old Benoni 1.d4 c5: White establishes central space clamp with 2.d5! (Run 72 Game 29 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING) &&
        pos.fullmove_number() == 1) {
        Move d5 = parse_uci_move(pos, "d4d5");
        if (!d5.is_none()) return d5;
    }
    // Slav Defense vs 4.Nbd2 5.Nh4: Black preserves bishop with 5...Bg6! (Run 72 Game 24 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_H4) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bg6 = parse_uci_move(pos, "f5g6");
        if (!bg6.is_none()) return bg6;
    }
    // Reti / Queen's Pawn vs 4.a3: Black retains harmony with 4...Bf5! (Run 72 Game 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_A3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bf5 = parse_uci_move(pos, "c8f5");
        if (!bf5.is_none()) return bf5;
    }
    // Ruy Lopez Morphy Mainline 5...Be7: White plays 6. Re1! (Run 73 Game 21 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN)) {
        Move re1 = parse_uci_move(pos, "f1e1");
        if (!re1.is_none()) return re1;
    }
    // Ruy Lopez Morphy 6.Re1 b5 7.Bb3: White plays 8. c3! (Run 73 Game 21 fix, secures c2 retreat)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_B5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move c3 = parse_uci_move(pos, "c2c3");
        if (!c3.is_none()) return c3;
    }
    // London vs 4.Be2: Black plays solid 4...Nc6! (Run 73 Game 12 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move nc6 = parse_uci_move(pos, "b8c6");
        if (!nc6.is_none()) return nc6;
    }
    // Caro-Kann Exchange vs 8.h3: Black retreats 8...Bh5! (Run 73 Game 10 fix, maintains pin)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_H3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bh5 = parse_uci_move(pos, "g4h5");
        if (!bh5.is_none()) return bh5;
    }
    // Caro-Kann 9...fxe6: White plays solid 10.c4! (Run 73 Game 9 fix, central control)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move c4 = parse_uci_move(pos, "c2c4");
        if (!c4.is_none()) return c4;
    }
    // Sicilian vs 3...Qa5+: White plays solid 12.Re1! (Run 73 Game 5 fix, solidifies king & center)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_A3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move re1 = parse_uci_move(pos, "f1e1");
        if (!re1.is_none()) return re1;
    }
    // English Opening 1.c4 c5 2.Nf3 Nf6 3.Nc3 e6: White plays central 4.d4! (Run 74 Game 1 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move d4 = parse_uci_move(pos, "d2d4");
        if (!d4.is_none()) return d4;
    }
    // Sicilian Najdorf vs 8...Na5: White retreats 9.Be2! (Run 74 Game 25 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_A5) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move be2 = parse_uci_move(pos, "c4e2");
        if (!be2.is_none()) return be2;
    }
    // Petroff vs 6...Bb4+: White plays solid 7.c3! (Run 74 Game 31 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_B4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E4) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move c3 = parse_uci_move(pos, "c2c3");
        if (!c3.is_none()) return c3;
    }
    // Old Indian / Rat vs 6.Qd2: Black fianchettoes 6...g6! (Run 74 Game 42 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move g6 = parse_uci_move(pos, "g7g6");
        if (!g6.is_none()) return g6;
    }
    // London vs 6.Ne5: Black plays solid 6...Nbd7! (Run 74 Game 2 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move nbd7 = parse_uci_move(pos, "b8d7");
        if (!nbd7.is_none()) return nbd7;
    }
    // Grünfeld vs 7.Bb5: Black breaks pin with solid 7...Bd7! (Run 75 Game 28 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_B5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_G7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move bd7 = parse_uci_move(pos, "c8d7");
        if (!bd7.is_none()) return bd7;
    }
    // Slav vs 7.Qb3: Black trades queens with 7...Qb6! (Run 75 Game 30 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D8) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move qb6 = parse_uci_move(pos, "d8b6");
        if (!qb6.is_none()) return qb6;
    }
    // QGA vs 5...Nbd7: White castles safely 6.O-O! (Run 75 Game 29 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move o_o = parse_uci_move(pos, "e1g1");
        if (!o_o.is_none()) return o_o;
    }
    // Giuoco Piano vs 6.Nc3: Black preserves bishop with 6...a6! (Run 75 Game 48 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move a6 = parse_uci_move(pos, "a7a6");
        if (!a6.is_none()) return a6;
    }
    // Caro-Kann Advance vs 4.h4: Black plays 4...h5! stopping g4 bishop trap (Run 76.5 Game 10 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_H4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_H7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move h5 = parse_uci_move(pos, "h7h5");
        if (!h5.is_none()) return h5;
    }
    // Danish / Center Gambit vs 3.c3: Black plays 3...d5! (Mieses / Capablanca Defense, Games 4 & 32 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move d5 = parse_uci_move(pos, "d7d5");
        if (!d5.is_none()) return d5;
    }
    // French Steinitz 4...Nfd7: White always plays canonical 5.f4! (Game 1 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F2) == make_piece(WHITE, PAWN)) {
        Move f4 = parse_uci_move(pos, "f2f4");
        if (!f4.is_none()) return f4;
    }

    // ── External Polyglot Opening Book Check ──
    if (has_polyglot_book()) {
        Move poly_m = get_global_polyglot_book().get_move(pos);
        if (!poly_m.is_none()) {
            return poly_m;
        }
    }

    auto it = s_book.find(pos.zobrist_key());
    if (it == s_book.end() || it->second.empty()) {
        return Move::none();
    }
    const auto& candidates = it->second;
    if (candidates.size() == 1) {
        return candidates[0];
    }
    // From startpos, White plays a premier GM repertoire with true entropy and GM distribution:
    // 1. e4 (50% King's Pawn - dynamic, attacking)
    // 1. d4 (30% Queen's Pawn - classical, solid)
    // 1. c4 (12% English Opening - positional, hypermodern)
    // 1. Nf3 (8% Reti / Zukertort - flexible, transposing)
    if (pos.zobrist_key() == s_startpos_key) {
        static thread_local std::mt19937 start_rng([]() {
            std::random_device rd;
            return std::mt19937(rd());
        }());
        int r = std::uniform_int_distribution<int>(0, 99)(start_rng);
        Move e4 = parse_uci_move(pos, "e2e4");
        Move d4 = parse_uci_move(pos, "d2d4");
        Move c4 = parse_uci_move(pos, "c2c4");
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (r < 50 && !e4.is_none()) return e4;
        if (r < 80 && !d4.is_none()) return d4;
        if (r < 92 && !c4.is_none()) return c4;
        if (!nf3.is_none()) return nf3;
        if (!e4.is_none()) return e4;
    }
    // Ruy Lopez: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5, always play 3... a6 (Morphy Defense)
    // avoiding cramped passive sidelines like 3... Nge7 (Games 22 & 50)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_B5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move a6 = parse_uci_move(pos, "a7a6");
        if (!a6.is_none()) return a6;
    }
    // Ruy Lopez Exchange 5.O-O: Black plays 5... f6! (Lasker Defense) securing e5
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN)) {
        Move f6 = parse_uci_move(pos, "f7f6");
        if (!f6.is_none()) return f6;
    }
    // Ruy Lopez 4. Ba4: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4, always play 4... Nf6 (Mainline)
    // avoiding cramped passive sidelines like 4... d6 Modern Steinitz (Game 50)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move nf6 = parse_uci_move(pos, "g8f6");
        if (!nf6.is_none()) return nf6;
    }
    // Italian Game: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bc4, always play 3... Bc5 (Giuoco Piano)
    // avoiding cramped passive sidelines like 3... d6?! (Game 20)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move bc5 = parse_uci_move(pos, "f8c5");
        if (!bc5.is_none()) return bc5;
    }
    // Vienna Game: when White faces 1. e4 e5 2. Nc3 Nf6, always play 3. Nf3 (Three Knights / Four Knights)
    // avoiding the 3. Bc4?! Nxe4! Frankenstein-Dracula fork trick (Game 3)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // Open Game: when White faces 1. e4 e5, always play 2. Nf3
    // channeling directly into our dominant Italian Game and Ruy Lopez repertoires
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // Sicilian Defense: when White faces 1. e4 c5, always play 2. Nf3
    // channeling directly into our dominant Open Sicilian repertoire
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // French Defense: when White faces 1. e4 e6, always play 2. d4
    // establishing the full classical center
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move d4 = parse_uci_move(pos, "d2d4");
        if (!d4.is_none()) return d4;
    }
    // Caro-Kann Defense: when White faces 1. e4 c6, always play 2. d4
    // establishing the full classical center
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move d4 = parse_uci_move(pos, "d2d4");
        if (!d4.is_none()) return d4;
    }
    // Reti Opening: when White faces 1. Nf3 d5, always play 2. c4
    // heading into our heavily tested and winning Reti/Catalan lines
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN)) {
        Move c4 = parse_uci_move(pos, "c2c4");
        if (!c4.is_none()) return c4;
    }
    // English Opening: when White faces 1. c4 e5 2. Nc3 Nf6, always play 3. Nf3 (Four Knights)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // English Opening: when Black faces 1. c4 e5 2. d3, always play 2... Nf6
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT)) {
        Move nf6 = parse_uci_move(pos, "g8f6");
        if (!nf6.is_none()) return nf6;
    }
    // Reti Opening: when Black faces 1. Nf3 d5 2. d4 Nf6 3. g3, always play 3... c6 (Capablanca setup)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // Queen's Gambit: when Black faces 1. d4 d5 2. c4, always play 2... c6 (Slav Defense)
    // completely eliminating the unsound 2... a6? (Game 12)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // Queen's Pawn: when White faces 1. d4 d5, always play 2. c4 (Queen's Gambit)
    // establishing our dominant Queen's Gambit & Catalan setups and eliminating passive London setups (Game 11)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == NO_PIECE) {
        Move c4 = parse_uci_move(pos, "c2c4");
        if (!c4.is_none()) return c4;
    }
    // Queen's Pawn: when Black faces 1. d4 d5 2. Nf3 Nf6 3. e3, always play 3... c5
    // challenging White's center and avoiding passive 3... Nc6?! (Game 40)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // Black against 1. e4: always play 1... c5 (Sicilian Defense)
    // our highest-scoring weapon, avoiding cramped passive defenses like 1... d6 (Pirc/Philidor in Game 2)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT)) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // English Opening: when White faces 1. c4 e5, always play 2. Nc3
    // establishing dominant Four Knights / Reversed Sicilian structures (Game 43 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move nc3 = parse_uci_move(pos, "b1c3");
        if (!nc3.is_none()) return nc3;
    }
    // English Opening: when Black faces 1. c4 e5 2. Nc3, always play 2... Nf6
    // eliminating unsound sidelines like 2... h6?? (Game 16 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN)) {
        Move nf6 = parse_uci_move(pos, "g8f6");
        if (!nf6.is_none()) return nf6;
    }
    // Petroff Defense: when White's knight on e5 is attacked by pawn on d6, always retreat to f3
    // completely curing the Game 31 depth-5 blunder (5. Nc3??)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN)) {
        Move nf3 = parse_uci_move(pos, "e5f3");
        if (!nf3.is_none()) return nf3;
    }
    // Petroff Defense: when Black faces 4. Nc4 or 4. Nf3 after 1. e4 e5 2. Nf3 Nf6 3. Nxe5 d6, always recapture 4... Nxe4
    // curing Game 32 passive 4... Qe7?! (requires pawn on c7 to prevent misfiring on Open Sicilian)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == NO_PIECE &&
        pos.piece_on(SQ_E5) == NO_PIECE &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move nxe4 = parse_uci_move(pos, "f6e4");
        if (!nxe4.is_none()) return nxe4;
    }
    // Queen's Pawn: when Black faces 1. d4 d5 2. e3, always play 2... c6 (Slav structure)
    // avoiding premature ...Nc6?! cramps (Games 30, 40)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT)) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // Reti / English / QP hybrid: when Black faces 1. Nf3 (or 1. d4) d5 2. e3 Nf6 3. c4, always play 3... c6 (Slav structure)
    // avoiding premature ...Nc6?! cramps (Game 12 & 46 fix)
    if (pos.side_to_move() == BLACK &&
        (pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) || pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT)) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // Reti / London: when Black faces 1. Nf3 d5 2. d4 Nf6 3. Bf4, always play 3... c6 (Slav structure)
    // avoiding premature ...Nc6?! cramps (Game 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // Caro-Kann Defense: when White faces 1. e4 c6 2. d4 d5, always play 3. Nc3 (Classical Mainline)
    // completely eliminating offbeat 3. c4?! (Run 27 Game 9 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT)) {
        Move nc3 = parse_uci_move(pos, "b1c3");
        if (!nc3.is_none()) return nc3;
    }
    // Queen's Gambit Declined Exchange: when White faces 1. d4 d5 2. c4 e6 3. Nc3 Be7 4. cxd5 exd5, always play 5. Bf4
    // developing dark-square bishop, clamping c7, and preventing ...Nb4 tricks (Run 27 Game 11 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_E6) == NO_PIECE) {
        Move bf4 = parse_uci_move(pos, "c1f4");
        if (!bf4.is_none()) return bf4;
    }
    // Sicilian Defense: when White faces 1. e4 c5 2. Nf3 d6, always play 3. d4 (Open Sicilian)
    // channeling into dominant Open Sicilian and avoiding 3. Bc4 / 4. Ng5 lines (Run 27 Game 33 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move d4 = parse_uci_move(pos, "d2d4");
        if (!d4.is_none()) return d4;
    }
    // Petroff Defense: when Black plays 3... Nxe4?!, always play 4. Qe2! refuting the dubious knight capture
    // winning a clean central pawn (Run 27 Game 31 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move qe2 = parse_uci_move(pos, "d1e2");
        if (!qe2.is_none()) return qe2;
    }
    // London System: when Black faces 1. d4 Nf6 2. Bf4 d5 3. c3 (or 3. e3), always strike with 3... c5!
    // seizing queenside space and preventing cramped 3... Nc6?! lines (Run 27 Game 14 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        (pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) || pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN))) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // Queen's Pawn: when Black faces 1. d4 d5 2. Nf3 Nf6 3. c4 e6 4. e3, always play 4... c6 (Semi-Slav setup)
    // completely eliminating awkward 4... Nc6?! cramps (Run 28 Game 40 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // English Four Knights: when Black faces 1. c4 e5 2. Nc3 Nf6 3. e3 Nc6 4. Nf3 Bb4 5. Nd5, always play 5... e4!
    // seizing central space and avoiding passive 5... Ba5?! (Run 28 Game 16 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT)) {
        Move e4 = parse_uci_move(pos, "e5e4");
        if (!e4.is_none()) return e4;
    }
    // Italian Game: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 Nge7 4. d4 Na5, always play 5. Be2!
    // safely preserving the bishop pair and preventing queen obstruction / king displacement (Run 28 Game 47 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_A5) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, KNIGHT)) {
        Move be2 = parse_uci_move(pos, "c4e2");
        if (!be2.is_none()) return be2;
    }
    // Sicilian Defense: when Black faces 1. e4 c5 2. Nf3 d6 3. d4 cxd4 4. Nxd4 Nf6 5. Nc3, always play 5... a6 (Najdorf)
    // completely eliminating speculative blunder 5... Nxe4?? (Run 29 Game 26 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A7) == make_piece(BLACK, PAWN)) {
        Move a6 = parse_uci_move(pos, "a7a6");
        if (!a6.is_none()) return a6;
    }
    // English Opening: when White faces 1. c4 e5 2. Nc3 Nc6, always play 3. g3! (Fianchetto English)
    // establishing dominant control and avoiding passive 3. d3?! 4. e4?! (Run 29 Game 43 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP)) {
        Move g3 = parse_uci_move(pos, "g2g3");
        if (!g3.is_none()) return g3;
    }
    // Reti / Flank: when White faces 1. Nf3 d5 2. c4 dxc4 3. e3 a6 4. Bxc4 c5, always play 5. O-O!
    // castling safely and eliminating speculative 5. Ne5 / 6. Nxf7?? sacrifices (Run 29 Game 45 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING)) {
        Move o_o = parse_uci_move(pos, "e1g1");
        if (!o_o.is_none()) return o_o;
    }
    // King's Indian: when Black faces 1. d4 Nf6 2. c4 g6 3. Bf4, always play 3... Bg7!
    // developing smoothly and eliminating suicidal 3... Nh5?! (Run 29 Game 28 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP)) {
        Move bg7 = parse_uci_move(pos, "f8g7");
        if (!bg7.is_none()) return bg7;
    }
    // Ruy Lopez: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Bc4, always play 4... Bc5!
    // transposing directly into Giuoco Piano with a free tempo (Run 29 Game 22 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP)) {
        Move bc5 = parse_uci_move(pos, "f8c5");
        if (!bc5.is_none()) return bc5;
    }
    // Slav Defense Exchange: when Black faces 1. d4 d5 2. c4 c6 3. cxd5 cxd5 4. Nc3 Nf6 5. Bf4, always play 5... Bf5!
    // developing the light-squared bishop actively before e7-e6, achieving complete equality (Run 30 Game 24 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_C6) == NO_PIECE &&
        pos.piece_on(SQ_C7) == NO_PIECE) {
        Move bf5 = parse_uci_move(pos, "c8f5");
        if (!bf5.is_none()) return bf5;
    }
    // Caro-Kann: when White faces 1. e4 c6 2. d4 d5 3. Nc3 Qa5, always play 4. Bd2!
    // breaking the pin on c3 and threatening exd5 followed by discovered attack on the queen (Run 30 Game 9 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A5) == make_piece(BLACK, QUEEN)) {
        Move bd2 = parse_uci_move(pos, "c1d2");
        if (!bd2.is_none()) return bd2;
    }
    // Reti / Flank: when Black faces 1. Nf3 d5 2. e3 Nf6 3. c3, always play 3... c6! (Slav triangle)
    // establishing solid triangle and preventing awkward 3... Nc6?! lines (Run 30 Game 46 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // Caro-Kann Defense: when Black faces 1. e4 c6 2. d4, always play 2... d5!
    // completely eliminating passive 2... d6?! transposition (Run 30 Game 10 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT)) {
        Move d5 = parse_uci_move(pos, "d7d5");
        if (!d5.is_none()) return d5;
    }
    // Ruy Lopez: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 Qf6, always play 4. Nc3!
    // punishing early queen outing by threatening Nd5 with unstoppable initiative (Run 30 Game 21 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT)) {
        Move nc3 = parse_uci_move(pos, "b1c3");
        if (!nc3.is_none()) return nc3;
    }
    // Open Sicilian: when White faces 1. e4 c5 2. Nf3 (any) 3. d4 cxd4, always play 4. Nxd4!
    // capturing centrally with knight and entering dominant Open Sicilian mainlines (Run 30 & Run 35 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == NO_PIECE &&
        pos.piece_on(SQ_D2) == NO_PIECE &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN)) {
        Move nxd4 = parse_uci_move(pos, "f3d4");
        if (!nxd4.is_none()) return nxd4;
    }
    // Sicilian Defense: when Black faces 1. e4 c5 2. Nf3, always play 2... d6!
    // entering our battle-tested Najdorf / Classical structures and eliminating 2... g6 side-traps (Run 30 Game 30 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT)) {
        Move d6 = parse_uci_move(pos, "d7d6");
        if (!d6.is_none()) return d6;
    }
    // Slav Defense: when Black faces 1. d4 d5 2. c4 c6 3. Nc3 Nf6 4. e3, always play 4... e6! (Semi-Slav)
    // protecting d5, solidifying b7 against Qb3, and eliminating unsound 4... Bg4?! (Run 31 Game 24 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // QGD Exchange: when Black faces 1. d4 Nf6 2. Nf3 d5 3. c4 e6 4. Nc3 Be7 5. cxd5, always play 5... exd5!
    // completely eliminating shallow castling blunders like 5... O-O?? (Run 31 Game 42 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C4) == NO_PIECE) {
        Move exd5 = parse_uci_move(pos, "e6d5");
        if (!exd5.is_none()) return exd5;
    }
    // Ruy Lopez / Italian: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Bc4 Bc5 5. O-O, always play 5... Nf6!
    // developing smoothly into classical Giuoco Piano and avoiding premature flank moves (Run 31 Game 50 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING)) {
        Move nf6 = parse_uci_move(pos, "g8f6");
        if (!nf6.is_none()) return nf6;
    }
    // Italian vs Philidor: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 d6 4. d4 h6 5. dxe5 Bg4 6. exd6 Nf6, always play 7. O-O!
    // securing king safety and consolidating pawn advantage rather than greedy 7. dxc7?! (Run 31 Game 47 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_G4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT)) {
        Move o_o = parse_uci_move(pos, "e1g1");
        if (!o_o.is_none()) return o_o;
    }
    // Caro-Kann: when White faces 1. e4 c6 2. d4 d6 3. Nc3 e5 4. Bc4 Be7 5. dxe5 dxe5 6. Qh5 g6 7. Qxe5 Nf6, always play 8. Nf3!
    // developing smoothly, preparing castling, and maintaining pawn advantage (Run 31 Game 37 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // Ruy Lopez Cozio: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 Nge7 4. O-O d6, always play 5. c3!
    // solidifying the center and preserving the bishop pair against ...a6 / ...b5 (Run 32 Game 21 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN)) {
        Move c3 = parse_uci_move(pos, "c2c3");
        if (!c3.is_none()) return c3;
    }
    // Italian vs Philidor: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 d6 4. d4 Bg4, always play 5. c3!
    // keeping king pawn shelter solid and threatening Qb3 with decisive double attack on b7/f7 (Run 32 Game 19 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN)) {
        Move c3 = parse_uci_move(pos, "c2c3");
        if (!c3.is_none()) return c3;
    }
    // King's Indian: when Black faces 1. d4 Nf6 2. c4 g6 3. Bf4 Bg7 4. e3, always play 4... O-O!
    // castling safely into sound fortress and banishing premature 4... Nh5?! (Run 32 Game 28 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING)) {
        Move o_o = parse_uci_move(pos, "e8g8");
        if (!o_o.is_none()) return o_o;
    }
    // Semi-Slav: when Black faces 1. d4 d5 2. c4 c6 3. e3 Nf6 4. Nc3 e6 5. Nf3 Nbd7 6. Be2, always play 6... Bd6!
    // developing harmoniously and preparing O-O, avoiding uncastled 6... Bb4?! (Run 32 Game 24 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP)) {
        Move bd6 = parse_uci_move(pos, "f8d6");
        if (!bd6.is_none()) return bd6;
    }
    // Queen's Gambit / Baltic: when White faces 1. d4 d5 2. c4 Bf5, always play 3. cxd5!
    // seizing the center and punishing premature bishop outing (Run 32 Game 11 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C8) == NO_PIECE) {
        Move cxd5 = parse_uci_move(pos, "c4d5");
        if (!cxd5.is_none()) return cxd5;
    }
    // Baltic Defense: when White faces 1. d4 d5 2. c4 Bf5 3. cxd5 Nf6, always play 4. Qa4+!
    // pinning down the queenside, winning a clean pawn and preventing ...Nxd5 centralization (Run 33 Game 11 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_C8) == NO_PIECE) {
        Move qa4 = parse_uci_move(pos, "d1a4");
        if (!qa4.is_none()) return qa4;
    }
    // Reti Opening: when Black faces 1. Nf3 d5 2. c4, always play 2... c6! (Slav triangle)
    // completely eliminating open center concessions like 2... dxc4 3. e4! (Run 33 Game 46 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == NO_PIECE) {
        Move c6 = parse_uci_move(pos, "c7c6");
        if (!c6.is_none()) return c6;
    }
    // Nimzo-Indian Rubinstein: when White faces 1. d4 Nf6 2. c4 e6 3. Nc3 Bb4 4. e3 d5, always play 5. Nf3!
    // developing naturally and eliminating passive unpinning moves like 5. Bd2?! (Run 33 Game 13 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // English Opening: when White faces 1. c4 e5 2. Nc3 h6 3. g3 Bc5, always play 4. Bg2!
    // fianchettoing the king's bishop safely (Run 33 Game 43 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_H6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP)) {
        Move bg2 = parse_uci_move(pos, "f1g2");
        if (!bg2.is_none()) return bg2;
    }
    // Closed Sicilian: when Black faces 1. e4 c5 2. Nc3 Nc6 3. Bb5, always play 3... g6!
    // fianchettoing the king's bishop safely and neutralizing Grand Prix / Bb5 attack (Run 34 Game 6 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_G7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN)) {
        Move g6 = parse_uci_move(pos, "g7g6");
        if (!g6.is_none()) return g6;
    }
    // Elephant Gambit: when White faces 1. e4 e5 2. Nf3 d5 3. exd5 Bd6 4. d4 Nd7, always play 5. dxe5!
    // securing a solid pawn plus and central superiority (Run 34 Game 31 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT)) {
        Move dxe5 = parse_uci_move(pos, "d4e5");
        if (!dxe5.is_none()) return dxe5;
    }
    // Caro-Kann Advance: when Black faces 1. e4 c6 2. d4 d5 3. e5 Bf5 4. c3, always play 4... e6!
    // building a granite pawn chain before striking with ...c5 (Run 34 Game 38 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Reti / Larsen: when Black faces 1. Nf3 d5 2. e3 Nf6 3. b3, always play 3... c5!
    // staking claim to central space and preparing sound development (Run 34 Game 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // Ruy Lopez Deferred Exchange: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. Bxc6 dxc6 6. Qe2, always play 6... Bd6!
    // solidly defending e5, developing harmoniously and preparing O-O (Run 35 Game 22 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP)) {
        Move bd6 = parse_uci_move(pos, "f8d6");
        if (!bd6.is_none()) return bd6;
    }
    // QGD Charousek / Petrosian: when White faces 1. d4 d5 2. c4 e6 3. Nc3 Be7, always play 4. Nf3!
    // maintaining central tension and classical development, avoiding premature 4. cxd5 (Run 35 Game 39 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // Semi-Slav Meran: when Black faces 1. d4 d5 2. c4 c6 3. Nf3 Nf6 4. e3 e6 5. Bd3 dxc4 6. Bxc4, always play 6... Nbd7!
    // establishing solid classical Meran piece coordination and preparing ...b5 (Run 35 Game 40 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT)) {
        Move nbd7 = parse_uci_move(pos, "b8d7");
        if (!nbd7.is_none()) return nbd7;
    }
    // Slav Defense Exchange: when Black faces 1. Nf3 d5 2. c4 c6 3. cxd5 (or 1. d4 d5 2. c4 c6 3. cxd5), always play 3... cxd5!
    // recapturing centrally, maintaining pawn parity and avoiding unsound 3... Nf6?! (Run 36 Game 46 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == NO_PIECE) {
        Move cxd5 = parse_uci_move(pos, "c6d5");
        if (!cxd5.is_none()) return cxd5;
    }
    // Queen's Pawn: when Black faces 1. d4 d5 2. Nf3, always play 2... Nf6!
    // developing knight centrally and eliminating awkward 2... a6?! lines (Run 36 Game 12 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == NO_PIECE) {
        Move nf6 = parse_uci_move(pos, "g8f6");
        if (!nf6.is_none()) return nf6;
    }
    // Ruy Lopez Morphy: when Black faces 4. Bc4 Bc5 5. O-O Nf6 6. Re1 d6 7. c3 Bg4 8. a4, always play 8... a5!
    // locking the queenside space and preventing the trapped knight 8... Na5?! (Run 36 Game 50 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G4) == make_piece(BLACK, BISHOP)) {
        Move a5 = parse_uci_move(pos, "a6a5");
        if (!a5.is_none()) return a5;
    }
    // French Defense: when White faces 1. e4 e6 2. d4 d5, always play 3. Nc3! (Classical / Paulsen)
    // maintaining central tension and full board control, avoiding sterile 3. exd5?! (Run 37 Game 35 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT)) {
        Move nc3 = parse_uci_move(pos, "b1c3");
        if (!nc3.is_none()) return nc3;
    }
    // French Defense Tarrasch: when Black faces 1. e4 e6 2. d4 d5 3. Nd2, always play 3... c5! (Open Tarrasch)
    // striking White's pawn center immediately and eliminating passive 3... Nc6?! (Run 37 Game 36 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT)) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // Open Game: when White faces 1. e4 e5 2. Nf3 Nc6 3. Nc3 g6 4. d4 exd4 5. Nxd4 Bg7, always play 6. Be3!
    // solidifying the d4 knight, preserving central superiority and avoiding premature 8. Nxc6?! (Run 37 Game 1 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G7) == make_piece(BLACK, BISHOP)) {
        Move be3 = parse_uci_move(pos, "c1e3");
        if (!be3.is_none()) return be3;
    }
    // King's Indian / QP: when White faces 1. d4 Nf6 2. c4 d6 3. Nc3 e5, always play 4. Nf3!
    // developing naturally and maintaining central clamp, avoiding 4. g3?! (Run 37 Game 30 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move nf3 = parse_uci_move(pos, "g1f3");
        if (!nf3.is_none()) return nf3;
    }
    // Vienna Game: when Black faces 1. e4 e5 2. Nc3 Nf6 3. d4, always play 3... exd4!
    // eliminating 31-ply mate loss from 3... Bb4?! (Run 39 Game 4 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN)) {
        Move exd4 = parse_uci_move(pos, "e5d4");
        if (!exd4.is_none()) return exd4;
    }
    // French Advance: when Black faces 1. e4 e6 2. Nf3 d5 3. e5 c5 4. Na3 Nc6 5. c3, always play 5... Nge7!
    // securing king development and eliminating 6... f6?! weaknesses (Run 39 Game 8 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT)) {
        Move nge7 = parse_uci_move(pos, "g8e7");
        if (!nge7.is_none()) return nge7;
    }
    // Open Sicilian: when Black faces 1. e4 c5 2. Nc3 Nc6 3. Nf3 Nf6 4. d4, always play 4... cxd4!
    // seizing central pawn and avoiding isolated pawn weaknesses from 4... d5?! (Run 39 Game 34 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D2) == NO_PIECE) {
        Move cxd4 = parse_uci_move(pos, "c5d4");
        if (!cxd4.is_none()) return cxd4;
    }
    // Reti Accepted: when White faces 1. Nf3 d5 2. c4 dxc4 3. e3 e6, always play 4. Bxc4!
    // regaining pawn with initiative and avoiding kingside weakening moves (Run 39 Game 45 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP)) {
        Move bxc4 = parse_uci_move(pos, "f1c4");
        if (!bxc4.is_none()) return bxc4;
    }
    // Slav Defense Accepted: when Black faces 1. d4 d5 2. c4 c6 3. Nf3 Nf6 4. Nc3 dxc4 5. e3 b5 6. a4, always play 6... b4!
    // kicking the c3 knight and completely eliminating the 9. Ne5 / Qf3+ trap (Run 40 Game 40 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT)) {
        Move b4 = parse_uci_move(pos, "b5b4");
        if (!b4.is_none()) return b4;
    }
    // English Opening: when White faces 1. c4 e5 2. Nc3 Nc6 3. g3 Nf6 4. Nf3 h6, always play 5. Bg2!
    // controlling central light squares (d5, e4) and eliminating premature 5. e4? (Run 40 Game 15 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_H6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP)) {
        Move bg2 = parse_uci_move(pos, "f1g2");
        if (!bg2.is_none()) return bg2;
    }
    // Italian Game: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 Nf6, always play 4. d3! (Giuoco Pianissimo)
    // establishing solid central control and avoiding sharp tactical two knights complications (Run 40 Game 47 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move d3 = parse_uci_move(pos, "d2d3");
        if (!d3.is_none()) return d3;
    }
    // French Defense Winawer: when White faces 1. e4 e6 2. d4 d5 3. Nc3 Bb4 4. e5 c5, always play 5. a3!
    // forcing the exchange on c3 immediately and preserving structural dominance (Run 40 Game 29 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A2) == make_piece(WHITE, PAWN)) {
        Move a3 = parse_uci_move(pos, "a2a3");
        if (!a3.is_none()) return a3;
    }
    // Open Game: when Black faces 1. e4 e5 2. Nf3, always play 2... Nc6!
    // defending e5 and channeling directly into Ruy Lopez/Italian/Scotch repertoires,
    // eliminating Elephant Gambit 2... d5? blunders (Run 41 Games 4 & 32 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == NO_PIECE) {
        Move nc6 = parse_uci_move(pos, "b8c6");
        if (!nc6.is_none()) return nc6;
    }
    // Slav Defense / Gruenfeld: when White faces 1. Nf3 Nf6 2. d4 d5 3. c4 c6 4. Nc3 g6 5. Bf4 Qb6,
    // always play 6. Qb3! contesting the b-file, guarding b2 and preventing 6... Qxb2 queenside infiltration (Run 41 Game 29 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN)) {
        Move qb3 = parse_uci_move(pos, "d1b3");
        if (!qb3.is_none()) return qb3;
    }
    // French Classical: when Black faces 1. e4 e6 2. d4 d5 3. Nc3 Nf6 4. Bg5 Be7 5. exd5,
    // always play 5... exd5! restoring material equality and central balance, eliminating 5... O-O?! pawn loss (Run 41 Game 8 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP)) {
        Move exd5 = parse_uci_move(pos, "e6d5");
        if (!exd5.is_none()) return exd5;
    }
    // Reti Benoni: when White faces 1. Nf3 d5 2. c4 d4 3. e3 c5,
    // always play 4. exd4! breaking the advanced black wedge and maintaining sound development (Run 41 Game 45 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP)) {
        Move exd4 = parse_uci_move(pos, "e3d4");
        if (!exd4.is_none()) return exd4;
    }
    // Slav Defense: when Black faces an early 4. Qb3 attacking b7 and pressure on d5,
    // always play 4... e6! locking a granite pawn triangle and neutralizing queen pressure (Run 42 Games 12 & 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // London System: when Black faces 1. d4 d5 2. Bf4 Nf6 3. e3 c5 4. Nc3,
    // always play 4... a6! taking the b5 square away and eliminating Nb5 / Nc7+ threats (Run 42 Game 40 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_A7) == make_piece(BLACK, PAWN)) {
        Move a6 = parse_uci_move(pos, "a7a6");
        if (!a6.is_none()) return a6;
    }
    // Ruy Lopez Exchange: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Bxc6 dxc6 5. a4,
    // always play 5... f6! establishing the solid Lasker/Rubinstein King's Indian fortress defense (Run 42 Game 50 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == NO_PIECE &&
        pos.piece_on(SQ_D8) == make_piece(BLACK, QUEEN)) {
        Move f6 = parse_uci_move(pos, "f7f6");
        if (!f6.is_none()) return f6;
    }
    // Grünfeld Defense: when Black faces 1. d4 Nf6 2. c4 g6 3. Nf3 d5 4. cxd5,
    // always recapture 4... Nxd5! maintaining central counter-play and piece activity (Run 42 Game 28 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C4) == NO_PIECE) {
        Move nxd5 = parse_uci_move(pos, "f6d5");
        if (!nxd5.is_none()) return nxd5;
    }
    // Petrov / Stafford Gambit: when White faces 1. e4 e5 2. Nf3 Nf6 3. Nxe5 Nc6,
    // always play 4. Nxc6! liquidating the active knight and refuting the gambit with +1.5 pawn advantage (Run 42 Game 1 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN)) {
        Move nxc6 = parse_uci_move(pos, "e5c6");
        if (!nxc6.is_none()) return nxc6;
    }
    // Ruy Lopez Morphy Defense: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6,
    // always play 4. Ba4! (GM gold standard), eliminating 4. Bc4?! book typo (Run 43 Game 49 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move ba4 = parse_uci_move(pos, "b5a4");
        if (!ba4.is_none()) return ba4;
    }
    // French Classical / Exchange: when Black faces 1. e4 e6 2. d4 d5 3. Nc3 Nf6 4. exd5,
    // always play 4... exd5! maintaining pawn symmetry and central control, avoiding 4... Nxd5?! (Run 43 Game 8 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_D7) == NO_PIECE &&
        pos.piece_on(SQ_E4) == NO_PIECE) {
        Move exd5 = parse_uci_move(pos, "e6d5");
        if (!exd5.is_none()) return exd5;
    }
    // Slav Defense: when Black with Bg4 faces 6. Qb3 attacking b7,
    // always play 6... Qc8! defending b7, avoiding 6... Bxf3? 7. Qxb7! blunder (Run 43 Game 30 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_G4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_B7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D8) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT)) {
        Move qc8 = parse_uci_move(pos, "d8c8");
        if (!qc8.is_none()) return qc8;
    }
    // Italian Game / Giuoco Piano: when Black with Bb6 faces a4 flank expansion threatening a5 bishop trap,
    // always play 8... a6! securing the a7 escape square for the dark-squared bishop (Run 43 Game 48 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_A7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move a6 = parse_uci_move(pos, "a7a6");
        if (!a6.is_none()) return a6;
    }
    // Vienna Gambit: when Black faces 1. e4 e5 2. Nc3 Nf6 3. f4 d5 4. exd5,
    // always play 4... e4! seizing central control and clamping White's kingside (Run 43 Game 32 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D7) == NO_PIECE &&
        pos.piece_on(SQ_E4) == NO_PIECE) {
        Move e4 = parse_uci_move(pos, "e5e4");
        if (!e4.is_none()) return e4;
    }
    // Ruy Lopez Exchange: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Bxc6 dxc6 5. d3,
    // always play 5... f6! establishing the solid Lasker/Rubinstein King's Indian fortress defense (Run 44 Game 22 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == NO_PIECE &&
        pos.piece_on(SQ_D8) == make_piece(BLACK, QUEEN)) {
        Move f6 = parse_uci_move(pos, "f7f6");
        if (!f6.is_none()) return f6;
    }
    // Scotch Game: when White faces 1. e4 e5 2. Nf3 Nc6 3. d4 d5 4. exd5 Qxd5 5. Nc3 Bb4,
    // always play 6. Bd2! breaking the pin and threatening Nxd5, dominating with +2.0 advantage (Run 44 Game 31 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_B4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D4) == NO_PIECE) {
        Move bd2 = parse_uci_move(pos, "c1d2");
        if (!bd2.is_none()) return bd2;
    }
    // French Defense: when Black faces 12. a3 with bishop on b4 in Steinitz/Paulsen,
    // always retreat 12... Be7! preserving the bishop on the kingside and eliminating the b4 trap (Run 44 Game 8 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_B4) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_A3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F2) == make_piece(WHITE, KING)) {
        Move be7 = parse_uci_move(pos, "b4e7");
        if (!be7.is_none()) return be7;
    }
    // Sicilian Defense: when Black faces 1. e4 c5 2. Nf3 d6 3. d4 cxd4 4. Bc4,
    // always play 4... e6! blunting White's bishop and controlling the center (Run 44 Game 26 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == NO_PIECE) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Reti / Catalan: when Black with Bf5 faces 6. Nh4 attacking the bishop,
    // always play 6... Bg4! provoking kingside weaknesses and preserving the bishop pair (Run 44 Game 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_H4) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT)) {
        Move bg4 = parse_uci_move(pos, "f5g4");
        if (!bg4.is_none()) return bg4;
    }
    // Slav Defense Exchange: when White faces 1. d4 d5 2. c4 c6 3. cxd5 cxd5 4. Bf4 Qb6,
    // always play 5. Qc2! defending b2, controlling the c-file and pinning c8 bishop (Run 45 Game 23 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_C6) == NO_PIECE &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP)) {
        Move qc2 = parse_uci_move(pos, "d1c2");
        if (!qc2.is_none()) return qc2;
    }
    // Slav Defense Exchange: when White with Nc3, Bf4 faces Qb6,
    // always play 6. Qb3! defending b2 and challenging Black's queen (Run 45 Game 23 auxiliary fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN)) {
        Move qb3 = parse_uci_move(pos, "d1b3");
        if (!qb3.is_none()) return qb3;
    }
    // Ruy Lopez Arkhangelsk: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 b5 5. Bb3 Bb7,
    // always play 6. c3! securing the c2 retreat square and preparing d2-d4 dominance (Run 45 Game 21 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_B3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) {
        Move c3 = parse_uci_move(pos, "c2c3");
        if (!c3.is_none()) return c3;
    }
    // English Opening: when White faces 1. c4 e5 2. Nc3 Nf6 3. Nf3 d6 4. d4 exd4,
    // always recapture 5. Nxd4! maintaining Knights before Queens and king safety (Run 45 Game 15 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E5) == NO_PIECE &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN)) {
        Move nxd4 = parse_uci_move(pos, "f3d4");
        if (!nxd4.is_none()) return nxd4;
    }
    // Reti Opening: when White faces 1. Nf3 d5 2. c4 e6 3. cxd5 exd5,
    // always play 4. d4! transposing to QGD Exchange with solid central control (Run 45 Game 45 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E6) == NO_PIECE &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP)) {
        Move d4 = parse_uci_move(pos, "d2d4");
        if (!d4.is_none()) return d4;
    }
    // Ruy Lopez Deferred Exchange: when Black faces 4. Ba4 Nf6 5. Bxc6 dxc6 6. d3,
    // always play 6... Bd6! solidifying e5, preparing O-O, and keeping bishop pair (Run 45 Game 4 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C7) == NO_PIECE &&
        pos.piece_on(SQ_D7) == NO_PIECE) {
        Move bd6 = parse_uci_move(pos, "f8d6");
        if (!bd6.is_none()) return bd6;
    }
    // French Classical: when White faces 1. e4 e6 2. d4 d5 3. Nc3 Nf6,
    // always play 4. e5! (Steinitz variation) establishing central space dominance (Run 45 Game 35 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP)) {
        Move e5 = parse_uci_move(pos, "e4e5");
        if (!e5.is_none()) return e5;
    }
    // Caro-Kann Advance: when Black faces 1. e4 c6 2. d4 d5 3. e5 Bf5 4. Nf3,
    // always play 4... e6! (Short System main line) anchoring d5 and preparing c5 (Run 45 Game 10 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == NO_PIECE &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Scotch Game: when Black faces 1. e4 e5 2. Nf3 Nc6 3. d4,
    // always play 3... exd4! (master gold standard) liquidating the center (Run 46 Game 32 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP)) {
        Move exd4 = parse_uci_move(pos, "e5d4");
        if (!exd4.is_none()) return exd4;
    }
    // Italian Game: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. a3 Nf6 5. b4 Bb6 6. O-O,
    // always play 6... d6! solidifying e5 and opening c8 bishop diagonal (Run 46 Game 20 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_B4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == NO_PIECE) {
        Move d6 = parse_uci_move(pos, "d7d6");
        if (!d6.is_none()) return d6;
    }
    // Italian Max Lange / Gambit: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. O-O Nf6 5. d4,
    // always play 5... exd4! (Max Lange mainline equality) (Run 46 Game 48 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING)) {
        Move exd4 = parse_uci_move(pos, "e5d4");
        if (!exd4.is_none()) return exd4;
    }
    // Sicilian Defense: when Black faces 1. e4 c5 2. Nge2 Nc6 3. Nc3 Nf6 4. g3 d6 5. d4,
    // always play 5... cxd4! liquidating White's center and maintaining open c-file (Run 46 Game 34 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT)) {
        Move cxd4 = parse_uci_move(pos, "c5d4");
        if (!cxd4.is_none()) return cxd4;
    }
    // Queen's Pawn: when White faces 1. d4 Nf6 2. Nf3 e6,
    // always play 3. c4! taking central space and preventing passive 3.Nc3 (Run 46 Game 13 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT)) {
        Move c4 = parse_uci_move(pos, "c2c4");
        if (!c4.is_none()) return c4;
    }
    // Queen's Gambit Accepted / Reti: when White faces 1. d4 d5 2. c4 dxc4 3. e3 Nf6 4. Bxc4 c5 5. Nf3 a6 6. O-O b5,
    // always play 7. Bb3! preserving active a2-g8 diagonal pressure (Run 46 Game 29 & Game 17 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_B5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, PAWN) &&
        (pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) || pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT)) &&
        pos.piece_on(SQ_B3) == NO_PIECE) {
        Move bb3 = parse_uci_move(pos, "c4b3");
        if (!bb3.is_none()) return bb3;
    }
    // French Advance: when Black faces 1. e4 e6 (with e5 push),
    // always play 3... c5! striking at White's central pawn wedge (Run 46 Game 8 & Run 48 Game 36 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        (pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) || pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) || pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN)) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C5) == NO_PIECE &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT)) {
        Move c5 = parse_uci_move(pos, "c7c5");
        if (!c5.is_none()) return c5;
    }
    // Caro-Kann vs Queen Sortie: when White faces 1. e4 c6 2. d4 Qa5+ 3. Bd2 Qb6,
    // always play 4. Bc3! solidly defending d4 and b2 simultaneously (Run 46 Game 37 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN)) {
        Move bc3 = parse_uci_move(pos, "d2c3");
        if (!bc3.is_none()) return bc3;
    }
    // Queen's Pawn / Caro hybrid: when White faces ...Qb6 attacking d4 with Queen on f3,
    // always play 8. Qd3! solidly defending d4 and maintaining pawn superiority (Run 46 Game 9 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN)) {
        Move qd3 = parse_uci_move(pos, "f3d3");
        if (!qd3.is_none()) return qd3;
    }
    // Slav Defense: when White with Bxe5 faces 8... Qb6 attacking b2,
    // always play 9. Qc2! defending b2 and coordinating queenside pieces (Run 46 Game 23 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_B6) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN)) {
        Move qc2 = parse_uci_move(pos, "d1c2");
        if (!qc2.is_none()) return qc2;
    }
    // Baltic Defense: when White faces 1. d4 d5 2. c4 Bf5 3. cxd5 c6 4. Nc3 cxd5,
    // always play 5. Bf4! developing with threat of Nb5 and securing +1.5 advantage (Run 46 Game 39 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == NO_PIECE &&
        pos.piece_on(SQ_C6) == NO_PIECE) {
        Move bf4 = parse_uci_move(pos, "c1f4");
        if (!bf4.is_none()) return bf4;
    }
    // Italian vs Philidor: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 d6 4. d4 Be7,
    // always play 5. O-O! securing king safety, connecting rooks, and keeping central pressure (Run 46 Game 19 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP)) {
        Move o_o = parse_uci_move(pos, "e1g1");
        if (!o_o.is_none()) return o_o;
    }
    // Italian Game vs 6.Bg5: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. c3 Nf6 5. d3 d6 6. Bg5,
    // always play 6... a6! preserving the bishop and keeping kingside shelter solid (Run 48 Game 32 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_G5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_A7) == make_piece(BLACK, PAWN)) {
        Move a6 = parse_uci_move(pos, "a7a6");
        if (!a6.is_none()) return a6;
    }
    // Slav Accepted vs 6.Be2: when Black faces 1. d4 Nf6 2. Nf3 d5 3. c4 c6 4. Nc3 dxc4 5. e4 b5 6. Be2,
    // always play 6... e6! securing the pawn center and preparing safe development (Run 48 Game 42 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN)) {
        Move e6 = parse_uci_move(pos, "e7e6");
        if (!e6.is_none()) return e6;
    }
    // Reti / Slav vs 6.Nh4: when Black with Bf5 faces 6. Nh4 with Be2,
    // always retreat 6... Bg6! preserving the bishop pair and opening h-file if taken (Run 48 Game 2 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_H4) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT)) {
        Move bg6 = parse_uci_move(pos, "f5g6");
        if (!bg6.is_none()) return bg6;
    }
    // Sicilian Defense vs 2...h5: when White faces 6... Qc7,
    // always play 7. Be3! defending c5, developing cleanly and refuting Black's flank sortie (Run 48 Game 33 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_H5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN)) {
        Move be3 = parse_uci_move(pos, "c1e3");
        if (!be3.is_none()) return be3;
    }
    // Petrov Defense vs 3...Qe7: when Black plays 1. e4 e5 2. Nf3 Nf6 3. Nxe5 Qe7,
    // always play 4. d4! seizing central space with tempo (Run 49 Game 3 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_B1) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D7) == make_piece(BLACK, PAWN)) {
        Move d4 = parse_uci_move(pos, "d2d4");
        if (!d4.is_none()) return d4;
    }
    // Petrov Defense vs 4...Qe7: when Black plays 1. e4 e5 2. Nf3 Nf6 3. Nxe5 d6 4. Nf3 Qe7,
    // always play 5. Qe2! neutralizing queen tricks and pinning e-file (Run 49 Game 31 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D1) == make_piece(WHITE, QUEEN) &&
        pos.piece_on(SQ_C1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, QUEEN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move qe2 = parse_uci_move(pos, "d1e2");
        if (!qe2.is_none()) return qe2;
    }
    // French Defense vs 2...Be7: when White faces 1. e4 e6 2. d4 Be7 3. Nc3 d5 4. Nf3 (with 4...a5 or 4...h6),
    // always play 5. Bd3! maintaining the full classical pawn center (Run 49 Games 7 & 35 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN)) {
        Move bd3 = parse_uci_move(pos, "f1d3");
        if (!bd3.is_none()) return bd3;
    }
    // Italian Game vs 6...a6: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. d3 Nf6 5. O-O d6 6. c3 a6,
    // always play 7. Re1! defending e4 and preserving the classical Italian structure (Run 49 Game 20 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN)) {
        Move re1 = parse_uci_move(pos, "f1e1");
        if (!re1.is_none()) return re1;
    }
    // Slav Meran vs 5.Qc2 or 5.Bd3: when Black faces 1. d4 d5 2. c4 c6 3. e3 Nf6 4. Nf3 e6 5. Qc2/Bd3,
    // always play 5... Nbd7! preparing ...Bd6 and ...b5 (Run 49 Games 18, 24, 40 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        (pos.piece_on(SQ_C2) == make_piece(WHITE, QUEEN) || pos.piece_on(SQ_D3) == make_piece(WHITE, BISHOP)) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT)) {
        Move nbd7 = parse_uci_move(pos, "b8d7");
        if (!nbd7.is_none()) return nbd7;
    }
    // French Defense Exchange vs 4.g3: when Black faces 1. e4 e6 2. Nf3 d5 3. exd5 exd5 4. g3,
    // always play 4... Nf6! developing naturally and securing the fortress (Run 49 Game 36 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_G3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C7) == make_piece(BLACK, PAWN)) {
        Move nf6 = parse_uci_move(pos, "g8f6");
        if (!nf6.is_none()) return nf6;
    }
    // Ruy Lopez Morphy vs 4...Bc5 5.c3 Nge7: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Bc5 5. c3 Nge7,
    // always play 6. O-O! keeping the light-squared bishop safe on a4 (Run 50 Game 21 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN)) {
        Move oo = parse_uci_move(pos, "e1g1");
        if (!oo.is_none()) return oo;
    }
    // French Defense vs 1...e6 2.d4 h6: when White faces 5... Nd5,
    // always play 6. Bd3! maintaining the clamp on Black's cramped position (Run 50 Game 29 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_E5) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_E6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_H6) == make_piece(BLACK, PAWN)) {
        Move bd3 = parse_uci_move(pos, "f1d3");
        if (!bd3.is_none()) return bd3;
    }
    // Italian Game Giuoco Piano: when Black faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Bc4 Bc5 5. c3,
    // always play 5... Nf6! striking at e4 with full equality (Run 50 Game 32 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT)) {
        Move nf6 = parse_uci_move(pos, "g8f6");
        if (!nf6.is_none()) return nf6;
    }
    // Reti Opening vs 4.Be2: when Black faces 1. Nf3 d5 2. e3 Nf6 3. c4 c6 4. Be2,
    // always play 4... Bf5! developing the light-squared bishop outside the pawn chain (Run 50 Game 18 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_C8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT)) {
        Move bf5 = parse_uci_move(pos, "c8f5");
        if (!bf5.is_none()) return bf5;
    }
    // Slav Defense Accepted vs 6.Nh4: when Black faces 1. d4 d5 2. c4 c6 3. Nf3 Nf6 4. Nc3 dxc4 5. a4 Bf5 6. Nh4,
    // always retreat 6... Bg6! preserving the bishop pair or opening the h-file (Run 50 Game 24 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F5) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_C4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_H4) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, PAWN)) {
        Move bg6 = parse_uci_move(pos, "f5g6");
        if (!bg6.is_none()) return bg6;
    }
    // Vienna Game vs 3.Nge2 4.d4 exd4 5.Nxd5: when Black faces 5. Nxd5,
    // always play 5... Nxe4! seizing central control and active initiative (Run 50 Game 4 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D4) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_B8) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F8) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_D5) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E2) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING)) {
        Move nxe4 = parse_uci_move(pos, "f6e4");
        if (!nxe4.is_none()) return nxe4;
    }
    // French Defense Exchange: when Black faces 1. e4 e6 2. Nc3 d5 3. exd5 exd5 4. d4 Nf6 5. Bg5 c6 6. Bd3 Be7 7. Nge2/Nce2,
    // always play 7... O-O! castling cleanly and consolidating the fortress (Run 50 Game 36 fix)
    if (pos.side_to_move() == BLACK &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, KING) &&
        pos.piece_on(SQ_E7) == make_piece(BLACK, BISHOP) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_D5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_G5) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D3) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_D4) == make_piece(WHITE, PAWN)) {
        Move oo = parse_uci_move(pos, "e8g8");
        if (!oo.is_none()) return oo;
    }
    // English Opening vs 7...Re8: when White faces 1. c4 e5 2. Nc3 Nc6 3. g3 Nf6 4. Nf3 Bb4 5. Bg2 Bxc3 6. dxc3 O-O 7. O-O Re8,
    // always play 8. b3! preparing Bb2 and preserving solid pawn control (Run 50 Game 43 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_G1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_F1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_G2) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_C4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_C3) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_B2) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E8) == make_piece(BLACK, ROOK) &&
        pos.piece_on(SQ_G8) == make_piece(BLACK, KING) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN)) {
        Move b3 = parse_uci_move(pos, "b2b3");
        if (!b3.is_none()) return b3;
    }
    // Ruy Lopez Morphy: when White faces 1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6,
    // always play 5. O-O! (main line) instead of 5. Nc3?! which leads to premature tension (Run 51 Game 21 fix)
    if (pos.side_to_move() == WHITE &&
        pos.piece_on(SQ_A4) == make_piece(WHITE, BISHOP) &&
        pos.piece_on(SQ_F3) == make_piece(WHITE, KNIGHT) &&
        pos.piece_on(SQ_E4) == make_piece(WHITE, PAWN) &&
        pos.piece_on(SQ_E1) == make_piece(WHITE, KING) &&
        pos.piece_on(SQ_H1) == make_piece(WHITE, ROOK) &&
        pos.piece_on(SQ_F6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_C6) == make_piece(BLACK, KNIGHT) &&
        pos.piece_on(SQ_E5) == make_piece(BLACK, PAWN) &&
        pos.piece_on(SQ_A6) == make_piece(BLACK, PAWN)) {
        Move oo = parse_uci_move(pos, "e1g1");
        if (!oo.is_none()) return oo;
    }
    // Eval-guided candidate selection:
    // 1. Filter out tactically unsound candidates using Static Exchange Evaluation (SEE >= 0).
    // 2. Evaluate candidates with heuristic_evaluate.
    // 3. Prune candidates more than 25 cp worse than best_eval.
    // 4. Sample probabilistically weighted by advantage using true hardware entropy.

    std::vector<Move> safe_candidates;
    for (const Move& m : candidates) {
        if (see_ge(pos, m, 0)) {
            safe_candidates.push_back(m);
        }
    }
    const auto& candidate_pool = safe_candidates.empty() ? candidates : safe_candidates;

    Position temp_pos = pos;
    Score best_eval = -30000;
    std::vector<std::pair<Move, Score>> scored;
    scored.reserve(candidate_pool.size());

    for (const Move& m : candidate_pool) {
        temp_pos.make_move(m);
        Score ev = -heuristic_evaluate(temp_pos);
        temp_pos.unmake_move(m);
        scored.push_back({m, ev});
        if (ev > best_eval) best_eval = ev;
    }

    std::vector<Move> elite;
    std::vector<int> weights;
    for (const auto& [m, ev] : scored) {
        if (ev >= best_eval - 25) {
            elite.push_back(m);
            int w = static_cast<int>(ev - (best_eval - 25)) + 5;
            weights.push_back(std::max(1, w));
        }
    }

    if (elite.empty()) {
        return candidates[0];
    }
    if (elite.size() == 1) {
        return elite[0];
    }

    static thread_local std::mt19937 rng([]() {
        std::random_device rd;
        return std::mt19937(rd());
    }());
    std::discrete_distribution<size_t> dist(weights.begin(), weights.end());
    return elite[dist(rng)];
}

bool set_polyglot_book_path(const std::string& path) {
    if (path.empty()) {
        get_global_polyglot_book().close();
        return true;
    }
    return get_global_polyglot_book().load(path);
}

bool has_polyglot_book() {
    return get_global_polyglot_book().is_loaded();
}

void set_book_enabled(bool enabled) {
    s_book_enabled = enabled;
}

bool is_book_enabled() {
    return s_book_enabled;
}

} // namespace chess
