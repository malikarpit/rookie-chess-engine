#!/usr/bin/env python3
"""
web_dashboard.py — Real-Time Web Statistical Dashboard for Rookie (Level 6).

Runs a standalone, zero-dependency local web server at http://localhost:8080.
Provides live interactive telemetry, eval trajectories, move explainability cards,
blunder radar, and career statistics in a dark-mode glassmorphic interface.

Usage:
    python3 analytics/web_dashboard.py
    python3 analytics/web_dashboard.py --port 8080
"""

import os
import sys
import json
import time
import socket
import logging
import argparse
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import urlparse
import urllib.request

# Setup paths
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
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
    for p in [os.path.join(PROJECT_ROOT, ".env"), os.path.join(PROJECT_ROOT, "deployment", ".env"), ".env"]:
        if os.path.isfile(p):
            try:
                with open(p, "r", encoding="utf-8") as f:
                    for line in f:
                        line = line.strip()
                        if line and not line.startswith("#") and "=" in line:
                            k, v = line.split("=", 1)
                            if k.strip() == "LICHESS_TOKEN":
                                return v.strip().strip("'\"")
            except Exception:
                pass
    return ""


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
                if data.get("status") == "started" and updated_ago < 300:
                    has_fresh_local = True
                elif data.get("status") in ("finished", "completed") and updated_ago < 60:
                    has_fresh_local = True
        except Exception:
            pass

    # If local file is not actively updating, poll Lichess directly
    if not has_fresh_local:
        token = get_token()
        if token:
            try:
                req = urllib.request.Request(
                    "https://lichess.org/api/account/playing",
                    headers={"Authorization": f"Bearer {token}"}
                )
                with urllib.request.urlopen(req, timeout=2) as resp:
                    active = json.loads(resp.read().decode("utf-8"))
                    games = active.get("nowPlaying", [])
                    if games:
                        g = games[0]
                        gid = g.get("gameId", "")
                        data["game_id"] = gid
                        data["status"] = "started"
                        data["opponent"] = g.get("opponent", {}).get("username", "Unknown")
                        data["color"] = g.get("color", "white")
                        data["is_my_turn"] = g.get("isMyTurn", False)
                        data["last_move"] = g.get("lastMove", "")
                        data["url"] = f"https://lichess.org/{gid}"

                        # Fetch moves and clocks from game export
                        try:
                            exp_req = urllib.request.Request(
                                f"https://lichess.org/game/export/{gid}?clocks=true&evals=true",
                                headers={"Accept": "application/json"}
                            )
                            with urllib.request.urlopen(exp_req, timeout=2) as exp_resp:
                                exp = json.loads(exp_resp.read().decode("utf-8"))
                                moves = exp.get("moves", "").split()
                                data["ply"] = len(moves)
                                data["bestmove"] = moves[-1] if moves else "—"
                                data["intent_label"] = "Live Tournament Move"
                                data["intent_symbol"] = "⚔️"
                                data["stopping_label"] = "Deep Search Complete"
                                data["stopping_symbol"] = "⏱️"
                                data["stopping_detail"] = f"Playing {data.get('color')} vs @{data.get('opponent')}"
                                data["updated_at"] = now
                        except Exception:
                            pass
                    else:
                        # No game currently playing — show most recent game from ledger
                        career = get_career_summary()
                        if career.get("recent_games"):
                            last_g = career["recent_games"][0]
                            data["game_id"] = last_g.get("game_id", "")
                            data["status"] = f"COMPLETED ({last_g.get('result', '')})"
                            data["opponent"] = last_g.get("opponent", "Opponent")
                            data["color"] = last_g.get("rookie_color", "white")
                            data["ply"] = last_g.get("total_plies", 0)
                            data["depth"] = int(last_g.get("avg_depth", 0))
                            data["nps"] = last_g.get("avg_nps", 0)
                            data["intent_label"] = "Post-Game Analysis"
                            data["intent_symbol"] = "🏁"
                            data["stopping_label"] = f"Accuracy: {last_g.get('accuracy_pct', 0)}% (ACPL: {last_g.get('acpl', 0)} cp)"
                            data["stopping_symbol"] = "📊"
                            data["stopping_detail"] = f"Game concluded with result: {last_g.get('result', '')}. Report saved to analytics/reports/."
                            data["url"] = f"https://lichess.org/{data['game_id']}"
            except Exception as e:
                logger.debug(f"Could not poll Lichess: {e}")

    # Attach career summary
    data["career"] = get_career_summary()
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

            eco = e.get("opening_eco") or e.get("opening_name") or "Unknown"
            summary["openings"][eco] = summary["openings"].get(eco, 0) + 1

        total = summary["games_played"]
        summary["win_rate"] = round((summary["wins"] + 0.5 * summary["draws"]) / total * 100, 1) if total > 0 else 0.0
        summary["recent_games"] = entries[-5:][::-1]
    except Exception as e:
        logger.debug(f"Error loading career ledger: {e}")

    return summary


DASHBOARD_HTML = """<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Rookie Engine — Live Statistical Dashboard</title>
  <link rel="preconnect" href="https://fonts.googleapis.com">
  <link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
  <link href="https://fonts.googleapis.com/css2?family=Outfit:wght@300;400;500;600;700;800&family=JetBrains+Mono:wght@400;500;600&display=swap" rel="stylesheet">
  <style>
    :root {
      --bg-primary: #0a0e17;
      --bg-surface: rgba(18, 26, 43, 0.7);
      --bg-card: rgba(26, 38, 64, 0.5);
      --border: rgba(255, 255, 255, 0.08);
      --border-highlight: rgba(79, 140, 255, 0.3);
      --text-main: #f0f4fc;
      --text-muted: #8a9bb8;
      --accent-blue: #3b82f6;
      --accent-cyan: #06b6d4;
      --accent-green: #10b981;
      --accent-amber: #f59e0b;
      --accent-rose: #f43f5e;
      --accent-purple: #8b5cf6;
      --glow-blue: rgba(59, 130, 246, 0.18);
    }

    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: 'Outfit', -apple-system, sans-serif;
      background: radial-gradient(circle at 10% 20%, #0d1527 0%, #070a12 90%);
      color: var(--text-main);
      min-height: 100vh;
      padding: 24px;
      overflow-x: hidden;
    }

    /* Top Bar */
    header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 24px;
      padding: 16px 24px;
      background: var(--bg-surface);
      backdrop-filter: blur(16px);
      border: 1px solid var(--border);
      border-radius: 16px;
      box-shadow: 0 8px 32px rgba(0,0,0,0.37);
    }
    .brand {
      display: flex;
      align-items: center;
      gap: 14px;
    }
    .brand-logo {
      font-size: 28px;
      background: linear-gradient(135deg, #38bdf8, #818cf8);
      -webkit-background-clip: text;
      -webkit-text-fill-color: transparent;
      font-weight: 800;
      letter-spacing: -0.5px;
    }
    .brand-badge {
      font-size: 11px;
      padding: 4px 10px;
      border-radius: 20px;
      font-weight: 600;
      background: rgba(59, 130, 246, 0.15);
      border: 1px solid rgba(59, 130, 246, 0.3);
      color: #60a5fa;
      letter-spacing: 0.5px;
      text-transform: uppercase;
    }
    .live-status {
      display: flex;
      align-items: center;
      gap: 8px;
      font-weight: 600;
      font-size: 13px;
    }
    .pulse-dot {
      width: 10px;
      height: 10px;
      border-radius: 50%;
      background: var(--accent-green);
      box-shadow: 0 0 12px var(--accent-green);
      animation: pulse 1.8s infinite;
    }
    @keyframes pulse {
      0%, 100% { opacity: 1; transform: scale(1); }
      50% { opacity: 0.4; transform: scale(1.2); }
    }

    /* Grid Layout */
    .dashboard-grid {
      display: grid;
      grid-template-columns: 1fr 380px;
      gap: 24px;
    }

    /* Cards */
    .card {
      background: var(--bg-surface);
      backdrop-filter: blur(16px);
      border: 1px solid var(--border);
      border-radius: 16px;
      padding: 22px;
      margin-bottom: 24px;
      box-shadow: 0 8px 30px rgba(0,0,0,0.25);
      transition: border-color 0.2s;
    }
    .card:hover {
      border-color: var(--border-highlight);
    }
    .card-title {
      font-size: 14px;
      text-transform: uppercase;
      letter-spacing: 1px;
      color: var(--text-muted);
      font-weight: 600;
      margin-bottom: 16px;
      display: flex;
      align-items: center;
      gap: 8px;
    }

    /* Advantage Bar */
    .eval-container {
      display: flex;
      flex-direction: column;
      gap: 10px;
    }
    .eval-labels {
      display: flex;
      justify-content: space-between;
      font-size: 13px;
      font-weight: 600;
    }
    .eval-bar-wrap {
      width: 100%;
      height: 28px;
      background: #1e293b;
      border-radius: 14px;
      overflow: hidden;
      display: flex;
      position: relative;
      border: 1px solid var(--border);
    }
    .eval-bar-white {
      height: 100%;
      background: linear-gradient(90deg, #f8fafc, #e2e8f0);
      transition: width 0.5s ease-out;
      display: flex;
      align-items: center;
      justify-content: flex-end;
      padding-right: 12px;
      color: #0f172a;
      font-weight: 700;
      font-size: 12px;
    }
    .eval-bar-black {
      height: 100%;
      background: #0f172a;
      transition: width 0.5s ease-out;
      display: flex;
      align-items: center;
      padding-left: 12px;
      color: #f8fafc;
      font-weight: 700;
      font-size: 12px;
    }
    .eval-center-mark {
      position: absolute;
      left: 50%;
      top: 0;
      bottom: 0;
      width: 2px;
      background: rgba(255,255,255,0.4);
      z-index: 2;
    }

    /* Decision Card */
    .decision-box {
      background: var(--bg-card);
      border-radius: 14px;
      padding: 18px;
      border-left: 4px solid var(--accent-blue);
      margin-top: 12px;
    }
    .move-headline {
      display: flex;
      align-items: center;
      gap: 12px;
      margin-bottom: 12px;
    }
    .move-badge {
      font-family: 'JetBrains Mono', monospace;
      font-size: 20px;
      font-weight: 700;
      background: rgba(59, 130, 246, 0.2);
      color: #93c5fd;
      padding: 4px 12px;
      border-radius: 8px;
    }
    .intent-pill {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 4px 12px;
      background: rgba(16, 185, 129, 0.15);
      border: 1px solid rgba(16, 185, 129, 0.3);
      color: #34d399;
      font-weight: 600;
      font-size: 13px;
      border-radius: 20px;
    }
    .stopping-pill {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 4px 12px;
      background: rgba(245, 158, 11, 0.15);
      border: 1px solid rgba(245, 158, 11, 0.3);
      color: #fbbf24;
      font-weight: 600;
      font-size: 13px;
      border-radius: 20px;
    }
    .detail-text {
      color: var(--text-muted);
      font-size: 13px;
      line-height: 1.5;
      margin-top: 6px;
    }
    .pv-line {
      font-family: 'JetBrains Mono', monospace;
      font-size: 13px;
      color: #94a3b8;
      background: rgba(0, 0, 0, 0.25);
      padding: 8px 12px;
      border-radius: 8px;
      margin-top: 10px;
      overflow-x: auto;
      white-space: nowrap;
    }

    /* Metric Counters */
    .metric-grid {
      display: grid;
      grid-template-columns: repeat(4, 1fr);
      gap: 16px;
      margin-top: 16px;
    }
    .metric-item {
      background: var(--bg-card);
      padding: 14px;
      border-radius: 12px;
      border: 1px solid var(--border);
    }
    .metric-label {
      font-size: 11px;
      color: var(--text-muted);
      text-transform: uppercase;
      font-weight: 600;
      letter-spacing: 0.5px;
    }
    .metric-val {
      font-size: 20px;
      font-weight: 700;
      color: var(--text-main);
      margin-top: 4px;
      font-family: 'JetBrains Mono', monospace;
    }

    /* SVG Chart */
    .chart-container {
      margin-top: 16px;
      height: 150px;
      position: relative;
    }
    svg { width: 100%; height: 100%; }

    /* Side Column / Career */
    .stat-row {
      display: flex;
      justify-content: space-between;
      align-items: center;
      padding: 10px 0;
      border-bottom: 1px solid var(--border);
      font-size: 14px;
    }
    .stat-row:last-child { border-bottom: none; }
    .stat-name { color: var(--text-muted); }
    .stat-value { font-weight: 600; font-family: 'JetBrains Mono', monospace; }

    .opening-pill {
      display: flex;
      justify-content: space-between;
      padding: 8px 12px;
      background: var(--bg-card);
      border-radius: 8px;
      margin-bottom: 8px;
      font-size: 13px;
    }

    .external-link {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      padding: 8px 14px;
      background: var(--accent-blue);
      color: #fff;
      text-decoration: none;
      border-radius: 8px;
      font-weight: 600;
      font-size: 13px;
      transition: opacity 0.2s;
    }
    .external-link:hover { opacity: 0.85; }
  </style>
</head>
<body>

  <header>
    <div class="brand">
      <div class="brand-logo">♟️ ROOKIE</div>
      <div class="brand-badge">Autonomous Grandmaster Telemetry</div>
    </div>
    <div style="display: flex; align-items: center; gap: 18px;">
      <div class="live-status" id="liveStatus">
        <div class="pulse-dot"></div>
        <span id="statusText">MONITORING</span>
      </div>
      <a id="lichessBtn" href="https://lichess.org/@/ArpitsBot/tv" target="_blank" class="external-link">
        Watch on Lichess ↗
      </a>
    </div>
  </header>

  <div class="dashboard-grid">
    <!-- Main Left Column -->
    <main>
      <!-- Advantage & Pulse Card -->
      <div class="card">
        <div class="card-title">⚖️ Real-Time Evaluation & Advantage Pulse</div>
        <div class="eval-container">
          <div class="eval-labels">
            <span id="whiteLabel">⚪ White (ArpitsBot)</span>
            <span id="evalBadge" style="font-family:'JetBrains Mono'; font-size:16px; color:#38bdf8;">+0.00</span>
            <span id="blackLabel">⚫ Black (Stockfish)</span>
          </div>
          <div class="eval-bar-wrap">
            <div class="eval-center-mark"></div>
            <div id="whiteBar" class="eval-bar-white" style="width: 50%;">50%</div>
            <div id="blackBar" class="eval-bar-black" style="width: 50%;">50%</div>
          </div>
        </div>

        <!-- Metric Grid -->
        <div class="metric-grid">
          <div class="metric-item">
            <div class="metric-label">Ply & Turn</div>
            <div class="metric-val" id="valPly">0</div>
          </div>
          <div class="metric-item">
            <div class="metric-label">Depth Reached</div>
            <div class="metric-val" id="valDepth">0</div>
          </div>
          <div class="metric-item">
            <div class="metric-label">Nodes Searched</div>
            <div class="metric-val" id="valNodes">0</div>
          </div>
          <div class="metric-item">
            <div class="metric-label">Throughput (NPS)</div>
            <div class="metric-val" id="valNps">0k</div>
          </div>
        </div>
      </div>

      <!-- Cognitive Explainability Card -->
      <div class="card">
        <div class="card-title">🧠 Cognitive Move Explainability ("Why This Move?")</div>
        <div class="decision-box">
          <div class="move-headline">
            <div class="move-badge" id="chosenMove">—</div>
            <div class="intent-pill" id="intentPill">📖 Book Theory</div>
            <div class="stopping-pill" id="stoppingPill">⏱️ Soft Limit</div>
          </div>
          <div class="detail-text" id="stoppingDetail">Engine reasoning and depth projection...</div>
          <div class="pv-line" id="pvLine">PV: —</div>
        </div>
      </div>

      <!-- Eval Trajectory Chart -->
      <div class="card">
        <div class="card-title">📈 Position Evaluation Trajectory (Turn-by-Turn)</div>
        <div class="chart-container">
          <svg id="evalChart" viewBox="0 0 700 150">
            <line x1="0" y1="75" x2="700" y2="75" stroke="rgba(255,255,255,0.15)" stroke-dasharray="4"/>
            <path id="chartPath" d="M 0 75 L 700 75" fill="none" stroke="#38bdf8" stroke-width="3"/>
          </svg>
        </div>
      </div>
    </main>

    <!-- Right Sidebar: Career & Meta-Evolution -->
    <aside>
      <div class="card">
        <div class="card-title">📊 Lifetime Career Ledger</div>
        <div class="stat-row">
          <span class="stat-name">Total Games</span>
          <span class="stat-value" id="cGames">0</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Record (W/D/L)</span>
          <span class="stat-value" id="cRecord">0W / 0D / 0L</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Win Rate</span>
          <span class="stat-value" id="cWinRate" style="color:var(--accent-green);">0.0%</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Avg Accuracy</span>
          <span class="stat-value" id="cAccuracy">0.0%</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Avg Centipawn Loss</span>
          <span class="stat-value" id="cAcpl">0.0 cp</span>
        </div>
      </div>

      <div class="card">
        <div class="card-title">📖 Opening Repertoire</div>
        <div id="openingsList">
          <div style="color:var(--text-muted); font-size:13px;">No openings recorded yet.</div>
        </div>
      </div>

      <div class="card">
        <div class="card-title">⚡ Time & Clock Health</div>
        <div class="stat-row">
          <span class="stat-name">Clock Buffer</span>
          <span class="stat-value" id="valClock">--:--</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Clock Status</span>
          <span class="stat-value" id="valClockHealth" style="color:var(--accent-green);">Healthy</span>
        </div>
        <div class="stat-row">
          <span class="stat-name">Branching Factor (EBF)</span>
          <span class="stat-value" id="valEbf">--</span>
        </div>
      </div>
    </aside>
  </div>

  <script>
    async function updateDashboard() {
      try {
        const res = await fetch('/api/live');
        const d = await res.json();

        // Status & Link
        const statusText = document.getElementById('statusText');
        const lichessBtn = document.getElementById('lichessBtn');
        if (d.status === 'started') {
          statusText.textContent = 'LIVE IN PLAY';
          statusText.style.color = 'var(--accent-green)';
          if (d.game_id) {
            lichessBtn.href = `https://lichess.org/${d.game_id}`;
          }
        } else {
          statusText.textContent = d.status ? d.status.toUpperCase() : 'IDLE';
          statusText.style.color = 'var(--text-muted)';
        }

        // Metrics
        document.getElementById('valPly').textContent = d.ply || 0;
        document.getElementById('valDepth').textContent = d.depth || 0;
        document.getElementById('valNodes').textContent = (d.nodes || 0).toLocaleString();
        document.getElementById('valNps').textContent = d.nps ? Math.round(d.nps / 1000) + 'k' : '0k';

        // Decision Card
        document.getElementById('chosenMove').textContent = d.bestmove || '—';
        document.getElementById('intentPill').textContent = (d.intent_symbol || '🧩') + ' ' + (d.intent_label || d.intent || 'Thinking');
        document.getElementById('stoppingPill').textContent = (d.stopping_symbol || '⏱️') + ' ' + (d.stopping_label || d.stopping_reason || 'Calculating');
        document.getElementById('stoppingDetail').textContent = d.stopping_detail || d.intent_detail || 'Awaiting next turn...';
        document.getElementById('pvLine').textContent = 'PV Forecast: ' + (d.pv && d.pv.length ? d.pv.join(' ') : '—');

        // Clocks & Health
        if (d.clock_remaining_ms) {
          const s = Math.floor(d.clock_remaining_ms / 1000);
          const m = Math.floor(s / 60);
          const remS = s % 60;
          document.getElementById('valClock').textContent = `${m}:${remS < 10 ? '0' : ''}${remS}`;
        }
        document.getElementById('valClockHealth').textContent = d.clock_health || 'Healthy';
        document.getElementById('valEbf').textContent = d.ebf ? d.ebf.toFixed(2) : '--';

        // Advantage Bar & Eval
        const sc = d.score_cp || 0;
        const evalBadge = document.getElementById('evalBadge');
        if (d.is_mate) {
          evalBadge.textContent = 'M' + d.mate_in;
        } else {
          evalBadge.textContent = (sc >= 0 ? '+' : '') + (sc / 100).toFixed(2);
        }

        // Clamped advantage 0..100%
        let whitePct = 50 + (sc / 1000) * 50;
        whitePct = Math.max(5, Math.min(95, whitePct));
        const blackPct = 100 - whitePct;
        document.getElementById('whiteBar').style.width = whitePct + '%';
        document.getElementById('whiteBar').textContent = Math.round(whitePct) + '%';
        document.getElementById('blackBar').style.width = blackPct + '%';
        document.getElementById('blackBar').textContent = Math.round(blackPct) + '%';

        // SVG Chart
        if (d.eval_history && d.eval_history.length >= 2) {
          const evals = d.eval_history;
          const w = 700;
          const h = 150;
          const step = w / (evals.length - 1);
          let dStr = `M 0 ${75 - (evals[0] / 800 * 60)}`;
          for (let i = 1; i < evals.length; i++) {
            const y = Math.max(10, Math.min(140, 75 - (evals[i] / 800 * 60)));
            dStr += ` L ${i * step} ${y}`;
          }
          document.getElementById('chartPath').setAttribute('d', dStr);
        }

        // Career Summary
        const c = d.career || {};
        document.getElementById('cGames').textContent = c.games_played || 0;
        document.getElementById('cRecord').textContent = `${c.wins || 0}W / ${c.draws || 0}D / ${c.losses || 0}L`;
        document.getElementById('cWinRate').textContent = (c.win_rate || 0).toFixed(1) + '%';
        document.getElementById('cAccuracy').textContent = (c.avg_accuracy || 0).toFixed(1) + '%';
        document.getElementById('cAcpl').textContent = (c.avg_acpl || 0).toFixed(1) + ' cp';

        // Openings List
        const opDiv = document.getElementById('openingsList');
        if (c.openings && Object.keys(c.openings).length) {
          opDiv.innerHTML = '';
          for (const [name, count] of Object.entries(c.openings).slice(0, 5)) {
            const p = document.createElement('div');
            p.className = 'opening-pill';
            p.innerHTML = `<span>${name}</span><strong>${count} games</strong>`;
            opDiv.appendChild(p);
          }
        }
      } catch (err) {
        console.error('Error updating dashboard:', err);
      }
    }

    updateDashboard();
    setInterval(updateDashboard, 1500);
  </script>
</body>
</html>
"""


class DashboardHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        parsed = urlparse(self.path)
        if parsed.path == "/" or parsed.path == "/index.html":
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write(DASHBOARD_HTML.encode("utf-8"))
        elif parsed.path == "/api/live":
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            data = get_live_data()
            self.wfile.write(json.dumps(data).encode("utf-8"))
        elif parsed.path == "/api/career":
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            career = get_career_summary()
            self.wfile.write(json.dumps(career).encode("utf-8"))
        else:
            self.send_response(404)
            self.end_headers()

    def log_message(self, format, *args):
        # Silence standard HTTP access logging to keep terminal clean
        pass


def run_server(port: int = 8080):
    # Auto-fallback if port is taken
    for p in range(port, port + 10):
        try:
            server = HTTPServer(("0.0.0.0", p), DashboardHandler)
            logger.info("=" * 65)
            logger.info(f"♟️  ROOKIE STATISTICAL DASHBOARD READY")
            logger.info(f"👉 Open in your browser: http://localhost:{p}")
            logger.info(f"👉 Or view from network: http://0.0.0.0:{p}")
            logger.info("=" * 65)
            server.serve_forever()
            return
        except OSError:
            logger.warning(f"Port {p} is in use, trying {p + 1}...")
    logger.error("Could not bind to any port.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Rookie Web Statistical Dashboard")
    parser.add_argument("--port", type=int, default=8080, help="Port to listen on (default: 8080)")
    args = parser.parse_args()
    try:
        run_server(args.port)
    except KeyboardInterrupt:
        logger.info("Dashboard server stopped.")
