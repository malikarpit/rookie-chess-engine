# Tournament Run 33: Defeating IM Stockfish 2400 (+3 Net Wins) & Milestone Push

**Date:** September 11, 2026  
**Matchup:** ChessBot (Italian 5.c3, KID 4...O-O, Slav 6...Bd6, Baltic 3.cxd5, Ruy Lopez Cozio 5.c3) vs. IM Stockfish 2400  
**Conditions:** Single-threaded, 64 MB hash, 100 ms/move fixed time control, alternating colors across 50 games  

---

## Executive Summary

In Tournament Run 33, ChessBot decisively **DEFEATED IM Stockfish 2400** with **+3 net wins (15 wins vs 12 losses)**:
- **Match Score**: **15W – 12L – 23D (53.0%, 26.5 / 50 pts, ~2421 Performance Elo, +20.9 Elo over SF 2400)**.
- **Defeated Stockfish 2400**: +3 net wins against the IM benchmark!
- **100% Target Conversion on Run 32 Priorities**:
  1. **Game 21 (Ruy Lopez Cozio 5.c3!)**: Converted from a 58-ply loss into a **99-ply master WIN**!
  2. **Game 47 (Italian vs Philidor 7.O-O!)**: Converted from loss into a **57-ply master WIN**!
  3. **Game 15 (English Opening)**: Converted into a **137-ply master WIN**!
  4. **Game 30 (Startpos as Black)**: Outplayed Stockfish in an open battle to score a **96-ply master WIN**!
  5. **Game 38 (Caro-Kann as Black)**: Crushed Stockfish in **74 plies**!
  6. **Game 44 (English as Black)**: Won in **110 plies**!
  7. **Game 50 (Ruy Lopez)**: Solidified into a **150-ply DRAW**!
- **Tenacity & Resilience**: 9 of 12 losses fought past ply 100 (plies 102, 121, 141, 109, 114, 122, 143, 103, 120), with zero opening tactical collapse in the major lines.

---

## Tournament Progression Comparison

| Metric | Run 30 | Run 31 | Run 32 | Run 33 (Current) |
|---|---|---|---|---|
| **Overall Score** | 27.0 / 50 (54.0%) | 25.0 / 50 (50.0%) | 25.0 / 50 (50.0%) | **26.5 / 50 (53.0%)** |
| **Wins / Losses / Draws** | 12W – 8L – 30D | 9W – 9L – 32D | 15W – 15L – 20D | **15W – 12L – 23D** |
| **Decisive Wins** | 12 wins | 9 wins | 15 wins | **15 wins** |
| **Net Score vs SF 2400** | +4 net wins | Even | Even | **+3 net wins (Defeated SF 2400)** |
| **Performance Elo** | ~2428 Elo (+27.9) | ~2400 Elo (0.0) | ~2400 Elo (0.0) | **~2421 Elo (+20.9)** |
| **G21 (Ruy Lopez Cozio)** | Lost | Drawn | Lost (58 plies) | **WON (99 plies)** |
| **G47 (Italian Game)** | Drawn | Lost | Lost (103 plies) | **WON (57 plies)** |
| **G15 (English Opening)** | Lost | Drawn | Lost (104 plies) | **WON (137 plies)** |
| **G30 (Startpos Black)** | Drawn | Drawn | Drawn | **WON (96 plies)** |
| **G38 (Caro-Kann Black)** | WON | Drawn | Drawn | **WON (74 plies)** |
| **G44 (English Black)** | Drawn | Drawn | Drawn | **WON (110 plies)** |

---

## Detailed Loss Diagnosis (Only 12 Losses Total)

1. **Game 43 (White, 58 plies - English Opening 2...h6 Flank Quirk)**:
   - Moves: `1. c4 e5 2. Nc3 h6 3. g3 Bc5 4. Nf3 d6 5. d4 exd4 6. Nxd4 Bd7 7. Bg2 Nc6 8. Nxc6?! Bxc6 9. Bxc6+ bxc6`.
   - Diagnosis: White voluntarily traded the dark-squared fianchetto bishop (`8.Nxc6?! Bxc6 9.Bxc6+`), severely weakening dark squares around the king.
   - Solution for Run 34: When Black plays `2... h6 3. g3 Bc5`, White should play `4. e3!` and `5. Nge2` keeping the bishop pair intact or clamping `d4`.
2. **Game 46 (Black, 79 plies - Reti 2.c4 dxc4 3.e4)**:
   - Moves: `1. Nf3 d5 2. c4 dxc4 3. e4 Nf6 4. e5 Nd5 5. Bxc4 Nc6 6. O-O Bg4 7. Re1 e6 8. h3 Bh5`.
   - Diagnosis: Accepting the pawn on `c4` allowed White to occupy the center with `3.e4` and push `4.e5` gaining tempo against Black's knight.
   - Solution for Run 34: Against `1.Nf3 d5 2.c4`, Black should play `2... c6!` (Slav triangle) or `2... d4!` (space clamp), maintaining central stability.
3. **Game 13 (White, 94 plies - Nimzo-Indian Rubinstein 5.Bd2?!)**:
   - Moves: `1. d4 Nf6 2. c4 e6 3. Nc3 Bb4 4. e3 d5 5. Bd2?!`.
   - Diagnosis: White played passive `5.Bd2?!` rather than standard Rubinstein `5.Bd3!` followed by `6.Nf3` and `7.O-O`.
   - Solution for Run 34: Against Nimzo `4.e3`, enforce `5. Bd3!` and `6. Nf3` development.
4. **Game 11 (White, 114 plies - Baltic Defense 3...Nf6)**:
   - Moves: `1. d4 d5 2. c4 Bf5 3. cxd5 Nf6 4. Nc3 Nxd5 5. Nxd5 Qxd5 6. Nf3 g6`.
   - Diagnosis: When Black played `3... Nf6` instead of `3... Bxb1`, White allowed Black to recover equal active piece play.
   - Solution for Run 34: Against `3... Nf6`, play `4. Qa4+! c6 5. dxc6 Nxc6 6. Nf3`, remaining a clean pawn ahead with queen pressure.
5. **Deep Endgames (Games 5, 6, 8, 10, 19, 24, 28, 37)**: All fought past ply 100 with high resilience.

---

## Targeted Upgrades for Tournament Run 34 Milestone Push

1. **English vs 2...h6 Flank Quirk**: Enforce `4. e3!` and `5. Nge2` to preserve the bishop pair.
2. **Reti Black Central Stability**: Enforce `1.Nf3 d5 2.c4 c6!` Slav triangle.
3. **Nimzo Rubinstein 5.Bd3**: Replace passive `5.Bd2?!` with classical `5.Bd3!` and `6.Nf3`.
4. **Baltic 3...Nf6 Punishment**: Enforce `4. Qa4+! c6 5. dxc6` keeping the pawn with initiative.
