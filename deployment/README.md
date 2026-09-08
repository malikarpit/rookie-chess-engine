# Lichess Deployment & Tournament Integration

This directory contains the deployment package and tournament adapter for connecting **ChessBot** to [Lichess](https://lichess.org) via the official Lichess Bot API.

## Architecture

```text
       Lichess Server
             | (HTTPS / NDJSON streams)
             v
+--------------------------+
|  lichess_adapter.py      |  (Zero-dependency Python adapter)
+--------------------------+
             | (UCI Protocol over stdin / stdout)
             v
+--------------------------+
|  ./build/chess_bot       |  (Native C++20 Tournament Engine)
+--------------------------+
```

Per **`docs/16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md`**, the engine core remains strictly separated from network code. The adapter manages authentication, challenge filtering, event streaming, clock formatting, and move dispatch.

---

## 1. Prerequisites

- Python 3.8+ (uses standard library only — no `pip install` required)
- C++20 compiler (`clang++` or `g++`) and CMake 3.20+
- A Lichess Bot account and OAuth API token

---

## 2. Setting Up a Lichess Bot Account

1. Register a new account on [Lichess](https://lichess.org/signup).
2. Upgrade the account to a **Bot Account**:
   - Go to [Lichess Bot Upgrade](https://lichess.org/api#tag/Bot/operation/botAccountUpgrade) (Note: Bot upgrade is permanent for the account; it must not have played human games yet).
3. Generate a Personal API Token:
   - Go to **Preferences → API Access Tokens**.
   - Select the `bot:play` (Play games with the bot API) scope.
   - Copy the generated token (`lip_...`).

---

## 3. Security & Credentials

Per **`docs/16 §21`**, **NEVER** commit API tokens into git. Inject the token via environment variable:

```bash
export LICHESS_TOKEN="your_lichess_token_here"
```

---

## 4. Configuration (`config.json`)

Copy `config.example.json` to `config.json`:

```bash
cp deployment/config.example.json deployment/config.json
```

Key configuration options:
- `engine.path`: Path to compiled `chess_bot` executable (default: `./build/chess_bot`).
- `engine.hash_mb`: Transposition Table size in megabytes (default: 64).
- `challenge_rules.accept_bot`: Accept incoming challenges from other bots.
- `challenge_rules.accept_human`: Accept incoming challenges from human players.
- `challenge_rules.time_controls`: Supported time controls (`bullet`, `blitz`, `rapid`, `classical`).
- `challenge_rules.max_concurrent_games`: Maximum simultaneous games (default: 1 for tournament discipline).

---

## 5. Launching the Bot

Using the provided launch script:

```bash
./deployment/launch.sh
```

Or manually:

```bash
python3 deployment/lichess_adapter.py --config deployment/config.json
```

---

## 6. Offline Testing & CI

The adapter includes a full mock Lichess server in `deployment/mock_lichess_server.py`. You can run the complete automated integration test suite without an internet connection or Lichess account:

```bash
python3 tests/test_lichess_adapter.py
```
