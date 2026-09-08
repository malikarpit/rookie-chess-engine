# 00 — PROJECT CHARTER

## 1. Document Control

| Field | Value |
|---|---|
| Project | Competitive Chess Bot |
| Working Project Type | Classical AI / Game-Playing Agent |
| Primary Language | C++20 |
| Current ML Usage | None |
| Target Platform | Lichess-based class tournament |
| Primary Deliverable | Working competitive chess bot |
| Documentation Status | Initial architecture baseline |
| Heuristic Status | Designed at system level; implementation to be added later |

---

# 2. Executive Summary

The project is the design and implementation of a competitive chess-playing bot intended to compete against other student-created chess bots in a class tournament. The engine will be written in C++20 and will use classical artificial-intelligence techniques based on adversarial game-tree search rather than machine learning.

The central intelligence pipeline is:

```text
Current Chess Position
        |
        v
Legal Move Generation
        |
        v
Move Ordering
        |
        v
Negamax Search
        |
        v
Alpha-Beta Pruning
        |
        +------------------------------+
        |                              |
        v                              v
Quiescence Search              Transposition Table
        |                              |
        +---------------+--------------+
                        |
                        v
               Custom Evaluation
                  Heuristic
                        |
                        v
                    Best Move
                        |
                        v
                       UCI
                        |
                        v
                     Lichess
```

The project deliberately avoids machine learning in the current version because the machine-learning part of the course has not yet been covered. The architecture nevertheless keeps the evaluation layer sufficiently isolated that more advanced techniques could be investigated later without redesigning the entire engine.

The most important academic requirement is that the bot use a **custom heuristic evaluation function**. The heuristic will therefore not be treated as an incidental implementation detail. It will be a separately documented and separately implemented subsystem whose parameters can be experimented with independently from the search algorithm.

---

# 3. Problem Statement

A chess-playing agent must select moves under a very large combinatorial search space. A legal position can have many candidate moves, and every candidate creates further positions that must be considered. Exhaustively exploring the complete game tree is infeasible.

The system therefore has to solve several interacting problems:

1. Represent chess positions correctly.
2. Generate all and only legal moves.
3. Search candidate move sequences efficiently.
4. Determine when deeper tactical analysis is necessary.
5. Evaluate positions that cannot be searched to terminal game states.
6. Reuse analysis when the same position is reached through different move orders.
7. Operate within practical time limits.
8. Communicate reliably with the tournament infrastructure.

The project addresses these problems through a classical chess-engine architecture.

---

# 4. Project Objectives

## 4.1 Primary Objective

Develop a reliable and competitive chess engine capable of playing complete legal chess games through a UCI-compatible interface and participating in the class tournament environment.

## 4.2 Secondary Objectives

- Demonstrate practical use of adversarial search.
- Demonstrate Minimax through its Negamax formulation.
- Demonstrate Alpha-Beta pruning.
- Demonstrate iterative deepening.
- Demonstrate quiescence search.
- Demonstrate transposition handling with Zobrist hashing.
- Develop a custom chess-position heuristic.
- Provide a measurable method for tuning the heuristic.
- Produce reproducible tests and benchmarks.
- Maintain a modular architecture suitable for future improvements.

## 4.3 Academic Objective

The project should be explainable in a viva or technical review.

A student working on the project should be able to explain:

- Why Negamax was chosen.
- How Alpha-Beta changes the search complexity in practice.
- Why iterative deepening is useful under time limits.
- Why quiescence search is needed.
- How a transposition table works.
- How Zobrist hashing identifies positions.
- How legal move generation differs from pseudo-legal generation.
- How the custom heuristic evaluates non-terminal positions.
- How game phase changes the importance of positional features.
- How experiments are used to tune the evaluator.

---

# 5. Design Philosophy

## 5.1 Correctness before Strength

The engine must first become a correct chess program before optimization is allowed to dominate the design.

A fast engine that occasionally produces illegal moves is not a successful tournament engine.

The implementation order therefore prioritizes:

```text
Chess rules
    ->
Move generation
    ->
Make/unmake
    ->
Perft verification
    ->
Search
    ->
Evaluation
    ->
Optimization
    ->
Tournament integration
```

## 5.2 Search and Evaluation Are Separate Responsibilities

Search answers:

> Which candidate move produces the best result according to the evaluator and future search?

Evaluation answers:

> How favorable is this current position?

Search must not contain pieces of the heuristic scattered through its code.

The intended dependency is:

```text
Search
   |
   | calls
   v
evaluate(Position)
   |
   v
Heuristic implementation
```

not:

```text
Search
 |- material logic
 |- king safety logic
 |- pawn logic
 |- PST logic
 |- mobility logic
```

This separation is important for experimental tuning.

## 5.3 Optimization After Measurement

Performance improvements should be based on benchmarks.

Examples of measurements:

- Nodes searched.
- Nodes per second.
- Average completed depth.
- Transposition-table hit rate.
- Number of Alpha-Beta cutoffs.
- Average move time.
- Tournament game results.

## 5.4 Tunability

Any heuristic value likely to require experimentation should be centralized instead of embedded as a literal throughout the code.

---

# 6. Current Technology Decisions

| Area | Decision |
|---|---|
| Language | C++20 |
| Core search | Negamax |
| Minimax formulation | Zero-sum Negamax |
| Pruning | Alpha-Beta |
| Search scheduling | Iterative deepening |
| Tactical extension | Quiescence search |
| Position hashing | Zobrist hashing |
| Cache | Transposition table |
| Move ordering | TT move + captures + killer/history signals |
| Board representation | Hybrid square representation + bitboards |
| Position evaluation | Custom handcrafted heuristic |
| ML | Not used in current version |
| Phase handling | Continuous phase with linear interpolation |
| Communication | UCI |
| Tournament platform | Lichess |

---

# 7. High-Level System

The system is divided into the following logical layers.

## 7.1 Interface Layer

Responsibilities:

- Read UCI commands.
- Produce UCI responses.
- Handle engine lifecycle.
- Translate external position/move information into engine state.

## 7.2 Chess Core

Responsibilities:

- Represent chess state.
- Generate legal moves.
- Apply moves.
- Undo moves.
- Detect check and terminal states.
- Parse FEN.

## 7.3 Search Engine

Responsibilities:

- Search candidate moves.
- Apply Negamax.
- Perform Alpha-Beta pruning.
- Control iterative deepening.
- Invoke quiescence.
- Consult/store the transposition table.
- Order moves.
- Respect search limits.

## 7.4 Evaluation Layer

Responsibilities:

- Convert a static position into an evaluation score.
- Calculate heuristic features.
- Apply game-phase weighting.
- Return a consistent signed score.

## 7.5 Tournament Adapter

Responsibilities:

- Connect the UCI engine to the selected Lichess mechanism.
- Manage process/configuration details.
- Keep credentials outside source code.

---

# 8. Custom Heuristic Overview

The final evaluator is planned to contain:

1. Material.
2. Opening/endgame Piece-Square Tables.
3. Full legal mobility.
4. Medium-depth king safety.
5. Pawn structure.
6. Extended center control.
7. Development.
8. Piece activity.
9. Passed-pawn evaluation.
10. Continuous game-phase handling.

The complete feature mathematics and exact implementation are intentionally deferred to the dedicated heuristic documents.

**Heuristic implementation: TO BE INCLUDED LATER.**

---

# 9. Search Overview

The search stack is:

```text
Iterative Deepening
        |
        v
Root Search
        |
        v
Negamax + Alpha-Beta
        |
        +--> Transposition Table
        |
        +--> Move Ordering
        |
        +--> Quiescence at tactical leaves
        |
        v
Evaluation
```

Negamax is used because chess is a two-player zero-sum game. If a position has a score of `S` for one side, it has a corresponding score of `-S` from the opponent's perspective.

---

# 10. Success Criteria

The project is considered successful only when all of the following are satisfied:

## Core correctness

- Legal move generation is verified against a perft suite.
- Make/unmake is reversible.
- Special moves work correctly.
- Check, checkmate and stalemate are detected.
- No known illegal move is produced.

## Search

- Engine can complete a search within the requested limit.
- Iterative deepening works.
- Alpha-Beta pruning works.
- Quiescence search terminates safely.
- Transposition table does not corrupt search results.

## Evaluation

- Heuristic is isolated.
- Feature calculations are testable.
- Score conventions are consistent.
- Weights are configurable.
- Phase interpolation behaves continuously.

## Interface

- UCI startup succeeds.
- Position commands are interpreted correctly.
- `go` commands work.
- `bestmove` is valid.
- Engine can complete an end-to-end tournament game.

---

# 11. Risks

| Risk | Impact | Mitigation |
|---|---|---|
| Illegal move generation | Critical | Perft and rule-specific tests |
| Make/unmake corruption | Critical | State restoration tests |
| Search timeout bug | High | Iterative deepening and safe fallback |
| Weak move ordering | Medium | Benchmark and ordering statistics |
| Overweighted heuristic feature | High | A/B/self-play experiments |
| Evaluation double-counting | Medium | Feature isolation and ablation tests |
| Lichess integration failure | High | Local UCI test followed by end-to-end test |
| Excessive complexity | Medium | Implement in controlled phases |

---

# 12. Future Extensions

Possible future improvements include:

- More advanced move-ordering strategies.
- More sophisticated pruning.
- Parallel search.
- Opening knowledge.
- Endgame tablebase support.
- Search extensions.
- Evaluation tuning using larger datasets.
- Machine-learning evaluation once appropriate for the course and assignment.
- Automated parameter optimization.

These are not required for the current design.

---

# 13. Project Completion Definition

The project is not considered complete merely because an executable starts.

A tournament-ready release requires:

```text
Correct chess core
        +
Verified search
        +
Custom heuristic
        +
Stable time management
        +
UCI compatibility
        +
Deployment integration
        +
Regression testing
        +
Documented version
```

The exact tournament release configuration must be frozen and recorded so that experimental versions cannot accidentally replace the intended submission build.
