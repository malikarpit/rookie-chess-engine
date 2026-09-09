// ============================================================================
// heuristic.cpp — Custom static evaluation function (implementation)
// ============================================================================
//
// Layout mirrors HEURISTIC_DESIGN_GUIDE.md §7's staged build:
//   Material + PST  ->  Mobility, King Safety, Pawn Structure
//   ->  Center Control, Development, Piece Activity, Passed Pawns
//   ->  Phase tapering ties them together.
//
// Each feature function is self-contained and independently testable —
// swap in a fixed FEN and check one function's return value in isolation
// (see the "Suggested unit tests" note near the bottom of this file).
//
// ============================================================================
#include "eval_variant/heuristic.hpp"
#include "board/bitboard.hpp"

#include <array>

namespace chess::variant {

namespace {

// ── Piece-square tables ──────────────────────────────────────────────────
//
// Starting point only (see guide §3.2, §8) — these are the well-known
// "simplified evaluation function" baseline values used across many
// open-source engines as a first-pass PST, not a tuned result. Written in
// VISUAL board order (row 0 = rank 8, row 7 = rank 1 — the orientation
// every published PST uses) and converted once, at compile time, into this
// engine's LERF layout (a1 = 0 .. h8 = 63) by pst_from_visual() below, so
// the tables below can be read/edited in the familiar orientation.
//
// Knight/Bishop/Rook/Queen intentionally share one table for both game
// phases in this v1 — only Pawn and King get distinct midgame/endgame
// tables, since that's where phase actually changes the right answer the
// most (pawns should race forward, kings should leave the corner). Split
// the others once the experiment log shows it's worth the extra tuning
// surface (guide §7, Stage D).

using VisualTable = std::array<int, 64>;

constexpr std::array<int, 64> pst_from_visual(const VisualTable& visual) {
    std::array<int, 64> out{};
    for (int visual_rank = 0; visual_rank < 8; ++visual_rank) {   // 0 = rank8 .. 7 = rank1
        int rank = 7 - visual_rank;                               // -> 0 = rank1 .. 7 = rank8
        for (int file = 0; file < 8; ++file)
            out[rank * 8 + file] = visual[visual_rank * 8 + file];
    }
    return out;
}

constexpr VisualTable PAWN_MG_VISUAL = {
      0,   0,   0,   0,   0,   0,   0,   0,
     50,  50,  50,  50,  50,  50,  50,  50,
     10,  10,  20,  30,  30,  20,  10,  10,
      5,   5,  10,  25,  25,  10,   5,   5,
      0,   0,   0,  20,  20,   0,   0,   0,
      5,  -5, -10,   0,   0, -10,  -5,   5,
      5,  10,  10, -20, -20,  10,  10,   5,
      0,   0,   0,   0,   0,   0,   0,   0,
};

constexpr VisualTable PAWN_EG_VISUAL = {
      0,   0,   0,   0,   0,   0,   0,   0,
     80,  80,  80,  80,  80,  80,  80,  80,
     50,  50,  50,  50,  50,  50,  50,  50,
     30,  30,  30,  30,  30,  30,  30,  30,
     20,  20,  20,  20,  20,  20,  20,  20,
     10,  10,  10,  10,  10,  10,  10,  10,
     10,  10,  10,  10,  10,  10,  10,  10,
      0,   0,   0,   0,   0,   0,   0,   0,
};

constexpr VisualTable KNIGHT_VISUAL = {
    -50, -40, -30, -30, -30, -30, -40, -50,
    -40, -20,   0,   0,   0,   0, -20, -40,
    -30,   0,  10,  15,  15,  10,   0, -30,
    -30,   5,  15,  20,  20,  15,   5, -30,
    -30,   0,  15,  20,  20,  15,   0, -30,
    -30,   5,  10,  15,  15,  10,   5, -30,
    -40, -20,   0,   5,   5,   0, -20, -40,
    -50, -40, -30, -30, -30, -30, -40, -50,
};

constexpr VisualTable BISHOP_VISUAL = {
    -20, -10, -10, -10, -10, -10, -10, -20,
    -10,   0,   0,   0,   0,   0,   0, -10,
    -10,   0,   5,  10,  10,   5,   0, -10,
    -10,   5,   5,  10,  10,   5,   5, -10,
    -10,   0,  10,  10,  10,  10,   0, -10,
    -10,  10,  10,  10,  10,  10,  10, -10,
    -10,   5,   0,   0,   0,   0,   5, -10,
    -20, -10, -10, -10, -10, -10, -10, -20,
};

constexpr VisualTable ROOK_VISUAL = {
      0,   0,   0,   0,   0,   0,   0,   0,
      5,  10,  10,  10,  10,  10,  10,   5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
     -5,   0,   0,   0,   0,   0,   0,  -5,
      0,   0,   0,   5,   5,   0,   0,   0,
};

constexpr VisualTable QUEEN_VISUAL = {
    -20, -10, -10,  -5,  -5, -10, -10, -20,
    -10,   0,   0,   0,   0,   0,   0, -10,
    -10,   0,   5,   5,   5,   5,   0, -10,
     -5,   0,   5,   5,   5,   5,   0,  -5,
      0,   0,   5,   5,   5,   5,   0,  -5,
    -10,   5,   5,   5,   5,   5,   0, -10,
    -10,   0,   5,   0,   0,   0,   0, -10,
    -20, -10, -10,  -5,  -5, -10, -10, -20,
};

constexpr VisualTable KING_MG_VISUAL = {
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -20, -30, -30, -40, -40, -30, -30, -20,
    -10, -20, -20, -20, -20, -20, -20, -10,
     20,  20,   0,   0,   0,   0,  20,  20,
     20,  30,  10,   0,   0,  10,  30,  20,
};

constexpr VisualTable KING_EG_VISUAL = {
    -50, -40, -30, -20, -20, -30, -40, -50,
    -30, -20, -10,   0,   0, -10, -20, -30,
    -30, -10,  20,  30,  30,  20, -10, -30,
    -30, -10,  30,  40,  40,  30, -10, -30,
    -30, -10,  30,  40,  40,  30, -10, -30,
    -30, -10,  20,  30,  30,  20, -10, -30,
    -30, -30,   0,   0,   0,   0, -30, -30,
    -50, -30, -30, -30, -30, -30, -30, -50,
};

const std::array<int, 64> PAWN_PST_MG   = pst_from_visual(PAWN_MG_VISUAL);
const std::array<int, 64> PAWN_PST_EG   = pst_from_visual(PAWN_EG_VISUAL);
const std::array<int, 64> KNIGHT_PST    = pst_from_visual(KNIGHT_VISUAL);
const std::array<int, 64> BISHOP_PST    = pst_from_visual(BISHOP_VISUAL);
const std::array<int, 64> ROOK_PST      = pst_from_visual(ROOK_VISUAL);
const std::array<int, 64> QUEEN_PST     = pst_from_visual(QUEEN_VISUAL);
const std::array<int, 64> KING_PST_MG   = pst_from_visual(KING_MG_VISUAL);
const std::array<int, 64> KING_PST_EG   = pst_from_visual(KING_EG_VISUAL);

[[nodiscard]] int pst_value(bool midgame, PieceType pt, Square sq) {
    int i = static_cast<int>(sq);
    switch (pt) {
        case PAWN:   return midgame ? PAWN_PST_MG[i] : PAWN_PST_EG[i];
        case KNIGHT: return KNIGHT_PST[i];
        case BISHOP: return BISHOP_PST[i];
        case ROOK:   return ROOK_PST[i];
        case QUEEN:  return QUEEN_PST[i];
        case KING:   return midgame ? KING_PST_MG[i] : KING_PST_EG[i];
        default:     return 0;
    }
}

[[nodiscard]] double clamp01(double v) noexcept {
    return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

// ── Shared per-side attack info ──────────────────────────────────────────
//
// Sliding-piece attacks (bishop/rook/queen) are the expensive part of this
// evaluator. This struct computes each piece's attack bitboard exactly
// once per side per evaluate() call and shares the result across Mobility,
// King Safety, and Center Control instead of recomputing it three times.
// King-zone attacker/tropism tallies are folded in here too, since we're
// already iterating over every piece anyway.

struct SideAttackInfo {
    Bitboard pawn_atk   = BB_EMPTY;
    Bitboard combined_atk = BB_EMPTY;

    int mobility_knight = 0;
    int mobility_bishop = 0;
    int mobility_rook   = 0;
    int mobility_queen  = 0;

    // Tallied against the OPPOSING king's zone while already iterating.
    int king_attacker_penalty = 0;
    int king_tropism_penalty  = 0;
};

[[nodiscard]] SideAttackInfo compute_attack_info(const Position& pos, Color c,
                                                  Bitboard occ, Square enemy_king_sq,
                                                  const HeuristicWeights& w) {
    SideAttackInfo info;
    Bitboard own = pos.pieces(c);
    Bitboard king_zone = attacks::king_attacks(enemy_king_sq) | square_bb(enemy_king_sq);
    Bitboard combined = BB_EMPTY;

    auto tally_vs_king = [&](PieceType pt, Square sq, Bitboard att) {
        if (att & king_zone)
            info.king_attacker_penalty += w.king_attacker_weight[static_cast<int>(pt)];
        int closeness = 7 - chebyshev_distance(sq, enemy_king_sq);
        if (closeness > 0)
            info.king_tropism_penalty += closeness * w.king_tropism_weight;
    };

    info.pawn_atk = pawn_attacks_bb(c, pos.pieces(c, PAWN));
    combined |= info.pawn_atk;
    if (info.pawn_atk & king_zone)
        info.king_attacker_penalty += w.king_attacker_weight[PAWN];

    Bitboard knights = pos.pieces(c, KNIGHT);
    while (knights) {
        Square sq = pop_lsb(knights);
        Bitboard att = attacks::knight_attacks(sq);
        combined |= att;
        info.mobility_knight += popcount(att & ~own);
        tally_vs_king(KNIGHT, sq, att);
    }
    Bitboard bishops = pos.pieces(c, BISHOP);
    while (bishops) {
        Square sq = pop_lsb(bishops);
        Bitboard att = bishop_attacks(sq, occ);
        combined |= att;
        info.mobility_bishop += popcount(att & ~own);
        tally_vs_king(BISHOP, sq, att);
    }
    Bitboard rooks = pos.pieces(c, ROOK);
    while (rooks) {
        Square sq = pop_lsb(rooks);
        Bitboard att = rook_attacks(sq, occ);
        combined |= att;
        info.mobility_rook += popcount(att & ~own);
        tally_vs_king(ROOK, sq, att);
    }
    Bitboard queens = pos.pieces(c, QUEEN);
    while (queens) {
        Square sq = pop_lsb(queens);
        Bitboard att = queen_attacks(sq, occ);
        combined |= att;
        info.mobility_queen += popcount(att & ~own);
        tally_vs_king(QUEEN, sq, att);
    }

    info.combined_atk = combined;
    return info;
}

// ── Material ──────────────────────────────────────────────────────────────

[[nodiscard]] Score material_score(const Position& pos) {
    Score score = 0;
    for (PieceType pt : {PAWN, KNIGHT, BISHOP, ROOK, QUEEN}) {
        int diff = pos.piece_count(WHITE, pt) - pos.piece_count(BLACK, pt);
        score += diff * piece_value(pt);
    }
    return score;
}

// ── Piece-square tables (tapered) ────────────────────────────────────────

[[nodiscard]] Score pst_score(const Position& pos, double phase) {
    double mg = 0.0, eg = 0.0;
    for (PieceType pt : {PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING}) {
        Bitboard wbb = pos.pieces(WHITE, pt);
        while (wbb) {
            Square sq = pop_lsb(wbb);
            mg += pst_value(true,  pt, sq);
            eg += pst_value(false, pt, sq);
        }
        Bitboard bbb = pos.pieces(BLACK, pt);
        while (bbb) {
            Square sq  = pop_lsb(bbb);
            Square fsq = flip_square(sq);   // mirror White's table for Black
            mg -= pst_value(true,  pt, fsq);
            eg -= pst_value(false, pt, fsq);
        }
    }
    return static_cast<Score>((1.0 - phase) * mg + phase * eg);
}

// ── Mobility ──────────────────────────────────────────────────────────────

[[nodiscard]] Score mobility_score(const SideAttackInfo& white_atk,
                                    const SideAttackInfo& black_atk,
                                    const HeuristicWeights& w) {
    auto value = [&](const SideAttackInfo& info) {
        return info.mobility_knight * w.mobility_knight
             + info.mobility_bishop * w.mobility_bishop
             + info.mobility_rook   * w.mobility_rook
             + info.mobility_queen  * w.mobility_queen;
    };
    return value(white_atk) - value(black_atk);
}

// ── King safety ───────────────────────────────────────────────────────────

[[nodiscard]] Score king_shield_and_files(const Position& pos, Color c,
                                           const HeuristicWeights& w) {
    Square ksq = pos.king_square(c);
    int file = file_of(ksq);
    Score local = 0;

    int shield_missing = 0;
    int shield_rank = rank_of(ksq) + (c == WHITE ? 1 : -1);
    if (shield_rank >= 0 && shield_rank < 8) {
        for (int f = file - 1; f <= file + 1; ++f) {
            if (f < 0 || f > 7) continue;
            if (!(pos.pieces(c, PAWN) & square_bb(make_square(f, shield_rank))))
                ++shield_missing;
        }
    }
    local -= shield_missing * w.king_shield_missing_penalty;

    Bitboard file_pawns     = (pos.pieces(WHITE, PAWN) | pos.pieces(BLACK, PAWN)) & file_bb(ksq);
    Bitboard own_file_pawns = pos.pieces(c, PAWN) & file_bb(ksq);
    if (!file_pawns)
        local -= w.king_open_file_penalty;
    else if (!own_file_pawns)
        local -= w.king_semi_open_file_penalty;

    return local; // always <= 0: a safety cost charged to `c`
}

[[nodiscard]] Score king_safety_score(const Position& pos,
                                       const SideAttackInfo& white_atk,
                                       const SideAttackInfo& black_atk,
                                       const HeuristicWeights& w) {
    Score white_cost = king_shield_and_files(pos, WHITE, w)
                      - black_atk.king_attacker_penalty
                      - black_atk.king_tropism_penalty;
    Score black_cost = king_shield_and_files(pos, BLACK, w)
                      - white_atk.king_attacker_penalty
                      - white_atk.king_tropism_penalty;
    return white_cost - black_cost;
}

// ── Pawn structure (doubled / isolated / backward / connected) ──────────
//
// Passed pawns are deliberately excluded here — they're their own feature
// below, so a passed pawn isn't also double-rewarded as "connected" only.

[[nodiscard]] Score pawn_structure_score(const Position& pos, const HeuristicWeights& w) {
    Score score = 0;
    for (Color c : {WHITE, BLACK}) {
        Color enemy = ~c;
        Bitboard own_pawns   = pos.pieces(c, PAWN);
        Bitboard enemy_pawns = pos.pieces(enemy, PAWN);
        Bitboard enemy_pawn_attacks = pawn_attacks_bb(enemy, enemy_pawns);
        Bitboard supported_pawns    = own_pawns & pawn_attacks_bb(c, own_pawns);

        Score local = 0;

        for (int f = 0; f < 8; ++f) {
            int count = popcount(own_pawns & FILE_BB[f]);
            if (count > 1)
                local -= (count - 1) * w.doubled_pawn_penalty;
            if (count > 0 && !(own_pawns & adjacent_files(f)))
                local -= w.isolated_pawn_penalty;
        }

        local += popcount(supported_pawns) * w.connected_pawn_bonus;

        // Backward: no own pawn on an adjacent file that is level with or
        // behind it (so it could never be supported by an advance), AND its
        // stop square is already covered by an enemy pawn.
        Bitboard unsupported = own_pawns & ~supported_pawns;
        Bitboard pawns = unsupported;
        while (pawns) {
            Square sq = pop_lsb(pawns);
            int rank = rank_of(sq), file = file_of(sq);

            bool has_backer = false;
            for (int df = -1; df <= 1; df += 2) {
                int nf = file + df;
                if (nf < 0 || nf > 7) continue;
                Bitboard adj = own_pawns & FILE_BB[nf];
                while (adj) {
                    Square psq = pop_lsb(adj);
                    if (c == WHITE ? rank_of(psq) <= rank : rank_of(psq) >= rank)
                        has_backer = true;
                }
            }
            if (has_backer) continue;

            Square stop_sq = sq + (c == WHITE ? NORTH : SOUTH);
            if (is_valid_square(static_cast<int>(stop_sq)) &&
                (enemy_pawn_attacks & square_bb(stop_sq)))
                local -= w.backward_pawn_penalty;
        }

        score += (c == WHITE ? local : -local);
    }
    return score;
}

// ── Center control ────────────────────────────────────────────────────────

[[nodiscard]] Score center_control_score(const Position& pos,
                                          const SideAttackInfo& white_atk,
                                          const SideAttackInfo& black_atk,
                                          const HeuristicWeights& w) {
    auto value = [&](const SideAttackInfo& info, Color c) {
        Bitboard covered = info.combined_atk | pos.pieces(c);
        int core     = popcount(covered & CENTER_CORE);
        int extended = popcount(covered & CENTER_EXTENDED & ~CENTER_CORE);
        return core * w.center_core_weight + extended * w.center_extended_weight;
    };
    return value(white_atk, WHITE) - value(black_atk, BLACK);
}

// ── Development ───────────────────────────────────────────────────────────
//
// NOTE: Position doesn't store an explicit "has castled" flag, only
// castling_rights() (which tells you rights were lost, not why). This
// approximates "castled" as "king off its home square and sitting on the
// g- or c-file". If you see this misfire on hand-built test FENs where a
// king was manually placed near g1/c1 without actually castling, the clean
// long-term fix is adding a `bool has_castled[2]` to Position's game state,
// set inside make_move() when handling MF_KING_CASTLE/MF_QUEEN_CASTLE.

[[nodiscard]] Score development_score(const Position& pos, double phase,
                                       const HeuristicWeights& w) {
    double opening_weight = 1.0 - phase;
    if (opening_weight <= 0.0)
        return 0;

    static constexpr int minor_home_files[4] = {1, 2, 5, 6}; // b, c, f, g
    Score score = 0;

    for (Color c : {WHITE, BLACK}) {
        int home_rank = (c == WHITE ? 0 : 7);
        Score local = 0;

        for (int f : minor_home_files) {
            Piece pc = pos.piece_on(make_square(f, home_rank));
            bool still_home = (pc != NO_PIECE) && piece_color(pc) == c &&
                               (piece_type(pc) == KNIGHT || piece_type(pc) == BISHOP);
            if (!still_home)
                local += w.dev_minor_developed_bonus;
        }

        Square king_home = make_square(4, home_rank);
        Square ksq = pos.king_square(c);
        bool has_castling_rights = (c == WHITE) ? (pos.castling_rights() & WHITE_BOTH)
                                                 : (pos.castling_rights() & BLACK_BOTH);
        if (ksq != king_home) {
            if (file_of(ksq) == 6 || file_of(ksq) == 2)  // landed on g- or c-file
                local += w.dev_king_castled_bonus;
        } else if (!has_castling_rights) {
            local -= w.dev_uncastled_penalty;
        }

        Square queen_home = make_square(3, home_rank);
        Bitboard queens = pos.pieces(c, QUEEN);
        if (queens && !(queens & square_bb(queen_home))) {
            int undeveloped = 0;
            for (int f : minor_home_files) {
                Piece pc = pos.piece_on(make_square(f, home_rank));
                if (pc != NO_PIECE && piece_color(pc) == c)
                    ++undeveloped;
            }
            if (undeveloped >= 2)
                local -= w.dev_early_queen_penalty;
        }

        score += (c == WHITE ? local : -local);
    }
    return static_cast<Score>(score * opening_weight);
}

// ── Piece activity (open-file rooks, 7th rank, bishop pair, outposts) ────

[[nodiscard]] Score piece_activity_score(const Position& pos, const HeuristicWeights& w) {
    Score score = 0;
    Bitboard all_pawns = pos.pieces(WHITE, PAWN) | pos.pieces(BLACK, PAWN);

    for (Color c : {WHITE, BLACK}) {
        Color enemy = ~c;
        Score local = 0;

        Bitboard rooks = pos.pieces(c, ROOK);
        while (rooks) {
            Square sq = pop_lsb(rooks);
            Bitboard file_pawns     = all_pawns & file_bb(sq);
            Bitboard own_file_pawns = pos.pieces(c, PAWN) & file_bb(sq);
            if (!file_pawns)
                local += w.rook_open_file_bonus;
            else if (!own_file_pawns)
                local += w.rook_semi_open_file_bonus;

            if (relative_rank(c, sq) == 6)
                local += w.rook_seventh_rank_bonus;
        }

        if (pos.piece_count(c, BISHOP) >= 2)
            local += w.bishop_pair_bonus;

        Bitboard own_pawn_attacks = pawn_attacks_bb(c, pos.pieces(c, PAWN));
        Bitboard knights = pos.pieces(c, KNIGHT);
        while (knights) {
            Square sq = pop_lsb(knights);
            if (!(own_pawn_attacks & square_bb(sq)))
                continue; // not pawn-defended -> not an outpost

            bool challengeable = false;
            int file = file_of(sq), rank = rank_of(sq);
            for (int df = -1; df <= 1; df += 2) {
                int nf = file + df;
                if (nf < 0 || nf > 7) continue;
                Bitboard enemy_file_pawns = pos.pieces(enemy, PAWN) & FILE_BB[nf];
                while (enemy_file_pawns) {
                    Square psq = pop_lsb(enemy_file_pawns);
                    if (enemy == WHITE ? rank_of(psq) <= rank : rank_of(psq) >= rank)
                        challengeable = true;
                }
            }
            if (!challengeable)
                local += w.knight_outpost_bonus;
        }

        score += (c == WHITE ? local : -local);
    }
    return score;
}

// ── Passed pawns ──────────────────────────────────────────────────────────

[[nodiscard]] Score passed_pawns_score(const Position& pos, const HeuristicWeights& w) {
    Score score = 0;
    for (Color c : {WHITE, BLACK}) {
        Color enemy = ~c;
        Bitboard own_pawns   = pos.pieces(c, PAWN);
        Bitboard enemy_pawns = pos.pieces(enemy, PAWN);
        Square enemy_king    = pos.king_square(enemy);
        Bitboard occ         = pos.all_pieces();
        Score local = 0;

        Bitboard pawns = own_pawns;
        while (pawns) {
            Square sq = pop_lsb(pawns);
            int file = file_of(sq), rank = rank_of(sq);

            bool passed = true;
            for (int df = -1; df <= 1 && passed; ++df) {
                int nf = file + df;
                if (nf < 0 || nf > 7) continue;
                Bitboard blockers = enemy_pawns & FILE_BB[nf];
                while (blockers) {
                    Square psq = pop_lsb(blockers);
                    if (c == WHITE ? rank_of(psq) > rank : rank_of(psq) < rank) {
                        passed = false;
                        break;
                    }
                }
            }
            if (!passed) continue;

            int adv = relative_rank(c, sq);
            local += w.passed_pawn_rank_bonus[adv];

            if (pawn_attacks_bb(c, own_pawns) & square_bb(sq))
                local += w.passed_pawn_protected_bonus;

            if (adv >= 4) { // king-race only matters once reasonably advanced
                Square promo_sq = make_square(file, c == WHITE ? 7 : 0);
                int king_dist = chebyshev_distance(enemy_king, promo_sq);
                int closeness = 7 - king_dist;
                if (closeness > 0)
                    local += closeness * w.passed_pawn_king_distance_weight;
            }

            Square stop_sq = sq + (c == WHITE ? NORTH : SOUTH);
            if (is_valid_square(static_cast<int>(stop_sq)) &&
                (occ & square_bb(stop_sq)) && !(pos.pieces(c) & square_bb(stop_sq)))
                local -= w.passed_pawn_blocked_penalty;
        }

        score += (c == WHITE ? local : -local);
    }
    return score;
}

} // namespace

// ── Public interface ──────────────────────────────────────────────────────

double game_phase(const Position& pos) {
    int phase = 0;
    for (Color c : {WHITE, BLACK}) {
        phase += pos.piece_count(c, KNIGHT) * PHASE_KNIGHT;
        phase += pos.piece_count(c, BISHOP) * PHASE_BISHOP;
        phase += pos.piece_count(c, ROOK)   * PHASE_ROOK;
        phase += pos.piece_count(c, QUEEN)  * PHASE_QUEEN;
    }
    phase = phase > PHASE_TOTAL ? PHASE_TOTAL : phase; // guard vs. promotion edge cases
    return clamp01(1.0 - static_cast<double>(phase) / PHASE_TOTAL);
}

int evaluate(const Position& pos, const HeuristicWeights& w) {
    double phase = game_phase(pos);
    Bitboard occ = pos.all_pieces();
    Square wk = pos.king_square(WHITE);
    Square bk = pos.king_square(BLACK);

    SideAttackInfo white_atk = compute_attack_info(pos, WHITE, occ, bk, w);
    SideAttackInfo black_atk = compute_attack_info(pos, BLACK, occ, wk, w);

    Score score = 0;
    score += material_score(pos);
    score += pst_score(pos, phase);
    score += mobility_score(white_atk, black_atk, w);
    score += king_safety_score(pos, white_atk, black_atk, w);
    score += pawn_structure_score(pos, w);
    score += center_control_score(pos, white_atk, black_atk, w);
    score += development_score(pos, phase, w);
    score += piece_activity_score(pos, w);
    score += passed_pawns_score(pos, w);

    return score;
}

int evaluate(const Position& pos) {
    static const HeuristicWeights DEFAULT_WEIGHTS{};
    return evaluate(pos, DEFAULT_WEIGHTS);
}

// ============================================================================
// Suggested unit tests (guide §9, §15) — write these against real FENs:
//   1. Startpos: evaluate() == 0 (perfectly symmetric).
//   2. Startpos with White's queen removed: evaluate() strongly negative.
//   3. A FEN with a lone protected, 6th-rank White passed pawn vs. a FEN
//      with the same pawn blocked by a Black piece: the blocked one scores
//      lower via passed_pawns_score alone.
//   4. A FEN with White's king stripped of its pawn shield on an open file
//      vs. the same position with an intact shield: verify king_safety_score
//      moves in the expected direction.
//   5. A FEN with a White knight on a classic outpost (e.g. supported on
//      d5/e5 with no enemy pawn able to challenge it) vs. the same knight
//      one file over where it CAN be challenged: outpost bonus should
//      appear only in the first case.
//   6. Symmetry check: mirror any test FEN (flip every square, swap colors,
//      flip side to move) and confirm evaluate() negates exactly. This
//      catches accidental white-only bugs fast.
// ============================================================================

} // namespace chess::variant
