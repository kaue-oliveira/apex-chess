"""Unified Engine Manager for MIP-Apex v5, Pure Exact MIP (.md), Titan-AB v5, Valkyrie-X v5, and Tal-Romantic v5."""

from __future__ import annotations

import os
import subprocess
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from typing import Dict, List, Optional

import chess

from engines.mip_solver import solve_mip_exact

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN_DIR = os.path.join(ROOT_DIR, "engines", "bin")
DATA_DIR = os.path.join(ROOT_DIR, "data")

ENGINE_CATALOG = {
    "mip_apex": {
        "id": "mip_apex",
        "name": "MIP-Apex v5 (MIP Exato Paralelo + Factorized NNUE-768)",
        "short_name": "MIP-Apex v5",
        "tagline": "Provas Exatas HiGHS [L, U] Assíncronas + Busca v5 Factorized 8-KB NNUE-768",
        "description": (
            "Execução paralela assíncrona: o Solver MIP Exato (HiGHS) roda em thread dedicada "
            "provando vitórias/empates (interrompendo instantaneamente via UCI stop) e podando "
            "blunders [L, U], enquanto a busca profunda Valkyrie-X v5 (8-KB NNUE-768) usa 100% do tempo."
        ),
        "type": "mip_apex",
    },
    "titan": {
        "id": "titan",
        "name": "Titan-AB v5 (C++ NNUE-768 · Posicional)",
        "short_name": "Titan-AB v5",
        "tagline": "Factorized 8-KB NNUE-768 · Lazy Acc · Threat-LMR · 5-Way CorrHist · KPK/4pc",
        "description": (
            "Feita 100% na mão em C++20 com rede neural pura AVX2 Factorized SCReLU NNUE v5 ((8x768->768)x2->8), "
            "Lazy Accumulator, MovePicker em 5 estágios, LMR consciente de ameaças, 5-Way Correction History, "
            "repertório GM sólido, precisão em finais de bispos de cores opostas e Bitbase KPK."
        ),
        "type": "uci",
        "binary": os.path.join(BIN_DIR, "titan_ab"),
        "nnue": os.path.join(DATA_DIR, "titan.nnue"),
    },
    "valkyrie": {
        "id": "valkyrie",
        "name": "Valkyrie-X v5 (C++ NNUE-768 · Tática Extrema)",
        "short_name": "Valkyrie-X v5",
        "tagline": "Factorized 8-KB NNUE-768 · Lazy Acc · Threat-LMR · 5-Way CorrHist · Double Ext",
        "description": (
            "Feita 100% na mão em C++20 com rede neural pura AVX2 Factorized SCReLU NNUE v5 ((8x768->768)x2->8) "
            "treinada via self-play RL próprio, Lazy Accumulator, MovePicker preguiçoso em 5 estágios, "
            "4-Ply ContHist, PawnHist, Threat-Aware LMR, 5-Way CorrHist, Double Singular Extensions e KPK/KBNK."
        ),
        "type": "uci",
        "binary": os.path.join(BIN_DIR, "valkyrie_x"),
        "nnue": os.path.join(DATA_DIR, "valkyrie.nnue"),
    },
    "tal": {
        "id": "tal",
        "name": "Tal-Romantic v5 (C++ NNUE-768 · Xadrez Romântico)",
        "short_name": "Tal-Romantic v5",
        "tagline": "Gambitos · Sacrifícios · Caça ao Rei · Contempt Tapered · Factorized NNUE-768",
        "description": (
            "Inspirada em Mikhail Tal e Paul Morphy (100% C++20 na mão): repertório romântico "
            "(Gambito do Rei, Evans, Dinamarquês, Fried Liver, Smith-Morra, Benko, Marshall), "
            "contempt anti-empate no meio-jogo que zera no final, proteção de sacrifícios na zona do rei "
            "e motor v5 completo (Factorized 8-KB NNUE-768 + Lazy Acc + Threat-LMR + 5-Way CorrHist)."
        ),
        "type": "uci",
        "binary": os.path.join(BIN_DIR, "tal_romantic"),
        "nnue": os.path.join(DATA_DIR, "tal.nnue"),
    },
    "mip": {
        "id": "mip",
        "name": "Solver MIP Exato Puro (Zero Heurísticas · .md)",
        "short_name": "MIP Puro (.md)",
        "tagline": "100% Exato · Zero Heurísticas · Somente Finais Reais (+1, 0, -1)",
        "description": (
            "Implementação estrita da especificação .md: zero heurísticas, resolve apenas "
            "o MIP Pessimista e Otimista no HiGHS. Ideal para provar mates forçados, afogamentos e finais."
        ),
        "type": "mip",
    },
}


class PersistentUCIEngine:
    """Thread-safe persistent UCI subprocess wrapper for our hand-crafted C++ engines."""

    def __init__(self, binary_path: str, threads: int = 8, nnue_path: Optional[str] = None):
        self.binary_path = binary_path
        self.threads = threads
        self.nnue_path = nnue_path
        self.lock = threading.Lock()
        self._write_lock = threading.Lock()
        self.proc: Optional[subprocess.Popen] = None
        self.nnue_loaded = False
        self._start()

    def _start(self):
        if self.proc is not None and self.proc.poll() is None:
            return
        if not os.path.exists(self.binary_path):
            raise FileNotFoundError(f"Engine binary not found: {self.binary_path}")
        cmd = [self.binary_path, "--threads", str(self.threads)]
        if self.nnue_path and os.path.exists(self.nnue_path):
            cmd += ["--nnue", self.nnue_path]
        self.proc = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            bufsize=1,
        )
        self._send("uci")
        uci_lines = self._read_until("uciok")
        self.nnue_loaded = any("NNUE LOADED" in l for l in uci_lines)
        self._send("isready")
        self._read_until("readyok")

    def _send(self, cmd: str):
        with self._write_lock:
            if self.proc is not None and self.proc.stdin is not None and self.proc.poll() is None:
                self.proc.stdin.write(cmd + "\n")
                self.proc.stdin.flush()

    def send_stop(self):
        """Asynchronously stop an ongoing UCI search (used by Parallel MIP-Apex v5 on early exact proof!)."""
        try:
            self._send("stop")
        except Exception:
            pass

    def _read_until(self, prefix: str) -> List[str]:
        assert self.proc is not None and self.proc.stdout is not None
        lines: List[str] = []
        while True:
            line = self.proc.stdout.readline()
            if not line:
                break
            line = line.strip()
            lines.append(line)
            if line.startswith(prefix) or line == prefix:
                break
        return lines

    def new_game(self):
        with self.lock:
            self._start()
            self._send("ucinewgame")
            self._send("isready")
            self._read_until("readyok")

    def search(
        self,
        initial_fen: str,
        move_history_uci: List[str],
        time_limit_s: float,
        searchmoves: Optional[List[str]] = None,
    ) -> Dict:
        with self.lock:
            self._start()
            t0 = time.monotonic()
            movetime_ms = max(50, int(round(time_limit_s * 1000.0)))

            if initial_fen == chess.STARTING_FEN:
                pos_cmd = "position startpos"
            else:
                pos_cmd = f"position fen {initial_fen}"
            if move_history_uci:
                pos_cmd += " moves " + " ".join(move_history_uci)

            go_cmd = f"go movetime {movetime_ms}"
            if searchmoves:
                go_cmd += " searchmoves " + " ".join(searchmoves)

            self._send(pos_cmd)
            self._send(go_cmd)
            lines = self._read_until("bestmove")
            elapsed = time.monotonic() - t0

            best_move_uci = None
            if lines and lines[-1].startswith("bestmove"):
                parts = lines[-1].split()
                if len(parts) >= 2 and parts[1] != "0000":
                    best_move_uci = parts[1]

            depth = 0
            seldepth = 0
            score_type = "cp"
            score_value = 0
            nodes = 0
            nps = 0
            pv_uci: List[str] = []

            for line in lines:
                if not line.startswith("info "):
                    continue
                toks = line.split()
                i = 1
                while i < len(toks):
                    t = toks[i]
                    if t == "depth" and i + 1 < len(toks):
                        depth = int(toks[i + 1])
                        i += 2
                    elif t == "seldepth" and i + 1 < len(toks):
                        seldepth = int(toks[i + 1])
                        i += 2
                    elif t == "score" and i + 2 < len(toks):
                        score_type = toks[i + 1]
                        score_value = int(toks[i + 2])
                        i += 3
                    elif t == "nodes" and i + 1 < len(toks):
                        nodes = int(toks[i + 1])
                        i += 2
                    elif t == "nps" and i + 1 < len(toks):
                        nps = int(toks[i + 1])
                        i += 2
                    elif t == "pv":
                        pv_uci = toks[i + 1:]
                        break
                    else:
                        i += 1

            return {
                "best_move_uci": best_move_uci,
                "depth": depth,
                "seldepth": seldepth,
                "score_type": score_type,
                "score_value": score_value,
                "nodes": nodes,
                "nps": nps,
                "pv_uci": pv_uci,
                "nnue_loaded": self.nnue_loaded,
                "elapsed_seconds": round(elapsed, 4),
            }

    def close(self):
        with self.lock:
            if self.proc is not None and self.proc.poll() is None:
                try:
                    self._send("quit")
                    self.proc.wait(timeout=2)
                except Exception:
                    self.proc.kill()
            self.proc = None


class EngineManager:
    """Manages engine instances for White and Black independently (supports AI vs AI mirror matches)."""

    def __init__(self, threads_per_engine: Optional[int] = None):
        hw = os.cpu_count() or 4
        if threads_per_engine is None:
            threads_per_engine = max(1, min(14, hw - 2 if hw >= 6 else hw))
        self.threads = threads_per_engine
        self._uci_pool: Dict[str, PersistentUCIEngine] = {}
        self._pool_lock = threading.Lock()
        self._executor = ThreadPoolExecutor(max_workers=2)

    def _get_uci(self, slot_key: str, engine_id: str, threads_override: Optional[int] = None) -> PersistentUCIEngine:
        with self._pool_lock:
            key = f"{slot_key}:{engine_id}"
            eng = self._uci_pool.get(key)
            if eng is None:
                meta = ENGINE_CATALOG[engine_id]
                th = threads_override if threads_override is not None else self.threads
                eng = PersistentUCIEngine(meta["binary"], threads=th, nnue_path=meta.get("nnue"))
                self._uci_pool[key] = eng
            return eng

    def reset_for_new_game(self):
        with self._pool_lock:
            for eng in self._uci_pool.values():
                try:
                    eng.new_game()
                except Exception:
                    pass

    @staticmethod
    def _get_catalog_short(engine_id: str) -> str:
        return ENGINE_CATALOG.get(engine_id, {}).get("short_name", engine_id)

    @staticmethod
    def _pv_to_san(current_fen: str, pv_uci: List[str]) -> List[str]:
        pv_san: List[str] = []
        try:
            b = chess.Board(current_fen)
            for uci in pv_uci[:12]:
                mv = chess.Move.from_uci(uci)
                if mv in b.legal_moves:
                    pv_san.append(b.san(mv))
                    b.push(mv)
                else:
                    break
        except Exception:
            pv_san = pv_uci[:12]
        return pv_san

    def compute_move(
        self,
        engine_id: str,
        side_slot: str,
        initial_fen: str,
        current_fen: str,
        move_history_uci: List[str],
        time_limit_s: float,
    ) -> Dict:
        if engine_id not in ENGINE_CATALOG:
            raise ValueError(f"Unknown engine: {engine_id}")

        meta = ENGINE_CATALOG[engine_id]

        # 1. Pure Zero-Heuristic Exact MIP (.md spec)
        if meta["type"] == "mip":
            res = solve_mip_exact(
                fen=current_fen,
                time_limit=time_limit_s,
                move_history_uci=move_history_uci,
                initial_fen=initial_fen,
            )
            return {
                "engine_id": "mip",
                "engine_name": meta["name"],
                "engine_type": "mip",
                **res,
            }

        # 2. MIP-Apex v4: Concurrent Parallel Exact HiGHS MIP + Deep Valkyrie-X v4 NNUE Search!
        if meta["type"] == "mip_apex":
            t0 = time.monotonic()
            # Reserve 1 core for HiGHS MIP; give all remaining cores to Valkyrie-X v4 concurrently!
            mip_budget = min(0.45, max(0.08, time_limit_s * 0.45))
            nnue_threads = max(1, self.threads - 1)
            eng = self._get_uci(f"mip_apex_{side_slot}", "valkyrie", threads_override=nnue_threads)

            mip_future = self._executor.submit(
                solve_mip_exact,
                current_fen,
                mip_budget,
                move_history_uci,
                initial_fen,
            )
            uci_future = self._executor.submit(
                eng.search,
                initial_fen,
                move_history_uci,
                time_limit_s,
                None,
            )

            mip_res = mip_future.result()

            # If Exact MIP mathematically proved the exact outcome (PROVEN_WIN / PROVEN_DRAW / PROVEN_LOSS):
            # Immediately send async UCI `stop` to Valkyrie-X v5 so we don't wait for its full budget!
            if mip_res["status"] in ("PROVEN_WIN", "PROVEN_DRAW", "PROVEN_LOSS"):
                eng.send_stop()
                try:
                    uci_future.result(timeout=1.0)
                except Exception:
                    pass
                return {
                    "engine_id": "mip_apex",
                    "engine_name": meta["name"],
                    "engine_type": "mip_apex",
                    "decided_by": "EXACT_MIP_PROOF",
                    **mip_res,
                    "elapsed_seconds": round(time.monotonic() - t0, 4),
                }

            uci_res = uci_future.result()

            # Verify Valkyrie-X v4's move against the MIP-safe set [L, U]!
            bounds = mip_res.get("move_bounds", {})
            best_pair = max(bounds.values()) if bounds else [-1, 1]
            safe_moves = [u for u, bnd in bounds.items() if bnd == best_pair]
            if not safe_moves:
                safe_moves = [u for u, bnd in bounds.items() if bnd[1] > -1] or list(bounds.keys())

            chosen_uci = uci_res["best_move_uci"]
            decided_by = "PARALLEL_MIP_VERIFIED_NNUE"
            if safe_moves and chosen_uci not in safe_moves:
                decided_by = "MIP_PRUNED_NNUE_RESCUE"
                if len(safe_moves) == 1:
                    chosen_uci = safe_moves[0]
                else:
                    rescue_budget = max(0.08, min(0.25, time_limit_s * 0.25))
                    uci_res = eng.search(
                        initial_fen,
                        move_history_uci,
                        rescue_budget,
                        searchmoves=safe_moves,
                    )
                    chosen_uci = uci_res["best_move_uci"] or safe_moves[0]

            pv_san = self._pv_to_san(current_fen, uci_res.get("pv_uci", []))
            total_elapsed = round(time.monotonic() - t0, 4)

            return {
                "engine_id": "mip_apex",
                "engine_name": meta["name"],
                "engine_type": "mip_apex",
                "decided_by": decided_by,
                "best_move_uci": chosen_uci or mip_res["best_move_uci"],
                "status": mip_res["status"],
                "max_depth_completed": mip_res["max_depth_completed"],
                "move_bounds": mip_res["move_bounds"],
                "nodes_last_tree": mip_res.get("nodes_last_tree", 0),
                "mip_pruned_count": max(0, len(bounds) - len(safe_moves)),
                "depth": uci_res["depth"],
                "seldepth": uci_res["seldepth"],
                "score_type": uci_res["score_type"],
                "score_value": uci_res["score_value"],
                "nodes": uci_res["nodes"],
                "nps": uci_res["nps"],
                "pv_uci": uci_res["pv_uci"],
                "pv_san": pv_san,
                "nnue_loaded": uci_res["nnue_loaded"],
                "elapsed_seconds": total_elapsed,
            }

        # 3. Hand-Crafted C++ NNUE UCI Engine (Titan-AB v4, Valkyrie-X v4, or Tal-Romantic v4)
        eng = self._get_uci(side_slot, engine_id)
        res = eng.search(initial_fen, move_history_uci, time_limit_s)
        res["pv_san"] = self._pv_to_san(current_fen, res.get("pv_uci", []))
        return {
            "engine_id": engine_id,
            "engine_name": meta["name"],
            "engine_type": "uci",
            **res,
        }

    def close_all(self):
        with self._pool_lock:
            for eng in self._uci_pool.values():
                eng.close()
            self._uci_pool.clear()
        self._executor.shutdown(wait=False)
