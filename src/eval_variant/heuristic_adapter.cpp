// ============================================================================
// heuristic_adapter.cpp — Adapter connecting variant heuristic to chess engine
// ============================================================================

#include "eval_variant/heuristic.hpp"
#include "eval/heuristic.hpp"

namespace chess {

Score heuristic_evaluate(const Position& pos) {
    Score w_score = variant::evaluate(pos);
    return (pos.side_to_move() == WHITE) ? w_score : -w_score;
}

} // namespace chess
