# Tournament Run 06: ChessBot vs Stockfish 2200 Elo (Option 3 — Soft LMR, Check-Safe Quiescence & Tuned Threat Evaluation)

## 1. Engine Configuration & What Changed in this Round of Test

This round incorporates **Official Change 16** (Option 3), directly fixing the opponent-sacrifice blindness caused by the blunt hard prune in Run 05:

### Official Change 16: Soft LMR with Re-Search, In-Check Quiescence Handling & Subtle Threat Evaluation

1. **Elimination of Main Search Hard SEE Prune (`src/search/search.cpp`)**:
   - **Why**: Run 05 showed that hard-pruning moves with `SEE < 0` at `depth <= 3` inside `negamax()` blinded the engine to opponent sacrifices (`Qxg6+`, `Bxh2+`, `Bxa7+`), leading to 11 rapid miniatures.
   - **Fix**: Completely removed the hard prune (`continue;`). No candidate move is ever discarded outright in `negamax()`.

2. **Soft Pruning via Late Move Reductions (LMR) with Re-Search (`src/search/search.cpp`)**:
   - **How**: Losing captures (`SEE < 0`) searched late in the move order ($i \ge 4$) are reduced by 1 ply (`depth - 2`).
   - **Check Immunity**: If the position is in check (`in_check`) or the move itself gives check (`gives_check`), reductions are strictly prohibited.
   - **Re-Search Safety Net**: If a tactical sacrifice beats alpha (`score > alpha`), the engine immediately re-searches the line at 100% full depth (`depth - 1`).

3. **In-Check Handling in Quiescence Search (`src/search/search.cpp`)**:
   - **Why**: When in check, standing pat is illegal in chess. Previously, `quiescence()` computed `stand_pat` unconditionally, risking false optimistic cutoffs when the king was under attack.
   - **Fix**: When `in_check`:
     - `stand_pat` is disabled.
     - All legal moves (evasions) are generated.
     - If no legal moves exist, returns `-SCORE_MATE + ply` (exact checkmate detection).
     - SEE pruning is disabled when in check (all evasions are searched).

4. **Tuned Subtle Threat Evaluation (`src/eval/heuristic.cpp`)**:
   - **Why**: The previous 40 cp hanging piece penalty caused artificial paranoia and premature king retreats.
   - **Fix**: Reduced `W_HANGING_UNDEFENDED` to `{ 12, 8 }` (a gentle 12 cp nudge). Disabled `W_HANGING_OUTGUNNED` (`{ 0, 0 }`), allowing natural tactical tension on defended squares.

5. **Testing & Verification**:
   - New unit test `MainSearchSEEPruningTest.RejectsBlunderUnderSacrificialThreat` passes.
   - Verified that Game 10 motif (`8. Bd3`) now correctly chooses `8... Nf6` under 100ms move time, completely preventing the 23-ply mate.
   - **295 of 295 unit tests pass (100%)**.

---

## 2. Match Details
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2200`)
- **Total Games**: 50 games
- **Thinking Time**: 100 ms/move
- **Hash**: 64 MB
- **Openings**: 24 distinct opening variations alternating White and Black
- **Target**: Eradicate short-loss miniatures, restore ~2160+ Elo performance, and test soft LMR resilience.

---

## 3. Included Log Files
- `tournament_sf2200_50games.md`: Move-by-move notation, plies, duration, and termination reason for all 50 games.
- `tournament_sf2200_50games.pgn`: Complete 50-game PGN format for chess GUI / analysis board import.
