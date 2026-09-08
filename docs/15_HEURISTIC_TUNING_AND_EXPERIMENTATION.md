# 15 — HEURISTIC TUNING AND EXPERIMENTATION

## 1. Purpose

This document defines how the custom heuristic should be improved without turning tuning into random guesswork.

The objective is not to prove that one set of numbers is universally correct.

The objective is to identify a configuration that performs well against the tournament's relevant opponents while remaining explainable and reproducible.

---

# 2. Baseline Principle

Every experiment needs a known baseline.

A baseline includes:

```text
engine version
search configuration
time control
hardware
piece values
all heuristic weights
all PSTs
phase parameters
```

Without a frozen baseline, results cannot be meaningfully compared.

---

# 3. Experimental Hierarchy

Tune in layers:

```text
Layer 1: Correctness
Layer 2: Feature sign
Layer 3: Rough magnitude
Layer 4: Relative feature weights
Layer 5: Phase behavior
Layer 6: Search interaction
Layer 7: Tournament configuration
```

Do not attempt fine tuning before feature correctness is established.

---

# 4. Heuristic Ablation

A powerful method is to compare:

```text
baseline
+
one feature
```

For example:

```text
Engine A:
Material + PST

Engine B:
Material + PST + Mobility
```

If B performs better across a controlled batch, mobility has evidence of positive contribution.

---

# 5. Feature Isolation Tests

Before engine-vs-engine testing, create positions where a feature is clearly expected to move the evaluation.

Example:

```text
Position A:
same material
White has an intact king shield

Position B:
same material
White king shield damaged
```

Expected:

```text
A > B for White
```

This checks direction before strength.

---

# 6. Tactical vs Positional Test Separation

Use two test classes.

## Tactical
Positions where search should dominate:

- mate,
- hanging queen,
- forks,
- forced captures,
- promotions.

## Positional
Positions where the evaluator should distinguish:

- good/bad pawn structure,
- open-file rook,
- bishop pair,
- knight outpost,
- king safety,
- passed pawn.

This avoids judging evaluator quality from tactical positions that search should solve.

---

# 7. One Change at a Time

Whenever possible:

```text
baseline
    vs
candidate
```

with one major conceptual change.

Example:

```text
Bishop value:
330 -> 340
```

is easier to interpret than simultaneously changing:

```text
bishop value
mobility
king safety
PST
passed-pawn weight
```

---

# 8. Engine-vs-Engine Testing

When testing evaluator changes:

```text
Engine A = baseline
Engine B = candidate
```

Use:

- same search limits,
- same hardware,
- same opening set,
- same color allocation,
- enough games for noise to average out.

Alternate colors.

---

# 9. Opening Control

Do not judge a heuristic only from a single opening.

Use a fixed opening suite for experiments.

The suite should contain:

- open positions,
- semi-open positions,
- closed positions,
- opposite-side castling where possible,
- endgame transitions,
- tactical openings.

Opening selection should remain identical between candidate and baseline.

---

# 10. Metrics

Track:

```text
wins
losses
draws
score percentage
average search depth
nodes
NPS
average move time
```

Optional:

```text
TT hit rate
quiescence nodes
beta cutoffs
evaluation feature distributions
```

---

# 11. Score Percentage

A common comparison metric:

\[
ScorePercent =
\frac{Wins + 0.5(Draws)}
{Games}
\]

Example:

```text
60 wins
20 draws
20 losses
```

gives:

\[
(60 + 10)/100 = 70\%
\]

This is easier to compare than win count alone.

---

# 12. Color Balance

A configuration should not be accepted solely because it performs well as White.

Record results separately:

```text
White score
Black score
overall score
```

Significant color imbalance may indicate:

- evaluation sign bug,
- opening bias,
- time-management issue,
- search asymmetry.

---

# 13. Statistical Caution

Small samples can be noisy.

For example:

```text
10 games
8 wins
```

does not prove an evaluator is universally better.

Prefer larger batches when resources permit.

Tournament practical constraints should determine how many games are feasible.

---

# 14. Parameter Search

After the feature set is stable, perform structured searches.

Example:

```text
mobility weight:
5
10
15
20
25
```

Run each configuration against the same baseline.

Keep the best candidate.

---

# 15. Coarse-to-Fine Tuning

Recommended:

```text
10
20
30
40
```

then around the best region:

```text
18
20
22
24
```

This is much cheaper than searching every possible integer.

---

# 16. Material Value Experiments

Initial:

```text
P 100
N 320
B 330
R 500
Q 900
```

Possible candidate tests:

```text
Bishop 320–350
Knight 300–340
Rook 480–520
Queen 880–920
```

The exact search range should stay conservative until more evidence exists.

---

# 17. PST Experiments

Do not tune all 64 squares of every piece simultaneously.

Use grouped changes first:

```text
center bonus
edge penalty
advanced pawn bonus
king centralization
rook 7th
```

Later individual entries can be tuned if necessary.

---

# 18. Phase Experiments

Test:

- phase normalization,
- opening weights,
- endgame weights,
- development fade,
- passed-pawn growth,
- king-safety fade.

A useful diagnostic is to plot or print:

```text
feature weight vs phase
```

during development.

---

# 19. Feature Budgeting

Every feature has a potential influence range.

A feature should not routinely exceed the score impact expected for its chess concept.

For example:

```text
bishop pair bonus
```

should not accidentally outweigh a minor-piece deficit.

When a feature creates pathological behavior, reduce its weight before redesigning the entire feature.

---

# 20. Feature Interaction Tests

After individual tuning, test combinations.

Examples:

```text
mobility + PST
king safety + activity
passed pawn + king activity
pawn structure + passed pawn
center + development
```

A feature that looks good alone may become harmful when combined with another feature because both reward the same underlying property.

---

# 21. Regression Suite

Every accepted evaluator change should be tested against positions from earlier experiments.

Maintain a fixed set:

```text
HEUR-REG-001
HEUR-REG-002
...
```

Each has an expected qualitative result.

Example:

```text
White has a passed pawn -> score should be positive for White
```

Exact numerical values should only be frozen when intentional.

---

# 22. Experiment Naming

Use IDs:

```text
HE-001
HE-002
HE-003
```

and version the engine:

```text
v0.6.1
v0.6.2
```

The combination makes results traceable.

---

# 23. Recommended Experiment Order

```text
1. Verify material values
2. Verify PST direction
3. Add mobility
4. Tune mobility
5. Add king safety
6. Tune king safety
7. Add pawn structure
8. Add center
9. Add development
10. Add activity
11. Add passed pawns
12. Introduce phase interpolation
13. Tune phase-dependent weights
14. Joint regression
15. Search optimization
16. Tournament testing
```

---

# 24. Search Configuration Must Stay Fixed

When comparing heuristic versions, keep search identical.

Otherwise:

```text
candidate wins
```

could actually mean:

```text
candidate had stronger search, not stronger evaluation
```

For example, do not change:

```text
depth
TT size
move ordering
quiescence policy
```

during a pure heuristic experiment.

---

# 25. Evaluation Instrumentation

A development build should optionally print:

```text
Material:       +320
PST:             +45
Mobility:        +18
KingSafety:      -30
PawnStructure:   +12
Center:            +8
Development:      +15
Activity:         +10
PassedPawns:       +0
--------------------------------
White-centric:   +398
Side-to-move:    +398
```

This is extremely useful when debugging a surprising engine move.

---

# 26. Sanity Checks

Before an evaluator release, verify:

### Material symmetry

Swapping colors should flip the score.

### Side-to-move symmetry

Same board, opposite side to move should flip the score if the evaluator convention is side-to-move based.

### Phase monotonicity

Exchanging non-pawn material should move phase toward endgame.

### Feature disabling

Turning a feature off should remove only that feature's intended contribution.

---

# 27. Guarding Against Overfitting

Do not tune exclusively against a handful of positions or one opponent.

Use:

```text
training/optimization positions
+
held-out test positions
+
engine-vs-engine games
```

Even without ML, this separation reduces accidental over-specialization.

---

# 28. Tournament Optimization

Near tournament time, freeze:

```text
code version
parameters
search settings
TT size
time manager
opening behavior
```

Then run a final regression suite.

Do not continue untracked parameter edits after the release candidate is frozen.

---

# 29. Experiment Log

For every accepted change record:

```text
Experiment ID
Date
Baseline commit
Candidate commit
Hypothesis
Parameter changed
Reason
Test conditions
Games
Wins
Draws
Losses
Score percentage
Depth/NPS effects
Decision
```

---

# 30. Definition of a Successful Heuristic Change

A change is successful when it:

- preserves correctness,
- behaves as intended on feature tests,
- does not cause obvious pathological play,
- provides measurable benefit in engine testing or improves a known weakness,
- remains computationally reasonable,
- is reproducible.

---

# 31. Heuristic Tuning Is Empirical

The project should explicitly state:

> Initial values are informed baselines; final values are selected using controlled experiments.

This is both scientifically defensible and appropriate for a student engine.

---

# 32. Current Heuristic Status

The full heuristic implementation and final numerical weight set remain:

**TO BE INCLUDED LATER.**
