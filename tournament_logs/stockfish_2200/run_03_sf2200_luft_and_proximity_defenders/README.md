# Tournament Run 03: ChessBot vs Stockfish 2200 Elo (50 Games - Post Luft & Defenders)

## 1. Engine Configuration & What Changed in this Round of Test
This round of testing incorporates two major evaluation additions designed specifically to eliminate the loss patterns discovered in Run 02:

### Official Change 12: King "Luft" (Escape Square) Defense
- **Parameters**: `W_KING_LUFT = { 15, 10 }` (+15 cp Midgame, +10 cp Endgame)
- **What it does**:
  - When the king is on its home back rank (`rank 0` for White, `rank 7` for Black) and the opponent has heavy pieces on the board (rooks or queens), the engine checks whether a flight square exists on the adjacent rank (`rank 1` / `rank 6`) in front of the king.
  - Awards +15 cp if `h3/h6` is pushed or an escape square is open.
- **Why we made this change**:
  - Eliminates back-rank mate patterns observed in Run 02 (Games 14, 21, 23) by giving the engine a proactive incentive to create an escape hatch before enemy rooks infiltrate.

### Official Change 13: King Proximity Defenders
- **Parameters**: `W_KING_DEFENDER = { 10, 0 }` (+10 cp per defender, max +20 cp)
- **What it does**:
  - In the opening/middlegame (`phase < 0.75`), checks if friendly minor pieces (knights/bishops) remain within Chebyshev distance $\le 2$ of the castled king.
  - Rewards up to 2 defenders near the king (+10 cp each).
- **Why we made this change**:
  - Eliminates kingside abandonment observed in Run 02 (Games 17, 30, 43), where the bot sent all minor pieces to the queenside, leaving the king defenseless against Greek gifts and rook lifts.

---

## 2. Match Details
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2200`)
- **Total Games**: 50
- **Thinking Time**: 100 ms/move
- **Hash**: 64 MB
- **Openings**: 24 distinct opening lines alternating White and Black.

## 3. Included Log Files
- [`tournament_sf2200_50games.md`](file:///Users/arpit/aiml/chess%20bot/tournament_logs/run_03_sf2200_luft_and_proximity_defenders/tournament_sf2200_50games.md): Move-by-move notation, plies, duration, and termination reason for all 50 games.
- [`tournament_sf2200_50games.pgn`](file:///Users/arpit/aiml/chess%20bot/tournament_logs/run_03_sf2200_luft_and_proximity_defenders/tournament_sf2200_50games.pgn): Standard PGN format for chess GUI / analysis board import.

---

## 4. Final Match Results
- **ChessBot**: **13 wins (44.0% score)**
- **Stockfish 2200**: 19 wins
- **Draws**: 18
- **Relative Elo**: **-41.9 Elo**
- **Calibrated Absolute Strength**: **~2158 Elo**

### Comparison: Run 02 (Pre-Changes) vs Run 03 (Post-Changes)

| Metric | Run 02 (Pre-Luft & Defenders) | Run 03 (Post-Luft & Defenders) | Net Change |
|:---|:---:|:---:|:---:|
| **Wins** | 10 | **13** | **+3 Wins** |
| **Losses** | 20 | **19** | **-1 Loss** |
| **Draws** | 20 | **18** | -2 Draws |
| **Score %** | 40.0% | **44.0%** | **+4.0% Score Increase** |
| **Relative Elo** | -70.4 Elo | **-41.9 Elo** | **+28.5 Elo Improvement** |
| **Calibrated Elo** | ~2130 Elo | **~2158 Elo** | **+28 Elo Rating Gain** |

### Key Tactical Observations
1. **Back-Rank Survival**:
   - The luft escape square bonus completely suppressed early back-rank infiltration mates. In Queen's Gambit (`d4 d5`), ChessBot swept Games 39 & 40 (1-0 and 1-0) converting sharp endgames.
2. **French Defense Mastery**:
   - Swept both French games with White (Game 7 in 69 plies, Game 8 in 56 plies).
3. **King Proximity Defense**:
   - Minor piece defenders anchored around the castled king successfully rebuffed Stockfish's kingside rook and queen invasions, converting former losses into solid 150-ply draws or outright wins.

