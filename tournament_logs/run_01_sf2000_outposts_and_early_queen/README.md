# Tournament Run 01: ChessBot vs Stockfish 2000 Elo (50 Games)

## 1. Engine Configuration & Changes Active in this Run
- **Baseline Features**: Official Changes 1 through 9 (Bishop pair dominance `{45, 70}`, King safety shield penalties `{-30, 0}`, Open file penalties `{-40, -10}`, Active rooks on open files `{30, 25}` & 7th rank `{35, 45}`, Contempt draw penalty `-20`, Quiescence check evasions, Endgame mop-up cornering).
- **Official Change 10 (Active)**: **Pawn-Anchored Knight Outposts** (`W_KNIGHT_OUTPOST = {20, 10}`). Replaced arbitrary rank checks with true pawn protection and unchallengeability checks.
- **Official Change 11 (Active)**: **Opening Discipline** (`W_EARLY_QUEEN_PENALTY = {20, 0}`, `W_UNCASTLED_PENALTY = {15, 0}`). Discourages premature queen attacks and preserves castling rights.
- **Status Before**: Pre-Luft and Pre-King Defender evaluation.

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2000`)
- **Total Games**: 50
- **ChessBot Score**: **21 Wins | 18 Losses | 11 Draws (53.0%)**
- **Performance**: **+20.9 Elo (~2021 Elo calibrated)**

## 3. Included Log Files
- `tournament_sf2000_50games.md`: Complete move-by-move notation, plies, time, and termination reasons for all 50 games.
- `tournament_sf2000_50games.pgn`: Standard PGN format for chess GUI / analysis board import.
