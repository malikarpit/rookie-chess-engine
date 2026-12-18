/* Rookie C++20 Chess Engine — Interactive 64-Bit Bitboard & Tapered Eval Lab */
(function () {
  "use strict";

  const FILES = "abcdefgh";
  const SYMBOLS = { R: "♜", B: "♝", Q: "♛", N: "♞", K: "♚" };

  let activePiece = "R";
  let activeSq = 27; // d4
  let blockerMode = false;
  const blockers = new Set([29, 43, 19]); // f4, d6, d3

  function sqName(sq) {
    return FILES[sq % 8] + (Math.floor(sq / 8) + 1);
  }

  function rayAttacks(sq, dirs, occSet) {
    const out = new Set();
    const r0 = Math.floor(sq / 8);
    const f0 = sq % 8;
    for (const [dr, df] of dirs) {
      let r = r0 + dr;
      let f = f0 + df;
      while (r >= 0 && r < 8 && f >= 0 && f < 8) {
        const target = r * 8 + f;
        out.add(target);
        if (occSet.has(target)) break;
        r += dr;
        f += df;
      }
    }
    return out;
  }

  function computeAttacks(piece, sq, occSet) {
    const r0 = Math.floor(sq / 8);
    const f0 = sq % 8;
    if (piece === "R") return rayAttacks(sq, [[1, 0], [-1, 0], [0, 1], [0, -1]], occSet);
    if (piece === "B") return rayAttacks(sq, [[1, 1], [1, -1], [-1, 1], [-1, -1]], occSet);
    if (piece === "Q") {
      return rayAttacks(
        sq,
        [[1, 0], [-1, 0], [0, 1], [0, -1], [1, 1], [1, -1], [-1, 1], [-1, -1]],
        occSet
      );
    }
    const out = new Set();
    const offsets =
      piece === "N"
        ? [[2, 1], [2, -1], [-2, 1], [-2, -1], [1, 2], [1, -2], [-1, 2], [-1, -2]]
        : [[1, 0], [-1, 0], [0, 1], [0, -1], [1, 1], [1, -1], [-1, 1], [-1, -1]];
    for (const [dr, df] of offsets) {
      const r = r0 + dr;
      const f = f0 + df;
      if (r >= 0 && r < 8 && f >= 0 && f < 8) out.add(r * 8 + f);
    }
    return out;
  }

  function setToHex(bitSet) {
    let mask = 0n;
    for (const sq of bitSet) mask |= 1n << BigInt(sq);
    return "0x" + mask.toString(16).toUpperCase().padStart(16, "0") + "ULL";
  }

  function renderBitplane(attackSet) {
    const lines = [];
    for (let r = 7; r >= 0; r--) {
      let row = `${r + 1} | `;
      for (let f = 0; f < 8; f++) {
        const sq = r * 8 + f;
        if (sq === activeSq) row += "P ";
        else if (attackSet.has(sq)) row += "1 ";
        else if (blockers.has(sq)) row += "x ";
        else row += ". ";
      }
      lines.push(row.trimEnd());
    }
    lines.push("    a b c d e f g h");
    return lines.join("\n");
  }

  function renderBoard() {
    const attacks = computeAttacks(activePiece, activeSq, blockers);
    const board = document.getElementById("chessboard");
    board.innerHTML = "";

    for (let r = 7; r >= 0; r--) {
      for (let f = 0; f < 8; f++) {
        const sq = r * 8 + f;
        const btn = document.createElement("button");
        btn.type = "button";
        const isLight = (r + f) % 2 === 1;
        btn.className = "sq " + (isLight ? "sq-light" : "sq-dark");
        if (sq === activeSq) btn.classList.add("is-piece");
        else if (attacks.has(sq)) btn.classList.add("is-attack");
        if (blockers.has(sq) && sq !== activeSq) btn.classList.add("is-blocker");

        const coord = `<span class="sq-coord">${sqName(sq)}</span>`;
        let glyph = "";
        if (sq === activeSq) glyph = SYMBOLS[activePiece];
        else if (blockers.has(sq)) glyph = "♟";
        else if (attacks.has(sq)) glyph = "•";
        btn.innerHTML = coord + glyph;
        btn.setAttribute("aria-label", `${sqName(sq)} bit ${sq}`);

        btn.addEventListener("click", () => {
          if (blockerMode) {
            if (sq !== activeSq) {
              if (blockers.has(sq)) blockers.delete(sq);
              else blockers.add(sq);
            }
          } else {
            blockers.delete(sq);
            activeSq = sq;
          }
          renderBoard();
        });
        board.appendChild(btn);
      }
    }

    document.getElementById("bbSquare").textContent = `${sqName(activeSq)} (bit ${activeSq})`;
    document.getElementById("bbAttackHex").textContent = setToHex(attacks);
    document.getElementById("bbOccHex").textContent = setToHex(blockers);
    document.getElementById("bbPopcount").textContent = `${attacks.size} bits`;
    document.getElementById("bbComplexity").textContent =
      ["R", "B", "Q"].includes(activePiece) ? "O(1) Magic Bitboard" : "O(1) Lookup Table";
    document.getElementById("bbBitplane").textContent = renderBitplane(attacks);
  }

  document.querySelectorAll(".piece-tabs .chip").forEach((chip) => {
    chip.addEventListener("click", () => {
      document.querySelectorAll(".piece-tabs .chip").forEach((c) => c.classList.remove("is-active"));
      chip.classList.add("is-active");
      activePiece = chip.dataset.piece;
      renderBoard();
    });
  });

  const blockerToggle = document.getElementById("blockerToggle");
  blockerToggle.addEventListener("click", () => {
    blockerMode = !blockerMode;
    blockerToggle.textContent = blockerMode ? "Mode: Toggle Blockers" : "Mode: Move Piece";
    blockerToggle.classList.toggle("btn-primary", blockerMode);
    blockerToggle.classList.toggle("btn-secondary", !blockerMode);
  });

  document.getElementById("clearBlockers").addEventListener("click", () => {
    blockers.clear();
    renderBoard();
  });

  /* ---------------- Tapered Eval Calculator ---------------- */
  const slPhase = document.getElementById("slPhase");
  const slPassed = document.getElementById("slPassed");
  const slKing = document.getElementById("slKing");
  const slMob = document.getElementById("slMob");
  const slBishop = document.getElementById("slBishop");

  function renderEval() {
    const phase = Number(slPhase.value);
    const passed = Number(slPassed.value);
    const king = Number(slKing.value);
    const mob = Number(slMob.value);
    const bishop = Number(slBishop.value);

    const phaseName = phase >= 18 ? "Opening / Early MG" : phase >= 8 ? "Middlegame" : "Endgame";
    document.getElementById("valPhase").textContent = `${phase} / 24 (${phaseName})`;
    document.getElementById("valPassed").textContent = String(passed);
    document.getElementById("valKing").textContent = String(king);
    document.getElementById("valMob").textContent = mob >= 0 ? `+${mob}` : String(mob);
    document.getElementById("valBishop").textContent = bishop ? "Yes" : "No";

    const mg = passed * 25 - king * 45 + mob * 30 + bishop * 30;
    const eg = passed * 95 - king * 5 + mob * 40 + bishop * 55;
    const tapered = Math.trunc((mg * phase + eg * (24 - phase)) / 24);
    const pawns = (tapered / 100).toFixed(2);
    const sign = tapered >= 0 ? "+" : "";

    document.getElementById("evalTotal").textContent = `${sign}${pawns}`;
    document.getElementById("evalMg").textContent = `${mg >= 0 ? "+" : ""}${mg} cp`;
    document.getElementById("evalEg").textContent = `${eg >= 0 ? "+" : ""}${eg} cp`;

    const mgPct = Math.round((phase / 24) * 100);
    document.getElementById("mgPct").textContent = `${mgPct}%`;
    document.getElementById("egPct").textContent = `${100 - mgPct}%`;
    document.getElementById("phaseFill").style.width = `${mgPct}%`;

    document.getElementById("evalFormula").textContent =
`// Continuous Phase Tapering (src/eval/heuristic.cpp)
int phase = ${phase}; // clamped to [0, 24]
int score_mg = ${mg}; // passed(${passed}*25) - king(${king}*45) + mob(${mob}*30) + bishop(${bishop}*30)
int score_eg = ${eg}; // passed(${passed}*95) - king(${king}*5) + mob(${mob}*40) + bishop(${bishop}*55)
int score    = (score_mg * ${phase} + score_eg * ${24 - phase}) / 24;
// => ${tapered} cp (${sign}${pawns} pawns)`;
  }

  [slPhase, slPassed, slKing, slMob, slBishop].forEach((el) => el.addEventListener("input", renderEval));

  /* ---------------- Quick Start & Theme ---------------- */
  const QUICKSTART = {
    build: `git clone https://github.com/malikarpit/rookie-chess-engine.git
cd rookie-chess-engine
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target chess_bot chess_tests --parallel
ctest --test-dir build --output-on-failure
pytest tests/test_analytics.py -v`,
    uci: `printf "uci\\nisready\\nposition startpos\\ngo depth 9\\nquit\\n" | ./build/chess_bot`,
    play: `python3 play.py`,
    lichess: `cp .env.example .env
# Add LICHESS_TOKEN=lip_... to .env
./deployment/launch.sh`,
  };

  let activeQs = "build";
  const qsCode = document.getElementById("qsCode");
  function renderQs() { qsCode.textContent = QUICKSTART[activeQs]; }

  document.querySelectorAll(".qs-tab").forEach((tab) => {
    tab.addEventListener("click", () => {
      document.querySelectorAll(".qs-tab").forEach((t) => {
        t.classList.remove("is-active");
        t.setAttribute("aria-selected", "false");
      });
      tab.classList.add("is-active");
      tab.setAttribute("aria-selected", "true");
      activeQs = tab.dataset.qs;
      renderQs();
    });
  });

  document.getElementById("copyQsBtn").addEventListener("click", async (e) => {
    const btn = e.currentTarget;
    try {
      await navigator.clipboard.writeText(qsCode.textContent);
      btn.textContent = "Copied!";
    } catch {
      btn.textContent = "Select & Copy";
    }
    setTimeout(() => { btn.textContent = "Copy"; }, 1400);
  });

  const htmlEl = document.documentElement;
  const saved = localStorage.getItem("rookie_theme");
  if (saved === "light" || saved === "dark") htmlEl.setAttribute("data-theme", saved);
  document.getElementById("themeToggle").addEventListener("click", () => {
    const next = htmlEl.getAttribute("data-theme") === "dark" ? "light" : "dark";
    htmlEl.setAttribute("data-theme", next);
    localStorage.setItem("rookie_theme", next);
  });

  renderBoard();
  renderEval();
  renderQs();
})();
