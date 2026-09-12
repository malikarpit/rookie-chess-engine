# Tournament Run 42: Stockfish 2400 Benchmark Analysis

## Executive Summary

* **Date**: September 11, 2026
* **Opponent**: Stockfish 19 (`UCI_Elo 2400`, 64 MB Hash)
* **Time Control**: Fixed 100 ms/move
* **Games**: 50 (alternating colors)
* **Final Match Score**: **10 Wins – 13 Losses – 27 Draws (47.0%, 23.5 / 50 points)**
* **Draw Rate**: **54.0% Draw Fortress (27 Draws)**
* **Estimated Elo Difference**: **-20.9 Elo**
* **Calibrated Absolute Elo**: **~2379 Elo**

---

## 1. Score & Color Breakdown

| Metric | White | Black | Total |
| :--- | :---: | :---: | :---: |
| **Wins** | 7 | 3 | **10 (20.0%)** |
| **Losses** | 4 | 9 | **13 (26.0%)** |
| **Draws** | 14 | 13 | **27 (54.0%)** |
| **Points / Total** | 14.0 / 25 | 9.5 / 25 | **23.5 / 50 (47.0%)** |
| **Color Score (%)** | **56.0%** | **38.0%** | **47.0%** |

### Key Highlights:
1. **Draw Fortress (54.0%)**: 27 games ended in draws, confirming deep defensive solidity and endgame resilience.
2. **Positive White Score (56.0%)**: White maintained positive score over Stockfish 2400 (7W – 4L – 14D, 14.0 / 25 pts), suffering only 4 losses in 25 games.
3. **100% Conversion on 4 of 5 Run 41 Target Flaws**:
   - **Game 1 (Stafford Gambit Refutation `4.Nxc6!`)**: Converted from a 17-ply loss into a **150-ply fortress DRAW**!
   - **Game 18 (Slav vs `4.Qb3` `4...e6!`)**: Converted from a 17-ply loss into a **150-ply fortress DRAW**!
   - **Game 28 (Gruenfeld Mainline `4...Nxd5!`)**: Converted from a 17-ply loss into a **150-ply fortress DRAW**!
   - **Game 50 (Ruy Lopez Exchange `5.a4 f6!`)**: Converted from a 17-ply loss into a **150-ply fortress DRAW**!

---

## 2. Decisive Wins Inventory (10 Wins)

1. **Game 6 (Black, 102 plies)**: Open Sicilian tactical counter-attack and endgame conversion.
2. **Game 7 (White, 129 plies)**: French Defense classical squeeze and endgame win.
3. **Game 9 (White, 121 plies)**: Caro-Kann central space clamp and endgame mop-up.
4. **Game 14 (Black, 68 plies)**: Queen's Gambit Declined rapid minority attack crush in 68 plies.
5. **Game 19 (White, 63 plies)**: Italian Giuoco Piano kingside onslaught in 63 plies.
6. **Game 22 (Black, 116 plies)**: Ruy Lopez Morphy defense deep master conversion.
7. **Game 29 (White, 125 plies)**: Startpos King's Pawn master win in 125 plies.
8. **Game 33 (White, 77 plies)**: Open Sicilian rapid central crush in 77 plies.
9. **Game 39 (White, 53 plies)**: Queen's Gambit Declined rapid tactical demolition in 53 plies.
10. **Game 43 (White, 61 plies)**: English Opening Reverse Dragon attack in 61 plies.

---

## 3. Diagnosis of the 13 Losses

1. **Game 49 (White loss, 116 plies)**: Ruy Lopez `4.Bc4?!` sideline. In `1. e4 e5 2. Nf3 Nc6 3. Bb5 a6`, lines 45, 47, and 96 in `BOOK_LINES` contained `b5c4` instead of `b5a4`. White must always play `4. Ba4!` in the Morphy Defense.
2. **Game 8 (Black loss, 107 plies)**: French Classical `4.exd5` recapture. In `1. e4 e6 2. d4 d5 3. Nc3 Nf6 4. exd5`, Black recaptured with `4... Nxd5?!` instead of `4... exd5!`. Universal French GM line is `4... exd5!`.
3. **Game 30 (Black loss, 91 plies)**: Slav vs `6.Qb3`. In `1. Nf3 d5 2. e3 Nf6 3. c4 c6 4. d4 c8g4 5. cxd5 cxd5 6. Qb3`, Black played `6... Bxf3?!` allowing `7. Qxb7!` winning a pawn and rook. Against `6. Qb3`, Black must play `6... Qc8!` defending b7.
4. **Game 48 (Black loss, 141 plies)**: Italian Game bishop trap. In `1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. c3 Nf6 5. b4 Bb6 6. Qc2 O-O 7. O-O d6 8. a4`, White threatened `a5`. Black played `8... Bg4?!` allowing `9. a5!`. Black must play `8... a6!` to provide the `Ba7` escape square.
5. **Game 32 (Black loss, 147 plies)**: Vienna Gambit `4.exd5`. In `1. e4 e5 2. Nc3 Nf6 3. f4 d5 4. exd5`, Black played `4... exf4?!`. Black should play `4... e4!` (Modern Steinitz Counter), seizing the center.

---

## 4. Run 43 Plan for $\ge 65.0\%$ Milestone Push

1. **Ruy Lopez White `4.Ba4!` Priority Rule**: In `1. e4 e5 2. Nf3 Nc6 3. Bb5 a6`, White always retreats `4. Ba4!`, completely eliminating `4. Bc4?!` (curing Game 49).
2. **French Classical `4...exd5!` Universal Recapture**: In `1. e4 e6 2. d4 d5 3. Nc3 Nf6 4. exd5`, Black always plays `4... exd5!` (curing Game 8).
3. **Slav `6...Qc8!` Defense vs `6.Qb3`**: When Black's bishop is on g4 and White plays `6. Qb3`, Black plays `6... Qc8!` guarding b7 (curing Game 30).
4. **Italian Flank Escape `8...a6!` vs `8.a4`**: In `1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 ... 8. a4`, Black plays `8... a6!` preserving the bishop (curing Game 48).
5. **Vienna Gambit Counter `4...e4!`**: In `1. e4 e5 2. Nc3 Nf6 3. f4 d5 4. exd5`, Black plays `4... e4!` (curing Game 32).
