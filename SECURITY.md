# Security Policy

## Scope

**Rookie** is a local C++20 UCI chess engine with an optional zero-dependency Python Lichess bot adapter and local analytics dashboard.

- **Credential Handling:** Keep Lichess API tokens (`LICHESS_TOKEN`) strictly inside local `.env` files (ignored by `.gitignore`). Never commit `.env` or `deployment/config.json`.
- **Memory Safety:** Core C++20 engine code is compiled with `-Wall -Wextra -Wpedantic -Werror=return-type` and verified against 489 GoogleTest unit/regression tests.
- **Dashboard Binding:** `analytics/web_dashboard.py` is intended for local loopback telemetry inspection only.

## Reporting a Vulnerability

Please report security issues privately via **GitHub Security Advisories** (`Security → Advisories → Report a vulnerability`). Reports are acknowledged within 72 hours.
