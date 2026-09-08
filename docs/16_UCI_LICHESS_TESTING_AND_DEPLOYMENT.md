# 16 — UCI, LICHESS, TESTING AND DEPLOYMENT

## 1. Purpose

This document defines the external interface and operational path from the chess engine executable to a Lichess-based tournament environment.

The design deliberately separates:

```text
Chess Engine
    |
    v
UCI Interface
    |
    v
Tournament / Lichess Adapter
    |
    v
Lichess
```

The engine should remain usable locally without requiring a network connection.

---

# 2. UCI Role

UCI (Universal Chess Interface) is the protocol boundary between the chess engine and the application controlling it.

The UCI layer is responsible for:

- reading commands,
- parsing commands,
- changing engine state,
- forwarding searches,
- reporting search information,
- returning the best move.

It is not responsible for:

- legal move generation,
- heuristic calculations,
- Alpha-Beta logic,
- network communication inside the chess core.

---

# 3. Engine Process Model

Typical lifecycle:

```text
process starts
    |
    v
initialize engine
    |
    v
wait for UCI command
    |
    +--> uci
    |
    +--> isready
    |
    +--> ucinewgame
    |
    +--> position
    |
    +--> go
    |      |
    |      v
    |    search
    |      |
    |      v
    |   bestmove
    |
    +--> stop
    |
    +--> quit
```

---

# 4. UCI Initialization

When:

```text
uci
```

is received, the engine should provide:

```text
id name <engine name>
id author <author>
uciok
```

Optional `option` declarations may be added later.

---

# 5. Readiness

The command:

```text
isready
```

should cause:

```text
readyok
```

after required initialization has completed.

The response must not be emitted before the engine is ready to process a search.

---

# 6. New Game

```text
ucinewgame
```

should reset game-specific engine state.

Possible resets:

- search history where appropriate,
- repetition tracking,
- root-specific state,
- transient ordering data if desired.

A persistent TT may either be retained or cleared depending on design. The tournament configuration should choose deliberately.

---

# 7. Position Command

Typical forms:

```text
position startpos
```

or:

```text
position fen <FEN>
```

followed optionally by:

```text
moves <move1> <move2> ...
```

The engine must:

1. construct the initial position,
2. parse FEN if provided,
3. apply all subsequent legal moves in order,
4. arrive at the exact requested state.

---

# 8. UCI Move Format

Ordinary moves are represented as:

```text
e2e4
```

Promotion:

```text
e7e8q
```

The implementation must parse and generate all legal UCI moves.

---

# 9. Go Command

The baseline engine should support:

```text
go depth N
go movetime N
```

Tournament integration may also provide clock-based fields such as:

```text
wtime
btime
winc
binc
movestogo
```

The time-management implementation must use the fields that the actual tournament environment supplies.

---

# 10. Search Limits

Represent limits explicitly:

```cpp
struct SearchLimits {
    bool depthLimited;
    int depth;

    bool timeLimited;
    int moveTimeMs;

    int whiteTimeMs;
    int blackTimeMs;

    int whiteIncrementMs;
    int blackIncrementMs;
};
```

The exact structure can evolve.

---

# 11. Time Management

Time management is a tournament-critical subsystem.

A search should not simply use:

```text
remaining time / fixed number
```

without considering:

- increment,
- position complexity,
- whether the move is forced,
- whether the engine is in severe time trouble.

The initial implementation should remain conservative.

---

# 12. Baseline Time Allocation

A simple initial strategy:

```text
available time
     |
     v
reserve safety margin
     |
     v
allocate budget for current move
```

The exact fraction is experimental.

A safety reserve should remain to prevent losing on time because of overhead or unexpected deep searches.

---

# 13. Move-Time Search

For:

```text
go movetime 1000
```

the engine should use approximately the supplied budget while retaining a small implementation overhead margin.

Iterative deepening ensures a completed previous depth remains available.

---

# 14. Clock-Based Search

For a clock:

```text
remaining
+
increment
```

the engine should calculate a target move budget.

A robust first strategy should be conservative and should spend extra time only when justified by:

- tactical complexity,
- no obvious move,
- large number of legal candidate moves,
- unstable evaluation between iterative depths.

---

# 15. Stop Command

When:

```text
stop
```

is received:

- request termination,
- allow active recursion to unwind safely,
- ensure the Position is restored,
- return the last complete best move.

No partially applied move may remain in the root position.

---

# 16. Bestmove

The engine must return:

```text
bestmove <uciMove>
```

The move must be legal in the most recently supplied position.

If a search has not completed a full depth, use the best result from the most recent completed iteration.

If no search iteration was completed, use the previously established legal fallback move.

---

# 17. Error Handling

Malformed commands should not corrupt state.

Examples:

```text
unknown command
invalid FEN
invalid move
unsupported option
```

Development builds should log enough information to identify the problem.

Tournament builds should avoid excessive stdout noise because UCI stdout is a protocol channel.

---

# 18. Logging

Important rule:

> UCI protocol output and diagnostic output must not interfere with one another.

Preferred design:

```text
stdout -> UCI protocol
stderr -> diagnostics/logging
```

or a dedicated file if the deployment environment supports it.

---

# 19. UCI Testing

Create automated tests for:

### Startup

```text
uci
```

Expected:

```text
uciok
```

### Readiness

```text
isready
```

Expected:

```text
readyok
```

### Position

Load:

```text
startpos
```

and known FEN positions.

### Search

```text
go depth 1
```

must return a legal move.

### Stop

Start a longer search and issue `stop`; the engine must terminate cleanly.

---

# 20. Lichess Integration

The exact integration method should remain separated from the engine.

Conceptual architecture:

```text
Lichess
   |
   v
Tournament Adapter / Bot Process
   |
   v
UCI stdin/stdout
   |
   v
Chess Engine
```

The adapter is responsible for translating between network/game events and UCI.

---

# 21. Credentials

Authentication secrets must be injected externally.

Acceptable mechanisms may include:

```text
environment variables
secret configuration outside repository
deployment secret store
```

Never hard-code:

```text
API token
password
private key
```

in source code.

---

# 22. Deployment Environment

A deployment package should contain:

```text
engine executable
configuration
required runtime files
adapter
launch script
version metadata
```

It should not contain private credentials in the repository/package unless the deployment platform explicitly provides secure secret injection.

---

# 23. Lichess End-to-End Test

Before release:

```text
start adapter
    |
authenticate
    |
receive game
    |
send position
    |
engine searches
    |
bestmove returned
    |
adapter sends move
    |
opponent replies
    |
repeat
    |
game ends
```

Verify:

- no protocol desynchronization,
- no illegal moves,
- no unexpected process termination,
- acceptable move times,
- stable memory use.

---

# 24. Release Build

The release build should:

- compile with the intended optimization flags,
- use the exact tournament configuration,
- include a version identifier,
- pass all automated correctness tests,
- pass UCI smoke tests,
- pass at least one end-to-end integration game.

---

# 25. Deployment Reproducibility

Record:

```text
Git commit/tag
Compiler version
Build flags
Operating system
Architecture
Configuration
TT size
Search configuration
Heuristic version
```

This makes the exact tournament engine identifiable.

---

# 26. Platform Dependency Isolation

Anything Lichess-specific should remain outside:

```text
board/
move/
search/
evaluation/
```

The core engine should remain usable with:

```text
terminal UCI
chess GUI
local engine match
Lichess adapter
```

without rewriting the chess logic.

---

# 27. Resource Monitoring

Before tournament deployment measure:

```text
CPU utilization
RAM usage
TT memory
average NPS
peak search depth
average move time
```

Watch for:

- memory growth,
- runaway quiescence,
- unexpected time spikes,
- excessive logging.

---

# 28. Final Deployment Checklist

```text
[ ] Core tests pass
[ ] Perft suite passes
[ ] FEN tests pass
[ ] Make/unmake tests pass
[ ] Hash tests pass
[ ] Search tests pass
[ ] Tactical suite passes
[ ] UCI startup passes
[ ] UCI position passes
[ ] UCI search passes
[ ] Stop handling passes
[ ] Time management passes
[ ] Lichess end-to-end game passes
[ ] Credentials are external
[ ] Release version recorded
[ ] Tournament configuration frozen
```
