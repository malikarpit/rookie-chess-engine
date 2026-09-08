# 17 — DEVELOPMENT ROADMAP AND RELEASE PROCESS

## 1. Purpose

This document is the master development plan for turning the architecture into a tournament-ready engine.

The project uses gated development.

A later phase should not be treated as stable until the preceding phase satisfies its exit criteria.

---

# 2. Development Philosophy

The engine should be developed in this order:

```text
Correctness
    ->
Core functionality
    ->
Baseline search
    ->
Search optimization
    ->
Heuristic
    ->
Integration
    ->
Experimentation
    ->
Tournament release
```

This prevents debugging many interacting subsystems simultaneously.

---

# 3. Phase 0 — Specification

## Objectives

Freeze:

- architecture,
- module responsibilities,
- interfaces,
- score convention,
- project scope.

## Deliverables

- project charter,
- requirements,
- architecture,
- design decisions,
- heuristic design specification.

## Exit criteria

Every major subsystem has an owner and interface.

---

# 4. Phase 1 — Types and Constants

Implement:

- Color
- Piece
- PieceType
- Square
- Bitboard
- Move foundation
- common constants

## Tests

- color inversion,
- square conversion,
- bitboard basics,
- piece classification.

## Exit

Core types compile and pass unit tests.

---

# 5. Phase 2 — Position Representation

Implement:

- board array,
- bitboards,
- occupancy,
- side to move,
- castling,
- en passant,
- clocks,
- state stack,
- hash placeholder if needed.

## Tests

Initial-position construction and internal consistency.

## Exit

Debug board matches expected initial position.

---

# 6. Phase 3 — Attack Generation

Implement:

- pawn attacks,
- knight attacks,
- king attacks,
- bishop rays,
- rook rays,
- queen attacks.

## Tests

Known attack-map positions.

## Exit

Attack detection is reliable.

---

# 7. Phase 4 — Move Generation

Implement all legal rules.

Recommended progression:

```text
pawns
knights
bishops
rooks
queens
king
captures
promotions
en passant
castling
legality filtering
```

## Exit

Selected perft suite passes.

---

# 8. Phase 5 — Make/Unmake

Implement:

- quiet moves,
- captures,
- promotions,
- en passant,
- castling,
- state restoration,
- hash restoration.

## Exit

Thousands of randomized make/unmake tests restore exact state.

---

# 9. Phase 6 — FEN

Implement:

- FEN parser,
- FEN serializer,
- state validation.

## Exit

Known FEN positions load correctly and round-trip where expected.

---

# 10. Phase 7 — Baseline Search

Implement:

```text
Negamax
Alpha-Beta
terminal scoring
```

Initially use the simplest reliable evaluator interface.

## Exit

Engine can select legal moves and solve simple tactical positions.

---

# 11. Phase 8 — Iterative Deepening

Implement:

```text
depth 1
depth 2
depth 3
...
```

Maintain:

```text
last completed best move
```

## Exit

Search terminates safely under artificial time limits.

---

# 12. Phase 9 — Quiescence

Implement:

- stand-pat,
- captures,
- promotions,
- conservative check handling,
- q-depth guard.

## Exit

Known horizon-effect positions improve without runaway q-search.

---

# 13. Phase 10 — Zobrist and TT

Implement:

- random key initialization,
- incremental key updates,
- TT lookup,
- TT store,
- exact/lower/upper bounds.

## Exit

Hash consistency tests pass and TT benchmark is positive/acceptable.

---

# 14. Phase 11 — Move Ordering

Implement:

```text
TT move
captures
promotions
killer
history
```

## Exit

Ordering statistics improve relative to arbitrary ordering and search correctness remains unchanged.

---

# 15. Phase 12 — Custom Heuristic

Implement the approved evaluator features:

```text
Material
PST
Mobility
King Safety
Pawn Structure
Center
Development
Piece Activity
Passed Pawns
Phase
```

The heuristic remains in its dedicated file/module.

## Exit

Feature-level tests pass and evaluator integration works.

---

# 16. Phase 13 — Time Management and UCI

Implement:

- UCI parser,
- `uci`,
- `isready`,
- `ucinewgame`,
- `position`,
- `go`,
- `stop`,
- `quit`,
- time budgeting,
- `bestmove`.

## Exit

Full local UCI game works.

---

# 17. Phase 14 — Lichess Integration

Implement or configure the selected adapter.

## Tests

- authentication,
- challenge/game flow,
- move transmission,
- opponent reply handling,
- game termination.

## Exit

Complete end-to-end game succeeds.

---

# 18. Phase 15 — Heuristic Experiments

Freeze search.

Then tune:

```text
piece values
PST
mobility
king safety
pawn structure
center
development
activity
passed pawns
phase
```

Use controlled A/B testing.

## Exit

Tournament candidate has a documented configuration.

---

# 19. Phase 16 — Tournament Candidate

Freeze:

```text
commit
compiler
build
configuration
heuristic weights
PSTs
TT size
time manager
```

Run the full test suite.

## Exit

No known critical defect.

---

# 20. Phase 17 — Release

Create:

```text
source archive
release executable
configuration
deployment files
documentation
version record
benchmark report
```

Tag the release.

Example:

```text
v1.0.0-tournament
```

---

# 21. Gated Workflow

```text
PHASE
  |
  v
IMPLEMENT
  |
  v
UNIT TEST
  |
  v
INTEGRATION TEST
  |
  v
BENCHMARK
  |
  +---- fail ----> FIX
  |
 pass
  |
  v
FREEZE
  |
  v
NEXT PHASE
```

---

# 22. Development Branching

A practical Git workflow:

```text
main
 |
 +-- core
 +-- search
 +-- heuristic
 +-- uci
 +-- deployment
```

The exact branching strategy can remain simple for a small project, but commits should be logically grouped.

---

# 23. Commit Discipline

Prefer commits such as:

```text
core: add square representation
core: implement knight moves
core: add legal move filtering
search: add negamax
search: add alpha-beta
search: add iterative deepening
eval: add mobility
eval: add king safety
uci: implement position command
```

Avoid giant commits combining unrelated changes.

---

# 24. Versioning

Use semantic-style version numbers:

```text
MAJOR.MINOR.PATCH
```

Example:

```text
0.1.0 -> project skeleton
0.2.0 -> legal core
0.5.0 -> search baseline
0.8.0 -> UCI
1.0.0 -> tournament
```

Feature experiments may use:

```text
1.0.0-exp-king-safety-02
```

or equivalent Git tags.

---

# 25. Regression Strategy

Before merging a change:

```text
core regression
+
perft
+
tactical tests
+
UCI smoke test
```

For search/evaluation changes add:

```text
benchmark
+
engine-vs-engine batch
```

---

# 26. Tournament Freeze

Once the final tournament candidate is declared:

> No unlogged modifications.

Any emergency fix creates a new release candidate and triggers the required regression suite again.

---

# 27. Release Notes

Every candidate should record:

```text
Version
Date
Major changes
Search settings
Evaluation changes
Known limitations
Benchmark results
```

---

# 28. Documentation Update Rule

Documentation is updated when implementation changes affect:

- public interfaces,
- algorithms,
- data structures,
- behavior,
- performance characteristics,
- accepted assumptions.

The final documentation should describe the actual tested release, not only the original plan.

---

# 29. Definition of Tournament Ready

The engine is tournament-ready only if:

```text
Correct chess core
+
Stable search
+
Complete approved heuristic
+
Working time control
+
Working UCI
+
Successful Lichess integration
+
Regression coverage
+
Frozen build
```

---

# 30. Post-Tournament

After the tournament, record:

- match results,
- observed weaknesses,
- timing behavior,
- tactical failures,
- evaluation failures,
- search limitations.

These become the basis for version 1.1 or later work.

---

# 31. Current Status

Architecture and detailed design documents are being completed before the production implementation.

The custom heuristic's production code is intentionally:

**TO BE INCLUDED LATER.**
