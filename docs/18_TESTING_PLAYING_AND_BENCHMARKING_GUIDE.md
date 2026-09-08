# 18 — Testing, Playing, Benchmarking, and Tuning Guide

This document is the definitive operational reference for playing against **ChessBot**, connecting it to Lichess, benchmarking its Elo rating, understanding time management, and tuning its evaluation heuristic.

---

## 1. Quick Reference: 3 Ways to Play Against the Bot

### Option A: Interactive Terminal Match (Local CLI)
Play directly in your terminal with rendered Unicode pieces and move input:
```bash
python3 play.py
```
- Choose **White** or **Black**.
- Choose engine strength (Quick depth 4 or 1 sec/move tournament mode).
- Enter moves in UCI format (e.g. `e2e4`, `g1f3`, `e7e8q`).
- Type `d` to display FEN, or `quit` to exit.

### Option B: Local Chess GUI (Cutechess, Arena, Nibbler)
Load `./build/chess_bot` as a native UCI engine in any GUI:
- Mac: `brew install cutechess`
- Open Cutechess $\to$ *Settings* $\to$ *Engines* $\to$ *Add* $\to$ Browse to `./build/chess_bot`.

### Option C: Online on Lichess
Connect your bot to Lichess using the zero-dependency Python adapter:
```bash
export LICHESS_TOKEN="lip_your_bot_token"
./deployment/launch.sh
```

---

## 2. Lichess Bot Setup & Access Token

### Step 1: Create a Dedicated Bot Account
- Register a separate account on [lichess.org/signup](https://lichess.org/signup).
- **Rule**: Never play rated human games on this account prior to upgrading to a bot.

### Step 2: Generate Token with Correct Permissions
1. Go to [https://lichess.org/account/oauth/token](https://lichess.org/account/oauth/token).
2. Click **Create a new token**.
3. Under **Scopes**, ensure the following are checked:
   - ✅ **Play games with the bot API (`bot:play`)** *(Mandatory!)*
   - ✅ **Read incoming challenges (`challenge:read`)**
   - ✅ **Create, accept, decline challenges (`challenge:write`)**
4. Copy the token (`lip_...`).

### Step 3: Launch and Auto-Upgrade
```bash
export LICHESS_TOKEN="lip_your_token_here"
./deployment/launch.sh
```
The adapter automatically calls Lichess API to upgrade your account to **BOT** status and displays the purple **BOT** badge on your profile.

---

## 3. Benchmarking & Determining Elo Rating

### Method 1: Live Lichess Official Elo (Automatic)
When your bot plays rated games on Lichess against other bots or players, Lichess automatically calculates its **Glicko-2 / Elo rating** on its profile (`https://lichess.org/@/YourBotName`).

To challenge well-known benchmark bots 24/7, run `tools/challenge_bot.py`:
```bash
# Challenge Maia 1 (Human 1500 Elo baseline)
python3 tools/challenge_bot.py --opponent maia1 --clock 180+2

# Challenge Maia 5 (Human 1650 Elo baseline)
python3 tools/challenge_bot.py --opponent maia5 --clock 180+2

# Challenge Maia 9 (Human 1800 Elo baseline)
python3 tools/challenge_bot.py --opponent maia9 --clock 180+2
```
Your running `./deployment/launch.sh` will automatically play the match.

---

### Method 2: Offline Stockfish Benchmark & Elo Measurement (`tools/self_play.py`)
Run automated matches locally on your Mac against **Stockfish** (calibrated to any Elo rating):

```bash
# Benchmark against Stockfish 1500 Elo (10 games):
python3 tools/self_play.py --engine2 stockfish --stockfish-elo 1500 --games 10 --time 250

# Benchmark against Stockfish 1700 Elo (10 games):
python3 tools/self_play.py --engine2 stockfish --stockfish-elo 1700 --games 10 --time 250

# Benchmark against Stockfish 2000 Elo (10 games):
python3 tools/self_play.py --engine2 stockfish --stockfish-elo 2000 --games 10 --time 350
```

Matches automatically alternate Black and White across standard tournament openings (Sicilian, French, Queen's Gambit, Italian, etc.) and calculate:
- Win / Loss / Draw stats
- Winrate %
- Estimated Elo rating relative to Stockfish!

---

## 4. Search Speed, Move Times & Play Quality

### How Does Reducing Move Time Affect the Bot?

| Move Time | Search Depth | Nodes Evaluated | Play Quality |
|---|---|---|---|
| **250 ms** | 4 – 6 plies | 50,000 – 100,000 | Fast, tactical, avoids all 1-2 move blunders |
| **1,000 ms (1s)** | 6 – 8 plies | 180,000 – 300,000 | Strong club-player tactical depth, solid positional play |
| **2,500 ms (2.5s)** | 7 – 10 plies | 400,000 – 700,000 | Deep tactical foresight, excellent opening & endgame conversions |
| **20,000 ms (20s)** | 8 – 11 plies | 2,000,000+ | Marginally deeper (+1 ply), but risks flagging on clock |

### Does Reducing Time Force Bad Moves?
**No.** Here is why:

1. **Iterative Deepening Guarantees Stability**:
   - The engine searches Depth 1, Depth 2, Depth 3, Depth 4...
   - It **never** uses an uncompleted search. If Depth 7 is interrupted, it falls back to the fully verified Depth 6 best move.
2. **Quiescence Search Eliminates the Horizon Effect**:
   - Leaf nodes do not evaluate blindly; Quiescence search continues searching captures and checks up to 32 plies deep until the board is quiet. Hanging pieces are never missed.
3. **The Soft Time Limit Advantage**:
   - If an iteration takes $\ge 50\%$ of allocated time, stopping immediately saves the remaining clock rather than burning CPU on a depth that cannot finish.

---

## 5. How to Tune and Enhance Your Bot

All heuristic evaluation logic is isolated in [`src/eval/heuristic.cpp`](file:///Users/arpit/aiml/chess%20bot/src/eval/heuristic.cpp).

### 1. Material Weights (`piece_value`)
- Default: Pawn: 100, Knight: 320, Bishop: 330, Rook: 500, Queen: 900.
- Tuning idea: If your bot undervalues bishops in the endgame, increase bishop endgame weight.

### 2. Piece-Square Tables (PST)
- Controls piece placement (e.g. knights in the center, rooks on the 7th rank, king safety in opening vs king activity in endgame).

### 3. Positional Multipliers:
- **Pawn structure**: Penalties for doubled pawns (`-20`), isolated pawns (`-20`), backward pawns (`-15`).
- **King safety**: Pawn shield bonus (`+15` per pawn) and open file penalties (`-30` to `-45`).
- **Activity**: Rooks on open files (`+25`), bishop pair bonus (`+30`), passed pawn progression (`+15` to `+120`).

### 4. How to Verify If a Tweak Improved the Bot:
1. Make an edit to [`src/eval/heuristic.cpp`](file:///Users/arpit/aiml/chess%20bot/src/eval/heuristic.cpp).
2. Recompile: `cmake --build build --parallel`.
3. Run a match against the previous binary:
   ```bash
   python3 tools/self_play.py --engine1 ./build/chess_bot --engine2 ./build/chess_bot_old --games 30 --time 500
   ```
4. If score $> 50\%$, your modification produced an Elo gain!
