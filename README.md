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

**[Interactive Bitboard & Eval Lab](https://malikarpit.github.io/rookie-chess-engine/)** &nbsp;&bull;&nbsp; **[Architecture](#engine-architecture)** &nbsp;&bull;&nbsp; **[Repeated Evidence &amp; Elo](#benchmarks--repeated-empirical-evidence)** &nbsp;&bull;&nbsp; **[UCI Throughput](#uci-protocol--measured-throughput)** &nbsp;&bull;&nbsp; **[Phase II: ML / NNUE](#next-phase-hybrid-neural-evaluation-nnue)** &nbsp;&bull;&nbsp; **[Quick Start](#quick-start)**

</div>

---

## Why Rookie?

**Rookie** is built from first principles in modern **C++20** with zero neural networks and zero external runtime dependencies—every search cutoff, Static Exchange Evaluation (SEE) threshold, and positional evaluation term is mathematically transparent, deterministic, and unit-tested.

- **Repeatable ~2440–2470 Elo (4,220+ Calibrated Games):** Not a single outlier run—**21 of the final 24** standardized 50-game matches vs. Stockfish 2400 scored **≥ 50.0%** (with **9 independent runs ≥ 55.0%**, peaking at **60.0% / ~2470 Elo** in Runs 34 & 39), backed by **70.0% (`11W–3L–6D`)** across two full-PGN 60s real-time clock matches.
- **1.25M – 3.16M NPS** measured single-threaded Release throughput across canonical tactical, opening, and endgame positions (`1.64M NPS` at Depth 9 startpos; `3.16M NPS` in Rook & Pawn endgames on Apple Silicon).
- **514 Automated Tests Passing on Every Commit:** **489 / 489** C++20 GoogleTest + UCI/Lichess integration tests (`ctest`, 9.66s) + **25 / 25** Python analytics telemetry tests (`pytest`) verified across Ubuntu & macOS CI.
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

## Benchmarks & Repeated Empirical Evidence

Rookie's playing strength is backed by **84 standardized 50-game matches (4,200 games)** across three progressive Stockfish strength tiers plus **20 full-PGN real-time 60s clock games**, rather than a single cherry-picked benchmark.

### 1. Multi-Tier Stockfish Progression (4,200+ Fixed-Time Games)

| Calibration Tier | Opponent | Campaign Scope | Milestone & Peak Results | Calibrated Elo | Full Audit Log |
| :--- | :--- | :---: | :--- | :---: | :--- |
| **Tier 1 (Club)** | Stockfish 2000 | 50 games | Run 01: `21W – 18L – 11D` (**53.0%**, `+20.9 Elo`) | **~2021 Elo** | [`MASTER_CAMPAIGN_TRACKER.md`](tournament_logs/MASTER_CAMPAIGN_TRACKER.md) |
| **Tier 2 (NM)** | Stockfish 2200 | 34 runs (`1,700` games) | Run 23: `16W – 13L – 21D` (**53.0%**) → Run 34 Peak: `20W – 9L – 21D` (**61.0%**, White `72.0%`, Black `50.0%`) | **~2278 Elo** | [`stockfish_2200/`](tournament_logs/stockfish_2200/TOURNAMENT_EVOLUTION_AND_ITERATION_ANALYSIS.md) |
| **Tier 3 (IM)** | Stockfish 2400 | 50 runs (`2,500` games) | **21 of final 24 runs ≥ 50.0%** · **9 runs ≥ 55.0%** · Peak: `60.0%` (Runs 34 & 39) | **~2470 Elo** | [`stockfish_2400/`](tournament_logs/stockfish_2400/TOURNAMENT_EVOLUTION_AND_ITERATION_ANALYSIS.md) |

### 2. Repeated Winning Consistency vs. Stockfish 2400 (50 Games Each)

To confirm stability across independent tuning iterations (not variance luck), here are **9 distinct 50-game matches** where Rookie scored **55.0%–60.0%** against `Stockfish UCI_Elo=2400`:

| SF 2400 Run | W – L – D | Score | Elo Delta | Calibrated Elo | Engineering Milestone Verified |
| :---: | :---: | :---: | :---: | :---: | :--- |
| **Run 09** | `17W – 11L – 22D` | **56.0%** | `+41.9` | **~2442** | First decisive SF 2400 breakout (White `70.0%`) |
| **Run 16** | `12W – 6L – 32D` | **56.0%** | `+41.9` | **~2442** | Reverse Futility Pruning (38–56% leaf-node reduction, only 6 losses) |
| **Run 28** | `13W – 5L – 32D` | **58.0%** | `+56.1` | **~2456** | All-time lowest loss count (`5L / 50`); balanced `58%` White & `58%` Black |
| **Run 34** | `18W – 8L – 24D` | **60.0%** | `+70.4` | **~2470** | `+10` net wins across paired ECO repertoire |
| **Run 39** | `20W – 10L – 20D` | **60.0%** | `+70.4` | **~2470** | All-time single-match win record (**20 wins** vs. SF 2400) |
| **Run 43** | `13W – 7L – 30D` | **56.0%** | `+41.9` | **~2442** | Endgame king activity & passed-pawn conversion stability |
| **Run 45** | `16W – 7L – 27D` | **59.0%** | `+63.2` | **~2463** | `+9` net wins with tightened search stability |
| **Run 48** | `18W – 13L – 19D` | **55.0%** | `+34.9` | **~2435** | High-tempo tactical conversion (`+5` net wins) |
| **Run 50** | `15W – 9L – 26D` | **56.0%** | `+41.9` | **~2442** | Finalized SF 2400 baseline (Black `54.0%`, `+6` net wins) |

### 3. Real-Time 60s Clock Verification (Full Move-by-Move PGNs in Repo)

Beyond fixed `100 ms/move` benchmarks, Rookie was validated under full-game **60s real-time clock management** (`T_soft` / `T_hard` elastic budgeting) against Stockfish 2400—with every move committed as inspectable PGNs:

| Real-Time 60s Match | W – L – D | Score | Elo Delta | Calibrated Elo | Committed PGN & Report |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **60s Clock Set 1** (`10 games`) | `4W – 2L – 4D` | **60.0%** | `+70.4` | **~2470** | [`match_10g_60s.md`](tournament_logs/realtime_eval_60s/match_10g_60s.md) · [`.pgn`](tournament_logs/realtime_eval_60s/match_10g_60s.pgn) |
| **60s Clock Set 2** (`10 games`) | `7W – 1L – 2D` | **80.0%** | `+240.8` | **~2641** | [`match_10g_60s_run2.md`](tournament_logs/realtime_eval_60s/match_10g_60s_run2.md) · [`.pgn`](tournament_logs/realtime_eval_60s/match_10g_60s_run2.pgn) |
| **Combined Real-Time Total** (`20 games`) | **`11W – 3L – 6D`** | **70.0%** | **`+147.3`** | **~2547** | Full alternating-color ECO suite (`startpos`, Open, Sicilian, French, Caro-Kann) |

### 4. Multi-Position Release Search Throughput & Automated Verification

Measured single-threaded on `./build/chess_bot` (`-O3` Release build, Apple Silicon):

| Benchmark Position / Suite | Command / Depth | Nodes / Tests | Elapsed | Throughput / Result |
| :--- | :--- | :---: | :---: | :---: |
| **Startpos (Opening)** | `position startpos` → `go depth 8` | `88,791` nodes | `52 ms` | **`1,707,519 NPS`** (`d2d4`) |
| **Startpos (Opening)** | `position startpos` → `go depth 9` | `134,848` nodes | `82 ms` | **`1,644,487 NPS`** (`d2d4`) |
| **Kiwipete (Sharp Tactical Middlegame)** | Perft Pos 2 FEN → `go depth 8` | `186,434` nodes | `149 ms` | **`1,251,234 NPS`** (`e2a6`) |
| **Italian Middlegame (Tactical Pin)** | `r1bqk2r/...` → `go depth 8` | `32,581` nodes | `20 ms` | **`1,629,050 NPS`** (`c4e6`) |
| **Rook & Pawn Endgame (Perft Pos 3)** | `8/2p5/3p4/...` → `go depth 8` | `12,645` nodes | `4 ms` | **`3,161,250 NPS`** (`b4f4`) |
| **C++20 Core + Lichess Integration** | `ctest --test-dir build --output-on-failure` | **489 / 489** | `9.66 s` | **100% PASS** (Ubuntu & macOS CI) |
| **Python Analytics Telemetry** | `pytest tests/test_analytics.py -v` | **25 / 25** | `1.77 s` | **100% PASS** (Ubuntu & macOS CI) |

### What Backs These Results? (Audit Trail & Reproducibility)

- **Controlled Match Harness:** Every 50-game tier run uses identical fixed conditions—`Stockfish UCI_LimitStrength=true`, `100 ms/move`, `64 MB` Hash, and **paired alternating-color openings** across 10+ ECO families (Sicilian, French, Caro-Kann, Ruy Lopez, Italian, QGD, Slav, Grünfeld, English, Reti)—so neither engine benefits from color bias or opening memorization.
- **Full Transparency on Failed Experiments:** Regressions and reverted patches (e.g., hard SEE pruning causing tactical blind spots in Run 05, or over-aggressive LMR/futility margins in SF 2400) are documented honestly in [`MASTER_CAMPAIGN_TRACKER.md`](tournament_logs/MASTER_CAMPAIGN_TRACKER.md) and [`STRATEGIC_PIVOT_RUN51_TO_RUN52.md`](tournament_logs/STRATEGIC_PIVOT_RUN51_TO_RUN52.md).
- **Verifiable Move Records & CI Gates:** Complete move-by-move PGN transcripts for both real-time 60s matches are tracked in [`tournament_logs/realtime_eval_60s/`](tournament_logs/realtime_eval_60s/), and GitHub Actions compiles and verifies all **514 tests + a live Release UCI benchmark** on both Ubuntu and macOS on every push.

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

## Next Phase: Hybrid Neural Evaluation (NNUE)

Phase I established a deterministic, ~2470 Elo classical baseline where every search reduction and heuristic weight is auditable. Having mapped the ceiling of hand-crafted linear evaluation in [`STRATEGIC_PIVOT_RUN51_TO_RUN52.md`](tournament_logs/STRATEGIC_PIVOT_RUN51_TO_RUN52.md), **Phase II** introduces **machine learning directly into the leaf evaluator** without surrendering million-NPS search speed:

- **Sparse HalfKP-Style Input Embeddings & Incremental Accumulators:** Replace hand-tuned positional terms with a lightweight **NNUE (Efficiently Updatable Neural Network)** whose first-layer accumulator updates incrementally inside `make_move` / `unmake_move`, avoiding full feature recomputation at leaf nodes.
- **Quantized Integer SIMD Inference (`int16` / `int8`):** Run the shallow clipped-ReLU (`SCReLU`) feed-forward head in quantized integer arithmetic via native SIMD intrinsics (NEON / AVX2), keeping inference inside L1 cache with zero external deep-learning runtime dependencies.
- **Quiet-Position Self-Play Distillation & Logistic Optimization:** Generate a filtered self-play training corpus (excluding tactically unstable frames via quiescence gating) and optimize network weights against blended game-outcome and deep-search targets using logistic cross-entropy loss—retaining the Phase I classical evaluator as a strict regression and ablation baseline.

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
