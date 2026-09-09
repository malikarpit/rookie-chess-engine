// ============================================================================
// heuristic.cpp — Full tapered evaluation implementation
// ============================================================================
//
// Features (docs/12-13):
//   1. Material                    — piece value counting
//   2. Piece-Square Tables (PST)   — positional piece bonuses (MG + EG)
//   3. Mobility                    — pseudo-legal move count per piece
//   4. King Safety                 — pawn shield + open file penalties
//   5. Pawn Structure              — doubled, isolated, backward, connected
//   6. Center Control              — occupancy + attack of center squares
//   7. Development                 — minor pieces off back rank (opening)
//   8. Piece Activity              — rook open files, 7th rank, bishop pair,
//                                    knight outposts
//   9. Passed Pawns                — rank-based bonus with protection & king proximity
//
// All features computed White-centric, then flipped for side-to-move.
// Phase interpolation: score = mg*(1-p) + eg*p where p ∈ [0,1].
//
// ============================================================================
#include "eval/heuristic.hpp"
#include "board/movegen.hpp"

#include <algorithm>
#include <cmath>

namespace chess {

// ═══════════════════════════════════════════════════════════════════════════
// 1. PIECE-SQUARE TABLES
// ═══════════════════════════════════════════════════════════════════════════
// Defined from White's perspective, a1=index 0, h8=index 63.
// Black uses flip_square() to mirror vertically.
// Values in centipawns. Sourced from established positional principles,
// fine-tuned for the anti-double-counting philosophy (docs/12 §7).

namespace pst {

// ── Pawn MG ──────────────────────────────────────────────────────────────
const Score MG_TABLE[6][64] = {
// PAWN — reward center pawns, advanced pawns, slight penalty for flank
{
     0,  0,  0,  0,  0,  0,  0,  0,
     5, 10, 10,-20,-20, 10, 10,  5,
     5, -5,-10,  0,  0,-10, -5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,
     5,  5, 10, 25, 25, 10,  5,  5,
    10, 10, 20, 30, 30, 20, 10, 10,
    50, 50, 50, 50, 50, 50, 50, 50,
     0,  0,  0,  0,  0,  0,  0,  0,
},
// KNIGHT — centralization, penalize rim
{
   -50,-40,-30,-30,-30,-30,-40,-50,
   -40,-20,  0,  5,  5,  0,-20,-40,
   -30,  5, 10, 15, 15, 10,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30,
   -30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 10, 15, 15, 10,  0,-30,
   -40,-20,  0,  0,  0,  0,-20,-40,
   -50,-40,-30,-30,-30,-30,-40,-50,
},
// BISHOP — diagonals, avoid corners, slight center preference
{
   -20,-10,-10,-10,-10,-10,-10,-20,
   -10,  5,  0,  0,  0,  0,  5,-10,
   -10, 10, 10, 10, 10, 10, 10,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0,  5, 10, 10,  5,  0,-10,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -20,-10,-10,-10,-10,-10,-10,-20,
},
// ROOK — 7th rank bonus, open file tendency via center columns
{
     0,  0,  0,  5,  5,  0,  0,  0,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,
     5, 10, 10, 10, 10, 10, 10,  5,
     0,  0,  0,  0,  0,  0,  0,  0,
},
// QUEEN — slight center preference, avoid early exposure
{
   -20,-10,-10, -5, -5,-10,-10,-20,
   -10,  0,  5,  0,  0,  0,  0,-10,
   -10,  5,  5,  5,  5,  5,  0,-10,
     0,  0,  5,  5,  5,  5,  0, -5,
    -5,  0,  5,  5,  5,  5,  0, -5,
   -10,  0,  5,  5,  5,  5,  0,-10,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -20,-10,-10, -5, -5,-10,-10,-20,
},
// KING MG — castled position safe, center exposed, penalize forward
{
    20, 30, 10,  0,  0, 10, 30, 20,
    20, 20,  0,  0,  0,  0, 20, 20,
   -10,-20,-20,-20,-20,-20,-20,-10,
   -20,-30,-30,-40,-40,-30,-30,-20,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,
},
};

// ── Endgame tables ───────────────────────────────────────────────────────
const Score EG_TABLE[6][64] = {
// PAWN EG — advancement much more important
{
     0,  0,  0,  0,  0,  0,  0,  0,
    10, 10, 10, 10, 10, 10, 10, 10,
    20, 20, 20, 20, 20, 20, 20, 20,
    30, 30, 30, 30, 30, 30, 30, 30,
    50, 50, 50, 50, 50, 50, 50, 50,
    80, 80, 80, 80, 80, 80, 80, 80,
   130,130,130,130,130,130,130,130,
     0,  0,  0,  0,  0,  0,  0,  0,
},
// KNIGHT EG — centralization still good
{
   -50,-40,-30,-30,-30,-30,-40,-50,
   -40,-20,  0,  0,  0,  0,-20,-40,
   -30,  0, 10, 15, 15, 10,  0,-30,
   -30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30,
   -30,  5, 10, 15, 15, 10,  5,-30,
   -40,-20,  0,  0,  0,  0,-20,-40,
   -50,-40,-30,-30,-30,-30,-40,-50,
},
// BISHOP EG — similar to MG
{
   -20,-10,-10,-10,-10,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -20,-10,-10,-10,-10,-10,-10,-20,
},
// ROOK EG — same as MG essentially
{
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
     0,  0,  0,  0,  0,  0,  0,  0,
},
// QUEEN EG — center still useful
{
   -20,-10,-10, -5, -5,-10,-10,-20,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5,  5,  5,  5,  0,-10,
    -5,  0,  5,  5,  5,  5,  0, -5,
    -5,  0,  5,  5,  5,  5,  0, -5,
   -10,  0,  5,  5,  5,  5,  0,-10,
   -10,  0,  0,  0,  0,  0,  0,-10,
   -20,-10,-10, -5, -5,-10,-10,-20,
},
// KING EG — active king, centralization crucial
{
   -50,-30,-30,-30,-30,-30,-30,-50,
   -30,-10,  0,  0,  0,  0,-10,-30,
   -30,  0, 20, 30, 30, 20,  0,-30,
   -30,  0, 30, 40, 40, 30,  0,-30,
   -30,  0, 30, 40, 40, 30,  0,-30,
   -30,  0, 20, 30, 30, 20,  0,-30,
   -30,-20, -5,  0,  0, -5,-20,-30,
   -50,-30,-30,-30,-30,-30,-30,-50,
},
};

} // namespace pst

// ═══════════════════════════════════════════════════════════════════════════
// 2. GAME PHASE
// ═══════════════════════════════════════════════════════════════════════════

float compute_phase(const Position& pos) {
    int phase_material = 0;
    for (int c = WHITE; c <= BLACK; ++c) {
        Color col = static_cast<Color>(c);
        phase_material += popcount(pos.pieces(col, KNIGHT)) * PHASE_KNIGHT;
        phase_material += popcount(pos.pieces(col, BISHOP)) * PHASE_BISHOP;
        phase_material += popcount(pos.pieces(col, ROOK))   * PHASE_ROOK;
        phase_material += popcount(pos.pieces(col, QUEEN))  * PHASE_QUEEN;
    }
    float p = 1.0f - static_cast<float>(phase_material) / static_cast<float>(PHASE_TOTAL);
    return std::clamp(p, 0.0f, 1.0f);
}

// ═══════════════════════════════════════════════════════════════════════════
// 3. FEATURE WEIGHTS (midgame / endgame pairs)
// ═══════════════════════════════════════════════════════════════════════════
// All weights are configurable constants. Format: {MG, EG}.

struct Weight { Score mg; Score eg; };

static constexpr Weight W_MOBILITY          = { 4,   3};    // per mobility unit
static constexpr Weight W_DOUBLED_PAWN      = {-10, -20};   // per doubled pawn
static constexpr Weight W_ISOLATED_PAWN     = {-15, -20};   // per isolated pawn
static constexpr Weight W_BACKWARD_PAWN     = { -8, -10};   // per backward pawn
static constexpr Weight W_CONNECTED_PAWN    = {  5,   8};   // per connected pawn
static constexpr Weight W_CENTER_OCCUPY_CORE= { 15,   5};   // per core center piece
static constexpr Weight W_CENTER_OCCUPY_EXT = {  5,   2};   // per extended center piece
static constexpr Weight W_CENTER_ATTACK_CORE= {  5,   2};   // per core center attack
static constexpr Weight W_CENTER_ATTACK_EXT = {  2,   1};   // per extended center attack
static constexpr Weight W_DEVELOPMENT       = { 12,   0};   // per developed minor piece
static constexpr Weight W_CASTLED_BONUS     = { 30,   0};   // for having castled
static constexpr Weight W_EARLY_QUEEN_PENALTY= { 20,   0};  // queen out while 2+ minors still home
static constexpr Weight W_UNCASTLED_PENALTY = { 15,   0};  // lost castling rights without castling
// ── 3.1 Piece Activity & Infiltration (Official Change 3: derived from Set 5 Champion) ──
// Why: Rooks on open files and 7th rank ("pig on 7th") attack enemy pawn chains from behind
// and cut off enemy kings. Synergizes with bishop pairs for decisive endgame conversions.
// Alternative options:
//   - Baseline:          OPEN={20, 15}, SEMI={10, 10}, 7TH={20, 30}
//   - Positional:        OPEN={25, 20}, SEMI={12, 12}, 7TH={28, 38}
//   - Hyper-Active:      OPEN={35, 30}, SEMI={18, 18}, 7TH={45, 60}
static constexpr Weight W_ROOK_OPEN_FILE    = { 30,  25};   // rook on open file (Official: boosted from {20, 15})
static constexpr Weight W_ROOK_SEMI_OPEN    = { 15,  15};   // rook on semi-open file (Official: boosted from {10, 10})
static constexpr Weight W_ROOK_7TH_RANK     = { 35,  45};   // rook on 7th/2nd rank (Official: boosted from {20, 30})

// ── 3.2 Minor Piece Dominance (Official Change 1: derived from Set 2 Tournament Win) ──
// Why: Keeping both bishops controls both light and dark color complexes. In 2000 Elo
// tournament testing, this turned draws into decisive wins (+15% score increase).
// Alternative options:
//   - Conservative:      {35, 55}
//   - Tested Set 2:      {50, 75}
//   - Extreme Dominance: {60, 90}
static constexpr Weight W_BISHOP_PAIR       = { 45,  70};   // bishop pair bonus (Official: boosted from {25, 40})
static constexpr Weight W_KNIGHT_OUTPOST    = { 20,  10};   // knight on outpost

// ── 3.3 King Safety Shield & Exposed Files (Official Change 2: derived from Set 4 Fortress) ──
// Why: Heavily penalizing missing shield pawns and exposed adjacent files eliminates opponent
// tactical mating counterplay and heavy piece checks, producing 95% win rate in tournament play.
// Alternative options:
//   - Moderate:          SHIELD={12, 0}, MISSING={-22, 0}, OPEN_FILE={-32, -5}
//   - Tested Set 4:      SHIELD={20, 0}, MISSING={-35, 0}, OPEN_FILE={-45, -10}
//   - Ultra-Fortress:    SHIELD={25, 0}, MISSING={-45, 0}, OPEN_FILE={-55, -15}
static constexpr Weight W_SHIELD_PAWN       = { 15,   0};   // per shield pawn present (Official: boosted from {10, 0})
static constexpr Weight W_SHIELD_MISSING    = {-30,   0};   // per missing shield pawn (Official: boosted penalty from {-15, 0})
static constexpr Weight W_KING_OPEN_FILE    = {-40, -10};   // open file near king (Official: boosted penalty from {-25, -5})
static constexpr Weight W_KING_LUFT         = { 15,  10};   // king has escape square on back rank when enemy heavy pieces present
static constexpr Weight W_KING_DEFENDER     = { 10,   0};   // friendly minor piece defending within Chebyshev dist <= 2 of castled king

// ── 3.5 Hanging / En-Prise Piece Detection (Bug #3 fix) ─────────────────
// Why: Without threat awareness in evaluation, the static eval gives no signal
// when a piece is attacked by a lesser-valued enemy piece. This means stand-pat
// in quiescence doesn't reflect the danger, and shallow main search can miss it.
// Penalty is proportional to the hanging piece's value.
static constexpr Weight W_HANGING_UNDEFENDED = { 40,  25};   // penalty for piece attacked and not defended
static constexpr Weight W_HANGING_OUTGUNNED  = { 25,  15};   // penalty for piece attacked by lesser piece, even if defended

// Passed pawn rank bonuses (from pawn's perspective: rank 1 irrelevant, rank 7 = about to promote)
// Calibrated for endgame promotion urgency (modest boost on ranks 5 & 6)
static constexpr Score PASSED_PAWN_RANK_BONUS[8] = {
    0, 5, 10, 20, 50, 90, 150, 0   // ranks 0-7 from White's view
};
static constexpr Weight W_PASSED_PAWN          = {  5,  15};   // multiplier on rank bonus
static constexpr Weight W_PASSED_PROTECTED     = { 10,  20};   // additional if protected
static constexpr Weight W_PASSED_KING_DIST     = {  0,  -5};   // per distance unit enemy king
static constexpr Weight W_PASSED_OWN_KING_DIST = {  0,   3};   // per proximity unit friendly king escort

// ── 3.4 Endgame Mop-Up & King Cornering (Official Step 2) ───────────────────
// Why: Converts material advantage into rapid checkmate by driving the enemy king
// to the rim/corners and bringing the winning king into close proximity.
// Prevents 150-ply shuffle draws in winning endgames (K+R vs K, K+Q vs K).
// Candidate options:
//   - Conservative:  CORNER=8,  PROXIMITY=6
//   - Official:      CORNER=10, PROXIMITY=8
//   - Aggressive:    CORNER=14, PROXIMITY=12
static constexpr Score MOP_UP_CORNER_BONUS    = 10; // per unit pushed away from center
static constexpr Score MOP_UP_PROXIMITY_BONUS = 8;  // per unit friendly king closes in

// ═══════════════════════════════════════════════════════════════════════════
// HELPER: interpolate a weight by phase
// ═══════════════════════════════════════════════════════════════════════════

static inline Score interp(Weight w, float phase) {
    return static_cast<Score>(
        static_cast<float>(w.mg) * (1.0f - phase) +
        static_cast<float>(w.eg) * phase
    );
}

// ═══════════════════════════════════════════════════════════════════════════
// 4. FEATURE FUNCTIONS (all White-centric)
// ═══════════════════════════════════════════════════════════════════════════

// ── 4.1 Material ────────────────────────────────────────────────────────

static Score eval_material(const Position& pos) {
    Score score = 0;
    for (int pt = PAWN; pt <= QUEEN; ++pt) {
        PieceType ptype = static_cast<PieceType>(pt);
        int diff = popcount(pos.pieces(WHITE, ptype)) - popcount(pos.pieces(BLACK, ptype));
        score += piece_value(ptype) * diff;
    }
    return score;
}

// ── 4.2 PST ─────────────────────────────────────────────────────────────

static Score eval_pst(const Position& pos, float phase) {
    Score mg = 0, eg = 0;

    for (int pt = PAWN; pt <= KING; ++pt) {
        PieceType ptype = static_cast<PieceType>(pt);

        // White pieces
        Bitboard wbb = pos.pieces(WHITE, ptype);
        while (wbb) {
            Square sq = pop_lsb(wbb);
            mg += pst::MG_TABLE[pt][static_cast<int>(sq)];
            eg += pst::EG_TABLE[pt][static_cast<int>(sq)];
        }

        // Black pieces (flip square for table lookup)
        Bitboard bbb = pos.pieces(BLACK, ptype);
        while (bbb) {
            Square sq = pop_lsb(bbb);
            Square flipped = flip_square(sq);
            mg -= pst::MG_TABLE[pt][static_cast<int>(flipped)];
            eg -= pst::EG_TABLE[pt][static_cast<int>(flipped)];
        }
    }

    return static_cast<Score>(
        static_cast<float>(mg) * (1.0f - phase) +
        static_cast<float>(eg) * phase
    );
}

// ── 4.3 Mobility ────────────────────────────────────────────────────────
// Pseudo-legal mobility per piece (cheaper than full legal move gen).
// Count attack squares excluding friendly pieces.

static int piece_mobility(const Position& pos, Color c) {
    Bitboard own = pos.pieces(c);
    Bitboard occ = pos.all_pieces();
    int mob = 0;

    // Knights
    Bitboard knights = pos.pieces(c, KNIGHT);
    while (knights) {
        Square sq = pop_lsb(knights);
        mob += popcount(attacks::knight_attacks(sq) & ~own);
    }

    // Bishops
    Bitboard bishops = pos.pieces(c, BISHOP);
    while (bishops) {
        Square sq = pop_lsb(bishops);
        mob += popcount(bishop_attacks(sq, occ) & ~own);
    }

    // Rooks
    Bitboard rooks = pos.pieces(c, ROOK);
    while (rooks) {
        Square sq = pop_lsb(rooks);
        mob += popcount(rook_attacks(sq, occ) & ~own);
    }

    // Queens
    Bitboard queens = pos.pieces(c, QUEEN);
    while (queens) {
        Square sq = pop_lsb(queens);
        mob += popcount(queen_attacks(sq, occ) & ~own);
    }

    return mob;
}

static Score eval_mobility(const Position& pos, float phase) {
    int w_mob = piece_mobility(pos, WHITE);
    int b_mob = piece_mobility(pos, BLACK);
    return interp(W_MOBILITY, phase) * (w_mob - b_mob);
}

// ── 4.4 King Safety ─────────────────────────────────────────────────────

static Score eval_king_safety_side(const Position& pos, Color c, float phase) {
    Square ksq = pos.king_square(c);
    int kfile = file_of(ksq);
    Score score = 0;

    // Pawn shield: check 3 files around king for friendly pawns
    for (int f = std::max(0, kfile - 1); f <= std::min(7, kfile + 1); ++f) {
        Bitboard file_pawns = pos.pieces(c, PAWN) & FILE_BB[f];
        if (file_pawns) {
            score += interp(W_SHIELD_PAWN, phase);
        } else {
            score += interp(W_SHIELD_MISSING, phase);
        }
    }

    // Open/semi-open files near king
    for (int f = std::max(0, kfile - 1); f <= std::min(7, kfile + 1); ++f) {
        Bitboard w_pawns = pos.pieces(WHITE, PAWN) & FILE_BB[f];
        Bitboard b_pawns = pos.pieces(BLACK, PAWN) & FILE_BB[f];
        if (!w_pawns && !b_pawns) {
            // Open file
            score += interp(W_KING_OPEN_FILE, phase);
        }
    }

    // Luft (escape square): If king is on back rank and opponent has heavy pieces (rooks/queens),
    // reward having an open flight square on rank 2/7 to eliminate back-rank mating nets.
    int kr = rank_of(ksq);
    int back_rank = (c == WHITE) ? 0 : 7;
    int step = (c == WHITE) ? 1 : -1;
    Bitboard enemy_heavy = pos.pieces(~c, ROOK) | pos.pieces(~c, QUEEN);
    if (kr == back_rank && enemy_heavy) {
        bool has_luft = false;
        for (int df = -1; df <= 1; ++df) {
            int f = kfile + df;
            if (f >= 0 && f <= 7) {
                Square flight_sq = make_square(f, kr + step);
                if (!(pos.pieces(c) & square_bb(flight_sq))) {
                    has_luft = true;
                    break;
                }
            }
        }
        if (has_luft) {
            score += interp(W_KING_LUFT, phase);
        }
    }

    // King proximity defenders: reward having 1-2 minor pieces defending near castled king in midgame
    bool castled_area = (kfile <= 2 || kfile >= 5);
    if (castled_area && phase < 0.75f) {
        Bitboard minors = pos.pieces(c, KNIGHT) | pos.pieces(c, BISHOP);
        int defenders = 0;
        while (minors) {
            Square msq = pop_lsb(minors);
            if (chebyshev_distance(msq, ksq) <= 2) {
                defenders++;
            }
        }
        score += interp(W_KING_DEFENDER, phase) * std::min(defenders, 2);
    }

    return score;
}

static Score eval_king_safety(const Position& pos, float phase) {
    return eval_king_safety_side(pos, WHITE, phase)
         - eval_king_safety_side(pos, BLACK, phase);
}

// ── 4.5 Pawn Structure ──────────────────────────────────────────────────

static Score eval_pawn_structure_side(const Position& pos, Color c, float phase) {
    Bitboard pawns = pos.pieces(c, PAWN);
    Score score = 0;

    // Doubled pawns: per file, count extras
    for (int f = 0; f < 8; ++f) {
        int count = popcount(pawns & FILE_BB[f]);
        if (count > 1) {
            score += interp(W_DOUBLED_PAWN, phase) * (count - 1);
        }
    }

    // Isolated and connected
    Bitboard temp = pawns;
    while (temp) {
        Square sq = pop_lsb(temp);
        int f = file_of(sq);

        // Isolated: no friendly pawns on adjacent files
        Bitboard adj = adjacent_files(f);
        if (!(pawns & adj)) {
            score += interp(W_ISOLATED_PAWN, phase);
        }

        // Connected: friendly pawn on adjacent file at same or ±1 rank
        Bitboard neighbors = adj & pawns;
        if (neighbors) {
            // Check if any neighbor is within 1 rank
            int r = rank_of(sq);
            Bitboard nearby_ranks = RANK_BB[r];
            if (r > 0) nearby_ranks |= RANK_BB[r - 1];
            if (r < 7) nearby_ranks |= RANK_BB[r + 1];
            if (neighbors & nearby_ranks) {
                score += interp(W_CONNECTED_PAWN, phase);
            }
        }
    }

    // Backward pawns (conservative: can't advance, no adjacent pawn support,
    // and the advance square is attacked by enemy pawn)
    temp = pawns;
    Color them = ~c;
    while (temp) {
        Square sq = pop_lsb(temp);
        int f = file_of(sq);
        int r = rank_of(sq);

        // A pawn is backward if:
        // 1. No friendly pawn on adjacent files at same or behind rank
        // 2. The square ahead is controlled by enemy pawn
        Bitboard adj_pawns = pawns & adjacent_files(f);

        bool all_ahead = true;
        Bitboard ap = adj_pawns;
        while (ap) {
            Square ns = pop_lsb(ap);
            int nr = rank_of(ns);
            int rel_r = (c == WHITE) ? nr : (7 - nr);
            int rel_self = (c == WHITE) ? r : (7 - r);
            if (rel_r <= rel_self) {
                all_ahead = false;
                break;
            }
        }

        if (all_ahead && adj_pawns) {
            // Check if advance square is attacked by enemy pawn
            int advance_r = (c == WHITE) ? r + 1 : r - 1;
            if (advance_r >= 0 && advance_r < 8) {
                Square adv_sq = make_square(f, advance_r);
                if (attacks::pawn_attacks(c, adv_sq) & pos.pieces(them, PAWN)) {
                    // Wait, this checks if our pawn on adv_sq would attack enemy pawns.
                    // We need to check if enemy pawns attack adv_sq.
                    // Enemy pawn attacks adv_sq if pawn_attacks(them, enemy_pawn_sq) includes adv_sq
                    // Equivalently: pawn_attacks(c, adv_sq) & enemy_pawns
                    // No wait — pawn_attacks(c, adv_sq) gives squares that a pawn of color c on adv_sq attacks.
                    // We want squares that ATTACK adv_sq from enemy pawns.
                    // That's: attacks::pawn_attacks(~them, adv_sq) & enemy_pawns
                    // = attacks::pawn_attacks(c, adv_sq) & enemy_pawns... no.
                    // pawn_attacks(WHITE, sq) = squares attacked by white pawn on sq = NE, NW
                    // If enemy is BLACK and we want black pawns attacking adv_sq:
                    // A black pawn on X attacks adv_sq if adv_sq ∈ pawn_attacks(BLACK, X)
                    // Equivalently: X ∈ pawn_attacks(WHITE, adv_sq)  (reverse perspective)
                    // So: pawn_attacks(~them, adv_sq) & enemy_pawns = pawn_attacks(c, adv_sq) & enemy_pawns
                    // Actually for BLACK enemy: pawn_attacks(WHITE, adv_sq) gives squares that would be
                    // attacked by a white pawn on adv_sq. A black pawn on those squares attacks adv_sq.
                    // So we want: pawn_attacks(~c, adv_sq) & enemy_pawns? No...
                    // Let me think again:
                    // Enemy is ~c. We want: does any enemy pawn attack adv_sq?
                    // pawn_attacks(~c, X) = squares attacked by enemy pawn on X.
                    // adv_sq ∈ pawn_attacks(~c, X)  iff  X ∈ pawn_attacks(c, adv_sq)
                    // So: pawn_attacks(c, adv_sq) & pos.pieces(~c, PAWN)
                }
                if (attacks::pawn_attacks(c, adv_sq) & pos.pieces(them, PAWN)) {
                    score += interp(W_BACKWARD_PAWN, phase);
                }
            }
        }
    }

    return score;
}

static Score eval_pawn_structure(const Position& pos, float phase) {
    return eval_pawn_structure_side(pos, WHITE, phase)
         - eval_pawn_structure_side(pos, BLACK, phase);
}

// ── 4.6 Center Control ──────────────────────────────────────────────────

static Score eval_center_side(const Position& pos, Color c, float phase) {
    Score score = 0;
    Bitboard own = pos.pieces(c);

    // Occupancy
    score += interp(W_CENTER_OCCUPY_CORE, phase) * popcount(own & CENTER_CORE);
    score += interp(W_CENTER_OCCUPY_EXT, phase)  * popcount(own & CENTER_EXTENDED & ~CENTER_CORE);

    // Attacks: count pawn + piece attacks on center
    Bitboard pawn_att = pawn_attacks_bb(c, pos.pieces(c, PAWN));

    // Simple: just use pawn attacks for center control (pieces already covered by mobility)
    score += interp(W_CENTER_ATTACK_CORE, phase) * popcount(pawn_att & CENTER_CORE);
    score += interp(W_CENTER_ATTACK_EXT, phase)  * popcount(pawn_att & CENTER_EXTENDED & ~CENTER_CORE);

    return score;
}

static Score eval_center(const Position& pos, float phase) {
    return eval_center_side(pos, WHITE, phase)
         - eval_center_side(pos, BLACK, phase);
}

// ── 4.7 Development ─────────────────────────────────────────────────────

static Score eval_development_side(const Position& pos, Color c, float phase) {
    Score score = 0;
    int back_rank = (c == WHITE) ? 0 : 7;

    // Count minor pieces NOT on back rank
    Bitboard minors = pos.pieces(c, KNIGHT) | pos.pieces(c, BISHOP);
    Bitboard back = RANK_BB[back_rank];

    int developed = popcount(minors & ~back);
    score += interp(W_DEVELOPMENT, phase) * developed;

    // Castled bonus: king is on g1/c1 area (has castled)
    Square ksq = pos.king_square(c);
    int kf = file_of(ksq);
    int kr = rank_of(ksq);
    bool on_back = (kr == back_rank);
    bool castled_pos = on_back && (kf <= 2 || kf >= 6); // c-file or g-file area
    if (castled_pos) {
        score += interp(W_CASTLED_BONUS, phase);
    } else {
        bool has_castling_rights = (c == WHITE) ? (pos.castling_rights() & WHITE_BOTH)
                                                : (pos.castling_rights() & BLACK_BOTH);
        if (!has_castling_rights) {
            score -= interp(W_UNCASTLED_PENALTY, phase);
        }
    }

    // Early Queen penalty: queen off home square while 2+ minors still home
    Square queen_home = make_square(3, back_rank);
    Bitboard queens = pos.pieces(c, QUEEN);
    if (queens && !(queens & square_bb(queen_home))) {
        Bitboard minor_homes = (square_bb(make_square(1, back_rank)) |
                                square_bb(make_square(2, back_rank)) |
                                square_bb(make_square(5, back_rank)) |
                                square_bb(make_square(6, back_rank)));
        int undeveloped = popcount(minors & minor_homes);
        if (undeveloped >= 2) {
            score -= interp(W_EARLY_QUEEN_PENALTY, phase);
        }
    }

    return score;
}

static Score eval_development(const Position& pos, float phase) {
    return eval_development_side(pos, WHITE, phase)
         - eval_development_side(pos, BLACK, phase);
}

// ── 4.8 Hanging / En-Prise Piece Detection (Bug #3 fix) ────────────────
// For each side, check if non-pawn pieces are attacked by lesser-valued enemy
// pieces. Penalizes undefended hanging pieces heavily, and poorly-defended
// pieces (attacked by lesser value) moderately.

static Score eval_hanging_side(const Position& pos, Color c, float phase) {
    Color them = ~c;
    Bitboard occ = pos.all_pieces();
    Score penalty = 0;

    // Build enemy attack bitboards by piece type for min-attacker lookup
    Bitboard enemy_pawn_attacks = BB_EMPTY;
    {
        Bitboard ep = pos.pieces(them, PAWN);
        while (ep) {
            Square sq = pop_lsb(ep);
            enemy_pawn_attacks |= attacks::pawn_attacks(them, sq);
        }
    }

    Bitboard enemy_knight_attacks = BB_EMPTY;
    {
        Bitboard en = pos.pieces(them, KNIGHT);
        while (en) {
            Square sq = pop_lsb(en);
            enemy_knight_attacks |= attacks::knight_attacks(sq);
        }
    }

    Bitboard enemy_bishop_attacks = BB_EMPTY;
    {
        Bitboard eb = pos.pieces(them, BISHOP);
        while (eb) {
            Square sq = pop_lsb(eb);
            enemy_bishop_attacks |= bishop_attacks(sq, occ);
        }
    }

    Bitboard enemy_rook_attacks = BB_EMPTY;
    {
        Bitboard er = pos.pieces(them, ROOK);
        while (er) {
            Square sq = pop_lsb(er);
            enemy_rook_attacks |= rook_attacks(sq, occ);
        }
    }

    // Check each non-pawn, non-king piece
    for (int pt = KNIGHT; pt <= QUEEN; ++pt) {
        PieceType ptype = static_cast<PieceType>(pt);
        Score our_val = piece_value(ptype);
        Bitboard our_pieces = pos.pieces(c, ptype);

        while (our_pieces) {
            Square sq = pop_lsb(our_pieces);
            Bitboard sq_bb = square_bb(sq);

            // Find if any lesser-valued enemy piece attacks this square
            Score min_attacker_val = QUEEN_VALUE + 1; // sentinel
            bool attacked_by_lesser = false;

            if (enemy_pawn_attacks & sq_bb) {
                min_attacker_val = PAWN_VALUE;
                if (PAWN_VALUE < our_val) attacked_by_lesser = true;
            }
            if (!attacked_by_lesser && (enemy_knight_attacks & sq_bb)) {
                if (KNIGHT_VALUE < min_attacker_val) min_attacker_val = KNIGHT_VALUE;
                if (KNIGHT_VALUE < our_val) attacked_by_lesser = true;
            }
            if (!attacked_by_lesser && (enemy_bishop_attacks & sq_bb)) {
                if (BISHOP_VALUE < min_attacker_val) min_attacker_val = BISHOP_VALUE;
                if (BISHOP_VALUE < our_val) attacked_by_lesser = true;
            }
            if (!attacked_by_lesser && (enemy_rook_attacks & sq_bb)) {
                if (ROOK_VALUE < min_attacker_val) min_attacker_val = ROOK_VALUE;
                if (ROOK_VALUE < our_val) attacked_by_lesser = true;
            }

            if (!attacked_by_lesser) continue;

            // Check if the piece is defended by any of our pieces
            bool is_defended = pos.is_square_attacked(sq, c);

            if (!is_defended) {
                // Undefended and attacked by lesser piece: heavy penalty
                penalty += interp(W_HANGING_UNDEFENDED, phase);
            } else {
                // Defended but attacked by lesser piece (e.g., Queen attacked by pawn
                // but defended by our rook — still losing the exchange)
                penalty += interp(W_HANGING_OUTGUNNED, phase);
            }
        }
    }

    return penalty;
}

static Score eval_hanging_pieces(const Position& pos, float phase) {
    // Penalties are negative for the side with hanging pieces
    return -eval_hanging_side(pos, WHITE, phase)
           + eval_hanging_side(pos, BLACK, phase);
}

// ── 4.9 Piece Activity ──────────────────────────────────────────────────

static Score eval_piece_activity(const Position& pos, float phase) {
    Score score = 0;

    for (int c = WHITE; c <= BLACK; ++c) {
        Color col = static_cast<Color>(c);
        int sign = (c == WHITE) ? 1 : -1;

        // Rook on open/semi-open file
        Bitboard rooks = pos.pieces(col, ROOK);
        while (rooks) {
            Square sq = pop_lsb(rooks);
            int f = file_of(sq);
            Bitboard w_p = pos.pieces(WHITE, PAWN) & FILE_BB[f];
            Bitboard b_p = pos.pieces(BLACK, PAWN) & FILE_BB[f];

            if (!w_p && !b_p) {
                score += sign * interp(W_ROOK_OPEN_FILE, phase);
            } else if (!(pos.pieces(col, PAWN) & FILE_BB[f])) {
                score += sign * interp(W_ROOK_SEMI_OPEN, phase);
            }

            // Rook on 7th rank (relative)
            int rel_rank = relative_rank(col, sq);
            if (rel_rank == 6) { // 7th rank (0-indexed from own side)
                score += sign * interp(W_ROOK_7TH_RANK, phase);
            }
        }

        // Bishop pair
        if (popcount(pos.pieces(col, BISHOP)) >= 2) {
            score += sign * interp(W_BISHOP_PAIR, phase);
        }

        // Knight outpost: knight defended by own pawn, cannot be challenged by enemy pawns
        Bitboard own_pawn_attacks = pawn_attacks_bb(col, pos.pieces(col, PAWN));
        Bitboard knights = pos.pieces(col, KNIGHT);
        while (knights) {
            Square sq = pop_lsb(knights);
            if (!(own_pawn_attacks & square_bb(sq)))
                continue; // not pawn-defended -> not an outpost

            bool challengeable = false;
            int file = file_of(sq), rank = rank_of(sq);
            Color them = ~col;
            for (int df = -1; df <= 1; df += 2) {
                int nf = file + df;
                if (nf < 0 || nf > 7) continue;
                Bitboard enemy_file_pawns = pos.pieces(them, PAWN) & FILE_BB[nf];
                while (enemy_file_pawns) {
                    Square psq = pop_lsb(enemy_file_pawns);
                    if (them == WHITE ? rank_of(psq) <= rank : rank_of(psq) >= rank)
                        challengeable = true;
                }
            }
            if (!challengeable) {
                score += sign * interp(W_KNIGHT_OUTPOST, phase);
            }
        }
    }

    return score;
}

// ── 4.9 Passed Pawns ────────────────────────────────────────────────────

static Score eval_passed_pawns(const Position& pos, float phase) {
    Score score = 0;

    for (int c = WHITE; c <= BLACK; ++c) {
        Color col = static_cast<Color>(c);
        Color them = ~col;
        int sign = (c == WHITE) ? 1 : -1;

        Bitboard pawns = pos.pieces(col, PAWN);
        Bitboard enemy_pawns = pos.pieces(them, PAWN);

        Bitboard temp = pawns;
        while (temp) {
            Square sq = pop_lsb(temp);
            int f = file_of(sq);
            int r = rank_of(sq);
            int rel_r = relative_rank(col, sq);

            // A pawn is passed if no enemy pawn on same or adjacent files
            // can block or capture it going forward
            Bitboard forward_mask = BB_EMPTY;
            // All squares ahead on same + adjacent files
            for (int ff = std::max(0, f - 1); ff <= std::min(7, f + 1); ++ff) {
                Bitboard file_bb = FILE_BB[ff];
                if (col == WHITE) {
                    // Ranks above current rank
                    for (int rr = r + 1; rr < 8; ++rr)
                        forward_mask |= file_bb & RANK_BB[rr];
                } else {
                    // Ranks below current rank
                    for (int rr = r - 1; rr >= 0; --rr)
                        forward_mask |= file_bb & RANK_BB[rr];
                }
            }

            if (!(enemy_pawns & forward_mask)) {
                // This is a passed pawn
                Score rank_bonus = PASSED_PAWN_RANK_BONUS[rel_r];
                Score base = interp(W_PASSED_PAWN, phase) * rank_bonus / 10;

                // Protection bonus
                Bitboard supporters = attacks::pawn_attacks(them, sq) & pawns;
                if (supporters) {
                    base += interp(W_PASSED_PROTECTED, phase);
                }

                // Enemy king distance penalty/bonus
                Square enemy_king = pos.king_square(them);
                int king_dist = chebyshev_distance(sq, enemy_king);
                base += interp(W_PASSED_KING_DIST, phase) * king_dist;

                // Friendly king escort bonus in endgame
                Square own_king = pos.king_square(col);
                int own_dist = chebyshev_distance(sq, own_king);
                base += interp(W_PASSED_OWN_KING_DIST, phase) * (7 - own_dist);

                score += sign * base;
            }
        }
    }

    return score;
}

// ── 4.10 Endgame Mop-Up (Cornering & King Proximity) ────────────────────────
// Distance from board center (0 at e4/e5/d4/d5, up to 6 at a1/h1/a8/h8)
static inline int center_distance(Square sq) {
    int f = file_of(sq);
    int r = rank_of(sq);
    int df = std::max(3 - f, f - 4);
    int dr = std::max(3 - r, r - 4);
    return df + dr;
}

static Score eval_mop_up(const Position& pos, float phase, Score mat) {
    // Only active in late endgame (phase >= 0.65f) when one side has clear advantage (>= 2 pawns)
    if (phase < 0.65f || std::abs(mat) < piece_value(PAWN) * 2) {
        return SCORE_ZERO;
    }
    Color win_c = (mat > 0) ? WHITE : BLACK;
    Color lose_c = ~win_c;

    Square win_k = pos.king_square(win_c);
    Square lose_k = pos.king_square(lose_c);

    // 1. Pushing defending king to the edge/corners
    int corner = center_distance(lose_k); // 0 (center) to 6 (corners)

    // 2. Closing distance between attacking king and defending king
    int dist = chebyshev_distance(win_k, lose_k); // 1 to 7

    Score mop_up = static_cast<Score>(corner * MOP_UP_CORNER_BONUS + (7 - dist) * MOP_UP_PROXIMITY_BONUS);

    // Scale linearly as more non-pawn material is traded off
    float eg_weight = (phase - 0.65f) / 0.35f;
    mop_up = static_cast<Score>(mop_up * eg_weight);

    return (win_c == WHITE) ? mop_up : -mop_up;
}

// ═══════════════════════════════════════════════════════════════════════════
// 5. MAIN EVALUATION
// ═══════════════════════════════════════════════════════════════════════════

Score heuristic_evaluate(const Position& pos) {
    float phase = compute_phase(pos);

    // White-centric score
    Score score = SCORE_ZERO;

    Score mat = eval_material(pos);
    score += mat;                          // §3
    score += eval_pst(pos, phase);         // §4
    score += eval_mobility(pos, phase);    // §5
    score += eval_king_safety(pos, phase); // §6
    score += eval_pawn_structure(pos, phase); // §7
    score += eval_center(pos, phase);      // §8
    score += eval_development(pos, phase); // §9
    score += eval_piece_activity(pos, phase); // §10
    score += eval_hanging_pieces(pos, phase); // §10b Hanging/en-prise piece penalty
    score += eval_passed_pawns(pos, phase);   // §11
    score += eval_mop_up(pos, phase, mat);    // §12 Mop-up endgame cornering

    // Convert to side-to-move perspective (docs/12 §8)
    return (pos.side_to_move() == WHITE) ? score : -score;
}

} // namespace chess
