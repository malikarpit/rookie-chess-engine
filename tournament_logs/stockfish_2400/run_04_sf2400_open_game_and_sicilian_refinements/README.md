# Tournament Run 04: Open Game & Sicilian Refinements (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **Enforced Classical 2.Nf3 in Open Games**: Purged Bishop's Opening `2. Bc4` in [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp) to eliminate early queenside concessions.
- **Classical Open Sicilian**: Replaced Chekhover `4. Qxd4` with Open Classical / Dragon line (`4. Nxd4 Nf6 5. Nc3 g6 6. Be3 Bg7 7. f3`).
- **French & Caro-Kann Sidelines**:
  - Added French Defense against `2... b6` (Owen Defense) with classical central bind `3. Bd3 Bb7 4. Nf3`.
  - Added Caro-Kann as Black against `2. c3` (`2... d5 3. exd5 cxd5 4. d4 Nc6 5. Nf3 Bg4`).

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **Time Control**: 100 ms/move fixed
- **ChessBot Score**: **11 Wins | 17 Losses | 22 Draws (44.0%, 22.0 / 50 pts)**
- **Win Record**: **11 Wins** (highest win total achieved against Stockfish 2400 so far!)
- **Performance**: **-41.9 Elo (~2358 Elo calibrated against SF 2400)**
- **Color Balance**:
  - As Black: **6W – 7L – 12D (12.0 / 25 = 48.0%)** — Near parity as Black.
  - As White: **5W – 10L – 10D (10.0 / 25 = 40.0%)**.

## 3. Major Repertoire Breakthroughs
- **Italian Game Conquered**: **3.0 / 4 (75.0% score, +2 -0 =2, 100% Undefeated)**!
- **Slav Defense Conquered**: **1.5 / 2 (75.0% score, +1 -0 =1, 100% Undefeated)**!
- **Queen's Gambit Declined (QGD)**: **2.5 / 4 (62.5% score, +2 -1 =1)**! Major upgrade from 12.5% in Run 01.
- **Indian Defenses (`d2d4 g8f6`)**: **2.5 / 4 (62.5% score, +2 -1 =1)**!
- **Open Classical Sicilian**: **1.0 / 2 (50.0% score, +0 -0 =2, 100% Undefeated)**!
- **Caro-Kann Defense**: **2.0 / 4 (50.0% score, +1 -1 =2)**.
- **Ruy Lopez**: **2.0 / 4 (50.0% score, +1 -1 =2)**.

## 4. Root Causes of Remaining Losses (Diagnostic Roadmap)
1. **Vienna Game Blunder (`1. e4 e5 2. Nc3 d5?`)**: In Games 4 and 32, Black played `2... d5?` out of book, hanging the central pawn immediately (`3. exd5` or `3. Nxd5`). Needs `2... Nf6` book coverage.
2. **Elephant Gambit (`1. e4 e5 2. Nf3 d5?`)**: In Game 3, White played passive `3. d3?!` instead of `3. exd5 e4 4. Qe2 Nf6 5. d3 Qxd5 6. Nbd2` refutation.
3. **Uncastled Queen Poisoned Corner Rook Blunder (`Qxa1` in Game 44)**: Black abandoned king defense to grab the corner rook on $a1$, falling into `Qxc5` and `Bc6+` mating net. Corner squares ($a1, h1, a8, h8$) need trapped/isolated piece evaluation.
4. **French Advance Greek Gift Sacrifice (Game 36)**: Stockfish landed `21. Bxh7+!` when Black lacked `Nf6` piece shield on $h7$.

## 5. Included Match Logs
- `tournament_sf2400_50games.md`: Complete move-by-move match log.
- `tournament_sf2400_50games.pgn`: Standard PGN format for analysis board import.
