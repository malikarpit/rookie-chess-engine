// ============================================================================
// zobrist.hpp — Zobrist random key tables for position hashing
// ============================================================================
//
// INPUTS:   Piece, Square, CastlingRights, Color from types.hpp.
// OUTPUTS:  Precomputed 64-bit random keys for incremental hashing.
// RESPONSIBILITY: Provide deterministic random keys so that every
//           position produces a unique (with high probability) hash.
// DOES NOT: Store or manage hash state — that belongs to Position.
//
// Key construction (docs/10 §15):
//   hash  = XOR of pieceSquareKey[piece][square] for all occupied squares
//   hash ^= sideToMoveKey  (if Black to move)
//   hash ^= castlingKey[castlingRights]
//   hash ^= enPassantFileKey[file]  (if EP square is set)
//
// ============================================================================
#pragma once

#include "types.hpp"
#include <array>
#include <cstdint>

namespace chess {
namespace zobrist {

// Deterministic PRNG for generating Zobrist keys at compile time.
// Uses a 64-bit xorshift variant seeded with a fixed value.
constexpr uint64_t SEED = 0x98F107B2E4D3C6A5ULL;

constexpr uint64_t xorshift64(uint64_t state) noexcept {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

// Generate all Zobrist keys at compile time using constexpr lambdas.

// 12 piece types × 64 squares = 768 keys
inline constexpr auto PIECE_SQUARE_KEYS = []() {
    std::array<std::array<uint64_t, 64>, 12> table{};
    uint64_t state = SEED;
    for (int piece = 0; piece < 12; ++piece) {
        for (int sq = 0; sq < 64; ++sq) {
            state = xorshift64(state);
            table[piece][sq] = state;
        }
    }
    return table;
}();

// Side-to-move key (XOR'd in when Black is to move)
inline constexpr auto SIDE_KEY = []() {
    uint64_t state = SEED;
    // Skip past all piece-square keys
    for (int i = 0; i < 768; ++i)
        state = xorshift64(state);
    state = xorshift64(state);
    return state;
}();

// 16 castling-rights combinations (4-bit bitmask)
inline constexpr auto CASTLING_KEYS = []() {
    std::array<uint64_t, 16> table{};
    uint64_t state = SEED;
    // Skip past piece-square keys + side key
    for (int i = 0; i < 769; ++i)
        state = xorshift64(state);
    for (int i = 0; i < 16; ++i) {
        state = xorshift64(state);
        table[i] = state;
    }
    return table;
}();

// 8 en-passant file keys (only the file matters for hash identity)
inline constexpr auto EP_FILE_KEYS = []() {
    std::array<uint64_t, 8> table{};
    uint64_t state = SEED;
    // Skip past piece-square keys + side key + castling keys
    for (int i = 0; i < 785; ++i)
        state = xorshift64(state);
    for (int i = 0; i < 8; ++i) {
        state = xorshift64(state);
        table[i] = state;
    }
    return table;
}();

// ── Lookup helpers ──────────────────────────────────────────────────────────

/// Key for a specific piece on a specific square.
[[nodiscard]] constexpr uint64_t piece_key(Piece p, Square sq) noexcept {
    return PIECE_SQUARE_KEYS[static_cast<int>(p)][static_cast<int>(sq)];
}

/// Key for side-to-move (XOR when Black).
[[nodiscard]] constexpr uint64_t side_key() noexcept {
    return SIDE_KEY;
}

/// Key for a specific castling rights combination.
[[nodiscard]] constexpr uint64_t castling_key(CastlingRights cr) noexcept {
    return CASTLING_KEYS[static_cast<int>(cr)];
}

/// Key for en-passant file (only valid when EP square exists).
[[nodiscard]] constexpr uint64_t ep_key(int file) noexcept {
    return EP_FILE_KEYS[file];
}

} // namespace zobrist
} // namespace chess
