// ============================================================================
// move.hpp — Compact 16-bit move encoding
// ============================================================================
//
// INPUTS:   Square indices and move category from types.hpp.
// OUTPUTS:  Move type that can be stored, compared, and decoded cheaply.
// RESPONSIBILITY: Encode/decode from-square, to-square, and move flags
//           in a single 16-bit value.
// DOES NOT: Validate legality, generate moves, or store captured piece.
//
// Bit layout (16 bits total):
//
//   Bits  0– 5 : from square (0..63)
//   Bits  6–11 : to square   (0..63)
//   Bits 12–15 : flags       (0..15)
//
// Flag encoding (docs/06 §3):
//
//   0000  quiet move
//   0001  double pawn push
//   0010  kingside castle
//   0011  queenside castle
//   0100  capture
//   0101  en passant capture
//   1000  knight promotion
//   1001  bishop promotion
//   1010  rook promotion
//   1011  queen promotion
//   1100  knight promotion capture
//   1101  bishop promotion capture
//   1110  rook promotion capture
//   1111  queen promotion capture
//
// ============================================================================
#pragma once

#include "types.hpp"

namespace chess {

// ── Move flags ──────────────────────────────────────────────────────────────

enum MoveFlag : uint16_t {
    MF_QUIET             = 0b0000,
    MF_DOUBLE_PAWN_PUSH  = 0b0001,
    MF_KING_CASTLE       = 0b0010,
    MF_QUEEN_CASTLE      = 0b0011,
    MF_CAPTURE           = 0b0100,
    MF_EP_CAPTURE        = 0b0101,
    // 0110, 0111 unused
    MF_KNIGHT_PROMO      = 0b1000,
    MF_BISHOP_PROMO      = 0b1001,
    MF_ROOK_PROMO        = 0b1010,
    MF_QUEEN_PROMO       = 0b1011,
    MF_KNIGHT_PROMO_CAP  = 0b1100,
    MF_BISHOP_PROMO_CAP  = 0b1101,
    MF_ROOK_PROMO_CAP    = 0b1110,
    MF_QUEEN_PROMO_CAP   = 0b1111,
};

// ── Move class ──────────────────────────────────────────────────────────────

class Move {
public:
    constexpr Move() noexcept : data_(0) {}

    constexpr Move(Square from, Square to, MoveFlag flags = MF_QUIET) noexcept
        : data_(static_cast<uint16_t>(
              (static_cast<uint16_t>(flags) << 12) |
              (static_cast<uint16_t>(to) << 6) |
              static_cast<uint16_t>(from)
          )) {}

    // ── Decode ──────────────────────────────────────────────────────────

    [[nodiscard]] constexpr Square from() const noexcept {
        return static_cast<Square>(data_ & 0x3F);
    }

    [[nodiscard]] constexpr Square to() const noexcept {
        return static_cast<Square>((data_ >> 6) & 0x3F);
    }

    [[nodiscard]] constexpr MoveFlag flags() const noexcept {
        return static_cast<MoveFlag>(data_ >> 12);
    }

    // ── Query helpers ───────────────────────────────────────────────────

    [[nodiscard]] constexpr bool is_capture() const noexcept {
        // Bit 2 of flags is set for captures, and bit 2 is also set in
        // promotion-captures (flags >= 0b1100). EP capture has flag 0101.
        auto f = flags();
        return (f & MF_CAPTURE) != 0;
    }

    [[nodiscard]] constexpr bool is_promotion() const noexcept {
        return (flags() & 0b1000) != 0;
    }

    [[nodiscard]] constexpr bool is_castle() const noexcept {
        auto f = flags();
        return f == MF_KING_CASTLE || f == MF_QUEEN_CASTLE;
    }

    [[nodiscard]] constexpr bool is_en_passant() const noexcept {
        return flags() == MF_EP_CAPTURE;
    }

    [[nodiscard]] constexpr bool is_double_pawn_push() const noexcept {
        return flags() == MF_DOUBLE_PAWN_PUSH;
    }

    /// Promotion piece type (only valid if is_promotion() == true).
    [[nodiscard]] constexpr PieceType promotion_piece_type() const noexcept {
        // flags & 0b0011 gives: 00=knight, 01=bishop, 10=rook, 11=queen
        // Map to PieceType: KNIGHT=1, BISHOP=2, ROOK=3, QUEEN=4
        return static_cast<PieceType>((flags() & 0b0011) + 1);
    }

    // ── Comparison / hashing ────────────────────────────────────────────

    [[nodiscard]] constexpr bool operator==(const Move& other) const noexcept {
        return data_ == other.data_;
    }
    [[nodiscard]] constexpr bool operator!=(const Move& other) const noexcept {
        return data_ != other.data_;
    }

    /// Raw 16-bit representation (for TT storage, comparison, etc.).
    [[nodiscard]] constexpr uint16_t raw() const noexcept { return data_; }

    /// Null move check.
    [[nodiscard]] constexpr bool is_none() const noexcept { return data_ == 0; }

    /// Named constant for "no move".
    static constexpr Move none() noexcept { return Move(); }

private:
    uint16_t data_;
};

static_assert(sizeof(Move) == 2, "Move must be exactly 16 bits");

} // namespace chess
