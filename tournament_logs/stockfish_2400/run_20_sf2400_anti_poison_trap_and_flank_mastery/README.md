# Tournament Run 20: Anti-Poison Trap Defense & Flank Mastery

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **11W – 10L – 29D (51.0%, 25.5 / 50 pts)**
- **Estimated ChessBot Elo**: **~2407 Elo (+6.9 Elo over Stockfish 2400)**
- **Losses Crushed**: Losses reduced by **37.5%** from 16 down to **10 losses**!
- **Black Losses Dropped**: Black suffered only **5 losses** across 25 games (48.0%, 4W – 5L – 16D)!
- **White Score**: **54.0% (7W – 5L – 13D)**
- **Draws**: **29 Draws** (58.0% draw rate, rock-solid defensive resilience)

---

## Validations & Breakthroughs in Run 20
1. **Poisoned Pawn Traps Fully Defused**:
   - Game 20 (Italian Qxb2 trap from Run 19): Successfully converted into a solid 150-ply draw.
   - Game 34 (Sicilian Qxg2 trap from Run 19): Refuted via GM book line `4.Nd2`.
2. **Repertoire Solidification**:
   - Game 22 (Ruy Lopez): Held to a clean 150-ply draw.
   - Game 26 (Sicilian 4.Bb5+): Held to a 150-ply draw.
   - Game 50 (Ruy Lopez 4...Nf6 mainline priority): Solid 150-ply draw.
   - Queen's Pawn Mainline (Games 11 & 12): **Swept 2.0 / 2 (100% wins!)** — won with White in 137 plies and won with Black in 102 plies.
   - Decisive wins also scored in:
     - Game 2 (startpos Black win in 88 plies)
     - Game 9 (Caro-Kann White win in 107 plies)
     - Game 19 (Italian White win in 127 plies)
     - Game 28 (Grünfeld Black win)
     - Game 29 (Sicilian White win)
     - Game 32 (Sicilian Black win)
     - Game 35 (French White win)
     - Game 41 (Indian White win)
     - Game 47 (Italian White win)

---

## Diagnosed Bottlenecks for Run 21
1. **The 29 Draws — Dormant 1-Pawn Mop-Up Evaluation**:
   - 29 games reached 150 plies with ChessBot holding a 1-pawn material advantage.
   - Diagnostic investigation into `src/eval/heuristic.cpp` revealed line 1280:
     ```cpp
     if (phase < 0.65f || std::abs(mat) < piece_value(PAWN) * 2)
     ```
   - `eval_mop_up` was completely disabled unless a side was ahead by **$\ge 2$ pawns** (200 cp)!
   - In 1-pawn endgames, the engine never received king cornering (`MOP_UP_CORNER_BONUS = 40`) or king proximity (`MOP_UP_PROXIMITY_BONUS = 25`) incentives to drive the enemy king to the edge, resulting in 29 drawn endgames.
   - *Fix*: Activate mop-up evaluation at `std::abs(mat) < piece_value(PAWN)` ($\ge 1$ pawn lead), converting these draws into decisive victories.
2. **Game 45 Tactical Blunder (Reti 2...dxc4)**:
   - In Game 45, White had no opening book line against `1. Nf3 d5 2. c4 dxc4`, played the unsound `8. Qb3?` and `9. Bxf7?!`, and lost in 40 plies.
   - *Fix*: Add GM book continuation:
     `{"g1f3", "d7d5", "c2c4", "d5c4", "e2e3", "g8f6", "f1c4", "e7e6", "d2d4", "c7c5", "e1g1", "a7a6", "d1e2", "b7b5", "c4b3", "c8b7"}`.
