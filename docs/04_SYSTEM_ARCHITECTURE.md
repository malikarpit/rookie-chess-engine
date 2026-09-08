# 04 — SYSTEM ARCHITECTURE

## 1. Purpose

This document defines the internal architecture of the Competitive Chess Bot.

The architecture is deliberately modular. The system must be able to evolve from a correct educational chess engine into a competitive tournament engine without forcing unrelated components to become tightly coupled.

---

# 2. Architectural Principles

## 2.1 Single Responsibility

Each major component owns one category of work.

```text
UCI
  -> communication

Game Controller
  -> engine lifecycle/search orchestration

Chess Core
  -> legal chess state and rules

Search
  -> adversarial decision making

Evaluation
  -> static position scoring

Hashing
  -> position identity

Transposition Table
  -> cached search information

Time Manager
  -> search budget

Tournament Adapter
  -> external platform communication
```

## 2.2 Dependency Direction

The intended dependency direction is:

```text
External Interface
       |
       v
Engine Controller
       |
       +-------------------+
       |                   |
       v                   v
     Search             Position
       |                   |
       |             Move Generation
       |                   |
       +---------+---------+
                 |
                 v
             Evaluation
```

Search may request information from the chess core and evaluator. The evaluator must not call the search engine.

## 2.3 Hot Path Awareness

Search can invoke core operations millions of times.

The following belong to the hot path:

- make move,
- unmake move,
- attack detection,
- move generation,
- hash updates,
- evaluation,
- transposition lookup.

These components should avoid unnecessary allocations and expensive abstractions.

---

# 3. Logical Architecture

```text
+-------------------------------------------------------------+
|                    TOURNAMENT / UCI                         |
+-----------------------------+-------------------------------+
                              |
                              v
+-------------------------------------------------------------+
|                    ENGINE CONTROLLER                        |
|  - current position                                         |
|  - search request                                             |
|  - time limits                                                |
|  - lifecycle                                                   |
+-----------------------------+-------------------------------+
                              |
                              v
+-------------------------------------------------------------+
|                       SEARCH ENGINE                         |
|                                                             |
|  Iterative Deepening                                        |
|        |                                                    |
|        v                                                    |
|  Negamax + Alpha-Beta                                       |
|        |                                                    |
|  +-----+-----------+------------------+                     |
|  |                 |                  |                     |
|  v                 v                  v                     |
| Quiescence      Move Ordering     Transposition Table       |
+--+-----------------+------------------+---------------------+
   |                 |                  |
   +-----------------+------------------+
                     |
                     v
+-------------------------------------------------------------+
|                       CHESS CORE                            |
|                                                             |
| Position | Move | Move Generator | Make/Unmake | Attacks   |
+-----------------------------+-------------------------------+
                              |
                              v
+-------------------------------------------------------------+
|                 CUSTOM HEURISTIC                            |
|                                                             |
| Material | PST | Mobility | King Safety | Pawn Structure  |
| Center | Development | Activity | Passed Pawns | Phase     |
+-------------------------------------------------------------+
```

---

# 4. Runtime Data Flow

## 4.1 Startup

```text
process starts
    ->
initialize constants/tables
    ->
initialize Zobrist keys
    ->
initialize search structures
    ->
enter UCI command loop
```

## 4.2 New position

```text
UCI position command
    ->
parse startpos/FEN
    ->
create Position
    ->
apply supplied moves
    ->
verify state
```

## 4.3 Search request

```text
go
 ->
construct SearchLimits
 ->
initialize timer
 ->
iterative deepening
 ->
search
 ->
return best legal move
 ->
bestmove
```

## 4.4 Move application

```text
make(move)
  ->
update piece placement
  ->
update occupancy
  ->
update special-state fields
  ->
update hash
  ->
update reversible history
```

---

# 5. Core Module Contracts

## 5.1 Position

### Inputs
- Initial position information.
- Legal moves applied by the caller.

### Outputs
- Current board state.
- State required for legal move generation/evaluation.

### Owns
- Chess state.

### Does not own
- Search strategy.
- UCI parsing.
- Evaluation weights.

---

## 5.2 Move Generator

### Inputs
- Position.

### Outputs
- Pseudo-legal and/or legal Move objects according to the requested API.

### Owns
- Rules for movement.
- Legality filtering.

### Does not own
- Search.
- Position evaluation.

---

## 5.3 Search

### Inputs
- Position.
- Search limits.
- Evaluation interface.
- Search structures.

### Outputs
- Best move.
- Optional search statistics.

### Owns
- Tree traversal.
- Alpha/Beta state.
- Search depth.
- Search termination.

### Does not own
- Chess rules.
- Heuristic feature formulas.

---

## 5.4 Heuristic

### Inputs
- Position.

### Outputs
- Static score.

### Owns
- Feature extraction.
- Feature weights.
- Phase interpolation.

### Does not own
- Search tree.
- Move selection.

---

## 5.5 Zobrist

### Inputs
- Position changes.

### Outputs
- 64-bit position key.

### Owns
- Hash key generation/update.

---

## 5.6 Transposition Table

### Inputs
- Hash key.
- Search depth.
- Score.
- Bound.
- Best move.

### Outputs
- Cached entry or miss.

### Owns
- Entry storage/retrieval.

---

# 6. Source-Level Organization

Recommended structure:

```text
src/
├── main.cpp
│
├── core/
│   ├── types.hpp
│   ├── constants.hpp
│   └── assertions.hpp
│
├── board/
│   ├── position.hpp
│   ├── position.cpp
│   ├── board.hpp
│   └── board.cpp
│
├── move/
│   ├── move.hpp
│   ├── move.cpp
│   ├── move_generator.hpp
│   └── move_generator.cpp
│
├── attack/
│   ├── attacks.hpp
│   └── attacks.cpp
│
├── hash/
│   ├── zobrist.hpp
│   └── zobrist.cpp
│
├── tt/
│   ├── transposition_table.hpp
│   └── transposition_table.cpp
│
├── search/
│   ├── search.hpp
│   ├── search.cpp
│   ├── quiescence.cpp
│   ├── move_ordering.cpp
│   └── time_manager.cpp
│
├── evaluation/
│   ├── heuristic.hpp
│   └── heuristic.cpp
│
└── uci/
    ├── uci.hpp
    └── uci.cpp
```

Names may be adjusted during implementation, but responsibilities should remain stable.

---

# 7. Interface Boundaries

## Search → Core

Search requires:

- legal move generation,
- make,
- unmake,
- check/terminal status,
- hash access.

## Search → Evaluator

Search requires only:

```cpp
Score evaluate(const Position& position);
```

Optional future extensions can expose specialized search-aware evaluation methods, but the first contract should remain simple.

## UCI → Engine

UCI should supply:

- new game,
- position,
- search limits,
- stop,
- quit.

---

# 8. State Ownership

A key rule:

> Every mutable state variable must have one clear owner.

For example:

```text
Position owns:
- board state
- side to move
- castling
- en passant
- clocks
- position hash

Search owns:
- alpha/beta values
- depth state
- principal variation
- search statistics
- timer

TT owns:
- cached entries
```

Duplicated state should be minimized.

---

# 9. Error Handling Philosophy

## Fatal correctness errors

Examples:

- impossible board representation,
- corrupted make/unmake state,
- invalid internal invariant.

Development builds should assert aggressively.

## Recoverable interface errors

Examples:

- unsupported UCI option,
- malformed command,
- invalid user-supplied FEN during testing.

These should be handled without corrupting engine state.

---

# 10. Build Configurations

Recommended:

```text
Debug
- assertions
- diagnostics
- perft instrumentation
- sanitizers where supported

Release
- optimization
- reduced diagnostics
- tournament configuration
```

The tournament build should be traceable to a commit/tag/version.

---

# 11. Invariants

Important invariants include:

- Exactly one king of each color exists in a valid playable position.
- Occupancy bitboards agree with piece placement.
- Side to move is valid.
- Castling rights are represented consistently.
- En-passant state is either absent or valid according to the loaded position.
- Zobrist key matches the represented state.
- After `make(move); unmake(move)`, all state is identical.

---

# 12. Architectural Non-Goals

This architecture does not attempt to:

- implement a neural network,
- build a cloud chess service,
- replace Lichess,
- provide a graphical chess interface,
- use an external engine as the decision maker.

---

# 13. Future Evolution

The architecture should allow:

```text
Current evaluator
        |
        +--> improved handcrafted evaluator
        |
        +--> experimentally tuned evaluator
        |
        +--> future ML evaluator
```

without forcing changes to the search algorithm.

That is the main reason the evaluation boundary is explicit.
