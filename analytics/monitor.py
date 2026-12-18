#!/usr/bin/env python3
"""
monitor.py — Standalone Live Terminal TUI Monitor for Rookie.

Run in any separate terminal window/tab to follow live match statistics,
cognitive move explanations, and career stats in real time without a browser.

Usage:
    python3 analytics/monitor.py
"""

import os
import sys
import json
import time
import urllib.request

SCRIPT_DIR = os.path.dirname(os.path.realpath(__file__))
PROJECT_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, ".."))
LIVE_JSON = os.path.join(SCRIPT_DIR, "data", "live_game.json")
CAREER_JSONL = os.path.join(SCRIPT_DIR, "data", "career_ledger.jsonl")


def clear_screen():
    print("\033[2J\033[H", end="")


def load_live_state() -> dict:
    if os.path.isfile(LIVE_JSON):
        try:
            with open(LIVE_JSON, "r", encoding="utf-8") as f:
                return json.load(f)
        except Exception:
            pass
    return {}


def load_career_stats() -> dict:
    if not os.path.isfile(CAREER_JSONL):
        return {}
    try:
        entries = []
        with open(CAREER_JSONL, "r", encoding="utf-8") as f:
            for l in f:
                if l.strip():
                    try:
                        entries.append(json.loads(l))
                    except Exception:
                        continue
        if not entries:
            return {}
        def _is_win(e):
            res = str(e.get("result", "")).strip().lower()
            win = str(e.get("winner", "")).strip().lower()
            col = str(e.get("rookie_color", "")).strip().lower()
            plies = e.get("total_plies", 0)
            if win in ("white", "black"):
                return win == col
            if res == "1-0":
                return col == "white"
            if res == "0-1":
                return col == "black"
            if res == "mate" and plies > 0:
                last_m = "white" if plies % 2 == 1 else "black"
                return last_m == col
            return False

        def _is_draw(e):
            res = str(e.get("result", "")).strip().lower()
            win = str(e.get("winner", "")).strip().lower()
            return win == "draw" or res in ("1/2-1/2", "draw", "stalemate")

        wins = sum(1 for e in entries if _is_win(e))
        draws = sum(1 for e in entries if _is_draw(e))
        losses = len(entries) - wins - draws
        accs = [e.get("accuracy_pct", 0) for e in entries if "accuracy_pct" in e]
        acpls = [e.get("acpl", 0) for e in entries if "acpl" in e]
        return {
            "total": len(entries),
            "wins": wins,
            "draws": draws,
            "losses": losses,
            "acc": sum(accs)/len(accs) if accs else 0,
            "acpl": sum(acpls)/len(acpls) if acpls else 0
        }
    except Exception:
        return {}


def render_advantage_bar(score_cp: int, width: int = 50) -> str:
    clamped = max(-500, min(500, score_cp))
    center = width // 2
    pos = center + int(clamped / 500 * center)
    pos = max(0, min(width - 1, pos))
    bar = list("░" * width)
    if score_cp >= 0:
        for i in range(center, pos + 1):
            bar[i] = "█"
    else:
        for i in range(pos, center + 1):
            bar[i] = "█"
    return "".join(bar)


def main():
    try:
        while True:
            clear_screen()
            live = load_live_state()
            career = load_career_stats()

            gid = live.get("game_id", "Awaiting Game...")
            status = live.get("status", "idle").upper()
            ply = live.get("ply", 0)
            bestmove = live.get("bestmove", "—")
            depth = live.get("depth", 0)
            sc = live.get("score_cp", 0)
            is_mate = live.get("is_mate", False)
            mate_in = live.get("mate_in", 0)
            intent = live.get("intent_label", live.get("intent", "—"))
            intent_sym = live.get("intent_symbol", "🧩")
            stop_reason = live.get("stopping_label", live.get("stopping_reason", "—"))
            stop_sym = live.get("stopping_symbol", "⏱️")
            stop_detail = live.get("stopping_detail", "")
            nodes = live.get("nodes", 0)
            time_ms = live.get("time_ms", 0)
            nps = live.get("nps", 0)
            ebf = live.get("ebf", 0.0)
            clk_ms = live.get("clock_remaining_ms", 0)
            pv = " ".join(live.get("pv", [])) or "—"

            eval_str = f"M{mate_in}" if is_mate else f"{sc/100:+.2f}"
            clk_str = f"{clk_ms//60000}:{(clk_ms%60000)//1000:02d}" if clk_ms else "--:--"

            print("=" * 68)
            print(f"       ♟️  ROOKIE LIVE STATISTICAL MONITOR  [{status}]")
            print("=" * 68)
            print(f" Game ID      : {gid} | Ply: {ply} | Clock: {clk_str}")
            print("-" * 68)
            print(f" Advantage Bar: [Black] {render_advantage_bar(sc, 38)} [White]")
            print(f" Position Eval: {eval_str} cp | Momentum: {live.get('momentum', 'Stable')}")
            print("-" * 68)
            print(f" Latest Move  : \033[1;36m{bestmove}\033[0m (Depth {depth}) | Time: {time_ms}ms | NPS: {nps//1000}k")
            print(f" Intent       : {intent_sym} {intent}")
            print(f" Why Depth {depth} ?: {stop_sym} {stop_reason}")
            if stop_detail:
                print(f" Detail       : {stop_detail}")
            print(f" PV Sequence  : {pv[:50]}...")
            print(f" Search Stats : {nodes:,} nodes | EBF: {ebf:.2f}")
            print("-" * 68)
            if career:
                tot = career.get("total", 0)
                w, d, l = career.get("wins", 0), career.get("draws", 0), career.get("losses", 0)
                pct = (w + 0.5 * d) / tot * 100 if tot > 0 else 0
                print(f" Lifetime Record : {tot} games | {w}W / {d}D / {l}L ({pct:.1f}% win rate)")
                print(f" Avg Accuracy    : {career.get('acc', 0):.1f}% | Avg ACPL: {career.get('acpl', 0):.1f} cp")
            else:
                print(" Lifetime Record : Playing first campaign games...")
            print("=" * 68)
            print(" Refreshes every 1.5s. Press Ctrl+C to exit.")
            time.sleep(1.5)
    except KeyboardInterrupt:
        print("\nMonitor closed.")


if __name__ == "__main__":
    main()
