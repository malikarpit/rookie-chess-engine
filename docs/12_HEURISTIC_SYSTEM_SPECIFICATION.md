# 12 — HEURISTIC SYSTEM SPECIFICATION

## 1. Purpose

This document defines the architecture and contract of the custom chess-position evaluation system.

The evaluator is the static decision layer used by the search algorithm when the search reaches a position that is not going to be completely resolved by further normal search.

The evaluator is deliberately isolated from search.

---

# 2. Fundamental Responsibility

The evaluator answers one question:

> How favorable is this position for the side represented by the chosen score convention?

It does not answer:

> Which move should be played?

Move selection remains the responsibility of the search engine.

---

# 3. Evaluator Boundary

The search engine should interact with the evaluator through a small public interface such as:

```cpp
using Score = int;
Score evaluate(const Position& position);
```

The evaluator may internally call helper functions such as:

```text
evaluateMaterial()
evaluatePST()
evaluateMobility()
evaluateKingSafety()
evaluatePawnStructure()
evaluateCenter()
evaluateDevelopment()
evaluatePieceActivity()
evaluatePassedPawns()
calculatePhase()
interpolateWeights()
```

These helpers remain implementation details.

---

# 4. Score Convention

The recommended project convention is:

> `evaluate(position)` returns a positive score when the position favors the side to move, and a negative score when it favors the opponent.

This convention integrates naturally with Negamax.

Example:

```text
White to move, position favors White
    -> positive score

Black to move, same board position favors White
    -> negative score
```

The implementation must never mix this with a White-centric convention unless an explicit conversion occurs.

---

# 5. Score Units

The evaluator uses a centipawn-like internal scale.

This does NOT imply the score corresponds exactly to a real chess-engine centipawn evaluation.

It means:

```text
+100 ≈ one baseline pawn-equivalent unit
```

This makes feature weights easier to reason about.

Example:

```text
Material +100
Mobility +20
King safety -15
```

would yield approximately:

```text
+105
```

depending on all other features.

---

# 6. Evaluation Architecture

The intended pipeline is:

```text
Position
   |
   v
Game Phase
   |
   v
Feature Extraction
   |
   +--> Material
   +--> Piece-Square Tables
   +--> Mobility
   +--> King Safety
   +--> Pawn Structure
   +--> Center Control
   +--> Development
   +--> Piece Activity
   +--> Passed Pawns
   |
   v
Phase-Dependent Weighting
   |
   v
Feature Combination
   |
   v
Final Score
```

---

# 7. Feature Philosophy

Every feature should satisfy most of these criteria:

1. It captures a meaningful chess concept.
2. It contributes information not already strongly represented elsewhere.
3. It can be computed consistently.
4. It has a reasonable computational cost.
5. Its magnitude can be tuned.
6. It can be tested independently.
7. It does not encourage pathological sacrifices by itself.

---

# 8. Feature Sign Convention

Each feature should preferably be computed as:

```text
WhiteFeature - BlackFeature
```

internally.

Then the final evaluator converts the result to the required side-to-move perspective:

```text
if sideToMove == WHITE:
    score = whiteCentricScore
else:
    score = -whiteCentricScore
```

This is conceptually clean and makes debugging easier.

If a different architecture is used, it must maintain exactly equivalent semantics.

---

# 9. Material Component

Initial piece values:

```text
Pawn    100
Knight  320
Bishop  330
Rook    500
Queen   900
King      0
```

The king is not assigned a normal material value because losing the king is not a legal game continuation.

Material:

```text
sum(White piece values) - sum(Black piece values)
```

Material is one of the highest-confidence evaluation terms and should generally dominate small positional bonuses.

---

# 10. Piece-Square Tables

Each non-pawn piece, including the king, uses:

```text
opening PST
endgame PST
```

The current implementation will not blindly assume a single table is valid for every game phase.

The final contribution is interpolated.

---

# 11. Mobility

Mobility is based on:

```text
number of legal moves available
```

Conceptually:

```text
mobility = legalMoves(White) - legalMoves(Black)
```

A full legal count accounts for pins and king-safety restrictions.

The implementation should avoid causing large duplicate generation costs in the hot path.

---

# 12. King Safety

The first complete model is the medium version.

Include:

1. Pawn shield.
2. Open/semi-open files around the king.
3. Weighted enemy attacks in the king zone.

Excluded from v1:

- full king tropism,
- virtual mobility,
- deep attack simulation.

King safety should be significant but should not override immediate material wins without tactical justification from search.

---

# 13. Pawn Structure

Include:

- doubled-pawn penalty,
- isolated-pawn penalty,
- backward-pawn penalty,
- connected-pawn bonus.

Passed pawns are intentionally calculated separately.

This prevents the passed-pawn logic from becoming buried inside general pawn-structure scoring.

---

# 14. Center Control

The center-control region is:

```text
c3 d3 e3 f3
c4 d4 e4 f4
c5 d5 e5 f5
c6 d6 e6 f6
```

Additional emphasis is placed on:

```text
d4 e4 d5 e5
```

Both occupancy and attack/control can contribute.

---

# 15. Development

Development rewards appropriate early activation of pieces.

Potential signals:

- minor piece developed away from starting square,
- castling completed,
- major pieces connected after development where appropriate.

Development is explicitly phase-dependent.

It should decay with the same continuous game-phase mechanism used elsewhere rather than using a hard move-number cutoff.

---

# 16. Piece Activity

The approved v1 activity set is:

- rook on an open file,
- rook on seventh/second rank,
- bishop pair,
- knight outpost.

Deferred:

- connected-rook bonus,
- trapped-piece penalty.

---

# 17. Passed Pawns

Passed-pawn score includes:

- advancement,
- protected status,
- enemy king proximity.

The feature is strongly scaled toward the endgame.

Full blockade modeling and explicit promotion-race simulation are deferred.

---

# 18. Game Phase

Phase is derived from remaining non-pawn material.

Weights:

```text
Knight = 1
Bishop = 1
Rook   = 2
Queen  = 4
```

The phase is normalized to:

```text
0.0 = opening
1.0 = endgame
```

This is a position-dependent phase rather than a move-number category.

---

# 19. Linear Interpolation

For a feature with separate opening and endgame weights:

```text
W(phase) =
    (1 - phase) * W_opening
    + phase * W_endgame
```

The same concept can be applied to PST entries and feature weights.

---

# 20. Middlegame Handling

A separate hard-coded middlegame bucket is not required.

Because the phase is continuous:

```text
opening
   -> gradual transition
      -> middlegame
         -> gradual transition
            -> endgame
```

a position with `phase = 0.5` naturally receives approximately halfway interpolated weights.

A future implementation may use piecewise or nonlinear curves, but the baseline is linear.

---

# 21. Feature Combination

The evaluator can be conceptually represented as:

```text
whiteScore =
    material
  + pst
  + weightedMobility
  + weightedKingSafety
  + weightedPawnStructure
  + weightedCenter
  + weightedDevelopment
  + weightedActivity
  + weightedPassedPawns
```

Weights may be:

```text
constants
or
phase-interpolated values
```

The final score is then converted to the side-to-move convention.

---

# 22. Weight Categories

Weights should be grouped into:

### Fixed weights
Features that do not need phase changes.

### Phase-dependent weights
Features such as:

- king safety,
- development,
- piece activity,
- passed pawns,
- PSTs.

### Feature-internal coefficients
For example:

```text
doubled pawn penalty
isolated pawn penalty
```

These should also be centralized.

---

# 23. Normalization

Different features have naturally different scales.

A mobility difference of `+10` should not accidentally overpower a queen advantage.

Therefore each feature must be evaluated within a controlled magnitude.

Possible methods:

- direct bounded scores,
- capped differences,
- normalized ratios,
- calibrated multipliers.

The first implementation should prefer simple bounded calculations.

---

# 24. Saturation/Capping

Some features can grow rapidly.

Examples:

- mobility,
- king-zone attacks,
- attack counts.

The evaluator should use reasonable caps where necessary.

This prevents one unusual position from creating an arbitrarily large positional score.

Material and terminal mate scores remain outside ordinary feature caps.

---

# 25. Avoiding Double Counting

Features naturally overlap.

For example:

```text
Knight on center
    ->
PST bonus
    +
mobility bonus
    +
center-control bonus
```

This is not automatically wrong.

The correct response is to keep individual weights moderate and test interactions.

Feature ablation experiments should measure whether a feature improves engine performance when added to the existing feature set.

---

# 26. Terminal Positions

The heuristic should not override explicit game-terminal scores.

For example:

```text
checkmate
```

must be represented by the search's mate scoring system rather than by:

```text
ordinary heuristic = very high negative number
```

The evaluator is for non-terminal static positions.

---

# 27. Evaluation Performance

The evaluator may be called extremely frequently.

Avoid:

- dynamic memory allocation,
- expensive container construction,
- repeated FEN parsing,
- repeated board reconstruction,
- avoidable legal move generation.

A later optimization may use incremental evaluation, but the first design should prioritize correctness and clear feature isolation.

---

# 28. Evaluator Configuration

Centralize configuration conceptually:

```cpp
struct EvaluationWeights {
    PieceValues pieceValues;

    PSTWeights pst;

    MobilityWeights mobility;
    KingSafetyWeights kingSafety;
    PawnStructureWeights pawnStructure;
    CenterWeights center;
    DevelopmentWeights development;
    ActivityWeights activity;
    PassedPawnWeights passedPawns;
};
```

The exact struct nesting is implementation-dependent.

---

# 29. Feature Toggles

Development builds should ideally support feature toggles:

```text
material = ON
pst = ON
mobility = OFF
...
```

This allows ablation experiments.

The tournament build can compile or configure these flags predictably.

---

# 30. Testable Evaluation Layers

Test:

```text
phase
|
feature helper
|
feature score
|
combined score
|
side-to-move conversion
```

This makes errors much easier to isolate than testing only final moves.

---

# 31. Heuristic Development Rule

When a feature is added or changed:

1. Define it mathematically.
2. Implement it independently.
3. Create focused positions.
4. Verify expected score direction.
5. Benchmark performance.
6. Run engine-vs-engine tests.
7. Record the result.
8. Keep or reject the change.

---

# 32. Heuristic Completion Status

The exact implementation of the selected heuristic is:

**TO BE INCLUDED LATER.**

This document defines the intended design, not a claim that every feature is already implemented.
