# Tournament Run 01: ChessBot vs Stockfish 2400 Elo (50 Games Baseline)

## 1. Engine Configuration & Baseline Features
- **Architecture**: Release build (`-O3 -DNDEBUG`), ~2.0M nodes/sec.
- **Search & Evaluation**:
  - Principal Variation Search (PVS) with aspiration windows.
  - Reverse Futility Pruning (RFP) and tuned LMR.
  - Multi-attacker King Danger Evaluation (`eval_king_danger`).
  - Trapped piece penalties for bishops (`W_TRAPPED_BISHOP = {160, 160}`) and flank queens (`W_TRAPPED_QUEEN = {120, 40}`).
  - Semi-open file king penalty and flank battery defense (`W_KING_SEMI_OPEN_FILE = {-20, -5}`, `W_KING_FLANK_BATTERY = {-30, -5}`).
  - Root shallow-horizon negative-SEE sacrifice guard.
  - Endgame mop-up positioning bonus (`eval_mop_up`).
  - Embedded Master Opening Book (40+ GM lines).

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **Time Control**: 100 ms/move fixed
- **ChessBot Score**: **8 Wins | 13 Losses | 29 Draws (45.0%, 22.5 / 50 pts)**
- **Performance**: **-34.9 Elo (~2365 Elo calibrated against SF 2400 baseline)**
- **Color Parity**:
  - As Black: **4W – 4L – 17D (12.5 / 25 = 50.0%)** — Exact parity as Black against IM-level Stockfish.
  - As White: **4W – 9L – 12D (10.0 / 25 = 40.0%)**.

## 3. Opening Breakdown
- **Sicilian Defense**: +1 -0 =3 (62.5% score)
- **French Defense**: +1 -0 =3 (62.5% score)
- **Italian Game**: +2 -1 =1 (62.5% score)
- **English Opening**: +1 -0 =3 (62.5% score)
- **King's Indian**: +1 -1 =0 (50.0% score)
- **Queen's Gambit Declined (QGD)**: +0 -3 =1 (12.5% score) — Critical bottleneck
- **Ruy Lopez**: +0 -3 =1 (12.5% score) — Critical bottleneck

## 4. Included Match Logs
- `tournament_sf2400_50games.md`: Move-by-move notation, plies, duration, and termination reason for all 50 games.
- `tournament_sf2400_50games.pgn`: Standard PGN format with full metadata and move notations for analysis board/GUI import.
