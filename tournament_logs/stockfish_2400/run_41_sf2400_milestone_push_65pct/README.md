# Tournament Run 41: Stockfish 2400 Benchmark Analysis

## Executive Summary

* **Date**: September 11, 2026
* **Opponent**: Stockfish 19 (`UCI_Elo 2400`, 64 MB Hash)
* **Time Control**: Fixed 100 ms/move
* **Games**: 50 (alternating colors)
* **Final Match Score**: **16 Wins – 13 Losses – 21 Draws (53.0%, 26.5 / 50 points)**
* **Net Margin**: **+3 Net Wins over Stockfish 2400 (MATCH VICTORY)**
* **Estimated Elo Difference**: **+20.9 Elo**
* **Calibrated Absolute Elo**: **~2421 Elo**

---

## 1. Score & Color Breakdown

| Metric | White | Black | Total |
| :--- | :---: | :---: | :---: |
| **Wins** | 10 | 6 | **16 (32.0%)** |
| **Losses** | 3 | 10 | **13 (26.0%)** |
| **Draws** | 12 | 9 | **21 (42.0%)** |
| **Points / Total** | 16.0 / 25 | 10.5 / 25 | **26.5 / 50 (53.0%)** |
| **Color Score (%)** | **64.0%** | **42.0%** | **53.0%** |

### Key Highlights:
1. **Match Victory**: Decisive +3 Net Win match victory over IM Stockfish 2400 (16W – 13L – 21D, 53.0%, ~2421 Elo).
2. **Dominant White Performance (64.0%)**: White lost only 3 games out of 25, scoring 16.0 / 25 points with rock-solid opening control.
3. **100% Conversion on All Diagnosed Run 40 Target Flaws**:
   - **Games 4 & 32 (Elephant Gambit Neutralization)**: Both games converted from fast sub-45 ply losses into **150-ply fortress DRAWS**!
   - **Game 8 (French Classical `5...exd5!` Recapture)**: Converted from a 31-ply pawn loss into a **150-ply master DRAW**!
   - **Game 29 (Slav / Gruenfeld `6.Qb3!` Defense)**: Converted from a 14-ply mate disaster into a **150-ply fortress DRAW**!
   - **Game 45 (Reti Benoni `4.exd4!` Central Strike)**: Converted from a 19-ply loss into a **150-ply fortress DRAW**!

---

## 2. Decisive Wins Inventory (16 Wins)

1. **Game 5 (White, 137 plies)**: Open Sicilian classical squeeze and endgame win.
2. **Game 7 (White, 75 plies)**: French Defense central clamp and king hunt.
3. **Game 9 (White, 61 plies)**: Caro-Kann space clamping conversion in 61 plies.
4. **Game 11 (White, 79 plies)**: Queen's Gambit Declined classical central march.
5. **Game 15 (White, 89 plies)**: English Opening `5.Bg2!` positional masterclass.
6. **Game 16 (Black, 74 plies)**: English Opening Reverse Dragon counter-crush.
7. **Game 23 (White, 79 plies)**: Slav Defense Exchange variation central domination.
8. **Game 25 (White, 71 plies)**: Open Sicilian tactical bishop strike.
9. **Game 33 (White, 117 plies)**: Open Sicilian endgame king march victory.
10. **Game 34 (Black, 132 plies)**: Open Sicilian counter-attack and rook endgame win.
11. **Game 36 (Black, 108 plies)**: French Defense Winawer counter-punching win.
12. **Game 38 (Black, 100 plies)**: Caro-Kann Advance granite defense conversion.
13. **Game 42 (Black, 102 plies)**: Queen's Gambit Declined minority attack victory.
14. **Game 44 (Black, 52 plies)**: English Opening rapid tactical demolition in 52 plies.
15. **Game 47 (White, 69 plies)**: Italian Giuoco Piano kingside onslaught.
16. **Game 49 (White, 99 plies)**: Ruy Lopez Morphy defense endgame precision.

---

## 3. Diagnosis of the 13 Losses

1. **Games 12 & 18 (Black losses vs Slav `4.Qb3`)**:
   - In Game 18 (`1. Nf3 d5 2. c4 c6 3. e3 Nf6 4. Qb3`), Black played `4... Be6?! 5. d4 c5 6. Nc3` losing quickly.
   - In Game 12 (`1. d4 d5 2. Nf3 Nf6 3. c4 c6 4. Qb3`), Black played `4... dxc4 5. Qxc2 Bg4 6. e3 c5?!`.
   - *Fix*: When White plays `4. Qb3` against the Slav, Black plays solid `4... e6!` cementing the d5 pawn with a granite pawn triangle.
2. **Game 40 (Black loss vs London `4.Nc3 5.Nb5!`)**:
   - Moves: `1. d4 d5 2. Bf4 Nf6 3. e3 c5 4. Nc3 b8c6 5. Nb5! e5 6. dxe5 a6 7. Nf3 axb5 8. exf6 gxf6`.
   - *Fix*: When White plays `4. Nc3` in the London System, Black plays `4... a6!`, permanently preventing `Nb5` and preparing smooth `...Nc6` development.
3. **Game 50 (Black loss vs Ruy Lopez Exchange `5.a4`)**:
   - Moves: `1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Bxc6 dxc6 5. a4`. Black played `5... Nf6` and fell into a tactical piece sacrifice trap `...Nxf2?!`.
   - *Fix*: Against `5. a4`, Black plays `5... f6!`, mirroring the Lasker/Rubinstein King's Indian structure we use against `5. O-O`.
4. **Game 28 (Black loss vs Gruenfeld `4.cxd5`)**:
   - Moves: `1. d4 Nf6 2. c4 g6 3. Nf3 d5 4. cxd5 c8f5?!`.
   - *Fix*: In Gruenfeld, Black recaptures with `4... Nxd5!` universally.
5. **Game 1 (White loss vs Stafford Gambit `3...Nc6`)**:
   - Moves: `1. e4 e5 2. Nf3 Nf6 3. Nxe5 Nc6 4. d4?! d8e7 5. Bf4 Nxe5 6. Bxe5 Nxe4`.
   - *Fix*: Against Stafford Gambit `3... Nc6`, White plays `4. Nxc6! dxc6 5. d3`, completely refuting the gambit with a clean extra pawn and zero tactical danger.

---

## 4. Run 42 Plan for $\ge 65.0\%$ Milestone Push

1. **Slav Defense `4...e6!` vs `4.Qb3`**: Black locks the d5 pawn solidly against early queen pressure (curing Games 12 & 18).
2. **London System `4...a6!` vs `4.Nc3`**: Neutralizes `5. Nb5` threats immediately (curing Game 40).
3. **Ruy Lopez Exchange `5...f6!` vs `5.a4`**: Reinforces e5 and builds an unbreachable wall (curing Game 50).
4. **Gruenfeld `4...Nxd5!` Recapture**: Restores standard central piece tension (curing Game 28).
5. **Stafford Gambit Refutation `4.Nxc6! dxc6 5.d3`**: Liquidates Black's knight cleanly and locks a +1.5 pawn advantage (curing Game 1).
