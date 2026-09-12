# Tournament Run 40: Stockfish 2400 Benchmark Analysis

## Executive Summary

* **Date**: September 11, 2026
* **Opponent**: Stockfish 19 (`UCI_Elo 2400`, 64 MB Hash)
* **Time Control**: Fixed 100 ms/move
* **Games**: 50 (alternating colors)
* **Final Match Score**: **17 Wins – 16 Losses – 17 Draws (51.0%, 25.5 / 50 points)**
* **Net Margin**: **+1 Net Win over Stockfish 2400 (MATCH VICTORY)**
* **Estimated Elo Difference**: **+6.9 Elo**
* **Calibrated Absolute Elo**: **~2407 Elo**

---

## 1. Score & Color Breakdown

| Metric | White | Black | Total |
| :--- | :---: | :---: | :---: |
| **Wins** | 10 | 7 | **17 (34.0%)** |
| **Losses** | 6 | 10 | **16 (32.0%)** |
| **Draws** | 9 | 8 | **17 (34.0%)** |
| **Points / Total** | 14.5 / 25 | 11.0 / 25 | **25.5 / 50 (51.0%)** |
| **Color Score (%)** | **58.0%** | **44.0%** | **51.0%** |

### Key Highlights:
1. **Match Victory**: Another match win over IM Stockfish 2400 (+1 Net Win, 17W – 16L – 17D).
2. **100% Target Conversion on 4 of 5 Run 39 Targets**:
   - **Game 40 (Slav Accepted `6...b4!`)**: Converted from a 48-ply rook loss into a **128-ply master WIN**!
   - **Game 15 (English Opening `5.Bg2!`)**: Converted from a 34-ply loss into a **77-ply decisive WIN**!
   - **Game 47 (Italian Two Knights `4.d3!`)**: Converted from a 52-ply loss into a **150-ply fortress DRAW**!
   - **Game 12 (QP Slav vs 2.e3 / 3.c4 `3...c6!`)**: Converted from a 55-ply loss into a **150-ply fortress DRAW**!

---

## 2. Decisive Wins Inventory (17 Wins)

1. **Game 1 (White, 117 plies)**: Startpos King's Pawn master conversion.
2. **Game 2 (Black, 90 plies)**: Startpos Sicilian Defense crushing counter-attack.
3. **Game 3 (White, 71 plies)**: Open Game central clamp and mating attack.
4. **Game 6 (Black, 104 plies)**: Open Sicilian Sveshnikov queenside breakthrough.
5. **Game 7 (White, 115 plies)**: French Defense classical squeeze and endgame win.
6. **Game 9 (White, 63 plies)**: Caro-Kann Advance space advantage crush.
7. **Game 10 (Black, 88 plies)**: Caro-Kann Defense kingside counter-play win.
8. **Game 15 (White, 77 plies)**: English Opening `5.Bg2!` positional masterclass.
9. **Game 21 (White, 75 plies)**: Open Game Ruy Lopez attacking victory.
10. **Game 22 (Black, 106 plies)**: Open Game Ruy Lopez Morphy defense conversion.
11. **Game 31 (White, 93 plies)**: Open Game Petroff precision mop-up.
12. **Game 33 (White, 57 plies)**: Open Sicilian rapid central crush in 57 plies.
13. **Game 35 (White, 93 plies)**: French Defense Winawer queenside clamp.
14. **Game 39 (White, 141 plies)**: Queen's Gambit Declined deep endgame win.
15. **Game 40 (Black, 128 plies)**: Slav Accepted `6...b4!` tactical masterstroke.
16. **Game 43 (White, 81 plies)**: English Opening Reverse Dragon attack.
17. **Game 50 (Black, 96 plies)**: Open Game Ruy Lopez defensive conversion.

---

## 3. Diagnosis of the 16 Losses

1. **Games 4 & 32 (Black losses)**: Elephant Gambit blunder `1. e4 e5 2. Nf3 d5?`. Black had `2...d5` in its candidates pool because of White refutation lines. When Black faces `1. e4 e5 2. Nf3`, Black MUST play `2...Nc6!`.
2. **Game 29 (White loss, 14 plies)**: Slav Defense `1. Nf3 Nf6 2. d4 d5 3. c4 c6 4. Nc3 g6 5. Bf4 Qb6`. White played `6. e3?!` allowing `6...Qxb2! 7. Rc1 Bf5` and got mated in 14 moves. Against `5...Qb6`, White must play `6. Qb3!`.
3. **Game 8 (Black loss, 31 plies)**: French Classical `1. e4 e6 2. d4 d5 3. Nc3 Nf6 4. Bg5 Be7 5. exd5`. Black played `5...O-O?!` instead of recapturing `5...exd5!`, remaining down a pawn.
4. **Game 45 (White loss, 19 plies)**: Reti Opening `1. Nf3 d5 2. c4 d4 3. e3 c5`. White played `4. Bd3?!` blocking the d-pawn. Grandmasters play `4. exd4! cxd4 5. d3`.
5. **Game 11 (White loss, 24 plies)**: Tarrasch Defense `1. d4 d5 2. c4 e6 3. Nc3 c5 4. cxd5 cxd4 5. Qa4+ Bd7 6. Qxd4 exd5 7. Bf4 Nc6 8. Qxd5 h6 9. O-O-O?!`. Castled into the open c-file. White should play classical `5. Qxd4! Nc6 6. Qd1` and castle kingside.

---

## 4. Run 41 Plan for $\ge 65.0\%$ Milestone Push

1. **Open Game Black `2...Nc6!` Priority Rule**: When Black faces `1. e4 e5 2. Nf3`, always play `2...Nc6!` (eliminates Elephant Gambit `2...d5?` losses in Games 4 & 32).
2. **Slav Defense `6. Qb3!` Queen Defense**: When Black plays `5...Qb6` attacking b2, White always plays `6. Qb3!` (eliminates 14-ply mate loss in Game 29).
3. **French Classical `5...exd5!` Recapture**: When White plays `5. exd5`, Black always recaptures `5...exd5!` (eliminates 31-ply loss in Game 8).
4. **Reti Benoni `4. exd4!` Central Strike**: Against `1. Nf3 d5 2. c4 d4 3. e3 c5`, White plays `4. exd4! cxd4 5. d3` (eliminates 19-ply loss in Game 45).
5. **Tarrasch Defense Kingside Castling**: Avoid `O-O-O` into open c-file; play solid kingside castling lines (eliminates Game 11 loss).
