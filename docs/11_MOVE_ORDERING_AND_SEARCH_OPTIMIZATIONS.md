# 11 — MOVE ORDERING AND SEARCH OPTIMIZATIONS

## 1. Purpose

Alpha-Beta pruning is strongly affected by the order in which moves are searched.

The same tree can require dramatically different numbers of nodes depending on whether strong moves are considered early.

This document defines the initial move-ordering system and the optimization policy.

---

# 2. Principle

Move generation answers:

> Which moves are legal?

Move ordering answers:

> Which legal move should be searched first?

Ordering must never remove or alter legal moves.

---

# 3. Primary Ordering Priority

The initial priority is:

```text
1. Transposition-table move
2. Strong captures
3. Promotions
4. Killer moves
5. History-heuristic moves
6. Other quiet moves
```

Checks may receive additional ordering treatment after baseline testing.

---

# 4. Transposition Move

If the TT contains a best move for the position:

```text
try TT move first
```

Why:

The previous search already considered it strong at a related or equal search depth.

This often produces an early Alpha-Beta cutoff.

---

# 5. Capture Ordering

A useful baseline is MVV-LVA:

```text
Most Valuable Victim
-
Least Valuable Attacker
```

Example:

```text
queen captured by pawn
```

should receive high priority.

However, pure MVV-LVA is not a complete tactical evaluation.

A later implementation may incorporate a static-exchange analysis if beneficial.

---

# 6. Promotions

Promotions are highly forcing.

Ordering should distinguish:

```text
promotion with capture
promotion without capture
```

and prefer tactically powerful promotions.

Queen promotions naturally receive strong priority, but underpromotions must remain legal options.

---

# 7. Killer Move Heuristic

A killer move is a quiet move that previously caused a beta cutoff at a particular search depth.

Conceptually:

```text
killer[depth][slot]
```

Keep a small number of killer candidates per depth.

Typical behavior:

```text
new cutoff
    ->
store quiet move
    ->
try it early at the same depth later
```

---

# 8. Killer Rules

Only suitable quiet moves should normally be stored as killer moves.

Captures already have stronger dedicated ordering mechanisms.

This avoids polluting killer slots with moves that are strong for reasons already represented elsewhere.

---

# 9. History Heuristic

Maintain a score associated with quiet moves.

Conceptually:

```text
history[from][to]
```

or a richer key.

When a move succeeds in causing useful cutoffs, increase its history score.

When repeatedly searched without success, it should not accumulate unlimited values.

Therefore the implementation needs either:

- bounded scores,
- aging,
- or a damping/update formula.

---

# 10. History Score Concept

A simple update may resemble:

```text
history += bonus
```

with a later penalty or scaling when appropriate.

A stronger implementation can use a gravity-style bounded update so scores converge rather than overflow.

The exact update formula should be treated as tunable.

---

# 11. Move Scoring Function

A practical ordering function can assign categories:

```text
TT move                -> very high
winning tactical cap   -> high
promotion              -> high
killer                  -> medium-high
history quiet           -> history score
remaining quiet         -> low
```

The exact numeric offsets are implementation details.

Avoid enormous arbitrary differences that could accidentally override obviously better tactical ordering.

---

# 12. PV Move

The principal variation move from the previous iteration can be treated with essentially TT-like priority.

At the root and during iterative deepening:

```text
previous best
        ->
search early
```

This often makes later iterations more efficient.

---

# 13. Checks

Checks are forcing moves and may deserve elevated ordering.

However, generating and scoring every checking move specially can add complexity.

Recommended policy:

1. Start with TT/captures/promotions/killer/history.
2. Benchmark.
3. Add check ordering if tactical test performance suggests a benefit.

---

# 14. Static Capture Ordering

Captures can be given a score based on:

```text
victim value
attacker value
promotion value
```

A future Static Exchange Evaluation (SEE) can determine whether a nominally good capture actually loses material.

SEE is an optional later enhancement, not required for the first implementation.

---

# 15. Why Ordering Matters

Consider:

```text
Move A = excellent
Move B = poor
Move C = poor
...
```

If A is searched first, Alpha-Beta can often establish a strong bound early.

If A is searched last, the engine may spend time completely analyzing B, C and many other moves first.

Therefore:

```text
better ordering
    ->
more cutoffs
    ->
fewer nodes
    ->
greater depth
    ->
stronger play
```

---

# 16. Search Optimization Layers

Optimizations should be added in this order:

```text
Correct move generation
        |
Alpha-Beta
        |
Iterative deepening
        |
Basic move ordering
        |
TT
        |
Killer moves
        |
History heuristic
        |
Benchmark
        |
Optional advanced pruning
```

This order allows each improvement to be measured.

---

# 17. Instrumentation

Record:

```text
total nodes
ordered nodes
beta cutoffs
cutoff at first move
TT move success
killer move success
history move success
```

A particularly useful metric:

```text
first-move cutoff rate
```

because good ordering should make strong moves appear early.

---

# 18. Killer Table Structure

Conceptually:

```text
killer[ply][0]
killer[ply][1]
```

A small number of entries per ply is sufficient initially.

When a new quiet move causes a cutoff:

```text
killer[ply][1] = killer[ply][0]
killer[ply][0] = newMove
```

The implementation must ensure the move is legal in the current position before attempting it as an ordering candidate. Ordering data must never bypass legality generation.

---

# 19. History Heuristic Scope

The simplest useful key:

```text
piece/from/to
```

or:

```text
from/to
```

The more detailed the key, the more memory and complexity are introduced.

Start simple, benchmark, then refine only if necessary.

---

# 20. Ordering Architecture

Recommended design:

```text
generate legal moves
        |
        v
score each move for ordering
        |
        v
partial/full sort
        |
        v
search in descending priority
```

For larger move lists, a selection-based approach may be faster than fully sorting every move.

The first implementation can use a simple sort for correctness and simplicity, followed by profiling.

---

# 21. Do Not Optimize Prematurely

Do not simultaneously add:

- null move,
- LMR,
- SEE,
- aspiration windows,
- PVS,
- multiple pruning rules,

before validating the baseline engine.

Every additional optimization expands the set of possible bugs.

---

# 22. Optional Advanced Optimizations

Only after baseline performance is measured:

## Principal Variation Search

Search the first candidate with a full window and later candidates with narrower windows.

## Aspiration Windows

Start around the previous iteration's score rather than using the full infinite window.

## Late Move Reductions

Reduce search depth for late, quiet moves under carefully defined conditions.

## Null Move Pruning

Assume the side to move can pass temporarily and test whether the position is still strong enough.

## Static Exchange Evaluation

Analyze tactical captures without full tree search.

These are advanced engine techniques and should remain experimental.

---

# 23. Optimization Safety Rules

Every optimization must preserve:

```text
legal move correctness
make/unmake correctness
terminal correctness
score convention
mate scoring
timeout safety
```

An optimization is rejected if it produces unexplained tactical regressions or illegal moves.

---

# 24. Benchmark Protocol

For every optimization:

```text
Baseline engine
vs
Candidate engine
```

Use:

- identical hardware,
- identical time control,
- identical opening set,
- same random/deterministic settings,
- sufficiently large game batch.

Record:

```text
nodes
NPS
depth
win/loss/draw
tactical test results
```

---

# 25. Optimization Acceptance

A search optimization should be kept when it demonstrates one or more of:

- more nodes/second with stable correctness,
- greater average search depth,
- more effective pruning,
- improved tactical performance,
- better engine-vs-engine result,

without unacceptable complexity or instability.

---

# 26. Final Search Stack

The planned tournament baseline is:

```text
Iterative Deepening
        |
        v
Root Search
        |
        v
Negamax
        |
        +--> Alpha-Beta
        +--> Quiescence
        +--> Transposition Table
        +--> Zobrist Hashing
        +--> TT Move Ordering
        +--> Capture Ordering
        +--> Killer Moves
        +--> History Heuristic
        |
        v
Custom Heuristic
```

This is the search foundation on which the later tournament tuning will operate.
