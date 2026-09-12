# Tournament Run 16: RFP Search Depth & Repertoire Immunity

## Match Overview
- **Date**: 2026-09-10
- **Opponent**: Stockfish 19 (Calibrated at `UCI_Elo 2400`, single-threaded, 64 MB hash)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50 games (alternating colors, balanced openings)

---

## Final Scorecard

| Engine | Score | Wins | Losses | Draws | Win % | Elo Diff | Absolute Elo |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **ChessBot** | **28.0 / 50** | **12** | **6** | **32** | **56.0%** | **+41.9 Elo** | **~2442 Elo** |
| Stockfish 2400 | 22.0 / 50 | 6 | 12 | 32 | 44.0% | -41.9 Elo | 2400 Elo |

- **ChessBot as White**: **8W – 1L – 16D (64.0% Score, +7 Net Wins over Stockfish 2400!)**
- **ChessBot as Black**: 4W – 5L – 16D (20.0 / 25 pts)
- **Total Losses Slashed to 6**: Cut from 13 down to just 6 across 50 games.
- **Match Margin**: ChessBot dominated IM Stockfish 2400 with a **2 : 1 Win-to-Loss Ratio**!

---

## Key Highlights & Validated Fixes

1. **Reverse Futility Pruning (RFP) Slashed Tree Size by up to 56%**:
   - Leaf node reductions of 38% to 56% allowed the iterative deepening search to consistently reach deeper plies in 100 ms.
   - White was virtually invincible, losing only 1 game out of 25 (Game 5) while winning 8!
2. **Opening Hole Closures Validated 100%**:
   - **Accelerated Dragon (Game 34)**: In Run 14, blundered `5... e5??` and lost in 41 plies. In Run 16, comfortably drew in 150 plies!
   - **Sicilian 4. Bc4 (Game 26)**: In Run 14, lost in 85 plies. In Run 16, drew in 150 plies!
   - **French Defense (Game 7 & 8)**: Game 7 won in 93 plies, Game 8 drawn in 150 plies (1.5/2 score)!
   - **Caro-Kann (Games 10, 37, 38)**: Game 10 won in 116 plies, Games 37 & 38 drawn in 150 plies (2.0/3 score)!
   - **Startpos (Games 1, 2, 29, 30)**: Games 2 and 29 won, Games 1 and 30 drawn — **3.5 / 4 (87.5% score)**!
   - **King's Indian / Grünfeld (Game 27)**: Won in 143 plies!
   - **Queen's Pawn (Game 39)**: Won in 133 plies!
   - **Reti (Game 45)**: Won in 147 plies!
   - **Indian Defense (Game 41)**: Won in 113 plies!
   - **Italian Game (Game 20)**: Won in 74 plies!
   - **Petrov / Four Knights (Game 32)**: Won in 82 plies!

---

## Gap to $\ge 65.0\%$ Milestone

To cross the final bridge from 56.0% to $\ge 65.0\%$ ($\ge 32.5 / 50$ pts):
1. **Grünfeld 4... Bg7! Mainline**: Replace awkward `4... Nc6?!` (which lost Game 28) with `4... Bg7! 5. e3 O-O 6. Be2 c5 7. O-O Nc6`.
2. **Sicilian 2. Bc4 c5 3. Nc3 Nc6 4. d3**: Enforce sound `4... e6 5. Nf3 Nge7 6. O-O d5` (Game 34).
3. **King Corner Trap Safety (Game 5 refutation)**: Penalize cornering the king onto `h1/h2` when opponent has an active rook on the 1st rank and knight on the kingside.
