// ============================================================================
// evaluator.hpp — Modular static evaluation interface
// ============================================================================
//
// INPUTS:   Position from board/position.hpp.
// OUTPUTS:  Static score from the side-to-move's perspective (centipawn scale).
// RESPONSIBILITY: Define a clean C++20 Evaluator interface so the classical
//           tapered heuristic and future NNUE evaluators (PieceSquare768 now,
//           HalfKP later) share one contract with zero search rewrite.
// DOES NOT: Search, generate moves, load weight files, or manage UCI I/O.
//
// Incremental accumulator hooks (refresh/push/pop) will be introduced in
// the NNUE integration milestone once the quantized loader is wired in.
//
// ============================================================================
#pragma once

#include "board/position.hpp"
#include "eval/heuristic.hpp"

#include <atomic>
#include <string_view>

namespace chess {

// ── Evaluator mode selector ─────────────────────────────────────────────────

enum class EvalMode : uint8_t {
    Classical = 0,
    NNUE      = 1
};

[[nodiscard]] constexpr std::string_view to_string(EvalMode mode) noexcept {
    switch (mode) {
        case EvalMode::Classical: return "classical";
        case EvalMode::NNUE:      return "nnue";
    }
    return "unknown";
}

// ── Abstract Evaluator interface ────────────────────────────────────────────

class Evaluator {
public:
    virtual ~Evaluator() = default;

    /// Compute static evaluation from the side-to-move's perspective (cp).
    [[nodiscard]] virtual Score evaluate(const Position& pos) const = 0;

    /// Human-readable evaluator identifier (e.g. "classical", "nnue-768x128").
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;

    /// Coarse evaluator family for runtime selection and diagnostics.
    [[nodiscard]] virtual EvalMode mode() const noexcept = 0;

    /// Whether this evaluator maintains an incremental accumulator state.
    [[nodiscard]] virtual bool is_incremental() const noexcept { return false; }
};

// ── Classical tapered heuristic wrapper ─────────────────────────────────────

class ClassicalEvaluator final : public Evaluator {
public:
    [[nodiscard]] Score evaluate(const Position& pos) const override {
        return heuristic_evaluate(pos);
    }

    [[nodiscard]] std::string_view name() const noexcept override {
        return "classical";
    }

    [[nodiscard]] EvalMode mode() const noexcept override {
        return EvalMode::Classical;
    }
};

// ── Process-wide active evaluator dispatch ──────────────────────────────────
// Defaults to ClassicalEvaluator. Passing nullptr to set_active_evaluator()
// safely restores ClassicalEvaluator so failed NNUE loads never leave a
// dangling or null evaluator.

[[nodiscard]] inline const Evaluator& default_classical_evaluator() noexcept {
    static const ClassicalEvaluator instance{};
    return instance;
}

namespace detail {
inline std::atomic<const Evaluator*> g_active_evaluator{nullptr};
} // namespace detail

[[nodiscard]] inline const Evaluator& active_evaluator() noexcept {
    const Evaluator* eval = detail::g_active_evaluator.load(std::memory_order_acquire);
    return eval ? *eval : default_classical_evaluator();
}

inline void set_active_evaluator(const Evaluator* eval) noexcept {
    detail::g_active_evaluator.store(eval, std::memory_order_release);
}

} // namespace chess
