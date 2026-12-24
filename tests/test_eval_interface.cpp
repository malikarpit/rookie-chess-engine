// ============================================================================
// test_eval_interface.cpp — Unit tests for Evaluator, 768 features & header
// ============================================================================

#include <gtest/gtest.h>

#include "eval/evaluator.hpp"
#include "eval/nnue_features.hpp"
#include "eval/nnue_format.hpp"
#include "search/search.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <set>
#include <string_view>
#include <vector>

using namespace chess;
using namespace chess::nnue;

// ─────────────────────────────────────────────────────────────────────────────
// Evaluator interface & ClassicalEvaluator parity
// ─────────────────────────────────────────────────────────────────────────────

TEST(EvaluatorInterfaceTest, ClassicalMatchesHeuristicExact) {
    const std::array<std::string_view, 4> fens = {
        START_FEN,
        "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3",
        "4k3/8/8/8/4P3/8/8/4K3 w - - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
    };

    ClassicalEvaluator classical;
    EXPECT_EQ(classical.mode(), EvalMode::Classical);
    EXPECT_EQ(classical.name(), "classical");
    EXPECT_FALSE(classical.is_incremental());

    for (std::string_view fen : fens) {
        Position pos;
        ASSERT_TRUE(pos.set_fen(fen));
        const Score expected = heuristic_evaluate(pos);
        EXPECT_EQ(classical.evaluate(pos), expected);
        EXPECT_EQ(active_evaluator().evaluate(pos), expected);
        EXPECT_EQ(evaluate(pos), expected);
    }
}

TEST(EvaluatorInterfaceTest, NullFallsBackToClassical) {
    struct StubEvaluator final : public Evaluator {
        Score evaluate(const Position&) const override { return 1234; }
        std::string_view name() const noexcept override { return "stub"; }
        EvalMode mode() const noexcept override { return EvalMode::NNUE; }
    };

    StubEvaluator stub;
    set_active_evaluator(&stub);
    Position pos;
    pos.set_startpos();
    EXPECT_EQ(active_evaluator().mode(), EvalMode::NNUE);
    EXPECT_EQ(evaluate(pos), 1234);

    // Restoring nullptr must safely fall back to ClassicalEvaluator.
    set_active_evaluator(nullptr);
    EXPECT_EQ(active_evaluator().mode(), EvalMode::Classical);
    EXPECT_EQ(evaluate(pos), heuristic_evaluate(pos));
}

// ─────────────────────────────────────────────────────────────────────────────
// PieceSquare768 feature set
// ─────────────────────────────────────────────────────────────────────────────

TEST(NNUEFeaturesTest, ExactIndexFormulaAndBounds) {
    // White pawn on a1 from White POV -> 0*384 + 0*64 + 0 = 0
    EXPECT_EQ(PieceSquare768::feature_index(WHITE, SQ_E1, W_PAWN, SQ_A1), 0u);
    // White king on h8 from White POV -> 0*384 + 5*64 + 63 = 383
    EXPECT_EQ(PieceSquare768::feature_index(WHITE, SQ_E1, W_KING, SQ_H8), 383u);
    // Black pawn on a1 from White POV -> 1*384 + 0*64 + 0 = 384
    EXPECT_EQ(PieceSquare768::feature_index(WHITE, SQ_E1, B_PAWN, SQ_A1), 384u);
    // Black king on h8 from White POV -> 1*384 + 5*64 + 63 = 767
    EXPECT_EQ(PieceSquare768::feature_index(WHITE, SQ_E1, B_KING, SQ_H8), 767u);

    // Verify bijection across all 12 pieces × 64 squares for both perspectives.
    for (Color persp : {WHITE, BLACK}) {
        std::set<uint32_t> seen;
        for (int p = W_PAWN; p <= B_KING; ++p) {
            const Piece pc = static_cast<Piece>(p);
            for (int sq = 0; sq < 64; ++sq) {
                const uint32_t idx = PieceSquare768::feature_index(
                    persp, SQ_E1, pc, static_cast<Square>(sq));
                EXPECT_LT(idx, PieceSquare768::NUM_FEATURES);
                EXPECT_TRUE(seen.insert(idx).second);
            }
        }
        EXPECT_EQ(seen.size(), PieceSquare768::NUM_FEATURES);
    }

    EXPECT_FALSE(PieceSquare768::needs_full_refresh(WHITE, SQ_E1, SQ_G1));
    EXPECT_FALSE(PieceSquare768::needs_full_refresh(BLACK, SQ_E8, SQ_C8));
}

TEST(NNUEFeaturesTest, PerspectiveMirrorSymmetry) {
    Position pos_w, pos_b;
    ASSERT_TRUE(pos_w.set_fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 1"));
    ASSERT_TRUE(pos_b.set_fen("rnbqkbnr/pppp1ppp/8/4p3/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1"));

    std::array<uint32_t, PieceSquare768::MAX_ACTIVE_FEATURES> feat_w{};
    std::array<uint32_t, PieceSquare768::MAX_ACTIVE_FEATURES> feat_b{};
    const std::size_t nw = PieceSquare768::extract_active(pos_w, WHITE, feat_w);
    const std::size_t nb = PieceSquare768::extract_active(pos_b, BLACK, feat_b);

    ASSERT_EQ(nw, 32u);
    ASSERT_EQ(nb, 32u);
    std::sort(feat_w.begin(), feat_w.begin() + nw);
    std::sort(feat_b.begin(), feat_b.begin() + nb);
    EXPECT_EQ(feat_w, feat_b);
}

// ─────────────────────────────────────────────────────────────────────────────
// Versioned binary weight-file header
// ─────────────────────────────────────────────────────────────────────────────

TEST(NNUEFormatTest, CRC32StandardVector) {
    constexpr std::string_view sample = "123456789";
    const std::span<const uint8_t> bytes(
        reinterpret_cast<const uint8_t*>(sample.data()), sample.size());
    EXPECT_EQ(crc32_ieee(bytes), 0xCBF43926u);
}

TEST(NNUEFormatTest, HeaderRoundTripAndExpectedPayloadBytes) {
    NNUEFileHeader h{};
    // (768*128 + 128 + 2*128*1) * sizeof(int16_t) + 1 * sizeof(int32_t)
    // = 98688 * 2 + 4 = 197380 bytes
    const auto expected = expected_payload_bytes(h);
    ASSERT_TRUE(expected.has_value());
    EXPECT_EQ(*expected, 197380u);

    h.payload_bytes = *expected;
    h.payload_crc32 = 0xDEADBEEFu;

    const auto raw = encode_header(h);
    const auto decoded = decode_header(raw);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->magic, NNUE_MAGIC);
    EXPECT_EQ(decoded->format_version, NNUE_FORMAT_VERSION);
    EXPECT_EQ(decoded->feature_set_id, static_cast<uint32_t>(NNUEFeatureSetId::PieceSquare768));
    EXPECT_EQ(decoded->input_size, 768u);
    EXPECT_EQ(decoded->hidden_size, 128u);
    EXPECT_EQ(decoded->output_size, 1u);
    EXPECT_EQ(decoded->perspectives, 2u);
    EXPECT_EQ(decoded->activation_id, static_cast<uint16_t>(NNUEActivationId::SCReLU));
    EXPECT_EQ(decoded->weight_dtype, static_cast<uint16_t>(NNUEWeightDType::Int16));
    EXPECT_EQ(decoded->qa, 255);
    EXPECT_EQ(decoded->qb, 64);
    EXPECT_EQ(decoded->eval_scale, 400);
    EXPECT_EQ(decoded->payload_bytes, 197380u);
    EXPECT_EQ(decoded->payload_crc32, 0xDEADBEEFu);

    EXPECT_EQ(validate_header(*decoded, NNUEFeatureSetId::PieceSquare768, 768u,
                              NNUE_HEADER_SIZE + *expected),
              NNUEFormatError::Ok);

    // Truncated header decode must fail cleanly.
    EXPECT_FALSE(decode_header(std::span<const uint8_t>(raw).first(NNUE_HEADER_SIZE - 1)).has_value());
}

TEST(NNUEFormatTest, RejectsInvalidHeadersAndCorruptPayloads) {
    NNUEFileHeader base{};
    const uint64_t payload_sz = *expected_payload_bytes(base);
    base.payload_bytes = payload_sz;
    const uint64_t file_sz = NNUE_HEADER_SIZE + payload_sz;

    auto check = [&](NNUEFileHeader h, uint64_t fsz = 0) {
        return validate_header(h, NNUEFeatureSetId::PieceSquare768, 768u, fsz ? fsz : file_sz);
    };

    EXPECT_EQ(check(base, NNUE_HEADER_SIZE - 1), NNUEFormatError::TruncatedHeader);

    { auto h = base; h.magic = {'X', 'N', 'N', 'U'}; EXPECT_EQ(check(h), NNUEFormatError::BadMagic); }
    { auto h = base; h.format_version = 99; EXPECT_EQ(check(h), NNUEFormatError::UnsupportedVersion); }
    {
        auto h = base;
        h.feature_set_id = static_cast<uint32_t>(NNUEFeatureSetId::HalfKP40960);
        EXPECT_EQ(check(h), NNUEFormatError::FeatureSetMismatch);
    }
    { auto h = base; h.input_size = 769; EXPECT_EQ(check(h), NNUEFormatError::DimensionMismatch); }
    { auto h = base; h.hidden_size = 0; EXPECT_EQ(check(h), NNUEFormatError::DimensionMismatch); }
    { auto h = base; h.output_size = 0; EXPECT_EQ(check(h), NNUEFormatError::DimensionMismatch); }
    { auto h = base; h.output_size = 7; EXPECT_EQ(check(h), NNUEFormatError::DimensionMismatch); }
    { auto h = base; h.perspectives = 3; EXPECT_EQ(check(h), NNUEFormatError::InvalidPerspective); }
    { auto h = base; h.activation_id = 42; EXPECT_EQ(check(h), NNUEFormatError::UnsupportedActivation); }
    { auto h = base; h.weight_dtype = 9; EXPECT_EQ(check(h), NNUEFormatError::UnsupportedDType); }
    { auto h = base; h.qa = 0; EXPECT_EQ(check(h), NNUEFormatError::InvalidQuantization); }
    { auto h = base; h.reserved_flags = 1; EXPECT_EQ(check(h), NNUEFormatError::NonZeroReserved); }
    { auto h = base; h.header_reserved = 1; EXPECT_EQ(check(h), NNUEFormatError::NonZeroReserved); }
    { auto h = base; h.tail_reserved = 1; EXPECT_EQ(check(h), NNUEFormatError::NonZeroReserved); }
    { EXPECT_EQ(check(base, file_sz - 2), NNUEFormatError::PayloadSizeMismatch); }

    // Overflow guard in expected_payload_bytes and validate_header
    {
        constexpr uint32_t max_u32 = std::numeric_limits<uint32_t>::max();
        NNUEFileHeader ovf{};
        ovf.input_size = max_u32;
        ovf.hidden_size = max_u32;
        EXPECT_FALSE(expected_payload_bytes(ovf).has_value());
        EXPECT_EQ(validate_header(ovf, NNUEFeatureSetId::PieceSquare768, max_u32, file_sz),
                  NNUEFormatError::SizeOverflow);
    }

    std::vector<uint8_t> payload(4, 0x11);
    NNUEFileHeader small{};
    small.payload_bytes = payload.size();
    small.payload_crc32 = crc32_ieee(payload);
    EXPECT_EQ(validate_payload_checksum(small, payload), NNUEFormatError::Ok);
    EXPECT_EQ(validate_payload_checksum(small, std::span<const uint8_t>(payload).first(3)),
              NNUEFormatError::PayloadSizeMismatch);
    payload[0] ^= 0xFF;
    EXPECT_EQ(validate_payload_checksum(small, payload), NNUEFormatError::ChecksumMismatch);
}
