/* Rookie v9 — Single-Source Reactive Chess Studio & Live Link Graph
   64-Bit Magic Bitboard <-> Tapered Eval & Radar <-> Search Depth/TT Simulator <-> Empirical Charts */
(function () {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const reducedMotion = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  const FILES = ["a", "b", "c", "d", "e", "f", "g", "h"];
  const PIECE_GLYPHS = { rook: "\u265C", bishop: "\u265D", queen: "\u265B", knight: "\u265E", king: "\u265A" };
  const sqName = (sq) => `${FILES[sq & 7]}${(sq >> 3) + 1}`;
  const CENTER_SQS = new Set([27, 28, 35, 36]); // d4, e4, d5, e5

  /* =========================================================================
     UNIFIED REACTIVE STATE
     ========================================================================= */
  const STATE = {
    piece: "rook",
    mode: "move",
    pieceSq: 27, // d4
    blockers: new Set([29, 30, 51, 19, 11]),
    syncFromBoard: true,
    phase: 22,
    depth: 9,
    hashMb: 64,
    activePreset: "opening",
    vals: { mat: 0, pst: 18, pawn: 6, king: 10, mob: 14, rook: 4, bp: 0, ctr: 20, trop: 0 },
  };

  let tourTimer = null;
  let tourIdx = 0;

  const TOUR_STOPS = [
    { piece: "rook", sq: 27, blk: [29, 30, 51, 19, 11] },
    { piece: "bishop", sq: 28, blk: [10, 12, 19, 37, 42, 46, 51, 52] },
    { piece: "queen", sq: 35, blk: [19, 38, 49, 53, 33] },
    { piece: "knight", sq: 0, blk: [10, 17] },
    { piece: "king", sq: 36, blk: [27, 44, 37] },
  ];

  const FEATURES = [
    { key: "mat", label: "Material" },
    { key: "pst", label: "PST" },
    { key: "pawn", label: "Pawns" },
    { key: "king", label: "King Safety" },
    { key: "mob", label: "Mobility" },
    { key: "rook", label: "Rook Files" },
    { key: "bp", label: "Bishop Pair" },
    { key: "ctr", label: "Center" },
    { key: "trop", label: "Tropism" },
  ];

  const EVAL_PRESETS = {
    opening:    { phase: 22, vals: { mat: 0, pst: 18, pawn: 6, king: 10, mob: 14, rook: 4, bp: 0, ctr: 20, trop: 0 } },
    middlegame: { phase: 14, vals: { mat: 0, pst: 22, pawn: 16, king: 38, mob: 32, rook: 24, bp: 28, ctr: 26, trop: 20 } },
    endgame:    { phase: 4,  vals: { mat: 10, pst: 12, pawn: 58, king: -10, mob: 20, rook: 42, bp: 0, ctr: 6, trop: 16 } },
  };

  function pulseLinkNode(id) {
    const el = $(id);
    if (!el) return;
    el.classList.remove("is-pulse");
    void el.offsetWidth;
    el.classList.add("is-pulse");
    setTimeout(() => el.classList.remove("is-pulse"), 260);
  }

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

  function stopTour() {
    if (!tourTimer) return;
    clearInterval(tourTimer);
    tourTimer = null;
    const btn = $("autoTourBtn");
    btn.setAttribute("aria-pressed", "false");
    btn.textContent = "Auto-Tour";
  }

  function deriveBoardFeatures(mask) {
    let atkCount = 0;
    let centerHits = 0;
    for (let sq = 0; sq < 64; sq++) {
      if (((mask >> BigInt(sq)) & 1n) === 1n) {
        atkCount += 1;
        if (CENTER_SQS.has(sq)) centerHits += 1;
      }
    }
    if (CENTER_SQS.has(STATE.pieceSq)) centerHits += 1;

    // Distance to opponent king zone (g8 = rank 7, file 6)
    const pr = STATE.pieceSq >> 3;
    const pf = STATE.pieceSq & 7;
    const dist = Math.abs(7 - pr) + Math.abs(6 - pf);

    const baseMob = STATE.piece === "queen" ? 13 : STATE.piece === "rook" ? 8 : STATE.piece === "bishop" ? 7 : 4;
    const mobCp = Math.max(-35, Math.min(60, Math.round((atkCount - baseMob) * 4.5 + 14)));
    const ctrCp = Math.max(-10, Math.min(55, centerHits * 11));
    const tropCp = Math.max(-10, Math.min(48, Math.round((11 - dist) * 5.2)));

    return { atkCount, centerHits, mobCp, ctrCp, tropCp };
  }

  function getActiveNpsProfile() {
    if (STATE.phase <= 6 || (STATE.piece === "rook" && STATE.blockers.size <= 3)) {
      return { key: "Rook Endgame (P3)", nps: 3.16, lbl: "Rook Endgame (3.16M NPS measured)" };
    }
    if (STATE.blockers.size >= 7 || STATE.piece === "queen") {
      return { key: "Kiwipete Tactical", nps: 1.25, lbl: "Kiwipete Tactical (1.25M NPS measured)" };
    }
    if (STATE.piece === "bishop") {
      return { key: "Italian Pin D8", nps: 1.63, lbl: "Italian Pin D8 (1.63M NPS measured)" };
    }
    return { key: "Startpos Depth 9", nps: 1.64, lbl: "Startpos D9 (1.64M NPS measured)" };
  }

  function renderBitboard(mask, hits) {
    const board = $("chessBoard");
    board.innerHTML = "";
    const attacked = [];
    const pr = STATE.pieceSq >> 3;
    const pf = STATE.pieceSq & 7;

    for (let r = 7; r >= 0; r--) {
      for (let f = 0; f < 8; f++) {
        const sq = (r << 3) | f;
        const isLight = (r + f) % 2 === 1;
        const isAtk = ((mask >> BigInt(sq)) & 1n) === 1n;
        const isBlk = STATE.blockers.has(sq);
        const isPiece = sq === STATE.pieceSq;
        if (isAtk) attacked.push(sqName(sq));

        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = `sq ${isLight ? "sq-l" : "sq-d"}`;
        btn.dataset.r = String(r);
        btn.dataset.f = String(f);
        if (isPiece) btn.classList.add("is-piece");
        if (isBlk) { btn.classList.add("is-blk"); if (isAtk) btn.classList.add("is-blk-hit"); }
        else if (isAtk && !isPiece) {
          btn.classList.add("is-atk");
          btn.style.setProperty("--d", String(Math.max(Math.abs(r - pr), Math.abs(f - pf))));
        }

        btn.setAttribute("role", "gridcell");
        btn.setAttribute("aria-label", `${sqName(sq)}${isPiece ? " piece" : isBlk ? " blocker" : isAtk ? " attacked" : ""}`);
        if (isPiece) btn.textContent = PIECE_GLYPHS[STATE.piece];
        else if (isBlk) btn.textContent = "\u25CF";

        if (f === 0) {
          const rc = document.createElement("span");
          rc.className = "sq-coord sq-r"; rc.textContent = String(r + 1); btn.appendChild(rc);
        }
        if (r === 0) {
          const fc = document.createElement("span");
          fc.className = "sq-coord sq-f"; fc.textContent = FILES[f]; btn.appendChild(fc);
        }

        btn.addEventListener("pointerenter", () => {
          $("hoverCoord").textContent = `hover: ${sqName(sq)} (bit ${sq})`;
          board.querySelectorAll(".sq").forEach((c) => {
            c.classList.toggle("is-cross", c.dataset.r === String(r) || c.dataset.f === String(f));
          });
        });

        btn.addEventListener("click", (e) => {
          stopTour();
          const toggleBlk = e.shiftKey || STATE.mode === "blocker";
          if (toggleBlk) {
            if (sq === STATE.pieceSq) return;
            if (STATE.blockers.has(sq)) STATE.blockers.delete(sq);
            else STATE.blockers.add(sq);
          } else {
            STATE.blockers.delete(sq);
            STATE.pieceSq = sq;
          }
          renderAll();
        });
        board.appendChild(btn);
      }
    }

    board.onpointerleave = () => {
      $("hoverCoord").textContent = "hover: —";
      board.querySelectorAll(".sq.is-cross").forEach((c) => c.classList.remove("is-cross"));
    };

    $("bbSq").textContent = `${sqName(STATE.pieceSq)} (bit ${STATE.pieceSq})`;
    $("bbPop").textContent = `${attacked.length} squares`;
    $("bbHits").textContent = `${hits} blocker${hits === 1 ? "" : "s"} hit`;
    $("bbHex").textContent = `0x${mask.toString(16).padStart(16, "0").toUpperCase()}ULL`;
    $("bbList").textContent = attacked.length ? attacked.join(" · ") : "(none)";

    const reg = $("bitRegister");
    reg.innerHTML = "";
    for (let bit = 63; bit >= 0; bit--) {
      const cell = document.createElement("div");
      const on = ((mask >> BigInt(bit)) & 1n) === 1n;
      cell.className = "b-bit";
      if (bit === STATE.pieceSq) cell.classList.add("src");
      else if (on) cell.classList.add("on");
      cell.textContent = bit === STATE.pieceSq ? "P" : on ? "1" : "0";
      cell.title = `bit ${bit} (${sqName(bit)})`;
      reg.appendChild(cell);
    }
    return attacked.length;
  }

  function buildFeatureSliders() {
    const wrap = $("featureSliders");
    wrap.innerHTML = "";
    FEATURES.slice(1).forEach((f) => {
      const lbl = document.createElement("label");
      lbl.className = "e-slider";
      const val = STATE.vals[f.key];
      lbl.innerHTML = `<span>${f.label} <strong class="mono" id="fv-${f.key}">${val >= 0 ? "+" : ""}${val}</strong></span><input type="range" min="-40" max="65" value="${val}" data-fkey="${f.key}" />`;
      lbl.querySelector("input").addEventListener("input", (e) => {
        // Manual edit of board-linked sliders disables auto-sync so user has direct control
        if (["mob", "ctr", "trop"].includes(f.key) && STATE.syncFromBoard) {
          STATE.syncFromBoard = false;
        }
        STATE.vals[f.key] = Number(e.target.value);
        renderAll();
      });
      wrap.appendChild(lbl);
    });
  }

  function syncSliderValues() {
    FEATURES.slice(1).forEach((f) => {
      const inp = document.querySelector(`[data-fkey="${f.key}"]`);
      const out = $(`fv-${f.key}`);
      if (inp) inp.value = String(STATE.vals[f.key]);
      if (out) out.textContent = `${STATE.vals[f.key] >= 0 ? "+" : ""}${STATE.vals[f.key]}`;
    });
    $("slPhase").value = String(STATE.phase);
    $("syncBoardBtn").setAttribute("aria-pressed", String(STATE.syncFromBoard));
    $("syncBoardBtn").textContent = `Sync from Board: ${STATE.syncFromBoard ? "ON" : "OFF"}`;
  }

  function renderEval() {
    syncSliderValues();
    const mgSum = FEATURES.reduce((a, f) => a + STATE.vals[f.key], 0);
    const egSum = FEATURES.reduce((a, f) => a + (f.key === "pawn" || f.key === "rook" || f.key === "bp" ? STATE.vals[f.key] * 1.25 : f.key === "king" ? STATE.vals[f.key] * 0.2 : STATE.vals[f.key] * 0.75), 0);
    const score = Math.round((mgSum * STATE.phase + egSum * (24 - STATE.phase)) / 24);
    const pctW = Math.max(8, Math.min(92, 50 + score * 0.22));
    const winPct = Math.round(100 / (1 + Math.pow(10, -score / 400)));

    $("lblPhase").textContent = String(STATE.phase);
    $("evalPhaseTxt").textContent = `Phase: ${STATE.phase} / 24`;
    $("evalMgTxt").textContent = `MG: ${mgSum >= 0 ? "+" : ""}${Math.round(mgSum)} cp`;
    $("evalEgTxt").textContent = `EG: ${egSum >= 0 ? "+" : ""}${Math.round(egSum)} cp`;
    $("evalWinPct").textContent = `Est. win: ${winPct}%`;
    $("evalHeadline").textContent = `${score >= 0 ? "+" : ""}${(score / 100).toFixed(2)} (${score >= 0 ? "+" : ""}${score} cp)`;
    $("evalWhiteFill").style.width = `${pctW}%`;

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
      svg.appendChild(mk("polygon", { points: pts, fill: "none", stroke: "rgba(27,22,19,0.14)", "stroke-width": 1 }));
    });

    FEATURES.forEach((f, i) => {
      const ang = (Math.PI * 2 * i) / FEATURES.length - Math.PI / 2;
      svg.appendChild(mk("line", { x1: cx, y1: cy, x2: cx + Math.cos(ang) * R, y2: cy + Math.sin(ang) * R, stroke: "rgba(27,22,19,0.12)" }));
      svg.appendChild(mk("text", { x: cx + Math.cos(ang) * (R + 24), y: cy + Math.sin(ang) * (R + 18) + 4, "text-anchor": "middle", fill: "#5c534a", "font-family": "JetBrains Mono, monospace", "font-size": 9.5 }, f.label));
    });

    const poly = (scaleFn, stroke, fill) => {
      const pts = FEATURES.map((f, i) => {
        const v = Math.max(0.12, Math.min(1.0, (scaleFn(f) + 30) / 95));
        const ang = (Math.PI * 2 * i) / FEATURES.length - Math.PI / 2;
        return `${(cx + Math.cos(ang) * R * v).toFixed(1)},${(cy + Math.sin(ang) * R * v).toFixed(1)}`;
      }).join(" ");
      svg.appendChild(mk("polygon", { points: pts, fill, stroke, "stroke-width": 2 }));
    };
    poly((f) => STATE.vals[f.key], "#b45309", "rgba(180,83,9,0.18)");
    poly((f) => (f.key === "pawn" || f.key === "rook" || f.key === "bp" ? STATE.vals[f.key] * 1.25 : STATE.vals[f.key] * 0.7), "#2d6a4f", "rgba(45,106,79,0.16)");

    return { score, winPct };
  }

  /* =========================================================================
     03: Empirical Charts + Reactive Search Depth / 16B TTEntry Simulator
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

  let eloPathEl = null;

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
      svg.appendChild(mk("line", { x1: x0, y1: y, x2: x1, y2: y, stroke: "rgba(28,25,23,0.1)", "stroke-dasharray": "3 4" }));
      svg.appendChild(mk("text", { x: x0 - 8, y: y + 4, "text-anchor": "end", fill: "#5c534a", "font-family": "JetBrains Mono, monospace", "font-size": 10 }, String(e)));
    });

    const guideLine = mk("line", { x1: x0, y1: y1, x2: x0, y2: y0, stroke: "rgba(180,83,9,0.38)", "stroke-width": 1.2, "stroke-dasharray": "3 3", opacity: 0 });
    svg.appendChild(guideLine);

    const d = ELO_POINTS.map((p, i) => `${i === 0 ? "M" : "L"} ${mapX(i).toFixed(1)} ${mapY(p.elo).toFixed(1)}`).join(" ");
    eloPathEl = mk("path", { d, fill: "none", stroke: "#b45309", "stroke-width": 2.4, class: "elo-line-path" });
    svg.appendChild(eloPathEl);

    const ring = mk("circle", { cx: 0, cy: 0, r: 9, fill: "none", stroke: "#b45309", "stroke-width": 1.5, opacity: 0 });
    svg.appendChild(ring);

    ELO_POINTS.forEach((p, i) => {
      const cx = mapX(i), cy = mapY(p.elo);
      const isPeak = p.elo >= 2470;
      const dot = mk("circle", { cx, cy, r: isPeak ? 6 : 4.5, fill: isPeak ? "#2d6a4f" : "#b45309", stroke: "#ffffff", "stroke-width": 1.8, style: "cursor:pointer" });
      const select = () => {
        guideLine.setAttribute("x1", cx.toFixed(1)); guideLine.setAttribute("x2", cx.toFixed(1)); guideLine.setAttribute("opacity", "1");
        ring.setAttribute("cx", cx.toFixed(1)); ring.setAttribute("cy", cy.toFixed(1)); ring.setAttribute("opacity", "1");
        $("eloTooltip").textContent = `${p.lbl}: ~${p.elo} Elo · ${p.wld} — ${p.note}`;
      };
      dot.addEventListener("mouseenter", select);
      dot.addEventListener("click", select);
      svg.appendChild(dot);
      if (i === 0 || i === 2 || i === 6 || i === 12) {
        svg.appendChild(mk("text", { x: cx, y: 258, "text-anchor": i === 12 ? "end" : "middle", fill: "#5c534a", "font-family": "JetBrains Mono, monospace", "font-size": 9 }, p.lbl));
      }
    });
  }

  function renderNpsChart(activeKey) {
    const data = [
      { lbl: "Rook Endgame (P3)", nps: 3.16, col: "#2d6a4f" },
      { lbl: "Startpos Depth 8", nps: 1.71, col: "#b45309" },
      { lbl: "Startpos Depth 9", nps: 1.64, col: "#b45309" },
      { lbl: "Italian Pin D8", nps: 1.63, col: "#b45309" },
      { lbl: "Kiwipete Tactical", nps: 1.25, col: "#7c583c" },
    ];
    const svg = $("npsSvg");
    const NS = "http://www.w3.org/2000/svg";
    svg.innerHTML = "";
    const mk = (t, a, txt) => {
      const el = document.createElementNS(NS, t);
      Object.entries(a).forEach(([k, v]) => el.setAttribute(k, String(v)));
      if (txt !== undefined) el.textContent = txt;
      return el;
    };
    data.forEach((d, i) => {
      const y = 26 + i * 48;
      const w = (d.nps / 3.4) * 320;
      const isActive = d.lbl === activeKey;
      svg.appendChild(mk("text", { x: 16, y: y + 14, fill: isActive ? "#1c1917" : "#5c534a", "font-family": "Inter, sans-serif", "font-size": 12, "font-weight": isActive ? 700 : 500 }, `${isActive ? "▸ " : ""}${d.lbl}`));
      svg.appendChild(mk("rect", { x: 16, y: y + 20, width: 320, height: 18, rx: 3, fill: "#f4f0e6", stroke: isActive ? "#92400e" : "#e4dccd", "stroke-width": isActive ? 1.5 : 1 }));
      const bar = mk("rect", { x: 16, y: y + 20, width: w.toFixed(1), height: 18, rx: 3, fill: d.col, opacity: isActive ? 1 : 0.68, class: "nps-bar-fill" });
      bar.style.setProperty("--bd", `${i * 55}ms`);
      svg.appendChild(bar);
      svg.appendChild(mk("text", { x: 348, y: y + 34, fill: d.col, "font-family": "JetBrains Mono, monospace", "font-size": 12, "font-weight": 700 }, `${d.nps.toFixed(2)}M NPS`));
    });
  }

  function renderSearchSim(prof) {
    $("slDepth").value = String(STATE.depth);
    $("slHashMb").value = String(STATE.hashMb);
    $("lblDepth").textContent = `Depth ${STATE.depth}`;
    $("lblHashMb").textContent = `${STATE.hashMb} MB`;

    // Exact 16-byte TTEntry slot count
    const slots = Math.floor((STATE.hashMb * 1024 * 1024) / 16);
    // Anchor Depth 9 to exact measured UCI startpos D9 nodes (134,848); scale by effective branching factor ~2.65
    const bf = prof.nps >= 3 ? 2.15 : prof.nps <= 1.3 ? 3.05 : 2.65;
    const estNodes = Math.round(134848 * Math.pow(bf, STATE.depth - 9));
    // Larger hash slightly reduces re-search overhead (modest realistic factor)
    const hashBoost = 1 + Math.log2(STATE.hashMb / 64) * 0.04;
    const effNps = prof.nps * hashBoost;
    const estMs = Math.max(1, Math.round((estNodes / (effNps * 1_000_000)) * 1000));
    const timeStr = estMs >= 1000 ? `${(estMs / 1000).toFixed(2)} s` : `${estMs} ms`;

    $("lblPosClass").textContent = prof.lbl;
    $("lblTtSlots").textContent = `${slots.toLocaleString()} entries`;
    $("lblEstNodes").textContent = `~${estNodes.toLocaleString()}`;
    $("lblEstTime").textContent = `~${timeStr}`;
    $("ttAssertLine").textContent = `static_assert(sizeof(TTEntry) == 16, "TTEntry must be 16B"); · ${STATE.hashMb} MB = ${slots.toLocaleString()} slots`;

    return { slots, timeStr, estNodes };
  }

  function renderAll() {
    const { mask, hits } = computeAttacks(STATE.piece, STATE.pieceSq, STATE.blockers);
    if (STATE.syncFromBoard) {
      const bf = deriveBoardFeatures(mask);
      STATE.vals.mob = bf.mobCp;
      STATE.vals.ctr = bf.ctrCp;
      STATE.vals.trop = bf.tropCp;
    }
    const atkLen = renderBitboard(mask, hits);
    const { score, winPct } = renderEval();
    const prof = getActiveNpsProfile();
    renderNpsChart(prof.key);
    const sim = renderSearchSim(prof);

    const pTitle = STATE.piece[0].toUpperCase() + STATE.piece.slice(1);
    $("lgValBoard").textContent = `${pTitle} ${sqName(STATE.pieceSq)} · ${atkLen} atk`;
    $("lgValEval").textContent = `${score >= 0 ? "+" : ""}${(score / 100).toFixed(2)} (W ${winPct}%)`;
    $("lgValSearch").textContent = `D${STATE.depth} · ~${sim.timeStr}`;
    $("lgValTT").textContent = `${STATE.hashMb} MB · ${(sim.slots / 1_000_000).toFixed(2)}M slots`;

    ["lgNodeBoard", "lgNodeEval", "lgNodeSearch", "lgNodeTT"].forEach(pulseLinkNode);
  }

  /* =========================================================================
     Event Wiring
     ========================================================================= */
  $("autoTourBtn").addEventListener("click", () => {
    if (tourTimer) { stopTour(); return; }
    const btn = $("autoTourBtn");
    btn.setAttribute("aria-pressed", "true"); btn.textContent = "Stop Tour";
    const stepTour = () => {
      tourIdx = (tourIdx + 1) % TOUR_STOPS.length;
      const stop = TOUR_STOPS[tourIdx];
      STATE.piece = stop.piece; STATE.pieceSq = stop.sq; STATE.blockers = new Set(stop.blk);
      document.querySelectorAll("[data-piece]").forEach((x) => x.classList.toggle("is-active", x.dataset.piece === STATE.piece));
      renderAll();
    };
    stepTour();
    tourTimer = setInterval(stepTour, 2200);
  });

  document.querySelectorAll("[data-piece]").forEach((b) => {
    b.addEventListener("click", () => {
      stopTour(); STATE.piece = b.dataset.piece;
      document.querySelectorAll("[data-piece]").forEach((x) => x.classList.toggle("is-active", x === b));
      renderAll();
    });
  });
  document.querySelectorAll("[data-mode]").forEach((b) => {
    b.addEventListener("click", () => {
      stopTour(); STATE.mode = b.dataset.mode;
      document.querySelectorAll("[data-mode]").forEach((x) => x.classList.toggle("is-active", x === b));
    });
  });
  $("presetKiwipete").addEventListener("click", () => {
    stopTour(); STATE.piece = "bishop"; STATE.pieceSq = 28; STATE.phase = 14;
    STATE.blockers = new Set([10, 12, 19, 37, 42, 46, 51, 52]);
    document.querySelectorAll("[data-piece]").forEach((x) => x.classList.toggle("is-active", x.dataset.piece === "bishop"));
    renderAll();
  });
  $("clearBlockers").addEventListener("click", () => { stopTour(); STATE.blockers.clear(); renderAll(); });

  $("syncBoardBtn").addEventListener("click", () => { STATE.syncFromBoard = !STATE.syncFromBoard; renderAll(); });
  $("slPhase").addEventListener("input", (e) => { STATE.phase = Number(e.target.value); renderAll(); });
  $("slDepth").addEventListener("input", (e) => { STATE.depth = Number(e.target.value); renderAll(); });
  $("slHashMb").addEventListener("input", (e) => { STATE.hashMb = Number(e.target.value); renderAll(); });

  document.querySelectorAll("[data-evalpreset]").forEach((b) => {
    b.addEventListener("click", () => {
      const p = EVAL_PRESETS[b.dataset.evalpreset];
      STATE.phase = p.phase;
      Object.assign(STATE.vals, p.vals);
      document.querySelectorAll("[data-evalpreset]").forEach((x) => x.classList.toggle("is-active", x === b));
      renderAll();
    });
  });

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

  /* Subtle scroll chrome */
  const barEl = $("readProgress");
  let scrollRaf = 0;
  const updateScrollChrome = () => {
    scrollRaf = 0;
    const max = Math.max(1, document.documentElement.scrollHeight - window.innerHeight);
    if (barEl) barEl.style.transform = `scaleX(${Math.min(1, Math.max(0, window.scrollY / max)).toFixed(4)})`;
    const probe = window.scrollY + 140;
    let activeId = "";
    document.querySelectorAll("main section[id]").forEach((sec) => { if (sec.offsetTop <= probe) activeId = sec.id; });
    document.querySelectorAll(".mast-nav a[href^='#']").forEach((a) => {
      a.classList.toggle("is-current", a.getAttribute("href") === `#${activeId}`);
    });
  };
  window.addEventListener("scroll", () => { if (!scrollRaf) scrollRaf = requestAnimationFrame(updateScrollChrome); }, { passive: true });
  window.addEventListener("resize", updateScrollChrome, { passive: true });

  document.querySelectorAll("a[href^='#']").forEach((a) => {
    a.addEventListener("click", (e) => {
      const id = a.getAttribute("href").slice(1);
      const target = id ? document.getElementById(id) : null;
      if (!target) return;
      e.preventDefault();
      target.scrollIntoView({ behavior: reducedMotion ? "auto" : "smooth", block: "start" });
      history.replaceState(null, "", `#${id}`);
    });
  });

  document.querySelectorAll(".sc-cell").forEach((el) => {
    el.addEventListener("pointermove", (e) => {
      const r = el.getBoundingClientRect();
      el.style.setProperty("--mx", `${(e.clientX - r.left).toFixed(0)}px`);
      el.style.setProperty("--my", `${(e.clientY - r.top).toFixed(0)}px`);
    });
  });

  /* Initial Render */
  buildFeatureSliders();
  renderEloChart();
  renderQs();
  renderAll();
  updateScrollChrome();

  if (!reducedMotion && "IntersectionObserver" in window) {
    const io = new IntersectionObserver((entries) => {
      entries.forEach((en) => {
        if (!en.isIntersecting) return;
        en.target.classList.add("is-visible");
        en.target.classList.remove("reveal-wait");
        io.unobserve(en.target);
      });
    }, { threshold: 0.08 });
    document.querySelectorAll(".reveal-card").forEach((c) => {
      if (c.getBoundingClientRect().top > window.innerHeight * 0.95) c.classList.add("reveal-wait");
      io.observe(c);
    });
  }
})();
