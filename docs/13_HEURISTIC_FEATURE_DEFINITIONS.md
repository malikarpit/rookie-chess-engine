# 13 — HEURISTIC FEATURE DEFINITIONS

## 1. Purpose

This document is the detailed feature-level specification for the custom evaluator.

All constants remain provisional until empirical testing.

---

# 2. Global Evaluation Model

Define a White-centric intermediate score:

```text
Ewhite(P)
```

Then:

```text
E(P) =
    Ewhite(P)          if White to move
   -Ewhite(P)          if Black to move
```

The evaluator therefore integrates naturally with Negamax.

---

# 3. Material

## 3.1 Initial values

```text
Pawn    100
Knight  320
Bishop  330
Rook    500
Queen   900
King      0
```

## 3.2 Formula

```text
Material =
100  * (whitePawns   - blackPawns)
+320 * (whiteKnights - blackKnights)
+330 * (whiteBishops - blackBishops)
+500 * (whiteRooks   - blackRooks)
+900 * (whiteQueens  - blackQueens)
```

## 3.3 Rationale

Material is the most direct representation of captured resources.

## 3.4 Tuning

Piece values should be centrally configurable.

Experiments may test:

```text
Bishop 330 -> 340
Knight 320 -> 315
Rook 500 -> 510
```

without changing evaluator code.

## 3.5 Edge cases

- Promotion creates the promoted piece value.
- Captured pieces immediately disappear from material.
- King never contributes ordinary material.

---

# 4. Piece-Square Tables

## 4.1 Purpose

PSTs encode coarse positional preferences for each piece.

A PST should never be interpreted as a complete positional evaluation. It is one component.

## 4.2 Separate phase tables

Each piece uses:

```text
PST_opening[piece][square]
PST_endgame[piece][square]
```

## 4.3 Interpolation

For a square:

```text
PST(square) =
    (1 - phase) * openingValue
    + phase * endgameValue
```

## 4.4 Piece symmetry

White and Black use the same semantic table after appropriate board mirroring.

A helper should transform squares so a single table can represent both colors.

## 4.5 Recommended initial sourcing philosophy

The first tables may be seeded from established chess positional principles, but the project's final values should be treated as configurable parameters and experimentally tuned.

The report should clearly distinguish:

```text
initial baseline
vs
experimentally selected final values
```

## 4.6 Typical principles

### Pawns
- advancement usually rewarded,
- central pawns can receive positional emphasis,
- endgame advancement matters more.

### Knights
- central squares better than edges,
- strong outposts may be rewarded independently.

### Bishops
- useful diagonals,
- activity can improve with open positions.

### Rooks
- active files/ranks are valuable,
- seventh-rank activity can be rewarded independently.

### Queens
- activity is generally useful,
- excessive early queen exposure should not be rewarded by PST alone.

### King
- opening safety,
- endgame activity.

---

# 5. Mobility

## 5.1 Definition

Use full legal move count.

```text
WhiteMobility = number of legal White moves
BlackMobility = number of legal Black moves
MobilityRaw = WhiteMobility - BlackMobility
```

## 5.2 Weight

```text
MobilityScore = MobilityRaw * mobilityWeight
```

The weight may be phase-dependent.

## 5.3 Why legal rather than pseudo-legal?

Pinned pieces and king restrictions can make apparent moves unavailable.

Legal mobility measures usable activity.

## 5.4 Computational note

If the current Position already has legal move generation for the side to move, reuse it.

For the opponent's mobility, avoid unnecessarily rebuilding large structures on every evaluation if an efficient strategy is available.

A later optimization may calculate mobility using legal attack/move masks rather than allocating full Move vectors.

## 5.5 Edge cases

- A side in check can have very low legal mobility.
- A checkmate position is terminal and should be handled outside ordinary mobility scoring.
- Stalemate is terminal.

---

# 6. King Safety

## 6.1 King zone

Define an immediate king zone around the king, normally the king square plus adjacent squares.

The exact zone geometry should be centralized.

## 6.2 Pawn shield

For the three files around the king file, inspect friendly pawns on appropriate nearby ranks.

Signals:

```text
intact shield -> positive
missing shield pawn -> penalty
advanced/damaged shield -> smaller or contextual penalty
```

The model should avoid assuming every advanced pawn is bad in every position.

## 6.3 Open files

An open file contains no pawns from either side.

A semi-open file contains no friendly pawn for the king's side.

Files adjacent to the king receive a king-safety penalty, particularly when enemy heavy pieces can exploit them.

## 6.4 Enemy king-zone attacks

Count attacks from enemy pieces into the king zone.

Example conceptual weights:

```text
pawn    low
knight  medium
bishop  medium
rook    high
queen   very high
```

These are tunable coefficients, not permanent values.

## 6.5 Formula concept

```text
KingSafetyWhite =
    shieldScoreWhite
  - nearbyOpenFileDangerWhite
  - enemyKingZoneAttackScoreWhite
```

Black is evaluated analogously.

Then:

```text
KingSafetyRaw =
    KingSafetyWhite - KingSafetyBlack
```

## 6.6 Explicit exclusions

Do not include full king tropism or virtual mobility in the first implementation.

---

# 7. Pawn Structure

## 7.1 Doubled pawns

For each file, if a side has more than one pawn on that file:

```text
extra pawns -> penalty
```

Possible formula:

```text
doubledPenalty = (pawnCountOnFile - 1) * coefficient
```

Sum across files.

## 7.2 Isolated pawns

A pawn is isolated if there is no friendly pawn on an adjacent file.

Each isolated pawn receives a penalty.

## 7.3 Backward pawns

A backward pawn is a pawn that lags its neighboring friendly pawns and cannot safely advance because of opposing control.

Because formal definitions vary, the implementation must define one deterministic operational test.

The initial test should be conservative to avoid false positives.

## 7.4 Connected pawns

A connected pawn has friendly pawn support on an adjacent file with a relevant rank relationship.

Provide a modest bonus.

Avoid excessively rewarding connectedness when the pawns are already counted as strong passed pawns separately.

## 7.5 Exclusion

Passed pawns are not counted as a general pawn-structure bonus. They are evaluated by the dedicated passed-pawn term.

---

# 8. Center Control

## 8.1 Region

The extended region is:

```text
c3 d3 e3 f3
c4 d4 e4 f4
c5 d5 e5 f5
c6 d6 e6 f6
```

Core squares:

```text
d4 e4 d5 e5
```

## 8.2 Occupancy

A side receives a bonus when it occupies a central square.

Core-center occupancy is worth more.

## 8.3 Control

A side also receives a bonus for attacking central squares.

Core center attacks receive higher weight.

## 8.4 Formula concept

```text
CenterWhite =
    occupancyBonusWhite
  + attackBonusWhite

CenterBlack =
    occupancyBonusBlack
  + attackBonusBlack

CenterRaw = CenterWhite - CenterBlack
```

## 8.5 Phase

Center importance should generally decline as the position transitions toward endgame.

---

# 9. Development

## 9.1 Signals

Possible development indicators:

```text
minor piece left original square
minor piece developed
king castled
major pieces connected after development
```

Only signals that can be defined reliably should enter the final implementation.

## 9.2 Opening focus

Development weight is high in the opening and fades with phase.

Conceptually:

```text
DevelopmentEffective =
    DevelopmentRaw * (1 - phase)
```

A small floor can be set to zero rather than negative.

## 9.3 Avoiding bad incentives

Do not reward moving a piece simply because it left its original square.

A move like:

```text
Nh3
```

should not automatically receive the same "development" value as a strategically useful developed knight.

PST and other activity terms must interact with this feature.

---

# 10. Piece Activity

## 10.1 Rook on open file

Reward a rook occupying a file with no pawns.

A higher value can be used if the rook also has meaningful mobility.

Initial v1 should use the simpler condition.

## 10.2 Rook on 7th/2nd rank

Reward:

```text
White rook on rank 7
Black rook on rank 2
```

especially when enemy pawns/king are meaningfully affected.

Do not make this bonus so large that the rook ignores hanging-piece tactics.

## 10.3 Bishop pair

If one side has both bishops:

```text
bishopPairBonus > 0
```

The bonus is modest because other features already measure bishop activity.

## 10.4 Knight outpost

A candidate knight outpost should satisfy a conservative test:

- knight occupies advanced territory,
- enemy pawn cannot directly attack the square,
- the knight is not simply trapped,
- optionally there is friendly support.

The exact definition must be deterministic.

## 10.5 Excluded

Do not include:

- connected rooks,
- trapped-piece penalties.

until they are separately tested.

---

# 11. Passed Pawns

## 11.1 Passed definition

A pawn is passed when no opposing pawn can stop its forward progress according to the chosen file/adjacent-file definition.

The implementation must handle both colors symmetrically.

## 11.2 Advancement

Use a nonlinear rank-based bonus.

Conceptually:

```text
rank 2/7 -> small
rank 4/5 -> larger
rank 6/3 -> very large
```

for the relevant color.

The curve should be configurable.

## 11.3 Protection

A protected passed pawn receives an additional bonus.

Protection can include:

- adjacent friendly pawn support,
- reliable friendly-piece protection if explicitly chosen.

The baseline should start with a clear pawn-support definition.

## 11.4 Enemy king proximity

A passed pawn is less valuable if the enemy king can immediately block or attack it.

The initial model should use a proximity adjustment rather than full blockade search.

## 11.5 Endgame scaling

Passed-pawn importance increases with phase.

Conceptually:

```text
PassedPawnEffective =
    PassedPawnRaw * passedPawnPhaseMultiplier
```

where the multiplier grows toward endgame.

## 11.6 Avoiding double counting

The passed pawn may receive PST and pawn-structure contributions as well.

Therefore the dedicated passed-pawn bonus should remain moderate.

---

# 12. Game Phase

## 12.1 Piece phase weights

```text
Knight = 1
Bishop = 1
Rook   = 2
Queen  = 4
```

## 12.2 Current phase

Calculate total remaining weighted non-pawn material for both sides.

A common style of normalization is:

```text
rawPhase = weightedMaterialRemaining
```

Then map it to:

```text
phase = 1 - rawPhase / initialMaxPhase
```

with clamping to `[0,1]`.

The exact initial maximum must be derived from the chosen starting position and should be treated as a constant.

## 12.3 Interpretation

```text
phase = 0 -> opening
phase = 1 -> endgame
```

## 12.4 Linear interpolation

```text
interpolatedWeight =
    openingWeight * (1 - phase)
  + endgameWeight * phase
```

## 12.5 Why not move number?

Because exchanges can make move number a poor proxy for position complexity.

---

# 13. Feature Interaction

The evaluator should not simply maximize each feature independently.

Examples:

```text
Material advantage
    should remain dominant

King safety
    can make an otherwise equal position strongly favorable

Passed pawn
    becomes more valuable after simplification

Development
    fades as the game progresses
```

These interactions are handled primarily by weighting and phase scaling.

---

# 14. Initial Relative Strength Hierarchy

The evaluator should conceptually follow:

```text
Terminal mate scores
        >
major material differences
        >
strong tactical/king-safety effects
        >
major positional advantages
        >
small positional bonuses
```

This is not a literal ordering rule. It is a tuning philosophy.

---

# 15. Feature Edge-Case Policy

For every feature, explicitly answer:

```text
What happens when there are no pieces of the relevant type?
What happens in an endgame?
What happens in check?
What happens after castling?
What happens after promotion?
What happens when multiple features overlap?
```

This should be part of implementation review.

---

# 16. Heuristic Status

This document defines the intended feature mathematics.

**The complete production implementation is TO BE INCLUDED LATER.**
