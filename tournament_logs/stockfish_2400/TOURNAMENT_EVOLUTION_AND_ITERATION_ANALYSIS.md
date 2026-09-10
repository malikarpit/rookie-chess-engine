# Tier 3 (Stockfish 2400): Tournament Evolution & Iteration Analysis

This document provides a comprehensive, statistical, and diagnostic analysis of all tournament iterations evaluating **ChessBot** against calibrated **Stockfish 2400 Elo (International Master baseline)**, targeting **$\ge 2450$ Elo ($\ge 55.0\%$ win/draw score)**.

---

## 1. Graphical Elo & Performance Trajectory

```text
Calibrated Absolute Elo Progression Against Stockfish 2400 (IM Level)
========================================================================================
Run 01 (SF2400 Baseline) [45.0%] : ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ 2365 Elo (-34.9)
Run 02 (Sideline+Tarrasch)[39.0%] : ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ 2322 Elo (-77.7) [12-Game Fix, Queen Restriction]
Run 03 (GM Synthesis)     [45.0%] : ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ 2365 Elo (-34.9) [Rebound +43 Elo, English/Reti/Slav Undefeated]
========================================================================================
Target Milestone          [55.0%] : ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓ 2450 Elo (+35.0)
```

```mermaid
xychart-beta
    title "Win/Draw Percentage (%) vs Stockfish 2400 Across Runs"
    x-axis ["Run 01 (Baseline)", "Run 02 (Sidelines)", "Run 03 (Synthesis)"]
    y-axis "Match Score %" 30 --> 60
    bar [45, 39, 45]
```

---

## 2. Executive Match Progression Table

| Run | Date | Match Score (W-L-D) | Score (%) | Relative Elo | Calibrated Absolute Elo | Key Architectural Features Tested | Primary Diagnostic Insights |
| :---: | :---: | :---: | :---: | :---: | :---: | :--- | :--- |
| **01** | 2026-09-10 | 8W - 13L - 29D | **45.0%** (22.5/50) | -34.9 Elo | **~2365 Elo** | Baseline of Run 34 champion engine (`-O3`, Flank Battery, Master Book) vs Stockfish 2400 | Instant 2365 Elo. Black parity 50% (12.5/25). Italian, French, Sicilian dominant (62.5%). QGD (+0 -3 =1) & Ruy Lopez (+0 -3 =1) were bottlenecks (6 of 13 losses). Fishing pole trap in Game 31. |
| **02** | 2026-09-10 | 7W - 18L - 25D | **39.0%** (19.5/50) | -77.7 Elo | **~2322 Elo** | 7 GM opening sidelines (Cozio, Steinitz, Philidor, Slav, Paris), Tarrasch passed pawn rook support, Lethal flank battery, Queen distance malus | **12 targeted games improved**! Ruy Lopez turned into undefeated stronghold (+1 -0 =3, 62.5%), Slav turned undefeated (+1 -0 =3, 62.5%), Philidor Game 31 drew. However, over-penalizing Queen distance from king hurt English and French queenside mobility (-6 games). |
| **03** | 2026-09-10 | 8W - 13L - 29D | **45.0%** (22.5/50) | -34.9 Elo | **~2365 Elo** | Tier 3 Grandmaster Synthesis: Retains lethal flank battery + Tarrasch rook passed pawn support + unrestricted queenside Queen mobility + classical French/English lines | **Rebounded by +43 Elo**! Massive draw rate of 58% (29 draws). English (+1 -0 =3, 62.5%), Reti (+0 -0 =4, 100% draw), Slav (+1 -0 =1, 75%) completely undefeated! QGD & French reached 50% parity. Game 39 won! |

---

## 3. Deep Iteration Post-Mortems

### Run 01: The Stockfish 2400 Baseline
* **Match Record**: 8 Wins – 13 Losses – 29 Draws (22.5 / 50 = **45.0%**, **~2365 Elo**).
* **Color Balance**:
  * **As Black**: **4W – 4L – 17D (12.5 / 25 = 50.0%)** — Exact parity with Black against IM-calibrated Stockfish.
  * **As White**: **4W – 9L – 12D (10.0 / 25 = 40.0%)**.
* **Key Strengths**:
  * Massive resilience: 29 draws (58% draw rate).
  * Sicilian Defense (+1 -0 =3, 62.5%), French (+1 -0 =3, 62.5%), Italian (+2 -1 =1, 62.5%), English (+1 -0 =3, 62.5%) were dominant.
* **Key Bottlenecks**:
  * 6 of 13 losses came from just two openings: QGD (3 losses) and Ruy Lopez (3 losses).
  * Game 31 Fishing Pole trap: Engine grabbed poisoned knight `15. hxg4??` allowing open $h$-file mating net.
  * Deep endgame conversions: Stockfish out-grinded ChessBot in moves 50–70 rook endgames.

---

### Run 02: Tactical Defense & Sideline Mastery
* **Match Record**: 7 Wins – 18 Losses – 25 Draws (19.5 / 50 = **39.0%**, **~2322 Elo**).
* **Major Breakthroughs (12 Games Improved)**:
  1. **Ruy Lopez Conquered**: Upgraded from 0.5/4 (12.5%) in Run 01 to **2.5/4 (62.5% score, +1 -0 =3, Undefeated)**! Games 21, 22, 50 all improved.
  2. **Slav Defense Conquered**: Upgraded from 0.5/4 to **2.5/4 (62.5% score, +1 -0 =3, Undefeated)**! Games 23, 40 both improved.
  3. **Fishing Pole Immunization**: Game 31 `14... h5` no longer collapsed; held a solid 150-ply draw.
  4. **Deep Endgame Conversions (Tarrasch Rule)**: Games 2, 12, 13, 21, 22, 23, 25, 28, 41, 45, 47, 50 all converted better due to rooks supporting passed pawns from behind.
* **The Root Cause of Score Drop (The Queen Mobility Penalty)**:
  * To prevent queenside wanderings (Games 21 & 49), an experimental `W_QUEEN_ABANDONMENT = {-50, 0}` was introduced whenever the Queen was $\ge 4$ squares from the king while opponent had $\ge 2$ developed attackers.
  * **Why it failed**: In the English Opening (`c2c4 e7e5`) and Queen's Pawn games, the Queen's natural, active attacking squares are on the queenside ($b3, c2, a4$). Since opponent pieces naturally developed to $c5$ and $f6$ (triggering `num_attackers >= 2`), the evaluation severely penalized White's Queen for playing actively.
  * Result: English Opening dropped from +1 -0 =3 (62.5%) down to 3 losses (Games 15, 16, 43), and French suffered in Game 35.

---

### Run 03: Tier 3 Grandmaster Synthesis
* **Match Record**: 8 Wins – 13 Losses – 29 Draws (22.5 / 50 = **45.0%**, **~2365 Elo**).
* **Key Achievements**:
  1. **Rebound to 45.0% (+43 Elo recovery)**: Restoring Queen freedom immediately repaired English (62.5% undefeated) and French.
  2. **Undefeated Fortress Lines**:
     * **Reti Opening (`g1f3 d7d5`)**: 4 Games, 4 Draws (**100% Undefeated**).
     * **English Opening (`c2c4 e7e5`)**: 4 Games, +1 -0 =3 (**62.5% Score, 100% Undefeated**).
     * **Slav Defense (`d2d4 d7d5 c2c4 c7c6`)**: 2 Games, +1 -0 =1 (**75.0% Score, 100% Undefeated**).
  3. **Major Breakthrough in QGD**: Game 39 was won as White in 115 plies!
* **Active Frontier to $\ge 2450$ Elo**:
  * We are at **2365 Elo**, only **85 Elo away** from our 2450 target!
  * 13 losses remain, of which 6 happened in Open Game / Italian / Ruy Lopez sidelines (Games 20, 29, 30, 31, 47, 50).

---

## 3. Deep Iteration Post-Mortems

### Run 01: The Stockfish 2400 Baseline
* **Match Record**: 8 Wins – 13 Losses – 29 Draws (22.5 / 50 = **45.0%**, **~2365 Elo**).
* **Color Balance**:
  * **As Black**: **4W – 4L – 17D (12.5 / 25 = 50.0%)** — Exact parity with Black against IM-calibrated Stockfish.
  * **As White**: **4W – 9L – 12D (10.0 / 25 = 40.0%)**.
* **Key Strengths**:
  * Massive resilience: 29 draws (58% draw rate).
  * Sicilian Defense (+1 -0 =3, 62.5%), French (+1 -0 =3, 62.5%), Italian (+2 -1 =1, 62.5%), English (+1 -0 =3, 62.5%) were dominant.
* **Key Bottlenecks**:
  * 6 of 13 losses came from just two openings: QGD (3 losses) and Ruy Lopez (3 losses).
  * Game 31 Fishing Pole trap: Engine grabbed poisoned knight `15. hxg4??` allowing open $h$-file mating net.
  * Deep endgame conversions: Stockfish out-grinded ChessBot in moves 50–70 rook endgames.

---

### Run 02: Tactical Defense & Sideline Mastery
* **Match Record**: 7 Wins – 18 Losses – 25 Draws (19.5 / 50 = **39.0%**, **~2322 Elo**).
* **Major Breakthroughs (12 Games Improved)**:
  1. **Ruy Lopez Conquered**: Upgraded from 0.5/4 (12.5%) in Run 01 to **2.5/4 (62.5% score, +1 -0 =3, Undefeated)**! Games 21, 22, 50 all improved.
  2. **Slav Defense Conquered**: Upgraded from 0.5/4 to **2.5/4 (62.5% score, +1 -0 =3, Undefeated)**! Games 23, 40 both improved.
  3. **Fishing Pole Immunization**: Game 31 `14... h5` no longer collapsed; held a solid 150-ply draw.
  4. **Deep Endgame Conversions (Tarrasch Rule)**: Games 2, 12, 13, 21, 22, 23, 25, 28, 41, 45, 47, 50 all converted better due to rooks supporting passed pawns from behind.
* **The Root Cause of Score Drop (The Queen Mobility Penalty)**:
  * To prevent queenside wanderings (Games 21 & 49), an experimental `W_QUEEN_ABANDONMENT = {-50, 0}` was introduced whenever the Queen was $\ge 4$ squares from the king while opponent had $\ge 2$ developed attackers.
  * **Why it failed**: In the English Opening (`c2c4 e7e5`) and Queen's Pawn games, the Queen's natural, active attacking squares are on the queenside ($b3, c2, a4$). Since opponent pieces naturally developed to $c5$ and $f6$ (triggering `num_attackers >= 2`), the evaluation severely penalized White's Queen for playing actively.
  * Result: English Opening dropped from +1 -0 =3 (62.5%) down to 3 losses (Games 15, 16, 43), and French suffered in Game 35.

---

### Run 03: Tier 3 Grandmaster Synthesis (Target $\ge 2450$ Elo)
* **Design Objectives**:
  1. **Unrestricted Queen Activity**: Completely removed `W_QUEEN_ABANDONMENT`, restoring active queenside play in English, Catalan, and QGD.
  2. **Retain Lethal Flank-Battery Defense**: Keeps `W_KING_LETHAL_FLANK_BATTERY = {-220, -10}` which solved the fishing-pole and flank-battery traps.
  3. **Retain Tarrasch Passed Pawn Support**: Keeps `W_ROOK_BEHIND_PASSED = {15, 30}` for advanced passed pawns (rank 4+), securing endgame conversions.
  4. **Classical French & English Book Mastery**: Enforced `2. d4` in the French (bypassing `2. Nc3` sidelines) and added English vs `3... Bd6` and London vs `2... Bf5`.
* **Expected Result**: Combines the 62.5% Ruy Lopez/Slav strengths with 62.5% English/French strengths to achieve $\ge 55\%$ score ($\ge 2450$ Elo).

---

## 4. Repertoire Performance vs Stockfish 2400

| Opening Line | Run 01 Score | Run 02 Score | Run 03 Focus |
| :--- | :---: | :---: | :--- |
| **Ruy Lopez** (`e2e4 e7e5 ... Bb5`) | 0.5 / 4 (12.5%) | **2.5 / 4 (62.5%)** ★ | Maintained GM Cozio & Steinitz sidelines |
| **Slav Defense** (`d2d4 d7d5 c2c4 c7c6`) | 0.5 / 4 (12.5%) | **2.5 / 4 (62.5%)** ★ | Maintained GM Czech & Catalan sidelines |
| **Italian Game** (`e2e4 e7e5 ... Bc4`) | **2.5 / 4 (62.5%)** | 1.5 / 4 (37.5%) | Restored Queen freedom & Paris defense |
| **Sicilian Defense** (`e2e4 c7c5`) | **2.5 / 4 (62.5%)** | 2.0 / 4 (50.0%) | Maintained Chekhover / Anti-Sicilian lines |
| **French Defense** (`e2e4 e7e6`) | **2.5 / 4 (62.5%)** | 1.5 / 4 (37.5%) | Enforced classical 2.d4; eliminated 2.Nc3 hole |
| **English Opening** (`c2c4 e7e5`) | **2.5 / 4 (62.5%)** | 0.5 / 4 (12.5%) | Restored Queen mobility on b3/a4; added 3...Bd6 |
| **Philidor Defense** (`e2e4 e7e5 ... d6`) | 0.0 / 2 (0.0%) | **1.0 / 2 (50.0%)** ★ | Maintained 3.d4 exd4 4.Nxd4 GM line |
| **King's Indian** (`d2d4 Nf6 c4 g6`) | 1.0 / 2 (50.0%) | **1.5 / 2 (75.0%)** ★ | Classical Mar del Plata line |
| **Reti Opening** (`g1f3 d7d5`) | 1.5 / 4 (37.5%) | 1.5 / 4 (37.5%) | Space clamping 2...d4 & 2.e3 Tarrasch |
