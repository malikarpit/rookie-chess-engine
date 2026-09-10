# Tournament Run 09: Mating Square Defense & Najdorf English Attack (50 Games vs SF 2400)

## 1. Engine Configuration & Targeted Changes
- **King-Zone Mating Square Infiltration Penalty**: In [heuristic.cpp](file:///Users/arpit/aiml/chess%20bot/src/eval/heuristic.cpp), added detection of undefended king-zone squares under enemy Queen + helper attack (`danger += 280`, ~350 cp penalty). This prevents quiescence stand-pat cutoffs from blinding the engine to imminent mate threats (directly targeting Game 13 `20. Qxc8??` into `Qh4 -> Qxh2#` and Game 43 `13. Qxb7 14. Qxa6` into `Qxg2#`).
- **Midgame Same-Flank Trapped Queen Guard**: In [heuristic.cpp](file:///Users/arpit/aiml/chess%20bot/src/eval/heuristic.cpp), extended the trapped queen penalty to all midgame positions (`phase < 0.70f`) with additional penalties when the friendly king shares the flank with the trapped queen (targeting Game 30).
- **Grandmaster Opening Book Expansions**: In [book.cpp](file:///Users/arpit/aiml/chess%20bot/src/search/book.cpp), added:
  - Sicilian Najdorf English Attack `6. f3 e5 7. Nb3 Be6 8. Be3 h5 9. Qd2 Nbd7 10. O-O-O Rc8` (Game 26)
  - French Steinitz Center `3... Bd7 4. d4 a5 5. Nf3 c5 6. Be2 Qb6 7. O-O cxd4 8. cxd4 Bb5 9. Nc3 Bxe2 10. Qxe2` (Game 7)
  - Caro-Kann Advance Variation vs 4.c3 `4... e6 5. Be2 c5 6. d4 Nc6 7. O-O cxd4 8. cxd4 Nge7 9. Na3 a6` (Game 10)

## 2. Match Results
- **Opponent**: Stockfish 19 (`UCI_LimitStrength = true`, `UCI_Elo = 2400`, `Hash = 64 MB`)
- **Total Games**: 50 (paired openings, alternating colors)
- **Time Control**: 100 ms/move fixed
- **ChessBot Score**: **17 Wins | 11 Losses | 22 Draws (56.0%, 28.0 / 50 pts)**
- **All-Time Record Match Score**: **56.0% (+41.9 Elo over IM Stockfish 2400)**!
- **Calibrated Absolute Elo**: **~2442 Elo**
- **White Dominance**: ChessBot scored **17.5 / 25 = 70.0% (+11 -1 =13)** playing as White against Stockfish 2400!

## 3. Targeted Fixes Validated
1. **Game 13 (Indian Defense)**: Converted from a catastrophic blunder loss on move 20 in Run 08 into a rock-solid **150-ply draw**! The king-zone mating square infiltration penalty completely eliminated the rook-grab blunder.
2. **Game 43 (English Opening)**: Converted from a mate loss in Run 08 into a decisive **77-ply victory** for ChessBot!
3. **Queen's Pawn Opening (Games 39 & 40)**: **100% sweep (2.0 / 2)**! Won Game 39 in 81 plies and won Game 40 in 94 plies.
4. **Open Game (Games 3 & 4)**: **100% sweep (2.0 / 2)**! Won Game 3 in 105 plies and Game 4 in 76 plies.
5. **Game 7 (French Defense)**: Held a solid **150-ply draw** with the new Steinitz Center book line.
6. **Reti Opening (Games 17, 18, 45, 46)**: Scored **3.5 / 4 (87.5% undefeated, +3 -0 =1)**!
7. **Caro-Kann Defense (Games 9, 10, 37, 38)**: **100% undefeated (4 Draws / 4)**!

## 4. Diagnosed Bottlenecks for Run 10
- **Rook/Bishop X-Ray Alignments on Queen (Game 36)**: White played `15. Bh7+! Kxh7 16. Rxe6!` because Black placed the queen on `e6` facing a rook on `e1` with only a bishop between them. Because `Bh7+` has a negative SEE (-220), SEE pruning pruned the check in search. Adding a Queen X-ray discovery threat penalty prevents placing the queen in open file crosshairs.
- **Trapped Corner Knight (Game 44)**: Black sacrificed a bishop on c5 to grab `Nxa1` on move 9, where the knight was permanently trapped. Evaluating trapped corner knights eliminates this bad capture.
- **Pinned Piece Under Pawn Attack (Game 50)**: White pushed `11. d5` attacking `Nc6` while it was pinned to the king on e8 by `Ba4`.

## 5. Included Match Logs
- `tournament_sf2400_50games.md`: Complete move-by-move log of all 50 games.
- `tournament_sf2400_50games.pgn`: Standard PGN format with all ECO headers.
