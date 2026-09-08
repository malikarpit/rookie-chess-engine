# Standalone Guide: Designing the Custom Chess Heuristic

## Purpose

This file is written so that another AI, student, or developer who has **no prior context about this project** can help design the custom chess evaluation function.

The target engine is a C++20 classical chess engine using:

- Negamax
- Alpha-Beta pruning
- Iterative deepening
- Quiescence search
- Zobrist hashing
- Transposition table
- Move ordering

Machine learning is deliberately **not** part of the current version.

The instructor requires the team to design its own heuristic/evaluation function, so the evaluator must be understandable, explainable, independently modifiable, and backed by experiments.

## 1. What the evaluator does

Given a chess position, the evaluator estimates how favorable that position is for the side represented by the engine's scoring convention.

Recommended engine convention:

```text
positive score -> White is better
negative score -> Black is better
0              -> approximately equal
```

The search function will use the evaluator at leaf/stable nodes.

The core interface should remain:

```cpp
int evaluate(const Position& position);
```

Do not put search logic inside the evaluator. Do not generate a new search tree inside `evaluate()`.

## 2. Recommended mathematical structure

A sensible starting model is a weighted sum:

```text
Evaluation(position)
    = Material
    + PieceSquare
    + Mobility
    + KingSafety
    + PawnStructure
    + CenterControl
    + Development
    + PieceActivity
    + PassedPawns
    + Other carefully justified positional terms
```

More explicitly:

```text
E(P) =
    wm  * Material(P)
  + wps * PieceSquare(P)
  + wmo * Mobility(P)
  + wks * KingSafety(P)
  + wpss* PawnStructure(P)
  + wc  * CenterControl(P)
  + wd  * Development(P)
  + wpa * PieceActivity(P)
  + wpp * PassedPawns(P)
  + ...
```

The exact features and weights are not fixed. They are the part that the project team should design and justify.

## 3. Candidate feature families

### 3.1 Material

Basic piece values can be a starting baseline. Common approximate values are:

```text
Pawn   ~100
Knight ~320
Bishop ~330
Rook   ~500
Queen  ~900
```

However, do not assume these are optimal. The project can test nearby values.

Material should usually be one of the strongest terms, but positional features should prevent the engine from treating every equal-material position as equal.

### 3.2 Piece-square tables

Reward good squares and penalize poor squares for each piece type.

Examples:

- Knights benefit from central squares and often dislike the rim.
- Rooks can benefit from open files and advanced ranks.
- Kings need different treatment in the opening/middlegame versus the endgame.

Use mirrored tables for Black so that the same conceptual table can be applied from both sides.

### 3.3 Mobility

Measure how many useful/legal moves the pieces have.

A basic term is:

```text
Mobility = WhiteMobility - BlackMobility
```

Do not make mobility so valuable that the engine sacrifices material merely to gain moves.

### 3.4 King safety

Potential signals:

- Friendly pawn shield around the king
- Enemy attacks in the king zone
- Open/semi-open files near the king
- Enemy queen/rook proximity
- Number of attacking pieces
- Missing pawn shield

King safety should matter much more before the endgame than in a pure king-and-pawn ending.

### 3.5 Pawn structure

Potential penalties:

- Doubled pawns
- Isolated pawns
- Backward pawns

Potential bonuses:

- Connected pawns
- Passed pawns
- Protected passed pawns
- Advanced passed pawns

Avoid double counting. For example, if passed-pawn strength is already a dedicated term, do not also give it a huge overlapping bonus inside several other features.

### 3.6 Center control

A simple version can evaluate control/occupation of:

```text
c3 c4 c5 c6
 d3 d4 d5 d6
 e3 e4 e5 e6
 f3 f4 f5 f6
```

with extra emphasis on d4/e4/d5/e5.

Keep this term moderate because strong center control is already indirectly rewarded through mobility and development.

### 3.7 Development

Useful mostly in the opening:

- Minor pieces developed from starting squares
- King castled
- Queen moved only when justified
- Rooks connected

This should decay rapidly after the opening rather than remaining a major factor in every position.

### 3.8 Piece activity

Potential signals:

- Rook on open file
- Rook on seventh rank / equivalent advanced rank
- Connected rooks
- Bishop pair
- Active outpost knight
- Trapped or restricted pieces

### 3.9 Passed pawns

Passed pawn strength should depend on:

- Advancement
- Whether the pawn is protected
- Distance to promotion
- Enemy king proximity
- Blocking pieces

A passed pawn on the sixth/seventh rank can be far more important than an unmoved passed pawn.

## 4. Game-phase awareness

Use different weights for opening, middlegame, and endgame.

A simple phase estimate can be derived from the amount/type of non-pawn material remaining.

Conceptually:

```text
Opening phase
    prioritize development, center, king safety

Middlegame
    prioritize king safety, activity, mobility, tactics/position

Endgame
    prioritize king activity, passed pawns, pawn advancement
```

A smooth interpolation between phases is often preferable to a sudden switch.

Example concept:

```text
score = (1 - phase) * opening_weighted_term
      + phase * endgame_weighted_term
```

The actual phase formula should be tested.

## 5. What not to do

Avoid these mistakes:

1. Do not make material the only feature.
2. Do not use dozens of vaguely defined bonuses without measuring them.
3. Do not assign enormous arbitrary scores to minor positional concepts.
4. Do not duplicate the same chess concept in several terms.
5. Do not make the evaluator depend on future search results.
6. Do not add a feature just because it sounds sophisticated; first ask whether it improves playing strength.

## 6. Suggested implementation structure

Keep all heuristic-specific logic isolated.

Example:

```text
src/engine/heuristic.hpp
src/engine/heuristic.cpp
```

Optional further split when the evaluator grows:

```text
src/engine/heuristic/
    heuristic.hpp
    heuristic.cpp
    piece_square.hpp
    pawn_structure.cpp
    king_safety.cpp
    mobility.cpp
```

But do not split too early. One file is easier while designing the first version.

The search code should know only:

```cpp
int evaluate(const Position& position);
```

## 7. Suggested first version of the evaluator

Build the evaluator in layers.

### Stage A

- Material
- Piece-square tables

### Stage B

Add:

- Mobility
- King safety
- Pawn structure

### Stage C

Add:

- Center control
- Development
- Rook activity
- Bishop pair
- Passed pawns

### Stage D

Add game-phase weighting and refine overlapping terms.

Do not add all features at once. This allows the team to determine which feature actually improves results.

## 8. Weight tuning methodology

Keep weights in one clearly identifiable section so they can be changed quickly.

Example:

```cpp
struct HeuristicWeights {
    int material;
    int mobility;
    int kingSafety;
    int pawnStructure;
    int center;
    int development;
    int pieceActivity;
    int passedPawn;
};
```

Start with plausible hand-selected values.

Then run controlled experiments.

### A/B experiment

Only change one major feature or one weight range at a time.

Example:

```text
Version A: mobility weight = 10
Version B: mobility weight = 15
```

Run enough self-play games to reduce noise, then compare win/loss/draw statistics.

### Keep an experiment log

Record:

```text
Version
Date
Changed feature
Old weight
New weight
Games played
Wins
Losses
Draws
Average score
Observed behavior
```

The final project documentation can use this as evidence for why the final heuristic weights were selected.

## 9. Tactical sanity checks

Remember that the heuristic is not the main tactical solver; search handles tactics. Still, the evaluator should not produce obviously bad incentives.

Check positions such as:

- A queen is en prise.
- A rook is hanging.
- A side has a dangerous passed pawn.
- A king has lost its pawn shield.
- A piece is trapped.
- One side has a bishop pair.

The search plus quiescence should normally recognize immediate tactics even if the static evaluator itself is not perfect.

## 10. Numerical scale

Keep ordinary position scores in a stable scale. Centipawn-like units are convenient.

Example interpretation:

```text
+100  ≈ White has a small advantage
+300  ≈ substantial positional/material advantage
+900  ≈ roughly queen-value advantage
```

These are only rough interpretations. The search does not require a perfect real-world conversion from score to winning probability.

Mate scores should be much larger than ordinary positional scores and should be handled by the search implementation with distance-to-mate conventions.

## 11. Interaction with the search engine

The search process should conceptually look like:

```text
Negamax(position, depth):
    if depth == 0:
        return Quiescence(position)

    generate moves
    order moves

    for move in moves:
        make move
        score = -Negamax(child, depth - 1)
        unmake move
        update alpha/best score

    return best score
```

Quiescence eventually calls:

```cpp
return evaluate(position);
```

Therefore the evaluator must be fast. It may be called hundreds of thousands or millions of times.

## 12. Performance rules for the evaluator

Prefer:

- Integer arithmetic where practical
- Precomputed tables
- Bitboard operations
- Incremental state only when complexity is justified
- Avoid heap allocation inside `evaluate()`
- Avoid logging/printing inside `evaluate()`
- Avoid expensive string operations

A complex but 50x slower evaluator can make the entire engine weaker because the search becomes much shallower.

## 13. How another AI should help

When asking another AI to design or improve the heuristic, provide this file plus the current `Position` and board representation APIs.

Ask it to:

1. Propose a small number of meaningful features.
2. Explain each feature mathematically.
3. Suggest reasonable initial weights and units.
4. Check for double counting.
5. Make the evaluator phase-aware where useful.
6. Keep runtime low.
7. Produce C++20 code that matches the actual `Position` API.
8. Propose tests for each feature.
9. Suggest an experiment plan for tuning.
10. Never alter the search algorithm unless explicitly requested.

A useful prompt is:

```text
You are helping implement the evaluation function for a C++20 classical chess engine.
The engine uses Negamax + Alpha-Beta, iterative deepening, quiescence search,
Zobrist hashing, a transposition table, and move ordering.

The evaluator is isolated in heuristic.hpp/heuristic.cpp and exposes:
    int evaluate(const Position& position);

The instructor requires the heuristic to be designed by the student. There is no
machine learning component at this stage.

Design/review the heuristic using material, piece-square positioning, mobility,
king safety, pawn structure, center control, development, piece activity, passed
pawns, and game-phase awareness where appropriate. Keep the code fast and avoid
double-counting. Give the mathematical formula, recommended initial weights,
reasoning, edge cases, and unit tests. Adapt everything to the supplied Position API.
Do not replace the search engine with Stockfish or another external engine.
```

## 14. Questions the project team should eventually answer

Before freezing the heuristic, answer:

- Which features gave the largest Elo/win-rate improvement?
- Which features were removed because they hurt search strength?
- What are the final weights?
- How is game phase calculated?
- How are mirrored piece-square tables handled?
- How are mobility and king-zone attacks computed?
- How was the heuristic tested independently of search?
- How was it compared against earlier heuristic versions?
- Does the evaluator stay fast enough at tournament time controls?

## 15. Deliverable expected from the heuristic work

The final heuristic implementation should contain:

```text
1. Feature definitions
2. Mathematical formula
3. Weight table
4. Game-phase logic
5. C++20 implementation
6. Unit tests / position tests
7. Tuning log
8. Short explanation suitable for viva/presentation
```

The heuristic is intentionally a separate work package so the team can iterate on it without destabilizing the rest of the chess engine.
