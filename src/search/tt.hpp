// ============================================================================
// tt.hpp — Transposition Table and Zobrist Search Integration
// ============================================================================
//
// INPUTS:   Zobrist key from position.hpp, search depths, scores, bounds, moves.
// OUTPUTS:  Cached search results (exact, lower bound, upper bound), best moves.
// RESPONSIBILITY: High-performance fixed-size hash table caching minimax subtrees.
//                 Provides O(1) probe/store, mate-distance normalization,
//                 replacement policy, and search diagnostics.
// DOES NOT: Perform board moves or evaluate positions directly.
//
// Architecture (docs/10 §9–§28):
//   Node entry → TT probe → cutoff / move ordering
//   Node exit  → TT store (bound determination + mate normalization)
//
// ============================================================================
#pragma once

#include "board/types.hpp"
#include "board/move.hpp"

#include <vector>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <algorithm>

namespace chess {

// ── Bound types (docs/10 §11) ──────────────────────────────────────────────

enum class Bound : uint8_t {
    NONE       = 0,
    EXACT      = 1,  // Accurate minimax value within (alpha, beta)
    LOWERBOUND = 2,  // Beta cutoff (true score >= stored score)
    UPPERBOUND = 3   // Alpha fail-low (true score <= stored score)
};

// ── Transposition Table Entry (docs/10 §19) ─────────────────────────────────
// Exactly 16 bytes: optimal cache alignment (4 entries per 64-byte cache line).

struct TTEntry {
    uint64_t key{0};            // Full 64-bit Zobrist key for collision rejection (8 bytes)
    Move     best_move{};       // Best move from this node for move ordering (2 bytes)
    int16_t  score{0};          // Normalized score in [-32768, 32767] (2 bytes)
    int8_t   depth{0};          // Search depth (1 byte)
    Bound    bound{Bound::NONE};// Bound type (1 byte)
    uint8_t  age{0};            // Search generation counter (1 byte)
    uint8_t  padding{0};        // Unused padding to maintain 16 bytes (1 byte)
};

static_assert(sizeof(TTEntry) == 16, "TTEntry must be exactly 16 bytes for optimal cache alignment");

// ── Mate score normalization (docs/10 §23) ─────────────────────────────────
// Mate scores are relative to root ply. Storing them as-is would corrupt mate
// distances when probed at a different ply or root.

[[nodiscard]] inline Score score_to_tt(Score score, int ply) noexcept {
    if (score > SCORE_MATE - 200 && score <= SCORE_MATE) return score + ply;
    if (score < -SCORE_MATE + 200 && score >= -SCORE_MATE) return score - ply;
    return score;
}

[[nodiscard]] inline Score score_from_tt(Score score, int ply) noexcept {
    if (score > SCORE_MATE - 200 && score <= SCORE_MATE) return score - ply;
    if (score < -SCORE_MATE + 200 && score >= -SCORE_MATE) return score + ply;
    return score;
}

// ── TT Diagnostic Statistics (docs/10 §27) ──────────────────────────────────

struct TTStats {
    uint64_t probes{0};
    uint64_t hits{0};
    uint64_t cutoffs{0};
    uint64_t stores{0};
    uint64_t overwrites{0};

    void reset() noexcept {
        probes = hits = cutoffs = stores = overwrites = 0;
    }

    [[nodiscard]] double hit_rate() const noexcept {
        return probes > 0 ? static_cast<double>(hits) / static_cast<double>(probes) : 0.0;
    }
};

// ── Transposition Table Class (docs/10 §10, §20, §21) ──────────────────────

class TranspositionTable {
public:
    /// Construct table with given size in megabytes (default 16MB).
    explicit TranspositionTable(size_t mb = 16);

    /// Resize table to the given megabytes (power of 2 number of entries).
    void resize(size_t mb);

    /// Clear all entries in the table.
    void clear();

    /// Advance the search generation/age (called at start of a new search).
    void new_search() noexcept {
        ++current_age_;
    }

    /// Probe the table with a 64-bit Zobrist key.
    /// Returns true if a valid matching entry exists.
    bool probe(uint64_t key, TTEntry& entry) const noexcept;

    /// Store an entry into the table with replacement logic.
    void store(uint64_t key, int depth, Score score, Bound bound,
               Move best_move) noexcept;

    /// Increment cutoff counter when a probe yields a cutoff.
    void record_cutoff() noexcept {
        ++stats_.cutoffs;
    }

    /// Access performance metrics.
    [[nodiscard]] const TTStats& stats() const noexcept { return stats_; }
    void reset_stats() noexcept { stats_.reset(); }

    /// Table geometry info.
    [[nodiscard]] size_t size_mb() const noexcept { return size_mb_; }
    [[nodiscard]] size_t entry_count() const noexcept { return entries_.size(); }
    [[nodiscard]] uint8_t current_age() const noexcept { return current_age_; }

private:
    std::vector<TTEntry> entries_;
    size_t               mask_{0};
    size_t               size_mb_{0};
    uint8_t              current_age_{0};
    mutable TTStats      stats_{};
};

} // namespace chess
