/* Arena de Xadrez — Interactive Client (MIP Exato · Titan-AB v2 · Valkyrie-X v2) */

const FILES = ["a", "b", "c", "d", "e", "f", "g", "h"];
const RANKS = ["1", "2", "3", "4", "5", "6", "7", "8"];

// Clean, high-contrast vector SVG chess pieces (embedded offline — zero CDN!)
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

const UNICODE_CAPTURED = {
  Q: "♕", R: "♖", B: "♗", N: "♘", P: "♙",
  q: "♛", r: "♜", b: "♝", n: "♞", p: "♟",
};

// App State
let configData = { engines: [], presets: [] };
let engineById = {};
let gameState = null;
let selectedMode = "human_white";
let boardFlipped = false;
let selectedSq = null;
let aiPaused = false;
let aiRequestInFlight = false;
let thinkingTimerId = null;
let thinkingStartMs = 0;

// DOM refs
const $board = document.getElementById("chessboard");
const $setupModal = document.getElementById("setup-modal");
const $btnCloseSetup = document.getElementById("btn-close-setup");
const $btnOpenSetup = document.getElementById("btn-open-setup");
const $btnStartGame = document.getElementById("btn-start-game");
const $modeGrid = document.getElementById("mode-grid");
const $whitePanel = document.getElementById("white-config-panel");
const $blackPanel = document.getElementById("black-config-panel");
const $whiteEngine = document.getElementById("white-engine");
const $blackEngine = document.getElementById("black-engine");
const $whiteEngineDesc = document.getElementById("white-engine-desc");
const $blackEngineDesc = document.getElementById("black-engine-desc");
const $whiteTime = document.getElementById("white-time");
const $blackTime = document.getElementById("black-time");
const $presetSelect = document.getElementById("preset-select");
const $fenInput = document.getElementById("fen-input");
const $presetNote = document.getElementById("preset-note");
const $setupError = document.getElementById("setup-error");

const $thinkingOverlay = document.getElementById("thinking-overlay");
const $thinkingText = document.getElementById("thinking-text");
const $evalBarFill = document.getElementById("eval-bar-fill");
const $evalBarLabel = document.getElementById("eval-bar-label");
const $turnBadge = document.getElementById("turn-badge");
const $matchSummary = document.getElementById("match-summary");
const $telemetryEngineBadge = document.getElementById("telemetry-engine-badge");
const $telemetryBody = document.getElementById("telemetry-body");
const $movesList = document.getElementById("moves-list");
const $moveCountBadge = document.getElementById("move-count-badge");
const $gameoverBanner = document.getElementById("gameover-banner");
const $gameoverTitle = document.getElementById("gameover-title");
const $gameoverReason = document.getElementById("gameover-reason");

const $btnFlip = document.getElementById("btn-flip");
const $btnUndo = document.getElementById("btn-undo");
const $btnAiToggle = document.getElementById("btn-ai-toggle");
const $btnAiStep = document.getElementById("btn-ai-step");
const $btnCopyFen = document.getElementById("btn-copy-fen");
const $btnRematch = document.getElementById("btn-rematch");

const $promoModal = document.getElementById("promo-modal");
const $promoChoices = document.getElementById("promo-choices");

// ============================================================
// Initialization
// ============================================================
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
}

function populateSetupControls() {
  for (const sel of [$whiteEngine, $blackEngine]) {
    sel.innerHTML = "";
    for (const e of configData.engines) {
      const opt = document.createElement("option");
      opt.value = e.id;
      opt.textContent = e.name;
      sel.appendChild(opt);
    }
  }
  $whiteEngine.value = "titan";
  $blackEngine.value = "valkyrie";
  updateEngineDescriptions();

  $presetSelect.innerHTML = "";
  for (const p of configData.presets) {
    const opt = document.createElement("option");
    opt.value = p.id;
    opt.textContent = p.name;
    $presetSelect.appendChild(opt);
  }
  $presetSelect.value = "startpos";
  applyPreset("startpos");
  updateSidePanelsForMode();
}

function updateEngineDescriptions() {
  const we = engineById[$whiteEngine.value];
  const be = engineById[$blackEngine.value];
  $whiteEngineDesc.textContent = we ? `${we.tagline} — ${we.description}` : "";
  $blackEngineDesc.textContent = be ? `${be.tagline} — ${be.description}` : "";
}

function applyPreset(presetId) {
  const p = configData.presets.find((x) => x.id === presetId);
  if (p) {
    $fenInput.value = p.fen;
    $presetNote.textContent = p.note;
  }
}

function updateSidePanelsForMode() {
  const whiteIsAi = selectedMode === "human_black" || selectedMode === "ai_vs_ai";
  const blackIsAi = selectedMode === "human_white" || selectedMode === "ai_vs_ai";
  $whitePanel.classList.toggle("disabled-panel", !whiteIsAi);
  $blackPanel.classList.toggle("disabled-panel", !blackIsAi);
}

function bindEvents() {
  $modeGrid.addEventListener("click", (ev) => {
    const btn = ev.target.closest(".mode-card");
    if (!btn) return;
    selectedMode = btn.dataset.mode;
    for (const b of $modeGrid.querySelectorAll(".mode-card")) {
      b.classList.toggle("active", b === btn);
    }
    updateSidePanelsForMode();
  });

  $whiteEngine.addEventListener("change", updateEngineDescriptions);
  $blackEngine.addEventListener("change", updateEngineDescriptions);
  $presetSelect.addEventListener("change", () => applyPreset($presetSelect.value));

  document.querySelectorAll(".quick-times").forEach((group) => {
    const targetInput = document.getElementById(group.dataset.target);
    group.addEventListener("click", (ev) => {
      const btn = ev.target.closest("button");
      if (!btn || !targetInput) return;
      targetInput.value = btn.dataset.val;
    });
  });

  $btnOpenSetup.addEventListener("click", () => {
    $setupError.classList.add("hidden");
    $btnCloseSetup.classList.toggle("hidden", !gameState || !gameState.started);
    $setupModal.classList.remove("hidden");
  });

  $btnCloseSetup.addEventListener("click", () => {
    $setupModal.classList.add("hidden");
  });

  $btnStartGame.addEventListener("click", startNewGame);
  $btnRematch.addEventListener("click", startNewGame);

  $btnFlip.addEventListener("click", () => {
    boardFlipped = !boardFlipped;
    renderBoard();
    renderPlayerBars();
  });

  $btnUndo.addEventListener("click", async () => {
    if (aiRequestInFlight) return;
    selectedSq = null;
    const res = await fetch("/api/undo", { method: "POST", headers: { "Content-Type": "application/json" }, body: "{}" });
    gameState = await res.json();
    renderAll();
    maybeTriggerAiMove();
  });

  $btnAiToggle.addEventListener("click", () => {
    aiPaused = !aiPaused;
    updateAiControls();
    if (!aiPaused) maybeTriggerAiMove();
  });

  $btnAiStep.addEventListener("click", () => {
    if (gameState && gameState.is_ai_turn && !aiRequestInFlight) {
      requestAiMove();
    }
  });

  $btnCopyFen.addEventListener("click", async () => {
    if (!gameState) return;
    try {
      await navigator.clipboard.writeText(gameState.fen);
      const old = $btnCopyFen.textContent;
      $btnCopyFen.textContent = "✓ FEN Copiado!";
      setTimeout(() => ($btnCopyFen.textContent = old), 1400);
    } catch {
      prompt("FEN atual:", gameState.fen);
    }
  });
}

// ============================================================
// Game Lifecycle
// ============================================================
async function startNewGame() {
  $setupError.classList.add("hidden");
  const payload = {
    mode: selectedMode,
    white_engine: $whiteEngine.value,
    black_engine: $blackEngine.value,
    white_time: parseFloat($whiteTime.value) || 2.0,
    black_time: parseFloat($blackTime.value) || 2.0,
    fen: $fenInput.value.trim(),
  };

  const res = await fetch("/api/new_game", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
  });
  const data = await res.json();
  if (!res.ok) {
    $setupError.textContent = data.error || "Erro ao iniciar partida.";
    $setupError.classList.remove("hidden");
    return;
  }

  gameState = data;
  selectedSq = null;
  aiPaused = false;
  boardFlipped = selectedMode === "human_black";
  $setupModal.classList.add("hidden");
  renderAll();
  maybeTriggerAiMove();
}

function maybeTriggerAiMove() {
  if (!gameState || !gameState.started || gameState.is_game_over) return;
  if (!gameState.is_ai_turn) return;
  if (gameState.mode === "ai_vs_ai" && aiPaused) return;
  if (aiRequestInFlight) return;
  // Small delay so the browser paints the previous move smoothly
  setTimeout(() => {
    if (gameState && gameState.is_ai_turn && !aiRequestInFlight && !(gameState.mode === "ai_vs_ai" && aiPaused)) {
      requestAiMove();
    }
  }, 120);
}

async function requestAiMove() {
  if (!gameState || !gameState.is_ai_turn || aiRequestInFlight) return;
  const expectedGameId = gameState.game_id;
  const engId = gameState.current_player;
  const engName = engineById[engId] ? engineById[engId].short_name : engId;
  const budget = gameState.turn === "white" ? gameState.white_time : gameState.black_time;

  aiRequestInFlight = true;
  startThinkingIndicator(engName, budget);

  try {
    const res = await fetch("/api/ai_move", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ game_id: expectedGameId }),
    });
    const data = await res.json();
    if (res.ok && gameState && data.game_id === gameState.game_id) {
      gameState = data;
      renderAll();
    }
  } catch (err) {
    console.error("AI move error:", err);
  } finally {
    aiRequestInFlight = false;
    stopThinkingIndicator();
    maybeTriggerAiMove();
  }
}

function startThinkingIndicator(engName, budget) {
  thinkingStartMs = performance.now();
  $thinkingOverlay.classList.remove("hidden");
  const update = () => {
    const sec = ((performance.now() - thinkingStartMs) / 1000).toFixed(1);
    $thinkingText.textContent = `${engName} pensando... ${sec}s / ${budget}s`;
  };
  update();
  clearInterval(thinkingTimerId);
  thinkingTimerId = setInterval(update, 100);
}

function stopThinkingIndicator() {
  clearInterval(thinkingTimerId);
  thinkingTimerId = null;
  $thinkingOverlay.classList.add("hidden");
}

// ============================================================
// Board Parsing & Interaction (Click + Drag & Drop)
// ============================================================
function parseFenBoard(fen) {
  const placement = fen.split(" ")[0];
  const map = {};
  const rows = placement.split("/");
  for (let r = 0; r < 8; r++) {
    let f = 0;
    for (const ch of rows[r]) {
      if (ch >= "1" && ch <= "8") {
        f += parseInt(ch, 10);
      } else {
        const sq = FILES[f] + String(8 - r);
        map[sq] = ch;
        f++;
      }
    }
  }
  return map;
}

function canHumanInteract() {
  return (
    gameState &&
    gameState.started &&
    !gameState.is_game_over &&
    !gameState.is_ai_turn &&
    !aiRequestInFlight
  );
}

function legalMovesFrom(sq) {
  if (!gameState) return [];
  return gameState.legal_moves.filter((u) => u.startsWith(sq));
}

function isOwnPiece(pieceChar) {
  if (!pieceChar || !gameState) return false;
  const isWhitePiece = pieceChar === pieceChar.toUpperCase();
  return (gameState.turn === "white" && isWhitePiece) || (gameState.turn === "black" && !isWhitePiece);
}

async function tryHumanMove(fromSq, toSq) {
  const matching = gameState.legal_moves.filter((u) => u.startsWith(fromSq + toSq));
  if (matching.length === 0) return false;

  let chosenUci = matching[0];
  if (matching.length > 1) {
    // Promotion! Ask user which piece
    chosenUci = await askPromotion(fromSq, toSq, gameState.turn);
    if (!chosenUci) return false;
  }

  selectedSq = null;
  const res = await fetch("/api/human_move", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ uci: chosenUci }),
  });
  const data = await res.json();
  if (res.ok) {
    gameState = data;
    renderAll();
    maybeTriggerAiMove();
    return true;
  }
  return false;
}

function askPromotion(fromSq, toSq, turn) {
  return new Promise((resolve) => {
    $promoChoices.innerHTML = "";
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
      btn.onclick = () => {
        $promoModal.classList.add("hidden");
        resolve(fromSq + toSq + o.code);
      };
      $promoChoices.appendChild(btn);
    }
    $promoModal.classList.remove("hidden");
  });
}

// ============================================================
// Rendering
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
  if (!gameState) return;
  const pieces = parseFenBoard(gameState.fen);
  const targets = new Map();
  if (selectedSq) {
    for (const u of legalMovesFrom(selectedSq)) {
      const dest = u.slice(2, 4);
      targets.set(dest, Boolean(pieces[dest]));
    }
  }

  $board.innerHTML = "";
  const rankOrder = boardFlipped ? [0, 1, 2, 3, 4, 5, 6, 7] : [7, 6, 5, 4, 3, 2, 1, 0];
  const fileOrder = boardFlipped ? [7, 6, 5, 4, 3, 2, 1, 0] : [0, 1, 2, 3, 4, 5, 6, 7];

  const humanTurn = canHumanInteract();

  for (let ri = 0; ri < 8; ri++) {
    const r = rankOrder[ri];
    for (let fi = 0; fi < 8; fi++) {
      const f = fileOrder[fi];
      const sq = FILES[f] + RANKS[r];
      const isLight = (f + r) % 2 === 1;
      const cell = document.createElement("div");
      cell.className = "square " + (isLight ? "light" : "dark");
      cell.dataset.sq = sq;

      if (gameState.last_move && (sq === gameState.last_move.from || sq === gameState.last_move.to)) {
        cell.classList.add("last-move");
      }
      if (sq === selectedSq) cell.classList.add("selected");
      if (gameState.check_square === sq) cell.classList.add("in-check");

      if (targets.has(sq)) {
        cell.classList.add(targets.get(sq) ? "legal-capture" : "legal-quiet");
      }

      if (fi === 0) {
        const lbl = document.createElement("span");
        lbl.className = "coord-rank";
        lbl.textContent = RANKS[r];
        cell.appendChild(lbl);
      }
      if (ri === 7) {
        const lbl = document.createElement("span");
        lbl.className = "coord-file";
        lbl.textContent = FILES[f];
        cell.appendChild(lbl);
      }

      const p = pieces[sq];
      if (p && PIECE_SVGS[p]) {
        cell.insertAdjacentHTML("beforeend", PIECE_SVGS[p]);
        if (humanTurn && isOwnPiece(p)) {
          cell.classList.add("draggable-piece");
          cell.draggable = true;
          cell.addEventListener("dragstart", (ev) => {
            selectedSq = sq;
            ev.dataTransfer.setData("text/plain", sq);
            // Highlight legal destinations cleanly
            setTimeout(renderBoard, 0);
          });
        }
      }

      cell.addEventListener("dragover", (ev) => {
        if (humanTurn) ev.preventDefault();
      });

      cell.addEventListener("drop", async (ev) => {
        ev.preventDefault();
        if (!humanTurn) return;
        const fromSq = ev.dataTransfer.getData("text/plain") || selectedSq;
        if (fromSq && fromSq !== sq) {
          const ok = await tryHumanMove(fromSq, sq);
          if (!ok) {
            selectedSq = null;
            renderBoard();
          }
        }
      });

      cell.addEventListener("click", async () => {
        if (!humanTurn) return;
        if (selectedSq && selectedSq !== sq) {
          const moved = await tryHumanMove(selectedSq, sq);
          if (moved) return;
        }
        if (p && isOwnPiece(p)) {
          selectedSq = selectedSq === sq ? null : sq;
        } else {
          selectedSq = null;
        }
        renderBoard();
      });

      $board.appendChild(cell);
    }
  }
}

function describePlayer(playerCode, timeSec) {
  if (playerCode === "human") {
    return { name: "Você (Humano)", meta: "Sem limite de tempo (∞)" };
  }
  const e = engineById[playerCode];
  return {
    name: e ? e.name : playerCode,
    meta: `Tempo por lance: ${timeSec}s`,
  };
}

function renderPlayerBars() {
  if (!gameState) return;
  const topSide = boardFlipped ? "white" : "black";
  const botSide = boardFlipped ? "black" : "white";

  const applyBar = (prefix, side) => {
    const code = side === "white" ? gameState.white_player : gameState.black_player;
    const tsec = side === "white" ? gameState.white_time : gameState.black_time;
    const info = describePlayer(code, tsec);
    const bar = document.getElementById(`${prefix}-player-bar`);
    const dot = document.getElementById(`${prefix}-side-dot`);
    document.getElementById(`${prefix}-player-name`).textContent = `${side === "white" ? "Brancas" : "Pretas"} · ${info.name}`;
    document.getElementById(`${prefix}-player-meta`).textContent = info.meta;
    dot.className = "side-dot " + side;
    bar.classList.toggle("active-turn", gameState.started && !gameState.is_game_over && gameState.turn === side);

    const caps = side === "white" ? gameState.captured.by_white : gameState.captured.by_black;
    document.getElementById(`${prefix}-captured`).textContent = caps.map((c) => UNICODE_CAPTURED[c] || c).join("");
  };

  applyBar("top", topSide);
  applyBar("bottom", botSide);
}

function renderEvalBar() {
  if (!gameState) return;
  const cp = gameState.eval_white_cp ?? 0;
  // Smooth sigmoid mapping from centipawns to 5%..95% height
  let pct = 50;
  if (Math.abs(cp) >= 9000) {
    pct = cp > 0 ? 98 : 2;
  } else {
    pct = 50 + 45 * Math.tanh(cp / 420);
  }
  $evalBarFill.style.height = `${pct.toFixed(1)}%`;
  $evalBarLabel.textContent = gameState.eval_label || "0.00";
}

function updateAiControls() {
  const isAiVsAi = gameState && gameState.mode === "ai_vs_ai" && gameState.started && !gameState.is_game_over;
  $btnAiToggle.classList.toggle("hidden", !isAiVsAi);
  $btnAiStep.classList.toggle("hidden", !isAiVsAi);
  $btnAiToggle.textContent = aiPaused ? "▶ Retomar IA vs IA" : "⏸ Pausar IA vs IA";
  $btnAiStep.disabled = !aiPaused || aiRequestInFlight;
}

function renderStatusAndControls() {
  if (!gameState) return;
  updateAiControls();

  $btnUndo.disabled = !gameState.started || gameState.moves_uci.length === 0 || aiRequestInFlight;

  if (!gameState.started) {
    $turnBadge.textContent = "Aguardando início";
    $gameoverBanner.classList.add("hidden");
    return;
  }

  const wDesc = describePlayer(gameState.white_player, gameState.white_time).name;
  const bDesc = describePlayer(gameState.black_player, gameState.black_time).name;
  $matchSummary.innerHTML = `<strong>${wDesc}</strong> (Brancas) vs <strong>${bDesc}</strong> (Pretas)`;

  if (gameState.is_game_over && gameState.game_over) {
    $turnBadge.textContent = gameState.game_over.result;
    $gameoverTitle.textContent = gameState.game_over.winner_text;
    $gameoverReason.textContent = gameState.game_over.reason;
    $gameoverBanner.classList.remove("hidden");
  } else {
    const turnStr = gameState.turn === "white" ? "Vez das Brancas" : "Vez das Pretas";
    $turnBadge.textContent = gameState.in_check ? `${turnStr} (XEQUE!)` : turnStr;
    $gameoverBanner.classList.add("hidden");
  }
}

function renderTelemetry() {
  if (!gameState || !gameState.last_ai_info) {
    $telemetryEngineBadge.textContent = "—";
    $telemetryBody.innerHTML =
      `<div class="empty-hint">Os dados exatos de busca (profundidade, NPS, PV ou limitantes exatos [L, U] do MIP) aparecerão aqui após o lance da IA.</div>`;
    return;
  }

  const info = gameState.last_ai_info;
  $telemetryEngineBadge.textContent = info.engine_name || info.engine_id;

  const renderBoundsTable = () => {
    const boundsEntries = Object.entries(info.move_bounds || {});
    boundsEntries.sort((a, b) => b[1][0] - a[1][0] || b[1][1] - a[1][1]);
    const rowsHtml = boundsEntries
      .map(([uci, [l, u]]) => {
        let cls = "";
        let tag = "Seguro";
        if (l === 1) { cls = "bound-win"; tag = "Vitória Provada"; }
        else if (u === -1) { cls = "bound-loss"; tag = "Podado (Derrota)"; }
        else if (l === 0 && u === 0) { cls = "bound-draw"; tag = "Empate Exato"; }
        else if (l === 0) { cls = "bound-draw"; tag = "≥ Empate"; }
        const mark = uci === info.best_move_uci ? " ★" : "";
        return `<tr class="${cls}"><td>${uci}${mark}</td><td>[${l}, ${u}]</td><td>${tag}</td></tr>`;
      })
      .join("");
    return `
      <div class="bounds-table-wrap">
        <table class="bounds-table">
          <thead><tr><th>Lance</th><th>[L, U]</th><th>Prova MIP</th></tr></thead>
          <tbody>${rowsHtml}</tbody>
        </table>
      </div>`;
  };

  if (info.engine_type === "mip" || (info.engine_type === "mip_apex" && info.decided_by === "EXACT_MIP_PROOF")) {
    $telemetryBody.innerHTML = `
      <div class="stats-grid">
        <div class="stat-box">
          <div class="stat-label">Lance Escolhido</div>
          <div class="stat-value">${info.best_move_san || info.best_move_uci} <span class="muted">(${info.best_move_uci})</span></div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Status Matemático</div>
          <div class="stat-value"><span class="mip-status-pill mip-status-${info.status}">${info.status}</span></div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Horizonte T Completo</div>
          <div class="stat-value">T = ${info.max_depth_completed} plies</div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Tempo / Nós MIP</div>
          <div class="stat-value">${Number(info.elapsed_seconds).toFixed(3)}s · ${(info.nodes_last_tree || 0).toLocaleString("pt-BR")} nós</div>
        </div>
      </div>
      <div class="stat-label">Limitantes Matemáticos Exatos [L, U] na Raiz</div>
      ${renderBoundsTable()}
    `;
  } else if (info.engine_type === "mip_apex") {
    const npsM = ((info.nps || 0) / 1e6).toFixed(2);
    const scoreText =
      info.score_type === "mate"
        ? `Mate em ${Math.abs(info.score_value)}` + (info.score_value < 0 ? " (sofrido)" : "")
        : `${(info.score_value / 100).toFixed(2)} peões`;
    const pvText = (info.pv_san && info.pv_san.length ? info.pv_san : info.pv_uci || []).join(" ");
    const nnTag = info.nnue_loaded ? " · SCReLU NNUE" : "";
    $telemetryBody.innerHTML = `
      <div class="stats-grid">
        <div class="stat-box">
          <div class="stat-label">Lance (MIP-Seguro + NNUE)</div>
          <div class="stat-value">${info.best_move_san || info.best_move_uci} <span class="muted">(${info.best_move_uci})</span></div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Avaliação${nnTag}</div>
          <div class="stat-value">${scoreText}</div>
        </div>
        <div class="stat-box">
          <div class="stat-label">MIP Exato / Blunders Podados</div>
          <div class="stat-value">T=${info.max_depth_completed} · ${info.mip_pruned_count || 0} podados</div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Busca Profunda / NPS</div>
          <div class="stat-value">d=${info.depth}/${info.seldepth} · ${npsM} MNPS</div>
        </div>
      </div>
      <div class="stat-label" style="margin-bottom:4px;">PV (${Number(info.elapsed_seconds).toFixed(2)}s)</div>
      <div class="pv-box">${pvText || "—"}</div>
      <div class="stat-label" style="margin-top:8px;">Limitantes MIP Exatos [L, U]</div>
      ${renderBoundsTable()}
    `;
  } else {
    const npsM = ((info.nps || 0) / 1e6).toFixed(2);
    const nodesStr = (info.nodes || 0).toLocaleString("pt-BR");
    let scoreText = "0.00";
    if (info.score_type === "mate") {
      scoreText = `Mate em ${Math.abs(info.score_value)}` + (info.score_value < 0 ? " (sofrido)" : "");
    } else {
      scoreText = `${(info.score_value / 100).toFixed(2)} peões`;
    }
    const pvText = (info.pv_san && info.pv_san.length ? info.pv_san : info.pv_uci || []).join(" ");
    const nnBadge = info.nnue_loaded ? " · SCReLU NNUE" : "";

    $telemetryBody.innerHTML = `
      <div class="stats-grid">
        <div class="stat-box">
          <div class="stat-label">Lance Escolhido</div>
          <div class="stat-value">${info.best_move_san || info.best_move_uci} <span class="muted">(${info.best_move_uci})</span></div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Avaliação${nnBadge}</div>
          <div class="stat-value">${scoreText}</div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Profundidade / SelDepth</div>
          <div class="stat-value">${info.depth} / ${info.seldepth} plies</div>
        </div>
        <div class="stat-box">
          <div class="stat-label">Velocidade / Nós</div>
          <div class="stat-value">${npsM} MNPS · ${nodesStr}</div>
        </div>
      </div>
      <div class="stat-label" style="margin-bottom:4px;">Linha Principal (PV) · ${Number(info.elapsed_seconds).toFixed(2)}s</div>
      <div class="pv-box">${pvText || "—"}</div>
    `;
  }
}

function renderMoveHistory() {
  if (!gameState) return;
  const sans = gameState.moves_san || [];
  $moveCountBadge.textContent = `${sans.length} ${sans.length === 1 ? "lance" : "lances"}`;
  $movesList.innerHTML = "";

  for (let i = 0; i < sans.length; i += 2) {
    const row = document.createElement("div");
    row.className = "move-row";
    const num = Math.floor(i / 2) + 1;
    const wMove = sans[i] || "";
    const bMove = sans[i + 1] || "";
    const wLatest = i === sans.length - 1 ? " latest" : "";
    const bLatest = i + 1 === sans.length - 1 ? " latest" : "";
    row.innerHTML = `
      <span class="move-num">${num}.</span>
      <span class="move-cell${wLatest}">${wMove}</span>
      <span class="move-cell${bLatest}">${bMove}</span>
    `;
    $movesList.appendChild(row);
  }
  $movesList.scrollTop = $movesList.scrollHeight;
}

init();
