# 10 — QUIESCENCE, TRANSPOSITION TABLE AND HASHING

## 1. Purpose

This document specifies three systems that significantly improve the practical strength and efficiency of the search:

- quiescence search,
- Zobrist hashing,
- transposition tables.

---

# 2. Quiescence Search

## 2.1 Horizon Problem

Suppose normal search reaches its depth boundary immediately before:

```text
White can capture a queen
```

If the engine evaluates the position before seeing the capture, it may believe the position is good when it is actually losing.

This is a horizon effect.

---

# 3. Quiescence Concept

At a nominal search leaf:

```text
normal depth exhausted
        |
        v
quiescence search
        |
        +--> forcing tactical moves
        |
        v
quiet/stable position
        |
        v
static evaluation
```

The engine does not continue the full tree indefinitely. It searches a restricted set of forcing moves.

---

# 4. Stand-Pat Score

A common quiescence method begins with:

```text
standPat = evaluate(position)
```

If the static position is already strong enough to exceed the beta bound, a cutoff may occur.

Conceptually:

```text
if standPat >= beta:
    return standPat
```

Otherwise:

```text
alpha = max(alpha, standPat)
```

The exact implementation must remain consistent with the chosen score convention.

---

# 5. Quiescence Move Set

Initial quiescence should consider primarily:

- captures,
- promotions,
- checks where practical.

The exact check policy should be constrained so quiescence does not explode.

At minimum, captures and promotions are required for a useful first implementation.

---

# 6. Quiescence Termination

Quiescence ends when:

- no selected tactical moves remain,
- a cutoff occurs,
- a terminal state is reached,
- a safety depth/maximum q-depth guard triggers.

A defensive q-depth limit may be useful against pathological tactical sequences.

---

# 7. Why Captures First?

Material-changing moves can completely invalidate a static evaluation.

Quiet positional moves generally change a position less abruptly.

Therefore tactical stabilization is usually achieved by resolving forcing exchanges before calling the evaluator.

---

# 8. Quiescence Risk

Quiescence can become expensive if:

- too many checks are included,
- promotions generate long sequences,
- recaptures branch heavily,
- tactical cycles are not controlled.

Therefore the first implementation should be conservative.

---

# 9. Transposition

A transposition occurs when different move sequences reach the same position.

Example:

```text
Line A:
1. Nf3 d5
2. d4

Line B:
1. d4 d5
2. Nf3
```

These lines may reach an equivalent position.

Searching it twice wastes work.

---

# 10. Transposition Table

A transposition table stores previous search results.

Conceptual entry:

```text
key
depth
score
bound
bestMove
```

The table is not the game-history record.

It is a search cache.

---

# 11. Bound Types

A stored result can be:

## EXACT

The searched score is the true value for the searched window/depth.

## LOWERBOUND

The stored score is at least this good.

Usually produced by a beta cutoff.

## UPPERBOUND

The stored score is no greater than this score.

Usually produced when the node fails low.

---

# 12. TT Probe

At node entry:

```text
lookup(zobristKey)
```

If there is a matching usable entry with sufficient depth:

- exact entry may return directly,
- lower bound may cause beta cutoff,
- upper bound may cause alpha cutoff.

The bound semantics must be correct; a table full of numerically plausible but semantically incorrect values can silently damage playing strength.

---

# 13. Depth Condition

An entry searched to depth 8 generally contains more useful information than one searched to depth 3.

Therefore depth must be considered when deciding whether a cached entry is sufficiently deep for reuse.

The exact replacement/reuse policy is an implementation decision but must be documented.

---

# 14. Best-Move Reuse

Even when a cached score cannot cause a direct cutoff, the stored best move is highly valuable for move ordering.

Typical flow:

```text
TT probe
   |
   +--> score usable?
   |
   +--> best move known?
            |
            v
        try it first
```

This can improve Alpha-Beta pruning.

---

# 15. Zobrist Hashing

A position hash is constructed by XORing randomly generated 64-bit values.

Conceptually:

```text
for every occupied square:
    hash ^= pieceSquareKey[piece][square]

hash ^= sideToMoveKey

hash ^= castlingKey[castlingRights]

if enPassantState is represented in hash:
    hash ^= enPassantKey[...]
```

---

# 16. Incremental Hashing

Rather than recomputing the full board hash after every move:

```text
hash old piece out
hash new piece in
hash captured piece out
hash special-state changes
hash side-to-move change
```

XOR makes this efficient.

Make/unmake can save and restore the previous hash as an alternative baseline implementation.

---

# 17. Full Hash Verification

During development, provide:

```cpp
uint64_t recomputeHash(const Position&);
```

Then compare:

```text
incrementalKey
vs
recomputedKey
```

This is an excellent debugging mechanism.

---

# 18. Hash Collisions

Zobrist hashing is probabilistic.

A collision is theoretically possible.

The 64-bit key makes accidental collisions extremely unlikely for normal engine usage, but the implementation must still treat a stored TT entry as valid only when its key matches.

A future implementation may use additional verification bits if appropriate.

---

# 19. TT Entry Layout

Conceptually:

```cpp
struct TTEntry {
    uint64_t key;
    int depth;
    Score score;
    Bound bound;
    Move bestMove;
};
```

Possible implementation optimizations include packed structures.

---

# 20. Replacement Policy

A transposition table has finite memory.

Possible policies include:

- always replace,
- replace if deeper,
- depth-preferred,
- bucketed replacement.

The first implementation should use a simple, deterministic policy such as:

> replace an empty entry or an entry whose search depth is less useful than the incoming entry.

The final policy should be benchmarked.

---

# 21. Table Sizing

The table should be allocated once rather than dynamically expanded during every search.

The final tournament size depends on:

- available RAM,
- tournament constraints,
- engine process size.

The selected size should be configurable.

---

# 22. TT + Alpha-Beta Interaction

The basic flow is:

```text
node entry
    |
TT probe
    |
usable cutoff? ---- yes ---> return cached bound
    |
    no
    |
search moves
    |
determine bound
    |
TT store
```

This should be implemented carefully around Alpha/Beta semantics.

---

# 23. TT and Mate Scores

Mate scores include distance information relative to the search root/ply.

When storing and retrieving mate scores, the implementation must normalize them so that a stored mate value remains correct when reused at a different ply.

This is a subtle but important correctness point.

---

# 24. Quiescence + TT

A first implementation may use a separate or shared TT policy for quiescence entries.

A simpler approach is to store quiescence results only if the table format clearly distinguishes them or if the entry semantics are safe.

Do not mix incompatible depth meanings.

---

# 25. Combined Search Example

```text
Position
   |
TT lookup
   |
miss
   |
depth > 0?
   |
   yes
   |
order moves
   |
make move
   |
negamax child
   |
child depth reaches 0
   |
quiescence
   |
stand-pat
   |
capture/forcing sequence
   |
evaluate
   |
return upward
   |
Alpha/Beta update
   |
TT store
```

---

# 26. Required Tests

## Quiescence

Test positions with:

- hanging queen,
- forced recapture,
- promotion threat,
- checking capture,
- tactical exchange.

## Hash

Test:

- same position reached through equivalent move orders,
- make/unmake hash restoration,
- castling-right differences,
- side-to-move differences,
- en-passant state.

## TT

Test:

- exact hit,
- lower-bound cutoff,
- upper-bound cutoff,
- shallow entry rejected when insufficient depth,
- stored move used for ordering.

---

# 27. Performance Metrics

Monitor:

```text
TT probes
TT hits
TT hit rate
TT cutoffs
TT stores
quiescence nodes
average q-depth
```

These metrics help determine whether the subsystem is actually improving search rather than merely increasing complexity.

---

# 28. Acceptance Criteria

This subsystem is accepted when:

- quiescence returns correct tactical results,
- hash remains consistent,
- TT does not produce illegal/corrupted moves,
- cached scores respect bound semantics,
- benchmarks show measurable benefit or acceptable overhead.
