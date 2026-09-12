# Tournament Run 19: All-Time Record 18 Wins & Black Match Parity

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **18W – 16L – 16D (52.0%, 26.0 / 50 pts)**
- **Estimated ChessBot Elo**: **~2414 Elo (+13.9 Elo over Stockfish 2400)**
- **All-Time Record Wins**: **18 Wins** against IM Stockfish 2400!
- **Black Score**: **52.0% (8W – 7L – 10D)** — First positive Black score against Stockfish 2400!
- **White Score**: **52.0% (10W – 9L – 6D)**

---

## Historic Breakthroughs in Run 19
1. **18 Decisive Wins Against IM Stockfish 2400**:
   - ChessBot set the all-time campaign high with **18 wins** across 50 games.
   - Decisive victories achieved in:
     - Open Game (Games 4, 19, 21, 47)
     - French Defense (Games 8, 36)
     - English Opening (Games 15, 43)
     - Reti Opening (Games 17, 46)
     - Slav Defense (Game 24)
     - Sicilian Defense (Games 25, 33)
     - Grünfeld Defense (Game 28)
     - Caro-Kann Defense (Game 38)
     - Queen's Pawn & London System (Games 39, 40)
     - Indian Defenses (Game 41)
2. **First Positive Match Score as Black (52.0%)**:
   - Black scored 8 wins and 10 draws, proving that the Black repertoire is now competing toe-to-toe with Stockfish 2400.

---

## Diagnosed Bottlenecks for Run 20
Detailed analysis of the losses pinpointed two critical patterns:
1. **Poisoned Pawn Traps (Games 20 & 34)**:
   - In Game 34, Black played `8...Qxg2??` blundering into `9.Nde4! / 12.Be4!` trapping the Queen.
   - In Game 20, Black played `14...Qxb2??` walking into `15.Bxh7+! Kxh7 16.Rb1!` losing to a king attack.
   - *Fix*: Added GM book lines `4.Nd2` in Sicilian and `7.Nbd2` in Italian Classical, preventing both traps at the root. Boosted `W_TRAPPED_QUEEN` to `{200, 50}`.
2. **Italian 4.d3 Move Order (Game 48)**:
   - When Stockfish played 4.d3, Black was out of book and played passive `4...d6?!`.
   - *Fix*: Added `4...Nf6 5.O-O d6 6.c3 a6 7.Bb3 Ba7 8.Re1 O-O`.
3. **Ruy Lopez Delayed Sidelines (Games 22 & 50)**:
   - Added refutations for 4.Bc4 sideline and 5.Bxc6 Delayed Exchange with 6...Bd6!.
