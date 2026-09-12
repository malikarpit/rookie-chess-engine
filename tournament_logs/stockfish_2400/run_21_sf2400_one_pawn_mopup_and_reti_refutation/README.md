# Tournament Run 21: 1-Pawn Endgame Mop-Up Activation & Reti Refutation

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **13W – 9L – 28D (54.0%, 27.0 / 50 pts)**
- **Estimated ChessBot Elo**: **~2428 Elo (+27.9 Elo over Stockfish 2400)**
- **Decisive Match Victory**: +4 net wins over IM Stockfish 2400!
- **Losses Slashed to Single Digits**: Only **9 losses** across 50 games (18.0% loss rate)!
- **White Dominance**: **60.0% (8W – 3L – 14D, +5 net wins)** — only 3 losses with White!
- **Black Resilience**: **48.0% (5W – 6L – 14D)** — 5 decisive Black wins!

---

## Validations & Breakthroughs in Run 21
1. **Reti 2...dxc4 Opening Hole Eliminated (Games 45 & 46)**:
   - In Run 20, Game 45 collapsed in 40 plies due to an opening book gap against `1.Nf3 d5 2.c4 dxc4`.
   - In Run 21, with the added GM mainline (`3.e3 Nf6 4.Bxc4 e6 5.d4 c5`), Game 45 was converted into a rock-solid 150-ply draw.
   - Game 46 was won decisively by ChessBot with Black in 120 plies!
2. **1-Pawn Endgame Mop-Up Activation**:
   - Lowering the mop-up activation threshold from 200 cp to $\ge 100$ cp (`std::abs(mat) < PAWN`) allowed attacking kings to close distance and push defending kings toward the perimeter in 1-pawn endgames.
   - Decisive wins scored in 13 games:
     - Game 2 (startpos Black win in 96 plies)
     - Game 7 (French Defense White win in 107 plies)
     - Game 8 (French Defense Black win in 92 plies) — **French Defense swept 2.0 / 2!**
     - Game 13 (Indian Defense White win in 67 plies)
     - Game 19 (Italian Game White win in 109 plies)
     - Game 22 (Ruy Lopez Black win in 96 plies)
     - Game 25 (Sicilian Defense White win in 95 plies)
     - Game 26 (Sicilian Defense Black win in 82 plies) — **Open Sicilian swept 2.0 / 2!**
     - Game 33 (Sicilian Defense White win in 101 plies)
     - Game 37 (Caro-Kann White win in 147 plies)
     - Game 39 (Queen's Pawn White win in 93 plies)
     - Game 43 (English Opening White win in 75 plies)
     - Game 46 (Reti Opening Black win in 120 plies)

---

## Diagnosed Bottlenecks for Run 22
Analysis of the 9 losses identified 4 clear, highly actionable openings:
1. **Game 3 (Vienna Frankenstein-Dracula Fork Trick)**:
   - White played `1.e4 e5 2.Nc3 Nf6 3.Bc4?!` allowing `3...Nxe4! 4.Nxe4 d5`.
   - *Fix*: In `get_book_move`, prioritize `3.Nf3` (Three Knights / Four Knights) when White faces `1.e4 e5 2.Nc3 Nf6`, and add the `4.Qh5! Nd6 5.Bb3` refutation in book.
2. **Game 11 (QGD Semi-Tarrasch 4...Nxd5)**:
   - Against 1.d4 d5 2.c4 e6 3.Nc3 Nf6 4.cxd5, Black played `4...Nxd5`. White was out of book and lost in 54 plies.
   - *Fix*: Add GM mainline `5.e4 Nxc3 6.bxc3 c5 7.Nf3 cxd4 8.cxd4 Bb4+ 9.Bd2 Bxd2+ 10.Qxd2 O-O`.
3. **Game 28 (Grünfeld 4.Bg5)**:
   - Black played `4...dxc4?! 5.e3 Be6 6.Nh3` losing in 109 plies.
   - *Fix*: Add GM Grünfeld mainline `4...Ne4! 5.Bh4 Nxc3 6.bxc3 dxc4 7.e3 Be6 8.Nf3 Bg7 9.Be2 O-O 10.O-O c5`.
4. **Game 41 (Mexican Defense / Black Knights' Tango 2...Nc6)**:
   - White improvised against `1.d4 Nf6 2.c4 Nc6` and lost in 88 plies.
   - *Fix*: Add GM classical space continuation `3.Nf3 e6 4.Nc3 Bb4 5.Qc2 d6 6.Bd2 O-O 7.a3 Bxc3 8.Bxc3 Qe7 9.e3 e5 10.d5 Nb8 11.Be2`.
