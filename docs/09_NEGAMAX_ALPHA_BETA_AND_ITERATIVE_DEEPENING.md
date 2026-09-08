# 09 — NEGAMAX, ALPHA-BETA AND ITERATIVE DEEPENING

## 1. Purpose

This document provides the mathematical and implementation-level specification for the core search algorithm.

---

# 2. Chess as a Zero-Sum Game

Chess is a two-player zero-sum game.

Ignoring rule-specific draw handling:

```text
One player's gain = the other player's loss.
```

Therefore a position can be represented by a single scalar score.

If:

```text
score(P) = +300
```

from White's perspective, then the corresponding score from Black's perspective is:

```text
-300
```

This property allows the Negamax formulation.

---

# 3. Minimax

The traditional Minimax structure is:

```text
MAX nodes -> White selects maximum
MIN nodes -> Black selects minimum
```

At a depth-limited search:

```text
MINIMAX(P) =
    max over White moves of
        min over Black replies of
            ...
```

The implementation does not need separate MAX and MIN functions.

---

# 4. Negamax Transformation

Because:

```text
min(x) = -max(-x)
```

the two-player zero-sum Minimax recursion can be expressed as:

```text
negamax(P) =
    max over legal moves M of
        -negamax(P after M)
```

This means every node is treated as a maximizing node from the current side's perspective.

---

# 5. Basic Negamax

Conceptual pseudocode:

```text
NEGAMAX(position, depth):

    if depth == 0:
        return evaluate(position)

    best = -INF

    for move in legalMoves(position):
        make(move)

        score = -NEGAMAX(position, depth - 1)

        unmake(move)

        best = max(best, score)

    return best
```

This is correct but inefficient because it explores many branches that cannot influence the result.

---

# 6. Alpha-Beta Negamax

Add two bounds:

```text
alpha = lower bound currently guaranteed
beta  = upper bound beyond which search can stop
```

Conceptual pseudocode:

```text
NEGAMAX(position, depth, alpha, beta):

    if depth == 0:
        return evaluate(position)

    best = -INF

    for move in orderedMoves(position):

        make(move)

        score = -NEGAMAX(
                    position,
                    depth - 1,
                    -beta,
                    -alpha
                )

        unmake(move)

        best = max(best, score)
        alpha = max(alpha, best)

        if alpha >= beta:
            break

    return best
```

---

# 7. Why Negated Bounds Are Used

At a child node the perspective changes.

The parent searches:

```text
[alpha, beta]
```

but the child sees the opposite perspective.

Therefore the child receives:

```text
[-beta, -alpha]
```

and its returned result is negated:

```text
score = -childScore
```

These two transformations maintain the correct perspective.

---

# 8. Alpha-Beta Cutoff

Suppose:

```text
alpha = +100
beta  = +200
```

and a searched child returns:

```text
score = +250
```

Then:

```text
alpha >= beta
```

becomes true after updating.

The remaining sibling moves do not matter for this node.

So search stops.

This is the beta cutoff.

---

# 9. Full Root Search

At the root:

```text
bestScore = -INF
bestMove = first legal move
alpha = -INF
beta = +INF
```

Each root move is searched.

If a move produces a better score:

```text
bestScore = score
bestMove = move
```

The root's completed result becomes the new fallback move for time management.

---

# 10. Terminal Detection

Before or during search, determine whether the position is terminal.

### Checkmate

If the side to move has no legal moves and is in check:

```text
loss for side to move
```

Return a strong negative score from the current perspective.

### Stalemate

If the side to move has no legal moves and is not in check:

```text
draw
```

Return draw score.

Additional draw rules may be incorporated after their exact tournament requirements are frozen.

---

# 11. Mate Distance

A common scoring principle:

```text
winning mate:
MATE_SCORE - distance

losing mate:
-MATE_SCORE + distance
```

The distance should be measured consistently using search ply.

This makes the engine prefer:

```text
mate in 1
```

over:

```text
mate in 3
```

and prefer delaying unavoidable mate when losing.

---

# 12. Depth

Depth represents remaining normal-search plies.

For example:

```text
depth 1
```

means analyze one move by the current side before reaching the evaluation boundary.

The exact implementation may define depth transitions around quiescence carefully, but the convention must remain consistent.

---

# 13. Iterative Deepening

Instead of one search:

```text
search depth 8
```

perform:

```text
depth 1
depth 2
depth 3
depth 4
...
```

After each completed iteration:

```text
completedDepth = depth
completedBestMove = currentBestMove
```

---

# 14. Why Iterative Deepening Is Needed

## Time safety

If depth 8 does not finish, depth 7 is already available.

## Better move ordering

The previous principal variation can be searched first at the next depth.

## Better diagnostics

The engine can report:

```text
depth
score
nodes
PV
```

after every completed iteration.

---

# 15. Pseudocode for Iterative Deepening

```text
SEARCH(root):

    legalMoves = generateLegalMoves(root)

    if empty:
        return terminal result

    fallback = first legal move
    completedScore = unknown

    for depth = 1 upward:

        result = ROOT_SEARCH(root, depth)

        if timed out:
            break

        fallback = result.bestMove
        completedScore = result.score
        completedDepth = depth

    return fallback
```

The key rule is:

> An incomplete iteration must not overwrite the last completed result.

---

# 16. Time Checking

Time should be checked:

- at root boundaries,
- periodically during Negamax,
- inside quiescence.

Checking every single node can be expensive.

A practical approach is:

```text
increment node counter

if node counter reaches check interval:
    inspect clock
```

The interval can be tuned experimentally.

---

# 17. Initial Fallback Move

Before deep search starts, the engine should have at least one legal fallback move whenever the position is non-terminal.

Possible strategy:

```text
generate legal moves
choose first legal move
```

Then the search improves it if time permits.

Move ordering should ideally provide a more sensible fallback after a shallow search.

---

# 18. Principal Variation Reuse

The best move from the previous iteration should be given very high ordering priority.

Example:

```text
Depth 5:
e2e4 is best.

Depth 6:
search e2e4 first.
```

This improves Alpha-Beta effectiveness.

---

# 19. Search Correctness Example

Suppose:

```text
Root
├── Move A -> +100
├── Move B -> +250
└── Move C -> +50
```

The engine returns:

```text
Move B
Score +250
```

If the same values are evaluated from the opponent's perspective, their signs reverse.

The Negamax recursion automatically performs these perspective transformations.

---

# 20. Draw Score

The baseline draw score should be:

```text
0
```

from either side's perspective.

A position equal to a draw should therefore not be preferred over a clearly winning line merely because of numerical sign mistakes.

---

# 21. Evaluation Integration

At a normal depth boundary:

```text
if depth <= 0:
    return quiescence(position, alpha, beta)
```

Quiescence ultimately calls:

```text
evaluate(position)
```

This is the principal connection between the search tree and the custom heuristic.

---

# 22. Search Invariants

During recursive search:

```text
1. Position before call = Position after call.
2. Alpha <= Beta whenever search enters a valid window.
3. Every searched move is legal.
4. Every make is matched by an unmake.
5. Perspective changes exactly once per ply.
6. Timeout does not produce an invalid board state.
```

---

# 23. Complexity

With branching factor `b` and depth `d`:

Plain exhaustive Minimax has a rough upper-bound growth of:

```text
O(b^d)
```

Alpha-Beta can substantially reduce explored nodes with good move ordering, with an idealized best-case improvement approaching:

```text
O(b^(d/2))
```

The actual result depends heavily on move ordering and the structure of the position.

This is why move ordering is not merely a cosmetic optimization.

---

# 24. Baseline Before Advanced Search

The first correct implementation should use:

```text
Negamax
+
Alpha-Beta
+
Iterative Deepening
+
Quiescence
+
TT
+
Move Ordering
```

Only after this is stable should more aggressive pruning be evaluated.
