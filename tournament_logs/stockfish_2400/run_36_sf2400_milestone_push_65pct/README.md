# Tournament Run 36: Milestone Push $\ge 65.0\%$ vs IM Stockfish 2400

## 1. Executive Summary & Match Parameters
- **Date**: September 11, 2026
- **Match Parameters**: 50 games, single-threaded, fixed 100 ms/move time control, 64 MB hash, alternating colors.
- **Opponent**: Stockfish 17 (UCI_LimitStrength: true, UCI_Elo: 2400, Single Thread, 64 MB Hash).
- **Match Score**: **11W – 14L – 25D (47.0%, 23.5 / 50 points)**.
- **Performance Elo**: **~2379.1 Absolute Elo** (-20.9 Elo vs IM Stockfish 2400).
- **Color Performance**:
  - **White**: 7W – 5L – 13D (54.0%, 13.5 / 25 pts, +2 net wins)
  - **Black**: 4W – 9L – 12D (40.0%, 10.0 / 25 pts)

---

## 2. Iteration Changes & Target Validations
Run 36 deployed 4 targeted opening refinements in `src/search/book.cpp` based on Run 35 losses:
1. **Queen's Gambit Declined Central Discipline `4. Nf3!`**:
   - *Target*: Game 39 (Run 35 blunder loss in 52 plies).
   - *Outcome*: **Converted to a 133-ply master WIN**! White maintained central tension, developed harmoniously, and ground down SF 2400 in a decisive rook endgame.
2. **Ruy Lopez Deferred Exchange `6... Bd6!`**:
   - *Target*: Game 22 (Run 35 loss in 51 plies).
   - *Outcome*: **Converted to a 150-ply fortress DRAW**! Black defended e5 securely and reached a fortress.
3. **Universal Open Sicilian `4. Nxd4!` Priority**:
   - *Target*: Game 33 (Run 35 Accelerated Dragon loss in 102 plies).
   - *Outcome*: **Converted to a 150-ply fortress DRAW**! No premature queen exposure.
4. **Semi-Slav Meran Setup `6... Nbd7`**:
   - *Target*: Game 40 (Run 35 loss in 63 plies).
   - *Outcome*: **Converted to a 150-ply fortress DRAW**! Solid pawn and piece structure.

**Conversion Rate**: **4 out of 4 targets converted (100% conversion)**!

---

## 3. Loss Diagnostics & Strategic Roadmap for Run 37
Across the 14 losses in Run 36, the root causes were diagnosed:
1. **Slav Defense Exchange Recapture `3... cxd5!` (Game 46)**:
   - Against `1. Nf3 d5 2. c4 c6 3. cxd5`, Black played `3... Nf6?!` instead of recapturing `3... cxd5!`, conceding a free central pawn and fighting down material for 123 plies.
2. **Queen's Pawn Black Central Defense `2... Nf6` (Game 12)**:
   - Against `1. d4 d5 2. Nf3`, Black played awkward `2... a6?! 3. g3 Nc6?! 4. c4 Be6?!`. Enforcing classical `2... Nf6!` and `3... c5!` / `3... c6!`.
3. **Ruy Lopez Morphy Anti-a4 Flank Defense `8... a5!` (Game 50)**:
   - Against `8. a4`, Black played premature `8... Na5?!` allowing White's bishop retreat `9. Ba2` and queenside trap. Enforce `8... a5!`.
4. **Vienna Game Central Counter `3... d5 4. fxe5 Nxe4 5. Qf3` (Game 4)**:
   - Enforce solid master counterplay in Vienna Gambit.

---

## 4. Benchmark Trigger Assessment
- **Milestone Threshold**: $\ge 65.0\%$ ($\ge 32.5 / 50$ pts).
- **Run 36 Result**: 47.0% (23.5 / 50 pts).
- **Trigger Decision**: Benchmark match postponed pending Run 37 milestone push.
