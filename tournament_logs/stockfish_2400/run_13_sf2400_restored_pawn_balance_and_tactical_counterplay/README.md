# Tournament Run 13: Restored Pawn Balance & Tactical Counterplay

## Match Overview
- **Date**: 2026-09-10
- **Opponent**: Stockfish 19 (Calibrated at `UCI_Elo 2400`, single-threaded, 64 MB hash)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50 games (alternating colors, balanced openings)

---

## Final Scorecard

| Engine | Score | Wins | Losses | Draws | Win % | Elo Diff | Absolute Elo |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **ChessBot** | **24.0 / 50** | **8** | **10** | **32** | **48.0%** | **-13.9 Elo** | **~2386 Elo** |
| Stockfish 2400 | 26.0 / 50 | 10 | 8 | 32 | 52.0% | +13.9 Elo | 2400 Elo |

- **ChessBot as White**: 3W – 5L – 17D (Total 25)
- **ChessBot as Black**: 5W – 5L – 15D (Total 25)

---

## Key Highlights & Validated Fixes

1. **Massive Reduction in Losses (Cut by 50%)**:
   - Losses plummeted from 20 in Run 12 down to just **10** in Run 13.
   - Restoring balanced passed pawn weights (`W_PASSED_PAWN = {5, 15}`) and eliminating the experimental advance bonus completely stopped the king-abandoning pawn rushes seen in Run 12.
2. **Italian Game Paris Counter & Giuoco Piano Dominance (2.0 / 2 - 100% Sweep)**:
   - **Game 47 (White)**: Won in **69 plies** against `4. c3 f5`!
   - **Game 48 (Black)**: Won in **72 plies** as Black against Giuoco Piano!
3. **Black Resilience & High-Profile Wins**:
   - **Game 2 (Black)**: Won in 100 plies from `startpos`!
   - **Game 23 (White)**: Won in 87 plies in the Slav Defense!
   - **Game 26 (Black)**: Won in 136 plies in the Sicilian!
   - **Game 33 (White)**: Won in 109 plies in the Sicilian!
   - **Game 36 (Black)**: Won in 138 plies in the French Defense!
   - **Game 44 (Black)**: Won in 134 plies in the English Opening!

---

## Diagnostic Forensics Across the 10 Losses

1. **Pinned Defender Blindspot in SEE (Games 5 & 27)**:
   - In Game 5 and Game 27, White had King on `g1` and pawn on `g2`. Black pinned `g2` to `g1` along the g-file using the Queen on `g5`.
   - Black played `...Bxh3!` and `...Rxh3!!`.
   - Because `see()` treated `g2` as a legal recapturer, SEE evaluated the captures as negative/losing for Black (`-400 cp`), pruning them in `qsearch`.
   - White assumed `h3` was safe, played `29. Ne4` and `26. Rd3`, and was immediately mated.
   - **Action**: Implement pin-aware recapture filtering in `see.cpp` and a king shield pin penalty in `heuristic.cpp`.
2. **Black Cozio Defense in Ruy Lopez (Games 22 & 50)**:
   - In both games, Black played `3... Nge7` from opening book, which created a cramped position easily converted by Stockfish.
   - **Action**: Enforce `3... a6!` (Morphy Defense) as Black in the Ruy Lopez.
3. **Caro-Kann Lines (Games 37 & 38)**:
   - Game 37 (`3... Bg4`) lacked the GM response `4. h3 / 5. Be2 / 7. c3`.
   - Game 38 (`5. Bf4`) lacked the GM response `5... Nf6 6. Bd3 Bg4 7. Nf3 e6`.
   - **Action**: Add verified GM lines to `book.cpp`.
