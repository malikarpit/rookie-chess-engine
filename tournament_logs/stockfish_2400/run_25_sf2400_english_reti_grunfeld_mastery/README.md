# Tournament Run 25: English, Reti & Grünfeld Mastery

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **9W – 14L – 27D (45.0%, 22.5 / 50 pts)**
- **Estimated ChessBot Elo**: **~2365 Elo (-34.9 Elo vs Stockfish 2400)**

---

## Key Breakthroughs & Validations in Run 25
1. **English Opening 100% Undefeated (0 Losses across 4 games!)**:
   - In Run 24, English Opening lost Games 16, 43, and 44.
   - In Run 25, with our repertoire sealing (Reverse Dragon `6.h4`, `2.d3` defense, `3.Nf3` priority), **all 4 English games drew comfortably**: Games 15, 16, 43, and 44!
2. **Reti Opening Solidified**:
   - Games 18, 45, and 46 drew comfortably with the Capablanca setup.
3. **Sicilian Sweep**:
   - Games 5, 6, and 34 were all won by ChessBot!
4. **Grünfeld Game 28 Converted**:
   - Game 28 (which was lost in 67 plies in Run 24) held to a 150-ply draw with the new `5...Ne4!` line.

---

## Diagnosed Bottlenecks for Run 26
1. **Unsound 2...a6? in Queen's Gambit (Game 12)**:
   - Line 224 in `book.cpp` had Black play `1.d4 d5 2.c4 a6? 3.cxd5 Qxd5? 4.Nc3`, losing in 61 plies.
   - *Fix*: Replace with classical Semi-Slav Meran `2...e6 / 2...c6`, and prioritize `2...c6` vs `1.d4 d5 2.c4`.
2. **Passive London System Sideline (Game 11)**:
   - White played `1.d4 d5 2.Bf4?! 3.Nc3?!` and lost in 108 plies.
   - *Fix*: Prioritize `2.c4` (Queen's Gambit) for White vs `1.d4 d5`.
3. **Passive Philidor / Pirc from Startpos (Game 2)**:
   - Black played `1.e4 d7d6?!` from startpos and lost in 119 plies.
   - *Fix*: Prioritize `1...c5` (Sicilian) for Black against `1.e4` from startpos.
4. **Passive 3...Nc6?! in Queen's Pawn (Game 40)**:
   - Black played `1.d4 d5 2.Nf3 Nf6 3.e3 Nc6?!` blocking the c-pawn and lost in 59 plies.
   - *Fix*: Prioritize `3...c5` vs `1.d4 d5 2.Nf3 Nf6 3.e3`.
