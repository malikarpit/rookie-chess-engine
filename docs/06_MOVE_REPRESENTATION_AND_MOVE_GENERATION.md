# 06 — MOVE REPRESENTATION AND MOVE GENERATION

## 1. Purpose

Move generation is the most correctness-sensitive part of the engine.

A single move-generation error can cause:

- illegal moves,
- missed tactical moves,
- incorrect evaluation,
- invalid search trees,
- failed tournament games.

This document defines the intended design.

---

# 2. Move Object

A move must contain enough information to execute and reverse the move.

Conceptually:

```cpp
struct Move {
    Square from;
    Square to;
    PromotionPiece promotion;
    MoveFlags flags;
};
```

For performance, the final implementation may pack the data into a 16/32-bit integer.

---

# 3. Move Categories

A complete move system must represent:

```text
quiet move
capture
double pawn push
promotion
promotion capture
en passant
kingside castling
queenside castling
```

The implementation may derive some properties instead of explicitly storing every category.

---

# 4. Pseudo-Legal vs Legal Moves

## Pseudo-legal

A pseudo-legal move obeys the movement rules but may leave the moving side's king in check.

## Legal

A legal move obeys the movement rules **and** leaves the moving side's king safe.

Example:

```text
White king e1
White rook e2
Black rook e8

The white rook may appear to have several moves,
but moving it can expose e1 to check.

Those moves are pseudo-legal but not legal.
```

The search engine must search legal moves.

---

# 5. Recommended Generation Architecture

A practical first implementation is:

```text
generatePseudoLegal(position)
        |
        v
make candidate
        |
        v
is own king in check?
        |
    +---+---+
    |       |
   yes      no
    |       |
 reject    keep
```

This is simpler to implement correctly.

Later, selective pin/check generation can optimize the process after profiling.

---

# 6. Pawn Generation

White and Black pawns move in opposite directions.

Pawn logic must support:

- one-square advance,
- two-square initial advance,
- diagonal captures,
- promotions,
- en passant.

## White

```text
forward = +rank
capture = forward + file offset
```

## Black

```text
forward = -rank
capture = forward + file offset
```

The exact index increments depend on the selected square mapping.

---

# 7. Pawn Double Push

A pawn may move two squares only when:

- it is on its starting rank,
- the destination square is empty,
- the intermediate square is empty.

After a legal double push, an en-passant target may exist.

---

# 8. Promotion

If a pawn reaches the final rank, generate four promotion choices:

```text
Knight
Bishop
Rook
Queen
```

for both ordinary promotions and capture-promotions.

Underpromotions must not be ignored.

---

# 9. En Passant

En passant is special because:

- the destination square is empty,
- a pawn is captured on an adjacent square,
- the move can expose a discovered attack on the king.

Therefore en-passant legality must be checked using the real resulting position, not just destination occupancy.

---

# 10. Knight Generation

A knight has eight relative jumps:

```text
(+1,+2)
(+2,+1)
(+2,-1)
(+1,-2)
(-1,-2)
(-2,-1)
(-2,+1)
(-1,+2)
```

Board-edge conditions must prevent wraparound.

Knights jump over intervening pieces.

---

# 11. Bishop Generation

A bishop travels along four diagonals:

```text
NE
NW
SE
SW
```

For each ray:

1. Advance one square.
2. Stop at board edge.
3. If empty, add move.
4. If enemy piece, add capture and stop.
5. If friendly piece, stop.

---

# 12. Rook Generation

A rook travels along:

```text
N
S
E
W
```

with the same ray rules as bishops.

---

# 13. Queen Generation

A queen combines:

```text
bishop rays
+
rook rays
```

---

# 14. King Generation

The king may move one square in any direction:

```text
8 neighboring squares
```

but cannot move to:

- an occupied friendly square,
- an attacked square.

Castling is generated separately.

---

# 15. Attack Detection

The engine needs an efficient function conceptually equivalent to:

```cpp
bool isSquareAttacked(Position&, Square, Color bySide);
```

It should test attacks from:

- pawns,
- knights,
- bishops,
- rooks,
- queens,
- king.

For sliding pieces, blockers matter.

---

# 16. Check Detection

A side is in check when its king square is attacked by the opponent.

Conceptually:

```cpp
inCheck(position, WHITE)
```

means:

```text
white king square attacked by Black
```

---

# 17. Pins

A pin occurs when moving a piece exposes its king to a sliding attack.

The initial implementation may discover pins naturally through make-and-test legality filtering.

Future optimization may compute pinned-piece masks directly.

---

# 18. Castling

Kingside castling and queenside castling require:

- relevant castling right,
- king on its home square under standard game conditions,
- rook on the required corner in valid game state,
- required intermediate squares empty,
- king not currently in check,
- king does not pass through an attacked square,
- king does not finish on an attacked square.

The exact implementation must follow the engine's legal-state specification.

---

# 19. Check Evasion

When in check, legal moves are restricted.

For correctness, the generator may initially produce candidates and filter them with the standard legality test.

Optimization can later specialize:

```text single check
double check
```

because a double check generally permits only a king move.

---

# 20. Legal Move Generation Pipeline

Recommended initial pipeline:

```text
identify side to move
      |
      v
generate pseudo-legal moves
      |
      v
for each move:
      make
      test king safety
      if legal:
          append
      unmake
      |
      v
return legal list
```

This approach is not the fastest imaginable, but it gives a straightforward correctness baseline.

---

# 21. Search-Specific Move Generation

The search engine may eventually require:

```text
all legal moves
captures only
forcing moves
```

These should reuse common generation routines where possible.

Quiescence search must not accidentally generate illegal tactical moves.

---

# 22. Move Ordering Data

Move objects should support quick identification of:

- capture,
- promotion,
- castling,
- source,
- destination.

The ordering layer can calculate additional scores without mutating the move itself.

---

# 23. Special Edge Cases

The implementation must explicitly test:

- promotion with check,
- promotion that removes a check,
- en passant while pinned,
- en passant exposing the king,
- castling while the king starts in check,
- castling through check,
- castling into check,
- captures of checking pieces,
- pinned knight/bishop/rook/queen,
- double check,
- king captures of defended pieces.

---

# 24. Move Generation Correctness Strategy

Move generation is validated primarily with **Perft**.

The test process is:

```text
FEN
  ->
move generator
  ->
legal move tree
  ->
node count
  ->
compare against trusted reference
```

If a perft count differs:

> Do not proceed to search optimization until the discrepancy is explained.

---

# 25. Move Ordering vs Generation

These are distinct responsibilities.

Move generation answers:

> Which moves are legal?

Move ordering answers:

> In which order should already-legal moves be searched?

Ordering must never silently delete a legal move.

---

# 26. Future Optimization

After correctness is established, possible optimizations include:

- direct legal generation,
- pinned-piece masks,
- check masks,
- precomputed knight/king attack tables,
- sliding attack lookup,
- bitboard move extraction,
- incremental attack information.

These are optimization choices, not prerequisites for the architecture.
