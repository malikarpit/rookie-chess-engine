// ============================================================================
// polyglot.hpp — Standard Polyglot (.bin) Binary Opening Book Reader
// ============================================================================
//
// Implements the universal Polyglot binary opening book standard:
// - 781-entry 64-bit Zobrist pseudo-random table (HGM / Polyglot specification)
// - Binary search over 16-byte big-endian records (key, move, weight, learn)
// - Polyglot move decoding with standard castling translation (e1h1 -> e1g1)
// - Weighted candidate selection and seamless UCI integration
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/move.hpp"

#include <string>
#include <vector>
#include <cstdint>
#include <random>

namespace chess {

#pragma pack(push, 1)
struct PolyglotRawEntry {
    uint64_t key;
    uint16_t move;
    uint16_t weight;
    uint32_t learn;
};
#pragma pack(pop)

struct PolyglotEntry {
    uint64_t key;
    uint16_t move;
    uint16_t weight;
    uint32_t learn;
};

/// Compute Polyglot-compliant 64-bit Zobrist key for the position.
[[nodiscard]] uint64_t compute_polyglot_hash(const Position& pos);

/// Decode a Polyglot 16-bit move into a legal engine Move.
/// Returns Move::none() if invalid or illegal in pos.
[[nodiscard]] Move decode_polyglot_move(Position& pos, uint16_t raw_move);

class PolyglotBook {
public:
    PolyglotBook() = default;
    ~PolyglotBook() { close(); }

    /// Load Polyglot binary book from file path.
    /// Returns true on success, false if file missing or malformed.
    bool load(const std::string& path);

    /// Close and unload currently loaded book.
    void close();

    /// Check if a book is currently loaded and non-empty.
    [[nodiscard]] bool is_loaded() const noexcept { return !entries_.empty(); }

    /// Number of entries loaded in the book.
    [[nodiscard]] size_t size() const noexcept { return entries_.size(); }

    /// Path of currently loaded book.
    [[nodiscard]] const std::string& path() const noexcept { return path_; }

    /// Query the book for a move in the current position.
    /// If pick_best is true, picks the legal entry with highest weight.
    /// Otherwise, probabilistically samples among legal moves weighted by weight.
    /// Returns Move::none() if no book move exists.
    [[nodiscard]] Move get_move(Position& pos, bool pick_best = false);

private:
    std::string path_;
    std::vector<PolyglotEntry> entries_;
};

/// Global Polyglot opening book instance.
[[nodiscard]] PolyglotBook& get_global_polyglot_book();

} // namespace chess
