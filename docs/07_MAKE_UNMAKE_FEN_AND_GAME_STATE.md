# 07 — MAKE/UNMAKE, FEN AND GAME STATE

## 1. Purpose

This document specifies state transitions and external position loading.

The make/unmake system is the foundation of search. If one field is restored incorrectly, errors can appear many plies later and become extremely difficult to diagnose.

---

# 2. Make Move

`make(move)` transforms the current Position into the exact position after the move.

Required updates may include:

- source square,
- destination square,
- captured piece,
- promotion piece,
- side to move,
- castling rights,
- en-passant square,
- halfmove clock,
- fullmove number,
- occupancy bitboards,
- piece bitboards,
- Zobrist key.

---

# 3. Make/Unmake Contract

The fundamental invariant is:

```text
P0
 |
make(M)
 |
P1
 |
unmake(M)
 |
P0
```

The final state must be bit-for-bit equivalent to the original semantic state.

That includes hash state.

---

# 4. State Stack

A state stack should store information that cannot safely be recomputed.

Conceptually:

```cpp
struct StateInfo {
    Move move;
    Piece captured;

    CastlingRights castlingBefore;
    Square epBefore;

    int halfmoveBefore;
    uint64_t hashBefore;
};
```

Whether the move itself needs to be stored depends on the implementation.

---

# 5. Quiet Move

For a normal quiet move:

```text
remove piece from from
place piece on to
update piece/occupancy bitboards
clear en-passant if necessary
update clocks
switch side
update hash
```

---

# 6. Capture

For a normal capture:

```text
remove moving piece from source
remove captured piece from destination
place moving piece on destination
update piece bitboards
update occupancy
update clocks
switch side
update hash
```

The captured piece must remain recoverable for unmake.

---

# 7. Promotion

A promotion changes the piece type.

For example:

```text
White pawn e7 -> e8=Q
```

make must:

```text
remove pawn from e7
place queen on e8
```

and unmake must restore:

```text
pawn e7
```

The same applies to promotion captures.

---

# 8. En-Passant Make

For:

```text
exd6 e.p.
```

the captured pawn is not located on the destination square.

Make must:

```text
move capturing pawn
remove adjacent captured pawn
update occupancy
```

Unmake must restore both pieces exactly.

---

# 9. Castling Make

Castling moves two pieces:

```text
king
rook
```

For kingside castling:

```text
king: e-file -> g-file
rook: h-file -> f-file
```

For queenside:

```text
king: e-file -> c-file
rook: a-file -> d-file
```

The exact squares follow the standard chess board orientation.

---

# 10. Castling Rights Update

Castling rights can be lost when:

- king moves,
- rook moves from its original square,
- rook is captured on its original square.

The update mechanism must preserve the fact that castling rights are permanent historical state, not something that can be regained by returning pieces to their original squares.

---

# 11. En-Passant Update

After a double pawn push:

```text
previous square
intermediate square
destination square
```

the intermediate square may become the en-passant target.

On other moves, the en-passant state normally becomes unavailable.

The implementation must be consistent with the FEN representation and hash strategy.

---

# 12. Halfmove Clock

The halfmove clock is reset after:

- a pawn move,
- a capture.

Otherwise it increases by one.

This state is important for FEN and draw-related rule handling.

---

# 13. Fullmove Number

The fullmove number increments after Black's move according to the standard FEN convention.

The engine must preserve this when loading/exporting FEN.

---

# 14. Side to Move

After every successfully made move:

```text
WHITE -> BLACK
BLACK -> WHITE
```

This change must also be reflected in the Zobrist key.

---

# 15. Incremental Zobrist Updating

Instead of rebuilding the entire hash from scratch after each move, the preferred search implementation updates the hash incrementally.

Conceptually:

```text
XOR out old piece-square
XOR in new piece-square
XOR captured piece-square if capture
XOR special-state changes
XOR side-to-move
```

For promotion, the pawn key is replaced by the promoted-piece key.

This must be verified against full recomputation during debugging.

---

# 16. Hash Verification

A development-only function should be available conceptually:

```cpp
uint64_t recomputeZobrist(const Position&);
```

Then assert:

```text
incrementalHash == recomputeHash
```

at selected checkpoints.

This can expose subtle state bugs.

---

# 17. FEN Format

FEN contains six fields:

```text
1. Piece placement
2. Active color
3. Castling availability
4. En-passant target square
5. Halfmove clock
6. Fullmove number
```

Example initial position:

```text
rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1
```

---

# 18. FEN Piece Placement

Eight rank fields are separated by `/`.

Within a rank:

```text
letters = pieces
digits  = consecutive empty squares
```

The parser must verify that each rank represents exactly eight squares.

---

# 19. Active Color

FEN:

```text
w
```

means White to move.

FEN:

```text
b
```

means Black to move.

---

# 20. Castling Field

Possible characters:

```text
K
Q
k
q
-
```

where uppercase denotes White and lowercase Black.

---

# 21. En-Passant Field

Either:

```text
-
```

or an algebraic square such as:

```text
e3
```

The parser should convert it to the internal square representation.

---

# 22. FEN Validation

A debug-oriented parser should reject malformed FEN such as:

- too few ranks,
- rank totals not equal to eight,
- invalid piece characters,
- invalid side indicator,
- malformed castling field,
- invalid square notation,
- invalid integer fields.

The project can distinguish syntax validation from deeper chess-legality validation.

---

# 23. FEN Serialization

The reverse operation should produce the canonical internal state in FEN form.

A valuable invariant:

```text
parse(serialize(position))
```

should produce an equivalent semantic Position.

---

# 24. Game-State History

If future rule handling includes repetition detection, the engine should maintain enough historical information to identify repeated positions.

At minimum, a repetition mechanism needs a suitable position identity key and a history of prior keys during the current game.

This is separate from the transposition table.

Important distinction:

```text
Transposition table
= search cache

Repetition history
= game-rule state
```

They must not be conflated.

---

# 25. Draw Handling

The architecture should leave room for:

- stalemate,
- insufficient material where implemented,
- threefold repetition,
- fifty-move rule,
- other tournament-required draw semantics.

The exact rule set should be frozen before tournament release.

---

# 26. Make/Unmake Testing

For every tested move type:

```text
save original Position
make move
verify expected Position
unmake move
verify exact original Position
```

Test categories:

- quiet pawn,
- double pawn,
- normal capture,
- promotion,
- promotion capture,
- en passant,
- kingside castling,
- queenside castling,
- king move,
- rook move affecting castling rights,
- rook capture affecting castling rights.

---

# 27. Search Safety Rule

The search must use:

```text
make(move)
...
unmake(move)
```

on every explored branch, including branches terminated by:

- Alpha-Beta cutoff,
- quiescence return,
- terminal checkmate,
- timeout/stop handling.

Before returning from any recursive search routine, the position must be restored to the caller's state.

---

# 28. Implementation Debugging Strategy

The recommended debugging progression is:

```text
board setup
    ->
single make/unmake
    ->
special moves
    ->
FEN round-trip
    ->
perft
    ->
recursive search
```

Do not attempt to debug a fully optimized search engine before this sequence passes.

---

# 29. Core Acceptance Criteria

The core is ready for search implementation only when:

- FEN round-trips succeed.
- Make/unmake is reversible.
- Special moves are correct.
- Hash before/after make/unmake is consistent.
- Initial position matches expected state.
- Perft reference positions pass.
- No known legality defect remains.
