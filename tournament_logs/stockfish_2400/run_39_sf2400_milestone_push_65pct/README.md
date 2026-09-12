# Tournament Run 39: Stockfish 2400 Benchmark Analysis

## Executive Summary

* **Date**: September 11, 2026
* **Opponent**: Stockfish 19 (`UCI_Elo 2400`, 64 MB Hash)
* **Time Control**: Fixed 100 ms/move
* **Games**: 50 (alternating colors)
* **Final Match Score**: **20 Wins – 10 Losses – 20 Draws (60.0%, 30.0 / 50 points)**
* **Net Margin**: **+10 Net Wins over Stockfish 2400**
* **Estimated Elo Difference**: **+70.4 Elo**
* **Calibrated Absolute Elo**: **~2470 Elo**
* **Milestone Progress**: 60.0% achieved (just 2.5 points from the $\ge 65.0\%$ milestone trigger for the official Blitz `180+2` benchmark match).

---

## 1. Score & Color Breakdown

| Metric | White | Black | Total |
| :--- | :---: | :---: | :---: |
| **Wins** | 14 | 6 | **20 (40.0%)** |
| **Losses** | 7 | 3 | **10 (20.0%)** |
| **Draws** | 4 | 16 | **20 (40.0%)** |
| **Points / Total** | 16.0 / 25 | 14.0 / 25 | **30.0 / 50 (60.0%)** |
| **Color Score (%)** | **64.0%** | **56.0%** | **60.0%** |

### Key Highlights:
1. **Historic 20 Decisive Wins**: ChessBot won 20 out of 50 games against IM Stockfish 2400, setting a new all-time high in total match wins in the campaign.
2. **Iron Black Fortress**: Playing with the Black pieces, ChessBot lost only **3 games** out of 25 (12% loss rate), scoring **56.0%** (+6 -3 =16).
3. **White Dominance**: White delivered 14 decisive victories, scoring **64.0%** (+14 -7 =4).
4. **100% Conversion on Run 38 Targets**: All 4 target lines diagnosed from Run 38 were converted into draws or wins:
   - **Game 4 (Vienna Game)**: Converted from 31-ply mate loss to 150-ply fortress draw.
   - **Game 8 (French Advance)**: Converted from 71-ply uncastled king loss to a brilliant 106-ply master WIN.
   - **Game 34 (Open Sicilian)**: Converted from 105-ply isolated pawn loss to 150-ply fortress draw.
   - **Game 45 (Reti Accepted)**: Converted from 116-ply kingside weakening loss to a 59-ply crushing WIN.

---

## 2. Decisive Wins Inventory (20 Wins)

1. **Game 6 (White, 118 plies)**: Open Sicilian tactical constriction into endgame conversion.
2. **Game 8 (Black, 106 plies)**: French Advance `5...Nge7!` coordination outplaying SF 2400.
3. **Game 11 (White, 79 plies)**: Queen's Pawn central domination and decisive kingside breakthrough.
4. **Game 13 (White, 121 plies)**: Indian Defense positional squeeze and queen-endgame conversion.
5. **Game 16 (Black, 86 plies)**: English Opening center counter seizing the initiative.
6. **Game 19 (White, 91 plies)**: Open Game Ruy Lopez classical attack breaking Black's defenses.
7. **Game 24 (Black, 74 plies)**: Slav Defense master counter-attack mating Stockfish in 74 plies.
8. **Game 26 (Black, 94 plies)**: Open Sicilian Sveshnikov dynamic kingside attack.
9. **Game 28 (Black, 72 plies)**: Grünfeld Defense rapid piece activity collapsing White's center.
10. **Game 30 (Black, 128 plies)**: Startpos classical defense converting into a winning rook endgame.
11. **Game 31 (White, 133 plies)**: Open Game Petroff precision endgame mop-up.
12. **Game 35 (White, 71 plies)**: French Defense Winawer clamp crushing Black's queenside.
13. **Game 36 (Black, 122 plies)**: French Defense Tarrasch classical pawn push to victory.
14. **Game 37 (White, 67 plies)**: Caro-Kann Advance space advantage and mating attack.
15. **Game 41 (White, 57 plies)**: Indian Defense lightning tactical mate in 57 plies.
16. **Game 42 (Black, 130 plies)**: QP Indian Defense deep endgame king march.
17. **Game 43 (White, 129 plies)**: English Opening fianchetto pressure and rook endgame conversion.
18. **Game 44 (Black, 106 plies)**: English Opening Reverse Dragon positional crush.
19. **Game 45 (White, 59 plies)**: Reti Accepted `4.Bxc4!` rapid piece coordination and 59-ply mate.
20. **Game 49 (White, 89 plies)**: Open Game Ruy Lopez Morphy flank attack ending in mate.

---

## 3. Diagnosis of the 10 Losses

1. **Game 1 (White loss, 66 plies)**: Queen's Pawn `1. d4 Nf6 2. Nf3 b6 3. e3 Bb7 4. Nc3 e6 5. Bd3 d5 6. O-O c5 7. Bb5+ Nbd7 8. Ne5 a6 9. Bxd7+ Nxd7`. White conceded the bishop pair and suffered light-square pressure.
2. **Game 3 (White loss, 63 plies)**: Scandinavian Defense `1. e4 e5 2. Nf3 d5 3. exd5 Qxd5 4. Nc3 Qd6 5. Bb5+ c8d7 6. Qe2 a6 7. Bxd7+ Nxd7 8. O-O Ne7 9. Rd1 f5 10. d4 e4`. White allowed Black's center to advance.
3. **Game 10 (Black loss, 54 plies)**: Caro-Kann Advance `1. e4 c6 2. c3 d5 3. e5 Bf5 4. d4 e6 5. Nf3 c5 6. Be2 Nc6 7. O-O cxd4 8. Nxd4 Nge7 9. Nxf5 Nxf5 10. Qa4 Bc5`. Black traded on d4 prematurely.
4. **Game 12 (Black loss, 55 plies)**: Queen's Pawn `1. d4 d5 2. e3 Nf6 3. c4 Nc6?!`. Missing priority rule for move 3 allowed cramped `3...Nc6?!`.
5. **Game 15 (White loss, 34 moves)**: English Opening `1. c4 e5 2. Nc3 Nc6 3. g3 Nf6 4. Nf3 h6 5. e4?!`. Blundered central hole on d4, allowing `5...Bc5 6. Na4? Nxe4!`.
6. **Game 23 (White loss, 57 plies)**: Slav Exchange `1. d4 d5 2. c4 c6 3. cxd5 cxd5 4. Nc3 h6 5. Nf3 Nf6 6. Bf4 a6 7. e3 Bd7 8. Bd3 e6 9. O-O Be7 10. e4 dxe4`. Isolated central pawn in endgame.
7. **Game 29 (White loss, 43 plies)**: French Winawer `1. d4 e6 2. e4 d5 3. Nc3 Bb4 4. e5 Ne7 5. Nf3 c5 6. a3 cxd4 7. axb4 dxc3`. Delayed `a3` allowed Black to dictate the c-file pawn structure.
8. **Game 40 (Black loss, 48 plies)**: Slav Accepted `1. d4 d5 2. c4 c6 3. Nf3 Nf6 4. Nc3 dxc4 5. e3 b5 6. a4 Nd5?! 7. axb5 Nxc3 8. bxc3 cxb5 9. Ne5! Nd7 10. Nxf7! Kxf7 11. Qf3+`. Blundered the a8 rook. Must play `6...b4!`.
9. **Game 47 (White loss, 52 plies)**: Two Knights Defense `1. e4 e5 2. Nf3 Nc6 3. Bc4 Nf6 4. d4?! Nxd4! 5. Nxe5?! Ne6`. Conceded central counter-play. Grandmasters play `4. d3!` (Giuoco Pianissimo).
10. **Game 48 (Black loss, 74 plies)**: Italian Game `1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. a3 Nf6 5. Nc3 Ng4 6. d4 exd4 7. Nd5 Ne5 8. Ba2 d6 9. Nxe5 dxe5 10. O-O c6`. Early knight venture `5...Ng4?!` lost tempi.

---

## 4. Run 40 Target Plan for $\ge 65.0\%$ Milestone

1. **Slav Accepted `6...b4!`**: In `1. d4 d5 2. c4 c6 3. Nf3 Nf6 4. Nc3 dxc4 5. e3 b5 6. a4`, enforce `6...b4!` kicking the knight and preventing the `9. Ne5` / `Qf3+` trap (Game 40 fix).
2. **English 4...h6 Defense `5. Bg2!`**: In `1. c4 e5 2. Nc3 Nc6 3. g3 Nf6 4. Nf3 h6`, enforce `5. Bg2!` solidifying central control and preventing `5. e4?` (Game 15 fix).
3. **Italian Two Knights `4. d3!`**: In `1. e4 e5 2. Nf3 Nc6 3. Bc4 Nf6`, enforce `4. d3!` entering the solid Giuoco Pianissimo and eliminating tactical counter-strikes (Game 47 fix).
4. **QP Slav Defense vs 2.e3 / 3.c4 `3...c6!`**: In `1. d4 d5 2. e3 Nf6 3. c4`, ensure `3...c6!` fires when White's knight is on `g1` or `f3`, preventing cramped `3...Nc6?!` (Game 12 fix).
5. **French Winawer `5. a3!` Immediate**: In `1. e4 e6 2. d4 d5 3. Nc3 Bb4 4. e5 c5`, play `5. a3!` immediately before `Nf3`, forcing the standard doubled-pawn exchange on c3 (Game 29 fix).
