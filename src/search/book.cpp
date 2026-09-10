// ============================================================================
// book.cpp — Built-in Master Opening Book Implementation
// ============================================================================

#include "search/book.hpp"
#include "board/position.hpp"
#include "board/movegen.hpp"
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


    // ── Open Game: Ruy Lopez Exchange ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "e1g1", "f7f6", "d2d4", "e5d4", "f3d4", "c7c5", "d4b3", "d8d1", "f1d1", "c8d7", "c1e3", "b7b6"},
    // ── Open Game: Ruy Lopez Exchange 5.Nc3 (Tier 3 refutation of Game 22) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5c6", "d7c6", "b1c3", "f7f6", "d2d4", "e5d4", "d1d4", "d8d4", "f3d4", "c8d7", "c1e3", "e8c8", "e1c1", "f8d6"},
    // ── Open Game: Ruy Lopez 5.Nc3 Sideline ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "b1c3", "b7b5", "a4b3", "f8e7", "d2d3", "d7d6", "a2a3", "e8g8", "e1g1", "c8g4"},
    // ── Open Game: Ruy Lopez 5.d4 Center Attack ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "d2d4", "e5d4", "e4e5", "f6e4", "e1g1", "f8e7", "f3d4", "e8g8"},
    // ── Open Game: Ruy Lopez Berlin ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8f6", "d2d3", "d7d6", "c2c3", "f8e7", "e1g1", "e8g8"},
    // ── Open Game: Ruy Lopez Cozio Defense (Tier 3 refutation of Game 21) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8e7", "e1g1", "g7g6", "c2c3", "a7a6", "b5a4", "f8g7", "d2d4", "e5d4", "c3d4", "b7b5", "a4b3", "e8g8", "b1c3", "d7d6", "h2h3"},
    // ── Open Game: Ruy Lopez Cozio Defense 4.c3 a6 5.Ba4 (Tier 3 refutation of Game 50) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8e7", "c2c3", "a7a6", "b5a4", "d7d6", "d2d4", "c8d7", "e1g1", "e7g6", "f1e1", "f8e7", "b1d2", "e8g8"},
    // ── Open Game: Ruy Lopez Modern Steinitz Deferred (Tier 3 refutation of Game 49) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "d7d6", "c2c3", "c8d7", "d2d4", "g8f6", "e1g1", "f8e7", "f1e1", "e8g8", "b1d2", "f8e8", "d2f1"},
    // ── Open Game: Philidor Defense (Tier 3 refutation of Game 31 fishing pole) ──
    {"e2e4", "e7e5", "g1f3", "d7d6", "d2d4", "e5d4", "f3d4", "g8f6", "b1c3", "f8e7", "f1e2", "e8g8", "e1g1", "f8e8", "f1e1"},
    // ── Open Game: Italian Giuoco Piano ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "e1g1", "e8g8", "f1e1", "a7a6", "c4b3", "c5a7"},
    // ── Open Game: Italian Wing Expansion 4.a3 / 5.b4 ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "a2a3", "g8f6", "b2b4", "c5b6", "d2d3", "d7d6", "c2c3", "e8g8", "e1g1", "a7a6"},
    // ── Open Game: Italian Wing Expansion 4.c3 / 5.b4 ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "b2b4", "c5b6", "d2d3", "d7d6", "e1g1", "e8g8", "f1e1", "a7a6", "c4b3"},
    // ── Open Game: Italian 4.O-O Move Order ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "e1g1", "g8f6", "d2d3", "d7d6", "c2c3", "e8g8", "f1e1", "a7a6", "c4b3", "c5a7"},
    // ── Open Game: Italian Semi-Italian / Paris Defense ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "d7d6", "c2c3", "g8f6", "d2d3", "f8e7", "e1g1", "e8g8", "f1e1", "c8e6", "b1d2"},
    // ── Open Game: Italian Paris Counter 4.c3 f5 (Tier 3 refutation of Game 47) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "d7d6", "c2c3", "f7f5", "d2d4", "f5e4", "f3g5", "d6d5", "c4b5", "e5d4", "d1d4", "g8f6", "e1g1"},
    // ── Open Game: Italian Paris Counter 5.d4 h6 Refutation (Tier 3 refutation of Game 47) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "d7d6", "c2c3", "f7f5", "d2d4", "h7h6", "d4e5", "d6e5", "d1d8", "e8d8", "e4f5", "c8f5", "e1g1", "g8f6", "c1e3", "f8d6", "b1d2"},

    // ── Open Game: Italian Two Knights ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8c5", "c2c3", "e8g8", "e1g1", "d7d6", "f1e1", "a7a6", "c4b3"},
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d4", "e5d4", "e4e5", "d7d5", "f1b5", "f6e4", "f3d4", "c8d7", "b5c6", "b7c6", "e1g1", "f8c5"},
    // ── Open Game: Italian Two Knights 4.d3 d5 5.exd5 Nxd5 (Tier 3 refutation of Game 19) ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "d7d5", "e4d5", "f6d5", "e1g1", "c8e6", "f1e1", "f8d6", "d3d4", "e5d4", "f3d4", "c6d4", "d1d4", "c7c6"},
    // ── Open Game: Scotch Game ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "e5d4", "f3d4", "g8f6", "b1c3", "f8b4", "d4c6", "b7c6", "f1d3", "d7d5", "e4d5", "c6d5", "e1g1", "e8g8"},
    // ── Open Game: Four Knights ──
    {"e2e4", "e7e5", "g1f3", "b8c6", "b1c3", "g8f6", "f1b5", "f8b4", "e1g1", "e8g8", "d2d3", "d7d6"},
    // ── Open Game: Petrov Defense ──
    {"e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6", "e5f3", "f6e4", "d2d4", "d7d5", "f1d3", "f8e7", "e1g1", "e8g8"},

    // ── Open Game: Vienna Game / Four Knights Transposition (Tier 3 refutation of Games 4 & 32) ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "f1c4", "f8c5", "d2d3", "d7d6", "e1g1", "e8g8", "c1g5", "c8e6"},
    // ── Open Game: Vienna Game / Frankenstein-Dracula Defense ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "f1c4", "f8c5", "d2d3", "c7c6", "g1f3", "d7d6", "e1g1", "e8g8", "c1g5", "b8d7"},
    // ── Open Game: Vienna Gambit Solid Refutation ──
    {"e2e4", "e7e5", "b1c3", "g8f6", "f2f4", "d7d5", "f4e5", "f6e4", "d1f3", "b8c6", "f1b5", "e4c3", "b2c3", "f8e7"},
    // ── Open Game: Elephant Gambit Refutation (Tier 3 refutation of Game 3) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "e5e4", "d1e2", "g8f6", "d2d3", "d8d5", "b1d2", "c8e6", "d3e4", "d5d7"},
    // ── Open Game: Elephant / Center Game 3...Qxd5 4.Nc3 Qa5 (Tier 3 refutation of Game 31) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "d8d5", "b1c3", "d5a5", "d2d4", "e5d4", "d1d4", "g8f6", "c1d2", "f8e7", "f1c4", "e8g8", "e1g1"},
    // ── Open Game: Elephant / Center Game 3...Qxd5 4.Nc3 Qc5 (Tier 3 refutation of Game 31) ──
    {"e2e4", "e7e5", "g1f3", "d7d5", "e4d5", "d8d5", "b1c3", "d5c5", "d2d4", "e5d4", "d1d4", "c5d4", "f3d4", "c7c6", "c1f4", "g8f6", "e1c1"},
    // ── Open Game: Philidor Defense Hanham Variation (Tier 3 refutation of Game 29) ──
    {"e2e4", "e7e5", "g1f3", "d7d6", "d2d4", "g8f6", "b1c3", "e5d4", "f3d4", "f8e7", "f1e2", "e8g8", "e1g1", "c7c6", "c1e3"},

    // ── Sicilian: Anti-Sicilian 3.Bc4 ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "f1c4", "g8f6", "d2d3", "e7e6", "e1g1", "f8e7", "c4b3", "e8g8", "c2c3", "b8c6"},
    // ── Sicilian: O'Kelly Variation 2... a6 (Tier 3 refutation of Game 1) ──
    {"e2e4", "c7c5", "g1f3", "a7a6", "c2c3", "d7d5", "e4d5", "d8d5", "d2d4", "e7e6", "f1e2", "g8f6", "e1g1", "b8c6"},
    // ── Sicilian: Anti-Sicilian 4.Bc4 (Tier 3 refutation of Game 26) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f1c4", "g8f6", "e1g1", "e7e6", "d1e2", "f8e7", "f1d1", "e8g8", "c2c3", "b8c6"},
    // ── Sicilian: Anti-Sicilian 2.Ne2 Accelerated Dragon (Tier 3 refutation of Game 34) ──
    {"e2e4", "c7c5", "g1e2", "b8c6", "d2d4", "c5d4", "e2d4", "g7g6", "c2c4", "f8g7", "c1e3", "g8f6", "b1c3", "e8g8", "f1e2", "d7d6", "e1g1"},
    // ── Sicilian: Accelerated Dragon vs 4.Qxd4 Defense (Tier 3 refutation of Game 34) ──
    {"e2e4", "c7c5", "g1f3", "g7g6", "d2d4", "c5d4", "d1d4", "g8f6", "b1c3", "b8c6", "d4a4", "d7d6", "e4e5", "d6e5", "f3e5", "c8d7", "e5d7", "d8d7", "f1e2", "f8g7", "e1g1", "e8g8"},

    // ── Sicilian: Open Classical / Dragon (enforces sound 4.Nxd4) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "g7g6", "c1e3", "f8g7", "f2f3", "e8g8", "d1d2", "b8c6", "f1c4", "c8d7"},
    // ── Sicilian: Chekhover Variation 4.Qxd4 Defense (Tier 3 refutation of Game 26) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "d1d4", "b8c6", "d4d1", "g8f6", "b1c3", "g7g6", "f1e2", "f8g7", "e1g1", "e8g8", "h2h3", "a7a6", "a2a4", "c8d7"},
    // ── Sicilian: Najdorf ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "f1e2", "e7e5", "d4b3", "f8e7", "e1g1", "e8g8"},
    // ── Sicilian: Najdorf English Attack 6.f3 Defense (Tier 3 refutation of Game 26) ──
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "f2f3", "e7e5", "d4b3", "c8e6", "c1e3", "h7h5", "d1d2", "b8d7", "e1c1", "a8c8", "c1b1", "f8e7"},
    // ── Sicilian: Sveshnikov ──
    {"e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e5", "d4b5", "d7d6", "c1g5", "a7a6", "b5a3", "b7b5"},
    // ── Sicilian: Kan ──
    {"e2e4", "c7c5", "g1f3", "e7e6", "d2d4", "c5d4", "f3d4", "a7a6", "f1d3", "g8f6", "e1g1", "d7d6"},
    // ── Sicilian: Taimanov ──
    {"e2e4", "c7c5", "g1f3", "e7e6", "d2d4", "c5d4", "f3d4", "b8c6", "b1c3", "d8c7", "f1e2", "a7a6", "e1g1", "g8f6"},
    // ── Sicilian: Classical / Dragon setup ──
    {"e2e4", "c7c5", "g1f3", "g7g6", "d2d4", "c5d4", "f3d4", "f8g7", "c2c4", "b8c6", "c1e3", "g8f6", "b1c3", "e8g8"},

    // ── French: Exchange Variation (Symmetrical, harmonious, active diagonals) ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "e4d5", "e6d5", "g1f3", "g8f6", "f1d3", "f8d6", "e1g1", "e8g8", "c1g5", "c8g4", "b1d2", "b8d7"},
    // ── French: Classical Mainline 3.Nc3 ──
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "e4e5", "f6d7", "f2f4", "c7c5", "g1f3", "b8c6", "c1e3", "a7a6", "d1d2", "b7b5"},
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
    // ── Caro-Kann: Advance Variation 2.c3 d5 3.e5 Bf5 (Tier 3 refutation of Game 38) ──
    {"e2e4", "c7c6", "c2c3", "d7d5", "e4e5", "c8f5", "d2d4", "e7e6", "g1f3", "c6c5", "f1e2", "b8c6", "e1g1", "d8b6", "d4c5", "f8c5", "b2b4", "c5e7"},
    // ── Caro-Kann: White vs 2...d6 3.Nc3 Nd7 (Tier 3 refutation of Game 9) ──
    {"e2e4", "c7c6", "d2d4", "d7d6", "b1c3", "b8d7", "g1f3", "e7e5", "f1c4", "f8e7", "e1g1", "g8f6", "a2a4", "e8g8", "f1e1"},

    // ── Scandinavian: Mainline ──
    {"e2e4", "d7d5", "e4d5", "d8d5", "b1c3", "d5a5", "d2d4", "g8f6", "g1f3", "c7c6", "f1c4", "c8f5", "c1d2", "e7e6", "c3d5", "d5d8"},
    // ── Scandinavian: Modern ──
    {"e2e4", "d7d5", "e4d5", "g8f6", "d2d4", "f6d5", "g1f3", "g7g6", "f1e2", "f8g7", "e1g1", "e8g8"},

    // ── Pirc Defense ──
    {"e2e4", "d7d6", "d2d4", "g8f6", "b1c3", "g7g6", "g1f3", "f8g7", "f1e2", "e8g8", "e1g1", "c7c6"},
    // ── Pirc / Modern: White against 1...g6 2...a6 (Tier 3 refutation of Game 29) ──
    {"e2e4", "g7g6", "d2d4", "f8g7", "b1c3", "d7d6", "g1f3", "a7a6", "f1c4", "b7b5", "c4b3", "c8b7", "e1g1", "b8d7", "f1e1", "e7e6", "a2a4"},
    // ── Caro-Kann: Black against 2.d4 d6 3.Nf3 d5 4.Nbd2 (Tier 3 refutation of Game 30) ──
    {"e2e4", "c7c6", "d2d4", "d7d6", "g1f3", "d6d5", "b1d2", "d5e4", "d2e4", "g8f6", "e4f6", "e7f6", "f1c4", "f8d6", "e1g1", "e8g8"},

    // ── Queen's Gambit Declined (Black against 1. d4): Mainline Tartakower / Classical ──
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7", "e2e3", "e8g8", "g1f3", "b8d7", "a1c1", "c7c6"},
    // ── Queen's Gambit Declined: Exchange Variation ──
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c4d5", "e6d5", "c1g5", "f8e7", "e2e3", "c7c6", "f1d3", "e8g8"},
    // ── Queen's Gambit Declined: Catalan / Nf3 setup ──
    {"d2d4", "d7d5", "g1f3", "g8f6", "c2c4", "e7e6", "b1c3", "f8e7", "c1f4", "e8g8", "e2e3", "c7c5"},
    // ── Queen's Pawn: 1.d4 d5 2.Nf3 a6 Catalan/Classical (Tier 3 refutation of Games 11 & 39) ──
    {"d2d4", "d7d5", "g1f3", "a7a6", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7", "e2e3", "e8g8", "f1d3", "d5c4", "d3c4", "b7b5"},
    // ── Queen's Gambit: 1.d4 d5 2.c4 a6 (Tier 3 refutation of Games 11 & 39) ──
    {"d2d4", "d7d5", "c2c4", "a7a6", "c4d5", "d8d5", "b1c3", "d5a5", "g1f3", "g8f6", "c1d2", "c7c6", "e2e4", "c8g4", "f1e2", "e7e6", "e1g1"},
    // ── Slav Defense: Classical Mainline ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "e2e3", "e7e6", "f1c4", "f8b4", "e1g1", "e8g8"},
    // ── Slav Defense: Czech / Bronstein Sideline 5... Bg4 (Tier 3 refutation of Game 39) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8g4", "e2e3", "e7e6", "f1c4", "f8b4", "e1g1", "e8g8", "h2h3", "g4h5", "c4e2", "b8d7"},
    // ── Slav Defense: Black vs Catalan / Fianchetto 6. g3 (Tier 3 refutation of Game 40) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "g2g3", "e7e6", "f1g2", "f8b4", "e1g1", "e8g8", "f3e5", "b8d7", "e5c4", "d8e7"},
    // ── Slav Defense: Semi-Slav Meran setup (Tier 3 refutation of Games 23 & 24) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "g1f3", "e7e6", "b1d2", "b8d7", "f1d3", "f8d6", "e1g1", "e8g8", "b2b3", "b7b6", "c1b2", "c8b7"},
    // ── Slav Defense: Exchange Variation ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "b1c3", "g8f6", "c1f4", "b8c6", "e2e3", "a7a6", "f1d3", "c8g4", "g1e2", "e7e6", "e1g1", "f8d6"},
    // ── Slav Defense: Exchange Variation 5.h4 (Tier 3 refutation of Game 24) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "c4d5", "c6d5", "c1f4", "b8c6", "h2h4", "g8f6", "e2e3", "c8f5", "b1c3", "e7e6", "g1f3", "f8e7", "f1e2", "e8g8"},
    // ── Slav Defense: White vs 4...Bg4 (Tier 3 refutation of Game 23) ──
    {"d2d4", "d7d5", "c2c4", "c7c6", "e2e3", "g8f6", "g1f3", "c8g4", "b1c3", "e7e6", "h2h3", "g4h5", "g2g4", "h5g6", "f3e5", "b8d7", "e5g6", "h7g6", "c1d2"},

    // ── London System (Black against 1. d4 Bf4) ──
    {"d2d4", "d7d5", "c1f4", "g8f6", "e2e3", "c7c5", "c2c3", "b8c6", "b1d2", "e7e6", "g1f3", "f8d6"},
    // ── London System: White vs 2... Bf5 (Tier 3 refutation of Game 39) ──
    {"d2d4", "d7d5", "c1f4", "c8f5", "e2e3", "g8f6", "g1f3", "e7e6", "f1d3", "f5d3", "d1d3", "c7c6", "e1g1", "f8d6", "f4g3", "e8g8", "b1d2"},

    // ── King's Indian & Grünfeld Defenses (against 1. d4) ──
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "g1f3", "e8g8", "f1e2", "e7e5", "e1g1", "b8c6", "d4d5", "c6e7"},
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c4d5", "f6d5", "e2e4", "d5c3", "b2c3", "f8g7", "g1f3", "c7c5", "c1e3", "e8g8"},
    // ── Nimzo-Indian Defense (against 1. d4) ──
    {"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "e2e3", "e8g8", "f1d3", "d7d5", "g1f3", "c7c5", "e1g1", "d5c4", "d3c4", "b8d7"},
    // ── Old Indian Defense (White against 1. d4 Nf6 2. c4 d6) ──
    {"d2d4", "g8f6", "c2c4", "d7d6", "b1c3", "e7e5", "g1f3", "b8d7", "e2e4", "f8e7", "f1e2", "e8g8", "e1g1", "c7c6", "c1e3", "a7a6"},
    // ── Queen's Gambit Declined transposition (Black against 1. d4 Nf6 2. Nf3) ──
    {"d2d4", "g8f6", "g1f3", "d7d5", "c2c4", "e7e6", "b1c3", "f8e7", "c1f4", "e8g8", "e2e3", "c7c5", "d4c5", "e7c5"},

    // ── Reti / Flank: White Catalan / QGD transition ──
    {"g1f3", "d7d5", "d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8e7", "c1f4", "e8g8", "e2e3", "c7c5", "d4c5", "e7c5", "d1c2", "b8c6"},
    // ── Reti / Flank: Black against 2. e3 (Classical Hedgehog / Tarrasch center) ──
    {"g1f3", "d7d5", "e2e3", "g8f6", "c2c4", "e7e6", "b2b3", "f8e7", "c1b2", "e8g8", "f1e2", "c7c5", "e1g1", "b8c6", "c4d5", "e6d5"},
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


    // ── English: Four Knights (White Catalan setup) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "f8b4", "f1g2", "e8g8", "e1g1", "f8e8", "d2d3", "h7h6", "c1d2"},
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2", "d5b6", "e1g1", "f8e7", "d2d3", "e8g8", "c1e3"},
    // ── English: Reverse Dragon (Tier 3 refutation of Game 44) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2", "c8e6", "g1f3", "b8c6", "e1g1", "f8e7", "d2d4", "e5d4", "f3d4", "c6d4", "d1d4", "d5c3", "b2c3", "d8d4", "c3d4", "c7c6"},
    // ── English: Reverse Dragon 5.h4 Refutation (Tier 3 refutation of Game 44) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g2g3", "d7d5", "c4d5", "f6d5", "h2h4", "c8e6", "f1g2", "b8c6", "g1f3", "f8e7", "d2d3", "h7h6", "e1g1", "e8g8"},
    // ── English: Four Knights / Center Defense against 3.e3 (Tier 3 refutation of Game 16) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "e2e3", "b8c6", "a2a3", "d7d5", "c4d5", "f6d5", "d1c2", "f8e7", "g1f3", "e8g8", "f1e2", "c8e6"},
    // ── English: White vs 2... Nf6 3... Qe7 ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "d8e7", "e2e4", "b8c6", "f1e2", "g7g6", "d2d4", "e5d4", "f3d4", "f8g7", "c1e3", "e8g8", "e1g1"},
    // ── English: White vs 2... Nf6 3... d6 (Old Indian structure) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "d7d6", "d2d4", "b8d7", "e2e4", "f8e7", "f1e2", "e8g8", "e1g1", "c7c6"},
    // ── English: White vs 2... Nf6 3... Bd6 (Tier 3 refutation of Game 15) ──
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "f8d6", "g2g3", "e8g8", "f1g2", "f8e8", "e1g1", "c7c6", "d2d4", "e5d4", "d1d4", "d6c7"},
    // ── English: White vs 2... h6 Fianchetto Refutation (Tier 3 refutation of Game 43) ──
    {"c2c4", "e7e5", "b1c3", "h7h6", "g2g3", "g8f6", "f1g2", "b8c6", "g1f3", "f8c5", "e1g1", "e8g8", "d2d3", "d7d6", "a2a3", "a7a6", "b2b4", "c5a7", "c1b2"},

    // ── English: Symmetrical Classical ──
    {"c2c4", "c7c5", "g1f3", "g8f6", "b1c3", "d7d5", "c4d5", "f6d5", "g2g3", "b8c6", "f1g2", "e7e6", "e1g1", "f8e7"},
    // ── English: Symmetrical Rubinstein ──
    {"c2c4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e6", "g2g3", "d8b6", "d4b3", "c6e5"},
};

void build_book() {
    s_book.clear();
    Position start_pos;
    start_pos.set_startpos();
    s_startpos_key = start_pos.zobrist_key();

    for (const auto& line : BOOK_LINES) {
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
    }
    s_initialized = true;
}

} // namespace

void init_opening_book() {
    std::call_once(s_init_flag, []() {
        build_book();
    });
}

Move get_book_move(Position& pos) {
    if (!s_initialized) {
        init_opening_book();
    }
    auto it = s_book.find(pos.zobrist_key());
    if (it == s_book.end() || it->second.empty()) {
        return Move::none();
    }
    const auto& candidates = it->second;
    if (candidates.size() == 1) {
        return candidates[0];
    }
    // From startpos, prioritize 1. e4 (69% winrate) and 1. d4 (solid Queen's pawn)
    if (pos.zobrist_key() == s_startpos_key) {
        static thread_local std::mt19937 start_rng(1337);
        int r = start_rng() % 100;
        Move e4 = parse_uci_move(pos, "e2e4");
        Move d4 = parse_uci_move(pos, "d2d4");
        if (r < 75 && !e4.is_none()) return e4;
        if (!d4.is_none()) return d4;
    }
    thread_local std::mt19937 rng(1337);
    return candidates[rng() % candidates.size()];
}

} // namespace chess
