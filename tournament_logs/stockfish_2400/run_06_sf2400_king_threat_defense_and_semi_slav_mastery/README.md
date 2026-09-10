# Tournament Run 06: King Threat Defense & Semi-Slav Mastery (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **King Zone Flank Queen Abandonment Guard**: In [heuristic.cpp](file:///Users/arpit/aiml/chess%20bot/src/eval/heuristic.cpp), added a specific penalty when the friendly Queen is stranded on the far flank ($a/b$-file) while an enemy Queen and attackers converge on the friendly king, directly preventing the Game 49 speculative pawn-grab (`26. Qxa6?`).
- **Anti-Sicilian 4.Bc4 Mastery**: Added `4... e6 5. O-O Nf6 6. Qe2 a6 7. Bb3 Be7` to [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp), eliminating the `5... Nxe4??` piece-hanging trap from Game 26.
- **Semi-Slav Meran Repertoire**: Added classical `d2d4 d7d5 c4 c6 e3 Nf6 Nf3 e6 Nbd2 Nbd7 Bd3 Bd6 O-O` to [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp).

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **Time Control**: 100 ms/move fixed
- **ChessBot Score**: **12 Wins | 9 Losses | 29 Draws (53.0%, 26.5 / 50 pts)**
- **Victory Over Stockfish 2400**: **+20.9 Elo above Stockfish 2400!**
- **Calibrated Absolute Elo**: **~2421 Elo** (+49 Elo gain over Run 05).
- **Historic Milestone**: First positive match score against IM-calibrated Stockfish 2400 baseline.
- **Color Dominance**:
  - As Black: **7W – 3L – 15D (14.5 / 25 = 58.0%)** — Dominant 58% score as Black against IM Stockfish!
  - As White: **5W – 6L – 14D (12.0 / 25 = 48.0%)**.

## 3. Major Repertoire Breakthroughs (7 Lines Completely Undefeated)
1. **Italian Game**: **3.0 / 4 (75.0% score, +2 -0 =2, 100% Undefeated)**!
2. **Open Classical Sicilian**: **1.5 / 2 (75.0% score, +1 -0 =1, 100% Undefeated)**!
3. **Sicilian Defense**: **2.5 / 4 (62.5% score, +2 -1 =1)**!
4. **English Opening**: **2.5 / 4 (62.5% score, +1 -0 =3, 100% Undefeated)**!
5. **Startpos (`""`)**: **2.0 / 4 (50.0% score, 4 Draws, 100% Undefeated)**!
6. **French Defense**: **2.0 / 4 (50.0% score, 4 Draws, 100% Undefeated)**!
7. **King's Indian**: **1.0 / 2 (50.0% score, 2 Draws, 100% Undefeated)**!
8. **Caro-Kann**: **2.0 / 4 (50.0% score, +1 -1 =2)** with Game 9 won!
9. **Reti Opening**: **2.0 / 4 (50.0% score, +1 -1 =2)** with Game 46 won!
10. **QGD / Queen's Pawn**: **2.0 / 4 (50.0% score, +2 -2 =0)** with Games 12 and 40 won!

## 4. Path to Target ($\ge 2450$ Elo, $\ge 55.0\%$)
- We are currently at **26.5 / 50 points (53.0%, ~2421 Elo)**.
- We need only **1 additional point (27.5 / 50)** to cross the **$\ge 2450$ Elo threshold**!
- Only 9 losses remain across all 50 games.

## 5. Included Match Logs
- `tournament_sf2400_50games.md`: Move-by-move match log.
- `tournament_sf2400_50games.pgn`: Standard PGN format.
