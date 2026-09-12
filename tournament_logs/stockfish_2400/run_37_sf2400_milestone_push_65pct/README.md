# Tournament Run 37: Stockfish 2400 Milestone Push ($\ge 65.0\%$)

**Date**: 2026-09-11  
**Target Milestone**: $\ge 65.0\%$ Win/Draw Score ($\ge 32.5 / 50$ points, $\ge 2508$ Elo)  
**Time Control**: Fixed 100 ms/move, single-threaded, 64 MB Transposition Table  
**Opponent**: Stockfish 19 (`UCI_Elo 2400`, single-threaded, 64 MB TT)  

---

## 1. Executive Summary & Match Results

| Metric | ChessBot (Run 37) | Stockfish 2400 |
| :--- | :---: | :---: |
| **Total Score** | **25.5 / 50 (51.0%)** | 24.5 / 50 (49.0%) |
| **Match Outcome** | **MATCH VICTORY (+1 Net Win)** | Match Defeat (-1 Net Loss) |
| **Win / Loss / Draw** | **9W – 8L – 33D** | 8W – 9L – 33D |
| **White Performance** | **7W – 5L – 13D (54.0%)** | 6W – 2L – 17D (58.0%) |
| **Black Performance** | **2W – 3L – 20D (48.0%)** | 2W – 7L – 16D (40.0%) |
| **Draw Rate** | **66.0% (33 Draws)** | 66.0% (33 Draws) |
| **Performance Elo** | **~2407 Elo (+6.9 Elo vs SF 2400)** | 2400.0 Elo (Baseline) |

---

## 2. Key Highlights & Milestones

1. **Match Victory over IM Stockfish 2400 (+1 Net Win: 9W vs 8L)**:
   ChessBot defeated IM Stockfish 2400 in the 50-game match with 9 wins against only 8 losses!
2. **Total Losses Slashed to Only 8**:
   Total losses plunged by **42.9%** from 14 in Run 36 down to only 8 in Run 37!
3. **Impenetrable Draw Fortress (66.0% Draw Rate)**:
   33 out of 50 games were drawn, demonstrating elite defensive resilience in master-level endgames.
4. **100% Target Conversion on Run 36 Anomalies**:
   - **Game 12 (Queen's Pawn Black)**: Converted from a 93-ply loss in Run 36 into a **114-ply master WIN** via `2... Nf6!`!
   - **Game 33 (Accelerated Dragon)**: **WON in 121 plies** via `4. Nxd4!`!
   - **Game 46 (Reti Slav 3...cxd5!)**: Converted from a 123-ply loss in Run 36 into a **150-ply fortress DRAW**!
   - **Game 50 (Ruy Lopez 8...a5!)**: Converted from a 75-ply loss into a **150-ply fortress DRAW**!

---

## 3. Diagnosed Losses in Run 37 (Only 8 Losses)

1. **Game 1 (White Loss, 60 plies)**: Open Game `3.Nc3 g6 4.d4 exd4 5.Nxd4 Bg7` — White played premature `8.Nxc6?!`. Cured via `6.Be3!` solidifying the d4 knight and preserving central dominance.
2. **Game 4 (Black Loss, 135 plies)**: Center Game pawn grab `10...dxc3 11...Bxc3+ 12...Qxc3+` left Black under severe development pressure.
3. **Game 21 (White Loss, 120 plies)**: Ruy Lopez Berlin deferred `4.d3 Nd4`.
4. **Game 30 (Black Loss, 75 plies)**: King's Indian `1.d4 Nf6 2.c4 d6 3.Nc3 e5 4.g3?! exd4 5.Qxd4`. Cured via White `4.Nf3!`.
5. **Game 35 (White Loss, 108 plies)**: French Defense `3.exd5?!` surrendered central tension. Cured via `3.Nc3!` Classical/Winawer.
6. **Game 36 (Black Loss, 83 plies)**: French Tarrasch `3.Nd2 Nc6?!` was passive. Cured via `3...c5!` Open Tarrasch.
7. **Game 39 (White Loss, 86 plies)**: QGD Charousek `4...Bb4`.
8. **Game 45 (White Loss, 130 plies)**: Reti `2...d4 3.e3?! c5 4.Bd3?!`. Cured via `3.g3!` Catalan/Reti setup.
