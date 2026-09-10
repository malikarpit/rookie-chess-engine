# Tournament Run 03: Tier 3 Grandmaster Synthesis (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **Unrestricted Queen Activity**: Completely removed `W_QUEEN_ABANDONMENT`, restoring active queenside play in English, Catalan, and QGD.
- **Retained Lethal Flank Battery Defense**: Keeps `W_KING_LETHAL_FLANK_BATTERY = {-220, -10}` which solved the fishing-pole and flank battery attacks.
- **Retained Tarrasch Passed Pawn Support**: Keeps `W_ROOK_BEHIND_PASSED = {15, 30}` for advanced passed pawns (rank 4+), securing rook endgame conversions.
- **Repertoire Hardening**: Enforced `2. d4` in the French Defense (bypassing `2. Nc3` sidelines) and added English vs `3... Bd6` and London vs `2... Bf5`.

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **ChessBot Score**: **8 Wins | 13 Losses | 29 Draws (45.0%, 22.5 / 50 pts)**
- **Performance**: **-34.9 Elo (~2365 Elo calibrated against SF 2400 baseline)**
- **Rebound**: **+43 Elo recovery** over Run 02.

## 3. Breakthroughs & Diagnostics
- **English Opening Fully Restored**: Rebounded from 12.5% in Run 02 to **62.5% score (+1 -0 =3, Undefeated)**.
- **Reti Opening Undefeated**: 4 Games, 4 Draws (**100% Undefeated**).
- **Slav Defense Undefeated**: 2 Games, +1 -0 =1 (**75.0% score, Undefeated**).
- **Major Breakthrough in QGD**: Game 39 won as White in 115 plies!
- **Target Bottleneck**: 6 of 13 losses occurred in Open Games (`e2e4 e7e5`) where Bishop's opening `2. Bc4` and Open Sicilian `4. Qxd4` led to early queenside concessions. Refined for Run 04 with `2. Nf3` and `4. Nxd4`.

## 4. Included Match Logs
- `tournament_sf2400_50games.md`: Move-by-move match log.
- `tournament_sf2400_50games.pgn`: Standard PGN format.
