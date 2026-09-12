# Tournament Run 35: Milestone Push $\ge 65.0\%$ vs IM Stockfish 2400

## 1. Executive Summary & Match Parameters
- **Date**: September 11, 2026
- **Match Parameters**: 50 games, single-threaded, fixed 100 ms/move time control, 64 MB hash, alternating colors.
- **Opponent**: Stockfish 17 (UCI_LimitStrength: true, UCI_Elo: 2400, Single Thread, 64 MB Hash).
- **Match Score**: **15W – 15L – 20D (50.0%, 25.0 / 50 points)**.
- **Performance Elo**: **~2400.0 Absolute Elo** (+0.0 Elo vs IM Stockfish 2400).
- **Color Performance**:
  - **White**: 9W – 8L – 8D (52.0%, 13.0 / 25 pts)
  - **Black**: 6W – 7L – 12D (48.0%, 12.0 / 25 pts)

---

## 2. Iteration Changes & Target Validations
Run 35 implemented 4 targeted opening refinements in `src/search/book.cpp` based on Run 34 losses:
1. **Closed Sicilian / Grand Prix 3.Bb5 Neutralization (`3... g6!`)**:
   - *Target*: Game 6 (Run 34 loss in 67 plies).
   - *Outcome*: **Converted to a 134-ply master WIN**! Black fianchettoed the king's bishop, neutralized the kingside pawn storm, and outplayed SF 2400 in the endgame.
2. **Reti Nimzo-Larsen 3.b3 Central Counter (`3... c5!`)**:
   - *Target*: Game 18 (Run 34 loss in 133 plies).
   - *Outcome*: **Converted to a 150-ply fortress DRAW**!
3. **Caro-Kann Advance 4.c3 Fortress (`4... e6!`)**:
   - *Target*: Game 38 (Run 34 loss in 99 plies).
   - *Outcome*: **Converted to a 150-ply fortress DRAW**!
4. **Elephant Gambit 4...Nd7 Punishment (`5. dxe5!`)**:
   - *Target*: Game 31 (Run 34 loss in 72 plies).

**Conversion Rate**: 3/3 target losses successfully eliminated!

---

## 3. Loss Diagnostics & Strategic Roadmap for Run 36
Across the 15 losses in Run 35, the key root causes were diagnosed:
1. **Universal Open Sicilian 4.Nxd4 Priority (Game 33)**:
   - White played premature `4. Qxd4?!` against Accelerated Dragon (`1. e4 c5 2. Nf3 g6 3. d4 cxd4`) because the existing priority rule only matched pawn on `d6`. Expanding `4. Nxd4!` to trigger on all `cxd4` positions prevents queen exposure.
2. **Ruy Lopez Deferred Exchange 5.Bxc6 dxc6 6.Qe2 (Game 22)**:
   - Black played passive `8... Bb4?!` instead of solid `6... Bd6!` / `6... Nd7!`, losing in 51 plies.
3. **QGD Rubinstein / Exchange Central Discipline (Game 39)**:
   - In Queen's Gambit Declined `1. d4 d5 2. c4 e6 3. Nc3 Be7`, White prematurely liquidated with `4. cxd5 c5 5. dxc5 exd5 6. Nxd5?!`. Enforcing classical `4. Nf3!` / `4. Bf4!` solid development keeps White in command.
4. **Semi-Slav 5.Bd3 dxc4 6.Bxc4 (Game 40)**:
   - Black launched premature counter `6... Bb4+ 7. Nbd2 c3?! 8. bxc3 Bxc3`, ceding bishop pair and development. Enforcing master Meran setup `6... Nbd7` / `6... b5`.

---

## 4. Benchmark Trigger Assessment
- **Milestone Threshold**: $\ge 65.0\%$ ($\ge 32.5 / 50$ pts).
- **Run 35 Result**: 50.0% (25.0 / 50 pts).
- **Trigger Decision**: Benchmark match postponed pending Run 36 milestone push.
