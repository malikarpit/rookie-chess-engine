# Tournament Run 09: ChessBot vs Stockfish 2200 Elo (Aspiration Windows & RFP Post-Mortem)

## 1. Engine Configuration Tested

In this experimental round, two standard search acceleration techniques were implemented:
1. **Reverse Futility Pruning (RFP / Static Null Move Pruning)**:
   - At pre-frontier nodes (`depth <= 2`), if `static_eval - 120 * depth >= beta`, prune early and return `beta`.
2. **Aspiration Windows**:
   - Initial window of `[last_score - 25, last_score + 25]` at `depth >= 4`, with exponential widening on fail-low and fail-high.
3. **Pure-Endgame Passed Pawn Cohesion**:
   - `W_PASSED_CONNECTED = { 0, 35 }` restricted to rank 4+ (`rel_r >= 3`).

---

## 2. Match Results vs Stockfish 2200 Elo (100ms/move, 64MB Hash)

- **ChessBot Wins**: **10 wins (20.0%)**
- **Stockfish Wins**: **24 wins (48.0%)**
- **Draws**: **16 draws (32.0%)**
- **Overall Score**: **18.0 / 50.0 = 36.0%**
- **Relative Elo**: **-100.0 Elo** vs Stockfish 2200
- **Calibrated Absolute Elo**: **~2100 Elo**

---

## 3. Root Cause Analysis & Post-Mortem

Detailed game inspection and UCI diagnostic logs revealed two fatal failure modes:

### A. Reverse Futility Pruning (RFP) Caused Tactical Checkmate Blindness
- **Mechanism**: At pre-frontier nodes (`depth <= 2`), when ChessBot was statically ahead in material (e.g., +200 to +500 cp), `static_eval - 120 * depth >= beta` evaluated to `true`.
- **The Fatal Flaw**: Static evaluation only assesses material, piece-square tables, and positional factors—it has **zero tactical or checkmate vision**.
- **The Consequence**: When the opponent (Stockfish) created mating threats or counter-attacks (such as `...Qh5`, `...Qh3`, and `...Qh2#`), RFP falsely assumed the position was completely winning and **pruned the node without searching Stockfish's mating replies**.
- **Blunder Examples**:
  - **Game 21 (0-1 in 36 plies)**: ChessBot played `14. Nf3-g5` and `17. Ng5-f7` grabbing material because RFP pruned Black's devastating checkmate `...Qh3` and `...Qh2#`.
  - **Game 48 (0-1 in 29 plies)**: Black grabbed a rook on `h1` (`...Nxf2-h1`), putting static eval at +500. RFP cut off and completely missed White's mate attack (`Qh5`, `Bxf7+`, `Qh6#`).
  - **Game 36 (0-1 in 45 plies)** and **Game 22 (0-1 in 53 plies)**: Identical tactical blindness resulting in early checkmates.

### B. Aspiration Windows Caused Re-Search Overhead at Short Time Controls
- At 100ms per move, the engine reaches Depth 5 to 7.
- In volatile or sharp positions, fail-low or fail-high required full-window re-searches.
- At 100ms, a re-search consumed the remaining move time, causing the engine to abort mid-search and fall back to shallow, incomplete depths (Depths 3–4).

---

## 4. Key Takeaway & Immediate Action

In engines searching at moderate depths (Depths 5–8 at 100ms), **Tactical Completeness and Search Soundness strictly dominate speculative forward pruning**.
- **Action**: Completely revert Reverse Futility Pruning and Aspiration Windows.
- **Proceed to Run 10**: Test the clean, verified search engine with the calibrated pure-endgame passed pawn cohesion fix (`{0, 35}`, `rel_r >= 3`).
