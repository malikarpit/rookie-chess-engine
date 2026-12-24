// ============================================================================
// nnue_format.hpp — Versioned binary weight-file header specification
// ============================================================================
//
// Binary layout (little-endian, fixed 64 bytes, zero implicit padding):
//
//   Offset  Size  Type      Field            Notes
//   ------  ----  --------  ---------------  ---------------------------------
//   0x00    4     char[4]   magic            "RNNU"
//   0x04    4     uint32    format_version   1 (NNUE_FORMAT_VERSION)
//   0x08    4     uint32    feature_set_id   1 = PieceSquare768, 2 = HalfKP40960
//   0x0C    4     uint32    input_size       Must match FeatureSet::NUM_FEATURES
//   0x10    4     uint32    hidden_size      L1 neurons per perspective (e.g. 128)
//   0x14    4     uint32    output_size      Network outputs (e.g. 1)
//   0x18    2     uint16    perspectives     1 = single, 2 = dual (STM + NSTM)
//   0x1A    2     uint16    activation_id    0 = CReLU, 1 = SCReLU
//   0x1C    2     uint16    weight_dtype     1 = Int16
//   0x1E    2     uint16    reserved_flags   Must be 0 in v1
//   0x20    4     int32     qa               L1 accumulator quant scale (e.g. 255)
//   0x24    4     int32     qb               L2 weight quant scale (e.g. 64)
//   0x28    4     int32     eval_scale       Centipawn output scale (e.g. 400)
//   0x2C    4     uint32    header_reserved  Must be 0 in v1 (aligns payload_bytes)
//   0x30    8     uint64    payload_bytes    Exact weight payload byte count
//   0x38    4     uint32    payload_crc32    IEEE 802.3 CRC-32 of payload bytes
//   0x3C    4     uint32    tail_reserved    Must be 0 in v1
//   Total:  64 bytes
//
// Payload layout for v1 (little-endian, row-major):
//   1. ft_weights : [input_size * hidden_size]                int16_t (scale: qa)
//   2. ft_biases  : [hidden_size]                             int16_t (scale: qa)
//   3. out_weights: [perspectives * hidden_size * output_size] int16_t (scale: qb)
//   4. out_biases : [output_size]                             int32_t (scale: qa * qb)
//
// Storing out_biases as int32_t prevents silent int16_t overflow when qb is
// increased or |out_bias_real| > 2.0 (at qa=255, qb=64, qa*qb = 16,320).
//
// SCReLU quantized evaluation math (reference for trainer & C++ loader):
//   For each accumulator value x (int16_t):
//     c = clamp(int32_t(x), 0, qa)
//     sum = Σ (int64_t(c) * int64_t(c)) * int64_t(out_weight)   // scale: qa^2 * qb
//   num      = (sum + int64_t(out_bias) * int64_t(qa)) * int64_t(eval_scale)
//   denom    = int64_t(qa) * int64_t(qa) * int64_t(qb)
//   final_cp = num / denom   // trunc-toward-zero in C++; in Python match with
//                            // int(num / denom) or explicit trunc, NOT // !
//
// ============================================================================
#pragma once

#include "eval/nnue_features.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace chess::nnue {

// ── Format constants ────────────────────────────────────────────────────────

inline constexpr std::array<char, 4> NNUE_MAGIC = {'R', 'N', 'N', 'U'};
inline constexpr uint32_t NNUE_FORMAT_VERSION = 1;
inline constexpr std::size_t NNUE_HEADER_SIZE = 64;

enum class NNUEActivationId : uint16_t {
    CReLU  = 0,
    SCReLU = 1,
};

enum class NNUEWeightDType : uint16_t {
    Int16 = 1,
};

// ── Validation errors (fail loudly, never UB or silent garbage) ─────────────

enum class NNUEFormatError : uint8_t {
    Ok = 0,
    TruncatedHeader,
    BadMagic,
    UnsupportedVersion,
    FeatureSetMismatch,
    DimensionMismatch,
    InvalidPerspective,
    UnsupportedActivation,
    UnsupportedDType,
    InvalidQuantization,
    NonZeroReserved,
    SizeOverflow,
    PayloadSizeMismatch,
    ChecksumMismatch,
};

[[nodiscard]] constexpr const char* to_string(NNUEFormatError err) noexcept {
    switch (err) {
        case NNUEFormatError::Ok:                    return "ok";
        case NNUEFormatError::TruncatedHeader:       return "truncated header";
        case NNUEFormatError::BadMagic:              return "bad magic bytes";
        case NNUEFormatError::UnsupportedVersion:    return "unsupported format version";
        case NNUEFormatError::FeatureSetMismatch:    return "feature-set ID mismatch";
        case NNUEFormatError::DimensionMismatch:     return "layer dimension mismatch";
        case NNUEFormatError::InvalidPerspective:    return "invalid perspective count";
        case NNUEFormatError::UnsupportedActivation: return "unsupported activation ID";
        case NNUEFormatError::UnsupportedDType:      return "unsupported weight dtype";
        case NNUEFormatError::InvalidQuantization:   return "invalid quantization parameters";
        case NNUEFormatError::NonZeroReserved:       return "non-zero reserved header field";
        case NNUEFormatError::SizeOverflow:          return "payload byte count overflow";
        case NNUEFormatError::PayloadSizeMismatch:   return "payload size mismatch";
        case NNUEFormatError::ChecksumMismatch:      return "payload CRC-32 mismatch";
    }
    return "unknown error";
}

// ── Header struct (exact 64-byte natural layout) ────────────────────────────

struct NNUEFileHeader {
    std::array<char, 4> magic{NNUE_MAGIC};
    uint32_t format_version{NNUE_FORMAT_VERSION};
    uint32_t feature_set_id{static_cast<uint32_t>(NNUEFeatureSetId::PieceSquare768)};
    uint32_t input_size{PieceSquare768::NUM_FEATURES};
    uint32_t hidden_size{128};
    uint32_t output_size{1};
    uint16_t perspectives{2};
    uint16_t activation_id{static_cast<uint16_t>(NNUEActivationId::SCReLU)};
    uint16_t weight_dtype{static_cast<uint16_t>(NNUEWeightDType::Int16)};
    uint16_t reserved_flags{0};
    int32_t  qa{255};
    int32_t  qb{64};
    int32_t  eval_scale{400};
    uint32_t header_reserved{0};
    uint64_t payload_bytes{0};
    uint32_t payload_crc32{0};
    uint32_t tail_reserved{0};
};

static_assert(sizeof(NNUEFileHeader) == NNUE_HEADER_SIZE,
              "NNUEFileHeader must be exactly 64 bytes with no implicit padding");

// ── Little-endian encoding/decoding helpers (no UB reinterpret_cast) ────────

namespace detail {

[[nodiscard]] constexpr uint16_t read_u16_le(std::span<const uint8_t> buf, std::size_t off) noexcept {
    return static_cast<uint16_t>(buf[off]) |
           static_cast<uint16_t>(static_cast<uint16_t>(buf[off + 1]) << 8);
}

[[nodiscard]] constexpr uint32_t read_u32_le(std::span<const uint8_t> buf, std::size_t off) noexcept {
    return static_cast<uint32_t>(buf[off]) |
           (static_cast<uint32_t>(buf[off + 1]) << 8) |
           (static_cast<uint32_t>(buf[off + 2]) << 16) |
           (static_cast<uint32_t>(buf[off + 3]) << 24);
}

[[nodiscard]] constexpr int32_t read_i32_le(std::span<const uint8_t> buf, std::size_t off) noexcept {
    return static_cast<int32_t>(read_u32_le(buf, off));
}

[[nodiscard]] constexpr uint64_t read_u64_le(std::span<const uint8_t> buf, std::size_t off) noexcept {
    return static_cast<uint64_t>(read_u32_le(buf, off)) |
           (static_cast<uint64_t>(read_u32_le(buf, off + 4)) << 32);
}

constexpr void write_u16_le(std::array<uint8_t, NNUE_HEADER_SIZE>& buf, std::size_t off, uint16_t v) noexcept {
    buf[off]     = static_cast<uint8_t>(v & 0xFFu);
    buf[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
}

constexpr void write_u32_le(std::array<uint8_t, NNUE_HEADER_SIZE>& buf, std::size_t off, uint32_t v) noexcept {
    buf[off]     = static_cast<uint8_t>(v & 0xFFu);
    buf[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    buf[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    buf[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

constexpr void write_i32_le(std::array<uint8_t, NNUE_HEADER_SIZE>& buf, std::size_t off, int32_t v) noexcept {
    write_u32_le(buf, off, static_cast<uint32_t>(v));
}

constexpr void write_u64_le(std::array<uint8_t, NNUE_HEADER_SIZE>& buf, std::size_t off, uint64_t v) noexcept {
    write_u32_le(buf, off, static_cast<uint32_t>(v & 0xFFFFFFFFull));
    write_u32_le(buf, off + 4, static_cast<uint32_t>(v >> 32));
}

[[nodiscard]] constexpr bool mul_u64(uint64_t a, uint64_t b, uint64_t& out) noexcept {
    if (a != 0 && b > std::numeric_limits<uint64_t>::max() / a) {
        return false;
    }
    out = a * b;
    return true;
}

[[nodiscard]] constexpr bool add_u64(uint64_t a, uint64_t b, uint64_t& out) noexcept {
    if (b > std::numeric_limits<uint64_t>::max() - a) {
        return false;
    }
    out = a + b;
    return true;
}

} // namespace detail

[[nodiscard]] constexpr std::array<uint8_t, NNUE_HEADER_SIZE> encode_header(const NNUEFileHeader& h) noexcept {
    std::array<uint8_t, NNUE_HEADER_SIZE> buf{};
    for (std::size_t i = 0; i < 4; ++i) {
        buf[i] = static_cast<uint8_t>(h.magic[i]);
    }
    detail::write_u32_le(buf, 0x04, h.format_version);
    detail::write_u32_le(buf, 0x08, h.feature_set_id);
    detail::write_u32_le(buf, 0x0C, h.input_size);
    detail::write_u32_le(buf, 0x10, h.hidden_size);
    detail::write_u32_le(buf, 0x14, h.output_size);
    detail::write_u16_le(buf, 0x18, h.perspectives);
    detail::write_u16_le(buf, 0x1A, h.activation_id);
    detail::write_u16_le(buf, 0x1C, h.weight_dtype);
    detail::write_u16_le(buf, 0x1E, h.reserved_flags);
    detail::write_i32_le(buf, 0x20, h.qa);
    detail::write_i32_le(buf, 0x24, h.qb);
    detail::write_i32_le(buf, 0x28, h.eval_scale);
    detail::write_u32_le(buf, 0x2C, h.header_reserved);
    detail::write_u64_le(buf, 0x30, h.payload_bytes);
    detail::write_u32_le(buf, 0x38, h.payload_crc32);
    detail::write_u32_le(buf, 0x3C, h.tail_reserved);
    return buf;
}

[[nodiscard]] constexpr std::optional<NNUEFileHeader> decode_header(std::span<const uint8_t> bytes) noexcept {
    if (bytes.size() < NNUE_HEADER_SIZE) {
        return std::nullopt;
    }
    NNUEFileHeader h{};
    for (std::size_t i = 0; i < 4; ++i) {
        h.magic[i] = static_cast<char>(bytes[i]);
    }
    h.format_version  = detail::read_u32_le(bytes, 0x04);
    h.feature_set_id  = detail::read_u32_le(bytes, 0x08);
    h.input_size      = detail::read_u32_le(bytes, 0x0C);
    h.hidden_size     = detail::read_u32_le(bytes, 0x10);
    h.output_size     = detail::read_u32_le(bytes, 0x14);
    h.perspectives    = detail::read_u16_le(bytes, 0x18);
    h.activation_id   = detail::read_u16_le(bytes, 0x1A);
    h.weight_dtype    = detail::read_u16_le(bytes, 0x1C);
    h.reserved_flags  = detail::read_u16_le(bytes, 0x1E);
    h.qa              = detail::read_i32_le(bytes, 0x20);
    h.qb              = detail::read_i32_le(bytes, 0x24);
    h.eval_scale      = detail::read_i32_le(bytes, 0x28);
    h.header_reserved = detail::read_u32_le(bytes, 0x2C);
    h.payload_bytes   = detail::read_u64_le(bytes, 0x30);
    h.payload_crc32   = detail::read_u32_le(bytes, 0x38);
    h.tail_reserved   = detail::read_u32_le(bytes, 0x3C);
    return h;
}

// ── IEEE 802.3 CRC-32 (polynomial 0xEDB88320, no external dependencies) ─────

[[nodiscard]] constexpr uint32_t crc32_ieee(std::span<const uint8_t> data) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint8_t byte : data) {
        crc ^= static_cast<uint32_t>(byte);
        for (int bit = 0; bit < 8; ++bit) {
            const uint32_t mask = static_cast<uint32_t>(-static_cast<int32_t>(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

// ── Payload size & header validation ────────────────────────────────────────

[[nodiscard]] constexpr std::optional<uint64_t> expected_payload_bytes(const NNUEFileHeader& h) noexcept {
    if (h.weight_dtype != static_cast<uint16_t>(NNUEWeightDType::Int16)) {
        return std::nullopt;
    }
    if (h.input_size == 0 || h.hidden_size == 0 || h.output_size == 0) {
        return std::nullopt;
    }
    if (h.perspectives != 1 && h.perspectives != 2) {
        return std::nullopt;
    }

    constexpr uint64_t i16_size = sizeof(int16_t);
    constexpr uint64_t i32_size = sizeof(int32_t);
    uint64_t ft_w = 0;
    uint64_t out_in = 0;
    uint64_t out_w = 0;
    uint64_t i16_elems = 0;
    uint64_t i16_bytes = 0;
    uint64_t out_bias_bytes = 0;
    uint64_t total_bytes = 0;

    if (!detail::mul_u64(h.input_size, h.hidden_size, ft_w)) return std::nullopt;
    if (!detail::mul_u64(h.perspectives, h.hidden_size, out_in)) return std::nullopt;
    if (!detail::mul_u64(out_in, h.output_size, out_w)) return std::nullopt;

    if (!detail::add_u64(ft_w, h.hidden_size, i16_elems)) return std::nullopt;
    if (!detail::add_u64(i16_elems, out_w, i16_elems)) return std::nullopt;
    if (!detail::mul_u64(i16_elems, i16_size, i16_bytes)) return std::nullopt;
    if (!detail::mul_u64(h.output_size, i32_size, out_bias_bytes)) return std::nullopt;
    if (!detail::add_u64(i16_bytes, out_bias_bytes, total_bytes)) return std::nullopt;

    return total_bytes;
}

[[nodiscard]] constexpr NNUEFormatError validate_header(
    const NNUEFileHeader& h,
    NNUEFeatureSetId expected_fs,
    uint32_t expected_input_size,
    uint64_t actual_file_size) noexcept
{
    if (actual_file_size < NNUE_HEADER_SIZE) {
        return NNUEFormatError::TruncatedHeader;
    }
    if (h.magic != NNUE_MAGIC) {
        return NNUEFormatError::BadMagic;
    }
    if (h.format_version != NNUE_FORMAT_VERSION) {
        return NNUEFormatError::UnsupportedVersion;
    }
    if (h.feature_set_id != static_cast<uint32_t>(expected_fs)) {
        return NNUEFormatError::FeatureSetMismatch;
    }
    if (h.input_size != expected_input_size || h.hidden_size == 0 || h.output_size != 1) {
        return NNUEFormatError::DimensionMismatch;
    }
    if (h.perspectives != 1 && h.perspectives != 2) {
        return NNUEFormatError::InvalidPerspective;
    }
    if (h.activation_id != static_cast<uint16_t>(NNUEActivationId::CReLU) &&
        h.activation_id != static_cast<uint16_t>(NNUEActivationId::SCReLU)) {
        return NNUEFormatError::UnsupportedActivation;
    }
    if (h.weight_dtype != static_cast<uint16_t>(NNUEWeightDType::Int16)) {
        return NNUEFormatError::UnsupportedDType;
    }
    if (h.qa <= 0 || h.qb <= 0 || h.eval_scale <= 0) {
        return NNUEFormatError::InvalidQuantization;
    }
    if (h.reserved_flags != 0 || h.header_reserved != 0 || h.tail_reserved != 0) {
        return NNUEFormatError::NonZeroReserved;
    }

    const auto expected_bytes = expected_payload_bytes(h);
    if (!expected_bytes.has_value()) {
        return NNUEFormatError::SizeOverflow;
    }
    const uint64_t actual_payload_size = actual_file_size - NNUE_HEADER_SIZE;
    if (h.payload_bytes != *expected_bytes || actual_payload_size != *expected_bytes) {
        return NNUEFormatError::PayloadSizeMismatch;
    }
    return NNUEFormatError::Ok;
}

[[nodiscard]] constexpr NNUEFormatError validate_payload_checksum(
    const NNUEFileHeader& h,
    std::span<const uint8_t> payload) noexcept
{
    if (payload.size() != h.payload_bytes) {
        return NNUEFormatError::PayloadSizeMismatch;
    }
    if (crc32_ieee(payload) != h.payload_crc32) {
        return NNUEFormatError::ChecksumMismatch;
    }
    return NNUEFormatError::Ok;
}

} // namespace chess::nnue
