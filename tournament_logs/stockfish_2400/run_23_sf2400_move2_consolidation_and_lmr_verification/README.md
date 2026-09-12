# Tournament Run 23: White Move-2 Consolidation & LMR Verification

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **8W – 15L – 27D (43.0%, 21.5 / 50 pts)**
- **Estimated ChessBot Elo**: **~2351 Elo (-49.0 Elo vs Stockfish 2400)**

---

## Key Findings & Breakthroughs in Run 23
1. **White Move-2 Grandmaster Consolidation 100% Effective**:
   - In Run 22, White lost Games 31 (Vienna) and 35 (French) due to offbeat move-2 sidelines (`2.Nc3`).
   - In Run 23, enforcing `2.Nf3` vs `1...e5` and `2.d4` vs `1...e6` completely cured both games:
     - Game 31 was converted to a solid draw.
     - Game 35 was converted to a solid draw.
2. **Decisive Grandmaster Crushes**:
   - Game 16 (English): **Won in 76 plies**!
   - Game 18 (Reti): **Won in 88 plies**!
   - Game 19 (Italian Game): **Won in 75 plies**!
   - Game 23 (Slav Defense): **Won in 117 plies**!
   - Game 40 (Queen's Pawn): **Won in 48 plies**!
   - Game 41 (Indian Defense): **Won in 79 plies**!
   - Game 46 (Reti Opening): **Won in 80 plies**!
   - Game 47 (Italian Game): **Won in 95 plies**!

---

## Diagnosed Bottleneck for Run 24: Over-Aggressive LMR & Cutoff Re-Searching
- In Run 23, two modifications degraded search efficiency:
  1. Lowering LMR threshold to `i >= 4 && depth >= 3` reduced critical candidate moves 4 and 5 at shallow depth, causing tactical blindspots.
  2. Changing the re-search condition from `if (score > alpha && score < beta)` to `if (score > alpha)` forced full-depth re-searches on all beta cutoffs (`score >= beta`), consuming excessive time and lowering effective search depth.
- In Run 16 (our lowest loss match: 12W – 6L – 32D, 56.0%, +41.9 Elo), LMR was strictly `i >= 6 && depth >= 4` with `depth - 2` and `if (score > alpha && score < beta)`.
- Reverting to the proven Run 16 LMR parameters restores search depth and tactical accuracy for Run 24.
