/* ApexChess v5 — Arena & Personal Chess Trainer Client (100% Offline, Zero CDN) */

const FILES = ["a", "b", "c", "d", "e", "f", "g", "h"];
const RANKS = ["1", "2", "3", "4", "5", "6", "7", "8"];

// High-contrast offline vector SVG chess pieces
const PIECE_SVGS = {
  K: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="#fff" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M22.5 11.63V6M20 8h5" stroke-linejoin="miter"/><path d="M22.5 25s4.5-7.5 3-10.5c0 0-1-2.5-3-2.5s-3 2.5-3 2.5c-1.5 3 3 10.5 3 10.5" stroke-linecap="butt" stroke-linejoin="miter"/><path d="M11.5 37c5.5 3.5 15.5 3.5 21 0v-7s9-4.5 6-10.5c-4-6.5-13.5-3.5-16 4V27v-3.5c-3.5-7.5-13-10.5-16-4-3 6 5 10 5 10V37z"/><path d="M11.5 30c5.5-3 15.5-3 21 0m-21 3.5c5.5-3 15.5-3 21 0m-21 3.5c5.5-3 15.5-3 21 0" fill="none"/></g></svg>`,
  Q: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="#fff" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><circle cx="6" cy="12" r="2.75"/><circle cx="14" cy="9" r="2.75"/><circle cx="22.5" cy="8" r="2.75"/><circle cx="31" cy="9" r="2.75"/><circle cx="39" cy="12" r="2.75"/><path d="M9 26c8.5-1.5 21-1.5 27 0l2.5-12.5L31 25l-.3-14.1-5.2 13.6-3-14.5-3 14.5-5.2-13.6L14 25 6.5 13.5 9 26z" stroke-linecap="butt"/><path d="M9 26c0 2 1.5 2 2.5 4 1 1.5 1 1 .5 3.5-1.5 1-1.5 2.5-1.5 2.5-1.5 1.5.5 2.5.5 2.5 6.5 1 16.5 1 23 0 0 0 1.5-1 0-2.5 0 0 .5-1.5-1-2.5-.5-2.5-.5-2 .5-3.5 1-2 2.5-2 2.5-4-8.5-1.5-18.5-1.5-27 0z"/><path d="M11.5 30c3.5-1 18.5-1 22 0M12 33.5c6-1 15-1 21 0" fill="none"/></g></svg>`,
  R: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="#fff" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M9 39h27v-3H9v3zM12 36v-4h21v4H12zM11 14V9h4v2h5V9h5v2h5V9h4v5" stroke-linecap="butt"/><path d="M34 14l-3 3H14l-3-3"/><path d="M31 17v12.5H14V17" stroke-linecap="butt" stroke-linejoin="miter"/><path d="M31 29.5l1.5 2.5h-20l1.5-2.5"/><path d="M11 14h23" fill="none" stroke-linejoin="miter"/></g></svg>`,
  B: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="none" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><g fill="#fff" stroke-linecap="butt"><path d="M9 36c3.39-.97 10.11.43 13.5-2 3.39 2.43 10.11 1.03 13.5 2 0 0 1.65.54 3 2-.68.97-1.65.99-3 .5-3.39-.97-10.11.46-13.5-1-3.39 1.46-10.11.03-13.5 1-1.35.49-2.32.47-3-.5 1.35-1.46 3-2 3-2z"/><path d="M15 32c2.5 2.5 12.5 2.5 15 0 .5-1.5 0-2 0-2 0-2.5-2.5-4-2.5-4 5.5-1.5 6-11.5-5-15.5-11 4-10.5 14-5 15.5 0 0-2.5 1.5-2.5 4 0 0-.5.5 0 2z"/><circle cx="22.5" cy="8" r="2.5"/></g><path d="M17.5 26h10M15 30h15m-7.5-14.5v5M20 18h5" stroke-linejoin="miter"/></g></svg>`,
  N: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="none" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M22 10c10.5 1 16.5 8 16 29H15c0-9 10-6.5 8-21" fill="#fff"/><path d="M24 18c.38 2.91-5.55 7.37-8 9-3 2-2.82 4.34-5 4-1.042-.94 1.41-3.04 0-3-1 0 .19 1.23-1 2-1 0-4.003 1-4-4 0-2 6-12 6-12s1.89-1.9 2-3.5c-.73-.994-.5-2-.5-3 1-1 3 2.5 3 2.5h2s.78-1.992 2.5-3c1 0 1 3 1 3" fill="#fff"/><circle cx="9.5" cy="25.5" r=".5" fill="#111"/><ellipse cx="14.9" cy="15.7" rx=".5" ry="1.5" transform="rotate(30 14.9 15.7)" fill="#111"/></g></svg>`,
  P: `<svg viewBox="0 0 45 45" class="piece-svg"><path d="M22.5 9c-2.21 0-4 1.79-4 4 0 .89.29 1.71.78 2.38C17.33 16.5 16 18.59 16 21c0 2.03.94 3.84 2.41 5.03-3 1.06-7.41 5.55-7.41 13.47h23c0-7.92-4.41-12.41-7.41-13.47 1.47-1.19 2.41-3 2.41-5.03 0-2.41-1.33-4.5-3.28-5.62.49-.67.78-1.49.78-2.38 0-2.21-1.79-4-4-4z" fill="#fff" stroke="#111" stroke-width="1.5" stroke-linecap="round"/></svg>`,
  k: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="none" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M22.5 11.63V6M20 8h5" stroke-linejoin="miter"/><path d="M22.5 25s4.5-7.5 3-10.5c0 0-1-2.5-3-2.5s-3 2.5-3 2.5c-1.5 3 3 10.5 3 10.5" fill="#1b1f26" stroke-linecap="butt" stroke-linejoin="miter"/><path d="M11.5 37c5.5 3.5 15.5 3.5 21 0v-7s9-4.5 6-10.5c-4-6.5-13.5-3.5-16 4V27v-3.5c-3.5-7.5-13-10.5-16-4-3 6 5 10 5 10V37z" fill="#1b1f26"/><path d="M11.5 30c5.5-3 15.5-3 21 0m-21 3.5c5.5-3 15.5-3 21 0m-21 3.5c5.5-3 15.5-3 21 0" stroke="#e2e8f0"/></g></svg>`,
  q: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="#1b1f26" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><circle cx="6" cy="12" r="2.75"/><circle cx="14" cy="9" r="2.75"/><circle cx="22.5" cy="8" r="2.75"/><circle cx="31" cy="9" r="2.75"/><circle cx="39" cy="12" r="2.75"/><path d="M9 26c8.5-1.5 21-1.5 27 0l2.5-12.5L31 25l-.3-14.1-5.2 13.6-3-14.5-3 14.5-5.2-13.6L14 25 6.5 13.5 9 26z" stroke-linecap="butt"/><path d="M9 26c0 2 1.5 2 2.5 4 1 1.5 1 1 .5 3.5-1.5 1-1.5 2.5-1.5 2.5-1.5 1.5.5 2.5.5 2.5 6.5 1 16.5 1 23 0 0 0 1.5-1 0-2.5 0 0 .5-1.5-1-2.5-.5-2.5-.5-2 .5-3.5 1-2 2.5-2 2.5-4-8.5-1.5-18.5-1.5-27 0z"/><path d="M11 38.5a35 35 1 0 0 23 0" fill="none" stroke="#e2e8f0"/><path d="M11 29a35 35 1 0 1 23 0m-21.5 2.5h20m-21 3a35 35 1 0 0 22 0" fill="none" stroke="#e2e8f0"/></g></svg>`,
  r: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="#1b1f26" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M9 39h27v-3H9v3zM12.5 32l1.5-2.5h17l1.5 2.5h-20zM12 36v-4h21v4H12z" stroke-linecap="butt"/><path d="M14 29.5v-13h17v13H14z" stroke-linecap="butt" stroke-linejoin="miter"/><path d="M14 16.5L11 14h23l-3 2.5H14zM11 14V9h4v2h5V9h5v2h5V9h4v5H11z" stroke-linecap="butt"/><path d="M12 35.5h21m-20-4h19m-18-2h17m-17-13h17M11 14h23" fill="none" stroke="#e2e8f0" stroke-width="1" stroke-linejoin="miter"/></g></svg>`,
  b: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="none" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><g fill="#1b1f26" stroke-linecap="butt"><path d="M9 36c3.39-.97 10.11.43 13.5-2 3.39 2.43 10.11 1.03 13.5 2 0 0 1.65.54 3 2-.68.97-1.65.99-3 .5-3.39-.97-10.11.46-13.5-1-3.39 1.46-10.11.03-13.5 1-1.35.49-2.32.47-3-.5 1.35-1.46 3-2 3-2z"/><path d="M15 32c2.5 2.5 12.5 2.5 15 0 .5-1.5 0-2 0-2 0-2.5-2.5-4-2.5-4 5.5-1.5 6-11.5-5-15.5-11 4-10.5 14-5 15.5 0 0-2.5 1.5-2.5 4 0 0-.5.5 0 2z"/><circle cx="22.5" cy="8" r="2.5"/></g><path d="M17.5 26h10M15 30h15m-7.5-14.5v5M20 18h5" stroke="#e2e8f0" stroke-linejoin="miter"/></g></svg>`,
  n: `<svg viewBox="0 0 45 45" class="piece-svg"><g fill="none" stroke="#111" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M22 10c10.5 1 16.5 8 16 29H15c0-9 10-6.5 8-21" fill="#1b1f26"/><path d="M24 18c.38 2.91-5.55 7.37-8 9-3 2-2.82 4.34-5 4-1.042-.94 1.41-3.04 0-3-1 0 .19 1.23-1 2-1 0-4.003 1-4-4 0-2 6-12 6-12s1.89-1.9 2-3.5c-.73-.994-.5-2-.5-3 1-1 3 2.5 3 2.5h2s.78-1.992 2.5-3c1 0 1 3 1 3" fill="#1b1f26"/><circle cx="9.5" cy="25.5" r=".7" fill="#e2e8f0" stroke="#e2e8f0"/><ellipse cx="14.9" cy="15.7" rx=".6" ry="1.5" transform="rotate(30 14.9 15.7)" fill="#e2e8f0" stroke="#e2e8f0"/><path d="M24.55 10.4l-.45 1.45.5.15c3.15 1 5.65 2.49 7.9 6.75S35.75 29.06 35.25 39l-.05.5h2.25l.05-.5c.5-10.06-.88-16.85-3.25-21.34-2.37-4.49-5.79-6.64-9.19-7.16l-.51-.1z" fill="#e2e8f0" stroke="none"/></g></svg>`,
  p: `<svg viewBox="0 0 45 45" class="piece-svg"><path d="M22.5 9c-2.21 0-4 1.79-4 4 0 .89.29 1.71.78 2.38C17.33 16.5 16 18.59 16 21c0 2.03.94 3.84 2.41 5.03-3 1.06-7.41 5.55-7.41 13.47h23c0-7.92-4.41-12.41-7.41-13.47 1.47-1.19 2.41-3 2.41-5.03 0-2.41-1.33-4.5-3.28-5.62.49-.67.78-1.49.78-2.38 0-2.21-1.79-4-4-4z" fill="#1b1f26" stroke="#111" stroke-width="1.5" stroke-linecap="round"/></svg>`,
};

const UNICODE_CAPTURED = { Q: "♕", R: "♖", B: "♗", N: "♘", P: "♙", q: "♛", r: "♜", b: "♝", n: "♞", p: "♟" };
const CAT_LABEL = { opening: "Abertura", tactics: "Tática", strategy: "Estratégia", endgame: "Finais", defense: "Defesa" };
const QUALITY_LABEL = {
  brilliant: "Brilhante !!",
  excellent: "Excelente !",
  good: "Bom ✓",
  inaccuracy: "Imprecisão ?!",
  mistake: "Erro ?",
  blunder: "Blunder ??",
};

// ============================================================
// Global App State
// ============================================================
let configData = { engines: [], presets: [] };
let engineById = {};
let gameState = null;
let profileData = null;
let drillsList = [];
let puzzlesList = [];
let repertoireLines = [];
let activeRep = null;
let repStepIdx = 0;
let repSelectedSq = null;

let rushPuzzles = [];
let rushIdx = 0;
let rushScore = 0;
let rushLives = 3;
let rushActive = false;
let rushTransitioning = false;
let rushTimerId = null;
let rushSelectedSq = null;

let autoAnalyzedGameId = -1;
let lastAutoAnalysisReport = null; // { gameId, report }
let activeAiReqToken = 0;
let activePuzzle = null;
let puzzleSelectedSq = null;
let activeDrill = null;
let activeDrillHintStep = 0;

let selectedMode = "human_white";
let boardFlipped = false;
let selectedSq = null;
let aiPaused = false;
let aiRequestInFlight = false;
let thinkingTimerId = null;
let thinkingStartMs = 0;

let coachHintLevel = 0;
let coachHintSq = null;
let boardArrows = []; // {from, to, color}
let rmbStartSq = null;

// Analysis Studio State
let analysisReport = null;
let analysisPlyIdx = 0; // 0 = before move 1, k = after move k

// Subtle synthesized Web Audio feedback (zero external audio files!)
let audioCtx = null;
let soundEnabled = localStorage.getItem("apex_sound") !== "0";
let showLegalHints = localStorage.getItem("apex_show_legal") !== "0";
function showToast(msg, kind = "") {
  const c = document.getElementById("toast-container");
  if (!c) return;
  const el = document.createElement("div");
  el.className = `toast ${kind}`;
  el.textContent = msg;
  c.appendChild(el);
  setTimeout(() => el.remove(), 3400);
}
function playSound(type) {
  if (!soundEnabled) return;
  try {
    if (!audioCtx) audioCtx = new (window.AudioContext || window.webkitAudioContext)();
    const osc = audioCtx.createOscillator();
    const gain = audioCtx.createGain();
    osc.connect(gain);
    gain.connect(audioCtx.destination);
    const now = audioCtx.currentTime;
    if (type === "capture") {
      osc.frequency.setValueAtTime(280, now);
      osc.frequency.exponentialRampToValueAtTime(110, now + 0.08);
      gain.gain.setValueAtTime(0.11, now);
      gain.gain.exponentialRampToValueAtTime(0.001, now + 0.09);
      osc.start(now); osc.stop(now + 0.09);
    } else if (type === "check") {
      osc.frequency.setValueAtTime(560, now);
      osc.frequency.exponentialRampToValueAtTime(420, now + 0.14);
      gain.gain.setValueAtTime(0.1, now);
      gain.gain.exponentialRampToValueAtTime(0.001, now + 0.15);
      osc.start(now); osc.stop(now + 0.15);
    } else {
      osc.frequency.setValueAtTime(210, now);
      osc.frequency.exponentialRampToValueAtTime(140, now + 0.055);
      gain.gain.setValueAtTime(0.08, now);
      gain.gain.exponentialRampToValueAtTime(0.001, now + 0.06);
      osc.start(now); osc.stop(now + 0.06);
    }
  } catch (_) {}
}

// ============================================================
// Helpers: FEN parsing & SVG Arrow Drawing
// ============================================================
function parseFenBoard(fen) {
  const placement = fen.split(" ")[0];
  const map = {};
  const rows = placement.split("/");
  for (let r = 0; r < 8; r++) {
    let f = 0;
    for (const ch of rows[r]) {
      if (ch >= "1" && ch <= "8") f += parseInt(ch, 10);
      else {
        map[FILES[f] + String(8 - r)] = ch;
        f++;
      }
    }
  }
  return map;
}

function sqToCoords(sq, flipped) {
  const f = FILES.indexOf(sq[0]);
  const r = parseInt(sq[1], 10) - 1;
  const col = flipped ? 7 - f : f;
  const row = flipped ? r : 7 - r;
  return { x: col * 100 + 50, y: row * 100 + 50 };
}

function renderArrowsSvg(svgEl, arrows, flipped) {
  if (!svgEl) return;
  if (!arrows || !arrows.length) {
    svgEl.innerHTML = "";
    return;
  }
  const defs = `
    <defs>
      <marker id="ah-green" markerWidth="4" markerHeight="4" refX="2.5" refY="2" orient="auto">
        <polygon points="0 0, 4 2, 0 4" fill="rgba(16,185,129,0.88)" />
      </marker>
      <marker id="ah-red" markerWidth="4" markerHeight="4" refX="2.5" refY="2" orient="auto">
        <polygon points="0 0, 4 2, 0 4" fill="rgba(239,68,68,0.88)" />
      </marker>
      <marker id="ah-gold" markerWidth="4" markerHeight="4" refX="2.5" refY="2" orient="auto">
        <polygon points="0 0, 4 2, 0 4" fill="rgba(251,191,36,0.88)" />
      </marker>
      <marker id="ah-blue" markerWidth="4" markerHeight="4" refX="2.5" refY="2" orient="auto">
        <polygon points="0 0, 4 2, 0 4" fill="rgba(56,189,248,0.88)" />
      </marker>
    </defs>`;
  const colorMap = {
    green: { stroke: "rgba(16,185,129,0.82)", marker: "url(#ah-green)" },
    red: { stroke: "rgba(239,68,68,0.82)", marker: "url(#ah-red)" },
    gold: { stroke: "rgba(251,191,36,0.82)", marker: "url(#ah-gold)" },
    blue: { stroke: "rgba(56,189,248,0.82)", marker: "url(#ah-blue)" },
  };
  const lines = arrows
    .map((a) => {
      if (!a.from || !a.to || a.from === a.to) return "";
      const p1 = sqToCoords(a.from, flipped);
      const p2 = sqToCoords(a.to, flipped);
      const dx = p2.x - p1.x, dy = p2.y - p1.y;
      const len = Math.hypot(dx, dy) || 1;
      const ex = p2.x - (dx / len) * 20;
      const ey = p2.y - (dy / len) * 20;
      const c = colorMap[a.color || "green"] || colorMap.green;
      return `<line x1="${p1.x}" y1="${p1.y}" x2="${ex}" y2="${ey}" stroke="${c.stroke}" stroke-width="14" stroke-linecap="round" marker-end="${c.marker}" />`;
    })
    .join("");
  svgEl.innerHTML = defs + lines;
}

// ============================================================
// Navigation & Initialization
// ============================================================
function switchView(viewName) {
  document.querySelectorAll(".nav-tab").forEach((b) => b.classList.toggle("active", b.dataset.view === viewName));
  document.querySelectorAll(".view-section").forEach((s) => s.classList.toggle("active", s.id === `view-${viewName}`));
  if (viewName === "profile") loadProfile();
  if (viewName === "train") {
    loadPuzzles();
    loadDrills();
    loadRepertoire();
    loadRushMeta();
  }
  if (viewName === "analysis") {
    populateLabControls();
  }
  if (viewName === "history") loadHistory();
}

async function init() {
  const res = await fetch("/api/config");
  configData = await res.json();
  engineById = {};
  for (const e of configData.engines) engineById[e.id] = e;

  populateSetupControls();
  bindEvents();

  const stRes = await fetch("/api/state");
  gameState = await stRes.json();
  renderAll();
  await loadProfile();
}

function populateSetupControls() {
  const $w = document.getElementById("white-engine");
  const $b = document.getElementById("black-engine");
  for (const sel of [$w, $b]) {
    sel.innerHTML = "";
    for (const e of configData.engines) {
      const opt = document.createElement("option");
      opt.value = e.id;
      opt.textContent = e.name;
      sel.appendChild(opt);
    }
  }
  $w.value = "titan";
  $b.value = "valkyrie";
  updateEngineDescriptions();

  const $ps = document.getElementById("preset-select");
  $ps.innerHTML = "";
  for (const p of configData.presets) {
    const opt = document.createElement("option");
    opt.value = p.id;
    opt.textContent = p.name;
    $ps.appendChild(opt);
  }
  applyPreset(configData.presets[0]);
  updateSetupPanels();
}

function updateEngineDescriptions() {
  const we = engineById[document.getElementById("white-engine").value];
  const be = engineById[document.getElementById("black-engine").value];
  document.getElementById("white-engine-desc").textContent = we ? (we.tagline || we.description) : "";
  document.getElementById("black-engine-desc").textContent = be ? (be.tagline || be.description) : "";
}

function applyPreset(preset) {
  if (!preset) return;
  document.getElementById("fen-input").value = preset.fen;
  document.getElementById("preset-note").textContent = preset.note || "";
}

function updateSetupPanels() {
  const wDis = selectedMode === "human_white" || selectedMode === "human_vs_human";
  const bDis = selectedMode === "human_black" || selectedMode === "human_vs_human";
  document.getElementById("white-config-panel").classList.toggle("disabled", wDis);
  document.getElementById("black-config-panel").classList.toggle("disabled", bDis);
  document.getElementById("adaptive-elo-section").classList.toggle("hidden", selectedMode === "human_vs_human");
}

function updateEloSliderLabel() {
  const v = parseInt(document.getElementById("setup-elo-slider").value, 10);
  const lbl = document.getElementById("setup-elo-label");
  lbl.textContent = v >= 2950 ? "Força Máxima v5 (~3150+ ELO)" : `Sparring Calibrado (~${v} ELO)`;
}

function bindEvents() {
  // Board theme switcher (persisted locally)
  const savedTheme = localStorage.getItem("apex_board_theme") || "wood";
  applyBoardTheme(savedTheme);
  document.querySelectorAll(".theme-dot").forEach((d) => {
    d.addEventListener("click", () => applyBoardTheme(d.dataset.theme));
  });

  // Clickable topbar ELO chip -> Profile
  document.getElementById("topbar-elo-chip").addEventListener("click", () => switchView("profile"));

  // Play view right-column tabs (Moves vs Telemetry)
  document.querySelectorAll(".side-tab").forEach((t) => {
    t.addEventListener("click", () => selectSideTab(t.dataset.sidetab));
  });

  // Quick coach sparring inside setup modal
  document.getElementById("btn-setup-coach-go").addEventListener("click", startRecommendedSparring);

  // Analysis subtabs & Laboratory
  document.querySelectorAll(".an-subtab-btn").forEach((b) => {
    b.addEventListener("click", () => {
      document.querySelectorAll(".an-subtab-btn").forEach((x) => x.classList.toggle("active", x === b));
      document.querySelectorAll(".an-subpanel").forEach((p) => p.classList.toggle("active", p.id === `ansub-${b.dataset.ansub}`));
      if (b.dataset.ansub === "lab") populateLabControls();
    });
  });
  document.getElementById("btn-lab-use-current").addEventListener("click", () => {
    if (gameState && gameState.fen) {
      document.getElementById("lab-fen-input").value = gameState.fen;
      renderStaticBoard(document.getElementById("lab-board"), gameState.fen, false);
      renderArrowsSvg(document.getElementById("lab-arrows"), [], false);
    }
  });
  document.getElementById("lab-fen-input").addEventListener("change", () => {
    const f = document.getElementById("lab-fen-input").value.trim();
    if (f) renderStaticBoard(document.getElementById("lab-board"), f, false);
  });
  document.getElementById("btn-lab-eval").addEventListener("click", runLabEval);
  document.getElementById("btn-lab-play").addEventListener("click", () => {
    const f = document.getElementById("lab-fen-input").value.trim();
    const eng = document.getElementById("lab-engine-select").value || "valkyrie";
    const side = f.split(" ")[1] === "b" ? "human_black" : "human_white";
    startNewGame({ mode: side, white_engine: eng, black_engine: eng, white_time: 1.5, black_time: 1.5, fen: f });
  });

  // Repertoire controls
  document.getElementById("btn-rep-hint").addEventListener("click", () => {
    if (!activeRep || repStepIdx >= activeRep.steps.length) return;
    const st = activeRep.steps[repStepIdx];
    renderArrowsSvg(
      document.getElementById("rep-arrows"),
      [{ from: st.uci.slice(0, 2), to: st.uci.slice(2, 4), color: "gold" }],
      activeRep.side === "black"
    );
    setRepFeedback(`💡 Lance teórico: <strong>${st.san}</strong> — ${st.note}`, "");
  });
  document.getElementById("btn-rep-restart").addEventListener("click", () => {
    if (activeRep) openRepertoireLine(activeRep);
  });
  document.getElementById("btn-rep-spar").addEventListener("click", () => {
    if (!activeRep) return;
    const fen = repStepIdx > 0 ? activeRep.steps[repStepIdx - 1].fen_after : "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    const mode = activeRep.side === "white" ? "human_white" : "human_black";
    const baseElo = (profileData && profileData.estimated_elo) || 1200;
    const elo = Math.min(2800, Math.max(1000, baseElo + 50));
    startNewGame({ mode, white_engine: "titan", black_engine: "titan", white_time: 1.2, black_time: 1.2, ai_target_elo: elo, fen });
  });

  // Puzzle Rush controls
  document.getElementById("btn-rush-start").addEventListener("click", startPuzzleRush);
  document.getElementById("btn-rush-skip").addEventListener("click", () => {
    if (!rushActive || rushTransitioning) return;
    handleRushWrong("(pulou)");
  });

  // Analysis PGN copy, new import & direct retry mistake
  document.getElementById("btn-an-copy-pgn").addEventListener("click", copyAnalysisPgn);
  document.getElementById("btn-an-new-import").addEventListener("click", () => {
    document.getElementById("analysis-studio").classList.add("hidden");
    document.getElementById("analysis-empty").classList.remove("hidden");
  });
  document.getElementById("btn-an-retry-mistake").addEventListener("click", retrySelectedMistake);

  // Nav tabs
  document.querySelectorAll(".nav-tab").forEach((btn) => {
    btn.addEventListener("click", () => switchView(btn.dataset.view));
  });

  // Home Menu actions
  document.getElementById("btn-home-play").addEventListener("click", () => {
    document.getElementById("setup-modal").classList.remove("hidden");
  });
  document.getElementById("btn-home-sparring").addEventListener("click", startRecommendedSparring);
  document.getElementById("btn-home-infinite-ex").addEventListener("click", () => {
    switchView("train");
    selectTrainSubtab("puzzles");
    generateInfiniteExercise();
  });
  document.querySelectorAll(".home-card[data-home-action]").forEach((card) => {
    card.addEventListener("click", () => {
      const act = card.dataset.homeAction;
      if (act === "setup") document.getElementById("setup-modal").classList.remove("hidden");
      else switchView(act);
    });
  });

  // Infinite AI exercise buttons
  document.getElementById("btn-gen-infinite").addEventListener("click", generateInfiniteExercise);
  document.getElementById("btn-gen-infinite-empty").addEventListener("click", generateInfiniteExercise);

  // Auto-save profile settings on change + Reset Profile modal
  for (const id of ["input-player-name", "input-current-elo", "input-target-elo"]) {
    document.getElementById(id).addEventListener("change", () => saveProfileSettings(true));
  }
  document.getElementById("btn-open-reset-profile").addEventListener("click", () => {
    document.getElementById("reset-modal").classList.remove("hidden");
  });
  document.getElementById("btn-cancel-reset").addEventListener("click", () => {
    document.getElementById("reset-modal").classList.add("hidden");
  });
  document.getElementById("reset-modal").addEventListener("click", (ev) => {
    if (ev.target.id === "reset-modal") ev.target.classList.add("hidden");
  });
  document.getElementById("btn-confirm-reset").addEventListener("click", resetPlayerProfile);

  // Setup modal (always closeable via X, backdrop click, or Esc!)
  document.getElementById("btn-open-setup").addEventListener("click", () => {
    document.getElementById("setup-modal").classList.remove("hidden");
  });
  document.getElementById("btn-close-setup").addEventListener("click", () => {
    document.getElementById("setup-modal").classList.add("hidden");
  });
  document.getElementById("setup-modal").addEventListener("click", (ev) => {
    if (ev.target.id === "setup-modal") ev.target.classList.add("hidden");
  });

  document.getElementById("mode-grid").addEventListener("click", (ev) => {
    const card = ev.target.closest(".mode-card");
    if (!card) return;
    selectedMode = card.dataset.mode;
    document.querySelectorAll(".mode-card").forEach((c) => c.classList.toggle("active", c === card));
    updateSetupPanels();
  });

  document.getElementById("white-engine").addEventListener("change", updateEngineDescriptions);
  document.getElementById("black-engine").addEventListener("change", updateEngineDescriptions);
  document.getElementById("preset-select").addEventListener("change", () => {
    const p = configData.presets.find((x) => x.id === document.getElementById("preset-select").value);
    applyPreset(p);
  });

  document.querySelectorAll(".quick-times").forEach((grp) => {
    grp.addEventListener("click", (ev) => {
      const btn = ev.target.closest("button[data-val]");
      if (!btn) return;
      document.getElementById(grp.dataset.target).value = btn.dataset.val;
    });
  });

  const slider = document.getElementById("setup-elo-slider");
  slider.addEventListener("input", updateEloSliderLabel);
  document.querySelectorAll(".quick-elos button").forEach((b) => {
    b.addEventListener("click", () => {
      slider.value = b.dataset.elo;
      updateEloSliderLabel();
    });
  });

  document.getElementById("btn-start-game").addEventListener("click", () => {
    const eloVal = parseInt(slider.value, 10);
    startNewGame({
      mode: selectedMode,
      white_engine: document.getElementById("white-engine").value,
      black_engine: document.getElementById("black-engine").value,
      white_time: parseFloat(document.getElementById("white-time").value) || 2.0,
      black_time: parseFloat(document.getElementById("black-time").value) || 2.0,
      ai_target_elo: eloVal >= 2950 ? null : eloVal,
      fen: document.getElementById("fen-input").value.trim(),
    });
  });

  // Legal-move hints toggle (Chess.com/Lichess dots ON/OFF, persisted locally)
  const $legalBtn = document.getElementById("btn-legal-toggle");
  const syncLegalBtn = () => {
    $legalBtn.classList.toggle("active-toggle", showLegalHints);
    $legalBtn.textContent = showLegalHints ? "◎" : "○";
    $legalBtn.title = showLegalHints
      ? "Indicador de lances legais: LIGADO (clique para desativar)"
      : "Indicador de lances legais: DESLIGADO (clique para ativar)";
  };
  syncLegalBtn();
  $legalBtn.addEventListener("click", () => {
    showLegalHints = !showLegalHints;
    localStorage.setItem("apex_show_legal", showLegalHints ? "1" : "0");
    syncLegalBtn();
    renderBoard();
    showToast(showLegalHints ? "Indicador de lances legais ativado" : "Indicador de lances legais desativado");
  });

  // Sound toggle (persisted locally) & PGN import
  const $sndBtn = document.getElementById("btn-sound-toggle");
  $sndBtn.textContent = soundEnabled ? "🔊" : "🔇";
  $sndBtn.addEventListener("click", (ev) => {
    soundEnabled = !soundEnabled;
    localStorage.setItem("apex_sound", soundEnabled ? "1" : "0");
    ev.currentTarget.textContent = soundEnabled ? "🔊" : "🔇";
    showToast(soundEnabled ? "Som ativado" : "Som desativado");
  });
  document.getElementById("btn-import-pgn").addEventListener("click", importPgnForAnalysis);

  // Board controls
  document.getElementById("btn-flip").addEventListener("click", () => {
    boardFlipped = !boardFlipped;
    renderBoard();
    renderPlayerBars();
  });

  document.getElementById("btn-undo").addEventListener("click", async () => {
    if (aiRequestInFlight) return;
    clearCoachHint();
    const res = await fetch("/api/undo", { method: "POST", headers: { "Content-Type": "application/json" }, body: "{}" });
    if (res.ok) {
      gameState = await res.json();
      selectedSq = null;
      boardArrows = [];
      if (gameState.mode === "ai_vs_ai") aiPaused = true;
      renderAll();
      if (gameState.is_ai_turn && gameState.mode !== "ai_vs_ai") maybeTriggerAiMove();
    }
  });

  document.getElementById("btn-coach-hint").addEventListener("click", requestCoachHint);
  document.getElementById("btn-analyze-now").addEventListener("click", () => runGameAnalysis(true));
  document.getElementById("btn-gameover-analyze").addEventListener("click", () => runGameAnalysis(true));
  document.getElementById("btn-analysis-current").addEventListener("click", () => runGameAnalysis(true));
  document.getElementById("btn-rematch").addEventListener("click", () => {
    document.getElementById("setup-modal").classList.remove("hidden");
  });

  document.getElementById("btn-ai-toggle").addEventListener("click", () => {
    aiPaused = !aiPaused;
    updateAiControls();
    if (!aiPaused) maybeTriggerAiMove();
  });
  document.getElementById("btn-ai-step").addEventListener("click", () => {
    if (aiPaused && !aiRequestInFlight) triggerSingleAiMove();
  });
  document.getElementById("btn-copy-fen").addEventListener("click", async () => {
    if (!gameState) return;
    try { await navigator.clipboard.writeText(gameState.fen); } catch (_) {}
    const btn = document.getElementById("btn-copy-fen");
    btn.textContent = "✓ Copiado!";
    setTimeout(() => (btn.textContent = "📋 FEN"), 1200);
  });

  // Drill banner controls
  document.getElementById("btn-drill-hint").addEventListener("click", () => {
    if (!activeDrill) return;
    activeDrillHintStep = Math.min(2, activeDrillHintStep + 1);
    const txt = activeDrillHintStep === 1 ? activeDrill.hint_1 : activeDrill.hint_2;
    showCoachHintBox(`💡 Dica do Treino (${activeDrillHintStep}/2): ${txt}`);
  });
  document.getElementById("btn-drill-done").addEventListener("click", async () => {
    if (!activeDrill) return;
    await completeActiveDrill();
  });
  document.getElementById("btn-drill-exit").addEventListener("click", () => {
    activeDrill = null;
    document.getElementById("drill-banner").classList.add("hidden");
  });

  // Profile actions
  document.getElementById("btn-save-profile").addEventListener("click", saveProfileSettings);
  document.getElementById("btn-start-recommended-sparring").addEventListener("click", startRecommendedSparring);
  document.getElementById("btn-go-puzzles").addEventListener("click", () => {
    switchView("train");
    selectTrainSubtab("puzzles");
  });
  document.getElementById("btn-go-drills").addEventListener("click", () => {
    switchView("train");
    selectTrainSubtab("drills");
    if (profileData && profileData.plan) filterDrills(profileData.plan.drill_category);
  });

  // Training hub subtabs & filters
  document.querySelectorAll(".subtab-btn").forEach((b) => {
    b.addEventListener("click", () => selectTrainSubtab(b.dataset.subtab));
  });
  document.getElementById("drill-filters").addEventListener("click", (ev) => {
    const chip = ev.target.closest(".filter-chip");
    if (!chip) return;
    filterDrills(chip.dataset.cat);
  });
  document.getElementById("btn-empty-play").addEventListener("click", () => {
    switchView("play");
    document.getElementById("setup-modal").classList.remove("hidden");
  });
  document.getElementById("chk-show-mastered").addEventListener("change", loadPuzzles);
  document.getElementById("btn-puzzle-hint").addEventListener("click", () => {
    if (!activePuzzle) return;
    renderArrowsSvg(
      document.getElementById("puzzle-arrows"),
      [{ from: activePuzzle.best_move_uci.slice(0, 2), to: activePuzzle.best_move_uci.slice(2, 4), color: "gold" }],
      activePuzzle.side_to_move === "black"
    );
    setPuzzleFeedback(`💡 Dica: mova a peça de <strong>${activePuzzle.best_move_uci.slice(0, 2)}</strong>! (${activePuzzle.explanation})`, "");
  });
  document.getElementById("btn-puzzle-solution").addEventListener("click", () => {
    if (!activePuzzle) return;
    renderArrowsSvg(
      document.getElementById("puzzle-arrows"),
      [{ from: activePuzzle.best_move_uci.slice(0, 2), to: activePuzzle.best_move_uci.slice(2, 4), color: "green" }],
      activePuzzle.side_to_move === "black"
    );
    setPuzzleFeedback(`👁 Solução: <strong>${activePuzzle.best_move_san}</strong> (${activePuzzle.best_move_uci}). ${activePuzzle.explanation}`, "");
  });
  document.getElementById("btn-puzzle-next").addEventListener("click", selectNextPuzzle);

  // Analysis navigation + keyboard arrows
  document.getElementById("btn-an-first").addEventListener("click", () => setAnalysisPly(0));
  document.getElementById("btn-an-prev").addEventListener("click", () => setAnalysisPly(analysisPlyIdx - 1));
  document.getElementById("btn-an-next").addEventListener("click", () => setAnalysisPly(analysisPlyIdx + 1));
  document.getElementById("btn-an-last").addEventListener("click", () => setAnalysisPly(analysisReport ? analysisReport.moves.length : 0));
  document.getElementById("btn-refresh-history").addEventListener("click", loadHistory);

  document.addEventListener("keydown", (ev) => {
    const tag = (ev.target && ev.target.tagName) || "";
    if (tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT") return;
    if (ev.key === "Escape") {
      document.getElementById("setup-modal").classList.add("hidden");
      document.getElementById("reset-modal").classList.add("hidden");
      return;
    }
    if (ev.key.toLowerCase() === "f" && document.getElementById("view-play").classList.contains("active")) {
      boardFlipped = !boardFlipped;
      renderBoard();
      renderPlayerBars();
      return;
    }
    if (!document.getElementById("view-analysis").classList.contains("active") || !analysisReport) return;
    if (ev.key === "ArrowLeft") setAnalysisPly(analysisPlyIdx - 1);
    else if (ev.key === "ArrowRight") setAnalysisPly(analysisPlyIdx + 1);
  });

  // Right-click arrows on main board
  const $b = document.getElementById("chessboard");
  $b.addEventListener("contextmenu", (ev) => ev.preventDefault());
  $b.addEventListener("mousedown", (ev) => {
    if (ev.button === 2) {
      const sqEl = ev.target.closest(".sq");
      rmbStartSq = sqEl ? sqEl.dataset.sq : null;
    } else if (ev.button === 0 && boardArrows.length) {
      boardArrows = [];
      renderArrowsSvg(document.getElementById("board-arrows"), boardArrows, boardFlipped);
    }
  });
  $b.addEventListener("mouseup", (ev) => {
    if (ev.button === 2 && rmbStartSq) {
      const sqEl = ev.target.closest(".sq");
      const endSq = sqEl ? sqEl.dataset.sq : null;
      if (endSq && endSq !== rmbStartSq) {
        const idx = boardArrows.findIndex((a) => a.from === rmbStartSq && a.to === endSq);
        if (idx >= 0) boardArrows.splice(idx, 1);
        else boardArrows.push({ from: rmbStartSq, to: endSq, color: "gold" });
        renderArrowsSvg(document.getElementById("board-arrows"), boardArrows, boardFlipped);
      }
      rmbStartSq = null;
    }
  });
}

// ============================================================
// Play Arena Flow
// ============================================================
async function startNewGame(payload, drillObj = null) {
  const errEl = document.getElementById("setup-error");
  errEl.classList.add("hidden");
  clearCoachHint();
  boardArrows = [];

  const res = await fetch("/api/new_game", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
  });
  const data = await res.json();
  if (!res.ok) {
    errEl.textContent = data.error || "Erro ao iniciar partida.";
    errEl.classList.remove("hidden");
    return;
  }

  gameState = data;
  selectedSq = null;
  aiPaused = false;
  aiRequestInFlight = false;
  activeAiReqToken++;
  stopThinkingIndicator();
  autoAnalyzedGameId = -1;
  lastAutoAnalysisReport = null;
  boardFlipped = payload.mode === "human_black";

  activeDrill = drillObj;
  activeDrillHintStep = 0;
  const db = document.getElementById("drill-banner");
  if (drillObj) {
    document.getElementById("drill-banner-tag").textContent = CAT_LABEL[drillObj.category] || "TREINO";
    document.getElementById("drill-banner-title").textContent = drillObj.title;
    document.getElementById("drill-banner-objective").textContent = drillObj.objective;
    db.classList.remove("hidden");
  } else {
    db.classList.add("hidden");
  }

  // Auto-open Telemetry tab when playing with MIP / AI vs AI so bounds/NPS are immediately visible!
  if (payload.mode === "ai_vs_ai" || payload.white_engine === "mip" || payload.black_engine === "mip" ||
      payload.white_engine === "mip_apex" || payload.black_engine === "mip_apex") {
    selectSideTab("telemetry");
  } else {
    selectSideTab("moves");
  }

  document.getElementById("setup-modal").classList.add("hidden");
  switchView("play");
  renderAll();
  maybeTriggerAiMove();
}

function maybeTriggerAiMove() {
  if (!gameState || !gameState.started || gameState.is_game_over || !gameState.is_ai_turn) return;
  if (gameState.mode === "ai_vs_ai" && aiPaused) return;
  if (aiRequestInFlight) return;
  triggerSingleAiMove();
}

async function triggerSingleAiMove() {
  if (!gameState || gameState.is_game_over || !gameState.is_ai_turn || aiRequestInFlight) return;
  aiRequestInFlight = true;
  const reqToken = ++activeAiReqToken;
  const gid = gameState.game_id;
  const curId = gameState.current_player;
  const engName = (engineById[curId] && engineById[curId].short_name) || curId;
  const budget = gameState.turn === "white" ? gameState.white_time : gameState.black_time;

  startThinkingIndicator(engName, budget);
  renderStatusAndControls();

  let updatedState = false;
  try {
    const res = await fetch("/api/ai_move", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ game_id: gid }),
    });
    const data = await res.json();
    if (res.ok && data.game_id === gid && reqToken === activeAiReqToken) {
      const prevMoves = gameState.moves_san.length;
      gameState = data;
      updatedState = true;
      if (gameState.moves_san.length > prevMoves) {
        const lastSan = gameState.moves_san[gameState.moves_san.length - 1] || "";
        playSound(lastSan.includes("+") || lastSan.includes("#") ? "check" : lastSan.includes("x") ? "capture" : "move");
      }
    }
  } catch (err) {
    console.error("AI move error:", err);
  } finally {
    if (reqToken !== activeAiReqToken) return;
    aiRequestInFlight = false;
    stopThinkingIndicator();
    if (updatedState) renderAll();
    else renderStatusAndControls();
    if (gameState.is_game_over && activeDrill) {
      const go = gameState.game_over || {};
      const humanWon = (gameState.mode === "human_white" && go.winner === "white") ||
                       (gameState.mode === "human_black" && go.winner === "black");
      if ((activeDrill.goal_type === "play_win" && humanWon) ||
          (activeDrill.goal_type === "play_draw" && (go.winner === "draw" || humanWon))) {
        completeActiveDrill();
      }
    }
    if (gameState && !gameState.is_game_over && gameState.is_ai_turn) {
      if (gameState.mode !== "ai_vs_ai" || !aiPaused) setTimeout(maybeTriggerAiMove, 140);
    }
  }
}

function startThinkingIndicator(engName, budgetSec) {
  thinkingStartMs = performance.now();
  const ov = document.getElementById("thinking-overlay");
  const txt = document.getElementById("thinking-text");
  ov.classList.remove("hidden");
  const upd = () => {
    const el = ((performance.now() - thinkingStartMs) / 1000).toFixed(1);
    txt.textContent = `${engName} pensando... ${el}s / ${Number(budgetSec).toFixed(1)}s`;
  };
  upd();
  clearInterval(thinkingTimerId);
  thinkingTimerId = setInterval(upd, 100);
}

function stopThinkingIndicator() {
  clearInterval(thinkingTimerId);
  thinkingTimerId = null;
  document.getElementById("thinking-overlay").classList.add("hidden");
}

function canHumanInteract() {
  return gameState && gameState.started && !gameState.is_game_over && !gameState.is_ai_turn && !aiRequestInFlight;
}

function isOwnPiece(pieceChar) {
  if (!pieceChar || !gameState) return false;
  const isW = pieceChar === pieceChar.toUpperCase();
  return (gameState.turn === "white" && isW) || (gameState.turn === "black" && !isW);
}

async function tryHumanMove(fromSq, toSq) {
  const matching = gameState.legal_moves.filter((u) => u.startsWith(fromSq + toSq));
  if (!matching.length) return false;
  let chosenUci = matching[0];
  if (matching.length > 1) {
    chosenUci = await askPromotion(fromSq, toSq, gameState.turn);
    if (!chosenUci) return false;
  }

  selectedSq = null;
  clearCoachHint();
  boardArrows = [];

  // Check if active drill is a "find_best" exercise!
  if (activeDrill && activeDrill.goal_type === "find_best" && gameState.moves_uci.length === 0) {
    if (activeDrill.accepted_uci.includes(chosenUci)) {
      showCoachHintBox(`🎉 Excelente! Você acertou o lance-chave (${chosenUci}) do treino "${activeDrill.title}"!`);
      await completeActiveDrill();
    } else {
      showCoachHintBox(`⚠ ${chosenUci} não é o lance-chave deste exercício — clique em "Desfazer" para tentar novamente ou use "Dica do Treino"!`);
    }
  }

  const res = await fetch("/api/human_move", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ uci: chosenUci }),
  });
  const data = await res.json();
  if (res.ok) {
    gameState = data;
    const lastSan = gameState.moves_san[gameState.moves_san.length - 1] || "";
    playSound(lastSan.includes("+") || lastSan.includes("#") ? "check" : lastSan.includes("x") ? "capture" : "move");
    renderAll();
    maybeTriggerAiMove();
    return true;
  }
  return false;
}

function askPromotion(fromSq, toSq, turn) {
  return new Promise((resolve) => {
    const $c = document.getElementById("promo-choices");
    const $m = document.getElementById("promo-modal");
    $c.innerHTML = "";
    const finish = (val) => {
      $m.classList.add("hidden");
      $m.onclick = null;
      document.removeEventListener("keydown", onEsc);
      resolve(val);
    };
    const onEsc = (ev) => {
      if (ev.key === "Escape") finish(null);
    };
    $m.onclick = (ev) => {
      if (ev.target === $m) finish(null);
    };
    document.addEventListener("keydown", onEsc);
    const opts = [
      { code: "q", sym: turn === "white" ? "Q" : "q" },
      { code: "r", sym: turn === "white" ? "R" : "r" },
      { code: "b", sym: turn === "white" ? "B" : "b" },
      { code: "n", sym: turn === "white" ? "N" : "n" },
    ];
    for (const o of opts) {
      const btn = document.createElement("button");
      btn.className = "promo-btn";
      btn.innerHTML = PIECE_SVGS[o.sym];
      btn.onclick = () => finish(fromSq + toSq + o.code);
      $c.appendChild(btn);
    }
    $m.classList.remove("hidden");
  });
}

// Live 3-Stage Coach Hint
function showCoachHintBox(html) {
  const box = document.getElementById("coach-hint-box");
  box.innerHTML = html;
  box.classList.remove("hidden");
}
function clearCoachHint() {
  coachHintLevel = 0;
  coachHintSq = null;
  document.getElementById("coach-hint-box").classList.add("hidden");
}

async function requestCoachHint() {
  if (!gameState || !gameState.started || gameState.is_game_over || aiRequestInFlight) return;
  coachHintLevel = Math.min(3, coachHintLevel + 1);
  showCoachHintBox("🤖 Consultando Coach Valkyrie-X v5...");
  const res = await fetch("/api/trainer/hint", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ level: coachHintLevel }),
  });
  const data = await res.json();
  if (!res.ok) {
    showCoachHintBox(`Erro: ${data.error || "Falha ao consultar coach."}`);
    return;
  }
  coachHintSq = data.highlight_sq || null;
  if (data.arrow) {
    boardArrows = [{ from: data.arrow.from, to: data.arrow.to, color: "green" }];
  }
  showCoachHintBox(`<strong>${data.message}</strong>`);
  renderBoard();
}

async function completeActiveDrill() {
  if (!activeDrill) return;
  const res = await fetch("/api/trainer/drill_complete", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({
      drill_id: activeDrill.id,
      category: activeDrill.category,
      completed: true,
      moves_taken: Math.max(1, gameState ? gameState.moves_uci.length : 1),
    }),
  });
  if (res.ok) {
    const d = await res.json();
    profileData = d.profile;
    updateTopbarFromProfile();
    showCoachHintBox(`🏆 Treino <strong>${activeDrill.title}</strong> concluído! Seu eixo de <strong>${CAT_LABEL[activeDrill.category]}</strong> subiu no Pentágono.`);
  }
}

// ============================================================
// Play Arena Rendering
// ============================================================
function renderAll() {
  renderBoard();
  renderPlayerBars();
  renderEvalBar();
  renderStatusAndControls();
  renderTelemetry();
  renderMoveHistory();
}

function renderBoard() {
  const $board = document.getElementById("chessboard");
  if (!gameState) return;
  const pieces = parseFenBoard(gameState.fen);
  const targets = new Set();
  if (selectedSq && canHumanInteract()) {
    for (const u of gameState.legal_moves) if (u.startsWith(selectedSq)) targets.add(u.slice(2, 4));
  }

  const rankOrder = boardFlipped ? [0, 1, 2, 3, 4, 5, 6, 7] : [7, 6, 5, 4, 3, 2, 1, 0];
  const fileOrder = boardFlipped ? [7, 6, 5, 4, 3, 2, 1, 0] : [0, 1, 2, 3, 4, 5, 6, 7];

  $board.innerHTML = "";
  for (let ri = 0; ri < 8; ri++) {
    const r = rankOrder[ri];
    for (let fi = 0; fi < 8; fi++) {
      const f = fileOrder[fi];
      const sq = FILES[f] + RANKS[r];
      const div = document.createElement("div");
      div.className = `sq ${(f + r) % 2 === 1 ? "light" : "dark"}`;
      div.dataset.sq = sq;

      if (gameState.last_move && (sq === gameState.last_move.from || sq === gameState.last_move.to)) div.classList.add("last-move");
      if (selectedSq === sq) div.classList.add("selected");
      if (coachHintSq === sq) div.classList.add("hint-sq");
      if (gameState.check_square === sq) div.classList.add("in-check");
      if (showLegalHints && targets.has(sq)) div.classList.add(pieces[sq] ? "legal-capture" : "legal-target");

      if (fi === 0) {
        const rs = document.createElement("span");
        rs.className = "coord-rank";
        rs.textContent = RANKS[r];
        div.appendChild(rs);
      }
      if (ri === 7) {
        const fs = document.createElement("span");
        fs.className = "coord-file";
        fs.textContent = FILES[f];
        div.appendChild(fs);
      }

      const pc = pieces[sq];
      if (pc) {
        const pw = document.createElement("div");
        pw.className = "piece-wrap";
        pw.innerHTML = PIECE_SVGS[pc];
        if (canHumanInteract() && isOwnPiece(pc)) {
          pw.draggable = true;
          pw.addEventListener("dragstart", (ev) => {
            selectedSq = sq;
            ev.dataTransfer.setData("text/plain", sq);
            // Highlight legal destinations live without rebuilding DOM during drag!
            $board.querySelectorAll(".sq").forEach((el) => el.classList.remove("selected", "legal-target", "legal-capture"));
            div.classList.add("selected");
            if (showLegalHints) {
              for (const u of gameState.legal_moves) {
                if (u.startsWith(sq)) {
                  const tSq = u.slice(2, 4);
                  const tEl = $board.querySelector(`.sq[data-sq="${tSq}"]`);
                  if (tEl) tEl.classList.add(pieces[tSq] ? "legal-capture" : "legal-target");
                }
              }
            }
          });
        }
        div.appendChild(pw);
      }

      div.addEventListener("dragover", (ev) => ev.preventDefault());
      div.addEventListener("drop", async (ev) => {
        ev.preventDefault();
        if (!canHumanInteract()) return;
        const from = ev.dataTransfer.getData("text/plain") || selectedSq;
        if (from && from !== sq) {
          const ok = await tryHumanMove(from, sq);
          if (!ok) { selectedSq = null; renderBoard(); }
        }
      });

      div.addEventListener("click", async () => {
        if (!canHumanInteract()) return;
        if (selectedSq && targets.has(sq)) {
          await tryHumanMove(selectedSq, sq);
          return;
        }
        selectedSq = pc && isOwnPiece(pc) ? (selectedSq === sq ? null : sq) : null;
        renderBoard();
      });

      $board.appendChild(div);
    }
  }
  renderArrowsSvg(document.getElementById("board-arrows"), boardArrows, boardFlipped);
}

function describePlayer(id, timeSec) {
  if (id === "human") return { name: (profileData && profileData.player_name) || "Você (Humano)", meta: "∞ Sem limite de tempo" };
  const e = engineById[id];
  const eloTag = gameState && gameState.ai_target_elo ? ` · ~${gameState.ai_target_elo} ELO` : " · Força Máxima v5";
  return { name: e ? e.short_name : id, meta: `${Number(timeSec).toFixed(1)}s/lance${eloTag}` };
}

function renderPlayerBars() {
  if (!gameState) return;
  const topColor = boardFlipped ? "white" : "black";
  const botColor = boardFlipped ? "black" : "white";
  const wDesc = describePlayer(gameState.white_player, gameState.white_time);
  const bDesc = describePlayer(gameState.black_player, gameState.black_time);
  const tD = topColor === "white" ? wDesc : bDesc;
  const bD = botColor === "white" ? wDesc : bDesc;

  document.getElementById("top-player-name").textContent = `${topColor === "white" ? "Brancas" : "Pretas"} · ${tD.name}`;
  document.getElementById("top-player-meta").textContent = tD.meta;
  document.getElementById("top-side-dot").className = `side-dot ${topColor}`;
  document.getElementById("top-player-bar").classList.toggle("active-turn", !gameState.is_game_over && gameState.turn === topColor);

  document.getElementById("bottom-player-name").textContent = `${botColor === "white" ? "Brancas" : "Pretas"} · ${bD.name}`;
  document.getElementById("bottom-player-meta").textContent = bD.meta;
  document.getElementById("bottom-side-dot").className = `side-dot ${botColor}`;
  document.getElementById("bottom-player-bar").classList.toggle("active-turn", !gameState.is_game_over && gameState.turn === botColor);

  const capVal = { Q: 9, R: 5, B: 3, N: 3, P: 1, q: 9, r: 5, b: 3, n: 3, p: 1 };
  const wList = gameState.captured.by_white || [];
  const bList = gameState.captured.by_black || [];
  const wMat = wList.reduce((a, c) => a + (capVal[c] || 0), 0);
  const bMat = bList.reduce((a, c) => a + (capVal[c] || 0), 0);
  const wAdv = wMat > bMat ? `<span class="mat-adv">+${wMat - bMat}</span>` : "";
  const bAdv = bMat > wMat ? `<span class="mat-adv">+${bMat - wMat}</span>` : "";
  const wCapHtml = wList.map((c) => UNICODE_CAPTURED[c] || "").join("") + wAdv;
  const bCapHtml = bList.map((c) => UNICODE_CAPTURED[c] || "").join("") + bAdv;
  document.getElementById("top-captured").innerHTML = topColor === "white" ? wCapHtml : bCapHtml;
  document.getElementById("bottom-captured").innerHTML = botColor === "white" ? wCapHtml : bCapHtml;
}

function renderEvalBar() {
  if (!gameState) return;
  const cp = gameState.eval_white_cp ?? 0;
  let pct = Math.abs(cp) >= 9000 ? (cp > 0 ? 98 : 2) : 50 + 45 * Math.tanh(cp / 420);
  document.getElementById("eval-bar-fill").style.height = `${pct.toFixed(1)}%`;
  document.getElementById("eval-bar-label").textContent = gameState.eval_label || "0.00";
}

function updateAiControls() {
  const isAvA = gameState && gameState.mode === "ai_vs_ai" && gameState.started && !gameState.is_game_over;
  const tgl = document.getElementById("btn-ai-toggle");
  const stp = document.getElementById("btn-ai-step");
  tgl.classList.toggle("hidden", !isAvA);
  stp.classList.toggle("hidden", !isAvA);
  tgl.textContent = aiPaused ? "▶ Retomar IA vs IA" : "⏸ Pausar IA vs IA";
  stp.disabled = !aiPaused || aiRequestInFlight;
}

function renderStatusAndControls() {
  if (!gameState) return;
  updateAiControls();
  document.getElementById("btn-undo").disabled = !gameState.started || !gameState.moves_uci.length || aiRequestInFlight;
  document.getElementById("btn-analyze-now").disabled = !gameState.moves_uci.length || aiRequestInFlight;
  document.getElementById("opening-name-badge").textContent = gameState.opening_name || "Posição Inicial";

  const tb = document.getElementById("turn-badge");
  const gb = document.getElementById("gameover-banner");
  if (!gameState.started) {
    tb.textContent = "Aguardando início";
    gb.classList.add("hidden");
    return;
  }

  const wD = describePlayer(gameState.white_player, gameState.white_time).name;
  const bD = describePlayer(gameState.black_player, gameState.black_time).name;
  document.getElementById("match-summary").innerHTML = `<strong>${wD}</strong> (Brancas) vs <strong>${bD}</strong> (Pretas)`;

  if (gameState.is_game_over && gameState.game_over) {
    tb.textContent = gameState.game_over.result;
    document.getElementById("gameover-title").textContent = gameState.game_over.winner_text;
    document.getElementById("gameover-reason").textContent = gameState.game_over.reason;
    gb.classList.remove("hidden");
    maybeAutoAnalyzeFinishedGame();
  } else {
    const turnStr = gameState.turn === "white" ? "Vez das Brancas" : "Vez das Pretas";
    tb.textContent = gameState.in_check ? `${turnStr} (XEQUE!)` : turnStr;
    gb.classList.add("hidden");
  }
}

function renderTelemetry() {
  const badge = document.getElementById("telemetry-engine-badge");
  const body = document.getElementById("telemetry-body");
  if (!gameState || !gameState.last_ai_info) {
    badge.textContent = "—";
    body.innerHTML = `<div class="empty-hint">Os dados de busca (depth, MNPS, PV ou limitantes exatos [L, U] do MIP) aparecerão aqui após o lance da IA.</div>`;
    return;
  }
  const info = gameState.last_ai_info;
  badge.textContent = info.engine_name || info.engine_id;

  const renderBounds = () => {
    const entries = Object.entries(info.move_bounds || {}).sort((a, b) => b[1][0] - a[1][0] || b[1][1] - a[1][1]);
    const rows = entries
      .map(([uci, [l, u]]) => {
        let cls = "", tag = "Seguro";
        if (l === 1) { cls = "bound-win"; tag = "Vitória Provada"; }
        else if (u === -1) { cls = "bound-loss"; tag = "Podado (Derrota)"; }
        else if (l === 0 && u === 0) { cls = "bound-draw"; tag = "Empate Exato"; }
        else if (l === 0) { cls = "bound-draw"; tag = "≥ Empate"; }
        return `<tr class="${cls}"><td>${uci}${uci === info.best_move_uci ? " ★" : ""}</td><td>[${l}, ${u}]</td><td>${tag}</td></tr>`;
      })
      .join("");
    return `<div class="bounds-table-wrap"><table class="bounds-table"><thead><tr><th>Lance</th><th>[L, U]</th><th>Prova MIP</th></tr></thead><tbody>${rows}</tbody></table></div>`;
  };

  if (info.engine_type === "mip" || (info.engine_type === "mip_apex" && info.decided_by === "EXACT_MIP_PROOF")) {
    body.innerHTML = `
      <div class="stats-grid">
        <div class="stat-box"><div class="stat-label">Lance</div><div class="stat-value">${info.best_move_san || info.best_move_uci}</div></div>
        <div class="stat-box"><div class="stat-label">Status MIP</div><div class="stat-value">${info.status}</div></div>
        <div class="stat-box"><div class="stat-label">Horizonte T</div><div class="stat-value">T = ${info.max_depth_completed} plies</div></div>
        <div class="stat-box"><div class="stat-label">Tempo</div><div class="stat-value">${Number(info.elapsed_seconds).toFixed(3)}s</div></div>
      </div>${renderBounds()}`;
  } else {
    const npsM = ((info.nps || 0) / 1e6).toFixed(2);
    const scTxt = info.score_type === "mate"
      ? `Mate em ${Math.abs(info.score_value)}${info.score_value < 0 ? " (sofrido)" : ""}`
      : `${(info.score_value / 100).toFixed(2)} peões`;
    const pv = (info.pv_san && info.pv_san.length ? info.pv_san : info.pv_uci || []).join(" ");
    body.innerHTML = `
      <div class="stats-grid">
        <div class="stat-box"><div class="stat-label">Lance</div><div class="stat-value">${info.best_move_san || info.best_move_uci}</div></div>
        <div class="stat-box"><div class="stat-label">Profundidade</div><div class="stat-value">${info.depth} / sel ${info.seldepth}</div></div>
        <div class="stat-box"><div class="stat-label">Avaliação</div><div class="stat-value">${scTxt}</div></div>
        <div class="stat-box"><div class="stat-label">Velocidade</div><div class="stat-value">${npsM} MNPS · ${Number(info.elapsed_seconds).toFixed(2)}s</div></div>
      </div>
      <div class="stat-label">Linha Principal (PV)</div>
      <div class="pv-line">${pv || "—"}</div>
      ${info.move_bounds ? `<div class="stat-label" style="margin-top:8px">Limitantes MIP Paralelos [L, U] (T=${info.max_depth_completed})</div>${renderBounds()}` : ""}`;
  }
}

function renderMoveHistory() {
  const list = document.getElementById("moves-list");
  if (!gameState) return;
  const moves = gameState.moves_san || [];
  document.getElementById("move-count-badge").textContent = `${moves.length} ${moves.length === 1 ? "lance" : "lances"}`;
  if (!moves.length) {
    list.innerHTML = `<div class="empty-hint" style="grid-column:1/-1">Nenhum lance ainda.</div>`;
    return;
  }
  let html = "";
  for (let i = 0; i < moves.length; i += 2) {
    const num = Math.floor(i / 2) + 1;
    html += `<div class="move-num">${num}.</div>`;
    html += `<div class="move-cell ${i === moves.length - 1 ? "latest" : ""}">${moves[i]}</div>`;
    html += `<div class="move-cell ${i + 1 === moves.length - 1 ? "latest" : ""}">${moves[i + 1] || ""}</div>`;
  }
  list.innerHTML = html;
  list.scrollTop = list.scrollHeight;
}

// ============================================================
// VIEW 2: PROFILE & PENTAGON RADAR
// ============================================================
async function loadProfile() {
  const res = await fetch("/api/trainer/profile");
  if (!res.ok) return;
  profileData = await res.json();
  updateTopbarFromProfile();
  renderProfileView();
}

function updateTopbarFromProfile() {
  if (!profileData) return;
  const chip = document.getElementById("topbar-elo-chip");
  const hasElo = profileData.elo_calibrated && profileData.estimated_elo != null;
  chip.textContent = hasElo ? `ELO ${profileData.estimated_elo}` : "ELO ?";
  chip.title = hasElo ? `ELO estimado: ${profileData.estimated_elo}` : "Jogue e analise 1 partida para calibrar seu ELO";
  const b = document.getElementById("nav-puzzle-badge");
  if (profileData.pending_puzzles > 0) {
    b.textContent = profileData.pending_puzzles;
    b.classList.remove("hidden");
  } else {
    b.classList.add("hidden");
  }
}

function renderProfileView() {
  if (!profileData) return;
  const hasElo = profileData.elo_calibrated && profileData.estimated_elo != null;
  document.getElementById("prof-elo").textContent = hasElo ? profileData.estimated_elo : "—";
  document.getElementById("prof-target-sub").textContent = hasElo
    ? (profileData.games_played < 3 ? `Provisório · Meta: ${profileData.target_elo}` : `Meta: ${profileData.target_elo}`)
    : "Jogue 1 partida para estimar";
  document.getElementById("prof-games").textContent = profileData.games_played;
  document.getElementById("prof-wdl").textContent = `${profileData.games_won}V · ${profileData.games_drawn}E · ${profileData.games_lost}D`;
  document.getElementById("prof-puzzles").textContent = profileData.puzzles_solved;
  document.getElementById("prof-puzzles-pending").textContent = `${profileData.pending_puzzles} pendentes`;
  document.getElementById("prof-drills").textContent = `${profileData.drills_completed} / ${Math.max(52, drillsList.length || 52)}`;
  document.getElementById("profile-precision-badge").textContent = hasElo ? `Precisão: ${profileData.precision_score}%` : "Aguardando 1ª partida";

  // Also refresh Home Menu greeting, plan & live mini-Pentagon!
  const hg = document.getElementById("home-greeting");
  if (hg) {
    hg.textContent = hasElo
      ? `Olá, ${profileData.player_name || "Jogador"} · ELO ${profileData.estimated_elo}`
      : `Olá, ${profileData.player_name || "Jogador"} · ELO a calibrar`;
  }
  const hp = document.getElementById("home-plan-summary");
  if (hp && profileData.plan) {
    hp.textContent = hasElo
      ? `Foco recomendado: ${profileData.plan.focus_title} (${profileData.plan.weakest_axis.label}: ${profileData.plan.weakest_axis.value}/100). Tudo que você joga e treina salva automaticamente no seu perfil.`
      : `Jogue sua 1ª partida contra a IA para estimarmos seu ELO real e mapear seu Pentágono automaticamente!`;
  }
  const htd = document.getElementById("home-train-desc");
  if (htd) {
    htd.textContent = `52 treinos temáticos, ${profileData.pending_puzzles} erro(s) na fila de revisão, 10 Aberturas, Puzzle Rush e gerador infinito com IA.`;
  }
  renderPentagonRadarTo(document.getElementById("home-radar-svg"), profileData.radar || []);

  document.getElementById("input-player-name").value = profileData.player_name || "Jogador";
  document.getElementById("input-current-elo").value = hasElo ? profileData.estimated_elo : "";
  document.getElementById("input-target-elo").value = profileData.target_elo;

  // Render Pentagon Radar SVG
  renderPentagonRadar(profileData.radar || []);

  // Render skill bars
  const bars = document.getElementById("radar-bars");
  bars.innerHTML = (profileData.radar || [])
    .map(
      (ax) => `
      <div class="radar-bar-row">
        <div class="radar-bar-top">
          <span>${ax.label} <span class="muted small-note">— ${ax.desc}</span></span>
          <span>${ax.value}/100</span>
        </div>
        <div class="radar-track"><div class="radar-fill" style="width:${Math.max(4, ax.value)}%"></div></div>
      </div>`
    )
    .join("");

  // Personalized plan
  const plan = profileData.plan;
  if (plan) {
    document.getElementById("plan-weak-badge").textContent = `Foco: ${plan.weakest_axis.label} (${plan.weakest_axis.value}/100)`;
    document.getElementById("plan-title").textContent = plan.focus_title;
    document.getElementById("plan-reason").textContent = plan.reason;
    const scn = document.getElementById("setup-coach-note");
    if (scn) scn.textContent = `${plan.focus_title} · ~${plan.target_elo} ELO`;
  }

  // ELO Evolution Sparkline
  renderEloSparkline(profileData.elo_history || [], profileData.estimated_elo);

  // Missions & Opening Stats
  document.getElementById("prof-rush-best").textContent = `Recorde Rush: ${profileData.rush_high_score || 0}`;
  const mBox = document.getElementById("prof-missions-list");
  if (mBox) {
    mBox.innerHTML = (profileData.missions || [])
      .map((m) => `<div class="mission-row ${m.done ? "done" : ""}"><span>${m.done ? "✅" : "⬜"}</span><span>${m.label}</span></div>`)
      .join("");
  }
  const oBox = document.getElementById("prof-openings-list");
  if (oBox) {
    const ops = profileData.opening_stats || [];
    if (!ops.length) {
      oBox.innerHTML = `<div class="muted small-note">Jogue e analise partidas para ver suas estatísticas por abertura.</div>`;
    } else {
      oBox.innerHTML = ops
        .map(
          (o) => `<div class="opening-stat-row">
            <div><strong>${o.opening_name}</strong><div class="muted small-note">${o.games} jogo(s) · ${o.wins}V ${o.draws}E ${o.losses}D</div></div>
            <span class="engine-badge">${o.avg_accuracy}%</span>
          </div>`
        )
        .join("");
    }
  }
}

function renderPentagonRadar(axes) {
  renderPentagonRadarTo(document.getElementById("radar-svg"), axes);
}

function renderPentagonRadarTo(svg, axes) {
  if (!svg || axes.length !== 5) return;
  const cx = 190, cy = 172, R = 112;
  const angleAt = (i) => -Math.PI / 2 + (i * 2 * Math.PI) / 5;
  const pt = (i, r) => [cx + r * Math.cos(angleAt(i)), cy + r * Math.sin(angleAt(i))];

  let out = "";
  // Concentric pentagon grid rings (20%, 40%, 60%, 80%, 100%)
  for (const frac of [0.2, 0.4, 0.6, 0.8, 1.0]) {
    const pts = axes.map((_, i) => pt(i, R * frac).map((n) => n.toFixed(1)).join(",")).join(" ");
    out += `<polygon points="${pts}" fill="none" stroke="rgba(148,163,184,0.22)" stroke-width="1" />`;
  }
  // Spokes + axis labels
  axes.forEach((ax, i) => {
    const [ex, ey] = pt(i, R);
    out += `<line x1="${cx}" y1="${cy}" x2="${ex.toFixed(1)}" y2="${ey.toFixed(1)}" stroke="rgba(148,163,184,0.22)" stroke-width="1" />`;
    const [lx, ly] = pt(i, R + 28);
    const anchor = Math.abs(lx - cx) < 12 ? "middle" : lx > cx ? "start" : "end";
    out += `<text x="${lx.toFixed(1)}" y="${ly.toFixed(1)}" fill="#e2e8f0" font-size="13" font-weight="700" text-anchor="${anchor}">${ax.label}</text>`;
    out += `<text x="${lx.toFixed(1)}" y="${(ly + 15).toFixed(1)}" fill="#38bdf8" font-size="11" font-weight="700" text-anchor="${anchor}">${ax.value}</text>`;
  });

  // Player skill polygon
  const polyPts = axes
    .map((ax, i) => pt(i, R * Math.max(0.08, Math.min(1.0, ax.value / 100))).map((n) => n.toFixed(1)).join(","))
    .join(" ");
  out += `<polygon points="${polyPts}" fill="rgba(99,102,241,0.34)" stroke="#38bdf8" stroke-width="2.5" stroke-linejoin="round" />`;

  // Vertex dots
  axes.forEach((ax, i) => {
    const [vx, vy] = pt(i, R * Math.max(0.08, Math.min(1.0, ax.value / 100)));
    out += `<circle cx="${vx.toFixed(1)}" cy="${vy.toFixed(1)}" r="5" fill="#fbbf24" stroke="#0b0f17" stroke-width="1.5" />`;
  });

  svg.innerHTML = out;
}

function renderEloSparkline(hist, currentElo) {
  const svg = document.getElementById("elo-chart-svg");
  if (!svg) return;
  if ((!hist || !hist.length) && currentElo == null) {
    svg.innerHTML = `<text x="280" y="78" fill="#94a3b8" font-size="13" text-anchor="middle">Jogue e analise sua 1ª partida para estimar seu ELO real aqui.</text>`;
    return;
  }
  const pts = hist.length >= 2 ? hist : [{ elo: currentElo || 1200 }, { elo: currentElo || 1200 }];
  const elos = pts.map((p) => p.elo);
  const minE = Math.min(...elos) - 40;
  const maxE = Math.max(...elos) + 40;
  const span = Math.max(80, maxE - minE);
  const W = 520, H = 110, padX = 20, padY = 20;

  const coords = pts.map((p, idx) => {
    const x = padX + (idx / Math.max(1, pts.length - 1)) * W;
    const y = padY + H - ((p.elo - minE) / span) * H;
    return [x, y, p.elo];
  });

  const lineD = coords.map((c, i) => `${i === 0 ? "M" : "L"}${c[0].toFixed(1)},${c[1].toFixed(1)}`).join(" ");
  const areaD = `${lineD} L${coords[coords.length - 1][0].toFixed(1)},${padY + H} L${coords[0][0].toFixed(1)},${padY + H} Z`;

  let out = `
    <path d="${areaD}" fill="rgba(56,189,248,0.12)" />
    <path d="${lineD}" fill="none" stroke="#38bdf8" stroke-width="2.5" stroke-linecap="round" />`;
  coords.forEach(([x, y, elo]) => {
    out += `<circle cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" r="3.5" fill="#fbbf24"><title>ELO ${elo}</title></circle>`;
  });
  out += `<text x="14" y="16" fill="#94a3b8" font-size="11">${Math.round(maxE)}</text>`;
  out += `<text x="14" y="${padY + H + 12}" fill="#94a3b8" font-size="11">${Math.round(minE)}</text>`;
  svg.innerHTML = out;
}

async function saveProfileSettings(silent = false) {
  const rawElo = document.getElementById("input-current-elo").value.trim();
  const parsedElo = rawElo !== "" ? parseInt(rawElo, 10) : null;
  const payload = {
    player_name: document.getElementById("input-player-name").value,
    target_elo: parseInt(document.getElementById("input-target-elo").value, 10),
  };
  if (parsedElo !== null && !Number.isNaN(parsedElo)) payload.estimated_elo = parsedElo;
  const res = await fetch("/api/trainer/profile", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
  });
  if (res.ok) {
    profileData = await res.json();
    updateTopbarFromProfile();
    renderProfileView();
    const tag = document.getElementById("profile-autosave-tag");
    if (tag) tag.textContent = "✓ Salvo automaticamente agora";
    if (!silent) showToast("Perfil salvo com sucesso!", "ok");
  }
}

async function resetPlayerProfile() {
  const res = await fetch("/api/trainer/reset", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ keep_name: true }),
  });
  document.getElementById("reset-modal").classList.add("hidden");
  if (res.ok) {
    profileData = await res.json();
    activePuzzle = null;
    analysisReport = null;
    updateTopbarFromProfile();
    renderProfileView();
    loadPuzzles();
    loadDrills();
    loadRepertoire();
    loadHistory();
    showToast("Perfil resetado com sucesso (ELO será estimado após sua próxima partida).", "ok");
  }
}

async function maybeAutoAnalyzeFinishedGame() {
  if (!gameState || !gameState.is_game_over || !gameState.moves_uci || gameState.moves_uci.length < 2) return;
  if (gameState.mode === "ai_vs_ai") return;
  if (autoAnalyzedGameId === gameState.game_id) return;
  const gid = gameState.game_id;
  autoAnalyzedGameId = gid;
  showToast("📊 Partida finalizada! Atualizando seu Perfil e Pentágono automaticamente...");
  try {
    const res = await fetch("/api/trainer/analyze", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ save: true }),
    });
    if (res.ok) {
      const data = await res.json();
      lastAutoAnalysisReport = { gameId: gid, report: data };
      if (data.profile) {
        profileData = data.profile;
        updateTopbarFromProfile();
        renderProfileView();
      }
      showToast(`✓ Perfil atualizado! Precisão: ${data.summary.accuracy_pct}% · ${data.summary.puzzles_created} erro(s) salvos p/ treino.`, "ok");
    } else {
      autoAnalyzedGameId = -1;
    }
  } catch (_) {
    autoAnalyzedGameId = -1;
  }
}

async function generateInfiniteExercise() {
  showToast("🎲 Gerando exercício inédito com Valkyrie-X v5...");
  const res = await fetch("/api/trainer/generate_puzzle", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ theme: "any" }),
  });
  if (!res.ok) {
    showToast("Erro ao gerar exercício.", "err");
    return;
  }
  const d = await res.json();
  if (d.puzzle) {
    openPuzzle(d.puzzle);
    setPuzzleFeedback(`🎲 <strong>Exercício Infinito da IA (${CAT_LABEL[d.puzzle.theme] || d.puzzle.theme}):</strong> Encontre o melhor lance das <strong>${d.puzzle.side_to_move === "white" ? "Brancas" : "Pretas"}</strong>!`, "");
  }
}

function startRecommendedSparring() {
  if (!profileData || !profileData.plan) return;
  const plan = profileData.plan;
  startNewGame({
    mode: plan.recommended_mode,
    white_engine: plan.recommended_engine,
    black_engine: plan.recommended_engine,
    white_time: 1.5,
    black_time: 1.5,
    ai_target_elo: plan.target_elo,
    fen: "",
  });
}

// ============================================================
// VIEW 3: TRAINING HUB (AUTO-PUZZLES + 18 THEMATIC DRILLS)
// ============================================================
function selectTrainSubtab(sub) {
  document.querySelectorAll(".subtab-btn").forEach((b) => b.classList.toggle("active", b.dataset.subtab === sub));
  document.querySelectorAll(".subtab-panel").forEach((p) => p.classList.toggle("active", p.id === `subtab-${sub}`));
}

async function loadPuzzles() {
  const showAll = document.getElementById("chk-show-mastered").checked ? "1" : "0";
  const res = await fetch(`/api/trainer/puzzles?all=${showAll}`);
  if (!res.ok) return;
  const data = await res.json();
  puzzlesList = data.puzzles || [];
  document.getElementById("subtab-puzzle-count").textContent = puzzlesList.filter((p) => !p.mastered).length;
  renderPuzzleQueue();
  // Preserve an active ad-hoc / infinite AI exercise (id === 0) without hiding it!
  if (activePuzzle && activePuzzle.id === 0) return;
  if (!activePuzzle && puzzlesList.length) openPuzzle(puzzlesList[0]);
  else if (!puzzlesList.length) {
    activePuzzle = null;
    document.getElementById("puzzle-empty").classList.remove("hidden");
    document.getElementById("puzzle-active-area").classList.add("hidden");
  }
}

function renderPuzzleQueue() {
  const list = document.getElementById("puzzle-queue-list");
  if (!puzzlesList.length) {
    list.innerHTML = `<div class="muted small-note">Sem exercícios nesta fila.</div>`;
    return;
  }
  list.innerHTML = puzzlesList
    .map(
      (p) => `
      <div class="puzzle-item ${activePuzzle && activePuzzle.id === p.id ? "active" : ""} ${p.mastered ? "mastered" : ""}" data-pid="${p.id}">
        <div>
          <strong>${CAT_LABEL[p.theme] || p.theme}</strong> · <span class="muted">jogou ${p.played_move_san} (-${(p.cp_loss / 100).toFixed(1)})</span>
        </div>
        <span>${p.mastered ? "✅ Dominado" : "🎯 Treinar"}</span>
      </div>`
    )
    .join("");
  list.querySelectorAll(".puzzle-item").forEach((el) => {
    el.addEventListener("click", () => {
      const p = puzzlesList.find((x) => x.id === parseInt(el.dataset.pid, 10));
      if (p) openPuzzle(p);
    });
  });
}

function openPuzzle(p) {
  activePuzzle = p;
  puzzleSelectedSq = null;
  document.getElementById("puzzle-empty").classList.add("hidden");
  document.getElementById("puzzle-active-area").classList.remove("hidden");
  const sidePt = p.side_to_move === "white" ? "Brancas" : "Pretas";
  const isInfinite = p.id === 0 && (!p.played_move_san || p.played_move_san === "—");
  document.getElementById("puzzle-header-title").textContent = isInfinite
    ? `Exercício da IA · Sua vez (${sidePt})`
    : `Sua vez (${sidePt}) — Você jogou ${p.played_move_san}`;
  document.getElementById("puzzle-theme-badge").textContent = CAT_LABEL[p.theme] || p.theme;
  setPuzzleFeedback(
    isInfinite
      ? `Encontre o lance vencedor/mais preciso das <strong>${sidePt}</strong> nesta posição!`
      : `Encontre o lance correto que evitava perder <strong>${(p.cp_loss / 100).toFixed(1)} peões</strong>!`,
    ""
  );
  renderArrowsSvg(document.getElementById("puzzle-arrows"), [], p.side_to_move === "black");
  renderPuzzleBoard();
  renderPuzzleQueue();
}

function setPuzzleFeedback(html, cls) {
  const f = document.getElementById("puzzle-feedback");
  f.className = `puzzle-feedback ${cls || ""}`;
  f.innerHTML = html;
}

function renderPuzzleBoard() {
  if (!activePuzzle) return;
  const $b = document.getElementById("puzzle-board");
  const flipped = activePuzzle.side_to_move === "black";
  const pieces = parseFenBoard(activePuzzle.fen);
  const rankOrder = flipped ? [0, 1, 2, 3, 4, 5, 6, 7] : [7, 6, 5, 4, 3, 2, 1, 0];
  const fileOrder = flipped ? [7, 6, 5, 4, 3, 2, 1, 0] : [0, 1, 2, 3, 4, 5, 6, 7];

  $b.innerHTML = "";
  for (let ri = 0; ri < 8; ri++) {
    const r = rankOrder[ri];
    for (let fi = 0; fi < 8; fi++) {
      const f = fileOrder[fi];
      const sq = FILES[f] + RANKS[r];
      const div = document.createElement("div");
      div.className = `sq ${(f + r) % 2 === 1 ? "light" : "dark"}`;
      if (puzzleSelectedSq === sq) div.classList.add("selected");
      if (fi === 0) {
        const rs = document.createElement("span");
        rs.className = "coord-rank";
        rs.textContent = RANKS[r];
        div.appendChild(rs);
      }
      if (ri === 7) {
        const fs = document.createElement("span");
        fs.className = "coord-file";
        fs.textContent = FILES[f];
        div.appendChild(fs);
      }
      const pc = pieces[sq];
      if (pc) {
        const pw = document.createElement("div");
        pw.className = "piece-wrap";
        pw.innerHTML = PIECE_SVGS[pc];
        div.appendChild(pw);
      }
      div.addEventListener("click", () => handlePuzzleClick(sq, pc));
      $b.appendChild(div);
    }
  }
}

async function handlePuzzleClick(sq, pc) {
  if (!activePuzzle) return;
  const isOwn = pc && ((activePuzzle.side_to_move === "white" && pc === pc.toUpperCase()) || (activePuzzle.side_to_move === "black" && pc !== pc.toUpperCase()));
  if (!puzzleSelectedSq) {
    if (isOwn) {
      puzzleSelectedSq = sq;
      renderPuzzleBoard();
    }
    return;
  }
  if (puzzleSelectedSq === sq) {
    puzzleSelectedSq = null;
    renderPuzzleBoard();
    return;
  }
  if (isOwn) {
    puzzleSelectedSq = sq;
    renderPuzzleBoard();
    return;
  }

  const attempt = puzzleSelectedSq + sq;
  const best = activePuzzle.best_move_uci;
  const solved = attempt === best || attempt === best.slice(0, 4);
  puzzleSelectedSq = null;
  renderPuzzleBoard();

  if (activePuzzle.id > 0) {
    const res = await fetch("/api/trainer/puzzle_attempt", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ puzzle_id: activePuzzle.id, solved }),
    });
    if (res.ok) {
      const d = await res.json();
      profileData = d.profile;
      updateTopbarFromProfile();
    }
  }

  if (solved) {
    playSound("check");
    renderArrowsSvg(
      document.getElementById("puzzle-arrows"),
      [{ from: best.slice(0, 2), to: best.slice(2, 4), color: "green" }],
      activePuzzle.side_to_move === "black"
    );
    setPuzzleFeedback(`🎉 <strong>Correto! ${activePuzzle.best_move_san}!</strong> ${activePuzzle.explanation}`, "ok");
    loadPuzzles();
  } else {
    playSound("capture");
    renderArrowsSvg(
      document.getElementById("puzzle-arrows"),
      [{ from: attempt.slice(0, 2), to: attempt.slice(2, 4), color: "red" }],
      activePuzzle.side_to_move === "black"
    );
    setPuzzleFeedback(`❌ <strong>${attempt}</strong> não é o melhor lance. Tente novamente ou clique em "Mostrar Dica"!`, "err");
  }
}

function selectNextPuzzle() {
  if ((activePuzzle && activePuzzle.id === 0) || !puzzlesList.length) {
    generateInfiniteExercise();
    return;
  }
  const idx = activePuzzle ? puzzlesList.findIndex((p) => p.id === activePuzzle.id) : -1;
  openPuzzle(puzzlesList[(idx + 1) % puzzlesList.length]);
}

async function loadDrills() {
  const res = await fetch("/api/trainer/drills");
  if (!res.ok) return;
  const data = await res.json();
  drillsList = data.drills || [];
  renderDrillsGrid("all");
}

function filterDrills(cat) {
  document.querySelectorAll(".filter-chip").forEach((c) => c.classList.toggle("active", c.dataset.cat === cat));
  renderDrillsGrid(cat);
}

function renderDrillsGrid(cat) {
  const grid = document.getElementById("drills-grid");
  const filtered = cat === "all" ? drillsList : drillsList.filter((d) => d.category === cat);
  grid.innerHTML = filtered
    .map(
      (d) => `
      <div class="drill-card ${d.completed ? "completed" : ""}">
        <div>
          <div class="drill-card-top">
            <span class="cat-pill">${CAT_LABEL[d.category] || d.category}</span>
            <span class="muted small-note">~${d.difficulty_elo} ELO</span>
          </div>
          <h4>${d.title}</h4>
          <p>${d.objective}</p>
        </div>
        <div class="drill-card-top">
          <span class="done-pill">${d.completed ? "✅ Concluído" : d.attempts > 0 ? `${d.attempts} tentativas` : "Novo"}</span>
          <button class="btn btn-primary btn-sm" data-drill-id="${d.id}">▶ Treinar no Tabuleiro</button>
        </div>
      </div>`
    )
    .join("");

  grid.querySelectorAll("button[data-drill-id]").forEach((btn) => {
    btn.addEventListener("click", () => {
      const d = drillsList.find((x) => x.id === btn.dataset.drillId);
      if (!d) return;
      const sideToMove = d.fen.split(" ")[1] === "b" ? "human_black" : "human_white";
      startNewGame(
        {
          mode: sideToMove,
          white_engine: d.opponent_engine || "titan",
          black_engine: d.opponent_engine || "valkyrie",
          white_time: 1.0,
          black_time: 1.0,
          ai_target_elo: Math.min(2800, Math.max(1000, d.difficulty_elo)),
          fen: d.fen,
          drill_id: d.id,
        },
        d
      );
    });
  });
}

// ============================================================
// VIEW 4: POST-GAME ANALYSIS STUDIO
// ============================================================
async function importPgnForAnalysis() {
  const pgn = (document.getElementById("pgn-import-input").value || "").trim();
  if (!pgn) {
    showToast("Cole um PGN válido antes de importar.", "err");
    return;
  }
  const userColor = document.getElementById("pgn-user-color").value || "white";
  const modal = document.getElementById("loading-modal");
  modal.classList.remove("hidden");
  try {
    const res = await fetch("/api/trainer/import_pgn", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ pgn, user_color: userColor }),
    });
    const data = await res.json();
    if (!res.ok) {
      showToast(data.error || "Erro ao importar PGN.", "err");
      return;
    }
    if (data.profile) {
      profileData = data.profile;
      updateTopbarFromProfile();
    }
    openAnalysisReport(data);
    showToast(`PGN analisado! Precisão: ${data.summary.accuracy_pct}% · ${data.summary.puzzles_created} erros salvos.`, "ok");
  } finally {
    modal.classList.add("hidden");
  }
}

async function runGameAnalysis(saveToDb = true) {
  if (!gameState || !gameState.moves_uci || !gameState.moves_uci.length) {
    showToast("Faça pelo menos 1 lance antes de analisar.", "err");
    return;
  }
  // Avoid duplicate DB save & instant open if this exact finished game was already auto-analyzed!
  if (lastAutoAnalysisReport && lastAutoAnalysisReport.gameId === gameState.game_id) {
    openAnalysisReport(lastAutoAnalysisReport.report);
    switchView("analysis");
    return;
  }
  const shouldSave = saveToDb && autoAnalyzedGameId !== gameState.game_id;
  const modal = document.getElementById("loading-modal");
  modal.classList.remove("hidden");
  try {
    const res = await fetch("/api/trainer/analyze", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ save: shouldSave }),
    });
    const data = await res.json();
    if (!res.ok) {
      showToast(data.error || "Erro ao analisar partida.", "err");
      return;
    }
    if (shouldSave && gameState.is_game_over) {
      autoAnalyzedGameId = gameState.game_id;
      lastAutoAnalysisReport = { gameId: gameState.game_id, report: data };
    }
    if (data.profile) {
      profileData = data.profile;
      updateTopbarFromProfile();
    }
    openAnalysisReport(data);
    switchView("analysis");
    showToast(`Análise concluída! Precisão: ${data.summary.accuracy_pct}% · Perfil atualizado.`, "ok");
  } finally {
    modal.classList.add("hidden");
  }
}

function openAnalysisReport(report) {
  analysisReport = report;
  // Always ensure the Post-Game Analysis subtab is visible (not hidden behind FEN Lab!)
  document.querySelectorAll(".an-subtab-btn").forEach((x) => x.classList.toggle("active", x.dataset.ansub === "postgame"));
  document.querySelectorAll(".an-subpanel").forEach((p) => p.classList.toggle("active", p.id === "ansub-postgame"));
  document.getElementById("analysis-empty").classList.add("hidden");
  document.getElementById("analysis-studio").classList.remove("hidden");

  const s = report.summary;
  document.getElementById("an-opening-title").textContent = report.opening_name || "Análise da Partida";
  document.getElementById("an-accuracy-badge").textContent = `Precisão: ${s.accuracy_pct}%`;
  document.getElementById("an-acpl-label").textContent = `ACPL: ${s.acpl} · ${s.puzzles_created || 0} erros salvos p/ treino`;

  const c = s.counts || {};
  document.getElementById("an-quality-pills").innerHTML = `
    <span class="q-pill q-brilliant">!! Brilhante: ${c.brilliant || 0}</span>
    <span class="q-pill q-excellent">! Excelente: ${c.excellent || 0}</span>
    <span class="q-pill q-good">✓ Bom: ${c.good || 0}</span>
    <span class="q-pill q-inaccuracy">?! Imprecisão: ${c.inaccuracy || 0}</span>
    <span class="q-pill q-mistake">? Erro: ${c.mistake || 0}</span>
    <span class="q-pill q-blunder">?? Blunder: ${c.blunder || 0}</span>`;

  document.getElementById("an-weaknesses-box").innerHTML = (s.weaknesses || [])
    .map((w) => `<div class="weak-item"><strong>${w.label}:</strong> ${w.tip}</div>`)
    .join("");

  renderAnalysisMoveChips();
  renderAnalysisEvalGraph();
  setAnalysisPly(report.moves.length);
}

function renderAnalysisMoveChips() {
  const box = document.getElementById("an-moves-list");
  box.innerHTML = (analysisReport.moves || [])
    .map(
      (m, idx) =>
        `<button class="an-move-chip q-${m.quality}" data-ply="${idx + 1}">${m.side === "white" ? m.move_number + "." : ""}${m.san}${m.symbol}</button>`
    )
    .join("");
  box.querySelectorAll(".an-move-chip").forEach((btn) => {
    btn.addEventListener("click", () => setAnalysisPly(parseInt(btn.dataset.ply, 10)));
  });
}

function setAnalysisPly(ply) {
  if (!analysisReport) return;
  const moves = analysisReport.moves || [];
  analysisPlyIdx = Math.max(0, Math.min(moves.length, ply));
  document.getElementById("an-ply-indicator").textContent = `Lance ${analysisPlyIdx} / ${moves.length}`;

  document.querySelectorAll(".an-move-chip").forEach((b) => {
    b.classList.toggle("active", parseInt(b.dataset.ply, 10) === analysisPlyIdx);
  });

  // Determine board FEN & arrows
  let fen = analysisReport.initial_fen || "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
  const arrows = [];
  const actRow = document.getElementById("an-move-action-row");
  if (analysisPlyIdx > 0) {
    const mv = moves[analysisPlyIdx - 1];
    const isErr = mv.quality === "blunder" || mv.quality === "mistake" || mv.quality === "inaccuracy";
    if (isErr) {
      fen = mv.fen_before;
      arrows.push({ from: mv.best_uci.slice(0, 2), to: mv.best_uci.slice(2, 4), color: "green" });
      arrows.push({ from: mv.uci.slice(0, 2), to: mv.uci.slice(2, 4), color: "red" });
    } else {
      fen = mv.fen_after || (analysisPlyIdx < moves.length ? moves[analysisPlyIdx].fen_before : mv.fen_before);
      arrows.push({ from: mv.uci.slice(0, 2), to: mv.uci.slice(2, 4), color: "blue" });
    }
    actRow.classList.toggle("hidden", !isErr || mv.best_uci === mv.uci);
    document.getElementById("an-move-quality-badge").textContent = QUALITY_LABEL[mv.quality] || mv.quality;
    document.getElementById("an-move-explanation").innerHTML =
      `<strong>${mv.move_number}${mv.side === "white" ? "." : "..."} ${mv.san}${mv.symbol}</strong> (precisão ${mv.accuracy}%) — ${mv.explanation}`;
  } else {
    actRow.classList.add("hidden");
    document.getElementById("an-move-quality-badge").textContent = "Início";
    document.getElementById("an-move-explanation").textContent = "Use as setas ← / → ou clique nos lances abaixo para revisar cada decisão.";
  }

  const anFlipped = analysisReport.user_color === "black";
  renderStaticBoard(document.getElementById("analysis-board"), fen, anFlipped);
  renderArrowsSvg(document.getElementById("analysis-arrows"), arrows, anFlipped);
}

function renderStaticBoard(container, fen, flipped) {
  const pieces = parseFenBoard(fen);
  const rankOrder = flipped ? [0, 1, 2, 3, 4, 5, 6, 7] : [7, 6, 5, 4, 3, 2, 1, 0];
  const fileOrder = flipped ? [7, 6, 5, 4, 3, 2, 1, 0] : [0, 1, 2, 3, 4, 5, 6, 7];
  container.innerHTML = "";
  for (let ri = 0; ri < 8; ri++) {
    const r = rankOrder[ri];
    for (let fi = 0; fi < 8; fi++) {
      const f = fileOrder[fi];
      const sq = FILES[f] + RANKS[r];
      const div = document.createElement("div");
      div.className = `sq ${(f + r) % 2 === 1 ? "light" : "dark"}`;
      if (fi === 0) {
        const rs = document.createElement("span");
        rs.className = "coord-rank";
        rs.textContent = RANKS[r];
        div.appendChild(rs);
      }
      if (ri === 7) {
        const fs = document.createElement("span");
        fs.className = "coord-file";
        fs.textContent = FILES[f];
        div.appendChild(fs);
      }
      const pc = pieces[sq];
      if (pc) {
        const pw = document.createElement("div");
        pw.className = "piece-wrap";
        pw.innerHTML = PIECE_SVGS[pc];
        div.appendChild(pw);
      }
      container.appendChild(div);
    }
  }
}

function renderAnalysisEvalGraph() {
  const svg = document.getElementById("an-eval-graph");
  const moves = analysisReport.moves || [];
  if (!moves.length) { svg.innerHTML = ""; return; }
  const W = 580, H = 110, padX = 10, padY = 10;
  const pts = moves.map((m, i) => {
    const x = padX + (i / Math.max(1, moves.length - 1)) * W;
    const clamped = Math.max(-700, Math.min(700, m.eval_white_cp || 0));
    const y = padY + H / 2 - (clamped / 700) * (H / 2);
    return { x, y, m, ply: i + 1 };
  });
  const line = pts.map((p, i) => `${i === 0 ? "M" : "L"}${p.x.toFixed(1)},${p.y.toFixed(1)}`).join(" ");
  let html = `<line x1="${padX}" y1="${padY + H / 2}" x2="${padX + W}" y2="${padY + H / 2}" stroke="rgba(148,163,184,0.3)" stroke-dasharray="4 4" />`;
  html += `<path d="${line}" fill="none" stroke="#38bdf8" stroke-width="2.2" />`;
  pts.forEach((p) => {
    const col = p.m.quality === "blunder" ? "#ef4444" : p.m.quality === "mistake" ? "#f97316" : p.m.quality === "brilliant" ? "#06b6d4" : "#94a3b8";
    const rad = p.m.quality === "blunder" || p.m.quality === "mistake" || p.m.quality === "brilliant" ? 4.5 : 2.3;
    html += `<circle cx="${p.x.toFixed(1)}" cy="${p.y.toFixed(1)}" r="${rad}" fill="${col}" data-ply="${p.ply}" style="cursor:pointer"><title>${p.m.move_number}.${p.m.san} (${(p.m.eval_white_cp/100).toFixed(2)})</title></circle>`;
  });
  svg.innerHTML = html;
  svg.querySelectorAll("circle[data-ply]").forEach((c) => {
    c.addEventListener("click", () => setAnalysisPly(parseInt(c.dataset.ply, 10)));
  });
}

// ============================================================
// VIEW 5: GAME HISTORY
// ============================================================
async function loadHistory() {
  const res = await fetch("/api/trainer/games");
  if (!res.ok) return;
  const data = await res.json();
  const games = data.games || [];
  const wrap = document.getElementById("history-table-wrap");
  if (!games.length) {
    wrap.innerHTML = `<div class="empty-state"><p class="muted">Nenhuma partida analisada ainda. Jogue na aba <strong>Jogar</strong> e clique em <strong>Analisar Partida</strong>!</p></div>`;
    return;
  }
  wrap.innerHTML = `
    <table class="history-table">
      <thead><tr><th>Data</th><th>Abertura</th><th>Oponente</th><th>Resultado</th><th>Precisão</th><th>Erros/Blunders</th><th></th></tr></thead>
      <tbody>
        ${games
          .map((g) => {
            const dt = new Date(g.created_at * 1000).toLocaleString("pt-BR", { dateStyle: "short", timeStyle: "short" });
            return `<tr>
              <td>${dt}</td>
              <td><strong>${g.opening_name}</strong></td>
              <td>${g.opponent_name} (~${g.opponent_elo})</td>
              <td>${g.result}</td>
              <td><strong>${g.accuracy_pct != null ? g.accuracy_pct.toFixed(1) + "%" : "—"}</strong></td>
              <td>${g.mistakes} ? · ${g.blunders} ??</td>
              <td><button class="btn btn-accent btn-sm" data-open-gid="${g.id}">🔍 Abrir Análise</button></td>
            </tr>`;
          })
          .join("")}
      </tbody>
    </table>`;
  wrap.querySelectorAll("button[data-open-gid]").forEach((btn) => {
    btn.addEventListener("click", async () => {
      const r = await fetch(`/api/trainer/game?id=${btn.dataset.openGid}`);
      if (!r.ok) return;
      const g = await r.json();
      openAnalysisReport({
        opening_name: g.opening_name,
        initial_fen: g.initial_fen,
        user_color: g.user_color || "white",
        moves: g.analysis,
        summary: {
          accuracy_pct: g.accuracy_pct,
          acpl: g.acpl,
          counts: {
            brilliant: g.brilliants,
            excellent: g.excellents,
            good: g.goods,
            inaccuracy: g.inaccuracies,
            mistake: g.mistakes,
            blunder: g.blunders,
          },
          weaknesses: g.weaknesses,
          puzzles_created: 0,
        },
      });
      switchView("analysis");
    });
  });
}

function applyBoardTheme(theme) {
  document.body.classList.remove("theme-wood", "theme-emerald", "theme-slate");
  document.body.classList.add(`theme-${theme}`);
  localStorage.setItem("apex_board_theme", theme);
  document.querySelectorAll(".theme-dot").forEach((d) => d.classList.toggle("active", d.dataset.theme === theme));
}

function selectSideTab(tab) {
  document.querySelectorAll(".side-tab").forEach((b) => b.classList.toggle("active", b.dataset.sidetab === tab));
  document.querySelectorAll(".side-tab-panel").forEach((p) => p.classList.toggle("active", p.id === `sidetab-${tab}`));
}

async function copyAnalysisPgn() {
  if (!analysisReport || !analysisReport.moves) return;
  const parts = [];
  analysisReport.moves.forEach((m, i) => {
    if (i % 2 === 0) parts.push(`${m.move_number}. ${m.san}`);
    else parts.push(m.san);
  });
  try {
    await navigator.clipboard.writeText(parts.join(" "));
    showToast("PGN copiado para a área de transferência!", "ok");
  } catch (_) {
    showToast("Não foi possível copiar o PGN.", "err");
  }
}

function retrySelectedMistake() {
  if (!analysisReport || analysisPlyIdx <= 0) return;
  const mv = analysisReport.moves[analysisPlyIdx - 1];
  if (!mv) return;
  switchView("train");
  selectTrainSubtab("puzzles");
  openPuzzle({
    id: 0,
    fen: mv.fen_before,
    side_to_move: mv.side,
    best_move_uci: mv.best_uci,
    best_move_san: mv.best_san,
    played_move_uci: mv.uci,
    played_move_san: mv.san,
    cp_loss: mv.cp_loss,
    theme: mv.theme || "tactics",
    explanation: mv.explanation,
    mastered: 0,
  });
}

// ============================================================
// Repertoire Trainer, Puzzle Rush & Live FEN/MIP Lab
// ============================================================
async function loadRepertoire() {
  const res = await fetch("/api/trainer/repertoire");
  if (!res.ok) return;
  const d = await res.json();
  repertoireLines = d.lines || [];
  renderRepertoireList();
  if (!activeRep && repertoireLines.length) openRepertoireLine(repertoireLines[0]);
}

function renderRepertoireList() {
  const box = document.getElementById("rep-lines-list");
  box.innerHTML = repertoireLines
    .map(
      (ln) => `<div class="puzzle-item ${activeRep && activeRep.id === ln.id ? "active" : ""}" data-rid="${ln.id}">
        <div>
          <strong>${ln.name}</strong>
          <div class="muted small-note">${ln.side === "white" ? "♔ Brancas" : "♚ Pretas"} · ${ln.level}</div>
        </div>
        <span>${ln.completed ? "✅" : "📖"}</span>
      </div>`
    )
    .join("");
  box.querySelectorAll(".puzzle-item").forEach((el) => {
    el.addEventListener("click", () => {
      const ln = repertoireLines.find((x) => x.id === el.dataset.rid);
      if (ln) openRepertoireLine(ln);
    });
  });
}

function setRepFeedback(html, cls) {
  const el = document.getElementById("rep-feedback");
  el.className = `puzzle-feedback ${cls || ""}`;
  el.innerHTML = html;
}

function openRepertoireLine(ln) {
  activeRep = ln;
  repStepIdx = 0;
  repSelectedSq = null;
  document.getElementById("rep-title").textContent = ln.name;
  renderRepertoireList();
  renderArrowsSvg(document.getElementById("rep-arrows"), [], ln.side === "black");
  // If user plays Black, auto-play White's first theoretical move!
  if (ln.side === "black" && ln.steps.length > 0) {
    repStepIdx = 1;
    setRepFeedback(`Brancas abriram com <strong>${ln.steps[0].san}</strong>. Sua vez de Pretas — jogue a resposta teórica!`, "");
  } else {
    setRepFeedback(`${ln.description} Jogue o 1º lance das Brancas!`, "");
  }
  renderRepBoard();
}

function renderRepBoard() {
  if (!activeRep) return;
  const total = activeRep.steps.length;
  document.getElementById("rep-progress-badge").textContent = `Passo ${Math.min(repStepIdx, total)} / ${total}`;
  const fen = repStepIdx < total ? activeRep.steps[repStepIdx].fen_before : activeRep.steps[total - 1].fen_after;
  const flipped = activeRep.side === "black";
  const pieces = parseFenBoard(fen);
  const rankOrder = flipped ? [0, 1, 2, 3, 4, 5, 6, 7] : [7, 6, 5, 4, 3, 2, 1, 0];
  const fileOrder = flipped ? [7, 6, 5, 4, 3, 2, 1, 0] : [0, 1, 2, 3, 4, 5, 6, 7];
  const $b = document.getElementById("rep-board");
  $b.innerHTML = "";
  for (let ri = 0; ri < 8; ri++) {
    const r = rankOrder[ri];
    for (let fi = 0; fi < 8; fi++) {
      const f = fileOrder[fi];
      const sq = FILES[f] + RANKS[r];
      const div = document.createElement("div");
      div.className = `sq ${(f + r) % 2 === 1 ? "light" : "dark"}`;
      if (repSelectedSq === sq) div.classList.add("selected");
      if (fi === 0) {
        const rs = document.createElement("span");
        rs.className = "coord-rank";
        rs.textContent = RANKS[r];
        div.appendChild(rs);
      }
      if (ri === 7) {
        const fs = document.createElement("span");
        fs.className = "coord-file";
        fs.textContent = FILES[f];
        div.appendChild(fs);
      }
      const pc = pieces[sq];
      if (pc) {
        const pw = document.createElement("div");
        pw.className = "piece-wrap";
        pw.innerHTML = PIECE_SVGS[pc];
        div.appendChild(pw);
      }
      div.addEventListener("click", () => handleRepClick(sq, pc));
      $b.appendChild(div);
    }
  }
}

async function handleRepClick(sq, pc) {
  if (!activeRep || repStepIdx >= activeRep.steps.length) return;
  const expected = activeRep.steps[repStepIdx];
  const isOwn = pc && ((activeRep.side === "white" && pc === pc.toUpperCase()) || (activeRep.side === "black" && pc !== pc.toUpperCase()));
  if (!repSelectedSq) {
    if (isOwn) { repSelectedSq = sq; renderRepBoard(); }
    return;
  }
  if (repSelectedSq === sq) { repSelectedSq = null; renderRepBoard(); return; }
  if (isOwn) { repSelectedSq = sq; renderRepBoard(); return; }

  const attempt = repSelectedSq + sq;
  repSelectedSq = null;
  if (attempt === expected.uci || attempt === expected.uci.slice(0, 4)) {
    playSound("move");
    renderArrowsSvg(document.getElementById("rep-arrows"), [], activeRep.side === "black");
    let msg = `✅ <strong>${expected.san}!</strong> ${expected.note}`;
    repStepIdx++;
    // Auto-play opponent's next theoretical reply if not finished!
    if (repStepIdx < activeRep.steps.length && activeRep.steps[repStepIdx].side !== activeRep.side) {
      const opp = activeRep.steps[repStepIdx];
      msg += `<br/><span class="muted">Resposta teórica: <strong>${opp.san}</strong> — ${opp.note}</span>`;
      repStepIdx++;
    }
    renderRepBoard();
    if (repStepIdx >= activeRep.steps.length) {
      playSound("check");
      setRepFeedback(`🏆 <strong>Linha concluída!</strong> Você dominou <strong>${activeRep.name}</strong>! Clique em "Jogar contra IA daqui" para praticar o meio-jogo.`, "ok");
      const r = await fetch("/api/trainer/repertoire_complete", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ line_id: activeRep.id }),
      });
      if (r.ok) {
        const d = await r.json();
        profileData = d.profile;
        updateTopbarFromProfile();
        activeRep.completed = true;
        renderRepertoireList();
        showToast(`Abertura "${activeRep.name}" dominada! (+Abertura no Pentágono)`, "ok");
      }
    } else {
      setRepFeedback(msg, "ok");
    }
  } else {
    playSound("capture");
    renderRepBoard();
    renderArrowsSvg(
      document.getElementById("rep-arrows"),
      [{ from: attempt.slice(0, 2), to: attempt.slice(2, 4), color: "red" }],
      activeRep.side === "black"
    );
    setRepFeedback(`❌ <strong>${attempt}</strong> sai da teoria desta linha. Tente novamente ou clique em "Ver Lance Teórico".`, "err");
  }
}

async function loadRushMeta() {
  const res = await fetch("/api/trainer/rush_puzzles");
  if (!res.ok) return;
  const d = await res.json();
  rushPuzzles = d.puzzles || [];
  document.getElementById("rush-high-chip").textContent = `Recorde: ${d.high_score || 0}`;
  if (!rushActive && rushPuzzles.length) {
    renderStaticBoard(document.getElementById("rush-board"), rushPuzzles[0].fen, rushPuzzles[0].side === "black");
  }
}

async function startPuzzleRush() {
  clearTimeout(rushTimerId);
  await loadRushMeta();
  if (!rushPuzzles.length) return;
  rushIdx = 0;
  rushScore = 0;
  rushLives = 3;
  rushActive = true;
  rushTransitioning = false;
  rushSelectedSq = null;
  document.getElementById("rush-history").innerHTML = "";
  document.getElementById("btn-rush-skip").classList.remove("hidden");
  document.getElementById("btn-rush-start").textContent = "↻ Reiniciar Rush";
  updateRushBadges();
  renderRushCurrent();
}

function updateRushBadges() {
  document.getElementById("rush-score-badge").textContent = `Pontos: ${rushScore}`;
  document.getElementById("rush-lives-badge").textContent = "❤️".repeat(Math.max(0, rushLives)) + "🖤".repeat(Math.max(0, 3 - rushLives));
}

function renderRushCurrent() {
  if (!rushActive || rushIdx >= rushPuzzles.length) {
    finishPuzzleRush();
    return;
  }
  rushTransitioning = false;
  const p = rushPuzzles[rushIdx];
  const flipped = p.side === "black";
  const pieces = parseFenBoard(p.fen);
  const rankOrder = flipped ? [0, 1, 2, 3, 4, 5, 6, 7] : [7, 6, 5, 4, 3, 2, 1, 0];
  const fileOrder = flipped ? [7, 6, 5, 4, 3, 2, 1, 0] : [0, 1, 2, 3, 4, 5, 6, 7];
  const $b = document.getElementById("rush-board");
  $b.innerHTML = "";
  for (let ri = 0; ri < 8; ri++) {
    const r = rankOrder[ri];
    for (let fi = 0; fi < 8; fi++) {
      const f = fileOrder[fi];
      const sq = FILES[f] + RANKS[r];
      const div = document.createElement("div");
      div.className = `sq ${(f + r) % 2 === 1 ? "light" : "dark"}`;
      if (rushSelectedSq === sq) div.classList.add("selected");
      if (fi === 0) {
        const rs = document.createElement("span");
        rs.className = "coord-rank";
        rs.textContent = RANKS[r];
        div.appendChild(rs);
      }
      if (ri === 7) {
        const fs = document.createElement("span");
        fs.className = "coord-file";
        fs.textContent = FILES[f];
        div.appendChild(fs);
      }
      const pc = pieces[sq];
      if (pc) {
        const pw = document.createElement("div");
        pw.className = "piece-wrap";
        pw.innerHTML = PIECE_SVGS[pc];
        div.appendChild(pw);
      }
      div.addEventListener("click", () => handleRushClick(sq, pc));
      $b.appendChild(div);
    }
  }
  renderArrowsSvg(document.getElementById("rush-arrows"), [], flipped);
  const fb = document.getElementById("rush-feedback");
  fb.className = "puzzle-feedback";
  fb.innerHTML = `Puzzle <strong>#${rushIdx + 1}</strong> (~${p.rating} ELO) · Sua vez de <strong>${p.side === "white" ? "Brancas" : "Pretas"}</strong>!`;
}

function handleRushClick(sq, pc) {
  if (!rushActive || rushTransitioning || rushIdx >= rushPuzzles.length) return;
  const p = rushPuzzles[rushIdx];
  const isOwn = pc && ((p.side === "white" && pc === pc.toUpperCase()) || (p.side === "black" && pc !== pc.toUpperCase()));
  if (!rushSelectedSq) {
    if (isOwn) { rushSelectedSq = sq; renderRushCurrent(); }
    return;
  }
  if (rushSelectedSq === sq) { rushSelectedSq = null; renderRushCurrent(); return; }
  if (isOwn) { rushSelectedSq = sq; renderRushCurrent(); return; }

  const attempt = rushSelectedSq + sq;
  rushSelectedSq = null;
  const accepted = p.accepted_uci || [p.best_uci];
  if (accepted.some((u) => attempt === u || attempt === u.slice(0, 4))) {
    rushTransitioning = true;
    playSound("check");
    rushScore++;
    updateRushBadges();
    document.getElementById("rush-history").innerHTML += `<span class="q-pill q-excellent">#${rushIdx + 1} ${p.best_san} ✓</span>`;
    const fb = document.getElementById("rush-feedback");
    fb.className = "puzzle-feedback ok";
    fb.innerHTML = `✅ <strong>${p.best_san}!</strong> ${p.note}`;
    rushIdx++;
    clearTimeout(rushTimerId);
    rushTimerId = setTimeout(() => { if (rushActive) renderRushCurrent(); }, 650);
  } else {
    handleRushWrong(attempt);
  }
}

function handleRushWrong(attempt) {
  if (rushTransitioning || rushIdx >= rushPuzzles.length) return;
  rushTransitioning = true;
  const p = rushPuzzles[rushIdx];
  playSound("capture");
  rushLives--;
  updateRushBadges();
  document.getElementById("rush-history").innerHTML += `<span class="q-pill q-blunder">#${rushIdx + 1} ${p.best_san} ✗</span>`;
  const fb = document.getElementById("rush-feedback");
  fb.className = "puzzle-feedback err";
  fb.innerHTML = `❌ ${attempt} falhou! Era <strong>${p.best_san}</strong> (${p.note}).`;
  renderArrowsSvg(
    document.getElementById("rush-arrows"),
    [{ from: p.best_uci.slice(0, 2), to: p.best_uci.slice(2, 4), color: "green" }],
    p.side === "black"
  );
  rushIdx++;
  clearTimeout(rushTimerId);
  if (rushLives <= 0) {
    rushTimerId = setTimeout(finishPuzzleRush, 900);
  } else {
    rushTimerId = setTimeout(() => { if (rushActive) renderRushCurrent(); }, 1100);
  }
}

async function finishPuzzleRush() {
  rushActive = false;
  document.getElementById("btn-rush-skip").classList.add("hidden");
  const fb = document.getElementById("rush-feedback");
  fb.className = "puzzle-feedback ok";
  fb.innerHTML = `🏁 <strong>Fim do Puzzle Rush!</strong> Pontuação final: <strong>${rushScore}</strong> pontos!`;
  const res = await fetch("/api/trainer/rush_score", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ score: rushScore }),
  });
  if (res.ok) {
    const d = await res.json();
    profileData = d.profile;
    updateTopbarFromProfile();
    document.getElementById("rush-high-chip").textContent = `Recorde: ${profileData.rush_high_score}`;
    showToast(`Puzzle Rush salvo: ${rushScore} pontos!`, "ok");
  }
}

function populateLabControls() {
  const sel = document.getElementById("lab-engine-select");
  if (sel && !sel.options.length) {
    for (const e of configData.engines) {
      const opt = document.createElement("option");
      opt.value = e.id;
      opt.textContent = e.name;
      sel.appendChild(opt);
    }
    sel.value = "valkyrie";
  }
  const f = document.getElementById("lab-fen-input").value.trim();
  if (f) renderStaticBoard(document.getElementById("lab-board"), f, false);
}

async function runLabEval() {
  const fen = document.getElementById("lab-fen-input").value.trim();
  const engine_id = document.getElementById("lab-engine-select").value || "valkyrie";
  const time_limit = parseFloat(document.getElementById("lab-time-input").value) || 1.5;
  const out = document.getElementById("lab-result");
  out.innerHTML = `<div class="muted">⚡ Calculando com ${engine_id}...</div>`;
  try {
    const res = await fetch("/api/trainer/lab_eval", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ fen, engine_id, time_limit }),
    });
    const d = await res.json();
    if (!res.ok) {
      out.innerHTML = `<div class="error-box">${d.error || "Erro na avaliação"}</div>`;
      return;
    }
    renderStaticBoard(document.getElementById("lab-board"), fen, false);
    if (d.best_move_uci) {
      renderArrowsSvg(
        document.getElementById("lab-arrows"),
        [{ from: d.best_move_uci.slice(0, 2), to: d.best_move_uci.slice(2, 4), color: "green" }],
        false
      );
    }
    const pv = (d.pv_san && d.pv_san.length ? d.pv_san : d.pv_uci || []).join(" ");
    const sc = d.score_type === "mate"
      ? `Mate em ${Math.abs(d.score_value)}`
      : d.status && d.engine_type === "mip"
        ? d.status
        : `${((d.score_value || 0) / 100).toFixed(2)} peões`;
    const npsM = d.nps ? `${(d.nps / 1e6).toFixed(2)} MNPS` : `T=${d.max_depth_completed || 0}`;
    out.innerHTML = `
      <div class="stats-grid">
        <div class="stat-box"><div class="stat-label">Melhor Lance</div><div class="stat-value">${d.best_move_san || d.best_move_uci}</div></div>
        <div class="stat-box"><div class="stat-label">Avaliação / Prova</div><div class="stat-value">${sc}</div></div>
        <div class="stat-box"><div class="stat-label">Profundidade</div><div class="stat-value">${d.depth || d.max_depth_completed || "—"}</div></div>
        <div class="stat-box"><div class="stat-label">Velocidade / Tempo</div><div class="stat-value">${npsM} · ${Number(d.elapsed_seconds || 0).toFixed(2)}s</div></div>
      </div>
      ${pv ? `<div class="stat-label">Linha Principal (PV)</div><div class="pv-line">${pv}</div>` : ""}`;
  } catch (err) {
    out.innerHTML = `<div class="error-box">Falha de conexão: ${err}</div>`;
  }
}

init();
