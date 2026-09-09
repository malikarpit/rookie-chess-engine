# Tournament Run 02: ChessBot vs Stockfish 2200 Elo (50 Games)

## 1. Engine Configuration & Changes Active in this Run
- **Baseline Features**: Official Changes 1 through 9.
- **Official Change 10 (Active)**: Pawn-anchored knight outposts.
- **Official Change 11 (Active)**: Early Queen and uncastled king penalties.
- **Status Before**: Pre-Luft and Pre-King Defender evaluation.

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2200`)
- **Total Games**: 50
- **ChessBot Score**: **10 Wins | 20 Losses | 20 Draws (40.0%)**
- **Performance**: **-70.4 Elo (~2130 Elo calibrated)**
- **Opening Success**: Undefeated in French Defense (1 win, 3 draws, 0 losses = 62.5%), won 2 Sicilian games.

## 3. Vulnerabilities Discovered That Motivated the Next Changes
1. **Back-Rank Mating Nets (e.g. Games 14, 21, 23)**:
   - In rook endgames, pawns remained flat on `f2/g2/h2` or `f7/g7/h7`. When Stockfish invaded the back rank, ChessBot had no escape flight squares ("Luft") and suffered forced checkmates.
2. **Kingside Abandonment (e.g. Games 17, 30, 43)**:
   - In several sharp middlegames, ChessBot moved all minor pieces (knights and bishops) to the distant queenside (`a5, b4, c4`) to hunt pawns, leaving the castled king with 0 defenders. Stockfish capitalized with rapid rook lifts and sacrifices.

## 4. Included Log Files
- `tournament_sf2200_50games.md`: Complete move-by-move notation, plies, time, and termination reasons for all 50 games.
- `tournament_sf2200_50games.pgn`: Standard PGN format for chess GUI / analysis board import.
