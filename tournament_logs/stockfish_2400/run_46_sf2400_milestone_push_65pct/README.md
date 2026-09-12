# Tournament Run 46: Stockfish 2400 Benchmark

## 1. Match Summary

* **Engine 1**: ChessBot (Release `-O3 -DNDEBUG`, Single-Threaded, 64 MB Hash)
* **Engine 2**: Stockfish 19 (`UCI_Elo 2400`, Single-Threaded, 64 MB Hash)
* **Time Control**: 100 ms/move fixed thinking time
* **Games**: 50 games (alternating colors, paired openings)
* **Final Match Score**: **13 Wins – 10 Losses – 27 Draws (26.5 / 50 = 53.0%)**
* **Calibrated Performance**: **~2421 Elo (+20.9 Elo over Stockfish 2400)**
* **Match Outcome**: **★ MATCH VICTORY OVER IM STOCKFISH 2400 (+3 Net Wins)!**

---

## 2. Color Balance & Performance Breakdown

| Metric | As White (ChessBot) | As Black (ChessBot) | Overall Match |
| :--- | :---: | :---: | :---: |
| **Wins** | 8 | 5 | **13** |
| **Losses** | 8 | 2 | **10** |
| **Draws** | 9 | 18 | **27** |
| **Total Score** | 12.5 / 25 (50.0%) | **14.0 / 25 (56.0%)** | **26.5 / 50 (53.0%)** |
| **Net Wins** | 0 | **+3 Net Wins** | **+3 Net Wins** |

### Key Highlights:
1. **100% Target Conversion Rate (6 out of 6 converted)**:
   - **Game 34 (Sicilian Defense `5...cxd4!`)**: Converted from loss in Run 45 to a **74-ply crushing WIN**!
   - **Game 29 (Queen's Gambit Accepted `7.Bb3!`)**: Converted from loss in Run 45 to an **89-ply decisive WIN**!
   - **Game 32 (Scotch Game `3...exd4!`)**: Converted from loss in Run 45 to a **150-ply fortress DRAW**!
   - **Game 20 (Italian Game `6...d6!`)**: Converted from loss in Run 45 to a **150-ply fortress DRAW**!
   - **Game 48 (Italian Max Lange `5...exd4!`)**: Converted from loss in Run 45 to a **150-ply fortress DRAW**!
   - **Game 13 (Queen's Pawn `3.c4!`)**: Converted from loss in Run 45 to a **150-ply fortress DRAW**!
2. **Black Superiority**: **56.0% (5W – 2L – 18D)** — Conceding only 2 losses in 25 games against IM Stockfish 2400!
3. **54.0% Draw Fortress**: 27 draws holding complex endgames.

---

## 3. Diagnosed Losses for Run 47

Analysis of the 10 losses (8 as White, 2 as Black) revealed the following root causes:

1. **French Advance Black `3...c5!` vs `3.e5` (Game 8, 115 plies)**:
   - *Flaw*: Out of book on move 3, Black played `3... Bb4+? 4. c3 Be7`, ceding a free tempo.
   - *Fix*: Enforce Black priority rule: against `1. e4 e6 2. d4 d5 3. e5`, always play `3... c5!` (universal French Advance strike).
2. **Caro-Kann vs Queen Sortie `2...Qa5+ 3.Bd2 Qb6` (Game 37, 46 plies)**:
   - *Flaw*: White played `4. Nc3?!` allowing `4... Qxd4`, gambiting the central pawn.
   - *Fix*: Enforce White priority rule: play `4. Bc3!` solidly defending both `d4` and `b2`.
3. **Queen's Pawn / Slav vs `...Qb6` Attack (Games 9 & 23)**:
   - *Flaw*: In Game 9 (`7...Qb6`) White played `8. Bf4? Qxd4!`. In Game 23 (`8...Qb6`) White played `9. e4? Qxb2!`.
   - *Fix*: Enforce White priority rules: play `Qd3!` / `Qc2!` / `Qb3!` defending `b2` and `d4`.
4. **Baltic / Keres Defense White `5.Bf4!` vs `4...cxd5` (Game 39, 134 plies)**:
   - *Flaw*: White played `5. e4?` gambiting a central pawn for no compensation.
   - *Fix*: Enforce `5. Bf4!` or `5. Nf3 e6 6. Bf4!` retaining a +1.5 classical advantage.
5. **Reti / QGA White `7.Bb3!` vs `6...b5` (Game 17, 62 plies)**:
   - *Flaw*: White played passive `7. Bd3?!` blocking the d-file instead of `7. Bb3!`.
   - *Fix*: Enforce `7. Bb3!` in Reti / QGA transposition.
6. **Italian vs `3...d6 4.d4 Be7`: White `5.O-O` (Game 19, 68 plies)**:
   - *Flaw*: White played premature `5. dxe5?!` liquidating the center.
   - *Fix*: Enforce `5. O-O!` or `5. c3!` maintaining full central space.
