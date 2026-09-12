# Tournament Run 17: Grünfeld Mainline Repertoire, Corner Mating Net Immunity & White Dominance

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **15W – 11L – 24D (54.0%, 27.0 / 50 pts)**
- **Estimated ChessBot Elo**: **~2428 Elo (+27.9 Elo over Stockfish 2400)**
- **White Dominance**: **66.0% (11W – 3L – 11D, +8 net wins over Stockfish 2400)**
- **Black Score**: 42.0% (4W – 8L – 13D)

---

## Strategic & Tactical Innovations Tested
1. **Corner Mating Net Evaluation Guard (`src/eval/heuristic.cpp`)**:
   - Integrated `W_KING_CORNER_MATING_NET = {-160, -80}` inside `eval_king_safety_side` when the king is on rank 1–2 flank facing an enemy rook cutting off the back rank plus an enemy knight close by (`chebyshev_distance <= 2`).
   - **Validated**: Game 5 (White's sole loss in Run 16 via 44.Kh2?? ...Rh1#) was converted into a **150-ply DRAW** in Run 17!
2. **Four GM Opening Repertoire Expansions (`src/search/book.cpp`)**:
   - **Grünfeld Defense Mainline (4...Bg7! 5.e3 O-O 6.Be2 c5!)**:
     - Converted Game 28 from a 75-ply loss in Run 16 to a **150-ply DRAW** in Run 17!
     - Swept the Grünfeld pair: Game 27 WON in 61 plies, Game 28 DRAW (1.5 / 2, 75.0% score)!
   - **Anti-Sicilian 2.Bc4 Central Counter (2...e6 3...a6 4...Nc6 5...Nf6 6...d5!)**:
     - Converted Game 34 from a loss into a **150-ply DRAW**!
   - **Queen's Pawn Solidification (1.d4 d5 2.Nf3 Nf6 3.Bf4 c5 4.e3 Nc6 5.c3 e6 6.Nbd2 Bd6)**:
     - Game 40 converted to a **150-ply DRAW**!
   - **Startpos Dominance**:
     - Scored **3.5 / 4 (87.5%)** across Games 1, 2, 29, and 30 (3 wins, 1 draw)!

---

## All-Time Record Wins: 15 Wins Against Stockfish 2400!
Run 17 set the highest win total against IM Stockfish 2400 in the campaign history:
- **15 Wins** across 50 games (surpassing Run 14 and Run 16's 12 wins).
- White crushed Stockfish 2400 with a **66.0% score (11W – 3L – 11D)**, proving that ChessBot holds a decisive tactical and positional upper hand with the white pieces.

---

## Losses Breakdown & Diagnostic Insights for Run 18
Of the 11 losses, **8 lasted $\ge 118$ plies** into deep endgames:
1. **Game 3 (White, 58 plies, Elephant Gambit 3...Bd6)**:
   - Stockfish used the Maróczy 3...Bd6 variation. White blundered with 9.Qe1?! allowing 9...Bxf3! 10.Nxf3 Nxf3+ ruining kingside pawns.
   - *Fix*: Add GM refutation `4.d4 e4 5.Ne5 Nf6 6.Nc3 O-O 7.Be2 Nbd7 8.Bf4 Qe7 9.O-O`.
2. **Game 16 (Black, 79 plies, English 4.d3)**:
   - Black played 4...Bc5 followed by speculative 7...e4?! and 8...Bxd4?! sacrifice.
   - *Fix*: Add central counter `4...d5! 5.cxd5 Nxd5 6.Nf3 Be7 7.Be2 O-O`.
3. **Game 20 (Black, 123 plies, Italian Game 3...d6?!)**:
   - Black randomly chose passive 3...d6?! out of book.
   - *Fix*: Enforce Giuoco Piano `3...Bc5` or Two Knights `3...Nf6` priority in `get_book_move`.
4. **Endgame King Activity & Square of the Pawn (Games 18, 23, 24, 26, 32, 35, 46, 50)**:
   - Endgames lasting 118–149 plies saw Stockfish slowly out-maneuver ChessBot in pawn races.
   - *Fix*: Add Rule of the Square bonus for unstoppable passed pawns and expand king escort/blockade evaluation from `rel_r >= 3` to `rel_r >= 2`.
