// ============================================================================
// uci.cpp — Universal Chess Interface (UCI) implementation
// ============================================================================

#include "uci/uci.hpp"
#include "board/movegen.hpp"
#include "search/tt.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

namespace chess {

// ── Coordinate and UCI Move Format (docs/16 §8) ─────────────────────────────

Square parse_square(const std::string& str) {
    if (str.size() < 2) return SQ_NONE;
    int f = str[0] - 'a';
    int r = str[1] - '1';
    if (f < 0 || f > 7 || r < 0 || r > 7) return SQ_NONE;
    return make_square(f, r);
}

std::string move_to_uci(Move m) {
    if (m.is_none()) return "0000";
    std::string s = square_to_string(m.from()) + square_to_string(m.to());
    if (m.is_promotion()) {
        switch (m.promotion_piece_type()) {
            case KNIGHT: s += 'n'; break;
            case BISHOP: s += 'b'; break;
            case ROOK:   s += 'r'; break;
            case QUEEN:  s += 'q'; break;
            default:     s += 'q'; break;
        }
    }
    return s;
}

Move parse_uci_move(Position& pos, const std::string& uci_str) {
    if (uci_str.size() < 4) return Move::none();
    Square from = parse_square(uci_str.substr(0, 2));
    Square to = parse_square(uci_str.substr(2, 2));
    if (from == SQ_NONE || to == SQ_NONE) return Move::none();

    PieceType promo = NO_PIECE_TYPE;
    if (uci_str.size() >= 5) {
        char p = static_cast<char>(std::tolower(uci_str[4]));
        if (p == 'q') promo = QUEEN;
        else if (p == 'r') promo = ROOK;
        else if (p == 'b') promo = BISHOP;
        else if (p == 'n') promo = KNIGHT;
    }

    MoveList legal_moves;
    generate_legal_moves(pos, legal_moves);

    for (Move m : legal_moves) {
        if (m.from() == from && m.to() == to) {
            if (m.is_promotion()) {
                if (m.promotion_piece_type() == promo) return m;
            } else {
                return m;
            }
        }
    }
    return Move::none();
}

// ── UCIEngine Implementation ────────────────────────────────────────────────

UCIEngine::UCIEngine(std::ostream& out) : out_(out) {
    pos_.set_fen(START_FEN);
}

void UCIEngine::run(std::istream& in) {
    std::string line;
    while (std::getline(in, line)) {
        if (!process_command(line)) {
            break;
        }
    }
}

bool UCIEngine::process_command(const std::string& line) {
    std::istringstream ss(line);
    std::string cmd;
    if (!(ss >> cmd)) return true; // empty line

    if (cmd == "uci") {
        handle_uci();
    } else if (cmd == "isready") {
        handle_isready();
    } else if (cmd == "ucinewgame") {
        handle_ucinewgame();
    } else if (cmd == "setoption") {
        handle_setoption(ss);
    } else if (cmd == "position") {
        handle_position(ss);
    } else if (cmd == "go") {
        handle_go(ss);
    } else if (cmd == "stop") {
        // Handled within search timeout or return
    } else if (cmd == "quit") {
        return false;
    } else if (cmd == "d" || cmd == "display") {
        handle_display();
    }

    return true;
}

void UCIEngine::handle_uci() {
#ifndef ENGINE_NAME
#define ENGINE_NAME "ChessBot"
#endif
    out_ << "id name " << ENGINE_NAME << "\n";
    out_ << "id author DeepMind Pair\n";
    out_ << "option name Hash type spin default 16 min 1 max 1024\n";
    out_ << "option name Threads type spin default 1 min 1 max 2\n";
    out_ << "uciok\n";
    out_.flush();
}

void UCIEngine::handle_isready() {
    out_ << "readyok\n";
    out_.flush();
}

void UCIEngine::handle_ucinewgame() {
    clear_tt();
    pos_.set_fen(START_FEN);
}

void UCIEngine::handle_setoption(std::istringstream& ss) {
    std::string name_keyword, opt_name, val_keyword;
    int val = 0;
    if (ss >> name_keyword >> opt_name >> val_keyword >> val) {
        if (opt_name == "Hash" && val >= 1 && val <= 1024) {
            set_tt_size_mb(static_cast<size_t>(val));
        } else if (opt_name == "Threads") {
            // Hardware thermal/CPU safety threshold: strictly clamp between 1 and 2
            threads_ = std::clamp(val, 1, 2);
        }
    }
}

void UCIEngine::handle_position(std::istringstream& ss) {
    std::string type;
    if (!(ss >> type)) return;

    std::string next_tok;

    if (type == "startpos") {
        pos_.set_fen(START_FEN);
        ss >> next_tok;
    } else if (type == "fen") {
        std::string fen;
        // Standard FEN has 6 space-separated fields
        for (int i = 0; i < 6; ++i) {
            std::string part;
            if (ss >> part) {
                if (part == "moves") {
                    next_tok = "moves";
                    break;
                }
                if (!fen.empty()) fen += " ";
                fen += part;
            }
        }
        if (!fen.empty()) {
            pos_.set_fen(fen);
        }
        if (next_tok != "moves") {
            ss >> next_tok;
        }
    }

    // Apply moves list if present
    if (next_tok == "moves") {
        std::string move_str;
        while (ss >> move_str) {
            Move m = parse_uci_move(pos_, move_str);
            if (!m.is_none()) {
                pos_.make_move(m);
            }
        }
    }
}

void UCIEngine::handle_go(std::istringstream& ss) {
    SearchLimits limits;
    std::string token;

    int depth = 0;
    int movetime = 0;
    int wtime = 0, btime = 0;
    int winc = 0, binc = 0;
    int64_t nodes = 0;
    int movestogo = 0;

    while (ss >> token) {
        if (token == "depth") {
            ss >> depth;
        } else if (token == "movetime") {
            ss >> movetime;
        } else if (token == "wtime") {
            ss >> wtime;
        } else if (token == "btime") {
            ss >> btime;
        } else if (token == "winc") {
            ss >> winc;
        } else if (token == "binc") {
            ss >> binc;
        } else if (token == "movestogo") {
            ss >> movestogo;
        } else if (token == "nodes") {
            ss >> nodes;
        } else if (token == "infinite") {
            depth = 64;
        }
    }

    if (depth > 0) limits.max_depth = depth;
    if (nodes > 0) limits.max_nodes = nodes;

    // Time budget allocation (docs/16 §11–§14)
    if (movetime > 0) {
        limits.move_time_ms = movetime;
        limits.soft_time_ms = movetime * 4 / 5;
        limits.hard_time_ms = movetime;
    } else if (wtime > 0 || btime > 0) {
        int time_left = (pos_.side_to_move() == WHITE) ? wtime : btime;
        int inc = (pos_.side_to_move() == WHITE) ? winc : binc;
        int moves_left = (movestogo > 0) ? std::min(movestogo, 50) : 35;

        int target = 0;
        // ── Phase-Aware Clock Management for Increment & Sudden Death ──
        // In the opening phase (first 10 moves) in increment games:
        // Do NOT burn large slices of base time on standard development.
        // Bank time so the clock increases or stays full for the middlegame/endgame.
        if (pos_.fullmove_number() <= 10 && inc > 0 && movestogo == 0) {
            // Target roughly 75% of increment + tiny fraction of clock
            target = (time_left / 60) + (inc * 3 / 4);
            int opening_cap = std::min(2500, std::max(600, inc));
            if (target > opening_cap) target = opening_cap;
        } else {
            // Middlegame / Endgame: allocate smoothly based on remaining moves
            target = (time_left / moves_left) + (inc * 4 / 5);
            int max_cap = std::max(2500, time_left / 8);
            if (target > max_cap) target = max_cap;
        }

        // Safety cushion against lag and timeout (reserve at least 80ms)
        int max_allowed = std::max(10, time_left - 80);
        if (target > max_allowed) target = max_allowed;
        if (target < 5) target = 5;
        limits.move_time_ms = target;
        limits.soft_time_ms = target;
        limits.hard_time_ms = std::min(max_allowed, std::max(target + 50, target * 14 / 10));
    } else if (depth == 0 && nodes == 0) {
        // Default search depth if no limits specified
        limits.max_depth = 6;
    }

    // Streaming UCI info callback per completed iteration (docs/16 §2)
    limits.info_callback = [this](int d, Score s, uint64_t n, int64_t t, const std::vector<Move>& pv) {
        out_ << "info depth " << d << " ";
        if (is_mate_score(s)) {
            int moves_to_mate = (s > 0) ? (SCORE_MATE - s + 1) / 2 : -(SCORE_MATE + s + 1) / 2;
            out_ << "score mate " << moves_to_mate << " ";
        } else {
            out_ << "score cp " << s << " ";
        }
        out_ << "nodes " << n << " time " << t << " ";
        uint64_t nps = t > 0 ? (n * 1000) / t : n * 1000;
        out_ << "nps " << nps << " pv";
        for (Move m : pv) {
            out_ << " " << move_to_uci(m);
        }
        out_ << "\n";
        out_.flush();
    };

    // Instant forced move optimization: if only 1 legal move, play it immediately (0ms)
    MoveList legals;
    generate_legal_moves(pos_, legals);
    if (legals.size() == 1) {
        out_ << "bestmove " << move_to_uci(legals[0]) << "\n";
        out_.flush();
        return;
    }

    SearchResult result = search(pos_, limits);

    out_ << "bestmove " << move_to_uci(result.best_move) << "\n";
    out_.flush();
}

void UCIEngine::handle_display() {
    pos_.print(out_);
    out_ << "FEN: " << pos_.to_fen() << "\n";
    out_.flush();
}

} // namespace chess
