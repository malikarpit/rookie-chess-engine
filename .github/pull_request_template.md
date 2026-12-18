## Summary
- What changed and why:

## Verification
- [ ] `cmake --build build --target chess_bot chess_tests --parallel` succeeds cleanly
- [ ] `ctest --test-dir build --output-on-failure` passes (489/489)
- [ ] `pytest tests/test_analytics.py -v` passes (25/25)
- [ ] No local `.env`, tokens, or `build/` artifacts committed
