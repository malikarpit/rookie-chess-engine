# 03 — DESIGN DECISIONS

# 1. Purpose

This document records the reasoning behind the project's principal technical decisions.

Each decision includes:

- Decision ID.
- Topic.
- Selected approach.
- Alternatives.
- Reasoning.
- Benefits.
- Costs/risks.
- Consequences.

The purpose is both engineering traceability and academic/viva preparation.

---

# DD-001 — Language: C++20

## Decision
Use C++20.

## Alternatives
- Python
- Java
- Rust

## Reasoning

Chess search is a computationally intensive workload. The engine repeatedly performs:

- move generation,
- board updates,
- hashing,
- recursive search,
- evaluation.

C++ provides direct control over memory layout, data representation and low-level performance while still providing modern language facilities.

## Benefits

- High execution speed.
- Efficient bitwise operations.
- Fine control of data structures.
- Strong suitability for engine-style software.
- Portable native binaries.

## Costs

- More implementation complexity than Python.
- Manual attention to memory/state correctness.
- Debugging is more demanding.

## Consequence

Performance-sensitive components will be written carefully, with correctness tests preceding optimization.

---

# DD-002 — No ML in Current Tournament Engine

## Decision
Do not use machine learning in the current version.

## Reasoning

The machine-learning component of the course has not yet been covered. The assignment can be implemented strongly using classical AI methods, particularly adversarial search and a custom heuristic.

## Benefits

- Keeps the project aligned with current coursework.
- Reduces unnecessary complexity.
- Makes the custom heuristic central and explainable.
- Allows more time for search engineering.

## Consequence

The engine's intelligence comes from search + handcrafted evaluation.

---

# DD-003 — Use Minimax Through Negamax

## Decision
Use Negamax as the implementation of Minimax.

## Alternatives
- Separate MAX/MIN functions.
- Negamax.

## Reasoning

Chess is a zero-sum game. If the position is worth `S` to one player, it is worth `-S` to the other from the corresponding perspective.

The Negamax formulation therefore provides the same game-theoretic structure as Minimax while simplifying implementation.

Conceptually:

```text
score(position) =
    max(
        -score(child_position)
    )
```

## Benefits

- Compact recursive implementation.
- One principal search routine.
- Natural integration with Alpha-Beta.
- Clear zero-sum semantics.

## Consequence

The documentation will describe the engine as:

> Minimax implemented through its Negamax formulation, with Alpha-Beta pruning.

---

# DD-004 — Alpha-Beta Pruning

## Decision
Use Alpha-Beta pruning.

## Alternatives
- Plain Minimax/Negamax without pruning.
- Alpha-Beta.

## Reasoning

Chess has a very large branching factor. Plain exhaustive depth-limited search wastes effort evaluating branches that cannot change the final decision.

Alpha-Beta allows branches to be skipped once bounds show they cannot improve the result.

## Benefits

- Much fewer nodes in favorable ordering conditions.
- Greater search depth for a given time budget.

## Risk

Poor move ordering can reduce the effectiveness of pruning.

## Consequence

Move ordering becomes a first-class optimization.

---

# DD-005 — Iterative Deepening

## Decision
Use iterative deepening.

## Reasoning

Tournament play is generally time constrained. A search that attempts only one deep depth may fail to return a useful result before the clock expires.

Iterative deepening searches:

```text
depth 1
depth 2
depth 3
...
```

and retains the last completed result.

## Benefits

- Safe time-limited behavior.
- Better move ordering from previous iterations.
- Principal variation can stabilize across iterations.

## Consequence

The engine always maintains a completed best move when possible.

---

# DD-006 — Quiescence Search

## Decision
Use quiescence search at selected leaf nodes.

## Reasoning

A static evaluation at an arbitrary depth boundary may be misleading if the position contains forcing captures, checks, promotions or tactical exchanges.

Quiescence continues selected tactical analysis until the position becomes quieter.

## Benefits

- Reduces horizon effects.
- Improves tactical evaluation.
- Especially useful for material-changing sequences.

## Risk

Poor termination conditions can cause excessive search.

## Consequence

Quiescence receives its own implementation and test suite.

---

# DD-007 — Transposition Table

## Decision
Use a transposition table.

## Reasoning

Different move orders can reach the same position.

Recomputing the same position wastes search effort.

## Benefits

- Reuses previous analysis.
- Can improve Alpha-Beta performance substantially.
- Provides a strong move-ordering candidate.

## Consequence

A reliable hash key and correct bound semantics are required.

---

# DD-008 — Zobrist Hashing

## Decision
Use Zobrist hashing for position keys.

## Reasoning

Zobrist hashing allows position changes to be represented efficiently using XOR operations.

The key accounts for:

- piece-square occupancy,
- side to move,
- castling rights,
- en-passant state.

## Benefits

- Fast incremental updates.
- Compact fixed-size key.
- Natural fit for a transposition table.

## Risk

Implementation mistakes can cause incorrect hash reuse.

## Consequence

Hash behavior receives independent tests.

---

# DD-009 — Hybrid Board Representation

## Decision
Use a hybrid representation combining a 64-square piece representation with bitboards.

## Alternatives
- Only 8x8 array.
- Only bitboards.
- 10x12 mailbox.
- Hybrid.

## Reasoning

The project needs both:

- clear square-based rule handling,
- efficient bitwise occupancy/attack operations.

A hybrid design provides a practical compromise.

## Benefits

- Easy piece lookup.
- Efficient occupancy operations.
- Efficient attack calculations.
- Good path toward later optimization.

## Cost

Two representations require synchronization.

## Consequence

Representation invariants must be explicitly tested.

---

# DD-010 — Full Legal Mobility

## Decision
Compute mobility using full legal move count.

## Alternatives
- Pseudo-legal move count.
- Legal move count.
- Piece-weighted mobility.
- Safe-square mobility.

## Reasoning

Pseudo-legal moves can include moves that leave the king in check or violate pins.

The chosen feature is intended to measure moves the side can actually play.

## Consequence

The implementation should avoid unnecessary repeated generation when possible, because legal move generation is more expensive.

---

# DD-011 — Medium King-Safety Model

## Decision
Use a medium-depth king-safety model.

## Includes

- Pawn shield.
- Open/semi-open files near king.
- Weighted enemy attacks on the king zone.

## Excludes from v1

- Full king tropism.
- Virtual mobility.
- Deep attack simulation.

## Reasoning

This provides meaningful tactical/positional information without making the static evaluator disproportionately complicated.

---

# DD-012 — Pawn Structure Model

## Decision
Use:

- doubled-pawn penalty,
- isolated-pawn penalty,
- backward-pawn penalty,
- connected-pawn bonus.

Passed pawns are handled separately.

## Reasoning

This captures common structural weaknesses while avoiding unnecessary duplication.

---

# DD-013 — Extended Center Control

## Decision
Use the extended `c3–f6` region with extra weight on:

```text
d4
e4
d5
e5
```

## Reasoning

The four central squares are important, but nearby squares also contribute directly to central control.

The feature therefore considers both:

- central occupancy,
- central attacks/control.

---

# DD-014 — Development Follows Phase

## Decision
Development bonus fades according to the same game-phase mechanism used elsewhere.

## Alternatives
- Fixed move-number cutoff.
- Permanent flat bonus.
- Phase-dependent fade.

## Reasoning

The board position is a better indicator of game phase than move number.

Move 15 can occur in a rich middlegame or in a heavily simplified position.

## Consequence

Development becomes primarily an opening feature and approaches zero as the phase moves toward the endgame.

---

# DD-015 — Piece Activity Feature Set

## Decision
Include:

- rook on open file,
- rook on 7th/2nd rank,
- bishop pair,
- knight outpost.

## Deferred

- connected-rook bonus,
- trapped-piece penalty.

## Reasoning

The chosen subset provides strong positional information without requiring overly complex definitions.

---

# DD-016 — Passed Pawn Model

## Decision
Use a medium-complexity passed-pawn model.

## Includes

- advancement,
- protected status,
- enemy king proximity.

## Excludes from v1

- full blockade detection,
- explicit distance-to-promotion simulation.

## Reasoning

Static evaluation should capture the important signals while allowing search to calculate tactical consequences.

Passed-pawn importance increases toward the endgame.

---

# DD-017 — Separate Opening and Endgame PSTs

## Decision
Use distinct opening and endgame Piece-Square Tables for each piece.

## Alternatives
- Single handcrafted PST.
- Single published PST.
- Separate opening/endgame PSTs.

## Reasoning

A piece's positional preferences can change significantly as material disappears.

The king is the clearest example:

```text
Opening: seek safety.
Endgame: seek activity.
```

The same principle can improve other pieces.

---

# DD-018 — Linear Phase Interpolation

## Decision
Use smooth linear interpolation between opening and endgame weights.

Formula:

```text
W(phase) =
    (1 - phase) * W_opening
    + phase * W_endgame
```

where:

```text
phase ∈ [0, 1]
0 = opening
1 = endgame
```

## Alternatives
- Three hard buckets.
- Move-number thresholds.
- Nonlinear sigmoid.

## Reasoning

Linear interpolation is:

- simple,
- deterministic,
- easy to explain,
- easy to tune,
- unlikely to introduce unnecessary parameters.

A nonlinear curve can be investigated later if experiments show an advantage.

---

# DD-019 — Weighted Material-Based Game Phase

## Decision
Calculate phase from remaining non-pawn material with:

```text
Knight = 1
Bishop = 1
Rook   = 2
Queen  = 4
```

## Reasoning

Counting every non-pawn piece equally is too crude because the presence of a queen or rook represents more remaining middlegame complexity than the presence of a single minor piece.

Move number alone is even less reliable.

## Consequence

Phase reacts to actual board simplification.

---

# DD-020 — Standard Initial Piece Values

## Decision
Start with:

```text
Pawn   = 100
Knight = 320
Bishop = 330
Rook   = 500
Queen  = 900
```

## Reasoning

These provide a sensible conventional baseline.

They are not treated as final optimized values.

## Consequence

Values must be centralized and experimentally tunable.

---

# DD-021 — Heuristic Isolation

## Decision
Keep the heuristic in a dedicated implementation file/module.

Conceptually:

```text
search.cpp
    |
    +--> evaluate(position)
             |
             v
       heuristic.cpp
```

## Reasoning

This allows:

- feature experiments,
- weight tuning,
- alternative evaluator versions,
- independent testing,

without rewriting search.

This is one of the strongest maintainability requirements in the project.

---

# DD-022 — Documentation Before Full Implementation

## Decision
Freeze interfaces and architecture before implementation, but allow implementation details to become more precise as code is verified.

## Reasoning

The documentation should not make false claims about features that have not been implemented or tested.

Therefore:

```text
Architecture decision
        ->
Implementation
        ->
Verification
        ->
Final documentation update
```

The initial design documents define the intended system. Final documentation will incorporate real benchmark and implementation results.
