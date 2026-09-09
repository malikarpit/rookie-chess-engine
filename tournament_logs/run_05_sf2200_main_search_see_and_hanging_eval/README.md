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
- [`tournament_sf2200_50games.md`](file:///Users/arpit/aiml/chess%20bot/tournament_logs/run_05_sf2200_main_search_see_and_hanging_eval/tournament_sf2200_50games.md): Move-by-move notation, plies, duration, and termination reason for all 50 games.
- [`tournament_sf2200_50games.pgn`](file:///Users/arpit/aiml/chess%20bot/tournament_logs/run_05_sf2200_main_search_see_and_hanging_eval/tournament_sf2200_50games.pgn): Complete 50-game PGN format for chess GUI / analysis board import.

---

## 4. Final Match Results & Critical Diagnostic Findings

### Match Score:
- **ChessBot Wins**: **6 wins (12.0%)**
- **Stockfish 2200 Wins**: **28 wins (56.0%)**
- **Draws**: **16 draws (32.0%)**
- **Overall Score**: **14.0 / 50.0 = 28.0%**
- **Relative Elo**: **-164.1 Elo**
- **Calibrated Absolute Strength**: **~2036 Elo**

### Historical Comparison Across Runs vs Stockfish 2200 Elo:

| Run | Configuration | Games | Wins | Losses | Draws | Score % | Loss % | Calibrated Elo |
|:---|:---|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
| **Match 7** | Baseline (Pre-Luft, Pre-Defenders, Pre-SEE) | 20 | 3 | 13 | 4 | 25.0% | 65.0% | ~2009 Elo |
| **Run 02** | + Outposts & Early Queen Penalties | 50 | 10 | 20 | 20 | 40.0% | 40.0% | ~2130 Elo |
| **Run 03** | + King Luft & Proximity Defenders | 50 | 13 | 19 | 18 | 44.0% | 38.0% | ~2158 Elo |
| **Run 04** | **+ Quiescence SEE Pruning & Move Ordering** | **50** | **9** | **16** | **25** | **43.0%** | **32.0%** | **~2151 Elo** |
| **Run 05** | + Main Search Hard SEE Pruning & Hanging Eval | 50 | 6 | 28 | 16 | 28.0% | 56.0% | ~2036 Elo |

### Root Cause Analysis of the Run 05 Regression:

1. **The Opponent Sacrifice Blindness Bug in Main Search SEE Pruning**:
   - `negamax()` searches nodes for **both** sides.
   - When evaluating if a defense is sound, ChessBot generates Stockfish's responses.
   - Because all moves with `SEE < 0` at `depth <= 3` were hard-pruned (`continue;`), **any tactical sacrifice by Stockfish** (e.g. `Qxg6+`, `Bxh2+`, `Bxa7+`) was pruned from the tree as if it were an illegal move!
   - ChessBot incorrectly concluded that lines allowing sacrifices were 100% safe, leading to 11 catastrophic short-loss miniatures:
     - **Game 10 (23 plies)**: Stockfish played `10. Qxg6+!` (Queen sac). ChessBot never evaluated it and was checkmated in 23 plies.
     - **Game 18 (47 plies)**: Stockfish played `17. Bxa7+!` and `19. Bxb6+!` (Bishop sacs). Pruned by SEE.
     - **Game 35 (50 plies)**: Stockfish played `17... Bxh2+!` (Bishop sac). Pruned by SEE.
     - **Game 49 (56 plies)**: Stockfish played tactical sacrifices on the kingside. Pruned by SEE.

2. **Conclusion & Remediation**:
   - Hard SEE pruning in `negamax()` must be removed. SEE pruning belongs strictly in Quiescence Search with stand-pat bounds.
   - Move ordering demotion (`-50,000` for `SEE < 0`) is 100% safe because moves remain in the search tree.

