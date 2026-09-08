# Competitive Chess Bot (C++20)

A high-performance, classical adversarial search chess engine written in C++20 for a class tournament on Lichess.

---

## 1. Architectural Philosophy

- **Classical Adversarial Search**: Negamax search with Alpha-Beta pruning, iterative deepening, quiescence search, Zobrist hashing, and a transposition table.
- **Strict Heuristic Isolation**: Position evaluation is strictly isolated in its own module (`evaluate(const Position&)`), ensuring that the custom heuristic can be modified and tuned independently of the search algorithm.
- **No Machine Learning in Current Version**: Built purely on classical game theory and domain heuristics in accordance with current course scope.
- **Standard Protocol Compliance**: Full UCI (Universal Chess Interface) protocol support for headless testing and seamless integration with Lichess bot bridges.

---

## 2. Documentation Architecture (Source of Truth)

The engine's authoritative design is specified across 18 comprehensive documents in [`docs/`](docs/) plus a standalone briefing:

### Group 1 — Project Foundation
- [`00_PROJECT_CHARTER.md`](docs/00_PROJECT_CHARTER.md) — Executive summary, scope, philosophy, glossary.
- [`01_PROJECT_REQUIREMENTS.md`](docs/01_PROJECT_REQUIREMENTS.md) — Comprehensive functional, non-functional, and interface requirements.
- [`02_SCOPE_CONSTRAINTS_AND_ASSUMPTIONS.md`](docs/02_SCOPE_CONSTRAINTS_AND_ASSUMPTIONS.md) — In-scope, out-of-scope, and operational constraints.
- [`03_DESIGN_DECISIONS.md`](docs/03_DESIGN_DECISIONS.md) — Technical rationale, alternatives considered, and tradeoffs.

### Group 2 — Architecture and Chess Core
- [`04_SYSTEM_ARCHITECTURE.md`](docs/04_SYSTEM_ARCHITECTURE.md) — Component architecture, data/control flow, lifecycles.
- [`05_DATA_MODEL_AND_POSITION_REPRESENTATION.md`](docs/05_DATA_MODEL_AND_POSITION_REPRESENTATION.md) — Square indexing, bitboards, board invariants.
- [`06_MOVE_REPRESENTATION_AND_MOVE_GENERATION.md`](docs/06_MOVE_REPRESENTATION_AND_MOVE_GENERATION.md) — Move encoding, legal generation, ray attacks, pins/checks.
- [`07_MAKE_UNMAKE_FEN_AND_GAME_STATE.md`](docs/07_MAKE_UNMAKE_FEN_AND_GAME_STATE.md) — State transitions, undo stack, FEN parsing and serialization.

### Group 3 — Search Engine
- [`08_SEARCH_ENGINE_ARCHITECTURE.md`](docs/08_SEARCH_ENGINE_ARCHITECTURE.md) — Search controller and overall search subsystem design.
- [`09_NEGAMAX_ALPHA_BETA_AND_ITERATIVE_DEEPENING.md`](docs/09_NEGAMAX_ALPHA_BETA_AND_ITERATIVE_DEEPENING.md) — Mathematical foundations, cutoffs, mate scores.
- [`10_QUIESCENCE_TRANSPOSITION_AND_HASHING.md`](docs/10_QUIESCENCE_TRANSPOSITION_AND_HASHING.md) — Tactical stabilization, Zobrist keys, TT replacement policies.
- [`11_MOVE_ORDERING_AND_SEARCH_OPTIMIZATIONS.md`](docs/11_MOVE_ORDERING_AND_SEARCH_OPTIMIZATIONS.md) — MVV-LVA, killer moves, history heuristic, pruning.

### Group 4 — Heuristic System
- [`12_HEURISTIC_SYSTEM_SPECIFICATION.md`](docs/12_HEURISTIC_SYSTEM_SPECIFICATION.md) — Feature extraction, normalization, scoring conventions.
- [`13_HEURISTIC_FEATURE_DEFINITIONS.md`](docs/13_HEURISTIC_FEATURE_DEFINITIONS.md) — Detailed formulas for material, PSTs, mobility, king safety, center, etc.
- [`14_GAME_PHASE_AND_TAPERED_EVALUATION.md`](docs/14_GAME_PHASE_AND_TAPERED_EVALUATION.md) — Non-pawn material weighting, continuous phase calculation, linear interpolation.
- [`15_HEURISTIC_TUNING_AND_EXPERIMENTATION.md`](docs/15_HEURISTIC_TUNING_AND_EXPERIMENTATION.md) — Parameter sweeps, self-play testing, A/B match methodology.

### Group 5 — Interfaces, Testing and Deployment
- [`16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md`](docs/16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md) — UCI protocol commands, Lichess bridge, deployment ops.
- [`17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md`](docs/17_DEVELOPMENT_ROADMAP_AND_RELEASE_PROCESS.md) — Milestones (v0.1 to v1.0), exit gates, verification suites.
- [`18_TESTING_PLAYING_AND_BENCHMARKING_GUIDE.md`](docs/18_TESTING_PLAYING_AND_BENCHMARKING_GUIDE.md) — Operating guide for human play, self-play, Stockfish Elo benchmarking, and Lichess bot matchmaking.
- [`19_OFFICIAL_CHANGES_AND_TUNING_LOG.md`](docs/19_OFFICIAL_CHANGES_AND_TUNING_LOG.md) — Official engineering register tracking all architectural, algorithmic, and parameter changes from inception.

### Standalone Context Briefing
- [`heuristic/HEURISTIC_AI_BRIEF.md`](heuristic/HEURISTIC_AI_BRIEF.md) — Portable briefing package for AI-assisted heuristic exploration.

---

## 3. Directory Layout

```text
chess bot/
├── README.md                          <- Project overview and documentation index
├── docs/                              <- Authoritative 18-part technical specification
│   ├── 00_PROJECT_CHARTER.md
│   ├── 01_PROJECT_REQUIREMENTS.md
│   ├── 02_SCOPE_CONSTRAINTS_AND_ASSUMPTIONS.md
│   ├── 03_DESIGN_DECISIONS.md
│   └── ... (04-17 to follow)
├── reference/                         <- Historical specifications and design guides
│   ├── FINAL_PROJECT_DOCUMENTATION.md
│   ├── HEURISTIC_DESIGN_GUIDE.md
│   └── IMPLEMENTATION_NOTES.md
└── src/                               <- Engine implementation (C++20)
```
