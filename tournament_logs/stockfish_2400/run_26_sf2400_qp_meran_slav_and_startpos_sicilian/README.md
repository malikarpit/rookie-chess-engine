# Tournament Run 26: Stockfish 2400 Calibration & Repertoire Diagnostics

**Date**: 2026-09-11  
**Engines**: ChessBot (Single-threaded, 64 MB TT, 100 ms/move) vs Stockfish 2400 (`UCI_Elo 2400`, 64 MB TT)  
**Time Control**: 100 ms/move fixed  
**Games**: 50  
**Score**: **8W – 16L – 26D (42.0%, 21.0 / 50 pts)**  
**Performance Elo**: **~2344 Elo (-56.1 Elo vs Stockfish 2400)**  

---

## 1. Executive Summary & Color Split

| Color | Record | Win % | Score % | Points |
| :--- | :---: | :---: | :---: | :---: |
| **White** | 4W – 6L – 15D | 16.0% | 46.0% | 11.5 / 25 |
| **Black** | 4W – 10L – 11D | 16.0% | 38.0% | 9.5 / 25 |
| **Total** | **8W – 16L – 26D** | **16.0%** | **42.0%** | **21.0 / 50** |

---

## 2. Key Triumphs & Repertoire Validations

1. **Queen's Gambit & Semi-Slav Validation**:
   - **Game 12**: Converted from an unsound 2...a6? loss in Run 25 into a magnificent 144-ply victory!
   - **Game 23**: Swept the Slav Defense in 101 plies!
   - **Game 11**: Won cleanly in 103 plies against the Queen's Pawn!
2. **Caro-Kann Repertoire Dominance**:
   - **Game 9**: Won in 109 plies.
   - **Game 10**: Won decisively in 82 plies.
   - **Games 37 & 38**: Drawn comfortably at 150 plies each (100% undefeated in Caro-Kann).
3. **French Defense Mastery**:
   - **Game 35**: Won in 123 plies.
   - **Game 36**: Drawn cleanly at 150 plies.
4. **Italian Game / Open Game**:
   - **Game 20**: Crushed Stockfish in 64 plies!
   - **Game 50**: Won in 84 plies.

---

## 3. Detailed Loss Root Cause Breakdown (16 Losses)

| Game | Color | Opening | Root Cause & Diagnostic Finding |
| :---: | :---: | :---: | :--- |
| **Game 6** | Black | Sicilian | Bishop on g4 retreated to h5; Stockfish pushed `g4!` trapping the bishop on h5 (Noah's Ark on kingside). |
| **Game 7** | White | French | White had castled king on g1. Black pushed `...h3`. White played `29. g2g3??`, fatally opening f3/g2 for `29...Qf3` with mate on g2. |
| **Game 16** | Black | English | Against `1. c4 e5 2. Nc3`, Black played the shocking move `2...h6??` due to lack of move-2 priority. |
| **Game 18** | Black | Reti / London | Black played `...Nc6?!` blocking the c-pawn instead of classical Slav `...c6`. |
| **Game 22** | Black | Ruy Lopez | After `6. Nc3`, Black played `6...Bc5?!` moving bishop twice instead of `6...b5 7. Bb3 d6`. |
| **Game 28** | Black | Grünfeld | Against `3. Nf3 d5 4. e3`, Black played `4...Nc6?!` blocking c-pawn instead of `4...Bg7` and `...c5`. |
| **Game 30** | Black | QP / 1. e3 | Black played `...Nc6?!` blocking c-pawn; got cramped and lost. |
| **Game 31** | White | Petroff | After `1. e4 e5 2. Nf3 Nf6 3. Nxe5 Qe7 4. d4 d6`, White at depth 5 played `5. Nc3??` hanging the knight to `5...dxe5`! |
| **Game 32** | Black | Petroff | Black after `3. Nxe5 d6 4. Nc4` played `4...Qe7?!` instead of recapturing `4...Nxe4`. |
| **Game 34** | Black | Sicilian | In Smith-Morra, Black played `9...Qxb2 10. O-O Qxa1??` greedy queen trap in corner. |
| **Game 40** | Black | QP / 2. e3 | Black played `3...Nc6?!` blocking c-pawn instead of `c5`. |
| **Game 41** | White | QGD | White pushed `c5` and exchanged `b6 cxb6`, giving Black open b-file pressure. |
| **Game 43** | White | English | White played passive `2. d3?!` instead of `2. Nc3!`. |
| **Game 45** | White | Reti Gambit | White played `26. Rh5??` hanging knight on g5 and trapping the rook. |
| **Game 46** | Black | Reti / 2. e3 | Black played `4...Nc6?!` blocking c-pawn instead of `c6`. |
| **Game 49** | White | Ruy Lopez | Line 74 book typo: White played `4. Bc4?` instead of `4. Ba4!`, losing in 62 plies. |

---

## 4. Corrective Action Plan for Run 27

1. **Ruy Lopez Book Typo**: Fix Line 74 in `book.cpp` (`b5c4` -> `b5a4`).
2. **Petroff Defense Master Lines & Knight Retreat**:
   - Add opening book line for `3...Qe7 4. d4 d6 5. Nf3`.
   - Add guaranteed rule: White knight on e5 attacked by d6 pawn always retreats to f3 (`e5f3`).
   - Black in Petroff: after `4. Nc4`/`4. Nf3`, always play `4...Nxe4`.
3. **English Opening Move-2 Priorities**:
   - White vs `1. c4 e5`: always play `2. Nc3`.
   - Black vs `1. c4 e5 2. Nc3`: always play `2...Nf6` (curing `2...h6??`).
4. **Wedge Harry-Pawn Mating Defense (`heuristic.cpp`)**:
   - Add heavy penalty for enemy wedge pawn on `h3`/`f3` facing castled king on `g1`/`h1` (or `h6`/`f6` vs `g8`/`h8`), completely forbidding suicidal `g3` pushes that open light squares.
5. **Trapped Kingside Bishop Evaluation (`heuristic.cpp`)**:
   - Add detection for Black Bishop trapped on h5 by White g4/f5 pawn structure, and White Bishop trapped on h4 by Black g5/f4 pawn structure.
6. **Slav Structure vs Queen's Pawn / Reti**:
   - Black against `1. d4 d5` or `1. Nf3 d5` adopts `...c6`, preventing cramped `...Nc6?!` lines.
7. **Flank Corner Poisoned Pawn / Queen Trap**:
   - Expand trapped queen penalty so Queen grabbing `a1`/`b1` with rooks/minors on the board is evaluated as severely negative (-350 cp).
