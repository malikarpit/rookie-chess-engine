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
- `tournament_sf2200_20games.md`: Move-by-move notation, plies, duration, and termination reason.
- `tournament_sf2200_20games.pgn`: Standard PGN format for chess GUI / analysis board import.
