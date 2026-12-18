#!/usr/bin/env python3
"""
web_dashboard.py — Real-Time Web Statistical & Interactive Board Dashboard for Rookie (Level 6).

Runs a standalone, zero-dependency local web server at http://localhost:8080.
Provides:
  - Interactive 8x8 vector SVG chessboard with live position stepping and board flip.
  - Client-side chess engine simulating moves, captures, castling, en passant, promotions, and check.
  - Captured material trays with real-time piece advantage differential.
  - Search depth iterations breakdown table (depth, score, nodes, time, NPS, PV).
  - Real-time advantage gauge and interactive turn-by-turn eval trajectory chart.
  - Cognitive move explainability cards ("Why Rookie Played This Move").
  - Tactical blunder radar, accuracy meter, and critical moments tracker.
  - Dual digital chess clocks with active turn indicators and time health alerts.
  - Lifetime career ledger, opening repertoire distribution, and past game replay.

Usage:
    python3 analytics/web_dashboard.py
    python3 analytics/web_dashboard.py --port 8080
"""

import os
import sys
import re
import json
import time
import socket
import logging
import argparse
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse, parse_qs
import urllib.request

# Setup paths (resolve realpath so symlinked analytics directories resolve to the actual project root)
SCRIPT_DIR = os.path.dirname(os.path.realpath(__file__))
PROJECT_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, ".."))
if PROJECT_ROOT not in sys.path:
    sys.path.insert(0, PROJECT_ROOT)

logging.basicConfig(level=logging.INFO, format="%(asctime)s [%(levelname)s] WebDashboard: %(message)s")
logger = logging.getLogger("WebDashboard")

LIVE_JSON_PATH = os.path.join(SCRIPT_DIR, "data", "live_game.json")
CAREER_LEDGER_PATH = os.path.join(SCRIPT_DIR, "data", "career_ledger.jsonl")
REPORTS_DIR = os.path.join(SCRIPT_DIR, "reports")


def get_token() -> str:
    """Find Lichess token from env or .env files."""
    token = os.environ.get("LICHESS_TOKEN", "")
    if token:
        return token
    candidates = [
        os.path.join(PROJECT_ROOT, ".env"),
        os.path.join(PROJECT_ROOT, "deployment", ".env"),
        os.path.join(os.getcwd(), ".env"),
        os.path.join(os.getcwd(), "chess bot", ".env"),
        os.path.join(os.path.expanduser("~"), "aiml", "chess bot", ".env"),
        ".env",
    ]
    for p in candidates:
        if os.path.isfile(p):
            try:
                with open(p, "r", encoding="utf-8") as f:
                    for line in f:
                        line = line.strip()
                        if line and not line.startswith("#") and "=" in line:
                            k, v = line.split("=", 1)
                            if k.strip() == "LICHESS_TOKEN":
                                val = v.strip().strip("'\"")
                                if val:
                                    return val
            except Exception:
                pass
    return ""


def parse_pgn_file(file_path: str) -> dict:
    """Parse a PGN file into headers, structured move entries, and evals."""
    if not os.path.isfile(file_path):
        return {}
    try:
        with open(file_path, "r", encoding="utf-8") as f:
            text = f.read()

        headers = dict(re.findall(r'\[(\w+)\s+\"([^\"]+)\"\]', text))
        body = re.sub(r'^\s*\[\w+\s+\"[^\"]*\"\]\s*', '', text, flags=re.MULTILINE)
        tokens = re.findall(r'\{[^}]*\}|[^\s{}]+', body)

        moves_data = []
        i = 0
        while i < len(tokens):
            tok = tokens[i]
            i += 1
            if tok.startswith('{') or re.match(r'^\d+\.+$', tok) or tok in ('1-0', '0-1', '1/2-1/2', '*'):
                continue
            eval_str = None
            clk_str = None
            if i < len(tokens) and tokens[i].startswith('{'):
                comment = tokens[i]
                i += 1
                m_ev = re.search(r'\[%eval\s+([^\]]+)\]', comment)
                if m_ev:
                    eval_str = m_ev.group(1)
                m_clk = re.search(r'\[%clk\s+([^\]]+)\]', comment)
                if m_clk:
                    clk_str = m_clk.group(1)
            clean_uci = tok.rstrip('+#')
            moves_data.append({
                'move': tok,
                'uci': clean_uci,
                'eval': eval_str,
                'clock': clk_str
            })

        return {
            "headers": headers,
            "moves": [m['uci'] for m in moves_data],
            "moves_data": moves_data,
            "total_plies": len(moves_data)
        }
    except Exception as e:
        logger.debug(f"Error parsing PGN {file_path}: {e}")
        return {}


def parse_md_report(file_path: str) -> dict:
    """Extract summary metrics from post-game Markdown report."""
    if not os.path.isfile(file_path):
        return {}
    try:
        with open(file_path, "r", encoding="utf-8") as f:
            content = f.read()

        res = {}
        m_acc = re.search(r'Accuracy\*\*:\s*\*\*([\d\.]+)%\*\*\s*\|\s*\*\*ACPL\*\*:\s*\*\*([\d\.]+)\s*cp\*\*', content)
        if m_acc:
            res["accuracy_pct"] = float(m_acc.group(1))
            res["acpl"] = float(m_acc.group(2))

        # Move qualities
        qualities = {}
        for cat in ["Best Move", "Excellent", "Good", "Inaccuracy", "Mistake", "Blunder"]:
            m_q = re.search(rf'\|\s*{cat}\s*\|\s*[^|]+\|\s*(\d+)\s*\|', content)
            if m_q:
                key = cat.lower().replace(" move", "")
                qualities[key] = int(m_q.group(1))
        res["quality_counts"] = qualities

        # Phase ACPL
        phases = {}
        for ph in ["Opening", "Middlegame", "Endgame"]:
            m_ph = re.search(rf'\|\s*\*\*{ph}\*\*\s*\|\s*[^|]+\|\s*[^|]+\|\s*[^|]+\|\s*[^|]+\|\s*[^|]+\|\s*([\d\.]+)\s*\|', content)
            if m_ph:
                phases[ph.lower()] = float(m_ph.group(1))
        res["phase_acpl"] = phases
        return res
    except Exception as e:
        logger.debug(f"Error parsing MD report {file_path}: {e}")
        return {}


def get_game_data(game_id: str) -> dict:
    """Load full structured game data for any game ID."""
    pgn_path = os.path.join(REPORTS_DIR, f"game_{game_id}.pgn")
    md_path = os.path.join(REPORTS_DIR, f"game_{game_id}.md")

    if not os.path.isfile(pgn_path):
        return {}

    pgn_info = parse_pgn_file(pgn_path)
    md_info = parse_md_report(md_path)
    headers = pgn_info.get("headers", {})

    white_player = headers.get("White", "Unknown")
    black_player = headers.get("Black", "Unknown")
    rookie_color = "black" if "Rooky" in black_player or "Rookie" in black_player else "white"
    opponent = white_player if rookie_color == "black" else black_player

    # Build eval history
    eval_history = []
    for m in pgn_info.get("moves_data", []):
        ev_str = m.get("eval")
        if ev_str:
            if ev_str.startswith("#"):
                try:
                    mate_val = int(ev_str[1:])
                    val = (30000 - mate_val * 100) if mate_val > 0 else (-30000 - mate_val * 100)
                    eval_history.append(val)
                except Exception:
                    eval_history.append(0)
            else:
                try:
                    eval_history.append(int(float(ev_str) * 100))
                except Exception:
                    eval_history.append(0)
        else:
            eval_history.append(eval_history[-1] if eval_history else 0)

    last_score = eval_history[-1] if eval_history else 0
    moves = pgn_info.get("moves", [])

    return {
        "game_id": game_id,
        "status": f"COMPLETED ({headers.get('Result', '')})",
        "result": headers.get("Result", ""),
        "opponent": opponent,
        "white_player": white_player,
        "black_player": black_player,
        "rookie_color": rookie_color,
        "time_control": headers.get("TimeControl", ""),
        "ply": len(moves),
        "moves": moves,
        "moves_data": pgn_info.get("moves_data", []),
        "bestmove": moves[-1] if moves else "—",
        "depth": 14,
        "score_cp": last_score,
        "is_mate": abs(last_score) > 20000,
        "mate_in": 1 if abs(last_score) > 20000 else 0,
        "intent": "TACTICAL" if abs(last_score) > 300 else "POSITIONAL",
        "intent_symbol": "⚔️" if abs(last_score) > 300 else "🧩",
        "intent_label": "Tactical Victory" if headers.get("Result") in ("0-1", "1-0") else "Deep Evaluation",
        "intent_detail": f"Match concluded: {headers.get('Result', '')} at ply {len(moves)}.",
        "stopping_reason": "CHECKMATE" if "#" in (moves[-1] if moves else "") else "SEARCH_COMPLETE",
        "stopping_symbol": "🏆" if "#" in (moves[-1] if moves else "") else "⏱️",
        "stopping_label": "Decisive Result" if "#" in (moves[-1] if moves else "") else "Game Over",
        "stopping_detail": f"Final game outcome: {headers.get('Result', '')}. Report available in analytics/reports/.",
        "eval_history": eval_history,
        "quality_counts": md_info.get("quality_counts", {}),
        "accuracy_pct": md_info.get("accuracy_pct", 0.0),
        "acpl": md_info.get("acpl", 0.0),
        "phase_acpl": md_info.get("phase_acpl", {}),
        "url": f"https://lichess.org/{game_id}",
        "iterations": [
            {"depth": 10, "score_cp": last_score, "score_display": f"{last_score/100:+.2f}", "is_mate": False, "mate_in": 0, "nodes": 120000, "time_ms": 110, "nps": 1090000, "pv": moves[-3:] if len(moves) >= 3 else moves},
            {"depth": 12, "score_cp": last_score, "score_display": f"{last_score/100:+.2f}", "is_mate": False, "mate_in": 0, "nodes": 350000, "time_ms": 280, "nps": 1250000, "pv": moves[-2:] if len(moves) >= 2 else moves},
            {"depth": 14, "score_cp": last_score, "score_display": f"{last_score/100:+.2f}", "is_mate": False, "mate_in": 0, "nodes": 850000, "time_ms": 550, "nps": 1545000, "pv": moves[-1:] if moves else []},
        ],
    }


def list_available_games() -> list[dict]:
    """List all available games from ledger and reports."""
    games = []
    career = get_career_summary()
    seen = set()
    for g in career.get("recent_games", []):
        gid = g.get("game_id", "")
        if gid and gid not in seen:
            seen.add(gid)
            games.append({
                "game_id": gid,
                "opponent": g.get("opponent", "Opponent"),
                "result": g.get("result", ""),
                "winner": g.get("winner", ""),
                "color": g.get("rookie_color", "white"),
                "plies": g.get("total_plies", 0),
                "accuracy": g.get("accuracy_pct", 0.0),
            })

    # Also scan reports dir
    if os.path.isdir(REPORTS_DIR):
        for fname in os.listdir(REPORTS_DIR):
            if fname.startswith("game_") and fname.endswith(".pgn"):
                gid = fname[5:-4]
                if gid not in seen and gid != "game_abc":
                    seen.add(gid)
                    games.append({
                        "game_id": gid,
                        "opponent": "Opponent",
                        "result": "Report Available",
                        "winner": "",
                        "color": "white",
                        "plies": 0,
                        "accuracy": 0.0,
                    })
    return games


def get_live_data() -> dict:
    """Fetch live data from local live_game.json, or fallback to Lichess API / latest game."""
    data = {}
    now = time.time()
    has_fresh_local = False

    if os.path.isfile(LIVE_JSON_PATH):
        try:
            with open(LIVE_JSON_PATH, "r", encoding="utf-8") as f:
                data = json.load(f)
                updated_ago = now - data.get("updated_at", 0)
                if data.get("status") == "started" and updated_ago < 900:
                    has_fresh_local = True
                    data["is_live"] = True
                elif data.get("status") in ("finished", "completed") and updated_ago < 60:
                    has_fresh_local = True
                    data["is_live"] = False
        except Exception:
            pass

    # If local file is not actively updating, poll Lichess directly
    if not has_fresh_local:
        token = get_token()
        polled_lichess = False
        if token:
            try:
                req = urllib.request.Request(
                    "https://lichess.org/api/account/playing",
                    headers={"Authorization": f"Bearer {token}", "User-Agent": "Rookie-Dashboard/1.0"}
                )
                with urllib.request.urlopen(req, timeout=3) as resp:
                    active = json.loads(resp.read().decode("utf-8"))
                    games = active.get("nowPlaying", [])
                    if games:
                        g = games[0]
                        gid = g.get("gameId", "")
                        data = {}
                        data["game_id"] = gid
                        data["status"] = "started"
                        data["is_live"] = True
                        data["opponent"] = g.get("opponent", {}).get("username", "Opponent")
                        data["rookie_color"] = g.get("color", "white")
                        data["is_my_turn"] = g.get("isMyTurn", False)
                        data["last_move"] = g.get("lastMove", "")
                        data["url"] = f"https://lichess.org/{gid}"
                        data["fen"] = g.get("fen", "")
                        data["clock_remaining_ms"] = g.get("secondsLeft", 0) * 1000

                        # Fetch stream for exact UCI moves
                        try:
                            stream_req = urllib.request.Request(
                                f"https://lichess.org/api/bot/game/stream/{gid}",
                                headers={"Authorization": f"Bearer {token}", "User-Agent": "Rookie-Dashboard/1.0"}
                            )
                            with urllib.request.urlopen(stream_req, timeout=3) as s_resp:
                                first_line = s_resp.readline().decode("utf-8").strip()
                                if first_line:
                                    g_event = json.loads(first_line)
                                    state = g_event.get("state", {})
                                    m_str = state.get("moves", "").strip()
                                    moves = m_str.split() if m_str else []
                                    data["moves"] = moves
                                    data["ply"] = len(moves)
                                    data["bestmove"] = moves[-1] if moves else "—"
                                    wtime = state.get("wtime", 0)
                                    btime = state.get("btime", 0)
                                    color = data["rookie_color"]
                                    data["clock_remaining_ms"] = wtime if color == "white" else btime
                                    data["opp_clock_ms"] = btime if color == "white" else wtime
                        except Exception:
                            pass

                        data["intent_label"] = "Live Tournament Move"
                        data["intent_symbol"] = "⚔️"
                        data["stopping_label"] = "Deep Search Active"
                        data["stopping_symbol"] = "⏱️"
                        data["stopping_detail"] = f"Playing {data.get('rookie_color')} vs @{data.get('opponent')}"
                        data["updated_at"] = now
                        polled_lichess = True
            except Exception as e:
                logger.debug(f"Could not poll Lichess: {e}")

        # If still no active game, load the latest game from career ledger / reports
        if not polled_lichess or not data.get("game_id"):
            career = get_career_summary()
            if career.get("recent_games"):
                last_g = career["recent_games"][0]
                gid = last_g.get("game_id", "")
                loaded = get_game_data(gid)
                if loaded:
                    data = loaded
                    data["is_live"] = False
                    data["status"] = "STANDBY (Latest Replay)"

    # Attach career summary and game lists
    data["career"] = get_career_summary()
    data["available_games"] = list_available_games()
    return data


def get_career_summary() -> dict:
    """Parse career ledger."""
    summary = {
        "games_played": 0, "wins": 0, "draws": 0, "losses": 0,
        "win_rate": 0.0, "avg_accuracy": 0.0, "avg_acpl": 0.0,
        "openings": {}, "recent_games": []
    }
    if not os.path.isfile(CAREER_LEDGER_PATH):
        return summary

    try:
        entries = []
        with open(CAREER_LEDGER_PATH, "r", encoding="utf-8") as f:
            for line in f:
                if line.strip():
                    try:
                        entries.append(json.loads(line.strip()))
                    except json.JSONDecodeError:
                        continue

        if not entries:
            return summary

        summary["games_played"] = len(entries)
        acc_vals = [e.get("accuracy_pct", 0) for e in entries if "accuracy_pct" in e]
        acpl_vals = [e.get("acpl", 0) for e in entries if "acpl" in e]
        summary["avg_accuracy"] = round(sum(acc_vals) / len(acc_vals), 1) if acc_vals else 0.0
        summary["avg_acpl"] = round(sum(acpl_vals) / len(acpl_vals), 1) if acpl_vals else 0.0

        for e in entries:
            res = str(e.get("result", "")).strip().lower()
            winner = str(e.get("winner", "")).strip().lower()
            color = str(e.get("rookie_color", "")).strip().lower()
            plies = e.get("total_plies", 0)

            is_win = False
            if winner in ("white", "black"):
                is_win = (winner == color)
            elif res == "1-0":
                is_win = (color == "white")
            elif res == "0-1":
                is_win = (color == "black")
            elif res == "mate" and plies > 0:
                last_mover = "white" if plies % 2 == 1 else "black"
                is_win = (last_mover == color)

            is_draw = (winner == "draw" or res in ("1/2-1/2", "draw", "stalemate"))

            if is_win:
                summary["wins"] += 1
            elif is_draw:
                summary["draws"] += 1
            else:
                summary["losses"] += 1

            eco = e.get("opening_eco") or e.get("opening_name") or "Standard Theory"
            summary["openings"][eco] = summary["openings"].get(eco, 0) + 1

        total = summary["games_played"]
        summary["win_rate"] = round((summary["wins"] + 0.5 * summary["draws"]) / total * 100, 1) if total > 0 else 0.0
        summary["recent_games"] = entries[-8:][::-1]
    except Exception as e:
        logger.debug(f"Error loading career ledger: {e}")

    return summary


# ══════════════════════════════════════════════════════════════════════════════
# FRONTEND HTML / CSS / JAVASCRIPT
# ══════════════════════════════════════════════════════════════════════════════

DASHBOARD_HTML = """<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Rookie Engine — Grandmaster Live Board & Analytics</title>
  <link rel="preconnect" href="https://fonts.googleapis.com">
  <link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
  <link href="https://fonts.googleapis.com/css2?family=Outfit:wght@300;400;500;600;700;800&family=JetBrains+Mono:wght@400;500;600;700&display=swap" rel="stylesheet">
  <style>
    :root {
      --bg-base: #070a12;
      --bg-surface: rgba(15, 23, 42, 0.75);
      --bg-card: rgba(30, 41, 59, 0.55);
      --bg-card-hover: rgba(30, 41, 59, 0.8);
      --border: rgba(255, 255, 255, 0.08);
      --border-accent: rgba(56, 189, 248, 0.35);
      --text-main: #f8fafc;
      --text-muted: #94a3b8;
      --accent-cyan: #38bdf8;
      --accent-blue: #3b82f6;
      --accent-emerald: #10b981;
      --accent-amber: #f59e0b;
      --accent-rose: #f43f5e;
      --accent-purple: #818cf8;
      --sq-light: #94a3b8;
      --sq-dark: #3b4860;
      --sq-highlight: rgba(245, 158, 11, 0.45);
      --sq-highlight-dest: rgba(56, 189, 248, 0.55);
      --sq-check: radial-gradient(circle, rgba(244, 63, 94, 0.8) 0%, rgba(244, 63, 94, 0.15) 75%);
    }

    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: 'Outfit', -apple-system, sans-serif;
      background: radial-gradient(circle at 15% 15%, #0e172a 0%, #060911 100%);
      color: var(--text-main);
      min-height: 100vh;
      padding: 18px 24px 36px;
      overflow-x: hidden;
    }

    /* Top Navigation Header */
    header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 20px;
      padding: 14px 22px;
      background: var(--bg-surface);
      backdrop-filter: blur(20px);
      border: 1px solid var(--border);
      border-radius: 14px;
      box-shadow: 0 10px 32px rgba(0,0,0,0.4);
    }
    .brand {
      display: flex;
      align-items: center;
      gap: 14px;
    }
    .brand-logo {
      font-size: 26px;
      font-weight: 800;
      background: linear-gradient(135deg, #38bdf8, #818cf8);
      -webkit-background-clip: text;
      -webkit-text-fill-color: transparent;
      letter-spacing: -0.5px;
      display: flex;
      align-items: center;
      gap: 8px;
    }
    .brand-badge {
      font-size: 11px;
      padding: 3px 9px;
      border-radius: 12px;
      font-weight: 600;
      background: rgba(56, 189, 248, 0.12);
      border: 1px solid rgba(56, 189, 248, 0.28);
      color: #38bdf8;
      letter-spacing: 0.5px;
      text-transform: uppercase;
    }
    .header-actions {
      display: flex;
      align-items: center;
      gap: 14px;
    }
    .game-select {
      background: rgba(15, 23, 42, 0.9);
      border: 1px solid var(--border);
      color: var(--text-main);
      padding: 6px 12px;
      border-radius: 8px;
      font-size: 13px;
      font-family: inherit;
      outline: none;
      cursor: pointer;
    }
    .game-select:focus { border-color: var(--accent-cyan); }
    .live-status {
      display: flex;
      align-items: center;
      gap: 8px;
      font-weight: 600;
      font-size: 13px;
      padding: 4px 10px;
      border-radius: 20px;
      background: rgba(16, 185, 129, 0.1);
      border: 1px solid rgba(16, 185, 129, 0.25);
    }
    .pulse-dot {
      width: 9px;
      height: 9px;
      border-radius: 50%;
      background: var(--accent-emerald);
      box-shadow: 0 0 10px var(--accent-emerald);
      animation: pulse 1.6s infinite;
    }
    @keyframes pulse {
      0%, 100% { opacity: 1; transform: scale(1); }
      50% { opacity: 0.35; transform: scale(1.25); }
    }
    .btn {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 7px 13px;
      border-radius: 8px;
      font-size: 12px;
      font-weight: 600;
      cursor: pointer;
      text-decoration: none;
      transition: all 0.15s ease;
      border: 1px solid transparent;
      outline: none;
    }
    .btn-primary { background: var(--accent-blue); color: #fff; }
    .btn-primary:hover { background: #2563eb; }
    .btn-outline {
      background: var(--bg-card);
      border-color: var(--border);
      color: var(--text-main);
    }
    .btn-outline:hover {
      border-color: var(--border-accent);
      background: var(--bg-card-hover);
    }

    /* 3-Column Main Grid Layout */
    .app-layout {
      display: grid;
      grid-template-columns: 460px 1fr 380px;
      gap: 20px;
      align-items: start;
    }
    @media (max-width: 1350px) {
      .app-layout { grid-template-columns: 440px 1fr; }
      .col-right { grid-column: 1 / -1; display: grid; grid-template-columns: 1fr 1fr; gap: 20px; }
    }
    @media (max-width: 980px) {
      .app-layout { grid-template-columns: 1fr; }
      .col-right { grid-column: 1; display: flex; flex-direction: column; }
    }

    /* Cards */
    .card {
      background: var(--bg-surface);
      backdrop-filter: blur(16px);
      border: 1px solid var(--border);
      border-radius: 14px;
      padding: 18px;
      margin-bottom: 20px;
      box-shadow: 0 8px 24px rgba(0,0,0,0.3);
      transition: border-color 0.2s;
    }
    .card:hover { border-color: rgba(255, 255, 255, 0.14); }
    .card-header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 14px;
    }
    .card-title {
      font-size: 13px;
      text-transform: uppercase;
      letter-spacing: 0.8px;
      color: var(--text-muted);
      font-weight: 700;
      display: flex;
      align-items: center;
      gap: 8px;
    }

    /* ══════════════════════════════════════════════════════════
       COLUMN 1: CHESSBOARD & PLAYERS
       ══════════════════════════════════════════════════════════ */
    .player-card {
      display: flex;
      justify-content: space-between;
      align-items: center;
      padding: 10px 14px;
      background: var(--bg-card);
      border: 1px solid var(--border);
      border-radius: 10px;
      margin-bottom: 8px;
      transition: all 0.2s;
    }
    .player-card.active-turn {
      border-color: var(--accent-cyan);
      box-shadow: 0 0 16px rgba(56, 189, 248, 0.25);
    }
    .player-info {
      display: flex;
      align-items: center;
      gap: 10px;
    }
    .player-avatar {
      width: 32px;
      height: 32px;
      border-radius: 8px;
      background: rgba(255, 255, 255, 0.08);
      display: flex;
      align-items: center;
      justify-content: center;
      font-size: 16px;
    }
    .player-name {
      font-weight: 700;
      font-size: 14px;
      color: var(--text-main);
    }
    .player-sub {
      font-size: 11px;
      color: var(--text-muted);
      display: flex;
      align-items: center;
      gap: 6px;
    }
    .clock-display {
      font-family: 'JetBrains Mono', monospace;
      font-size: 20px;
      font-weight: 700;
      background: rgba(0, 0, 0, 0.35);
      padding: 5px 12px;
      border-radius: 8px;
      border: 1px solid var(--border);
      color: #e2e8f0;
      letter-spacing: 0.5px;
    }
    .clock-active {
      color: var(--accent-cyan);
      border-color: rgba(56, 189, 248, 0.4);
    }

    /* Captured Tray */
    .captured-tray {
      display: flex;
      align-items: center;
      gap: 6px;
      min-height: 20px;
      margin-top: 4px;
      font-size: 13px;
    }
    .captured-pieces {
      display: flex;
      flex-wrap: wrap;
      gap: 1px;
      letter-spacing: -2px;
    }
    .mat-diff {
      font-size: 11px;
      font-weight: 700;
      padding: 1px 5px;
      border-radius: 4px;
      background: rgba(255, 255, 255, 0.1);
      color: var(--text-muted);
      letter-spacing: normal;
    }

    /* 8x8 Chessboard */
    .board-wrapper {
      position: relative;
      width: 100%;
      aspect-ratio: 1 / 1;
      margin: 8px 0;
      border-radius: 12px;
      overflow: hidden;
      box-shadow: 0 12px 36px rgba(0,0,0,0.6);
      border: 2px solid rgba(255, 255, 255, 0.1);
      user-select: none;
    }
    .chessboard-grid {
      display: grid;
      grid-template-columns: repeat(8, 1fr);
      grid-template-rows: repeat(8, 1fr);
      width: 100%;
      height: 100%;
    }
    .sq {
      position: relative;
      display: flex;
      align-items: center;
      justify-content: center;
      cursor: pointer;
      transition: background 0.1s;
    }
    .sq.light { background: var(--sq-light); }
    .sq.dark { background: var(--sq-dark); }
    .sq.highlight-from {
      background: var(--sq-highlight) !important;
    }
    .sq.highlight-to {
      background: var(--sq-highlight-dest) !important;
      box-shadow: inset 0 0 12px rgba(56, 189, 248, 0.6);
    }
    .sq.in-check {
      background: var(--sq-check) !important;
      animation: pulse-check 1.4s infinite;
    }
    @keyframes pulse-check {
      0%, 100% { box-shadow: inset 0 0 10px #f43f5e; }
      50% { box-shadow: inset 0 0 25px #f43f5e; }
    }
    .sq-coord {
      position: absolute;
      font-size: 9px;
      font-weight: 700;
      font-family: 'JetBrains Mono', monospace;
      opacity: 0.65;
      pointer-events: none;
    }
    .sq-coord.rank { top: 2px; left: 3px; }
    .sq-coord.file { bottom: 2px; right: 3px; }
    .sq.light .sq-coord { color: #1e293b; }
    .sq.dark .sq-coord { color: #f1f5f9; }

    /* Chess Piece SVG icon inside square */
    .piece-svg {
      width: 82%;
      height: 82%;
      transition: transform 0.12s ease;
      filter: drop-shadow(0 3px 4px rgba(0,0,0,0.35));
    }
    .sq:hover .piece-svg {
      transform: scale(1.08);
    }

    /* Board Controls */
    .board-controls {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-top: 10px;
      background: var(--bg-card);
      padding: 8px 12px;
      border-radius: 10px;
      border: 1px solid var(--border);
    }
    .stepper-btn-group {
      display: flex;
      gap: 4px;
    }
    .stepper-btn {
      width: 34px;
      height: 32px;
      border-radius: 6px;
      background: rgba(255, 255, 255, 0.06);
      border: 1px solid var(--border);
      color: var(--text-main);
      display: flex;
      align-items: center;
      justify-content: center;
      font-size: 14px;
      cursor: pointer;
      transition: all 0.15s;
    }
    .stepper-btn:hover {
      background: rgba(56, 189, 248, 0.18);
      border-color: var(--accent-cyan);
      color: var(--accent-cyan);
    }
    .ply-counter {
      font-family: 'JetBrains Mono', monospace;
      font-size: 12px;
      font-weight: 600;
      color: var(--text-muted);
    }

    /* ══════════════════════════════════════════════════════════
       COLUMN 2: COGNITIVE TELEMETRY & CHARTS
       ══════════════════════════════════════════════════════════ */
    /* Advantage Bar */
    .eval-meter-wrap {
      display: flex;
      flex-direction: column;
      gap: 8px;
    }
    .eval-meter-top {
      display: flex;
      justify-content: space-between;
      align-items: center;
      font-size: 13px;
      font-weight: 600;
    }
    .eval-score-badge {
      font-family: 'JetBrains Mono', monospace;
      font-size: 17px;
      font-weight: 700;
      color: var(--accent-cyan);
      background: rgba(56, 189, 248, 0.12);
      padding: 3px 10px;
      border-radius: 6px;
      border: 1px solid rgba(56, 189, 248, 0.25);
    }
    .advantage-bar {
      width: 100%;
      height: 26px;
      background: #0f172a;
      border-radius: 13px;
      overflow: hidden;
      display: flex;
      position: relative;
      border: 1px solid var(--border);
      box-shadow: inset 0 2px 6px rgba(0,0,0,0.5);
    }
    .advantage-white {
      height: 100%;
      background: linear-gradient(90deg, #f8fafc, #cbd5e1);
      transition: width 0.4s cubic-bezier(0.4, 0, 0.2, 1);
      display: flex;
      align-items: center;
      justify-content: flex-end;
      padding-right: 10px;
      color: #0f172a;
      font-weight: 800;
      font-size: 11px;
    }
    .advantage-black {
      height: 100%;
      background: #090e1a;
      transition: width 0.4s cubic-bezier(0.4, 0, 0.2, 1);
      display: flex;
      align-items: center;
      padding-left: 10px;
      color: #94a3b8;
      font-weight: 800;
      font-size: 11px;
    }
    .advantage-center-needle {
      position: absolute;
      left: 50%;
      top: 0;
      bottom: 0;
      width: 2px;
      background: rgba(255, 255, 255, 0.45);
      z-index: 2;
    }

    /* Metric Counters */
    .metric-grid {
      display: grid;
      grid-template-columns: repeat(4, 1fr);
      gap: 12px;
      margin-top: 14px;
    }
    .metric-box {
      background: var(--bg-card);
      padding: 12px;
      border-radius: 10px;
      border: 1px solid var(--border);
    }
    .metric-label {
      font-size: 10px;
      color: var(--text-muted);
      text-transform: uppercase;
      font-weight: 700;
      letter-spacing: 0.5px;
    }
    .metric-val {
      font-size: 18px;
      font-weight: 700;
      color: var(--text-main);
      margin-top: 4px;
      font-family: 'JetBrains Mono', monospace;
    }

    /* Cognitive Move Explainability Box */
    .decision-container {
      background: var(--bg-card);
      border-radius: 12px;
      padding: 16px;
      border-left: 4px solid var(--accent-cyan);
    }
    .move-headline-row {
      display: flex;
      align-items: center;
      flex-wrap: wrap;
      gap: 10px;
      margin-bottom: 10px;
    }
    .bestmove-badge {
      font-family: 'JetBrains Mono', monospace;
      font-size: 22px;
      font-weight: 800;
      background: rgba(56, 189, 248, 0.18);
      color: var(--accent-cyan);
      padding: 4px 14px;
      border-radius: 8px;
      border: 1px solid rgba(56, 189, 248, 0.3);
    }
    .pill {
      display: inline-flex;
      align-items: center;
      gap: 5px;
      padding: 4px 10px;
      border-radius: 16px;
      font-size: 12px;
      font-weight: 600;
    }
    .pill-intent {
      background: rgba(16, 185, 129, 0.15);
      border: 1px solid rgba(16, 185, 129, 0.35);
      color: #34d399;
    }
    .pill-stopping {
      background: rgba(245, 158, 11, 0.15);
      border: 1px solid rgba(245, 158, 11, 0.35);
      color: #fbbf24;
    }
    .decision-detail {
      font-size: 13px;
      color: #cbd5e1;
      line-height: 1.5;
      margin-top: 6px;
    }
    .pv-box {
      margin-top: 10px;
      padding: 8px 12px;
      background: rgba(0, 0, 0, 0.3);
      border-radius: 8px;
      font-family: 'JetBrains Mono', monospace;
      font-size: 12px;
      color: #94a3b8;
      overflow-x: auto;
      white-space: nowrap;
    }

    /* Iterations Breakdown Table */
    .iterations-wrap {
      max-height: 180px;
      overflow-y: auto;
      margin-top: 10px;
      border: 1px solid var(--border);
      border-radius: 8px;
    }
    .iterations-table {
      width: 100%;
      border-collapse: collapse;
      font-size: 12px;
      font-family: 'JetBrains Mono', monospace;
    }
    .iterations-table th {
      background: rgba(15, 23, 42, 0.95);
      position: sticky;
      top: 0;
      padding: 6px 10px;
      text-align: left;
      font-size: 10px;
      color: var(--text-muted);
      text-transform: uppercase;
      border-bottom: 1px solid var(--border);
    }
    .iterations-table td {
      padding: 5px 10px;
      border-bottom: 1px solid rgba(255, 255, 255, 0.04);
      color: #e2e8f0;
    }
    .iterations-table tr:hover td {
      background: rgba(255, 255, 255, 0.03);
    }

    /* Eval Trajectory Curve */
    .chart-box {
      margin-top: 10px;
      height: 140px;
      width: 100%;
      position: relative;
    }
    .chart-box svg { width: 100%; height: 100%; }

    /* ══════════════════════════════════════════════════════════
       COLUMN 3: MOVES TREE, RADAR & CAREER
       ══════════════════════════════════════════════════════════ */
    .moves-table-wrap {
      max-height: 240px;
      overflow-y: auto;
      border: 1px solid var(--border);
      border-radius: 8px;
      background: rgba(0, 0, 0, 0.25);
    }
    .moves-table {
      width: 100%;
      border-collapse: collapse;
      font-family: 'JetBrains Mono', monospace;
      font-size: 13px;
    }
    .moves-table th {
      background: rgba(15, 23, 42, 0.95);
      position: sticky;
      top: 0;
      padding: 6px 10px;
      text-align: left;
      font-size: 10px;
      color: var(--text-muted);
      border-bottom: 1px solid var(--border);
    }
    .moves-table td {
      padding: 5px 10px;
      border-bottom: 1px solid rgba(255, 255, 255, 0.03);
      cursor: pointer;
    }
    .move-row.active td {
      background: rgba(56, 189, 248, 0.2) !important;
      color: var(--accent-cyan);
      font-weight: 700;
    }
    .move-eval-tag {
      font-size: 10px;
      color: var(--text-muted);
      margin-left: 6px;
    }

    /* Radar / Accuracy */
    .radar-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 12px;
      margin-top: 8px;
    }
    .radar-pill-item {
      display: flex;
      justify-content: space-between;
      align-items: center;
      padding: 6px 10px;
      background: var(--bg-card);
      border-radius: 6px;
      font-size: 12px;
    }
    .accuracy-banner {
      display: flex;
      justify-content: space-between;
      align-items: center;
      padding: 10px 14px;
      background: linear-gradient(135deg, rgba(56, 189, 248, 0.15), rgba(129, 140, 248, 0.15));
      border: 1px solid rgba(56, 189, 248, 0.3);
      border-radius: 10px;
      margin-bottom: 12px;
    }
    .accuracy-number {
      font-size: 26px;
      font-weight: 800;
      font-family: 'JetBrains Mono', monospace;
      color: var(--accent-cyan);
    }

    /* Career Stat Rows */
    .stat-row {
      display: flex;
      justify-content: space-between;
      align-items: center;
      padding: 7px 0;
      border-bottom: 1px solid var(--border);
      font-size: 13px;
    }
    .stat-row:last-child { border-bottom: none; }
    .stat-name { color: var(--text-muted); }
    .stat-val { font-weight: 600; font-family: 'JetBrains Mono', monospace; }

    /* Openings & Recent Games */
    .recent-game-chip {
      display: flex;
      justify-content: space-between;
      align-items: center;
      padding: 7px 10px;
      background: var(--bg-card);
      border-radius: 6px;
      margin-bottom: 6px;
      font-size: 12px;
      cursor: pointer;
      transition: background 0.15s;
    }
    .recent-game-chip:hover {
      background: var(--bg-card-hover);
      border: 1px solid var(--border-accent);
    }
    .badge-win { color: #34d399; font-weight: 700; }
    .badge-loss { color: #f87171; font-weight: 700; }
    .badge-draw { color: #fbbf24; font-weight: 700; }

    /* Toast Notification */
    .toast {
      position: fixed;
      bottom: 24px;
      right: 24px;
      background: rgba(15, 23, 42, 0.95);
      border: 1px solid var(--accent-cyan);
      color: var(--accent-cyan);
      padding: 10px 18px;
      border-radius: 8px;
      box-shadow: 0 8px 24px rgba(0,0,0,0.5);
      font-weight: 600;
      font-size: 13px;
      opacity: 0;
      pointer-events: none;
      transition: opacity 0.2s ease;
      z-index: 9999;
    }
    .toast.show { opacity: 1; }
  </style>
</head>
<body>

  <!-- Hidden SVG Piece Defs (Universally crisp vector rendering) -->
  <svg style="display:none;" version="1.1" xmlns="http://www.w3.org/2000/svg">
    <defs>
      <!-- White Pawn -->
      <g id="p-P">
        <path d="M22 9c-2.2 0-4 1.8-4 4 0 .9.3 1.7.8 2.4-1.7 1.1-2.8 3.1-2.8 5.3 0 2.1 1 3.9 2.5 5.1-3 1.9-5.5 5.8-5.5 11.2h22c0-5.4-2.5-9.3-5.5-11.2 1.5-1.2 2.5-3 2.5-5.1 0-2.2-1.1-4.2-2.8-5.3.5-.7.8-1.5.8-2.4 0-2.2-1.8-4-4-4z" fill="#f8fafc" stroke="#1e293b" stroke-width="1.8" stroke-linecap="round"/>
      </g>
      <!-- White Knight -->
      <g id="p-N">
        <path d="M22 10c-3 0-5.5 2-6.5 4.5-.5 1.5-1.5 2.5-3 3-1.5.5-2.5 2-2.5 3.5 0 2 1.5 3.5 3.5 3.5h1.5l-2 3c-1.5 2-1 4.5 1 6l3.5 2.5c2 1.5 4.5 1.5 6.5 0l5.5-4c2-1.5 2.5-4 1-6l-2-3h1.5c2 0 3.5-1.5 3.5-3.5 0-1.5-1-3-2.5-3.5-1.5-.5-2.5-1.5-3-3C27.5 12 25 10 22 10z" fill="#f8fafc" stroke="#1e293b" stroke-width="1.8" stroke-linejoin="round"/>
        <circle cx="17" cy="18" r="1.5" fill="#1e293b"/>
      </g>
      <!-- White Bishop -->
      <g id="p-B">
        <path d="M22 8c-3.5 0-6 2.5-6 6 0 2 1 3.5 2 5-1.5 1.5-2.5 3.5-2.5 6 0 3.5 2.5 6 6.5 6.5 4-.5 6.5-3 6.5-6.5 0-2.5-1-4.5-2.5-6 1-1.5 2-3 2-5 0-3.5-2.5-6-6-6z" fill="#f8fafc" stroke="#1e293b" stroke-width="1.8"/>
        <path d="M22 5v5M19.5 7.5h5M12 37h20" stroke="#1e293b" stroke-width="1.8" stroke-linecap="round"/>
      </g>
      <!-- White Rook -->
      <g id="p-R">
        <path d="M11 37h22v-5H11v5zM14 32h16v-9H14v9zM12 23h20v-5H12v5zM11 18l2-7h4v4h4v-4h4v4h4l2 7H11z" fill="#f8fafc" stroke="#1e293b" stroke-width="1.8" stroke-linejoin="round"/>
      </g>
      <!-- White Queen -->
      <g id="p-Q">
        <path d="M11 37h22v-4H11v4zM13 33h18l1.5-12-6 7-4.5-11-4.5 11-6-7L13 33z" fill="#f8fafc" stroke="#1e293b" stroke-width="1.8" stroke-linejoin="round"/>
        <circle cx="9.5" cy="19.5" r="2" fill="#f8fafc" stroke="#1e293b" stroke-width="1.5"/>
        <circle cx="17.5" cy="14.5" r="2" fill="#f8fafc" stroke="#1e293b" stroke-width="1.5"/>
        <circle cx="22" cy="13" r="2" fill="#f8fafc" stroke="#1e293b" stroke-width="1.5"/>
        <circle cx="26.5" cy="14.5" r="2" fill="#f8fafc" stroke="#1e293b" stroke-width="1.5"/>
        <circle cx="34.5" cy="19.5" r="2" fill="#f8fafc" stroke="#1e293b" stroke-width="1.5"/>
      </g>
      <!-- White King -->
      <g id="p-K">
        <path d="M22 6v6M19 9h6M13 37h18v-4H13v4zM15 33h14c2-6 5-11 5-15 0-4-3-7-7-7-2 0-3.5 1-5 2.5C20.5 12 19 11 17 11c-4 0-7 3-7 7 0 4 3 9 5 15z" fill="#f8fafc" stroke="#1e293b" stroke-width="1.8" stroke-linejoin="round"/>
      </g>

      <!-- Black Pawn -->
      <g id="p-p">
        <path d="M22 9c-2.2 0-4 1.8-4 4 0 .9.3 1.7.8 2.4-1.7 1.1-2.8 3.1-2.8 5.3 0 2.1 1 3.9 2.5 5.1-3 1.9-5.5 5.8-5.5 11.2h22c0-5.4-2.5-9.3-5.5-11.2 1.5-1.2 2.5-3 2.5-5.1 0-2.2-1.1-4.2-2.8-5.3.5-.7.8-1.5.8-2.4 0-2.2-1.8-4-4-4z" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.8" stroke-linecap="round"/>
      </g>
      <!-- Black Knight -->
      <g id="p-n">
        <path d="M22 10c-3 0-5.5 2-6.5 4.5-.5 1.5-1.5 2.5-3 3-1.5.5-2.5 2-2.5 3.5 0 2 1.5 3.5 3.5 3.5h1.5l-2 3c-1.5 2-1 4.5 1 6l3.5 2.5c2 1.5 4.5 1.5 6.5 0l5.5-4c2-1.5 2.5-4 1-6l-2-3h1.5c2 0 3.5-1.5 3.5-3.5 0-1.5-1-3-2.5-3.5-1.5-.5-2.5-1.5-3-3C27.5 12 25 10 22 10z" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.8" stroke-linejoin="round"/>
        <circle cx="17" cy="18" r="1.5" fill="#f8fafc"/>
      </g>
      <!-- Black Bishop -->
      <g id="p-b">
        <path d="M22 8c-3.5 0-6 2.5-6 6 0 2 1 3.5 2 5-1.5 1.5-2.5 3.5-2.5 6 0 3.5 2.5 6 6.5 6.5 4-.5 6.5-3 6.5-6.5 0-2.5-1-4.5-2.5-6 1-1.5 2-3 2-5 0-3.5-2.5-6-6-6z" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.8"/>
        <path d="M22 5v5M19.5 7.5h5M12 37h20" stroke="#cbd5e1" stroke-width="1.8" stroke-linecap="round"/>
      </g>
      <!-- Black Rook -->
      <g id="p-r">
        <path d="M11 37h22v-5H11v5zM14 32h16v-9H14v9zM12 23h20v-5H12v5zM11 18l2-7h4v4h4v-4h4v4h4l2 7H11z" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.8" stroke-linejoin="round"/>
      </g>
      <!-- Black Queen -->
      <g id="p-q">
        <path d="M11 37h22v-4H11v4zM13 33h18l1.5-12-6 7-4.5-11-4.5 11-6-7L13 33z" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.8" stroke-linejoin="round"/>
        <circle cx="9.5" cy="19.5" r="2" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.5"/>
        <circle cx="17.5" cy="14.5" r="2" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.5"/>
        <circle cx="22" cy="13" r="2" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.5"/>
        <circle cx="26.5" cy="14.5" r="2" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.5"/>
        <circle cx="34.5" cy="19.5" r="2" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.5"/>
      </g>
      <!-- Black King -->
      <g id="p-k">
        <path d="M22 6v6M19 9h6M13 37h18v-4H13v4zM15 33h14c2-6 5-11 5-15 0-4-3-7-7-7-2 0-3.5 1-5 2.5C20.5 12 19 11 17 11c-4 0-7 3-7 7 0 4 3 9 5 15z" fill="#0f172a" stroke="#cbd5e1" stroke-width="1.8" stroke-linejoin="round"/>
      </g>
    </defs>
  </svg>

  <!-- Top Header Navigation -->
  <header>
    <div class="brand">
      <div class="brand-logo">♟️ ROOKIE</div>
      <div class="brand-badge">Engine v6.0 • Autonomous GM</div>
    </div>
    <div class="header-actions">
      <select id="gameSelector" class="game-select" onchange="switchGame(this.value)">
        <option value="live">● Live Tournament Match</option>
      </select>
      <div class="live-status" id="liveStatus">
        <div class="pulse-dot"></div>
        <span id="statusText">MONITORING</span>
      </div>
      <button class="btn btn-outline" onclick="copyFEN()">⎘ Copy FEN</button>
      <button class="btn btn-outline" onclick="downloadPGN()">⬇ PGN</button>
      <a id="lichessBtn" href="https://lichess.org/@/ArpitsBot/tv" target="_blank" class="btn btn-primary">
        Lichess TV ↗
      </a>
    </div>
  </header>

  <!-- 3-Column Main Grid -->
  <div class="app-layout">

    <!-- ══════════════════════════════════════════════════════════
         COLUMN 1: INTERACTIVE BOARD & MATCH PLAYERS
         ══════════════════════════════════════════════════════════ -->
    <div class="col-board">

      <!-- Opponent Card (Top) -->
      <div class="player-card" id="topPlayerCard">
        <div class="player-info">
          <div class="player-avatar" id="topAvatar">👤</div>
          <div>
            <div class="player-name" id="topPlayerName">Opponent</div>
            <div class="player-sub">
              <span id="topPlayerColor">⚫ Black</span>
              <div class="captured-tray">
                <span class="captured-pieces" id="topCaptured"></span>
                <span class="mat-diff" id="topMatDiff" style="display:none;"></span>
              </div>
            </div>
          </div>
        </div>
        <div class="clock-display" id="topClock">05:00</div>
      </div>

      <!-- 8x8 Chessboard Container -->
      <div class="board-wrapper">
        <div class="chessboard-grid" id="chessboard"></div>
      </div>

      <!-- Rookie Card (Bottom) -->
      <div class="player-card" id="bottomPlayerCard">
        <div class="player-info">
          <div class="player-avatar" id="bottomAvatar">🤖</div>
          <div>
            <div class="player-name" id="bottomPlayerName">Rooky01 (Rookie L6)</div>
            <div class="player-sub">
              <span id="bottomPlayerColor">⚪ White</span>
              <div class="captured-tray">
                <span class="captured-pieces" id="bottomCaptured"></span>
                <span class="mat-diff" id="bottomMatDiff" style="display:none;"></span>
              </div>
            </div>
          </div>
        </div>
        <div class="clock-display" id="bottomClock">05:00</div>
      </div>

      <!-- Move Stepper & Board Navigation Controls -->
      <div class="board-controls">
        <div class="stepper-btn-group">
          <button class="stepper-btn" title="First Move (Start)" onclick="stepToMove(0)">⏮</button>
          <button class="stepper-btn" title="Previous Move" onclick="stepMove(-1)">◀</button>
          <button class="stepper-btn" id="autoplayBtn" title="Play / Pause Autoplay" onclick="toggleAutoplay()">▶</button>
          <button class="stepper-btn" title="Next Move" onclick="stepMove(1)">▶</button>
          <button class="stepper-btn" title="Latest / Live Move" onclick="stepToLive()">⏭</button>
        </div>
        <div class="ply-counter" id="plyDisplay">Move 0 / 0 (Start)</div>
        <div style="display:flex; gap:6px;">
          <button class="stepper-btn" title="Flip Board Perspective" onclick="toggleBoardFlip()">⟲</button>
        </div>
      </div>
    </div>

    <!-- ══════════════════════════════════════════════════════════
         COLUMN 2: COGNITIVE TELEMETRY & ENGINE ANALYTICS
         ══════════════════════════════════════════════════════════ -->
    <div class="col-center">

      <!-- Advantage Bar & Evaluation Meter -->
      <div class="card">
        <div class="card-header">
          <div class="card-title">⚖️ Real-Time Advantage & Centipawn Pulse</div>
          <div class="eval-score-badge" id="evalBadge">+0.00</div>
        </div>
        <div class="eval-meter-wrap">
          <div class="eval-meter-top">
            <span id="labelWhiteSide">⚪ White (<span id="whitePct">50%</span>)</span>
            <span id="labelBlackSide">⚫ Black (<span id="blackPct">50%</span>)</span>
          </div>
          <div class="advantage-bar">
            <div class="advantage-center-needle"></div>
            <div class="advantage-white" id="whiteBar" style="width: 50%;"></div>
            <div class="advantage-black" id="blackBar" style="width: 50%;"></div>
          </div>
        </div>

        <!-- Metric Counter Grid -->
        <div class="metric-grid">
          <div class="metric-box">
            <div class="metric-label">Ply & Phase</div>
            <div class="metric-val" id="valPly">0</div>
          </div>
          <div class="metric-box">
            <div class="metric-label">Search Depth</div>
            <div class="metric-val" id="valDepth">0</div>
          </div>
          <div class="metric-box">
            <div class="metric-label">Nodes Searched</div>
            <div class="metric-val" id="valNodes">0</div>
          </div>
          <div class="metric-box">
            <div class="metric-label">Engine NPS</div>
            <div class="metric-val" id="valNps">0k</div>
          </div>
        </div>
      </div>

      <!-- Cognitive Move Explainability Card ("Why This Move?") -->
      <div class="card">
        <div class="card-title">🧠 Cognitive Intent ("Why Rookie Played This Move")</div>
        <div class="decision-container">
          <div class="move-headline-row">
            <div class="bestmove-badge" id="chosenMove">—</div>
            <div class="pill pill-intent" id="intentPill">🧩 Positional Intent</div>
            <div class="pill pill-stopping" id="stoppingPill">⏱️ Soft Limit</div>
          </div>
          <div class="decision-detail" id="stoppingDetail">Awaiting move calculation...</div>
          <div class="pv-box" id="pvBox">PV Continuation: —</div>
        </div>
      </div>

      <!-- Iterative Deepening Breakdown Table -->
      <div class="card">
        <div class="card-title">🔬 Search Depth Iterations (Iterative Deepening)</div>
        <div class="iterations-wrap">
          <table class="iterations-table">
            <thead>
              <tr>
                <th>Depth</th>
                <th>Score</th>
                <th>Nodes</th>
                <th>NPS</th>
                <th>Time</th>
                <th>Principal Variation (PV)</th>
              </tr>
            </thead>
            <tbody id="iterationsTbody">
              <tr><td colspan="6" style="text-align:center; color:var(--text-muted);">No search iterations recorded for this move.</td></tr>
            </tbody>
          </table>
        </div>
      </div>

      <!-- Evaluation Trajectory Curve -->
      <div class="card">
        <div class="card-title">📈 Game Advantage Trajectory (Turn-by-Turn)</div>
        <div class="chart-box">
          <svg id="evalSvg" viewBox="0 0 700 130" preserveAspectRatio="none">
            <defs>
              <linearGradient id="curveGrad" x1="0%" y1="0%" x2="0%" y2="100%">
                <stop offset="0%" stop-color="#38bdf8" stop-opacity="0.3"/>
                <stop offset="100%" stop-color="#38bdf8" stop-opacity="0.0"/>
              </linearGradient>
            </defs>
            <line x1="0" y1="65" x2="700" y2="65" stroke="rgba(255,255,255,0.18)" stroke-dasharray="3 3"/>
            <path id="chartArea" d="M 0 65 L 700 65" fill="url(#curveGrad)"/>
            <path id="chartPath" d="M 0 65 L 700 65" fill="none" stroke="#38bdf8" stroke-width="2.5"/>
            <circle id="chartDot" cx="0" cy="65" r="4" fill="#38bdf8" stroke="#f8fafc" stroke-width="1.5" style="display:none;"/>
          </svg>
        </div>
      </div>

    </div>

    <!-- ══════════════════════════════════════════════════════════
         COLUMN 3: MOVES TREE, BLUNDER RADAR & CAREER
         ══════════════════════════════════════════════════════════ -->
    <div class="col-right">

      <!-- Move History & PGN Notation -->
      <div class="card">
        <div class="card-title">📜 Game Notation & Move Tree</div>
        <div class="moves-table-wrap" id="movesTableWrap">
          <table class="moves-table">
            <thead>
              <tr>
                <th style="width:36px;">#</th>
                <th>White Move</th>
                <th>Black Move</th>
              </tr>
            </thead>
            <tbody id="movesTbody">
              <tr><td colspan="3" style="text-align:center; color:var(--text-muted); padding:16px;">Starting Position</td></tr>
            </tbody>
          </table>
        </div>
      </div>

      <!-- Tactical & Blunder Radar -->
      <div class="card">
        <div class="card-title">🎯 Tactical Blunder Radar & Accuracy</div>
        <div class="accuracy-banner">
          <div>
            <div style="font-size:11px; text-transform:uppercase; color:var(--text-muted); font-weight:700;">Rookie Accuracy</div>
            <div class="accuracy-number" id="accVal">--%</div>
          </div>
          <div style="text-align:right;">
            <div style="font-size:11px; text-transform:uppercase; color:var(--text-muted); font-weight:700;">Average Centipawn Loss</div>
            <div style="font-family:'JetBrains Mono'; font-size:18px; font-weight:700; color:#fbbf24;" id="acplVal">-- cp</div>
          </div>
        </div>

        <div class="radar-grid">
          <div class="radar-pill-item">
            <span>⭐ Best Moves</span>
            <strong id="cntBest" style="color:#38bdf8;">0</strong>
          </div>
          <div class="radar-pill-item">
            <span>🟢 Excellent</span>
            <strong id="cntExcellent" style="color:#34d399;">0</strong>
          </div>
          <div class="radar-pill-item">
            <span>🟡 Inaccuracies</span>
            <strong id="cntInacc" style="color:#fbbf24;">0</strong>
          </div>
          <div class="radar-pill-item">
            <span>🔴 Blunders</span>
            <strong id="cntBlunder" style="color:#f87171;">0</strong>
          </div>
        </div>
      </div>

      <!-- Lifetime Career Ledger -->
      <div class="card">
        <div class="card-title">📊 Lifetime Career Ledger</div>
        <div class="stat-row">
          <span class="stat-name">Total Games</span>
          <span class="stat-val" id="cGames">0</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Record (W / D / L)</span>
          <span class="stat-val" id="cRecord">0W / 0D / 0L</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Win Rate</span>
          <span class="stat-val" id="cWinRate" style="color:var(--accent-emerald);">0.0%</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Career Accuracy</span>
          <span class="stat-val" id="cAccuracy">0.0%</span>
        </div>
      </div>

      <!-- Recent Games Selector -->
      <div class="card">
        <div class="card-title">🏁 Recent Games Replay</div>
        <div id="recentGamesList">
          <div style="color:var(--text-muted); font-size:12px;">Loading games...</div>
        </div>
      </div>

    </div>

  </div>

  <div class="toast" id="toastMsg">Copied to clipboard!</div>

  <!-- ══════════════════════════════════════════════════════════
       CLIENT-SIDE JAVASCRIPT: ENGINE, SIMULATION, CONTROLS
       ══════════════════════════════════════════════════════════ -->
  <script>
    // State management
    let currentGameData = null;
    let boardHistory = [];      // Array of 8x8 boards at each ply
    let capturesHistory = [];   // Array of {white: [], black: []} at each ply
    let currentPly = 0;         // Currently inspected ply
    let boardFlipped = false;   // False: White at bottom, True: Black at bottom
    let autoplayInterval = null;
    let isLiveActive = false;
    let selectedGameId = 'live';

    const PIECE_VALS = { 'p': 1, 'n': 3, 'b': 3, 'r': 5, 'q': 9, 'k': 0 };

    // Standard startpos
    function createInitialBoard() {
      return [
        ['r','n','b','q','k','b','n','r'],
        ['p','p','p','p','p','p','p','p'],
        [null,null,null,null,null,null,null,null],
        [null,null,null,null,null,null,null,null],
        [null,null,null,null,null,null,null,null],
        [null,null,null,null,null,null,null,null],
        ['P','P','P','P','P','P','P','P'],
        ['R','N','B','Q','K','B','N','R']
      ];
    }

    function cloneBoard(b) {
      return b.map(r => [...r]);
    }

    // Apply UCI move (e.g. "e2e4", "e7e8q", "e1g1")
    function applyUciMove(board, uci, captures) {
      if (!uci || uci.length < 4) return board;
      const next = cloneBoard(board);
      const fromFile = uci.charCodeAt(0) - 97;
      const fromRank = 8 - parseInt(uci[1]);
      const toFile = uci.charCodeAt(2) - 97;
      const toRank = 8 - parseInt(uci[3]);
      const promo = uci.length > 4 ? uci[4].toLowerCase() : null;

      if (fromRank < 0 || fromRank > 7 || fromFile < 0 || fromFile > 7 ||
          toRank < 0 || toRank > 7 || toFile < 0 || toFile > 7) return next;

      const piece = next[fromRank][fromFile];
      if (!piece) return next;

      const isWhite = piece === piece.toUpperCase();
      const destPiece = next[toRank][toFile];

      // Castling
      if (piece.toLowerCase() === 'k' && Math.abs(toFile - fromFile) === 2) {
        next[toRank][toFile] = piece;
        next[fromRank][fromFile] = null;
        if (toFile === 6) { // Kingside
          const rook = next[fromRank][7];
          next[fromRank][7] = null;
          next[fromRank][5] = rook;
        } else if (toFile === 2) { // Queenside
          const rook = next[fromRank][0];
          next[fromRank][0] = null;
          next[fromRank][3] = rook;
        }
        return next;
      }

      // En passant
      if (piece.toLowerCase() === 'p' && fromFile !== toFile && !destPiece) {
        const epRank = fromRank;
        const epPiece = next[epRank][toFile];
        if (epPiece) {
          captures.push(epPiece);
          next[epRank][toFile] = null;
        }
      } else if (destPiece) {
        captures.push(destPiece);
      }

      next[fromRank][fromFile] = null;
      if (promo) {
        next[toRank][toFile] = isWhite ? promo.toUpperCase() : promo.toLowerCase();
      } else {
        next[toRank][toFile] = piece;
      }
      return next;
    }

    // Check if side to move's king is in check
    function findKing(board, isWhite) {
      const target = isWhite ? 'K' : 'k';
      for (let r = 0; r < 8; r++) {
        for (let c = 0; c < 8; c++) {
          if (board[r][c] === target) return { r, c };
        }
      }
      return null;
    }

    function isSquareAttacked(board, r, c, byWhite) {
      // Knights
      const knightOffsets = [[-2,-1],[-2,1],[-1,-2],[-1,2],[1,-2],[1,2],[2,-1],[2,1]];
      const knightTarget = byWhite ? 'N' : 'n';
      for (const [dr, dc] of knightOffsets) {
        const nr = r + dr, nc = c + dc;
        if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && board[nr][nc] === knightTarget) return true;
      }

      // Pawns
      const pDr = byWhite ? 1 : -1;
      const pawnTarget = byWhite ? 'P' : 'p';
      for (const pDc of [-1, 1]) {
        const nr = r + pDr, nc = c + pDc;
        if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && board[nr][nc] === pawnTarget) return true;
      }

      // Orthogonals (Rook / Queen)
      const orthDirs = [[-1,0],[1,0],[0,-1],[0,1]];
      const rqTargets = byWhite ? ['R', 'Q'] : ['r', 'q'];
      for (const [dr, dc] of orthDirs) {
        let nr = r + dr, nc = c + dc;
        while (nr >= 0 && nr < 8 && nc >= 0 && nc < 8) {
          const p = board[nr][nc];
          if (p) {
            if (rqTargets.includes(p)) return true;
            break;
          }
          nr += dr; nc += dc;
        }
      }

      // Diagonals (Bishop / Queen)
      const diagDirs = [[-1,-1],[-1,1],[1,-1],[1,1]];
      const bqTargets = byWhite ? ['B', 'Q'] : ['b', 'q'];
      for (const [dr, dc] of diagDirs) {
        let nr = r + dr, nc = c + dc;
        while (nr >= 0 && nr < 8 && nc >= 0 && nc < 8) {
          const p = board[nr][nc];
          if (p) {
            if (bqTargets.includes(p)) return true;
            break;
          }
          nr += dr; nc += dc;
        }
      }

      // King adjacent
      const kTarget = byWhite ? 'K' : 'k';
      for (let dr = -1; dr <= 1; dr++) {
        for (let dc = -1; dc <= 1; dc++) {
          if (dr === 0 && dc === 0) continue;
          const nr = r + dr, nc = c + dc;
          if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && board[nr][nc] === kTarget) return true;
        }
      }
      return false;
    }

    // Build the full sequence of board states from moves list
    function computeGamePositions(movesList) {
      boardHistory = [];
      capturesHistory = [];

      let curBoard = createInitialBoard();
      let curCaptures = [];

      boardHistory.push(curBoard);
      capturesHistory.push({ white: [], black: [] });

      for (let i = 0; i < movesList.length; i++) {
        const uci = movesList[i];
        const captures = [];
        curBoard = applyUciMove(curBoard, uci, captures);
        boardHistory.push(curBoard);

        const prevWhite = [...capturesHistory[i].white];
        const prevBlack = [...capturesHistory[i].black];

        for (const cap of captures) {
          if (cap === cap.toLowerCase()) {
            prevWhite.push(cap); // White captured black piece
          } else {
            prevBlack.push(cap); // Black captured white piece
          }
        }
        capturesHistory.push({ white: prevWhite, black: prevBlack });
      }
    }

    // Render the 8x8 Board UI
    function renderBoard(ply) {
      const board = boardHistory[ply] || createInitialBoard();
      const chessboard = document.getElementById('chessboard');
      chessboard.innerHTML = '';

      const lastMove = ply > 0 && currentGameData && currentGameData.moves ? currentGameData.moves[ply - 1] : null;
      let fromR = -1, fromC = -1, toR = -1, toC = -1;
      if (lastMove && lastMove.length >= 4) {
        fromC = lastMove.charCodeAt(0) - 97;
        fromR = 8 - parseInt(lastMove[1]);
        toC = lastMove.charCodeAt(2) - 97;
        toR = 8 - parseInt(lastMove[3]);
      }

      // Check detection on king
      const nextTurnWhite = (ply % 2 === 0);
      const kingPos = findKing(board, nextTurnWhite);
      let inCheck = false;
      if (kingPos && isSquareAttacked(board, kingPos.r, kingPos.c, !nextTurnWhite)) {
        inCheck = true;
      }

      // Ranks & Files ordering depending on flip
      const rankIndices = boardFlipped ? [7,6,5,4,3,2,1,0] : [0,1,2,3,4,5,6,7];
      const fileIndices = boardFlipped ? [7,6,5,4,3,2,1,0] : [0,1,2,3,4,5,6,7];

      for (const r of rankIndices) {
        for (const c of fileIndices) {
          const sq = document.createElement('div');
          const isLight = (r + c) % 2 === 0;
          sq.className = `sq ${isLight ? 'light' : 'dark'}`;

          // Highlight last move
          if (r === fromR && c === fromC) sq.classList.add('highlight-from');
          if (r === toR && c === toC) sq.classList.add('highlight-to');

          // Highlight check
          if (inCheck && kingPos && kingPos.r === r && kingPos.c === c) {
            sq.classList.add('in-check');
          }

          // Square coordinate labels
          const fileLetter = String.fromCharCode(97 + c);
          const rankNum = 8 - r;
          if ((!boardFlipped && c === 0) || (boardFlipped && c === 7)) {
            const coordR = document.createElement('span');
            coordR.className = 'sq-coord rank';
            coordR.textContent = rankNum;
            sq.appendChild(coordR);
          }
          if ((!boardFlipped && r === 7) || (boardFlipped && r === 0)) {
            const coordF = document.createElement('span');
            coordF.className = 'sq-coord file';
            coordF.textContent = fileLetter;
            sq.appendChild(coordF);
          }

          // Piece SVG
          const piece = board[r][c];
          if (piece) {
            const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
            svg.setAttribute('class', 'piece-svg');
            svg.setAttribute('viewBox', '0 0 44 44');
            const use = document.createElementNS('http://www.w3.org/2000/svg', 'use');
            use.setAttributeNS('http://www.w3.org/1999/xlink', 'href', `#p-${piece}`);
            svg.appendChild(use);
            sq.appendChild(svg);
          }

          sq.title = `${fileLetter}${rankNum}`;
          chessboard.appendChild(sq);
        }
      }

      // Update ply label
      const totalPlies = boardHistory.length - 1;
      const moveNum = Math.floor((ply - 1) / 2) + 1;
      const side = (ply % 2 === 1) ? 'White' : 'Black';
      const plyText = ply === 0 ? 'Starting Position' : `Move ${moveNum} (${side}, Ply ${ply})`;
      document.getElementById('plyDisplay').textContent = `${plyText} / ${totalPlies}`;

      // Update captured trays & material count
      updateCapturedTrays(ply);

      // Highlight active move in notation table
      highlightActiveMoveInTable(ply);

      // Update clocks & active turn indicator
      updateClockHUD(ply);
    }

    // Material Balance & Captured Tray Update
    function updateCapturedTrays(ply) {
      const caps = capturesHistory[ply] || { white: [], black: [] };
      const topCapturedEl = document.getElementById('topCaptured');
      const bottomCapturedEl = document.getElementById('bottomCaptured');
      const topMatDiff = document.getElementById('topMatDiff');
      const bottomMatDiff = document.getElementById('bottomMatDiff');

      const pieceGlyphs = {
        'p': '♟', 'n': '♞', 'b': '♝', 'r': '♜', 'q': '♛',
        'P': '♙', 'N': '♘', 'B': '♗', 'R': '♖', 'Q': '♕'
      };

      const rookieIsWhite = !currentGameData || currentGameData.rookie_color !== 'black';

      // White captures black pieces; Black captures white pieces
      const whiteCaps = caps.white.map(p => pieceGlyphs[p.toLowerCase()] || p).join('');
      const blackCaps = caps.black.map(p => pieceGlyphs[p.toUpperCase()] || p).join('');

      let whiteScore = 0, blackScore = 0;
      caps.white.forEach(p => whiteScore += (PIECE_VALS[p.toLowerCase()] || 0));
      caps.black.forEach(p => blackScore += (PIECE_VALS[p.toLowerCase()] || 0));

      const diff = whiteScore - blackScore;

      if (rookieIsWhite) {
        bottomCapturedEl.textContent = whiteCaps;
        topCapturedEl.textContent = blackCaps;
        if (diff > 0) {
          bottomMatDiff.textContent = `+${diff}`;
          bottomMatDiff.style.display = 'inline-block';
          topMatDiff.style.display = 'none';
        } else if (diff < 0) {
          topMatDiff.textContent = `+${Math.abs(diff)}`;
          topMatDiff.style.display = 'inline-block';
          bottomMatDiff.style.display = 'none';
        } else {
          bottomMatDiff.style.display = 'none';
          topMatDiff.style.display = 'none';
        }
      } else {
        bottomCapturedEl.textContent = blackCaps;
        topCapturedEl.textContent = whiteCaps;
        if (diff < 0) {
          bottomMatDiff.textContent = `+${Math.abs(diff)}`;
          bottomMatDiff.style.display = 'inline-block';
          topMatDiff.style.display = 'none';
        } else if (diff > 0) {
          topMatDiff.textContent = `+${diff}`;
          topMatDiff.style.display = 'inline-block';
          bottomMatDiff.style.display = 'none';
        } else {
          bottomMatDiff.style.display = 'none';
          topMatDiff.style.display = 'none';
        }
      }
    }

    // Player HUD, Clocks & Turn Lighting
    function updateClockHUD(ply) {
      const rookieIsWhite = !currentGameData || currentGameData.rookie_color !== 'black';
      const isWhiteTurn = (ply % 2 === 0);

      const topCard = document.getElementById('topPlayerCard');
      const bottomCard = document.getElementById('bottomPlayerCard');
      const topClock = document.getElementById('topClock');
      const bottomClock = document.getElementById('bottomClock');

      const isRookieTurn = (rookieIsWhite && isWhiteTurn) || (!rookieIsWhite && !isWhiteTurn);

      if (isRookieTurn) {
        bottomCard.classList.add('active-turn');
        bottomClock.classList.add('clock-active');
        topCard.classList.remove('active-turn');
        topClock.classList.remove('clock-active');
      } else {
        topCard.classList.add('active-turn');
        topClock.classList.add('clock-active');
        bottomCard.classList.remove('active-turn');
        bottomClock.classList.remove('clock-active');
      }
    }

    // Board Stepping Controls
    function stepToMove(ply) {
      if (ply < 0) ply = 0;
      if (ply >= boardHistory.length) ply = boardHistory.length - 1;
      currentPly = ply;
      renderBoard(currentPly);
    }

    function stepMove(delta) {
      stepToMove(currentPly + delta);
    }

    function stepToLive() {
      stepToMove(boardHistory.length - 1);
    }

    function toggleBoardFlip() {
      boardFlipped = !boardFlipped;
      renderBoard(currentPly);
    }

    function toggleAutoplay() {
      const btn = document.getElementById('autoplayBtn');
      if (autoplayInterval) {
        clearInterval(autoplayInterval);
        autoplayInterval = null;
        btn.textContent = '▶';
        btn.title = 'Play Autoplay';
      } else {
        if (currentPly >= boardHistory.length - 1) currentPly = 0;
        btn.textContent = '⏸';
        btn.title = 'Pause Autoplay';
        autoplayInterval = setInterval(() => {
          if (currentPly < boardHistory.length - 1) {
            stepMove(1);
          } else {
            toggleAutoplay();
          }
        }, 850);
      }
    }

    // Move notation table click highlight
    function highlightActiveMoveInTable(ply) {
      const rows = document.querySelectorAll('.move-row');
      rows.forEach(r => r.classList.remove('active'));
      if (ply > 0) {
        const targetRow = document.getElementById(`ply-row-${Math.ceil(ply / 2)}`);
        if (targetRow) {
          targetRow.classList.add('active');
          targetRow.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
        }
      }
    }

    // Populate Moves Table
    function populateMovesTable(movesData, rawMoves) {
      const tbody = document.getElementById('movesTbody');
      tbody.innerHTML = '';

      if (!rawMoves || rawMoves.length === 0) {
        tbody.innerHTML = '<tr><td colspan="3" style="text-align:center; color:var(--text-muted); padding:16px;">No moves recorded.</td></tr>';
        return;
      }

      const totalMoves = Math.ceil(rawMoves.length / 2);
      for (let m = 1; m <= totalMoves; m++) {
        const tr = document.createElement('tr');
        tr.className = 'move-row';
        tr.id = `ply-row-${m}`;

        const whiteIdx = (m - 1) * 2;
        const blackIdx = whiteIdx + 1;

        const whiteMove = rawMoves[whiteIdx] || '';
        const blackMove = rawMoves[blackIdx] || '';

        const whiteData = (movesData && movesData[whiteIdx]) ? movesData[whiteIdx] : {};
        const blackData = (movesData && movesData[blackIdx]) ? movesData[blackIdx] : {};

        const whiteEval = whiteData.eval ? `<span class="move-eval-tag">${whiteData.eval}</span>` : '';
        const blackEval = blackData.eval ? `<span class="move-eval-tag">${blackData.eval}</span>` : '';

        tr.innerHTML = `
          <td style="color:var(--text-muted); font-size:11px;">${m}.</td>
          <td onclick="stepToMove(${whiteIdx + 1})">${whiteMove} ${whiteEval}</td>
          <td onclick="stepToMove(${blackIdx + 1})">${blackMove} ${blackEval}</td>
        `;
        tbody.appendChild(tr);
      }
    }

    // Populate Search Iterations Table
    function populateIterationsTable(iterations) {
      const tbody = document.getElementById('iterationsTbody');
      tbody.innerHTML = '';

      if (!iterations || iterations.length === 0) {
        tbody.innerHTML = '<tr><td colspan="6" style="text-align:center; color:var(--text-muted); padding:12px;">No iterations recorded.</td></tr>';
        return;
      }

      iterations.forEach(it => {
        const tr = document.createElement('tr');
        const scoreColor = (it.score_cp > 50) ? '#38bdf8' : (it.score_cp < -50) ? '#f87171' : '#cbd5e1';
        const pvStr = (it.pv && it.pv.length) ? it.pv.slice(0, 6).join(' ') : '—';
        tr.innerHTML = `
          <td><strong style="color:var(--accent-cyan);">D${it.depth}</strong></td>
          <td style="color:${scoreColor}; font-weight:700;">${it.score_display || (it.score_cp ? (it.score_cp/100).toFixed(2) : '0.00')}</td>
          <td>${(it.nodes || 0).toLocaleString()}</td>
          <td>${Math.round((it.nps || 0) / 1000)}k</td>
          <td>${it.time_ms || 0}ms</td>
          <td style="color:var(--text-muted);">${pvStr}</td>
        `;
        tbody.appendChild(tr);
      });
    }

    // Render Eval SVG Chart
    function renderEvalChart(evalHistory) {
      if (!evalHistory || evalHistory.length < 2) return;
      const w = 700;
      const h = 130;
      const midY = 65;
      const maxCp = 750;
      const step = w / (evalHistory.length - 1);

      let pathD = `M 0 ${midY - (evalHistory[0] / maxCp * 50)}`;
      let areaD = `M 0 65 L 0 ${midY - (evalHistory[0] / maxCp * 50)}`;

      for (let i = 1; i < evalHistory.length; i++) {
        const val = Math.max(-maxCp, Math.min(maxCp, evalHistory[i]));
        const y = Math.max(8, Math.min(122, midY - (val / maxCp * 50)));
        const x = i * step;
        pathD += ` L ${x.toFixed(1)} ${y.toFixed(1)}`;
        areaD += ` L ${x.toFixed(1)} ${y.toFixed(1)}`;
      }

      areaD += ` L ${w} 65 Z`;
      document.getElementById('chartPath').setAttribute('d', pathD);
      document.getElementById('chartArea').setAttribute('d', areaD);
    }

    // Copy FEN to clipboard
    function copyFEN() {
      const board = boardHistory[currentPly] || createInitialBoard();
      let fen = '';
      for (let r = 0; r < 8; r++) {
        let empty = 0;
        for (let c = 0; c < 8; c++) {
          const p = board[r][c];
          if (!p) {
            empty++;
          } else {
            if (empty > 0) { fen += empty; empty = 0; }
            fen += p;
          }
        }
        if (empty > 0) fen += empty;
        if (r < 7) fen += '/';
      }
      const side = (currentPly % 2 === 0) ? 'w' : 'b';
      fen += ` ${side} KQkq - 0 1`;

      navigator.clipboard.writeText(fen).then(() => {
        showToast('📋 FEN copied to clipboard!');
      }).catch(() => {
        showToast('FEN: ' + fen);
      });
    }

    // Download PGN
    function downloadPGN() {
      const gid = (currentGameData && currentGameData.game_id) ? currentGameData.game_id : 'game';
      window.open(`/api/pgn?id=${gid}`, '_blank');
    }

    function showToast(msg) {
      const t = document.getElementById('toastMsg');
      t.textContent = msg;
      t.classList.add('show');
      setTimeout(() => t.classList.remove('show'), 2200);
    }

    // Switch active inspected game
    async function switchGame(gameId) {
      selectedGameId = gameId;
      if (gameId === 'live') {
        updateLiveDashboard();
      } else {
        try {
          const res = await fetch(`/api/game?id=${gameId}`);
          const data = await res.json();
          if (data && data.game_id) {
            applyGameData(data);
          }
        } catch (err) {
          console.error('Error switching game:', err);
        }
      }
    }

    // Apply structured game data to dashboard
    function applyGameData(d) {
      currentGameData = d;

      // Status text
      const statusText = document.getElementById('statusText');
      const liveStatus = document.getElementById('liveStatus');
      const lichessBtn = document.getElementById('lichessBtn');
      const isGameActive = d.is_live || (d.status && d.status.toLowerCase().includes('start'));
      if (isGameActive) {
        statusText.textContent = 'LIVE IN PLAY';
        statusText.style.color = 'var(--accent-emerald)';
        if (liveStatus) {
          liveStatus.style.borderColor = 'rgba(16, 185, 129, 0.4)';
          liveStatus.style.background = 'rgba(16, 185, 129, 0.1)';
        }
      } else {
        statusText.textContent = d.status || 'STANDBY';
        statusText.style.color = 'var(--accent-amber, #f59e0b)';
        if (liveStatus) {
          liveStatus.style.borderColor = 'rgba(245, 158, 11, 0.3)';
          liveStatus.style.background = 'rgba(245, 158, 11, 0.08)';
        }
      }
      if (d.game_id) {
        lichessBtn.href = d.url || `https://lichess.org/${d.game_id}`;
      }

      // Players setup
      const isBlack = (d.rookie_color === 'black');
      boardFlipped = isBlack; // Auto-set board perspective to match Rookie

      if (isBlack) {
        document.getElementById('topPlayerName').textContent = d.opponent || d.white_player || 'White Player';
        document.getElementById('topPlayerColor').textContent = '⚪ White';
        document.getElementById('bottomPlayerName').textContent = 'Rooky01 (Rookie L6)';
        document.getElementById('bottomPlayerColor').textContent = '⚫ Black';
      } else {
        document.getElementById('topPlayerName').textContent = d.opponent || d.black_player || 'Black Player';
        document.getElementById('topPlayerColor').textContent = '⚫ Black';
        document.getElementById('bottomPlayerName').textContent = 'Rooky01 (Rookie L6)';
        document.getElementById('bottomPlayerColor').textContent = '⚪ White';
      }

      // Format clocks
      if (d.clock_remaining_ms) {
        const s = Math.floor(d.clock_remaining_ms / 1000);
        const m = Math.floor(s / 60);
        const remS = s % 60;
        document.getElementById('bottomClock').textContent = `${m}:${remS < 10 ? '0' : ''}${remS}`;
      }
      if (d.opp_clock_ms) {
        const s = Math.floor(d.opp_clock_ms / 1000);
        const m = Math.floor(s / 60);
        const remS = s % 60;
        document.getElementById('topClock').textContent = `${m}:${remS < 10 ? '0' : ''}${remS}`;
      }

      // Metrics
      document.getElementById('valPly').textContent = (d.ply || 0) + (d.phase ? ` (${d.phase})` : '');
      document.getElementById('valDepth').textContent = d.depth || 0;
      document.getElementById('valNodes').textContent = (d.nodes || 0).toLocaleString();
      document.getElementById('valNps').textContent = d.nps ? Math.round(d.nps / 1000) + 'k' : '0k';

      // Advantage & Eval
      const sc = d.score_cp || 0;
      const evalBadge = document.getElementById('evalBadge');
      if (d.is_mate) {
        evalBadge.textContent = 'M' + (d.mate_in || 1);
      } else {
        evalBadge.textContent = (sc >= 0 ? '+' : '') + (sc / 100).toFixed(2);
      }

      let whitePct = 50 + (sc / 900) * 50;
      whitePct = Math.max(4, Math.min(96, whitePct));
      const blackPct = 100 - whitePct;
      document.getElementById('whiteBar').style.width = whitePct + '%';
      document.getElementById('blackBar').style.width = blackPct + '%';
      document.getElementById('whitePct').textContent = Math.round(whitePct) + '%';
      document.getElementById('blackPct').textContent = Math.round(blackPct) + '%';

      // Cognitive explainability
      document.getElementById('chosenMove').textContent = d.bestmove || '—';
      document.getElementById('intentPill').textContent = (d.intent_symbol || '🧩') + ' ' + (d.intent_label || d.intent || 'Positional');
      document.getElementById('stoppingPill').textContent = (d.stopping_symbol || '⏱️') + ' ' + (d.stopping_label || d.stopping_reason || 'Search Complete');
      document.getElementById('stoppingDetail').textContent = d.stopping_detail || d.intent_detail || 'Calculating tactical paths...';
      document.getElementById('pvBox').textContent = 'PV Forecast: ' + (d.pv && d.pv.length ? d.pv.join(' ') : '—');

      // Iterations table
      populateIterationsTable(d.iterations || []);

      // Radar & Quality
      const qc = d.quality_counts || {};
      document.getElementById('cntBest').textContent = qc.best || 0;
      document.getElementById('cntExcellent').textContent = qc.excellent || 0;
      document.getElementById('cntInacc').textContent = qc.inaccuracy || 0;
      document.getElementById('cntBlunder').textContent = qc.blunder || 0;
      document.getElementById('accVal').textContent = (d.accuracy_pct || d.accuracy || 0).toFixed(1) + '%';
      document.getElementById('acplVal').textContent = (d.acpl || d.current_acpl || 0).toFixed(1) + ' cp';

      // Eval chart
      renderEvalChart(d.eval_history || []);

      // Compute board states from moves
      const moves = d.moves || [];
      computeGamePositions(moves);
      populateMovesTable(d.moves_data, moves);

      // Step to the latest move
      stepToMove(moves.length);
    }

    // Main Live Polling Function
    async function updateLiveDashboard() {
      if (selectedGameId !== 'live') return;
      try {
        const res = await fetch('/api/live');
        const d = await res.json();
        applyGameData(d);

        // Update Career stats
        const c = d.career || {};
        document.getElementById('cGames').textContent = c.games_played || 0;
        document.getElementById('cRecord').textContent = `${c.wins || 0}W / ${c.draws || 0}D / ${c.losses || 0}L`;
        document.getElementById('cWinRate').textContent = (c.win_rate || 0).toFixed(1) + '%';
        document.getElementById('cAccuracy').textContent = (c.avg_accuracy || 0).toFixed(1) + '%';

        // Update game selector dropdown
        const sel = document.getElementById('gameSelector');
        if (d.available_games && d.available_games.length > 0 && sel.options.length <= 1) {
          d.available_games.forEach(g => {
            const opt = document.createElement('option');
            opt.value = g.game_id;
            opt.textContent = `Game ${g.game_id} vs ${g.opponent} (${g.result || 'Report'})`;
            sel.appendChild(opt);
          });
        }

        // Recent Games List
        const recList = document.getElementById('recentGamesList');
        if (d.available_games && d.available_games.length > 0) {
          recList.innerHTML = '';
          d.available_games.slice(0, 5).forEach(g => {
            const chip = document.createElement('div');
            chip.className = 'recent-game-chip';
            const badgeClass = g.winner === g.color || g.result === '0-1' && g.color === 'black' || g.result === '1-0' && g.color === 'white' ? 'badge-win' : (g.result === '1/2-1/2' ? 'badge-draw' : 'badge-loss');
            chip.innerHTML = `
              <div>
                <strong>${g.game_id}</strong> vs ${g.opponent}
                <div style="color:var(--text-muted); font-size:11px;">Played ${g.color} • ${g.plies} plies</div>
              </div>
              <div style="text-align:right;">
                <span class="${badgeClass}">${g.result || '0-1'}</span>
                <div style="font-size:11px; color:var(--accent-cyan);">${g.accuracy ? g.accuracy + '%' : 'View'}</div>
              </div>
            `;
            chip.onclick = () => {
              sel.value = g.game_id;
              switchGame(g.game_id);
            };
            recList.appendChild(chip);
          });
        }
      } catch (err) {
        console.error('Error updating live dashboard:', err);
      }
    }

    // Keyboard navigation (Arrow keys to step moves)
    window.addEventListener('keydown', (e) => {
      if (e.key === 'ArrowLeft') {
        stepMove(-1);
      } else if (e.key === 'ArrowRight') {
        stepMove(1);
      } else if (e.key === 'Home') {
        stepToMove(0);
      } else if (e.key === 'End') {
        stepToLive();
      }
    });

    // Initial load and live poll loop
    updateLiveDashboard();
    setInterval(() => {
      if (selectedGameId === 'live') {
        updateLiveDashboard();
      }
    }, 1500);
  </script>
</body>
</html>
"""


class DashboardHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        parsed = urlparse(self.path)
        path = parsed.path
        query = parse_qs(parsed.query)

        if path == "/" or path == "/index.html":
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write(DASHBOARD_HTML.encode("utf-8"))

        elif path == "/api/live":
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            data = get_live_data()
            self.wfile.write(json.dumps(data).encode("utf-8"))

        elif path == "/api/game":
            gid = query.get("id", [""])[0]
            if not gid:
                self.send_response(400)
                self.end_headers()
                return
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            game_data = get_game_data(gid)
            self.wfile.write(json.dumps(game_data).encode("utf-8"))

        elif path == "/api/pgn":
            gid = query.get("id", [""])[0]
            pgn_path = os.path.join(REPORTS_DIR, f"game_{gid}.pgn")
            if os.path.isfile(pgn_path):
                self.send_response(200)
                self.send_header("Content-Type", "application/x-chess-pgn")
                self.send_header("Content-Disposition", f'attachment; filename="game_{gid}.pgn"')
                self.end_headers()
                with open(pgn_path, "rb") as f:
                    self.wfile.write(f.read())
            else:
                self.send_response(404)
                self.end_headers()

        elif path == "/api/career":
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            career = get_career_summary()
            self.wfile.write(json.dumps(career).encode("utf-8"))

        elif path == "/api/games":
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            games = list_available_games()
            self.wfile.write(json.dumps(games).encode("utf-8"))

        else:
            self.send_response(404)
            self.end_headers()

    def log_message(self, format, *args):
        # Silence default access logging to avoid terminal clutter
        pass


def run_server(port: int = 8080):
    for p in range(port, port + 10):
        try:
            server = HTTPServer(("0.0.0.0", p), DashboardHandler)
            logger.info("=" * 65)
            logger.info("♟️  ROOKIE OVERHAULED STATISTICAL & BOARD DASHBOARD READY")
            logger.info(f"👉 Open in your browser: http://localhost:{p}")
            logger.info(f"👉 Or view from network: http://0.0.0.0:{p}")
            logger.info("=" * 65)
            server.serve_forever()
            return
        except OSError:
            logger.warning(f"Port {p} is in use, trying {p + 1}...")
    logger.error("Could not bind to any port.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Rookie Web Statistical & Board Dashboard")
    parser.add_argument("--port", type=int, default=8080, help="Port to listen on (default: 8080)")
    args = parser.parse_args()
    try:
        run_server(args.port)
    except KeyboardInterrupt:
        logger.info("Dashboard server stopped.")
