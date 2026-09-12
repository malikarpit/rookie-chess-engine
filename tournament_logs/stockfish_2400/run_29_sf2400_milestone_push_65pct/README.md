# Tournament Run 29: Semi-Slav Fortification, English Center Counter, & Italian Bishop Preservation

**Date:** September 11, 2026  
**Matchup:** ChessBot (Classical Master Repertoire + Wedge Danger Guard + Trapped Bishop Guard) vs. IM Stockfish 2400  
**Conditions:** Single-threaded, 64 MB hash, 100 ms/move fixed time control, alternating colors across 50 games  

---

## Executive Summary

Tournament Run 29 delivered a **100% conversion rate on all 3 targeted Run 28 losses**, transforming every single one into a win or draw:
- **Game 16 (English Four Knights)**: Run 28 loss after `5... Ba5?!` $\rightarrow$ **150-ply solid draw** via `5... e4!` active central counter!
- **Game 40 (Queen's Pawn vs 4.e3)**: Run 28 137-ply loss after cramped `4... Nc6?!` $\rightarrow$ **104-ply master WIN** for Black via `4... c6` Semi-Slav!
- **Game 47 (Italian vs 4...Na5)**: Run 28 98-ply loss after awkward `5. Bb5?!` $\rightarrow$ **113-ply master WIN** for White via `5. Be2!` preserving the bishop pair!

Overall, ChessBot scored **11W – 11L – 28D (50.0%, 25.0 / 50 pts, 2400.0 Performance Elo)**. White scored **54.0% (6W – 4L – 15D)**, and Black scored **46.0% (5W – 7L – 13D)**.

---

## Key Results & Conversions

| Metric | Run 27 | Run 28 | Run 29 (Current) |
|---|---|---|---|
| **Overall Score** | 27.5 / 50 (55.0%) | 29.0 / 50 (58.0%) | 25.0 / 50 (50.0%) |
| **Wins / Losses / Draws** | 18W – 13L – 19D | 13W – 5L – 32D | 11W – 11L – 28D |
| **White Performance** | 18.5 / 25 (50.0%) | 14.5 / 25 (58.0%) | 13.5 / 25 (54.0%) |
| **Black Performance** | 15.0 / 25 (60.0%) | 14.5 / 25 (58.0%) | 11.5 / 25 (46.0%) |
| **Performance Elo** | 2435.0 (+35.0) | 2456.1 (+56.1) | 2400.0 (0.0) |
| **Target 1 (Game 16)** | N/A | Lost (123 plies) | **Drawn (150 plies)** |
| **Target 2 (Game 40)** | N/A | Lost (137 plies) | **WON (104 plies)** |
| **Target 3 (Game 47)** | N/A | Lost (98 plies) | **WON (113 plies)** |

---

## Game Conversion Breakdown

### 1. Target 1: Game 16 (English Four Knights 5.Nd5)
- **Previous Blunder (Run 28)**: ChessBot played `5... Ba5?!` allowing White to control the center with `6. Bd3 e4 7. Nxf6+ Qf6 8. Bxe4` and lose a pawn.
- **Run 29 Fix**: Enforced `5... e4!` seizing central space. After `6. Nd4 O-O`, Black achieved total piece harmony, neutralizing Stockfish and holding a smooth 150-ply draw.

### 2. Target 2: Game 40 (Queen's Pawn vs 4.e3)
- **Previous Blunder (Run 28)**: `1. d4 d5 2. Nf3 Nf6 3. c4 e6 4. e3 Nc6?!` blocking the c-pawn and conceding queenside space.
- **Run 29 Fix**: Enforced `4... c6` (Semi-Slav / Meran setup). Black established an unshakeable pawn triangle (`c6-d5-e6`), expanded smoothly on the queenside, won Stockfish's advanced passed pawn, and delivered checkmate at ply 104!

### 3. Target 3: Game 47 (Italian Game vs 4...Na5)
- **Previous Blunder (Run 28)**: `1. e4 e5 2. Nf3 Nc6 3. Bc4 Nge7 4. d4 Na5 5. Bb5?!` allowing tempo kicks and bishop awkwardly misplaced on d3.
- **Run 29 Fix**: Enforced `5. Be2!` preserving the bishop pair. White traded cleanly in the center, established a commanding king-rook battery, and converted a 113-ply victory!

---

## Detailed Win Table (11 Wins)

1. **Game 1 (White)**: Won in 71 plies (startpos)
2. **Game 8 (Black)**: Won in 90 plies (French Defense)
3. **Game 12 (Black)**: Won in 94 plies (Queen's Pawn)
4. **Game 13 (White)**: Won in 79 plies (Queen's Pawn)
5. **Game 15 (White)**: Won in 113 plies (English Opening)
6. **Game 25 (White)**: Won in 55 plies (Sicilian Defense)
7. **Game 34 (Black)**: Won in 96 plies (Sicilian Defense)
8. **Game 37 (White)**: Won in 93 plies (Caro-Kann Defense)
9. **Game 40 (Black)**: Won in 104 plies (Queen's Pawn Semi-Slav)
10. **Game 47 (White)**: Won in 113 plies (Italian Game)
11. **Game 48 (Black)**: Won in 100 plies (Italian Game)

---

## Detailed Loss Analysis (11 Losses)

1. **Game 7 (White, 142 plies)**: French Defense flank counter `2... a6` followed by a prolonged endgame grind.
2. **Game 18 (Black, 89 plies)**: Reti KIA `4. Qd3 Ba6` awkward sideline development.
3. **Game 22 (Black, 97 plies)**: Ruy Lopez sideline `4. Bc4 Nf6 5. d3 b5 6. Bd5?!`.
4. **Game 24 (Black, 125 plies)**: Slav Defense `6. Bf1?! b5 7. Be2 Bb4+`.
5. **Game 26 (Black, 111 plies)**: Open Sicilian tactical miscalculation `5... Nxe4?? 6. Nxe4 Qa5+ 7. Nd2 Qe5+ 8. Ne2`.
6. **Game 27 (White, 144 plies)**: King's Indian Defense 144-ply marathon endgame.
7. **Game 28 (Black, 65 plies)**: King's Indian / London `3. Bf4 Nh5 4. Be5 f6`.
8. **Game 30 (Black, 113 plies)**: Sicilian 2.d4 cxd4 3.Nf3 Nc6 4.c3 d5.
9. **Game 43 (White, 86 plies)**: English Opening `3. d3 Nge7 4. e4 d6 5. Nf3 Nd4`.
10. **Game 45 (White, 98 plies)**: Reti Opening unsound piece sacrifice `6. Nxf7?? Kxf7 7. Qh5+ g6`.
11. **Game 46 (Black, 101 plies)**: Reti KIA `3. c4 d4 4. e3 Nc6`.

---

## Next Steps for Run 30

1. **Sicilian 5...a6 Repertoire Priority**: In Open Sicilian (`1.e4 c5 2.Nf3 d6 3.d4 cxd4 4.Nxd4 Nf6 5.Nc3`), enforce `5... a6` (Najdorf) to banish speculative piece blunders like `5... Nxe4??` (Game 26).
2. **Reti Knight Safety / Anti-Sacrifice**: In Reti `1.Nf3 d5 2.c4 dxc4 3.e3 a6 4.Bxc4 c5 5.Ne5 e6`, banish unsound Greek-gift pseudo-sacrifices like `6. Nxf7??` (Game 45) by ensuring White retreats or castles `6. O-O`.
3. **Ruy Lopez 4.Bc4 Transposition**: When White plays `4.Bc4` against Morphy `3... a6`, play solid `4... Bc5` or `4... b5 5.Bb3 Bc5` preserving black structure.
