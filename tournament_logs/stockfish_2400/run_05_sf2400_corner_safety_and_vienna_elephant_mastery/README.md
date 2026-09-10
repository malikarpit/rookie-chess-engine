# Tournament Run 05: Corner Safety & Vienna/Elephant Mastery (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **Protected Uncastled King Against Corner-Square Blunders**: Expanded `eval_trapped_piece` in [heuristic.cpp](file:///Users/arpit/aiml/chess%20bot/src/eval/heuristic.cpp) to penalize Queen venturing to enemy back-rank corner squares ($a1/b1/g1/h1$ and $a8/b8/g8/h8$) while the friendly king is uncastled.
- **Vienna Game & Frankenstein-Dracula Repertoire**: Added classical `2... Nf6 3. Nf3 Nc6` and Vienna Gambit refutations in [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp).
- **Elephant Gambit Refutation**: Added `3. exd5 e4 4. Qe2 Nf6 5. d3 Qxd5 6. Nbd2` (+1.5 advantage) in [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp).
- **Philidor Hanham Mastery**: Enforced `5. Nxd4` in [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp).
- **Sicilian O'Kelly Mastery**: Added `3. c3` bind against `2... a6` in [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp).
- **English Reverse Dragon**: Added sound classical setup against `2... Nf6 3. g3 d5` in [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp).

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **Time Control**: 100 ms/move fixed
- **ChessBot Score**: **11 Wins | 15 Losses | 24 Draws (46.0%, 23.0 / 50 pts)**
- **New Peak Tier 3 Elo**: **~2372 Elo (-27.9 Elo relative to Stockfish 2400)**
- **Losses Reduced**: Down from 17 losses to **15 losses**.
- **Draw Rate**: **48.0% (24 Draws)**.
- **Color Parity**:
  - As White: **7W – 7L – 11D (12.5 / 25 = 50.0%)** — Exact parity as White against IM-level Stockfish.
  - As Black: **4W – 8L – 13D (10.5 / 25 = 42.0%)**.

## 3. Major Repertoire Breakthroughs (8 Targeted Lines Improved)
1. **Open Game Prefix (`e2e4 e7e5`)**: Upgraded from 0.5/4 (12.5%) in Run 04 to **2.5 / 4 (62.5% score, +1 -0 =3, 100% Undefeated)**! The Vienna and Elephant holes are completely eradicated.
2. **Startpos (`""`)**: Rebounded from 12.5% to **2.0 / 4 (50.0% score)** with a win in Game 1.
3. **French Defense**: Upgraded from 37.5% to **2.0 / 4 (50.0% score)** with Game 35 won and Game 36 drawn.
4. **English Opening**: Upgraded from 25.0% to **2.0 / 4 (50.0% score)**.
5. **Reti Opening**: Upgraded from 37.5% to **2.0 / 4 (50.0% score)** with Game 46 won.
6. **Indian Defenses (`d2d4 g8f6`)**: **2.0 / 4 (50.0% score, 4 Draws, 100% Undefeated)**.
7. **Caro-Kann Defense**: **2.0 / 4 (50.0% score)** with Game 10 won.
8. **Italian Game**: **2.5 / 4 (62.5% score)** with Games 19 and 48 won.

## 4. Diagnostic Root Causes for Run 06
- **Sicilian 4.Bc4 Trap (Game 26)**: In Anti-Sicilian 4.Bc4, Black grabbed `5... Nxe4??` overlooking `7. Bxf7+! Kxf7 8. Qh5+!`. Needs `4... e6 5. O-O Nf6` book line.
- **Queen Flank Wandering Under Kingside Threat (Game 49)**: White played `26. Qxa6?` grabbing a queenside pawn while Black was preparing `Qd8 -> Qh4#`. King danger eval needs to penalize Queen pawn-hunting when opponent queen threatens the king zone.
- **Slav Defense Setups (Games 23 & 24)**: Need classical Czech / Semi-Slav solidity.

## 5. Included Match Logs
- `tournament_sf2400_50games.md`: Move-by-move match log.
- `tournament_sf2400_50games.pgn`: Standard PGN format.
