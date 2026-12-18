# Contributing to Rookie

Contributions to search efficiency, evaluation heuristics, Polyglot opening book tooling, or UCI/analytics reliability are welcome.

## Build & Verify Locally

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target chess_bot chess_tests --parallel
ctest --test-dir build --output-on-failure
pytest tests/test_analytics.py -v
```

## Pull Request Guidelines

- Keep evaluation changes cleanly decoupled inside `src/eval/` (`evaluate(const Position&)`).
- Add GoogleTest regression cases under `tests/` for any tactical bug fix or search pruning change.
- For strength-oriented search/eval changes, report Elo/score results from multi-game Stockfish or self-play matches alongside node-throughput impact.
- Never commit `build/`, `.env`, local tokens, or raw tournament run dumps.
