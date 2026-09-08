#!/usr/bin/env bash
#
# Launch script for ChessBot Tournament Bot on Lichess
# docs/16_UCI_LICHESS_TESTING_AND_DEPLOYMENT.md §22
#

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

echo "=== ChessBot Lichess Tournament Launcher ==="
echo "Project root: ${ROOT_DIR}"

# 1. Build release binary if not present or outdated
if [ ! -f "${ROOT_DIR}/build/chess_bot" ]; then
    echo "Building release binary chess_bot..."
    cmake -B "${ROOT_DIR}/build" -DCMAKE_BUILD_TYPE=Release "${ROOT_DIR}"
    cmake --build "${ROOT_DIR}/build" --target chess_bot --parallel
fi

echo "Binary confirmed: ${ROOT_DIR}/build/chess_bot"

# 2. Check for token
if [ -z "${LICHESS_TOKEN:-}" ]; then
    if [ -f "${SCRIPT_DIR}/config.json" ]; then
        echo "Using token from config.json (if present)"
    else
        echo "WARNING: LICHESS_TOKEN environment variable is not set."
        echo "Please export your personal bot token:"
        echo "  export LICHESS_TOKEN=\"your_lichess_token_here\""
        echo "or configure deployment/config.json"
        echo ""
    fi
fi

# 3. Create default config.json if not present
if [ ! -f "${SCRIPT_DIR}/config.json" ]; then
    echo "Creating deployment/config.json from template..."
    cp "${SCRIPT_DIR}/config.example.json" "${SCRIPT_DIR}/config.json"
fi

# 4. Start Python adapter
echo "Starting Lichess adapter..."
exec python3 "${SCRIPT_DIR}/lichess_adapter.py" --config "${SCRIPT_DIR}/config.json" "$@"
