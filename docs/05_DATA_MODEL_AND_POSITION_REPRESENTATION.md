# 05 — DATA MODEL AND POSITION REPRESENTATION

## 1. Purpose

This document defines how chess state is represented internally.

The representation must be:

- correct,
- fast enough for deep search,
- easy to update,
- reversible,
- compatible with hashing,
- useful to the heuristic.

---

# 2. Board Model

Chess contains exactly 64 squares arranged as:

```text
8 ranks x 8 files
```

A fixed internal square indexing scheme shall be selected and frozen before move-generation implementation.

A practical convention is:

```text
a1 = 0
b1 = 1
...
h1 = 7
a2 = 8
...
h8 = 63
```

This convention places rank 1 at the low indices and rank 8 at the high indices.

All square conversion routines must use the same convention.

---

# 3. Coordinates

For square index `s`:

```text
file = s % 8
rank = s / 8
```

where the internal rank/file representation is zero-based.

Human-readable coordinates are one-based:

```text
file 0 -> a
file 7 -> h
rank 0 -> 1
rank 7 -> 8
```

The conversion functions must be centralized.

---

# 4. Piece Model

A compact piece enumeration is recommended:

```text
EMPTY
WHITE_PAWN
WHITE_KNIGHT
WHITE_BISHOP
WHITE_ROOK
WHITE_QUEEN
WHITE_KING
BLACK_PAWN
BLACK_KNIGHT
BLACK_BISHOP
BLACK_ROOK
BLACK_QUEEN
BLACK_KING
```

The exact integer encoding is an implementation detail, but the following operations should be cheap:

```text
pieceColor(piece)
pieceType(piece)
isEmpty(piece)
```

---

# 5. Piece Types

Color-independent piece types:

```text
PAWN
KNIGHT
BISHOP
ROOK
QUEEN
KING
```

The evaluation system can therefore maintain piece-type tables independently of color.

---

# 6. Colors

Use two side values:

```text
WHITE
BLACK
```

A fast opponent operation should exist conceptually as:

```text
opposite(WHITE) -> BLACK
opposite(BLACK) -> WHITE
```

---

# 7. Hybrid Representation

The chosen architecture uses:

```text
1. Square-based piece array
2. Bitboards
```

## 7.1 Piece Array

Conceptually:

```cpp
Piece board[64];
```

Purpose:

- direct square lookup,
- straightforward make/unmake,
- debugging,
- FEN conversion.

## 7.2 Bitboards

A bitboard is a 64-bit integer where each bit corresponds to one square.

Recommended bitboards include:

```text
whitePieces
blackPieces
pawns
knights
bishops
rooks
queens
kings
```

Color-specific piece bitboards may also be maintained:

```text
whitePawns
whiteKnights
...
blackPawns
...
```

The exact redundancy level should be frozen after benchmarking.

---

# 8. Occupancy

Useful derived bitboards:

```text
whiteOccupancy
blackOccupancy
allOccupancy
emptySquares = ~allOccupancy
```

Bitboards must be consistent with the piece array.

For every occupied board square:

```text
board[square] != EMPTY
```

the corresponding bit must be set in the correct occupancy/piece bitboard.

---

# 9. Position Structure

Conceptually:

```cpp
struct Position {
    Piece board[64];

    Bitboard whitePieces;
    Bitboard blackPieces;

    Bitboard pawns;
    Bitboard knights;
    Bitboard bishops;
    Bitboard rooks;
    Bitboard queens;
    Bitboard kings;

    Color sideToMove;

    CastlingRights castlingRights;

    Square enPassantSquare;

    int halfmoveClock;
    int fullmoveNumber;

    uint64_t zobristKey;
};
```

The exact field layout can change for performance, but every required semantic field must exist.

---

# 10. Castling Rights

There are four independent rights:

```text
White kingside
White queenside
Black kingside
Black queenside
```

A bitmask is recommended.

Conceptually:

```text
0001 = white kingside
0010 = white queenside
0100 = black kingside
1000 = black queenside
```

The exact bit assignments are implementation details.

---

# 11. En-Passant State

The position stores the square at which an en-passant capture could occur.

When no en-passant capture is available:

```text
NO_SQUARE
```

The state must be updated after every double pawn push according to chess rules.

The hash must distinguish positions whose en-passant state differs when the state is relevant to the position key design.

---

# 12. Clocks

The engine should retain FEN-compatible clocks:

```text
halfmoveClock
fullmoveNumber
```

Search itself generally does not need the fullmove number to evaluate standard chess strength, but retaining it is useful for protocol/FEN correctness.

---

# 13. Position History

For make/unmake, a stack of reversible state is required.

Conceptually:

```cpp
struct StateInfo {
    Move move;
    Piece capturedPiece;

    CastlingRights previousCastlingRights;
    Square previousEnPassantSquare;

    int previousHalfmoveClock;

    uint64_t previousZobristKey;
};
```

The implementation may optimize this by storing only the fields that cannot be reconstructed cheaply.

The principle is:

> Every state modified by make must be restored by unmake.

---

# 14. Position Identity

The position's identity consists of all state that can influence legal moves and the engine's interpretation of the position.

For hashing purposes, this normally includes:

```text
piece placement
side to move
castling rights
en-passant state
```

The move counters generally do not affect legal move generation except under draw-rule accounting, so the hash design must deliberately follow the engine's chosen repetition/draw semantics.

---

# 15. Representation Invariants

The following must always hold in a valid Position:

### Invariant 1
No square contains two pieces.

### Invariant 2
Every occupied square belongs to exactly one side.

### Invariant 3
Color occupancy is consistent with piece occupancy.

### Invariant 4
Piece-specific bitboards agree with `board[64]`.

### Invariant 5
There is one white king and one black king in every playable game state.

### Invariant 6
`sideToMove` is either WHITE or BLACK.

### Invariant 7
Zobrist key matches all hashed position state.

---

# 16. Why Use a Hybrid Representation?

## Array advantages

```text
board[s]
```

is extremely intuitive for:

- move application,
- debugging,
- FEN,
- locating captured pieces.

## Bitboard advantages

A 64-bit integer enables:

- fast occupancy operations,
- attack-map calculations,
- population counts,
- rank/file masks,
- fast piece extraction.

The hybrid representation therefore avoids choosing between clarity and speed.

---

# 17. Position Copying

Position copies occur frequently in search if the implementation uses copy-based recursion.

For tournament performance, make/unmake with a single mutable search position is generally preferable to deep-copying the complete board at every node.

Therefore:

```text
Preferred:
make(move)
search(child)
unmake(move)
```

rather than:

```text
child = position
child.make(move)
search(child)
```

unless profiling shows a different strategy is competitive.

---

# 18. Debug Representation

A development helper should print:

```text
8 r n b q k b n r
7 p p p p p p p p
6 . . . . . . . .
5 . . . . . . . .
4 . . . . . . . .
3 . . . . . . . .
2 P P P P P P P P
1 R N B Q K B N R
  a b c d e f g h
```

and display:

- side to move,
- castling rights,
- en-passant square,
- halfmove clock,
- hash key.

This is invaluable when debugging make/unmake.

---

# 19. Representation Testing

Tests should verify:

1. Initial position creates expected piece layout.
2. Every square conversion round-trips.
3. Bitboards match the board array.
4. Piece counts are correct.
5. Make/unmake restores all fields.
6. FEN load produces expected state.
7. Hash before and after make/unmake returns to the original key.
