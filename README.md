<div align="center">

# Rookie — Classical C++20 Chess Engine

**Zero-dependency, tournament-grade C++20 UCI chess engine (~2470 Elo calibrated vs. Stockfish) with 64-bit magic bitboards, Principal Variation Search, 9-feature continuous tapered evaluation, Polyglot books, and live Lichess telemetry.**

[![CI](https://github.com/malikarpit/rookie-chess-engine/actions/workflows/ci.yml/badge.svg)](https://github.com/malikarpit/rookie-chess-engine/actions/workflows/ci.yml)
[![Interactive Bitboard Lab](https://github.com/malikarpit/rookie-chess-engine/actions/workflows/pages.yml/badge.svg)](https://malikarpit.github.io/rookie-chess-engine/)
[![Release](https://img.shields.io/github/v/release/malikarpit/rookie-chess-engine?color=38bdf8)](https://github.com/malikarpit/rookie-chess-engine/releases/tag/v1.0.0)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](CMakeLists.txt)
[![CMake 3.20+](https://img.shields.io/badge/CMake-3.20%2B-064F8C.svg)](CMakeLists.txt)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

<br />

**[Interactive Bitboard & Eval Lab](https://malikarpit.github.io/rookie-chess-engine/)** &nbsp;&bull;&nbsp; **[Architecture](#engine-architecture)** &nbsp;&bull;&nbsp; **[Benchmarks &amp; Elo](#benchmarks--stockfish-calibration)** &nbsp;&bull;&nbsp; **[UCI Protocol](#uci-protocol--measured-throughput)** &nbsp;&bull;&nbsp; **[Quick Start](#quick-start)** &nbsp;&bull;&nbsp; **[20-Part Specs](#engineering-specifications-source-of-truth)**

</div>

---

## Why Rookie?

**Rookie** is built from first principles in modern **C++20** with zero neural networks and zero external runtime dependencies—every search cutoff, Static Exchange Evaluation (SEE) threshold, and positional evaluation term is mathematically transparent, deterministic, and unit-tested.

- **~2470 Peak Elo** calibrated across 50-game Stockfish verification tiers (`SF2000 → ~2021`, `SF2200 → ~2278`, `SF2400 → ~2470` with 20 wins / 60% score in Run 39).
- **1.64M NPS** measured single-threaded Release throughput (`134,848` nodes to depth 9 in `82 ms` on Apple Silicon).
- **514 Automated Tests Passing:** **489 / 489** C++20 GoogleTest + Lichess integration tests (`ctest`, 9.66s) + **25 / 25** Python analytics telemetry tests (`pytest`).
- **Interactive Browser Lab:** Explore Rookie's 64-bit magic bitboard attack masks and 9-feature continuous tapered evaluation live at **[malikarpit.github.io/rookie-chess-engine](https://malikarpit.github.io/rookie-chess-engine/)**.

---

## Engine Architecture

```mermaid
flowchart TB
    UCI["Universal Chess Interface (src/uci)<br/>stdin/stdout · Hash · Threads · OwnBook · BookPath"] --> SEARCH

    subgraph SEARCH["Adversarial Search Controller (src/search)"]
        direction LR
        PVS["Iterative Deepening + PVS<br/>Aspiration Windows · LMR · RFP · NMP"]
        TT["16B Packed Zobrist TT<br/>Exact / Lower / Upper Bounds"]
        QS["Quiescence + SEE Pruning<br/>MVV-LVA · Killers · History"]
        BOOK["Opening Book<br/>Embedded + Polyglot .bin"]
        PVS <--> TT
        PVS <--> QS
        PVS --- BOOK
    end

    SEARCH --> EVAL["9-Feature Tapered Evaluator (src/eval)<br/>Continuous Phase 0..24 Interpolation<br/>Material · PST · Pawns · King Safety · Mobility"]
    SEARCH --> BOARD["64-Bit Bitboard Core (src/board)<br/>Magic Bitboard Sliding Attacks<br/>Pin-Aware Legal Movegen · Incremental Zobrist"]
    UCI -. "Live Game Stream" .-> DEPLOY["Lichess BOT Adapter &amp; Telemetry<br/>deployment/ · analytics/ (Zero-Dep Python)"]

    classDef uci fill:#1e1b4b,stroke:#818cf8,color:#e0e7ff
    classDef search fill:#0c4a6e,stroke:#38bdf8,color:#e0f2fe
    classDef eval fill:#064e3b,stroke:#34d399,color:#d1fae5
    classDef board fill:#451a03,stroke:#f59e0b,color:#fef3c7
    classDef deploy fill:#1e293b,stroke:#94a3b8,color:#f1f5f9

    class UCI uci
    class PVS,TT,QS,BOOK search
    class EVAL eval
    class BOARD board
    class DEPLOY deploy
```

### Key Subsystems

1. **Board Representation & Move Generation ([`src/board/`](src/board/)):** 64-bit bitboards, precomputed $O(1)$ magic bitboard sliding attacks, pin-aware legal move generation, and incremental Zobrist hashing for TT lookup and 3-fold repetition detection.
2. **Adversarial Search ([`src/search/`](src/search/)):** Negamax with Principal Variation Search (PVS), iterative deepening, aspiration windows, 16-byte packed Zobrist transposition table, Reverse Futility Pruning (RFP), Null Move Pruning (NMP), Late Move Reductions (LMR), Static Exchange Evaluation (SEE) pruning, and quiescence search with MVV-LVA move ordering.
3. **Continuous Tapered Evaluation ([`src/eval/`](src/eval/)):** Strict isolation (`evaluate(const Position&)`) combining 9 features—Material, Piece-Square Tables, Pawn Structure (passed/isolated/doubled), King Safety (shield/storm/open files), Piece Mobility, Rook File Alignment, Bishop Pair, Center Control, and King Tropism—interpolated continuously over remaining non-pawn material ($\text{Phase} \in [0, 24]$):

$$\text{Score} = \frac{(\text{Score}_{\text{MG}} \times \text{Phase}) + (\text{Score}_{\text{EG}} \times (24 - \text{Phase}))}{24}$$

4. **Polyglot Books & Live Telemetry ([`books/`](books/), [`deployment/`](deployment/), [`analytics/`](analytics/)):** Standard Polyglot binary book loader (`books/web_book.bin`), zero-dependency Python Lichess BOT bridge, ACPL/accuracy post-game reports, and interactive local web telemetry dashboard (`analytics/web_dashboard.py`).

---

## Benchmarks & Stockfish Calibration

### 1. Multi-Tier 50-Game Stockfish Verification Matches

| Calibration Tier | Opponent | Result / Score | Calibrated Strength | Reference Log |
| :--- | :--- | :---: | :---: | :--- |
| **Tier 1 (Club)** | Stockfish 2000 | **53.0%** | **~2021 Elo** | [`MASTER_CAMPAIGN_TRACKER.md`](tournament_logs/MASTER_CAMPAIGN_TRACKER.md) |
| **Tier 2 (NM)** | Stockfish 2200 | **61.0%** (`+77.7` Elo, Run 34) | **~2278 Elo** | [`stockfish_2200/`](tournament_logs/stockfish_2200/TOURNAMENT_EVOLUTION_AND_ITERATION_ANALYSIS.md) |
| **Tier 3 (IM)** | Stockfish 2400 | **60.0%** (`20` wins / 50, Run 39) | **~2470 Elo** | [`stockfish_2400/`](tournament_logs/stockfish_2400/TOURNAMENT_EVOLUTION_AND_ITERATION_ANALYSIS.md) |

### 2. Automated Verification & Throughput

| Check | Command | Observed Result |
| :--- | :--- | :--- |
| **C++20 Core + Lichess Integration** | `ctest --test-dir build --output-on-failure` | **489 / 489 passed (100%)** in `9.66s` |
| **Python Analytics Telemetry** | `pytest tests/test_analytics.py -v` | **25 / 25 passed (100%)** in `1.77s` |
| **Single-Threaded Release Search** | `position startpos` → `go depth 9` (Apple Silicon) | **1,644,487 NPS** (`134,848` nodes in `82 ms`) |

---

## UCI Protocol & Measured Throughput

Actual verbatim output from `./build/chess_bot` (Release build):

```text
$ printf "uci\nisready\nposition startpos\ngo depth 9\nquit\n" | ./build/chess_bot
id name Rookie
id author Arpit
option name Hash type spin default 16 min 1 max 1024
option name Threads type spin default 1 min 1 max 2
option name OwnBook type check default true
option name BookPath type string default <empty>
uciok
readyok
info depth 1 score cp 112 nodes 48 time 0 nps 48000 pv e2e4
info depth 5 score cp 79 nodes 10195 time 6 nps 1699166 pv g1f3 d7d5 d2d4 g8f6 b1c3
info depth 7 score cp 65 nodes 37170 time 23 nps 1616086 pv d2d4 b8c6 g1f3 d7d5 b1c3 g8f6 c1f4
info depth 9 score cp 46 nodes 134848 time 82 nps 1644487 pv d2d4 d7d5 b1c3 b8c6 c1f4 e7e6 e2e3 f8d6 g1h3
bestmove d2d4
```

---

## Quick Start

### Prerequisites
- C++20 compiler (`Clang 14+` or `GCC 11+`), `CMake 3.20+`, and optional `Python 3.11+` (`pytest` for analytics tests).

```bash
git clone https://github.com/malikarpit/rookie-chess-engine.git
cd rookie-chess-engine

# 1. Build Release binary & GoogleTest suite
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target chess_bot chess_tests --parallel

# 2. Run all 489 C++20 / integration tests & 25 analytics tests
ctest --test-dir build --output-on-failure
pytest tests/test_analytics.py -v

# 3. Play interactively against Rookie in your terminal
python3 play.py
```

### Deploy to Lichess as an Official BOT
```bash
cp .env.example .env      # Set LICHESS_TOKEN=lip_...
./deployment/launch.sh
```

---

## Engineering Specifications (Source of Truth)

The complete 20-part engineering specification and mathematical derivations live in [`docs/`](docs/):

| Group | Documents |
| :--- | :--- |
| **Foundation** | [`00_PROJECT_CHARTER.md`](docs/00_PROJECT_CHARTER.md) · [`01_PROJECT_REQUIREMENTS.md`](docs/01_PROJECT_REQUIREMENTS.md) · [`02_SCOPE_CONSTRAINTS_AND_ASSUMPTIONS.md`](docs/02_SCOPE_CONSTRAINTS_AND_ASSUMPTIONS.md) · [`03_DESIGN_DECISIONS.md`](docs/03_DESIGN_DECISIONS.md) |
| **Chess Core** | [`04_SYSTEM_ARCHITECTURE.md`](docs/04_SYSTEM_ARCHITECTURE.md) · [`05_DATA_MODEL_AND_POSITION_REPRESENTATION.md`](docs/05_DATA_MODEL_AND_POSITION_REPRESENTATION.md) · [`06_MOVE_REPRESENTATION_AND_MOVE_GENERATION.md`](docs/06_MOVE_REPRESENTATION_AND_MOVE_GENERATION.md) · [`07_MAKE_UNMAKE_FEN_AND_GAME_STATE.md`](docs/07_MAKE_UNMAKE_FEN_AND_GAME_STATE.md) |
| **Search Engine** | [`08_SEARCH_ENGINE_ARCHITECTURE.md`](docs/08_SEARCH_ENGINE_ARCHITECTURE.md) · [`09_NEGAMAX_ALPHA_BETA_AND_ITERATIVE_DEEPENING.md`](docs/09_NEGAMAX_ALPHA_BETA_AND_ITERATIVE_DEEPENING.md) · [`10_QUIESCENCE_TRANSPOSITION_AND_HASHING.md`](docs/10_QUIESCENCE_TRANSPOSITION_AND_HASHING.md) · [`11_MOVE_ORDERING_AND_SEARCH_OPTIMIZATIONS.md`](docs/11_MOVE_ORDERING_AND_SEARCH_OPTIMIZATIONS.md) |
| **Evaluation** | [`12_HEURISTIC_SYSTEM_SPECIFICATION.md`](docs/12_HEURISTIC_SYSTEM_SPECIFICATION.md) · [`13_HEURISTIC_FEATURE_DEFINITIONS.md`](docs/13_HEURISTIC_FEATURE_DEFINITIONS.md) · [`14_GAME_PHASE_AND_TAPERED_EVALUATION.md`](docs/14_GAME_PHASE_AND_TAPERED_EVALUATION.md) · [`15_HEURISTIC_TUNING_AND_EXPERIMENTATION.md`](docs/15_HEURISTIC_TUNING_AND_EXPERIMENTATION.md) |
| **Deployment** | [`16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md`](docs/16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md) · [`17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md`](docs/17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md) · [`18_TESTING_PLAYING_AND_BENCHMARKING_GUIDE.md`](docs/18_TESTING_PLAYING_AND_BENCHMARKING_GUIDE.md) · [`19_OFFICIAL_CHANGES_AND_TUNING_LOG.md`](docs/19_OFFICIAL_CHANGES_AND_TUNING_LOG.md) |

---

## Security, Contributing & License

- **Security & Contributing:** See [`SECURITY.md`](SECURITY.md), [`CONTRIBUTING.md`](CONTRIBUTING.md), [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md), and [`SUPPORT.md`](SUPPORT.md).
- **License:** Released under the [MIT License](LICENSE).
