# 14 — GAME PHASE AND TAPERED EVALUATION

## 1. Purpose

This document specifies the engine's continuous game-phase model and how phase changes evaluation behavior.

---

# 2. Why Game Phase Exists

The same chess feature can have different importance at different stages.

Examples:

```text
Development:
very important early
almost irrelevant late

King safety:
important while queens/heavy pieces remain
less important after massive simplification

Passed pawns:
moderate in middlegame
extremely important in endgame

King activity:
usually restrained early
strongly rewarded in endgame
```

A single static weight would therefore be less expressive.

---

# 3. Phase Source

The phase is derived from remaining non-pawn material rather than fullmove number.

Piece weights:

```text
Knight 1
Bishop 1
Rook   2
Queen  4
```

Pawns are excluded because pawn count changes do not represent game complexity in the same way as removal of major/minor pieces.

Kings are excluded because they always remain present.

---

# 4. Raw Phase Quantity

Let:

```text
N = total remaining knights
B = total remaining bishops
R = total remaining rooks
Q = total remaining queens
```

Then:

\[
PhaseMaterial = 1N + 1B + 2R + 4Q
\]

This is calculated for both sides together.

---

# 5. Initial Maximum

At the starting position:

```text
N = 4
B = 4
R = 4
Q = 2
```

Therefore:

\[
MaxPhase =
4(1) + 4(1) + 4(2) + 2(4)
\]

\[
MaxPhase = 4 + 4 + 8 + 8 = 24
\]

Thus the chosen architecture naturally produces a maximum phase material value of:

```text
24
```

---

# 6. Normalized Phase

Define:

\[
p = 1 - \frac{PhaseMaterial}{24}
\]

Then clamp:

\[
0 \le p \le 1
\]

So:

```text
starting-like material
    -> p approximately 0

much simplified material
    -> p approaches 1
```

A position cannot necessarily reach exactly 1 in all legal endgames because the kings are excluded from the formula and some material may remain, but the normalization gives the intended continuous scale.

---

# 7. Interpretation

```text
p = 0.00 -> opening-like
p = 0.25 -> early/mid transition
p = 0.50 -> middlegame-like
p = 0.75 -> late middlegame/endgame transition
p = 1.00 -> maximum theoretical simplification
```

These labels are descriptive, not hard buckets.

---

# 8. Linear Interpolation

For any phase-aware parameter:

\[
W(p)=(1-p)W_{open}+pW_{end}
\]

At:

```text
p = 0:
W = W_open

p = 1:
W = W_end
```

At:

```text
p = 0.5:
W = (W_open + W_end)/2
```

---

# 9. Why Linear?

Linear interpolation is chosen because it is:

- simple,
- deterministic,
- continuous,
- easy to explain,
- easy to debug,
- easy to tune,
- free of extra curve-shape parameters.

It is a strong baseline for a student engine.

---

# 10. When Linear Interpolation Is Appropriate

Good candidates:

- PST values,
- king-safety weights,
- mobility weights,
- center-control weights,
- development weights,
- passed-pawn multipliers,
- king-activity values.

The exact list is a tuning choice.

Not every feature must vary with phase.

---

# 11. Development Scaling

Development should be strongly opening-oriented.

A simple model:

\[
D_{effective} = (1-p)D_{raw}
\]

Since:

```text
p = 0 -> full development
p = 1 -> zero development
```

This gives smooth decay.

A small lower-order term may be retained if later experiments support it, but the baseline is zero at full endgame phase.

---

# 12. Passed-Pawn Scaling

Passed-pawn scoring should become more important toward the endgame.

A simple first model:

\[
PP_{effective}
=
PP_{raw}
\cdot
(a+b p)
\]

where `a` and `b` are tunable.

This is one way to avoid the passed-pawn term becoming disproportionately strong while queens and rooks are still active.

---

# 13. King Safety Scaling

King safety generally deserves stronger weights when powerful enemy pieces remain.

A basic model:

\[
KS_{effective}
=
(1-cp)KS_{opening}
+
(cp)KS_{endgame}
\]

with:

```text
KS_opening > KS_endgame
```

The exact relationship should be tuned rather than assumed.

---

# 14. PST Scaling

For each piece/square:

\[
PST =
(1-p)PST_{open}
+
pPST_{end}
\]

This allows the king, for example, to transition from safety-oriented placement to activity-oriented placement.

---

# 15. Phase-Dependent Feature Table

A conceptual starting table:

| Feature | Opening | Endgame |
|---|---:|---:|
| Material | High | High |
| PST | High | High |
| Mobility | Medium | High |
| King safety | High | Low |
| Pawn structure | Medium | High |
| Center | High | Low |
| Development | High | Zero |
| Piece activity | Medium | High |
| Passed pawns | Low/Medium | Very High |

These are design tendencies, not final numeric weights.

---

# 16. Phase and Tactical Search

The phase model is static.

It does not replace search.

For example:

```text
Passed pawn receives a strong endgame bonus
```

but if search discovers the pawn immediately falls to a tactical sequence, the search should see the actual consequence.

The heuristic describes the current position; search determines consequences.

---

# 17. Phase and Material

Material itself does not need ordinary opening/endgame interpolation.

A queen remains worth approximately its configured material value unless experiments intentionally change that value by phase.

What usually changes by phase is **positional value**, not the existence of the piece's basic material value.

---

# 18. Phase Smoothness

A desirable property is:

```text
small board-state material change
    ->
small phase change
    ->
small evaluation-weight change
```

This avoids artificial discontinuities.

---

# 19. Phase Edge Cases

## No queens but all other pieces remain

Phase increases somewhat, but position is not necessarily a pure endgame.

## Many pieces exchanged quickly

Phase can advance rapidly even if move number is low.

## Promotion

A newly promoted queen/rook/etc. increases weighted phase material.

The phase should therefore be recalculated from the actual current position.

---

# 20. Precomputation

The evaluator can precompute a small interpolation table:

```text
phaseIndex -> integer weights
```

if floating-point interpolation in the hot path proves expensive.

This is an optional optimization.

The initial implementation should prioritize correctness and transparent formulas.

---

# 21. Integer Arithmetic

Because search may call evaluation millions of times, integer arithmetic is preferred where practical.

One option is to represent phase on a fixed-point scale such as:

```text
0..256
```

and interpolate integer weights.

The exact fixed-point representation is an implementation optimization and should only be introduced if benchmarking justifies it.

---

# 22. Example

Suppose:

```text
phase = 0.25
opening weight = 40
endgame weight = 10
```

Then:

\[
W = 0.75(40) + 0.25(10)
\]

\[
W = 30 + 2.5 = 32.5
\]

The implementation can round or use fixed-point representation.

---

# 23. Why Not Three Hard Buckets?

A bucket design might say:

```text
0.00–0.33 opening
0.34–0.66 middlegame
0.67–1.00 endgame
```

This introduces sudden transitions.

Linear interpolation changes weights continuously.

---

# 24. Why Not Move Number?

Move number is not a reliable game-phase proxy.

Example:

```text
Move 12 with queens and rooks
```

can be far more complex than:

```text
Move 12 after mass exchanges
```

The phase model therefore reacts to actual material.

---

# 25. Future Alternative Curves

A later experiment may test:

```text
sigmoid
quadratic
piecewise nonlinear
```

But such curves add parameters and should not replace the linear baseline without measurable benefit.

---

# 26. Phase Validation

Create test positions with controlled exchanges:

```text
starting material
- one knight
- both bishops
- one rook
- both queens
- multiple exchanges
```

and verify that phase changes monotonically.

The evaluator should never report:

```text
more simplified position -> lower endgame phase
```

---

# 27. Phase Acceptance Criteria

Phase logic is accepted when:

- values stay in `[0,1]`,
- starting position is 0,
- the formula is deterministic,
- phase responds to remaining non-pawn material,
- interpolation is continuous,
- development fades as intended,
- passed-pawn influence grows as intended.
