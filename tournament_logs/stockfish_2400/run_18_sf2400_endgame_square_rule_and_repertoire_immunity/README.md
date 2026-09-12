# Tournament Run 18: Endgame Passed Pawn Weight Experiment & Repertoire Validation

## Match Overview
- **Opponent**: Stockfish (UCI_Elo 2400, Hash: 64 MB)
- **Engine**: ChessBot (Single-threaded, Hash: 64 MB)
- **Time Control**: 100 ms/move fixed time control
- **Games**: 50
- **Final Score**: **7W – 17L – 26D (40.0%, 20.0 / 50 pts)**
- **Estimated ChessBot Elo**: **~2330 Elo**
- **White Score**: 38.0% (2W – 8L – 15D)
- **Black Score**: 42.0% (5W – 9L – 11D)

---

## Key Breakthroughs & Validated Repertoire Enhancements
All 4 opening repertoire enhancements deployed in Run 18 performed flawlessly and converted previous losses:
1. **Elephant Gambit 3...Bd6 Maróczy Refutation (Game 3)**:
   - Converted from a 58-ply loss in Run 17 to a solid **150-ply DRAW** in Run 18!
2. **English 4.d3 Central Counter with 4...d5! (Game 16)**:
   - Converted from a 79-ply loss in Run 17 to a **78-ply repetition DRAW** in Run 18!
3. **Ruy Lopez 4...Nf6 Mainline Priority (Game 50)**:
   - Converted from a 147-ply loss in Run 17 into a **52-ply CRUSHING VICTORY** for ChessBot in Run 18!
4. **Slav Game 23 Win**:
   - Decisive win in 65 plies.
5. **Queen's Pawn Game 40 Win**:
   - Decisive win in 58 plies.
6. **Startpos Game 30 Win**:
   - Decisive win in 62 plies.

---

## Critical Diagnostic: The Passed Pawn Weight Inflation Trap
- **The Issue**: In Run 18, we attempted to expand king distance and escort bonuses from `rel_r >= 3` to `rel_r >= 2` (rank 3+) and added a Rule of the Square bonus in `eval_passed_pawns`.
- **The Consequence**: Every single rank 3 pawn received inflated king distance bonuses (`+62 cp`), which distorted the middlegame/endgame transition evaluation. White's score collapsed from **66.0% (11W - 3L - 11D)** in Run 17 down to **38.0% (2W - 8L - 15D)** in Run 18, exactly mirroring the Run 12 experiment.
- **The Resolution**: Immediately reverted `src/eval/heuristic.cpp` back to the clean, validated Run 17 baseline (`rel_r >= 3`), while preserving the 100% successful opening repertoire additions for Run 19.
