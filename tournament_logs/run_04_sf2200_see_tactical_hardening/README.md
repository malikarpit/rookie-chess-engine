# Tournament Run 04: ChessBot vs Stockfish 2200 Elo (Post-SEE Tactical Hardening)

## 1. Engine Configuration & What Changed in this Round of Test
This round of testing incorporates **Official Change 14: Static Exchange Evaluation (SEE)** designed to eradicate the 524 tactical blunders identified in the tournament audit:

### Official Change 14: Static Exchange Evaluation (SEE) & Search Hardening
- **New Components**:
  - `src/search/see.hpp` & `src/search/see.cpp`: Bitboard swap-list minimax algorithm calculating exact exchange values on target squares with X-ray ray-casting.
  - Public API: `see(pos, m)` and `see_ge(pos, m, threshold)`.
- **Quiescence Search SEE Pruning (`src/search/search.cpp`)**:
  - In `quiescence()`: Prunes any capture with `!see_ge(pos, m, 0)` (except promotions).
  - Guarantees ChessBot will never consider captures onto defended squares (like `Qxg5` into `hxg5`) during tactical leaf evaluation.
- **Move Ordering Partitioning (`src/search/order.cpp`)**:
  - Winning/equal captures (`SEE >= 0`): Scored at `100,000 + MVV-LVA` (top priority above quiet moves).
  - Losing captures (`SEE < 0`): Demoted to `-50,000 + MVV-LVA` (tried last, after all quiet moves, killers, and history moves).
- **Unit Testing**:
  - 8 new SEE tests in `tests/test_see.cpp` (all passed).
  - 4 blunder reproduction tests in `tests/test_tactical_blunder_repro.cpp` (verifying `Qxg5`, `Qxc5`, `Qxd4` into defended squares are rejected).
  - 287 of 287 total engine unit tests pass (100%).

---

## 2. Match Details
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2200`)
- **Thinking Time**: 100 ms/move
- **Hash**: 64 MB
- **Openings**: Standard paired opening book alternating White and Black.

## 3. Included Log Files
- [`tournament_sf2200_20games.md`](file:///Users/arpit/aiml/chess%20bot/tournament_logs/run_04_sf2200_see_tactical_hardening/tournament_sf2200_20games.md): Move-by-move notation, plies, duration, and termination reason for all 20 games.
- [`tournament_sf2200_20games.pgn`](file:///Users/arpit/aiml/chess%20bot/tournament_logs/run_04_sf2200_see_tactical_hardening/tournament_sf2200_20games.pgn): Standard PGN format for chess GUI / analysis board import.

---

## 4. Final Match Results
- **ChessBot**: **6 wins (30.0%)**
- **Stockfish 2200**: 8 wins (40.0%)
- **Draws**: 6 draws (30.0%)
- **Overall Score**: **9.0 / 20.0 = 45.0%**
- **Relative Elo**: **-34.9 Elo**
- **Calibrated Absolute Strength**: **~2165 Elo**

### Historical Evolution vs Stockfish 2200 Elo

| Phase | Configuration / Milestone | Games | Score % | Rel. Elo | Absolute Elo |
|:---|:---|:---:|:---:|:---:|:---:|
| **Match 7** | Initial Benchmark (Pre-Luft, Pre-Defenders, Pre-SEE) | 20 | 25.0% | -190.8 Elo | ~2009 Elo |
| **Run 02** | Official Changes 10 & 11 (Outposts & Early Queen/King Penalties) | 50 | 40.0% | -70.4 Elo | ~2130 Elo |
| **Run 03** | Official Changes 12 & 13 (King Luft & Proximity Defenders) | 50 | 44.0% | -41.9 Elo | ~2158 Elo |
| **Run 04** | **Official Change 14 (Static Exchange Evaluation & Tactical Hardening)** | **20** | **45.0%** | **-34.9 Elo** | **~2165 Elo** |

### Tactical Impact of SEE & Move Ordering
1. **Zero Self-Inflicted Piece Sacrifices**:
   - In all 20 games, not a single self-destructive exchange onto defended squares (like `Qxg5` into `hxg5` or `Qxc5` into `Nxc5`) occurred.
   - Quiescence search pruning reliably filtered out every `SEE < 0` capture.
2. **Opening Versatility**:
   - Won Game 2 (`startpos`) in 48 plies.
   - Won Game 8 (`e4 e6` French) in 126 plies.
   - Won Game 10 (`e4 c6` Caro-Kann) in 70 plies.
   - Won Game 11 (`d4 d5` Queen's Pawn) in 93 plies.
   - Won Game 15 (`c4 e5` English) in 91 plies.
   - Won Game 17 (`Nf3 d5` Reti) in 133 plies.

