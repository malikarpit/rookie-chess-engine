// ============================================================================
// tt.cpp — Transposition Table implementation
// ============================================================================

#include "search/tt.hpp"

namespace chess {

TranspositionTable::TranspositionTable(size_t mb) {
    resize(mb);
}

void TranspositionTable::resize(size_t mb) {
    if (mb == 0) mb = 1;
    size_t num_bytes = mb * 1024 * 1024;

    // Determine largest power of 2 entries that fits in num_bytes
    size_t count = 1;
    while ((count << 1) * sizeof(TTEntry) <= num_bytes) {
        count <<= 1;
    }
    if (count < 1024) count = 1024;

    entries_.assign(count, TTEntry{});
    mask_ = count - 1;
    size_mb_ = mb;
    stats_.reset();
}

void TranspositionTable::clear() {
    std::fill(entries_.begin(), entries_.end(), TTEntry{});
    stats_.reset();
}

bool TranspositionTable::probe(uint64_t key, TTEntry& entry) const noexcept {
    ++stats_.probes;
    size_t idx = key & mask_;
    const TTEntry& slot = entries_[idx];

    if (slot.key == key && slot.bound != Bound::NONE) {
        ++stats_.hits;
        entry = slot;
        return true;
    }
    return false;
}

void TranspositionTable::store(uint64_t key, int depth, Score score,
                               Bound bound, Move best_move) noexcept {
    ++stats_.stores;
    size_t idx = key & mask_;
    TTEntry& slot = entries_[idx];

    if (slot.bound != Bound::NONE && slot.key != key) {
        ++stats_.overwrites;
    }

    // Replacement logic (docs/10 §20):
    // 1. Empty slot: always replace.
    // 2. Same key: retain previous best move if incoming is empty;
    //    replace if depth >= slot.depth or if new bound is EXACT.
    // 3. Different key: replace if old entry is from a past generation
    //    or new depth >= old depth.
    bool replace = false;

    if (slot.bound == Bound::NONE) {
        replace = true;
    } else if (slot.key == key) {
        if (best_move.is_none() && !slot.best_move.is_none()) {
            best_move = slot.best_move;
        }
        if (depth >= slot.depth || bound == Bound::EXACT || slot.bound != Bound::EXACT) {
            replace = true;
        }
    } else {
        if (slot.age != current_age_ || depth >= slot.depth) {
            replace = true;
        }
    }

    if (replace) {
        slot.key = key;
        slot.best_move = best_move;
        slot.score = static_cast<int16_t>(score);
        slot.depth = static_cast<int8_t>(std::clamp(depth, -128, 127));
        slot.bound = bound;
        slot.age = current_age_;
    }
}

} // namespace chess
