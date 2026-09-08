# 08 — SEARCH ENGINE ARCHITECTURE

## 1. Purpose

This document defines the architecture of the engine's adversarial search subsystem.

The search subsystem is responsible for selecting a move by exploring possible future positions and comparing the resulting positions with the custom evaluator.

The search subsystem is **not** responsible for implementing chess rules or feature-specific evaluation.

---

# 2. Search Objective

Given:

- a valid current position,
- a side to move,
- a search constraint,
- and a static evaluator,

the search engine shall return the strongest move found within the available resources.

Conceptually:

```text
Position P
   |
   v
Generate legal moves
   |
   v
Order moves
   |
   v
Explore candidate trees
   |
   v
Evaluate leaf/tactical positions
   |
   v
Propagate scores
   |
   v
Select best root move
```

---

# 3. Search Components

The search subsystem consists of:

```text
Search Controller
|
+-- Iterative Deepening
|
+-- Root Search
|
+-- Negamax
|      |
|      +-- Alpha-Beta
|      |
|      +-- Quiescence
|
+-- Move Ordering
|
+-- Transposition Table
|
+-- Time Manager
|
+-- Search Statistics
```

---

# 4. Search/Chess-Core Boundary

The search engine requires the chess core to provide operations equivalent to:

```cpp
generateLegalMoves(position)
makeMove(position, move, state)
unmakeMove(position, move, state)
isInCheck(position)
isTerminal(position)
```

The search must not know how those operations are implemented.

---

# 5. Search/Evaluator Boundary

The search engine requires:

```cpp
Score evaluate(const Position& position);
```

The evaluator must be deterministic.

The search engine shall not know whether the score comes from:

- material,
- PSTs,
- mobility,
- king safety,
- pawn structure,
- or another approved feature.

This boundary is essential because the heuristic is expected to be independently modified and experimented with.

---

# 6. Score Convention

A single score convention must be used consistently throughout the engine.

Recommended convention:

> Search scores are expressed from the perspective of the side to move at the node.

This fits Negamax naturally.

Example:

```text
White to move
good White position -> positive score

Black to move
same board from Black's perspective -> positive score
```

The recursive negation:

```text
childScore = -search(child)
```

automatically flips perspective.

The evaluator implementation must either:

1. already return the score from the side-to-move perspective, or
2. return an absolute White-centric score while the search converts it consistently.

The project should choose one convention and never mix them.

Recommended final choice:

```text
evaluate(position)
=> score from side-to-move perspective
```

This simplifies Negamax.

---

# 7. Terminal Score Convention

The engine should distinguish:

- ordinary positional scores,
- checkmate scores,
- draw scores.

A practical convention is:

```text
MATE_SCORE = very large positive value
```

and mate distance should be represented so that:

```text
mate sooner > mate later
```

for the winning side.

For example:

```text
mate in 1
```

should score better than:

```text
mate in 5
```

when both are otherwise equivalent.

One practical scheme is conceptually:

```text
MATE_SCORE - plyFromRoot
```

for winning mate scores.

The exact numerical value must be centralized.

---

# 8. Search Result

The root search should be able to return at least:

```text
bestMove
score
completedDepth
nodes
time
```

Development builds may additionally expose:

```text
principalVariation
ttHits
betaCutoffs
qNodes
```

The search result structure should distinguish between:

```text
completed search
```

and:

```text
search interrupted before completion
```

---

# 9. Search Controller

The Search Controller coordinates:

```text
position
+
limits
+
timer
+
search state
```

It starts iterative deepening and stores the last fully completed root result.

Conceptual lifecycle:

```text
start search
   |
   v
find initial fallback legal move
   |
   v
depth = 1
   |
   v
root search
   |
   +--> completed?
   |       |
   |      yes
   |       |
   |       v
   |  save best move
   |
   v
increase depth
   |
   v
repeat until stopped
```

---

# 10. Root Search

The root node differs slightly from interior nodes.

At root:

- all candidate moves may be searched,
- the best move must be retained,
- the principal variation begins with the root move,
- completed depth must be recorded,
- move ordering is particularly important.

Root search conceptually:

```text
for each legal root move:
    make move
    score = -negamax(...)
    unmake move

    if score > bestScore:
        bestScore = score
        bestMove = move
```

Alpha-Beta can still apply after the first root move.

---

# 11. Principal Variation

The principal variation (PV) is the sequence of moves currently considered best.

Example:

```text
e2e4 e7e5 g1f3 b8c6 f1b5
```

PV information is useful for:

- diagnostics,
- UCI `info`,
- move ordering,
- debugging,
- comparing iterative-depth results.

The final best move is the first move of the completed root PV.

---

# 12. Search State

A SearchContext should conceptually contain:

```text
Position reference
Search limits
Start time
Stop flag
Current root ply
Node counter
Current depth
Best completed move
PV storage
Transposition table reference
Killer table
History table
```

This state should be reset appropriately for each new search.

---

# 13. Search Termination

The search can terminate because:

- requested depth is reached,
- time budget expires,
- explicit stop command occurs,
- game position becomes terminal.

The timeout mechanism must be checked often enough to be responsive but not so frequently that it severely reduces NPS.

A common strategy is periodic checks based on node count.

---

# 14. Safe Timeout Behavior

Suppose:

```text
depth 7 = completed
depth 8 = currently searching
```

and time expires.

The engine should discard the incomplete depth-8 root result and return the depth-7 completed move.

This is one of the main reasons iterative deepening is used.

---

# 15. Search Tree Model

The logical tree is:

```text
                      Root
            /     /     |     \      \
          Move   Move   Move   Move   Move
           |      |      |      |      |
         reply  reply  reply  reply  reply
           |      |      |      |      |
          ...
```

The engine does not construct the entire tree in memory.

It performs depth-first traversal and stores only necessary state.

---

# 16. Alpha and Beta

At each node:

```text
alpha = best score that the maximizing side is already guaranteed
beta  = score beyond which the parent would never allow this line
```

In Negamax, the bounds are transformed naturally by recursion.

Initial root window:

```text
alpha = -INF
beta  = +INF
```

---

# 17. Cutoff

If:

```text
score >= beta
```

the node can return immediately because the parent will never choose a branch that permits this result.

This is called a **beta cutoff** or fail-high.

Move ordering is crucial because early strong moves produce more cutoffs.

---

# 18. Exact Score vs Bound

A searched node may produce:

- exact value,
- lower bound,
- upper bound.

This distinction is important when storing search results in the transposition table.

The search architecture therefore treats the TT as a source of bounded information rather than simply a cache of arbitrary numbers.

---

# 19. Search Window

The baseline implementation uses a full window:

```text
[-INF, +INF]
```

Further optimization such as:

- aspiration windows,
- principal variation search,

may be added later only after the baseline search is correct and benchmarked.

---

# 20. Quiescence Boundary

When normal depth reaches zero:

```text
if depth <= 0:
    return quiescence(...)
```

The quiescence search is responsible for extending tactical positions instead of relying immediately on a static evaluation.

---

# 21. Search Recursion Contract

Before recursive search:

```text
make(move)
```

After recursive search, regardless of result:

```text
unmake(move)
```

This must remain true for:

- normal return,
- cutoff,
- terminal node,
- timeout path.

Any exception in state restoration can corrupt the entire remaining search.

---

# 22. Memory Strategy

The primary recursive search state should avoid heap allocation on every node.

Preferred:

- fixed-size or reusable move buffers where practical,
- stack-local small structures,
- reusable state arrays,
- preallocated TT.

---

# 23. Search Statistics

The engine should be capable of recording:

```text
nodes
qNodes
completedDepth
time
NPS
TT probes
TT hits
TT cutoffs
beta cutoffs
```

These statistics should not materially distort release performance.

---

# 24. Search Pipeline Summary

```text
Search()
  |
  +-- find fallback legal move
  |
  +-- initialize timer/context
  |
  +-- depth = 1
  |
  +-- iterative deepening
        |
        +-- root search
              |
              +-- move ordering
              |
              +-- Negamax
                    |
                    +-- TT probe
                    |
                    +-- terminal detection
                    |
                    +-- depth check
                    |
                    +-- quiescence
                    |
                    +-- recurse
                    |
                    +-- TT store
  |
  +-- return last completed best move
```

---

# 25. Future Search Extensions

Not part of the initial mandatory search architecture:

- Principal Variation Search / NegaScout.
- Aspiration windows.
- Null-move pruning.
- Late Move Reductions.
- Futility pruning.
- Singular extensions.
- Check extensions beyond the baseline quiescence strategy.
- Parallel search.

These should only be considered after baseline correctness and benchmarking.

---

# 26. Search Readiness Criteria

Search architecture is ready for full implementation when:

- score convention is frozen,
- terminal semantics are frozen,
- Position API works,
- legal move generation works,
- make/unmake works,
- evaluator interface exists,
- time-stop mechanism exists,
- search statistics can be measured.
