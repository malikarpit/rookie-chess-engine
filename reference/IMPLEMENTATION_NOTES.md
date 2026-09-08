# Implementation Notes

This repository is an architectural starter, not the finished tournament engine.

The current source intentionally contains placeholders for board logic and search so the module boundaries are fixed before implementation begins.

The most important interface decision is:

```cpp
int chess::evaluate(const chess::Position& position);
```

Keep this stable.

When the real Position class becomes richer, update `heuristic.hpp/.cpp` only as required by the Position API; do not move heuristic logic into search.cpp.

## Expected future engine files

```text
src/board/
    board.hpp/.cpp
    move.hpp/.cpp
    movegen.hpp/.cpp
    attacks.hpp/.cpp
    bitboard.hpp/.cpp

src/engine/
    search.hpp/.cpp
    quiescence.hpp/.cpp
    transposition.hpp/.cpp
    zobrist.hpp/.cpp
    move_ordering.hpp/.cpp
    time_manager.hpp/.cpp
    heuristic.hpp/.cpp

src/uci/
    uci.hpp/.cpp
```

The precise split can be adjusted as implementation grows.
