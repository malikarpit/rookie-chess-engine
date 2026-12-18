/* Rookie Grandmaster Broadcast Studio — Interactive Client Engine (BigInt 64-bit) */
(function () {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const FILES = ["a", "b", "c", "d", "e", "f", "g", "h"];
  const PIECE_GLYPHS = { rook: "\u265C", bishop: "\u265D", queen: "\u265B", knight: "\u265E", king: "\u265A" };
  const sqName = (sq) => `${FILES[sq & 7]}${(sq >> 3) + 1}`;

  const runTransition = (fn) => {
    if (typeof document.startViewTransition === "function") document.startViewTransition(fn);
    else fn();
  };

  /* =========================================================================
     01: Tactile 8x8 Magic Bitboard Board (True BigInt 64-bit)
     ========================================================================= */
  let activePiece = "rook";
  let clickMode = "move";
  let pieceSq = 27; // d4
  let blockers = new Set([29, 30, 51, 19, 11]); // f4, g4, d7, d3, d2

  function computeAttacks(piece, sq, blockerSet) {
    const r0 = sq >> 3;
    const f0 = sq & 7;
    let mask = 0n;
    let hits = 0;

    const slide = (dirs) => {
      dirs.forEach(([dr, df]) => {
        let r = r0 + dr;
        let f = f0 + df;
        while (r >= 0 && r < 8 && f >= 0 && f < 8) {
          const s = (r << 3) | f;
          mask |= 1n << BigInt(s);
          if (blockerSet.has(s)) { hits += 1; break; }
          r += dr;
          f += df;
        }
      });
    };

    if (piece === "rook") slide([[1, 0], [-1, 0], [0, 1], [0, -1]]);
    else if (piece === "bishop") slide([[1, 1], [1, -1], [-1, 1], [-1, -1]]);
    else if (piece === "queen") slide([[1, 0], [-1, 0], [0, 1], [0, -1], [1, 1], [1, -1], [-1, 1], [-1, -1]]);
    else if (piece === "knight") {
      [[2, 1], [2, -1], [-2, 1], [-2, -1], [1, 2], [1, -2], [-1, 2], [-1, -2]].forEach(([dr, df]) => {
        const r = r0 + dr; const f = f0 + df;
        if (r >= 0 && r < 8 && f >= 0 && f < 8) {
          const s = (r << 3) | f;
          mask |= 1n << BigInt(s);
          if (blockerSet.has(s)) hits += 1;
        }
      });
    } else if (piece === "king") {
      for (let dr = -1; dr <= 1; dr++) {
        for (let df = -1; df <= 1; df++) {
          if (!dr && !df) continue;
          const r = r0 + dr; const f = f0 + df;
          if (r >= 0 && r < 8 && f >= 0 && f < 8) {
            const s = (r << 3) | f;
            mask |= 1n << BigInt(s);
            if (blockerSet.has(s)) hits += 1;
          }
        }
      }
    }
    return { mask, hits };
  }

  function renderBitboard() {
    const { mask, hits } = computeAttacks(activePiece, pieceSq, blockers);
    const board = $("chessBoard");
    board.innerHTML = "";
    const attacked = [];

    // Render rank 8 down to rank 1
    for (let r = 7; r >= 0; r--) {
      for (let f = 0; f < 8; f++) {
        const sq = (r << 3) | f;
        const isLight = (r + f) % 2 === 1;
        const isAtk = ((mask >> BigInt(sq)) & 1n) === 1n;
        const isBlk = blockers.has(sq);
        const isPiece = sq === pieceSq;
        if (isAtk) attacked.push(sqName(sq));

        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = `sq ${isLight ? "sq-l" : "sq-d"}`;
        if (isPiece) btn.classList.add("is-piece");
        if (isBlk) { btn.classList.add("is-blk"); if (isAtk) btn.classList.add("is-blk-hit"); }
        else if (isAtk && !isPiece) btn.classList.add("is-atk");

        btn.setAttribute("role", "gridcell");
        btn.setAttribute("aria-label", `${sqName(sq)}${isPiece ? " piece" : isBlk ? " blocker" : isAtk ? " attacked" : ""}`);
        if (isPiece) btn.textContent = PIECE_GLYPHS[activePiece];
        else if (isBlk) btn.textContent = "\u25CF";

        if (f === 0) {
          const rc = document.createElement("span");
          rc.className = "sq-coord sq-r";
          rc.textContent = String(r + 1);
          btn.appendChild(rc);
        }
        if (r === 0) {
          const fc = document.createElement("span");
          fc.className = "sq-coord sq-f";
          fc.textContent = FILES[f];
          btn.appendChild(fc);
        }

        btn.addEventListener("click", (e) => {
          const toggleBlk = e.shiftKey || clickMode === "blocker";
          if (toggleBlk) {
            if (sq === pieceSq) return;
            if (blockers.has(sq)) blockers.delete(sq);
            else blockers.add(sq);
          } else {
            blockers.delete(sq);
            pieceSq = sq;
          }
          renderBitboard();
        });
        board.appendChild(btn);
      }
    }

    $("bbSq").textContent = `${sqName(pieceSq)} (bit ${pieceSq})`;
    $("bbPop").textContent = `${attacked.length} squares`;
    $("bbHits").textContent = `${hits} blocker${hits === 1 ? "" : "s"} hit`;
    $("bbHex").textContent = `0x${mask.toString(16).padStart(16, "0").toUpperCase()}ULL`;
    $("bbList").textContent = attacked.length ? attacked.join(" · ") : "(none)";

    // Live 64-bit register (bit 63 -> bit 0)
    const reg = $("bitRegister");
    reg.innerHTML = "";
    for (let bit = 63; bit >= 0; bit--) {
      const cell = document.createElement("div");
      const on = ((mask >> BigInt(bit)) & 1n) === 1n;
      cell.className = "b-bit";
      if (bit === pieceSq) cell.classList.add("src");
      else if (on) cell.classList.add("on");
      cell.textContent = bit === pieceSq ? "P" : on ? "1" : "0";
      cell.title = `bit ${bit} (${sqName(bit)})`;
      reg.appendChild(cell);
    }
  }

  document.querySelectorAll("[data-piece]").forEach((b) => {
    b.addEventListener("click", () => runTransition(() => {
      activePiece = b.dataset.piece;
      document.querySelectorAll("[data-piece]").forEach((x) => x.classList.toggle("is-active", x === b));
      renderBitboard();
    }));
  });
  document.querySelectorAll("[data-mode]").forEach((b) => {
    b.addEventListener("click", () => {
      clickMode = b.dataset.mode;
      document.querySelectorAll("[data-mode]").forEach((x) => x.classList.toggle("is-active", x === b));
    });
  });
  $("presetKiwipete").addEventListener("click", () => {
    activePiece = "bishop";
    pieceSq = 28; // e4
    blockers = new Set([10, 12, 19, 37, 42, 46, 51, 52]);
    document.querySelectorAll("[data-piece]").forEach((x) => x.classList.toggle("is-active", x.dataset.piece === "bishop"));
    renderBitboard();
  });
  $("clearBlockers").addEventListener("click", () => { blockers.clear(); renderBitboard(); });

  /* =========================================================================
     02: 9-Feature Continuous Tapered Evaluation + Radar SVG
     ========================================================================= */
  const FEATURES = [
    { key: "mat", label: "Material", mg: 0, eg: 0 },
    { key: "pst", label: "PST", mg: 18, eg: 8 },
    { key: "pawn", label: "Pawns", mg: 10, eg: 34 },
    { key: "king", label: "King Safety", mg: 26, eg: -6 },
    { key: "mob", label: "Mobility", mg: 22, eg: 14 },
    { key: "rook", label: "Rook Files", mg: 14, eg: 24 },
    { key: "bp", label: "Bishop Pair", mg: 24, eg: 32 },
    { key: "ctr", label: "Center", mg: 16, eg: 4 },
    { key: "trop", label: "Tropism", mg: 12, eg: 10 },
  ];
  const EVAL_PRESETS = {
    opening: { phase: 22, vals: { mat: 0, pst: 18, pawn: 6, king: 10, mob: 14, rook: 4, bp: 0, ctr: 20, trop: 0 } },
    middlegame: { phase: 14, vals: { mat: 0, pst: 22, pawn: 16, king: 38, mob: 32, rook: 24, bp: 28, ctr: 26, trop: 20 } },
    endgame: { phase: 4, vals: { mat: 10, pst: 12, pawn: 58, king: -10, mob: 20, rook: 42, bp: 0, ctr: 6, trop: 16 } },
  };
  let curPhase = 22;
  const featVals = {};
  FEATURES.forEach((f) => { featVals[f.key] = EVAL_PRESETS.opening.vals[f.key]; });

  function buildFeatureSliders() {
    const wrap = $("featureSliders");
    wrap.innerHTML = "";
    FEATURES.slice(1).forEach((f) => {
      const lbl = document.createElement("label");
      lbl.className = "e-slider";
      lbl.innerHTML = `<span>${f.label} <strong class="mono" id="fv-${f.key}">${featVals[f.key]}</strong></span><input type="range" min="-40" max="65" value="${featVals[f.key]}" data-fkey="${f.key}" />`;
      lbl.querySelector("input").addEventListener("input", (e) => {
        featVals[f.key] = Number(e.target.value);
        $(`fv-${f.key}`).textContent = `${featVals[f.key] >= 0 ? "+" : ""}${featVals[f.key]}`;
        renderEval();
      });
      wrap.appendChild(lbl);
    });
  }

  function renderEval() {
    const mgSum = FEATURES.reduce((a, f) => a + featVals[f.key], 0);
    const egSum = FEATURES.reduce((a, f) => a + (f.key === "pawn" || f.key === "rook" || f.key === "bp" ? featVals[f.key] * 1.25 : f.key === "king" ? featVals[f.key] * 0.2 : featVals[f.key] * 0.75), 0);
    const score = Math.round((mgSum * curPhase + egSum * (24 - curPhase)) / 24);
    const pctW = Math.max(8, Math.min(92, 50 + score * 0.22));

    $("lblPhase").textContent = String(curPhase);
    $("evalPhaseTxt").textContent = `Phase: ${curPhase} / 24`;
    $("evalMgTxt").textContent = `MG: ${mgSum >= 0 ? "+" : ""}${Math.round(mgSum)} cp`;
    $("evalEgTxt").textContent = `EG: ${egSum >= 0 ? "+" : ""}${Math.round(egSum)} cp`;
    $("evalHeadline").textContent = `${score >= 0 ? "+" : ""}${(score / 100).toFixed(2)} (${score >= 0 ? "+" : ""}${score} cp)`;
    $("evalWhiteFill").style.width = `${pctW}%`;

    // 9-axis Polar Radar SVG
    const svg = $("radarSvg");
    const NS = "http://www.w3.org/2000/svg";
    svg.innerHTML = "";
    const mk = (t, a, txt) => {
      const el = document.createElementNS(NS, t);
      Object.entries(a).forEach(([k, v]) => el.setAttribute(k, String(v)));
      if (txt !== undefined) el.textContent = txt;
      return el;
    };
    const cx = 210, cy = 190, R = 128;

    [0.33, 0.66, 1.0].forEach((rFrac) => {
      const pts = FEATURES.map((_, i) => {
        const ang = (Math.PI * 2 * i) / FEATURES.length - Math.PI / 2;
        return `${(cx + Math.cos(ang) * R * rFrac).toFixed(1)},${(cy + Math.sin(ang) * R * rFrac).toFixed(1)}`;
      }).join(" ");
      svg.appendChild(mk("polygon", { points: pts, fill: "none", stroke: "rgba(244,239,228,0.14)", "stroke-width": 1 }));
    });

    FEATURES.forEach((f, i) => {
      const ang = (Math.PI * 2 * i) / FEATURES.length - Math.PI / 2;
      const x2 = cx + Math.cos(ang) * R;
      const y2 = cy + Math.sin(ang) * R;
      svg.appendChild(mk("line", { x1: cx, y1: cy, x2, y2, stroke: "rgba(244,239,228,0.12)" }));
      const lx = cx + Math.cos(ang) * (R + 24);
      const ly = cy + Math.sin(ang) * (R + 18) + 4;
      svg.appendChild(mk("text", { x: lx, y: ly, "text-anchor": "middle", fill: "#b8c4bc", "font-family": "JetBrains Mono, monospace", "font-size": 9.5 }, f.label));
    });

    const poly = (scaleFn, stroke, fill) => {
      const pts = FEATURES.map((f, i) => {
        const v = Math.max(0.12, Math.min(1.0, (scaleFn(f) + 30) / 95));
        const ang = (Math.PI * 2 * i) / FEATURES.length - Math.PI / 2;
        return `${(cx + Math.cos(ang) * R * v).toFixed(1)},${(cy + Math.sin(ang) * R * v).toFixed(1)}`;
      }).join(" ");
      svg.appendChild(mk("polygon", { points: pts, fill, stroke, "stroke-width": 2 }));
    };
    poly((f) => featVals[f.key], "#e0b05c", "rgba(224,176,92,0.22)");
    poly((f) => (f.key === "pawn" || f.key === "rook" || f.key === "bp" ? featVals[f.key] * 1.25 : featVals[f.key] * 0.7), "#4ade80", "rgba(74,222,128,0.15)");
  }

  $("slPhase").addEventListener("input", (e) => { curPhase = Number(e.target.value); renderEval(); });
  document.querySelectorAll("[data-evalpreset]").forEach((b) => {
    b.addEventListener("click", () => {
      const p = EVAL_PRESETS[b.dataset.evalpreset];
      curPhase = p.phase;
      $("slPhase").value = String(p.phase);
      Object.assign(featVals, p.vals);
      document.querySelectorAll("[data-evalpreset]").forEach((x) => x.classList.toggle("is-active", x === b));
      buildFeatureSliders();
      renderEval();
    });
  });

  /* =========================================================================
     03: Verified 4,220-Game Elo Progression & Release NPS SVG Charts
     ========================================================================= */
  const ELO_POINTS = [
    { lbl: "SF2000 R1", elo: 2021, wld: "21W–18L–11D (53%)", note: "+20.9 Elo · Club tier breakout" },
    { lbl: "SF2200 R23", elo: 2221, wld: "16W–13L–21D (53%)", note: "NM tier sustained win" },
    { lbl: "SF2200 R34", elo: 2278, wld: "20W–9L–21D (61%)", note: "SF 2200 peak (White 72%)" },
    { lbl: "SF2400 R09", elo: 2442, wld: "17W–11L–22D (56%)", note: "+41.9 · First SF 2400 breakout" },
    { lbl: "SF2400 R16", elo: 2442, wld: "12W–6L–32D (56%)", note: "RFP pruning (only 6 losses)" },
    { lbl: "SF2400 R28", elo: 2456, wld: "13W–5L–32D (58%)", note: "Lowest loss count (5L/50)" },
    { lbl: "SF2400 R34", elo: 2470, wld: "18W–8L–24D (60%)", note: "+70.4 · +10 net wins" },
    { lbl: "SF2400 R39", elo: 2470, wld: "20W–10L–20D (60%)", note: "Record 20 wins vs SF 2400" },
    { lbl: "SF2400 R43", elo: 2442, wld: "13W–7L–30D (56%)", note: "Endgame conversion stability" },
    { lbl: "SF2400 R45", elo: 2463, wld: "16W–7L–27D (59%)", note: "+63.2 · Tightened search" },
    { lbl: "SF2400 R48", elo: 2435, wld: "18W–13L–19D (55%)", note: "+34.9 · High-tempo tactical" },
    { lbl: "SF2400 R50", elo: 2442, wld: "15W–9L–26D (56%)", note: "Finalized baseline (Black 54%)" },
    { lbl: "60s RT", elo: 2547, wld: "11W–3L–6D (70%)", note: "20 full-PGN 60s clock games" },
  ];

  function renderEloChart() {
    const svg = $("eloSvg");
    const NS = "http://www.w3.org/2000/svg";
    const mk = (t, a, txt) => {
      const el = document.createElementNS(NS, t);
      Object.entries(a).forEach(([k, v]) => el.setAttribute(k, String(v)));
      if (txt !== undefined) el.textContent = txt;
      return el;
    };
    const x0 = 52, x1 = 574, y0 = 236, y1 = 28;
    const minE = 1950, maxE = 2600;
    const mapX = (i) => x0 + (i / (ELO_POINTS.length - 1)) * (x1 - x0);
    const mapY = (e) => y0 - ((e - minE) / (maxE - minE)) * (y0 - y1);

    [2000, 2200, 2400, 2550].forEach((e) => {
      const y = mapY(e);
      svg.appendChild(mk("line", { x1: x0, y1: y, x2: x1, y2: y, stroke: "rgba(244,239,228,0.1)", "stroke-dasharray": "3 4" }));
      svg.appendChild(mk("text", { x: x0 - 8, y: y + 4, "text-anchor": "end", fill: "#b8c4bc", "font-family": "JetBrains Mono, monospace", "font-size": 10 }, String(e)));
    });

    const d = ELO_POINTS.map((p, i) => `${i === 0 ? "M" : "L"} ${mapX(i).toFixed(1)} ${mapY(p.elo).toFixed(1)}`).join(" ");
    svg.appendChild(mk("path", { d, fill: "none", stroke: "#e0b05c", "stroke-width": 2.4 }));

    ELO_POINTS.forEach((p, i) => {
      const cx = mapX(i), cy = mapY(p.elo);
      const isPeak = p.elo >= 2470;
      const dot = mk("circle", { cx, cy, r: isPeak ? 6 : 4.5, fill: isPeak ? "#4ade80" : "#e0b05c", stroke: "#0c1814", "stroke-width": 1.6, style: "cursor:pointer" });
      dot.addEventListener("mouseenter", () => {
        $("eloTooltip").textContent = `${p.lbl}: ~${p.elo} Elo · ${p.wld} — ${p.note}`;
      });
      svg.appendChild(dot);
      if (i === 0 || i === 2 || i === 6 || i === 12) {
        svg.appendChild(mk("text", { x: cx, y: 258, "text-anchor": i === 12 ? "end" : "middle", fill: "#b8c4bc", "font-family": "JetBrains Mono, monospace", "font-size": 9 }, p.lbl));
      }
    });
  }

  function renderNpsChart() {
    const data = [
      { lbl: "Rook Endgame (P3)", nps: 3.16, col: "#4ade80" },
      { lbl: "Startpos Depth 8", nps: 1.71, col: "#e0b05c" },
      { lbl: "Startpos Depth 9", nps: 1.64, col: "#e0b05c" },
      { lbl: "Italian Pin D8", nps: 1.63, col: "#e0b05c" },
      { lbl: "Kiwipete Tactical", nps: 1.25, col: "#d49a6a" },
    ];
    const svg = $("npsSvg");
    const NS = "http://www.w3.org/2000/svg";
    const mk = (t, a, txt) => {
      const el = document.createElementNS(NS, t);
      Object.entries(a).forEach(([k, v]) => el.setAttribute(k, String(v)));
      if (txt !== undefined) el.textContent = txt;
      return el;
    };
    data.forEach((d, i) => {
      const y = 26 + i * 48;
      const w = (d.nps / 3.4) * 320;
      svg.appendChild(mk("text", { x: 16, y: y + 14, fill: "#f4efe4", "font-family": "Inter, sans-serif", "font-size": 12, "font-weight": 600 }, d.lbl));
      svg.appendChild(mk("rect", { x: 16, y: y + 20, width: 320, height: 18, rx: 3, fill: "#0c1814", stroke: "rgba(244,239,228,0.1)" }));
      svg.appendChild(mk("rect", { x: 16, y: y + 20, width: w.toFixed(1), height: 18, rx: 3, fill: d.col }));
      svg.appendChild(mk("text", { x: 348, y: y + 34, fill: d.col, "font-family": "JetBrains Mono, monospace", "font-size": 12, "font-weight": 700 }, `${d.nps.toFixed(2)}M NPS`));
    });
  }

  /* =========================================================================
     04: Dialog & Quick Start
     ========================================================================= */
  const dlg = $("nnueDialog");
  const openDlg = () => { if (dlg && typeof dlg.showModal === "function") dlg.showModal(); };
  $("openNnueBtn").addEventListener("click", openDlg);
  $("heroNnueBtn").addEventListener("click", openDlg);
  dlg.addEventListener("click", (e) => {
    const r = dlg.getBoundingClientRect();
    if (e.clientX < r.left || e.clientX > r.right || e.clientY < r.top || e.clientY > r.bottom) dlg.close();
  });

  const QS = {
    build: `git clone https://github.com/malikarpit/rookie-chess-engine.git
cd rookie-chess-engine
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target chess_bot chess_tests --parallel
ctest --test-dir build --output-on-failure && pytest tests/test_analytics.py -v`,
    uci: `printf "uci\\nisready\\nposition startpos\\ngo depth 9\\nquit\\n" | ./build/chess_bot
# info depth 9 score cp 46 nodes 134848 time 82 nps 1644487
# bestmove d2d4`,
  };
  let curQs = "build";
  const renderQs = () => { $("qsCode").textContent = QS[curQs]; };
  document.querySelectorAll("[data-qs]").forEach((b) => {
    b.addEventListener("click", () => {
      curQs = b.dataset.qs;
      document.querySelectorAll("[data-qs]").forEach((x) => {
        x.classList.toggle("is-active", x === b);
        x.setAttribute("aria-selected", String(x === b));
      });
      renderQs();
    });
  });
  $("copyQsBtn").addEventListener("click", async () => {
    const b = $("copyQsBtn");
    try { await navigator.clipboard.writeText($("qsCode").textContent); b.textContent = "Copied!"; }
    catch { b.textContent = "Select"; }
    setTimeout(() => { b.textContent = "Copy"; }, 1300);
  });

  /* Initial Render */
  renderBitboard();
  buildFeatureSliders();
  renderEval();
  renderEloChart();
  renderNpsChart();
  renderQs();
})();
