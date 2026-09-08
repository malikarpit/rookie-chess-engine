# Custom Chess Bot — Final Project Documentation (Core Specification)

## 1. Abstract

This project develops a custom chess-playing engine in C++20 for a classroom tournament in which student-created bots compete through Lichess. The engine is deliberately implemented as a classical adversarial-search system rather than a machine-learning system because the machine-learning portion of the course has not yet begun.

The bot uses Negamax search with Alpha-Beta pruning, iterative deepening, quiescence search, Zobrist hashing, a transposition table, move ordering, and time management. A custom heuristic position-evaluation function will provide the static assessment of positions. The heuristic is intentionally isolated in its own module so it can be independently designed, tested, and tuned.

## 2. Objectives

The project aims to:

- Produce a legal and reliable chess-playing program.
- Search significantly deeper than naive minimax through Alpha-Beta pruning and engine optimizations.
- Make decisions using a custom, explainable heuristic created by the students.
- Keep the evaluator modular so weights/features can be changed without rewriting the search engine.
- Support standard UCI communication for integration with a Lichess-compatible bot layer.
- Measure engine improvements through correctness tests, benchmarks, and self-play.

## 3. Scope

### Included

- C++20 implementation
- Chess position representation
- FEN input
- Legal move generation
- Make/unmake move
- Check, checkmate and stalemate detection
- Castling, en passant and promotion
- Perft validation
- Negamax
- Alpha-Beta pruning
- Iterative deepening
- Quiescence search
- Zobrist hashing
- Transposition table
- Move ordering
- Killer/history heuristics
- Time management
- UCI protocol
- Custom heuristic evaluator

### Not included in the current version

- Machine learning
- Neural networks
- External engine as the decision maker
- Mandatory external opening book
- Mandatory endgame tablebases

The latter may be investigated only after checking tournament/assignment rules.

## 4. System Architecture

```text
                 +-----------------------------+
                 |        Lichess / UCI       |
                 +--------------+--------------+
                                |
                                v
                 +-----------------------------+
                 |         UCI Interface        |
                 +--------------+--------------+
                                |
                                v
                 +-----------------------------+
                 |        Search Engine         |
                 |                             |
                 | Iterative Deepening         |
                 | Negamax                     |
                 | Alpha-Beta                  |
                 | Quiescence                  |
                 | Move Ordering               |
                 | Transposition Table         |
                 +--------------+--------------+
                                |
                                v
                 +-----------------------------+
                 |     Position / Board Core     |
                 +--------------+--------------+
                                |
                                v
                 +-----------------------------+
                 |       Custom Heuristic        |
                 |       (separate module)       |
                 +-----------------------------+
                                |
                                v
                         Selected Best Move
```

## 5. Algorithm Selection

### 5.1 Minimax family

Chess is a two-player zero-sum game, making minimax a natural starting point. However, a direct MAX/MIN implementation is unnecessarily repetitive.

The engine therefore uses the **Negamax formulation of Minimax**.

### 5.2 Negamax

For a zero-sum game:

```text
score(position, side) = -score(position, opponent)
```

This lets the same recursive routine represent both players.

### 5.3 Alpha-Beta pruning

Alpha-Beta keeps lower and upper bounds on the result and skips branches that cannot change the final decision. This dramatically reduces unnecessary search.

### 5.4 Iterative deepening

The engine searches increasing depths until the allocated time is reached. The best move from the last fully completed iteration is retained.

This is important for online/tournament play because the engine must return a legal move before its clock expires.

### 5.5 Quiescence search

Normal search can stop in the middle of a tactical sequence. Quiescence extends tactical positions through forcing moves before calling the static evaluator, reducing horizon-effect errors.

### 5.6 Transposition table and Zobrist hashing

Different move sequences can lead to the same chess position. Zobrist hashing produces a compact position key and the transposition table stores search information so repeated work can be avoided.

### 5.7 Move ordering

Strong candidate moves are searched first. The planned order is:

1. Transposition-table move
2. Promotions and strong captures
3. Killer moves
4. History-heuristic moves
5. Remaining quiet moves

Better move ordering directly improves Alpha-Beta pruning efficiency.

## 6. Custom Heuristic Design

The evaluator is deliberately separate from the search code.

### Interface

```cpp
int evaluate(const Position& position);
```

### Planned feature families

The project expects to consider:

- Material balance
- Piece-square positioning
- Mobility
- King safety
- Pawn structure
- Center control
- Development
- Piece activity
- Passed-pawn strength
- Game-phase awareness

### Important project rule

**The exact heuristic formula and final weights are not part of this document yet.**

**TO BE INCLUDED LATER:** final custom heuristic, mathematical formulation, weights, game-phase rules, feature tests, and tuning results.

The complete standalone design brief for this work is in `docs/HEURISTIC_DESIGN_GUIDE.md`.

## 7. Module and Data Flow

### Position -> Search

The board module provides a position containing the complete game state.

### Search -> Board

The search asks the board module to generate legal moves and to make/unmake moves while exploring the tree.

### Search -> Heuristic

At leaf/stable positions, search calls the evaluator:

```text
Search node
   |
   +--> depth exhausted?
   |       |
   |      yes
   |       v
   |   quiescence / static evaluation
   |       |
   |       v
   |   heuristic::evaluate(position)
   |
   +--> no: generate/order/search children
```

### Search -> UCI

The UCI module receives search limits, invokes the engine, and returns `bestmove`.

## 8. File-Level Design

```text
src/
├── main.cpp
├── board/
│   ├── board.hpp
│   └── board.cpp
├── engine/
│   ├── search.hpp
│   ├── search.cpp
│   ├── heuristic.hpp
│   └── heuristic.cpp
└── uci/
    ├── uci.hpp       # planned
    └── uci.cpp       # planned
```

### `heuristic.hpp`

Exposes only the evaluation API. Other modules do not need to know the internal features or weights.

### `heuristic.cpp`

Contains all custom evaluation logic. This is the only module that should need substantial changes while experimenting with heuristic design.

### `search.cpp`

Contains search logic and uses `evaluate(position)` without knowing how the score is constructed.

This separation protects the engine from accidental coupling.

## 9. Correctness Strategy

The most important rule is: **a fast incorrect chess engine is still a bad chess engine.**

Testing starts with move generation, not with tournament games.

### Perft

Perft counts legal move-tree nodes at known depths. The implementation should be compared against trusted perft results for standard positions.

For example, the initial position should produce:

```text
Depth 1 = 20
Depth 2 = 400
Depth 3 = 8,902
Depth 4 = 197,281
```

Any mismatch requires investigation before continuing to search optimization.

## 10. Performance Strategy

Optimization order:

```text
Correctness
   ↓
Efficient move generation
   ↓
Alpha-Beta
   ↓
Iterative deepening
   ↓
Quiescence
   ↓
Transposition table
   ↓
Move ordering
   ↓
Profiling / low-level optimization
```

Do not add complicated optimizations before measuring actual bottlenecks.

## 11. Time Management

The engine must adapt its search to the available clock.

The UCI `go` command can provide remaining time and increment. The time manager should calculate a safe per-move budget and stop the search cleanly when that budget is nearly exhausted.

Iterative deepening is essential because it leaves a completed previous result available whenever the current deeper iteration cannot finish.

## 12. UCI Design

The engine will support the standard commands required for normal UCI operation, including:

```text
uci
isready
ucinewgame
position startpos
position fen <FEN>
go ...
stop
quit
```

The engine returns:

```text
bestmove <move>
```

The UCI protocol layer should not contain chess evaluation logic.

## 13. Tournament Integration

The engine should run as a standalone executable that a Lichess-compatible bridge/client can launch. The bridge handles online communication; the engine only needs to understand UCI.

Keeping these layers separate provides two benefits:

1. The same engine can be tested locally with any UCI GUI.
2. Online integration bugs cannot directly corrupt search/evaluation code.

## 14. Experimental Methodology

The project should track engine versions.

Example:

```text
v0.1  Board + legal moves
v0.2  Negamax
v0.3  Alpha-Beta
v0.4  Iterative Deepening
v0.5  Quiescence
v0.6  TT + Zobrist
v0.7  Move ordering
v0.8  Custom heuristic v1
v0.9  Heuristic tuning
v1.0  Tournament build
```

For each meaningful version, record:

- Search depth
- Nodes per second
- Average move time
- Wins/losses/draws against previous version
- Bugs found
- Heuristic changes

## 15. Risk Management

### Risk: illegal moves

Mitigation: exhaustive move-generation/perft tests and UCI regression tests.

### Risk: engine times out

Mitigation: iterative deepening, safe time buffers, and explicit stop handling.

### Risk: heuristic is strong but too slow

Mitigation: benchmark evaluator calls and remove expensive features that do not justify their cost.

### Risk: Alpha-Beta appears weak

Mitigation: improve move ordering, transposition table, and search extensions before blindly increasing depth.

### Risk: heuristic changes break search

Mitigation: keep evaluator isolated behind a stable function interface and maintain regression positions.

## 16. Future Enhancements

Only after the tournament-ready core is stable, possible enhancements include:

- Better late-game logic
- More advanced pruning/search extensions
- Parallel root search if permitted
- Small custom opening book if allowed
- Endgame tablebases if permitted
- More extensive automated parameter tuning
- ML-based evaluation after the course reaches the ML portion

## 17. Final Deliverables

The final project should contain:

1. C++20 source code
2. CMake build system
3. UCI-compatible executable
4. Perft/correctness test suite
5. Benchmark/self-play tooling
6. Custom heuristic implementation in a separate file/module
7. Final heuristic design and tuning record
8. Project report/presentation

## 18. Summary

The selected design is a classical competitive chess engine:

```text
C++20
  |
  +-- Board / Move Generation
  |
  +-- Negamax
  |      |
  |      +-- Alpha-Beta
  |      +-- Iterative Deepening
  |      +-- Quiescence
  |      +-- Move Ordering
  |      +-- Transposition Table
  |
  +-- Custom Heuristic (separate module)
  |
  +-- UCI
  |
  +-- Lichess-compatible integration
```

The architecture intentionally makes the heuristic the only major unfinished intelligence component. This allows the team to iterate rapidly on evaluation design while keeping the rest of the engine stable.
