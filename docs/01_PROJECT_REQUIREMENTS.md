# 01 — PROJECT REQUIREMENTS

## 1. Purpose

This document defines the software requirements for the Competitive Chess Bot.

Requirements are written independently of implementation so that later testing can determine whether the implementation actually satisfies the specification.

---

# 2. Requirement Priority

| Priority | Meaning |
|---|---|
| P0 | Mandatory; failure blocks project |
| P1 | Required for tournament candidate |
| P2 | Useful enhancement |
| P3 | Future/optional |

---

# 3. Chess-Core Functional Requirements

## FR-CORE-001 — Position Representation
**Priority:** P0

The system shall represent every piece, square occupancy, side to move, castling rights, en-passant state and other state necessary to determine legal chess moves.

**Acceptance criterion:** A position can be reconstructed exactly after a sequence of legal moves.

**Verification:** Unit tests and make/unmake reversibility tests.

## FR-CORE-002 — Legal Move Generation
**Priority:** P0

The system shall generate every legal move and no illegal move for a given position.

**Acceptance criterion:** Selected standard perft positions match reference counts.

**Verification:** Perft.

## FR-CORE-003 — Pawn Rules
**Priority:** P0

The engine shall correctly implement single advances, double advances from the initial rank, captures, promotion and en passant.

## FR-CORE-004 — Sliding Pieces
**Priority:** P0

Bishops, rooks and queens shall move along legal unobstructed rays and stop at blockers.

## FR-CORE-005 — Knights
**Priority:** P0

Knight movement shall correctly handle all eight relative destinations and board edges.

## FR-CORE-006 — King Rules
**Priority:** P0

The engine shall prevent a king from moving into check.

## FR-CORE-007 — Castling
**Priority:** P0

The engine shall enforce castling-right availability, empty transit/destination requirements, and attacked-square restrictions.

## FR-CORE-008 — Check Detection
**Priority:** P0

The engine shall correctly determine whether the side to move is in check.

## FR-CORE-009 — Checkmate
**Priority:** P0

The engine shall recognize checkmate as a position with the king in check and no legal moves.

## FR-CORE-010 — Stalemate
**Priority:** P0

The engine shall recognize stalemate as a position with no legal moves while the king is not in check.

## FR-CORE-011 — Promotion
**Priority:** P0

Pawn promotion shall support every legal promotion piece.

## FR-CORE-012 — Make Move
**Priority:** P0

The engine shall update all position state after a legal move.

## FR-CORE-013 — Unmake Move
**Priority:** P0

The engine shall restore exactly the prior position after unmaking a move.

---

# 4. FEN Requirements

## FR-FEN-001 — FEN Input
**Priority:** P1

The engine shall parse a valid FEN position into its internal representation.

## FR-FEN-002 — FEN State
**Priority:** P1

FEN parsing shall preserve side to move, castling rights, en-passant state and clocks.

## FR-FEN-003 — FEN Testing
**Priority:** P1

FEN positions shall be usable as inputs to isolated move-generation and evaluation tests.

---

# 5. Search Requirements

## FR-SEARCH-001 — Negamax
**Priority:** P0

The engine shall use Negamax as the core adversarial search formulation.

## FR-SEARCH-002 — Alpha-Beta
**Priority:** P0

The engine shall apply Alpha-Beta pruning during Negamax search.

## FR-SEARCH-003 — Iterative Deepening
**Priority:** P1

The engine shall perform progressively deeper completed searches.

## FR-SEARCH-004 — Safe Last Result
**Priority:** P0

If a deeper iteration cannot finish within the available time, the engine shall retain the best result from the most recent completed iteration.

## FR-SEARCH-005 — Terminal Positions
**Priority:** P0

Search shall recognize checkmate and draw terminal conditions according to the implemented rule set.

## FR-SEARCH-006 — Quiescence
**Priority:** P1

The engine shall extend selected tactical leaf positions using quiescence search.

## FR-SEARCH-007 — Search Limits
**Priority:** P0

The engine shall support a requested depth and/or time-based stopping condition as exposed by the selected interface.

---

# 6. Transposition Requirements

## FR-TT-001 — Zobrist Hash
**Priority:** P1

The engine shall produce a hash representing the relevant position state.

## FR-TT-002 — Transposition Lookup
**Priority:** P1

Search shall be able to reuse stored transposition information.

## FR-TT-003 — Correct Bound Usage
**Priority:** P1

Stored exact/lower/upper-bound information shall only be used according to its stored depth and bound semantics.

---

# 7. Move Ordering Requirements

## FR-MOVEORDER-001
**Priority:** P1

The engine shall support an ordered move list rather than arbitrary legal-move order.

## FR-MOVEORDER-002
**Priority:** P1

The first implementation shall support, as applicable:

- Transposition-table move.
- Strong captures.
- Promotions.
- Killer moves.
- History-heuristic scores.
- Remaining quiet moves.

## FR-MOVEORDER-003
**Priority:** P2

Move-ordering statistics may be exposed for benchmarking.

---

# 8. Evaluation Requirements

## FR-EVAL-001 — Evaluator Boundary
**Priority:** P0

Search shall obtain static position values through a dedicated evaluator interface.

## FR-EVAL-002 — Heuristic Isolation
**Priority:** P0

Heuristic feature logic shall remain outside the search implementation.

## FR-EVAL-003 — Custom Heuristic
**Priority:** P0

The final evaluator shall be a custom handcrafted evaluation function for this project.

## FR-EVAL-004 — Configurable Weights
**Priority:** P1

Evaluation constants shall be centralized and configurable.

## FR-EVAL-005 — Phase Awareness
**Priority:** P1

The evaluator shall support continuous opening-to-endgame phase handling.

## FR-EVAL-006 — Heuristic Status
**Priority:** P0

The final heuristic implementation is intentionally not part of the initial architecture package.

**Status: TO BE INCLUDED LATER.**

---

# 9. UCI Requirements

## FR-UCI-001
**Priority:** P0

The engine shall support `uci`.

## FR-UCI-002
**Priority:** P0

The engine shall support `isready`.

## FR-UCI-003
**Priority:** P0

The engine shall support `ucinewgame`.

## FR-UCI-004
**Priority:** P0

The engine shall support `position startpos`.

## FR-UCI-005
**Priority:** P0

The engine shall support `position fen`.

## FR-UCI-006
**Priority:** P0

The engine shall support a legal move list following a `position` command.

## FR-UCI-007
**Priority:** P0

The engine shall support `go`.

## FR-UCI-008
**Priority:** P0

The engine shall support `stop`.

## FR-UCI-009
**Priority:** P0

The engine shall support `quit`.

## FR-UCI-010
**Priority:** P0

The engine shall produce `bestmove` containing a legal move.

---

# 10. Time Management Requirements

## FR-TIME-001
**Priority:** P0

Search shall observe available time limits.

## FR-TIME-002
**Priority:** P1

The engine shall avoid knowingly entering an unfinished search state with no usable completed move.

## FR-TIME-003
**Priority:** P1

The engine shall retain a fallback legal move during search.

---

# 11. Tournament Integration Requirements

## FR-LICHESS-001
**Priority:** P1

The engine shall be connectable to the approved Lichess bot integration.

## FR-LICHESS-002
**Priority:** P0

Authentication credentials shall not be embedded in source code.

## FR-LICHESS-003
**Priority:** P1

The tournament build shall be reproducible.

## FR-LICHESS-004
**Priority:** P1

The final build shall be tested in an end-to-end game before submission.

---

# 12. Testing Requirements

## FR-TEST-001
**Priority:** P0

A repeatable perft suite shall exist.

## FR-TEST-002
**Priority:** P0

Special-move tests shall exist.

## FR-TEST-003
**Priority:** P1

Tactical test positions shall exist.

## FR-TEST-004
**Priority:** P1

Search benchmarks shall record core search statistics.

## FR-TEST-005
**Priority:** P1

Heuristic experiments shall use reproducible configurations.

---

# 13. Non-Functional Requirements

## NFR-001 — Correctness
Illegal chess states and illegal moves must not be intentionally produced.

## NFR-002 — Performance
The engine should maximize useful search work within its time limit.

## NFR-003 — Determinism
Given the same position, configuration and time/depth constraints, the engine should behave deterministically unless randomness is explicitly introduced.

## NFR-004 — Maintainability
Modules must have clear responsibilities and documented interfaces.

## NFR-005 — Extensibility
The heuristic should be replaceable without redesigning search.

## NFR-006 — Observability
Development builds should provide enough information to diagnose search and performance problems.

## NFR-007 — Portability
Platform-specific functionality should remain isolated.

## NFR-008 — Security
Secrets must not be stored in source code or repository history.

---

# 14. Acceptance Gates

The project proceeds between stages only when the relevant gate passes.

### Gate A — Core
- Move generation implemented.
- Perft references pass.
- Make/unmake is reversible.

### Gate B — Search
- Negamax works.
- Alpha-Beta works.
- Terminal states are correct.
- Iterative deepening works.

### Gate C — Strength systems
- Quiescence works.
- TT works.
- Move ordering works.
- Search statistics are available.

### Gate D — Evaluation
- Custom heuristic implemented.
- Feature tests pass.
- Phase behavior is correct.

### Gate E — Tournament
- UCI works.
- Full game completes.
- Time handling is stable.
- Deployment is reproducible.
