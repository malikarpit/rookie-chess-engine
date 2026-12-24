// ============================================================================
// nnue_features.hpp — Pluggable NNUE feature-set concept & 768 layout
// ============================================================================
//
// INPUTS:   Position / Piece / Square / Color from board/.
// OUTPUTS:  Compile-time feature-set metadata and sparse active feature indices.
// RESPONSIBILITY: Define the C++20 NNUEFeatureSet concept and implement the
//           PieceSquare768 (768 = 2 × 6 × 64) feature set so future HalfKP
//           (40,960 = 64 × 10 × 64) can drop in without changing the loader
//           contract or search code.
// DOES NOT: Implement HalfKP, neural network math, weight I/O, or SIMD kernels.
//
// Exact PieceSquare768 index formula (LERF: a1=0 .. h8=63):
//   rel_color = (piece_color(pc) == perspective) ? 0 : 1   // 0 = own, 1 = opp
//   rel_pt    = static_cast<uint32_t>(piece_type(pc))      // 0..5 = P,N,B,R,Q,K
//   rel_sq    = (perspective == WHITE) ? sq : flip_square(sq) // vertical flip (sq ^ 56)
//   index     = rel_color * 384 + rel_pt * 64 + static_cast<uint32_t>(rel_sq)
//
// Properties:
//   - Range: [0, 767] (exact 768 features)
//   - Perspective symmetry: mirroring board ranks and swapping colors yields
//     the identical feature set from the opposing perspective.
//   - king_sq parameter is accepted by feature_index() solely for interface
//     compatibility with king-bucketed feature sets such as HalfKP.
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "board/types.hpp"

#include <cassert>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>

namespace chess::nnue {

// ── Feature-set identifiers (persisted in binary weight header) ─────────────

enum class NNUEFeatureSetId : uint32_t {
    Unknown        = 0,
    PieceSquare768 = 1,   // 2 * 6 * 64 = 768 features (Phase II active)
    HalfKP40960    = 2,   // 64 * 10 * 64 = 40,960 features (reserved for future backlog)
};

[[nodiscard]] constexpr const char* to_string(NNUEFeatureSetId id) noexcept {
    switch (id) {
        case NNUEFeatureSetId::PieceSquare768: return "PieceSquare768";
        case NNUEFeatureSetId::HalfKP40960:    return "HalfKP40960";
        case NNUEFeatureSetId::Unknown:        return "Unknown";
    }
    return "Unknown";
}

// ── Pluggable NNUEFeatureSet C++20 concept ──────────────────────────────────

template <typename FS>
concept NNUEFeatureSet = requires(
    const Position& pos,
    Color perspective,
    Square king_sq,
    Square new_king_sq,
    Piece pc,
    Square sq,
    std::span<uint32_t> out)
{
    { FS::ID } -> std::convertible_to<NNUEFeatureSetId>;
    { FS::NUM_FEATURES } -> std::convertible_to<uint32_t>;
    { FS::MAX_ACTIVE_FEATURES } -> std::convertible_to<std::size_t>;
    { FS::feature_index(perspective, king_sq, pc, sq) } -> std::convertible_to<uint32_t>;
    { FS::needs_full_refresh(perspective, king_sq, new_king_sq) } -> std::convertible_to<bool>;
    { FS::extract_active(pos, perspective, out) } -> std::convertible_to<std::size_t>;
};

// ── PieceSquare768 (768 = 2 × 6 × 64) ───────────────────────────────────────

struct PieceSquare768 {
    static constexpr NNUEFeatureSetId ID = NNUEFeatureSetId::PieceSquare768;
    static constexpr uint32_t PLANES_PER_COLOR = static_cast<uint32_t>(PIECE_TYPE_COUNT); // 6
    static constexpr uint32_t SQUARES_PER_PLANE = static_cast<uint32_t>(SQUARE_COUNT);    // 64
    static constexpr uint32_t FEATURES_PER_COLOR = PLANES_PER_COLOR * SQUARES_PER_PLANE;  // 384
    static constexpr uint32_t NUM_FEATURES = static_cast<uint32_t>(COLOR_COUNT) * FEATURES_PER_COLOR; // 768
    static constexpr std::size_t MAX_ACTIVE_FEATURES = 32;

    static_assert(NUM_FEATURES == 768, "PieceSquare768 must have exactly 768 features");

    /// Compute the canonical feature index in [0, 768) for a piece on `sq`
    /// from `perspective`'s point of view. `king_sq` is unused for 768-feature
    /// encoding and exists for drop-in compatibility with HalfKP.
    [[nodiscard]] static constexpr uint32_t feature_index(
        Color perspective,
        Square /*king_sq*/,
        Piece pc,
        Square sq) noexcept
    {
        assert(pc != NO_PIECE);
        assert(is_valid_square(static_cast<int>(sq)));

        const uint32_t rel_color = (piece_color(pc) == perspective) ? 0u : 1u;
        const uint32_t rel_pt = static_cast<uint32_t>(piece_type(pc));
        const Square rel_sq = (perspective == WHITE) ? sq : flip_square(sq);

        return rel_color * FEATURES_PER_COLOR
             + rel_pt * SQUARES_PER_PLANE
             + static_cast<uint32_t>(rel_sq);
    }

    /// PieceSquare768 has no king-bucket dependency, so moving a king only
    /// updates its own piece-square feature and never requires a full refresh.
    [[nodiscard]] static constexpr bool needs_full_refresh(
        Color /*perspective*/,
        Square /*old_king_sq*/,
        Square /*new_king_sq*/) noexcept
    {
        return false;
    }

    /// Extract all active feature indices for `pos` from `perspective`'s POV.
    /// Caller must provide `out.size() >= MAX_ACTIVE_FEATURES`.
    [[nodiscard]] static std::size_t extract_active(
        const Position& pos,
        Color perspective,
        std::span<uint32_t> out) noexcept
    {
        assert(out.size() >= MAX_ACTIVE_FEATURES);
        const Square king_sq = pos.king_square(perspective);
        std::size_t count = 0;

        for (int c = WHITE; c <= BLACK; ++c) {
            const Color col = static_cast<Color>(c);
            for (int pt = PAWN; pt <= KING; ++pt) {
                const PieceType ptype = static_cast<PieceType>(pt);
                const Piece pc = make_piece(col, ptype);
                Bitboard bb = pos.pieces(col, ptype);
                while (bb) {
                    const Square sq = pop_lsb(bb);
                    if (count >= out.size()) {
                        return count;
                    }
                    out[count++] = feature_index(perspective, king_sq, pc, sq);
                }
            }
        }
        return count;
    }
};

static_assert(NNUEFeatureSet<PieceSquare768>, "PieceSquare768 must satisfy NNUEFeatureSet");

} // namespace chess::nnue
