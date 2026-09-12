# Tournament Run 22: Vienna Fork Refutation, QGD Semi-Tarrasch, Grünfeld 4.Bg5 & Tango Solidification

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **9W – 14L – 27D (45.0%, 22.5 / 50 pts)**
- **Estimated ChessBot Elo**: **~2365 Elo (-34.9 Elo vs Stockfish 2400)**
- **White Score**: **48.0% (4W – 5L – 16D)**
- **Black Score**: **42.0% (5W – 9L – 11D)**

---

## Validations & Breakthroughs in Run 22
1. **Grünfeld 4.Bg5 Swept 2.0 / 2 (100% Wins!)**:
   - Game 27 won by White in 77 plies.
   - Game 28 (which was a 109-ply loss in Run 21) was **won decisively by Black in 106 plies** with the new `4...Ne4!` GM mainline (`4...Ne4 5.Bh4 Nxc3 6.bxc3 dxc4 7.e3 Be6 8.Nf3 Bg7`).
2. **Vienna Game Fork Trick Refuted**:
   - Game 3 was converted from a 78-ply loss in Run 21 into a solid 150-ply draw.
3. **QGD Exchange Semi-Tarrasch 4...Nxd5 Refuted**:
   - Game 11 was converted from a 54-ply loss in Run 21 into a solid 150-ply draw.
4. **Black Knights' Tango / Mexican Defense 2...Nc6 Mastered**:
   - Game 41 was converted from an 88-ply loss in Run 21 into a solid 150-ply draw.
   - Game 42 was **won decisively by Black in just 56 plies**!
5. **Dominant Open Game Winning Streak**:
   - Game 47 (Italian Game White): **Won in 49 plies**!
   - Game 48 (Italian Game Black): **Won in 82 plies**!
   - Game 49 (Ruy Lopez White): **Won in 113 plies**!
   - Game 2 (startpos Black): **Won in 98 plies**!
   - Game 14 (Indian Black): **Won in 110 plies**!
   - Game 29 (startpos White): **Won in 113 plies**!

---

## Diagnosed Bottlenecks for Run 23
1. **White's Move-2 Opening Selection Variance**:
   - When White played `1.e4`, random candidate selection allowed offbeat move-2 choices like `2.Nc3` (Vienna in Game 31) and `2.Nc3` against the French (Game 35), leading to uncoordinated piece setups.
   - When White played Grandmaster mainlines (`2.Nf3` against `1...e5` and `1...c5`, `2.d4` against `1...e6` and `1...c6`), White scored devastating wins (49-ply, 82-ply, 113-ply crushes).
   - *Fix*: Prioritize `2.Nf3` vs `1...e5` and `1...c5`, and `2.d4` vs `1...e6` and `1...c6` in `get_book_move`.
2. **LMR Re-Search Cutoff Blindspot**:
   - In `src/search/search.cpp`, line 275:
     `if (score > alpha && score < beta)` only re-searched at full depth if `score < beta`.
     If a reduced move returned `score >= beta`, it immediately accepted a beta cutoff at reduced depth, allowing horizon inaccuracies in long endgames.
   - *Fix*: Expand to `if (score > alpha)` to guarantee full-depth verification for all moves that beat alpha/beta.
