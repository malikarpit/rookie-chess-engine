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
static constexpr Weight W_EARLY_QUEEN_PENALTY= { 85,   0};  // queen out while 2+ minors still home (scaled by undeveloped minors)
static constexpr Weight W_UNCASTLED_PENALTY = { 15,   0};  // lost castling rights without castling
static constexpr Weight W_TRAPPED_BISHOP    = { 160, 160}; // bishop trapped on flank by enemy pawn (e.g. Bxa2 vs b3, Bxa7 vs b6)
static constexpr Weight W_TRAPPED_QUEEN     = { 450, 100}; // queen on enemy flank pawn (b2/b7/a2/a7/g2/g7/h2/h7) while enemy rooks active (poisoned pawn trap)
static constexpr Weight W_TRAPPED_ROOK      = { 150, 150}; // rook on 7th rank undefended and attacked by enemy king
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
static constexpr Weight W_SHIELD_ADVANCED_1 = {-15,   0};   // castled shield pawn pushed 1 step (e.g. g3/h3)
static constexpr Weight W_SHIELD_ADVANCED_2 = {-35,   0};   // castled shield pawn pushed 2+ steps (e.g. g4/h4)
static constexpr Weight W_KING_OPEN_FILE    = {-40, -10};   // open file near king (Official: boosted penalty from {-25, -5})
static constexpr Weight W_KING_SEMI_OPEN_FILE = {-20, -5};   // semi-open file for enemy near king (Run 34)
static constexpr Weight W_KING_RAY_BATTERY   = {-90, -15};   // enemy heavy piece on open/semi-open file directly facing king (Run 34)
static constexpr Weight W_KING_FLANK_BATTERY = {-30,  -5};   // enemy heavy piece on open/semi-open file facing adjacent shield (Run 34)
static constexpr Weight W_KING_LETHAL_FLANK_BATTERY = {-380, -20}; // lethal flank battery with enemy advanced wedge pawn (fishing pole trap)
static constexpr Weight W_KING_CENTER_RAY   = {-70, -10};   // enemy Rook/Queen on open center file facing uncastled king
static constexpr Weight W_KING_CENTER_SEMI_RAY = {-35, -5}; // enemy Rook/Queen on semi-open center file facing uncastled king
static constexpr Weight W_KING_SHIELD_PINNED = {-75, -20};  // friendly king shield pawn pinned to king by enemy slider (Games 5, 27)
static constexpr Weight W_KING_LUFT         = { 15,  10};   // king has escape square on back rank when enemy heavy pieces present
static constexpr Weight W_KING_DEFENDER     = { 10,   0};   // friendly minor piece defending within Chebyshev dist <= 2 of castled king
static constexpr Weight W_KING_CORNER_MATING_NET = {-160, -80}; // cornered king facing 1st/8th rank enemy rook + adjacent knight (Game 5)
static constexpr Weight W_KING_WEDGE_PAWN_DANGER = {-180, -60}; // enemy wedge pawn on 6th rank near castled king with queen on board (Game 7)
static constexpr Weight W_KING_WEDGE_SHIELD_HOLE = {-260, -90}; // friendly shield opened/pushed in presence of enemy wedge pawn (Game 7 g3?? refutation)

// Passed pawn rank bonuses (from pawn's perspective: rank 1 irrelevant, rank 7 = about to promote)
// Calibrated for endgame promotion urgency (ranks 5 & 6 urgent promotion threats)
static constexpr Score PASSED_PAWN_RANK_BONUS[8] = {
    0, 5, 10, 20, 50, 140, 280, 0   // ranks 0-7 from White's view
};
static constexpr Weight W_PASSED_PAWN          = {  5,  15};   // multiplier on rank bonus
static constexpr Weight W_PASSED_PROTECTED     = { 10,  20};   // additional if protected
static constexpr Weight W_PASSED_CONNECTED     = { 10,  30};   // passed pawn supported by or tandem with friendly pawn
static constexpr Weight W_PASSED_FREE_PATH     = { 10,  35};   // unobstructed path directly to promotion
static constexpr Weight W_PASSED_BLOCKADED     = {-10, -25};   // stop square directly ahead occupied by enemy piece
static constexpr Weight W_PASSED_KING_DIST     = {  0,   8};   // per distance unit enemy king is far from pawn
static constexpr Weight W_PASSED_OWN_KING_DIST = {  0,   8};   // per proximity unit friendly king escort (Run 29 milestone push)
static constexpr Weight W_ROOK_BEHIND_PASSED   = { 15,  30};   // friendly rook behind passed pawn (Tarrasch rule)
static constexpr Weight W_ROOK_BLOCKS_PASSED   = {-10, -20};   // enemy rook behind passed pawn restraining its advance
static constexpr Weight W_PASSED_DECOY_ANCHOR   = {  5,  25};   // advanced passed pawn tying down enemy king near promotion square
static constexpr Weight W_PASSED_UNESCORTED_PENALTY = { 0, 10 }; // 7th-rank passed pawn penalty per unit friendly king distance beyond 2

// ── 3.4 Endgame Mop-Up & King Cornering (Official Step 2) ───────────────────
// Why: Converts material advantage into rapid checkmate by driving the enemy king
// to the rim/corners and bringing the winning king into close proximity.
// Prevents 150-ply shuffle draws in winning endgames (K+R vs K, K+B+B vs K, K+Q vs K).
static constexpr Score MOP_UP_CORNER_BONUS    = 40; // per unit pushed away from center
static constexpr Score MOP_UP_PROXIMITY_BONUS = 25; // per unit friendly king closes in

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
    int kr = rank_of(ksq);
    int back_rank = (c == WHITE) ? 0 : 7;
    bool on_back = (kr == back_rank);
    bool castled_pos = on_back && (kfile <= 2 || kfile >= 6);
    Score score = 0;

    // Pawn shield: check 3 files around king for friendly pawns
    for (int f = std::max(0, kfile - 1); f <= std::min(7, kfile + 1); ++f) {
        Bitboard file_pawns = pos.pieces(c, PAWN) & FILE_BB[f];
        if (file_pawns) {
            score += interp(W_SHIELD_PAWN, phase);
            // Shield advancement penalty for castled kings (holes on rank 3/4)
            if (castled_pos && phase < 0.75f) {
                Square psq = (c == WHITE) ? lsb(file_pawns) : msb(file_pawns);
                int r_rel = relative_rank(c, psq);
                if (r_rel == 2) {
                    score += interp(W_SHIELD_ADVANCED_1, phase);
                } else if (r_rel >= 3) {
                    score += interp(W_SHIELD_ADVANCED_2, phase);
                }
            }
        } else {
            score += interp(W_SHIELD_MISSING, phase);
        }
    }

    // Open/semi-open files near king and enemy heavy piece batteries (Run 34)
    if (phase < 0.85f) {
        Bitboard enemy_heavy = pos.pieces(~c, ROOK) | pos.pieces(~c, QUEEN);
        for (int f = std::max(0, kfile - 1); f <= std::min(7, kfile + 1); ++f) {
            Bitboard my_pawns = pos.pieces(c, PAWN) & FILE_BB[f];
            Bitboard enemy_pawns = pos.pieces(~c, PAWN) & FILE_BB[f];
            if (!enemy_pawns) {
                if (!my_pawns) {
                    // Open file
                    score += interp(W_KING_OPEN_FILE, phase);
                } else {
                    // Semi-open file for enemy facing king shield
                    score += interp(W_KING_SEMI_OPEN_FILE, phase);
                }

                // Enemy heavy artillery (Rook/Queen) actively posted on open/semi-open file
                if (enemy_heavy & FILE_BB[f]) {
                    if (f == kfile) {
                        score += interp(W_KING_RAY_BATTERY, phase);
                    } else {
                        score += interp(W_KING_FLANK_BATTERY, phase);

                        // Lethal fishing-pole flank battery check:
                        // Heavy piece on open/semi flank file facing adjacent king shield,
                        // PLUS enemy advanced wedge pawn on rank 4 or 5 (rel_rank >= 3)
                        // clamping the king or kicking the knight defender (e.g. g4/b4)
                        // Strictly restricted to castled kings (kings in center are handled by center ray check)
                        if (castled_pos) {
                            Bitboard enemy_wedge = pos.pieces(~c, PAWN) & (FILE_BB[f] | FILE_BB[kfile]);
                            bool has_wedge = false;
                            Bitboard ew = enemy_wedge;
                            while (ew) {
                                Square psq = pop_lsb(ew);
                                if (relative_rank(~c, psq) >= 3) {
                                    has_wedge = true;
                                    break;
                                }
                            }
                            if (has_wedge) {
                                score += interp(W_KING_LETHAL_FLANK_BATTERY, phase);
                            }
                        }
                    }
                }
            }
        }
    }

    // Shield pin danger (Games 5, 27 refutation):
    // When a friendly pawn shielding the king is pinned to the king by an enemy slider
    // (e.g. g2 pawn pinned to g1 along g-file by Black Queen on g5)
    if (phase < 0.85f) {
        Bitboard enemy_sliders = pos.pieces(~c, QUEEN) | pos.pieces(~c, ROOK) | pos.pieces(~c, BISHOP);
        if (enemy_sliders) {
            for (int f = std::max(0, kfile - 1); f <= std::min(7, kfile + 1); ++f) {
                Bitboard file_pawns = pos.pieces(c, PAWN) & FILE_BB[f];
                while (file_pawns) {
                    Square psq = pop_lsb(file_pawns);
                    int df = std::abs(file_of(psq) - kfile);
                    int dr = std::abs(rank_of(psq) - kr);
                    if (df == 0 || dr == 0 || df == dr) {
                        Bitboard occ_without = pos.all_pieces() ^ square_bb(psq);
                        if ((df == 0 || dr == 0) && (rook_attacks(ksq, occ_without) & (pos.pieces(~c, QUEEN) | pos.pieces(~c, ROOK)))) {
                            score += interp(W_KING_SHIELD_PINNED, phase);
                        } else if (df == dr && (bishop_attacks(ksq, occ_without) & (pos.pieces(~c, QUEEN) | pos.pieces(~c, BISHOP)))) {
                            score += interp(W_KING_SHIELD_PINNED, phase);
                        }
                    }
                }
            }
        }
    }

    // Wedge Harry-Pawn Mating Defense (Run 26 Game 7 refutation):
    // When an enemy pawn has advanced to the 6th rank near the castled king (e.g. h3/f3 vs White on g1,
    // or h6/f6 vs Black on g8) while the enemy Queen is on the board, penalize heavily.
    // In particular, severely punish opening or pushing the friendly g-pawn (e.g. 29. g2g3?? in Game 7),
    // which fatally creates an unprotectable mating square on f3/g2.
    if (castled_pos && phase < 0.85f && pos.pieces(~c, QUEEN)) {
        if (c == WHITE && kfile >= 5) {
            // Kingside castled White king (g1/h1)
            Bitboard enemy_pawns = pos.pieces(BLACK, PAWN);
            bool wedge_h3 = (enemy_pawns & square_bb(SQ_H3));
            bool wedge_f3 = (enemy_pawns & square_bb(SQ_F3));
            if (wedge_h3 || wedge_f3) {
                score += interp(W_KING_WEDGE_PAWN_DANGER, phase);
                // Hole created by pushed or missing g2 pawn:
                if (pos.piece_on(SQ_G2) != make_piece(WHITE, PAWN)) {
                    score += interp(W_KING_WEDGE_SHIELD_HOLE, phase);
                }
            }
        } else if (c == BLACK && kfile >= 5) {
            // Kingside castled Black king (g8/h8)
            Bitboard enemy_pawns = pos.pieces(WHITE, PAWN);
            bool wedge_h6 = (enemy_pawns & square_bb(SQ_H6));
            bool wedge_f6 = (enemy_pawns & square_bb(SQ_F6));
            if (wedge_h6 || wedge_f6) {
                score += interp(W_KING_WEDGE_PAWN_DANGER, phase);
                // Hole created by pushed or missing g7 pawn:
                if (pos.piece_on(SQ_G7) != make_piece(BLACK, PAWN)) {
                    score += interp(W_KING_WEDGE_SHIELD_HOLE, phase);
                }
            }
        }
    }

    // Uncastled center ray (Games 20, 22 refutation):
    // When uncastled king on d/e file faces enemy Rook/Queen along that file
    if (!castled_pos && phase < 0.80f && (kfile == 3 || kfile == 4)) {
        Bitboard enemy_heavy = pos.pieces(~c, ROOK) | pos.pieces(~c, QUEEN);
        Bitboard file_heavy = enemy_heavy & FILE_BB[kfile];
        if (file_heavy) {
            Bitboard occ_without_friendly = pos.all_pieces() & ~pos.pieces(c);
            Bitboard ray_to_king = rook_attacks(ksq, occ_without_friendly) & file_heavy;
            if (ray_to_king) {
                Bitboard my_pawns = pos.pieces(c, PAWN) & FILE_BB[kfile];
                if (!my_pawns) {
                    score += interp(W_KING_CENTER_RAY, phase);
                } else {
                    score += interp(W_KING_CENTER_SEMI_RAY, phase);
                }
            }
        }
    }

    // King Zone Attack Danger (Game 21 refutation):
    // Evaluate tactical convergence of enemy minor/major pieces attacking the king zone
    if (phase < 0.75f) {
        Bitboard king_zone = attacks::king_attacks(ksq);
        Bitboard enemy_attackers = BB_EMPTY;
        Bitboard kz = king_zone;
        int max_attacks_on_sq = 0;

        bool has_mating_square = false;
        while (kz) {
            Square s = pop_lsb(kz);
            Bitboard att = pos.attackers_to(s) & pos.pieces(~c);
            att &= (pos.pieces(~c, KNIGHT) | pos.pieces(~c, BISHOP) | pos.pieces(~c, ROOK) | pos.pieces(~c, QUEEN));
            if (att) {
                enemy_attackers |= att;
                int count = popcount(att);
                if (count > max_attacks_on_sq) {
                    max_attacks_on_sq = count;
                }
                Bitboard def = pos.attackers_to(s) & pos.pieces(c) & ~square_bb(ksq);
                if ((att & pos.pieces(~c, QUEEN)) && count > popcount(def)) {
                    has_mating_square = true;
                }
            }
        }

        int num_attackers = popcount(enemy_attackers);
        if (num_attackers >= 2) {
            Score danger = (num_attackers == 2) ? 20 : ((num_attackers == 3) ? 50 : 90);
            if (enemy_attackers & pos.pieces(~c, QUEEN)) {
                danger = danger * 3 / 2;
            }
            if (max_attacks_on_sq >= 2) {
                danger += 30;
            }
            if (has_mating_square) {
                danger += 280; // Imminent mating threat / infiltration into undefended square adjacent to king
            }
            score -= interp({danger, 0}, phase);

            // Game 49 refutation: When enemy Queen is attacking king zone, penalize friendly Queen
            // being stranded on the far flank (a/b-file vs kingside king or g/h-file vs queenside king)
            Bitboard my_queen = pos.pieces(c, QUEEN);
            if (my_queen && (enemy_attackers & pos.pieces(~c, QUEEN))) {
                Square q_sq = lsb(my_queen);
                int q_file = file_of(q_sq);
                int k_file = file_of(ksq);
                if ((k_file >= 5 && q_file <= 1) || (k_file <= 2 && q_file >= 6)) {
                    score -= interp({40, 0}, phase);
                }
            }
        }

    }

    // Luft (escape square): If king is on back rank and opponent has heavy pieces (rooks/queens),
    // reward having an open flight square on rank 2/7 to eliminate back-rank mating nets.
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

    // Corner mating net penalty:
    // If king is in the corner / rank 1-2 flank, and opponent has a rook/queen cutting off the back rank
    // plus an enemy knight close by (distance <= 2) creating mating nets (e.g. Run 16 Game 5 ...Rh1#),
    // heavily penalize the position so the king flees to safety or neutralizes the net.
    if (enemy_heavy) {
        int r_rel = relative_rank(c, ksq);
        if (r_rel <= 1 && (kfile <= 1 || kfile >= 6)) {
            Bitboard back_rank_bb = (c == WHITE) ? RANK_1_BB : RANK_8_BB;
            if (pos.pieces(~c, ROOK) & back_rank_bb) {
                Bitboard enemy_knights = pos.pieces(~c, KNIGHT);
                while (enemy_knights) {
                    Square nsq = pop_lsb(enemy_knights);
                    if (chebyshev_distance(nsq, ksq) <= 2) {
                        score += interp(W_KING_CORNER_MATING_NET, phase);
                        break;
                    }
                }
            }
        }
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
    // Scaled by the number of undeveloped minors (undeveloped - 1) to completely
    // eradicate premature Queen wanderings (e.g. 2... Qxd5, 3... Qf6, 4... Qb6)
    // that artificially farm Queen mobility while conceding critical development tempos.
    Square queen_home = make_square(3, back_rank);
    Bitboard queens = pos.pieces(c, QUEEN);
    if (queens && !(queens & square_bb(queen_home))) {
        Bitboard minor_homes = (square_bb(make_square(1, back_rank)) |
                                square_bb(make_square(2, back_rank)) |
                                square_bb(make_square(5, back_rank)) |
                                square_bb(make_square(6, back_rank)));
        int undeveloped = popcount(minors & minor_homes);
        if (undeveloped >= 2) {
            score -= interp(W_EARLY_QUEEN_PENALTY, phase) * (undeveloped - 1);

            // Premature Queen excursion into enemy territory while uncastled (Game 8 poisoned pawn refutation):
            // If King is uncastled and Queen has crossed into enemy half, heavily penalize reckless pawn grabs.
            if (!castled_pos) {
                Square qsq = lsb(queens);
                int rel_rank = (c == WHITE) ? rank_of(qsq) : (7 - rank_of(qsq));
                if (rel_rank >= 3) {
                    score -= interp(W_EARLY_QUEEN_PENALTY, phase);
                }
            }
        }
    }

    return score;
}

static Score eval_development(const Position& pos, float phase) {
    return eval_development_side(pos, WHITE, phase)
         - eval_development_side(pos, BLACK, phase);
}

// ── 4.8 Piece Activity ──────────────────────────────────────────────────

static Score eval_piece_activity(const Position& pos, float phase) {
    Score score = 0;

    for (int c = WHITE; c <= BLACK; ++c) {
        Color col = static_cast<Color>(c);
        Color them = ~col;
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

                // Trapped rook on 7th rank: attacked by enemy king with no friendly defenders (Game 21 refutation)
                Bitboard att_sq = pos.attackers_to(sq);
                bool attacked_by_king = (att_sq & pos.pieces(them, KING));
                bool has_friendly_def = (att_sq & pos.pieces(col));
                if (attacked_by_king && !has_friendly_def) {
                    score -= sign * interp(W_TRAPPED_ROOK, phase);
                }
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

        // ── Trapped Bishop Evaluation ──
        // Discourage reckless pawn grabs on flank squares (e.g. Bxa2, Bxh2, Bxa7, Bxh7)
        // that leave the bishop with zero retreat squares when opponent pushes b3/g3/b6/g6.
        Bitboard bishops = pos.pieces(col, BISHOP);
        Bitboard enemy_pawns = pos.pieces(them, PAWN);
        if (col == WHITE) {
            // White Bishop on a7 trapped by Black pawn on b6 (Run 29 Game 47 refutation)
            if ((bishops & square_bb(make_square(0, 6))) && (enemy_pawns & square_bb(make_square(1, 5)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // White Bishop on b8 trapped by Black pawn on c7
            if ((bishops & square_bb(make_square(1, 7))) && (enemy_pawns & square_bb(make_square(2, 6)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // White Bishop on h7 trapped by Black pawn on g6
            if ((bishops & square_bb(make_square(7, 6))) && (enemy_pawns & square_bb(make_square(6, 5)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // White Bishop on g8 trapped by Black pawn on f7
            if ((bishops & square_bb(make_square(6, 7))) && (enemy_pawns & square_bb(make_square(5, 6)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // White Bishop on h4 trapped by Black pawn on g5 (Noah's Ark on kingside)
            if ((bishops & square_bb(make_square(7, 3))) && (enemy_pawns & square_bb(make_square(6, 4)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
        } else {
            // Black Bishop on a2 trapped by White pawn on b3 (Run 29 Game 26 refutation)
            if ((bishops & square_bb(make_square(0, 1))) && (enemy_pawns & square_bb(make_square(1, 2)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // Black Bishop on b1 trapped by White pawn on c2
            if ((bishops & square_bb(make_square(1, 0))) && (enemy_pawns & square_bb(make_square(2, 1)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // Black Bishop on h2 trapped by White pawn on g3
            if ((bishops & square_bb(make_square(7, 1))) && (enemy_pawns & square_bb(make_square(6, 2)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // Black Bishop on g1 trapped by White pawn on f2
            if ((bishops & square_bb(make_square(6, 0))) && (enemy_pawns & square_bb(make_square(5, 1)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
            // Black Bishop on h5 trapped by White pawn on g4 (Run 26 Game 6 refutation)
            if ((bishops & square_bb(make_square(7, 4))) && (enemy_pawns & square_bb(make_square(6, 3)))) {
                score -= sign * interp(W_TRAPPED_BISHOP, phase);
            }
        }

        // ── Trapped / Poisoned Flank Queen Evaluation ──
        // Penalize early Queen expeditions deep into opponent flank pawn territory
        // (b2/a2/g2/h2 for Black, b7/a7/g7/h7 for White) when opponent has active rooks,
        // eliminating both queenside traps (Runs 28/29), Game 30 Qxb2 pin against king on b8,
        // and kingside Qg4/Qxg7 traps (Run 30 Game 3).
        if (phase < 0.70f) {
            Bitboard queens = pos.pieces(col, QUEEN);
            Bitboard enemy_rooks = pos.pieces(them, ROOK);
            Square my_ksq = pos.king_square(col);
            int my_kf = file_of(my_ksq);

            if (col == WHITE) {
                // Queenside flank & corner (b7, a7, b8, a8, b6, a6)
                bool queen_qs = (queens & (square_bb(make_square(1, 6)) | square_bb(make_square(0, 6)) |
                                           square_bb(make_square(1, 7)) | square_bb(make_square(0, 7)) |
                                           square_bb(make_square(1, 5)) | square_bb(make_square(0, 5))));
                bool enemy_rook_qs = (enemy_rooks & (FILE_BB[0] | FILE_BB[1] | FILE_BB[2] | FILE_BB[3]));
                // Kingside flank & corner (g7, h7, g8, h8)
                bool queen_ks = (queens & (square_bb(make_square(6, 6)) | square_bb(make_square(7, 6)) |
                                           square_bb(make_square(6, 7)) | square_bb(make_square(7, 7))));
                bool enemy_rook_ks = (enemy_rooks & (FILE_BB[4] | FILE_BB[5] | FILE_BB[6] | FILE_BB[7]));
                if (queen_qs && enemy_rook_qs) {
                    score -= sign * interp(W_TRAPPED_QUEEN, phase);
                    if (my_kf <= 2) score -= sign * interp({60, 20}, phase);
                }
                if (queen_ks && enemy_rook_ks) {
                    score -= sign * interp(W_TRAPPED_QUEEN, phase);
                    if (my_kf >= 5) score -= sign * interp({60, 20}, phase);
                }
                // Game 23 & Game 47 refutation: White queen infiltrating into enemy corner (a8/b8 or g8/h8)
                // where minor pieces trap it, even if enemy rooks have moved
                if (queens & (square_bb(SQ_A8) | square_bb(SQ_B8) | square_bb(SQ_G8) | square_bb(SQ_H8))) {
                    score -= sign * interp({350, 50}, phase);
                }
            } else {
                // Queenside flank & corner (b2, a2, b1, a1, b3, a3) — Game 44 Qxa1 and Game 30 Qxb2 refutation
                bool queen_qs = (queens & (square_bb(make_square(1, 1)) | square_bb(make_square(0, 1)) |
                                           square_bb(make_square(1, 0)) | square_bb(make_square(0, 0)) |
                                           square_bb(make_square(1, 2)) | square_bb(make_square(0, 2))));
                bool enemy_rook_qs = (enemy_rooks & (FILE_BB[0] | FILE_BB[1] | FILE_BB[2] | FILE_BB[3]));
                // Kingside flank & corner (g2, h2, g1, h1)
                bool queen_ks = (queens & (square_bb(make_square(6, 1)) | square_bb(make_square(7, 1)) |
                                           square_bb(make_square(6, 0)) | square_bb(make_square(7, 0))));
                bool enemy_rook_ks = (enemy_rooks & (FILE_BB[4] | FILE_BB[5] | FILE_BB[6] | FILE_BB[7]));
                if (queen_qs && enemy_rook_qs) {
                    score -= sign * interp(W_TRAPPED_QUEEN, phase);
                    if (my_kf <= 2) score -= sign * interp({60, 20}, phase);
                }
                if (queen_ks && enemy_rook_ks) {
                    score -= sign * interp(W_TRAPPED_QUEEN, phase);
                    if (my_kf >= 5) score -= sign * interp({60, 20}, phase);
                }
                // Black queen infiltrating into White's home corner (a1/b1 or g1/h1) — Game 34 & Game 44 refutation
                if (queens & (square_bb(SQ_A1) | square_bb(SQ_B1) | square_bb(SQ_G1) | square_bb(SQ_H1))) {
                    score -= sign * interp({350, 50}, phase);
                }
            }
        }

        // ── Queen X-Ray / Discovered Attack Penalty ──
        // Penalize friendly Queen aligned with enemy Rook (along open files/ranks) or enemy Bishop (along diagonals)
        // with exactly 1 intervening piece (discovered attack / discovery check danger, Game 36 refutation).
        // Restrict strictly to lines with NO intervening pawns (open/semi-open) to avoid penalizing closed structures.
        if (phase < 0.75f) {
            Bitboard my_queens = pos.pieces(col, QUEEN);
            Bitboard enemy_rooks = pos.pieces(them, ROOK);
            Bitboard enemy_bishops = pos.pieces(them, BISHOP);
            Bitboard occ = pos.all_pieces();

            while (my_queens) {
                Square qsq = pop_lsb(my_queens);
                int qf = file_of(qsq), qr = rank_of(qsq);

                // Rook alignment
                Bitboard rooks_file_rank = enemy_rooks & (FILE_BB[qf] | RANK_BB[qr]);
                while (rooks_file_rank) {
                    Square rsq = pop_lsb(rooks_file_rank);
                    int rf = file_of(rsq), rr = rank_of(rsq);
                    int blockers = 0;
                    Square inter_sq = SQ_NONE;
                    bool has_pawn = false;
                    if (qf == rf) {
                        int min_r = std::min(qr, rr);
                        int max_r = std::max(qr, rr);
                        for (int r = min_r + 1; r < max_r; ++r) {
                            Square s = make_square(qf, r);
                            if (occ & square_bb(s)) {
                                blockers++;
                                inter_sq = s;
                                if (piece_type(pos.piece_on(s)) == PAWN) {
                                    has_pawn = true;
                                }
                            }
                        }
                    } else {
                        int min_f = std::min(qf, rf);
                        int max_f = std::max(qf, rf);
                        for (int f = min_f + 1; f < max_f; ++f) {
                            Square s = make_square(f, qr);
                            if (occ & square_bb(s)) {
                                blockers++;
                                inter_sq = s;
                                if (piece_type(pos.piece_on(s)) == PAWN) {
                                    has_pawn = true;
                                }
                            }
                        }
                    }
                    if (blockers == 1 && !has_pawn) {
                        Score xpen = 50;
                        if (inter_sq != SQ_NONE && piece_color(pos.piece_on(inter_sq)) == them) {
                            xpen = 120; // Enemy piece can move with tempo / discovered check on Queen!
                        }
                        score -= sign * interp({xpen, 20}, phase);
                    }
                }

                // Bishop alignment
                Bitboard bishops_diag = enemy_bishops;
                while (bishops_diag) {
                    Square bsq = pop_lsb(bishops_diag);
                    int bf = file_of(bsq), br = rank_of(bsq);
                    if (std::abs(qf - bf) == std::abs(qr - br)) {
                        int df = (bf > qf) ? 1 : -1;
                        int dr = (br > qr) ? 1 : -1;
                        int f = qf + df, r = qr + dr;
                        int blockers = 0;
                        Square inter_sq = SQ_NONE;
                        bool has_pawn = false;
                        while (f != bf && r != br) {
                            Square s = make_square(f, r);
                            if (occ & square_bb(s)) {
                                blockers++;
                                inter_sq = s;
                                if (piece_type(pos.piece_on(s)) == PAWN) {
                                    has_pawn = true;
                                }
                            }
                            f += df;
                            r += dr;
                        }
                        if (blockers == 1 && !has_pawn) {
                            Score xpen = 45;
                            if (inter_sq != SQ_NONE && piece_color(pos.piece_on(inter_sq)) == them) {
                                xpen = 110; // Enemy piece can move with discovered check/attack!
                            }
                            score -= sign * interp({xpen, 20}, phase);
                        }
                    }
                }
            }
        }

        Bitboard enemy_pawn_attacks = pawn_attacks_bb(them, pos.pieces(them, PAWN));
        Bitboard occ = pos.all_pieces();

        // ── Trapped Corner Knight Evaluation ──
        // Discourage grabbing deep flank pawns/rooks on corner squares (e.g. Nxa1, Nxh1, Nxa8, Nxh8)
        // when both forward exit squares are guarded by enemy pawns or occupied (Game 44 refutation).
        Bitboard my_knights = pos.pieces(col, KNIGHT);
        if (col == BLACK) {
            // Black knight on a1 (exit squares: b3, c2)
            if (my_knights & square_bb(SQ_A1)) {
                bool b3_blocked = (enemy_pawn_attacks & square_bb(SQ_B3)) || (occ & square_bb(SQ_B3));
                bool c2_blocked = (enemy_pawn_attacks & square_bb(SQ_C2)) || (occ & square_bb(SQ_C2));
                if (b3_blocked && c2_blocked) {
                    score -= sign * interp({180, 180}, phase);
                }
            }
            // Black knight on a2 (exit squares: b4, c3, c1) (Game 5 mirror refutation)
            if (my_knights & square_bb(SQ_A2)) {
                bool c3_blocked = (enemy_pawn_attacks & square_bb(SQ_C3)) || (occ & square_bb(SQ_C3));
                bool b4_blocked = (enemy_pawn_attacks & square_bb(SQ_B4)) || (occ & square_bb(SQ_B4));
                if (c3_blocked && b4_blocked) {
                    score -= sign * interp({200, 200}, phase);
                }
            }
            // Black knight on h1 (exit squares: g3, f2)
            if (my_knights & square_bb(SQ_H1)) {
                bool g3_blocked = (enemy_pawn_attacks & square_bb(SQ_G3)) || (occ & square_bb(SQ_G3));
                bool f2_blocked = (enemy_pawn_attacks & square_bb(SQ_F2)) || (occ & square_bb(SQ_F2));
                if (g3_blocked && f2_blocked) {
                    score -= sign * interp({180, 180}, phase);
                }
            }
        } else {
            // White knight on a8 (exit squares: b6, c7)
            if (my_knights & square_bb(SQ_A8)) {
                bool b6_blocked = (enemy_pawn_attacks & square_bb(SQ_B6)) || (occ & square_bb(SQ_B6));
                bool c7_blocked = (enemy_pawn_attacks & square_bb(SQ_C7)) || (occ & square_bb(SQ_C7));
                if (b6_blocked && c7_blocked) {
                    score -= sign * interp({180, 180}, phase);
                }
            }
            // White knight on a7 (exit squares: b5, c6, c8) (Game 5 10.Nxa7? refutation)
            if (my_knights & square_bb(SQ_A7)) {
                bool c6_blocked = (enemy_pawn_attacks & square_bb(SQ_C6)) || (occ & square_bb(SQ_C6));
                bool b5_blocked = (enemy_pawn_attacks & square_bb(SQ_B5)) || (occ & square_bb(SQ_B5));
                if (c6_blocked && b5_blocked) {
                    score -= sign * interp({200, 200}, phase);
                }
            }
            // White knight on h8 (exit squares: g6, f7)
            if (my_knights & square_bb(SQ_H8)) {
                bool g6_blocked = (enemy_pawn_attacks & square_bb(SQ_G6)) || (occ & square_bb(SQ_G6));
                bool f7_blocked = (enemy_pawn_attacks & square_bb(SQ_F7)) || (occ & square_bb(SQ_F7));
                if (g6_blocked && f7_blocked) {
                    score -= sign * interp({180, 180}, phase);
                }
            }
        }

        // ── Pinned Piece Under Pawn Attack Penalty ──
        // When a friendly piece is pinned to the king along a line/diagonal and attacked by an enemy pawn,
        // it cannot escape and is under imminent capture (Game 50 11.d5 vs Nc6 pinned by Ba4 refutation).
        Square my_ksq = pos.king_square(col);
        Bitboard enemy_snipers = (pos.pieces(them, BISHOP) | pos.pieces(them, QUEEN) | pos.pieces(them, ROOK));
        Bitboard my_non_kings = pos.pieces(col) & ~square_bb(my_ksq);

        Bitboard pinned_attacked_candidates = my_non_kings & enemy_pawn_attacks;
        while (pinned_attacked_candidates) {
            Square psq = pop_lsb(pinned_attacked_candidates);
            int kf = file_of(my_ksq), kr = rank_of(my_ksq);
            int pf = file_of(psq), pr = rank_of(psq);

            int df = 0, dr = 0;
            if (kf == pf) { dr = (pr > kr) ? 1 : -1; }
            else if (kr == pr) { df = (pf > kf) ? 1 : -1; }
            else if (std::abs(kf - pf) == std::abs(kr - pr)) {
                df = (pf > kf) ? 1 : -1;
                dr = (pr > kr) ? 1 : -1;
            }

            if (df != 0 || dr != 0) {
                // Check if psq is the only piece between ksq and an enemy sniper along (df, dr)
                int f = kf + df, r = kr + dr;
                bool clear_to_p = true;
                while (f != pf || r != pr) {
                    if (pos.all_pieces() & square_bb(make_square(f, r))) {
                        clear_to_p = false;
                        break;
                    }
                    f += df; r += dr;
                }
                if (clear_to_p) {
                    // Check past psq for an enemy sniper
                    f = pf + df; r = pr + dr;
                    while (f >= 0 && f <= 7 && r >= 0 && r <= 7) {
                        Square test_sq = make_square(f, r);
                        if (pos.all_pieces() & square_bb(test_sq)) {
                            if (enemy_snipers & square_bb(test_sq)) {
                                Piece pc = pos.piece_on(test_sq);
                                PieceType pt = piece_type(pc);
                                bool diagonal = (df != 0 && dr != 0);
                                if ((diagonal && (pt == BISHOP || pt == QUEEN)) ||
                                    (!diagonal && (pt == ROOK || pt == QUEEN))) {
                                    score -= sign * interp({220, 180}, phase);
                                }
                            }
                            break;
                        }
                        f += df; r += dr;
                    }
                }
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

                // Connected / tandem passed pawns (deadly in endgames when advanced)
                if (rel_r >= 2) {
                    Bitboard adjacent_files = BB_EMPTY;
                    if (f > 0) adjacent_files |= FILE_BB[f - 1];
                    if (f < 7) adjacent_files |= FILE_BB[f + 1];
                    if (pawns & adjacent_files) {
                        Bitboard tandem_mask = adjacent_files & (RANK_BB[r] | (col == WHITE ? (r > 0 ? RANK_BB[r - 1] : BB_EMPTY) : (r < 7 ? RANK_BB[r + 1] : BB_EMPTY)));
                        if (pawns & tandem_mask) {
                            base += interp(W_PASSED_CONNECTED, phase);
                        }
                    }
                }

                // Blockaded passed pawn penalty (enemy piece sitting directly on stop square)
                int stop_sq_idx = (col == WHITE) ? (sq + 8) : (sq - 8);
                if (stop_sq_idx >= 0 && stop_sq_idx < 64) {
                    Square stop_sq = static_cast<Square>(stop_sq_idx);
                    Piece blocker = pos.piece_on(stop_sq);
                    if (blocker != NO_PIECE && piece_color(blocker) == them) {
                        base += interp(W_PASSED_BLOCKADED, phase);
                    }
                }

                // Free path to promotion (unobstructed file ahead for advanced pawns)
                if (rel_r >= 3) {
                    Bitboard file_ahead_mask = BB_EMPTY;
                    if (col == WHITE) {
                        for (int rr = r + 1; rr < 8; ++rr) file_ahead_mask |= FILE_BB[f] & RANK_BB[rr];
                    } else {
                        for (int rr = r - 1; rr >= 0; --rr) file_ahead_mask |= FILE_BB[f] & RANK_BB[rr];
                    }
                    if (!(pos.all_pieces() & file_ahead_mask)) {
                        base += interp(W_PASSED_FREE_PATH, phase);
                    }
                }

                // King distance & escort bonuses apply to advanced passed pawns (rank 4+)
                if (rel_r >= 3) {
                    Square enemy_king = pos.king_square(them);
                    int king_dist = chebyshev_distance(sq, enemy_king);
                    base += interp(W_PASSED_KING_DIST, phase) * std::max(0, king_dist - 1);

                    Square own_king = pos.king_square(col);
                    int own_dist = chebyshev_distance(sq, own_king);
                    base += interp(W_PASSED_OWN_KING_DIST, phase) * (7 - own_dist);

                    // Tarrasch Rule (Tier 3 IM endgame technique):
                    // Rook behind advanced passed pawn supports its advance; enemy rook behind passed pawn restrains it
                    Bitboard own_rooks = pos.pieces(col, ROOK) & FILE_BB[f];
                    while (own_rooks) {
                        Square rsq = pop_lsb(own_rooks);
                        if (relative_rank(col, rsq) < rel_r) {
                            base += interp(W_ROOK_BEHIND_PASSED, phase);
                        }
                    }
                    Bitboard enemy_rooks = pos.pieces(them, ROOK) & FILE_BB[f];
                    while (enemy_rooks) {
                        Square rsq = pop_lsb(enemy_rooks);
                        if (relative_rank(col, rsq) < rel_r) {
                            base += interp(W_ROOK_BLOCKS_PASSED, phase);
                        }
                    }

                    // ── Decoy Anchor & Unescorted 7th-Rank Pawn Heuristic ──
                    if (rel_r >= 5) {
                        Square promo_sq = make_square(f, (col == WHITE) ? 7 : 0);
                        int enemy_promo_dist = chebyshev_distance(promo_sq, enemy_king);
                        int own_promo_dist = chebyshev_distance(promo_sq, own_king);

                        // If enemy king is forced to stay within distance 2 of promo square to contain pawn:
                        if (enemy_promo_dist <= 2) {
                            base += interp(W_PASSED_DECOY_ANCHOR, phase);
                        }

                        // If on 7th rank (1 square from queen), unescorted pawns cannot safely queen alone.
                        // Penalize each square the friendly king is away from escorting distance (dist > 2)
                        if (rel_r == 6 && own_promo_dist > 2) {
                            base -= interp(W_PASSED_UNESCORTED_PENALTY, phase) * (own_promo_dist - 2);
                        }
                    }
                }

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
    // Both sides must not have equal material (e.g. K vs K is a dead draw)
    if (std::abs(mat) < piece_value(PAWN)) {
        return SCORE_ZERO;
    }

    Color win_c = (mat > 0) ? WHITE : BLACK;
    Color lose_c = ~win_c;

    bool is_lone_king = (popcount(pos.pieces(lose_c)) == 1);

    // Only active in late endgame (phase >= 0.65f) or against a lone king with material advantage
    if (!is_lone_king && phase < 0.65f) {
        return SCORE_ZERO;
    }

    // Mop-up cornering drives the defending king to the edge/corner.
    // If the defending side still has pawns, only apply mop-up if the winning side has decisive advantage (>= 400 cp)
    if (!is_lone_king && pos.pieces(lose_c, PAWN) && std::abs(mat) < 400) {
        return SCORE_ZERO;
    }

    Square win_k = pos.king_square(win_c);
    Square lose_k = pos.king_square(lose_c);

    // 1. Pushing defending king to the edge/corners
    int corner = center_distance(lose_k); // 0 (center) to 6 (corners)

    // 2. Closing distance between attacking king and defending king
    int dist = chebyshev_distance(win_k, lose_k); // 1 to 7

    // Decisive lone king bonuses (Game 2 K+Q vs K checkmate guarantee):
    // Steepen proximity gradient so friendly king marches relentlessly toward enemy king.
    Score corner_bonus = is_lone_king ? 80 : MOP_UP_CORNER_BONUS;
    Score prox_bonus   = is_lone_king ? 120 : MOP_UP_PROXIMITY_BONUS;

    Score mop_up = static_cast<Score>(corner * corner_bonus + (7 - dist) * prox_bonus);

    if (!is_lone_king) {
        // Scale linearly as more non-pawn material is traded off
        float eg_weight = (phase - 0.65f) / 0.35f;
        mop_up = static_cast<Score>(mop_up * eg_weight);
    }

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
    score += eval_passed_pawns(pos, phase);   // §11
    score += eval_mop_up(pos, phase, mat);    // §12 Mop-up endgame cornering

    // Convert to side-to-move perspective (docs/12 §8)
    return (pos.side_to_move() == WHITE) ? score : -score;
}

} // namespace chess
