# Tournament Run 08: Tightened SEE & Caro-Kann Advance Mastery (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **Tightened Root Negative-SEE Guard**: In [search.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/search.cpp), added `!is_mate_score(score)` check before allowing negative-SEE moves at the root, completely eliminating speculative piece sacrifices (such as Game 39's `18. Rxf7??`) unless an exact tactical mate is verified.
- **Grandmaster Opening Book Expansions**: In [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp), added:
  - Caro-Kann Advance Variation `2. Nf3 d5 3. e5 Bf5 4. d4 e6` (Game 10 fix)
  - Caro-Kann Advance Variation `2. c3 d5 3. e5 Bf5 4. d4 e6` (Game 38 fix)
  - Scandinavian Modern Defense `2... Nf6 3. d4 Nxd5 4. c4 Nb6` (Game 16 fix)
  - Queen's Pawn Sideline `1. d4 d5 2. e3 Nf6 3. Bd3 c5` (Game 39 fix)
  - Queen's Pawn `1. d4 d5 2. c3 Nf6 3. Bf4 c5` (Game 40 fix)
  - Open Game Sidelines against `2... Bc5` and `2... Nc6`

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **Time Control**: 100 ms/move fixed
- **ChessBot Score**: **13 Wins | 16 Losses | 21 Draws (47.0%, 23.5 / 50 pts)**
- **Calibrated Absolute Elo**: **~2379 Elo**

## 3. Targeted Fixes Validated
1. **Game 39 (`1. d4 d5 2. e3` Queen's Pawn)**: Converted from an 18-ply `Rxf7??` speculative blunder loss into a solid 150-ply draw! The entire `d2d4 d7d5` opening family was **100% undefeated** (+1 -0 =3, 62.5% score) across Games 11, 12, 39, and 40.
2. **Italian Game**: Scored **75.0% (+2 -0 =2, 100% undefeated)** across Games 19, 20, 21, and 22 (Game 19 drawn, Game 20 won!).
3. **Sicilian Defense**: Games 33 & 34 swept for **2 clean wins** (+2 -0 =0)!
4. **Caro-Kann Game 9**: Converted to a decisive 91-ply victory; Games 37 & 38 held 150-ply draws!
5. **Reti Game 45**: Won in 91 plies!
6. **Elephant Center Game 31**: Won in 75 plies!

## 4. Root Causes Diagnosed for Run 09
- **Stand-pat leaf beta cutoffs masking mate in 1/2**: In Games 13 and 43, White grabbed free material (`20. Qxc8` and `14. Qxa6`) because stand-pat in quiescence search saw +400 cp advantage and cut off, ignoring enemy queen infiltration into an undefended mating square next to the king (`Qh4 -> Qxh2#` and `Qxg2#`).
- **Same-flank queen pin trap**: In Game 30, Black castled queenside but grabbed `19... Qxb2??`, getting pinned by `23. Rb1`. `W_TRAPPED_QUEEN` previously only applied to uncastled positions.
- **Najdorf English Attack**: Game 26 left book on move 6 into a tactical squeeze.

## 5. Included Match Logs
- `tournament_sf2400_50games.md`: Complete move-by-move log of all 50 games.
- `tournament_sf2400_50games.pgn`: Standard PGN format with all ECO headers.
