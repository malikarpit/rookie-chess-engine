# Tournament Run 05: ChessBot vs Stockfish 2200 Elo (Main Search SEE Pruning, Promotion Loophole Elimination & Hanging Piece Evaluation)

## 1. Engine Configuration & What Changed in this Round of Test

Following a deep tactical audit of the Run 04 games that revealed losing captures and promotions still occurring in the main search (because SEE pruning was previously restricted only to leaf nodes in `quiescence()`), this test round incorporates **Official Change 15**:

### Official Change 15: Main Search SEE Pruning, Promotion Protection & Hanging Piece Penalty

1. **Main Search SEE Pruning (`src/search/search.cpp`)**:
   - **Why**: In Run 04, losing captures were only pruned inside `quiescence()`. The main `negamax()` and `root_search()` functions evaluated all legal moves. At shallow depths (5–7 ply horizon), losing captures that appeared temporarily acceptable were still chosen.
   - **Fix**: Added SEE pruning in `negamax()` for non-root nodes at shallow depths ($d \le 3$ when $\text{SEE} < 0$). Check evasions and mate paths are strictly preserved.

2. **Promotion Loophole Elimination in Quiescence (`src/search/search.cpp`)**:
   - **Why**: Quiescence previously had `if (!m.is_promotion() && !see_ge(pos, m, 0))` which exempted pawn promotions from SEE pruning. This allowed pawns to promote into defended squares (e.g. `f1=Q` immediately recaptured by `Nxf1`), blundering material.
   - **Fix**: Removed the exemption so all losing moves—captures and promotions alike—are pruned when $\text{SEE} < 0$.

3. **SEE-Aware Move Ordering for Promotions (`src/search/order.cpp`)**:
   - **Why**: Promotions were previously assigned an unconditional score of $900,000 + \text{promo\_val}$, prioritizing them even higher than winning captures. Losing promotions were thus explored first.
   - **Fix**: Applied `see_ge(pos, m, 0)` check. Winning/neutral promotions retain top priority ($900,000$), while defended/losing promotions are demoted to the losing capture tier ($-50,000$).

4. **Late Move Reductions (LMR) Extension for Losing Captures (`src/search/search.cpp`)**:
   - **Why**: Reduces search depth by 1 ply for losing captures ($\text{SEE} < 0$) searched late in the move order (index $\ge 6$), ensuring search effort concentrates on promising tactical lines.
   - **Safety**: If the reduced search exceeds alpha, a full-depth re-search is immediately executed.

5. **Hanging / En-Prise Piece Penalty (`src/eval/heuristic.cpp`)**:
   - **Why**: Evaluator had no static awareness of undefended pieces or pieces attacked by lesser enemy units (e.g. Queen attacked by pawn/minor, Rook attacked by minor).
   - **Fix**: Added `eval_hanging_pieces` computing penalty:
     - `W_HANGING_UNDEFENDED = { 40, 35 }`: for undefended major/minor pieces attacked by lesser enemy units.
     - `W_HANGING_OUTGUNNED = { 25, 20 }`: for defended pieces attacked by lesser enemy units (e.g. Queen defended by Rook but attacked by Bishop).

6. **Unit Test Suite Expansion (`tests/`)**:
   - `tests/test_see_pruning_main_search.cpp`: 5 new tests covering losing capture rejection, queen sacrifice avoidance, losing promotion rejection, winning promotion acceptance, and hanging knight rescue.
   - `tests/test_see.cpp`: Added `UndefendedPromotion` and `DefendedPromotionIsLosing` test cases.
   - Total engine test suite: **294 / 294 tests passing (100%)**.

---

## 2. Match Details
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2200`)
- **Total Games**: 50 games
- **Thinking Time**: 100 ms/move
- **Hash**: 64 MB
- **Openings**: 24 distinct opening variations alternating White and Black
- **Target**: Eliminate tactical blunders, reduce loss rate vs Stockfish 2200, and evaluate net Elo progression.

---

## 3. Included Log Files
- `tournament_sf2200_50games.md`: Move-by-move notation, plies, duration, and termination reason for all 50 games.
- `tournament_sf2200_50games.pgn`: Complete 50-game PGN format for chess GUI / analysis board import.
