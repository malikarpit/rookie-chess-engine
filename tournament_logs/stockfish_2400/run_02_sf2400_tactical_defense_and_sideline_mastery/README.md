# Tournament Run 02: Tactical Defense & Sideline Mastery (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **Tarrasch Passed Pawn Rook Support**: Added `W_ROOK_BEHIND_PASSED = {15, 30}` for rooks aligned behind passed pawns on advanced ranks (rank 4+).
- **Lethal Flank Battery Defense**: Added `W_KING_LETHAL_FLANK_BATTERY = {-220, -10}` to penalize open/semi-open files with enemy queen + rook batteries aimed at castled kings.
- **7 Grandmaster Opening Sidelines**:
  - Ruy Lopez: Added Cozio Defense (`3... Nge7 4. d4 exd4 5. Nxd4`) and Steinitz Defense (`3... d6 4. d4 Bd7 5. Nc3`).
  - Philidor Defense: Added `3. d4 exd4 4. Nxd4 Nf6 5. Nc3`.
  - Slav Defense: Added Czech defense `3... dxc4 4. e3 b5 5. a4` and Catalan Slav `3... e6 4. g3 Nf6 5. Bg2`.
  - Italian Game: Added Paris Defense `3... d6 4. d4 Bg4 5. c3`.
- **Experimental Queen Abandonment Malus**: Penalized Queen distance $\ge 4$ from king when opponent has $\ge 2$ developed attackers (`W_QUEEN_ABANDONMENT = {-50, 0}`).

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **ChessBot Score**: **7 Wins | 18 Losses | 25 Draws (39.0%, 19.5 / 50 pts)**
- **Performance**: **-77.7 Elo (~2322 Elo calibrated against SF 2400)**

## 3. Breakthroughs & Diagnostics
- **12 Games Improved**:
  - **Ruy Lopez Conquered**: Upgraded from 0.5/4 (12.5%) in Run 01 to **2.5/4 (62.5% score, +1 -0 =3, Undefeated)**! Games 21, 22, 50 all improved.
  - **Slav Defense Conquered**: Upgraded from 0.5/4 to **2.5/4 (62.5% score, +1 -0 =3, Undefeated)**! Games 23, 40 both improved.
  - **Fishing Pole Neutralized**: Game 31 held a solid 150-ply draw.
  - **Tarrasch Endgame Conversions**: Games 2, 12, 13, 21, 22, 23, 25, 28, 41, 45, 47, 50 all converted better due to rooks supporting passed pawns from behind.
- **Flaw Detected**: `W_QUEEN_ABANDONMENT` penalized the Queen playing on active queenside squares ($b3, a4$) in English and French lines, dropping English from 62.5% to 12.5%. Abandoned for Run 03.

## 4. Included Match Logs
- `tournament_sf2400_50games.md`: Complete move-by-move match log.
- `tournament_sf2400_50games.pgn`: Standard PGN format.
