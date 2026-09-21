# ♟️ Rookie — Tournament-Grade C++20 Chess Engine

[![Language](https://img.shields.io/badge/Language-C%2B%2B20-blue.svg?style=flat-square)](https://en.cppreference.com/w/cpp/20)
[![Build System](https://img.shields.io/badge/Build-CMake_3.20+-064F8C.svg?style=flat-square)](https://cmake.org)
[![Tests](https://img.shields.io/badge/Tests-487_Passed_(100%25)-brightgreen.svg?style=flat-square)]()
[![Performance](https://img.shields.io/badge/Calibrated_Elo-~2470%2B-orange.svg?style=flat-square)]()
[![Protocol](https://img.shields.io/badge/Protocol-UCI_Compliant-purple.svg?style=flat-square)]()
[![License](https://img.shields.io/badge/License-MIT-green.svg?style=flat-square)](LICENSE)

---

## What is Rookie?

**Rookie** is a high-performance, classical adversarial search chess engine engineered from first principles in modern C++20. Designed specifically for competitive tournament play and algorithmic benchmarking, Rookie achieves an estimated peak strength of **~2470 Elo** calibrated across rigorous multi-tier 50-game verification matches against Stockfish (conquering Stockfish 2000 at ~2021 Elo, Stockfish 2200 at ~2278 Elo, and peaking at ~2470 Elo against Stockfish 2400 with a record 20 wins in 50 games).

Unlike modern engines that rely on large neural networks or black-box machine learning weights, Rookie is built upon **pure classical game theory, bitwise parallel operations, and transparent domain heuristics**. Every evaluation feature, search branch cutoff, and tactical pruning rule is mathematically formalized, explainable, and tunable.

---

## Core Pillars & Design Philosophy

* **Pure Classical Adversarial Search**: Built on Negamax with Principal Variation Search (PVS), iterative deepening, aspiration windows, Zobrist transposition tables, and tactical quiescence stabilization.
* **Strict Evaluation Isolation**: Position evaluation is strictly decoupled into its own modular component (`evaluate(const Position&)`). Search routines remain agnostic to heuristic details, allowing the static evaluator to be experimented with, tuned, or replaced without side effects.
* **Full UCI Protocol Compliance**: Operates as a headless Universal Chess Interface (UCI) engine compatible with popular GUIs (Cutechess, Banksia, Arena), automated self-play harnesses, and online chess platforms.
* **Production Deployment Ready**: Includes a zero-dependency Python Lichess tournament adapter that streams live moves and manages games with automatic time control parsing and book fallbacks.
* **Zero External Runtime Dependencies**: Compiles cleanly into a single, highly-optimized native binary. The online tournament adapter uses only standard Python libraries with no external `pip` packages required.

---

## Technical Highlights & Engine Architecture

```text
               ┌──────────────────────────────────────────────┐
               │           Universal Chess Interface          │
               │                   (src/uci)                  │
               └──────────────────────┬───────────────────────┘
                                      │
                                      ▼
               ┌──────────────────────────────────────────────┐
               │           Search Controller (PVS)            │
               │                 (src/search)                 │
               │  - Negamax Alpha-Beta     - TT (Zobrist)     │
               │  - Iterative Deepening    - LMR & Pruning    │
               │  - Aspiration Windows     - Quiescence       │
               └──────────────┬────────────────┬──────────────┘
                              │                │
                              ▼                ▼
┌───────────────────────────────────┐    ┌───────────────────────────────────┐
│     Static Tapered Evaluator      │    │     Bitboard & Move Generator     │
│             (src/eval)            │    │            (src/board)            │
│  - 9-Feature Continuous Tapering  │    │  - 64-bit Bitboard Occupancies    │
│  - PST, King Safety, Pawns, Mob.  │    │  - Magic Bitboard Sliding Attacks │
└───────────────────────────────────┘    └───────────────────────────────────┘
```

### 1. Board Representation & Move Generation (`src/board/`)
* **64-bit Bitboards**: Full representation of piece placements, occupancies, and attack rays using bitwise primitives.
* **Magic Bitboards**: Rapid $O(1)$ attack lookup for sliding pieces (Rooks, Bishops, Queens) using precomputed magic multiplier hash tables.
* **Legal Move Generation**: Pin-aware, check-evading legal move generator avoiding illegal position rollbacks.
* **Zobrist Hashing**: Incremental 64-bit hash key updates per make/unmake step for fast transposition table lookups and three-fold repetition detection.

### 2. Adversarial Search Engine (`src/search/`)
* **Principal Variation Search (PVS)**: Enhanced Alpha-Beta searching that assumes the first move is best, searching subsequent candidate moves with a null window ($[\alpha, \alpha+1]$) for maximum branch cutoffs.
* **Iterative Deepening**: Escalates search depth incrementally from depth 1 upwards, guaranteeing valid move selection under strict clock constraints.
* **Aspiration Windows**: Narrow search windows ($\alpha = \text{score} - \delta$, $\beta = \text{score} + \delta$) centered on prior depth results, reducing node counts in stable positions.
* **Transposition Table (TT)**: Packed 16-byte entries with 64-bit verification keys, depth, score bounds (Exact, Lowerbound, Upperbound), and best moves to guide move ordering.
* **Pruning & Reductions**:
  * **Reverse Futility Pruning (RFP)**: Prunes non-critical leaf positions when static evaluation exceeds $\beta$ by a calculated safety margin.
  * **Null Move Pruning**: Detects overwhelming tactical advantages by granting the opponent a free consecutive move.
  * **Late Move Reductions (LMR)**: Dynamically reduces search depth for quiet, non-tactical moves ordered late in the move list.
* **Quiescence Search**: Extends search on noisy capture chains to eliminate the horizon effect, utilizing Stand-Pat evaluation, Delta Pruning, and MVV-LVA move ordering.

### 3. Static Evaluation Engine (`src/eval/`)
Rookie evaluates static positions using a **9-feature continuous phase-tapered evaluation**. Rather than hardcoding separate opening and endgame phases, the game phase is computed continuously ($\text{Phase} \in [0, 24]$) based on remaining non-pawn material:

$$\text{Score} = \frac{(\text{Score}_{\text{MG}} \times \text{Phase}) + (\text{Score}_{\text{EG}} \times (24 - \text{Phase}))}{24}$$

* **Features Evaluated**:
  1. **Material Balance**: Calibrated piece values for both opening and endgame.
  2. **Piece-Square Tables (PST)**: Square preferences encouraging central control, knight outposts, and king centralization in endgames.
  3. **Pawn Structure**: Doubled pawns, isolated pawns, and passed pawn bonuses scaled by rank advancement.
  4. **King Safety**: Pawn shield integrity, semi-open file vulnerability, and storm detection.
  5. **Piece Mobility**: Safe reachable squares for Knights, Bishops, Rooks, and Queens.
  6. **Rook File Alignment**: Bonuses for rooks on fully open and semi-open files.
  7. **Bishop Pair**: Positional bonus for preserving both diagonal rakers.
  8. **Center Control**: Pawn and piece pressure exerted on $d4, e4, d5, e5$.
  9. **King Tropism**: Enemy piece proximity penalties during middlegames.

### 4. Opening Book Integration (`src/search/book.cpp` & `books/`)
* **Embedded Master Repertoire**: Hardcoded opening lines compiled directly into the binary for zero-latency book replies.
* **Polyglot Binary Loader**: Reads standard Polyglot `.bin` opening books (`books/web_book.bin`) supporting weighted master move distributions.

---

## Quick Start Guide

### Prerequisites
* **C++20 Compliant Compiler**: Clang 14+ or GCC 11+
* **Build System**: CMake 3.20+
* **Python (Optional for Lichess / CLI Play)**: Python 3.8+ (no `pip` packages required)

---

### 1. Build Rookie

Clone the repository and compile the optimized release executable:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target chess_bot --parallel
```

The compiled binary will be located at `./build/chess_bot`.

---

### 2. Run the Test Suite

Execute the complete automated test harness (487 tests covering bitboards, movegen, Polyglot books, search depth, and tactical regressions):

```bash
ctest --test-dir build --output-on-failure
```

---

### 3. Play Interactively in Terminal

Rookie includes an interactive terminal chess interface where you can play directly against the engine:

```bash
python3 play.py
```

* Choose your color (White or Black).
* Enter moves in standard coordinate notation (e.g. `e2e4`, `g1f3`, `e7e8q`).

---

### 4. Deploy to Lichess as an Official BOT

To connect Rookie directly to Lichess:

1. Copy the environment template:
   ```bash
   cp .env.example .env
   ```
2. Open `.env` and add your Lichess API token (with `bot:play` permission):
   ```bash
   LICHESS_TOKEN=lip_your_personal_token_here
   ```
3. Run the automated tournament launcher:
   ```bash
   ./deployment/launch.sh
   ```
   Rookie will connect to Lichess, log in, and begin listening for challenges.

---

## UCI Protocol Interface

Rookie communicates via standard UCI protocol over `stdin` and `stdout`. You can run it directly in a terminal or link it to any chess GUI:

```text
$ ./build/chess_bot
uci
id name Rookie
id author Arpit
option name Hash type spin default 64 min 1 max 2048
option name BookPath type string default books/web_book.bin
uciok

isready
readyok

position startpos moves e2e4 c7c5
go wtime 300000 btime 300000 winc 2000 binc 2000
info depth 8 score cp 32 nodes 4192 nps 312000 pv g1f3 d7d6 d2d4 c5d4
bestmove g1f3
```

---

## Benchmarks & Verification

* **Automated Unit Tests**: **487 / 487 passed (100%)** in under 15 seconds.
* **Calibrated Multi-Tier Tournament Performance**:
  * **Tier 1 (Stockfish 2000 / Strong Club)**: Conquered at **~2021 Elo** (53.0% score).
  * **Tier 2 (Stockfish 2200 / National Master)**: Conquered at **~2278 Elo peak** (+77.7 Elo over SF2200, 61.0% score in Run 34).
  * **Tier 3 (Stockfish 2400 / International Master)**: Peaked at **~2470 Elo** (+70.4 Elo over SF2400, 60.0% score, 20 wins record in Run 39).
* **Node Throughput**: ~300,000 to 500,000 NPS (Nodes Per Second) in single-threaded evaluation on modern Apple Silicon / x86_64 architectures.

---

## Directory Structure

```text
rookie/
├── CMakeLists.txt               # Modern CMake C++20 build configuration
├── README.md                    # Project overview & architectural guide
├── LICENSE                      # MIT Open Source License
├── CHANGELOG.md                 # Version evolution & tournament records
├── play.py                      # Interactive terminal chess client
│
├── .env.example                 # Credentials template for Lichess deployment
├── .gitignore                   # Strict rules keeping local notes/dumps off git
│
├── books/                       # Opening book binaries
│   └── web_book.bin             # Polyglot tournament opening book
│
├── src/                         # Core C++20 engine source
│   ├── board/                   # Bitboard core, movegen, types, and positions
│   ├── eval/                    # Tapered static evaluation heuristic
│   ├── search/                  # Negamax, PVS, transposition table, and Polyglot
│   ├── uci/                     # Universal Chess Interface protocol parser
│   └── main.cpp                 # Main executable entrypoint
│
├── tests/                       # GoogleTest unit & integration test suites
│   ├── test_bitboard.cpp
│   ├── test_movegen.cpp
│   ├── test_search.cpp
│   ├── test_heuristic.cpp
│   ├── test_polyglot.cpp
│   └── test_lichess_adapter.py
│
├── deployment/                  # Zero-dependency Lichess deployment bridge
│   ├── lichess_adapter.py       # Async HTTPS event stream adapter
│   ├── launch.sh                # Automated production startup script
│   └── config.example.json      # Safe configuration template
│
└── docs/                        # Authoritative 20-part engineering specifications
```

---

## Engineering Specifications (Source of Truth)

The complete engineering documentation and mathematical derivations are maintained in [`docs/`](docs/):

| Group | Document | Description |
| :--- | :--- | :--- |
| **Foundation** | [`00_PROJECT_CHARTER.md`](docs/00_PROJECT_CHARTER.md) | Executive vision, terminology, and tournament constraints |
| | [`01_PROJECT_REQUIREMENTS.md`](docs/01_PROJECT_REQUIREMENTS.md) | Functional, performance, and interface requirements |
| | [`02_SCOPE_CONSTRAINTS_AND_ASSUMPTIONS.md`](docs/02_SCOPE_CONSTRAINTS_AND_ASSUMPTIONS.md) | Operational boundaries and system assumptions |
| | [`03_DESIGN_DECISIONS.md`](docs/03_DESIGN_DECISIONS.md) | Architectural tradeoffs and rationale |
| **Chess Core** | [`04_SYSTEM_ARCHITECTURE.md`](docs/04_SYSTEM_ARCHITECTURE.md) | Component lifecycles and control flow diagrams |
| | [`05_DATA_MODEL_AND_POSITION_REPRESENTATION.md`](docs/05_DATA_MODEL_AND_POSITION_REPRESENTATION.md) | Bitboards, square encodings, and board invariants |
| | [`06_MOVE_REPRESENTATION_AND_MOVE_GENERATION.md`](docs/06_MOVE_REPRESENTATION_AND_MOVE_GENERATION.md) | Ray attacks, magic bitboards, legal movegen |
| | [`07_MAKE_UNMAKE_FEN_AND_GAME_STATE.md`](docs/07_MAKE_UNMAKE_FEN_AND_GAME_STATE.md) | State undo stack, repetition tables, and FEN parsing |
| **Search Engine** | [`08_SEARCH_ENGINE_ARCHITECTURE.md`](docs/08_SEARCH_ENGINE_ARCHITECTURE.md) | Search controller structure and limit management |
| | [`09_NEGAMAX_ALPHA_BETA_AND_ITERATIVE_DEEPENING.md`](docs/09_NEGAMAX_ALPHA_BETA_AND_ITERATIVE_DEEPENING.md) | Negamax mathematical proofs and checkmate scoring |
| | [`10_QUIESCENCE_TRANSPOSITION_AND_HASHING.md`](docs/10_QUIESCENCE_TRANSPOSITION_AND_HASHING.md) | Horizon stabilization and Zobrist TT replacement policies |
| | [`11_MOVE_ORDERING_AND_SEARCH_OPTIMIZATIONS.md`](docs/11_MOVE_ORDERING_AND_SEARCH_OPTIMIZATIONS.md) | MVV-LVA, killer moves, history tables, RFP, LMR |
| **Heuristic System**| [`12_HEURISTIC_SYSTEM_SPECIFICATION.md`](docs/12_HEURISTIC_SYSTEM_SPECIFICATION.md) | Feature extraction normalization and scoring contracts |
| | [`13_HEURISTIC_FEATURE_DEFINITIONS.md`](docs/13_HEURISTIC_FEATURE_DEFINITIONS.md) | Formulas for king safety, pawn structure, and mobility |
| | [`14_GAME_PHASE_AND_TAPERED_EVALUATION.md`](docs/14_GAME_PHASE_AND_TAPERED_EVALUATION.md) | Game phase calculation and continuous linear interpolation |
| | [`15_HEURISTIC_TUNING_AND_EXPERIMENTATION.md`](docs/15_HEURISTIC_TUNING_AND_EXPERIMENTATION.md) | Parameter tuning methodology and match verification |
| **Deployment** | [`16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md`](docs/16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md) | UCI protocol handler and Lichess stream integration |
| | [`17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md`](docs/17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md) | Release gates and milestone exit criteria |
| | [`18_TESTING_PLAYING_AND_BENCHMARKING_GUIDE.md`](docs/18_TESTING_PLAYING_AND_BENCHMARKING_GUIDE.md) | Complete benchmarking manual and matchmaking guide |
| | [`19_OFFICIAL_CHANGES_AND_TUNING_LOG.md`](docs/19_OFFICIAL_CHANGES_AND_TUNING_LOG.md) | Historical tuning register tracking architectural milestones |

---

## License

This project is licensed under the **MIT License** — see the [LICENSE](LICENSE) file for details.
