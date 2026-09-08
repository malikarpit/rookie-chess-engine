# HEURISTIC AI BRIEF — STANDALONE CONTEXT PACKAGE

## 0. Instructions for the Assisting AI

You are assisting with the design of a **custom static chess evaluation function** for a student-built C++20 chess engine.

Your role is specifically to help with:

- evaluation features,
- formulas,
- weights,
- edge cases,
- optimization of evaluation calculations,
- feature interactions,
- testing positions,
- experimental tuning.

Do NOT redesign the chess engine or replace its search algorithm unless explicitly requested.

Do NOT assume machine learning is part of the current project.

---

# 1. Project Summary

The project is a competitive chess bot intended for a class tournament using a Lichess-based environment.

The engine is written in C++20.

The engine uses classical adversarial search.

Current search architecture:

```text
Iterative Deepening
        |
        v
Negamax
        |
        v
Alpha-Beta
        |
   +----+---------+---------+
   |              |         |
   v              v         v
Quiescence       TT      Move Ordering
   |              |         |
   +--------------+---------+
                  |
                  v
             Evaluator
```

The current project intentionally does NOT use machine learning.

---

# 2. Core Architecture

The evaluator is isolated from search.

Search conceptually calls:

```cpp
Score evaluate(const Position& position);
```

The evaluator receives a Position and returns a static score.

The evaluator must not:

- choose moves,
- search future positions,
- call Negamax,
- call Alpha-Beta,
- modify the Position.

Its job is to evaluate the existing position.

---

# 3. Score Convention

The preferred architecture is to calculate an internal White-centric score:

```text
white advantage -> positive
black advantage -> negative
```

Then convert at the evaluator boundary:

```text
if side to move == White:
    return whiteCentricScore

if side to move == Black:
    return -whiteCentricScore
```

This must remain consistent with the search implementation.

If the actual Position/search API uses a different convention, explicitly adapt the model rather than mixing conventions.

---

# 4. Evaluation Scale

The evaluation uses a centipawn-like internal scale.

Initial material baseline:

```text
Pawn   = 100
Knight = 320
Bishop = 330
Rook   = 500
Queen  = 900
King   = 0
```

These are baseline values only.

They will eventually be tuned experimentally.

---

# 5. Approved Feature Set

The final evaluator is intended to contain exactly these major categories unless the project owner approves additions:

```text
1. Material
2. Piece-Square Tables
3. Mobility
4. King Safety
5. Pawn Structure
6. Center Control
7. Development
8. Piece Activity
9. Passed Pawns
10. Game Phase / Tapering
```

---

# 6. Material

Use:

```text
P = 100
N = 320
B = 330
R = 500
Q = 900
```

Formula:

```text
100*(WP-BP)
+320*(WN-BN)
+330*(WB-BB)
+500*(WR-BR)
+900*(WQ-BQ)
```

The king is never assigned an ordinary material value.

### Desired properties

- Large material advantages must dominate small positional bonuses.
- Promotions must immediately affect material.
- Captures must be reflected.
- Piece values must be centralized/configurable.

---

# 7. Piece-Square Tables

Use separate PSTs per piece for:

```text
opening
endgame
```

This is especially important for the king.

The contribution should be interpolated:

```text
PST =
(1 - phase) * PST_opening
+
phase * PST_endgame
```

where:

```text
phase = 0 -> opening
phase = 1 -> endgame
```

The same table may be mirrored for Black rather than maintaining duplicate color-specific tables.

### Initial sourcing policy

PSTs may start from established chess-engine principles or well-known baselines, but the final project treats them as configurable parameters and may experimentally tune them.

Clearly distinguish:

```text
source/baseline
vs
final experimental configuration
```

---

# 8. Mobility

Mobility must use:

> **Full legal move count.**

Conceptually:

```text
White mobility = number of legal White moves
Black mobility = number of legal Black moves

mobilityRaw = White mobility - Black mobility
```

Do not substitute pseudo-legal move count as the primary feature.

### Why?

Pinned pieces and king-safety restrictions mean pseudo-legal moves may not be playable.

### Performance warning

The engine search is a hot path.

Do not generate large temporary legal-move containers multiple times merely to calculate mobility.

Look for opportunities to:

- reuse already generated moves,
- use stack/reusable buffers,
- calculate an efficient legal mobility representation.

Correctness comes first.

---

# 9. King Safety

Use the **medium** model.

## Included

### 9.1 Pawn Shield

Evaluate friendly pawns near the king.

Signals may include:

- intact shield,
- missing shield pawn,
- damaged/advanced shield,
- open file in king vicinity.

Avoid assuming every pawn move away from the king is bad.

### 9.2 Open/Semi-Open Files

Files near the king:

- open file -> danger,
- semi-open file for opponent -> danger.

Enemy heavy-piece presence should interact with the danger estimate where practical.

### 9.3 King Zone Attacks

Define a king zone around the king.

Count enemy attacks into the zone.

Use different coefficients by piece type:

```text
pawn    low
knight  medium
bishop  medium
rook    high
queen   very high
```

Do not make these values enormous.

## Excluded

Do not add in the first version:

- full king tropism,
- virtual mobility,
- deep attack simulation.

These can be later experiments.

---

# 10. Pawn Structure

Include exactly:

```text
Doubled pawns
Isolated pawns
Backward pawns
Connected pawns
```

Passed pawns are a separate feature.

## 10.1 Doubled

For every file:

```text
pawnCount > 1
```

extra pawns receive a penalty.

## 10.2 Isolated

A pawn is isolated if no friendly pawn exists on adjacent file(s).

Penalty per isolated pawn.

## 10.3 Backward

Use a conservative deterministic definition.

The implementation should avoid labeling a pawn backward based on vague visual intuition.

A possible operational condition can combine:

- relative rank behind neighboring friendly pawns,
- inability to advance safely,
- enemy control of the advance square.

The exact definition requires careful testing.

## 10.4 Connected

Reward friendly pawn support on adjacent files.

Keep this bonus modest to avoid double-counting strong passed-pawn structures.

---

# 11. Center Control

Use the extended region:

```text
c3 d3 e3 f3
c4 d4 e4 f4
c5 d5 e5 f5
c6 d6 e6 f6
```

Give extra weight to:

```text
d4 e4 d5 e5
```

The feature should consider both:

```text
occupancy
attack/control
```

### Important

A piece does not need to occupy the center to contribute to central control.

For example:

```text
Nc3
```

can control central squares and should receive a central-control contribution.

Center importance may be stronger earlier and weaker in simplified endings.

---

# 12. Development

Development is primarily an opening feature.

Useful signals may include:

- minor pieces leaving their initial squares,
- castling,
- reasonable piece activation.

Be careful:

> A piece merely moving away from its initial square does not automatically mean good development.

For example, a poor move that moves a knight to an inferior square should not receive a huge development reward.

Development should fade using the same phase variable:

```text
DevelopmentEffective =
DevelopmentRaw * (1 - phase)
```

or an equivalent phase-aware weight.

Do not use a hard "move 15 = development stops" rule.

---

# 13. Piece Activity

Approved v1 activity signals:

```text
Rook on open file
Rook on 7th/2nd rank
Bishop pair
Knight outpost
```

Do not include in v1:

```text
connected rooks
trapped-piece penalty
```

unless a later experiment explicitly adds them.

## 13.1 Rook Open File

Reward rook on a file with no pawns.

## 13.2 Rook 7th/2nd

Reward:

```text
White rook on rank 7
Black rook on rank 2
```

with a moderate bonus.

## 13.3 Bishop Pair

If one side has both bishops:

```text
bishopPairBonus
```

Keep moderate.

## 13.4 Knight Outpost

Use a conservative definition.

A knight is an outpost candidate when:

- on advanced/forward territory,
- cannot be directly attacked by an enemy pawn,
- not obviously trapped,
- optionally supported by friendly material.

The exact test should be documented and tested.

---

# 14. Passed Pawns

Passed pawns are evaluated independently of generic pawn structure.

Use the **medium** model.

## 14.1 Advancement

Rank-based nonlinear bonus.

Closer to promotion:

```text
larger bonus
```

Do not use a completely flat per-rank increase if a curve better captures practical strength.

## 14.2 Protected Status

Bonus for protected passed pawns.

The first implementation should prioritize clear, deterministic pawn protection.

## 14.3 Enemy King Proximity

A nearby enemy king reduces practical passed-pawn strength.

This should be an adjustment, not a full tactical simulation.

## 14.4 Endgame Scaling

Passed-pawn importance should increase with phase.

---

# 15. Game Phase

Calculate phase from remaining non-pawn material.

Weights:

```text
Knight = 1
Bishop = 1
Rook   = 2
Queen  = 4
```

Initial maximum:

```text
4 Knights * 1 = 4
4 Bishops * 1 = 4
4 Rooks   * 2 = 8
2 Queens  * 4 = 8

Total = 24
```

Phase:

```text
raw = N*1 + B*1 + R*2 + Q*4

phase = 1 - raw/24
```

Then clamp to:

```text
[0, 1]
```

Interpretation:

```text
0 = opening
1 = endgame
```

---

# 16. Linear Tapering

For feature weights:

```text
W =
(1 - phase) * W_opening
+
phase * W_endgame
```

Use this as the first implementation.

Do not replace it with a sigmoid or another nonlinear curve unless experiments justify the added complexity.

---

# 17. Feature Weight Philosophy

The evaluator should not let:

```text
small positional bonus
```

override:

```text
queen loss
```

unless a legitimate tactical/search reason exists.

Therefore maintain a sensible magnitude hierarchy:

```text
mate scores
>
major material swings
>
major positional/king-safety effects
>
small positional bonuses
```

This is a tuning principle, not a hard-coded lexicographic ordering.

---

# 18. Avoid Double Counting

Examples:

```text
Central knight
    -> PST
    -> mobility
    -> center control
```

This is acceptable, but the combined weight must remain moderate.

Similarly:

```text
Passed pawn
    -> pawn PST
    -> pawn structure
    -> passed-pawn bonus
```

can overlap.

Test feature ablations to see whether the additional signal actually helps.

---

# 19. Feature Toggle Requirement

For experimentation, ideally support:

```text
USE_MATERIAL
USE_PST
USE_MOBILITY
USE_KING_SAFETY
USE_PAWN_STRUCTURE
USE_CENTER
USE_DEVELOPMENT
USE_ACTIVITY
USE_PASSED_PAWNS
```

This enables ablation testing.

---

# 20. Evaluation Output Instrumentation

A development mode should optionally expose:

```text
Material: ...
PST: ...
Mobility: ...
King Safety: ...
Pawn Structure: ...
Center: ...
Development: ...
Activity: ...
Passed Pawns: ...
Phase: ...
Final White-centric score: ...
Final side-to-move score: ...
```

This is one of the most useful debugging tools for heuristic work.

---

# 21. Common Bugs to Watch

1. White/Black sign inversion.
2. Black PSTs not mirrored correctly.
3. Phase direction accidentally reversed.
4. Passed pawn definition not symmetric.
5. Legal mobility generated from the wrong side.
6. King-zone attacks counted for the wrong color.
7. Development continuing strongly in late endgame.
8. PST and feature scores being added at incompatible scales.
9. Same pawn being counted multiple times for one structural defect.
10. Material values being applied incorrectly after promotion.

---

# 22. Performance Constraints

The evaluator is called very frequently.

Avoid:

- heap allocation per evaluation,
- constructing FEN strings,
- scanning the complete board repeatedly when bitboards can answer the question,
- generating legal moves multiple times unnecessarily,
- expensive path searches.

Prefer:

- bitboards,
- precomputed attack masks,
- compact loops,
- reusable buffers,
- centralized constants.

---

# 23. Requested AI Output Format

When proposing a heuristic feature or modification, answer with:

```text
1. Feature name
2. Chess meaning
3. Exact definition
4. Mathematical formula
5. Recommended initial weight
6. Phase behavior
7. Dependencies on Position data
8. Computational cost
9. Edge cases
10. Interaction with existing features
11. Potential failure modes
12. Test positions
13. A/B experiment
14. Whether to accept, reject or defer
15. C++ implementation guidance if requested
```

Do not simply provide an arbitrary number without explaining the experimental rationale.

---

# 24. Project Questions the AI May Need to Help Solve

Potential future questions include:

- Exact backward-pawn operational definition.
- Best conservative knight-outpost definition.
- Rook-open-file interaction with semi-open files.
- Appropriate king-zone attack coefficients.
- Passed-pawn advancement curve.
- Phase-dependent weight magnitudes.
- PST baseline values.
- Whether a particular feature causes double counting.
- Integer vs fixed-point interpolation.
- Feature normalization.
- Experimental parameter ranges.

---

# 25. Things the AI Must Not Change Without Permission

Do not silently change:

```text
C++20
Negamax
Alpha-Beta
Iterative Deepening
Quiescence
Zobrist
TT
UCI
No-ML constraint
Heuristic isolation
Approved feature set
```

A recommendation may be made, but the change must be explicitly proposed and justified.

---

# 26. Quality Standard

The goal is not:

> "Make the evaluation mathematically complicated."

The goal is:

> "Make the evaluation produce stronger practical chess for the available search budget."

Prefer:

```text
simple + correct + tested
```

over:

```text
complex + speculative + untested
```

---

# 27. Final Constraint

The heuristic implementation will live in a dedicated module, currently planned as:

```text
src/evaluation/heuristic.hpp
src/evaluation/heuristic.cpp
```

The search engine must call the public evaluator interface and must not contain the internal feature calculations.

---

# 28. Current Status

The project architecture is defined.

The heuristic feature set and high-level formulas are defined.

The exact production weights, PST entries, and finalized feature algorithms are still under development.

**Production heuristic implementation: TO BE INCLUDED LATER.**
