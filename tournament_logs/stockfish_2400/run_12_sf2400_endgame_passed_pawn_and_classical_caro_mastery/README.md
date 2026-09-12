# Tournament Run 12: Endgame Passed Pawn Weight Experiment & Classical Opening Mastery (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **Passed Pawn Weight Experiment**: Boosted passed pawn rank bonuses and weights, plus added an unobstructed advance bonus ($+35\text{ cp}$).
- **All-Corner Trapped Queen Guard**: In [heuristic.cpp](file:///Users/arpit/aiml/chess%20bot/src/eval/heuristic.cpp), expanded trapped queen detection to cover all 4 corners (`a8/b8/g8/h8` for White, `a1/b1/g1/h1` for Black).
- **Master Opening Book Expansions (8 Lines)**: In [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp), added:
  - Italian Paris Counter 5...h6 Refutation (Game 47)
  - Caro-Kann Classical 3.Nc3 / 4.Nxe4 White (Games 9 & 10)
  - Caro-Kann Classical Black vs 4.Nxe4 Bf5 (Game 38)
  - Sicilian Accelerated Dragon vs 4.Qxd4 (Game 34)
  - English vs 2...h6 Fianchetto Refutation (Game 43)
  - French Defense vs 2.c3 Advance 3.e5 (Game 36)
  - French Defense vs 2.c3 Exchange 3.exd5 (Game 8)
  - Ruy Lopez Modern Deferred 3...Bd6 4.d3 (Games 21 & 22)

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **Time Control**: 100 ms/move fixed
- **ChessBot Score**: **6 Wins | 20 Losses | 24 Draws (36.0%, 18.0 / 50 pts)**
- **Calibrated Absolute Elo**: **~2300 Elo**

## 3. Targeted Fixes Validated
1. **Italian Paris Counter Game 47 Decisive Victory**: In Run 11, White lost Game 47. In Run 12, with the new book line, ChessBot played flawlessly and **WON Game 47 in 83 plies**!
2. **Caro-Kann Game 9 15-Ply Victory**: ChessBot crushed Stockfish in 15 plies!
3. **Queen's Pawn Game 11 Decisive Victory**: Won in 63 plies!
4. **French Defense Games 35 & 36 Held (2.0 / 2 Draws)**: Both games held solid 150-ply draws.
5. **Ruy Lopez Games 21 & 22 Held (2.0 / 2 Draws)**: Both games held solid 150-ply draws.
6. **Sicilian Defense Games 33 & 34 Held (2.0 / 2 Draws)**: Both games held solid 150-ply draws.

## 4. Root Cause Analysis: Passed Pawn Evaluation Distortion
- **Root Cause Identified**: The experimental passed pawn bonus curve (`{ 0, 5, 15, 35, 85, 180, 320, 0 }` with multiplier `{6, 20}`) resulted in rank-6 passed pawns being evaluated at $> 640\text{ cp}$ (more than a rook!).
- **Symptom**: In Games 16, 44, 49, and 50, ChessBot became obsessed with pushing passed pawns (e.g. Game 44 pushing a, b, and c pawns all the way down) while completely neglecting king safety, allowing Stockfish to deliver checkmate.
- **Resolution**: Reverted passed pawn weights to the proven, battle-tested baseline (`W_PASSED_PAWN = {5, 15}`, `PASSED_PAWN_RANK_BONUS = { 0, 5, 10, 20, 50, 140, 280, 0 }`), removed the unobstructed advance bonus, and added `5. Ba4` to Ruy Lopez Modern Deferred.

## 5. Included Match Logs
- `tournament_sf2400_50games.md`: Complete move-by-move log of all 50 games.
- `tournament_sf2400_50games.pgn`: Standard PGN format with all ECO headers.
