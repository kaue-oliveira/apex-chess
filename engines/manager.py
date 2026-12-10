"""Unified Engine Manager for MIP-Apex, Pure Exact MIP, Titan-AB v3, and Valkyrie-X v3."""

from __future__ import annotations

import os
import subprocess
import threading
import time
from typing import Dict, List, Optional

import chess

from engines.mip_solver import solve_mip_exact

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN_DIR = os.path.join(ROOT_DIR, "engines", "bin")
DATA_DIR = os.path.join(ROOT_DIR, "data")

ENGINE_CATALOG = {
    "mip_apex": {
        "id": "mip_apex",
        "name": "MIP-Apex v3 (MIP Exato HiGHS + NNUE)",
        "short_name": "MIP-Apex v3",
        "tagline": "Provas Exatas HiGHS [L, U] + Busca Profunda SCReLU NNUE",
        "description": (
            "Fase 1: Prova vitórias, empates e poda blunders matematicamente via Solver MIP Exato (HiGHS). "
            "Fase 2: Desempata os lances seguros com busca profunda AVX2 SCReLU NNUE restrita apenas aos "
            "lances aprovados pelo MIP (searchmoves)."
        ),
        "type": "mip_apex",
    },
    "titan": {
        "id": "titan",
        "name": "Titan-AB v3 (C++ NNUE · Posicional)",
        "short_name": "Titan-AB v3",
        "tagline": "AVX2 SCReLU NNUE · Lazy-SMP · Dual CorrHist · ProbCut · Bitbase KPK",
        "description": (
            "Feita 100% na mão em C++ com rede neural SCReLU NNUE treinada no nosso pipeline próprio, "
            "TT 256 MB 4-buckets + TT-PV, Continuation History, Singular Extensions, ProbCut, "
            "livro GM embutido e Bitbase KPK retrógrada exata."
        ),
        "type": "uci",
        "binary": os.path.join(BIN_DIR, "titan_ab"),
        "nnue": os.path.join(DATA_DIR, "titan.nnue"),
    },
    "valkyrie": {
        "id": "valkyrie",
        "name": "Valkyrie-X v3 (C++ NNUE · Tática Extrema)",
        "short_name": "Valkyrie-X v3",
        "tagline": "AVX2 SCReLU NNUE · 4-Ply ContHist · Triple CorrHist · Singular/Double Ext",
        "description": (
            "Feita 100% na mão em C++ com SCReLU NNUE treinada por self-play próprio, "
            "4-Ply Continuation History, Triple Correction History, Singular/Double/Negative Extensions, "
            "LMR deeper re-search, avaliação de ameaças, xeques seguros, espaço e KBNK/KPK exatos."
        ),
        "type": "uci",
        "binary": os.path.join(BIN_DIR, "valkyrie_x"),
        "nnue": os.path.join(DATA_DIR, "valkyrie.nnue"),
    },
    "tal": {
        "id": "tal",
        "name": "Tal-Romantic v3 (C++ NNUE · Xadrez Romântico)",
        "short_name": "Tal-Romantic v3",
        "tagline": "Gambitos · Sacrifícios · Caça ao Rei · Anti-Empate · SCReLU NNUE",
        "description": (
            "Inspirada em Mikhail Tal e Paul Morphy (100% C++ na mão): repertório romântico "
            "(Gambito do Rei, Evans, Dinamarquês, Fried Liver, Smith-Morra, Benko, Marshall), "
            "contempt anti-empate, proteção de sacrifícios na zona do rei, tempestade de peões "
            "em roques opostos e busca profunda SCReLU NNUE + 4-Ply ContHist + Singular Ext."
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
        assert self.proc is not None and self.proc.stdin is not None
        self.proc.stdin.write(cmd + "\n")
        self.proc.stdin.flush()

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
            threads_per_engine = max(1, min(12, hw // 2 if hw >= 8 else hw))
        self.threads = threads_per_engine
        self._uci_pool: Dict[str, PersistentUCIEngine] = {}
        self._pool_lock = threading.Lock()

    def _get_uci(self, slot_key: str, engine_id: str) -> PersistentUCIEngine:
        with self._pool_lock:
            key = f"{slot_key}:{engine_id}"
            eng = self._uci_pool.get(key)
            if eng is None:
                meta = ENGINE_CATALOG[engine_id]
                eng = PersistentUCIEngine(meta["binary"], threads=self.threads, nnue_path=meta.get("nnue"))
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

        # 2. MIP-Apex v3: Stage 1 Exact MIP Proof/Pruning -> Stage 2 Deep NNUE Search on MIP-Safe Moves!
        if meta["type"] == "mip_apex":
            t0 = time.monotonic()
            # Give Exact MIP up to 22% of budget (capped at 0.35s) to prove M1/M2/draws & prune M1 blunders
            mip_budget = min(0.35, max(0.06, time_limit_s * 0.22))
            mip_res = solve_mip_exact(
                fen=current_fen,
                time_limit=mip_budget,
                move_history_uci=move_history_uci,
                initial_fen=initial_fen,
            )

            # If MIP mathematically proved the exact outcome (PROVEN_WIN / PROVEN_DRAW / PROVEN_LOSS), return immediately!
            if mip_res["status"] in ("PROVEN_WIN", "PROVEN_DRAW", "PROVEN_LOSS"):
                return {
                    "engine_id": "mip_apex",
                    "engine_name": meta["name"],
                    "engine_type": "mip_apex",
                    "decided_by": "EXACT_MIP_PROOF",
                    **mip_res,
                }

            # Otherwise, restrict deep SCReLU NNUE search STRICTLY to the best-tier MIP-safe moves!
            bounds = mip_res.get("move_bounds", {})
            best_pair = max(bounds.values()) if bounds else [-1, 1]
            safe_moves = [u for u, bnd in bounds.items() if bnd == best_pair]
            if not safe_moves:
                safe_moves = [u for u, bnd in bounds.items() if bnd[1] > -1] or list(bounds.keys())

            remaining = max(0.08, time_limit_s - (time.monotonic() - t0))
            eng = self._get_uci(f"mip_apex_{side_slot}", "valkyrie")
            uci_res = eng.search(
                initial_fen,
                move_history_uci,
                remaining,
                searchmoves=safe_moves if len(safe_moves) < len(bounds) else None,
            )
            pv_san = self._pv_to_san(current_fen, uci_res.get("pv_uci", []))
            total_elapsed = round(time.monotonic() - t0, 4)

            return {
                "engine_id": "mip_apex",
                "engine_name": meta["name"],
                "engine_type": "mip_apex",
                "decided_by": "MIP_PRUNED_NNUE_SEARCH",
                "best_move_uci": uci_res["best_move_uci"] or mip_res["best_move_uci"],
                "status": mip_res["status"],
                "max_depth_completed": mip_res["max_depth_completed"],
                "move_bounds": mip_res["move_bounds"],
                "nodes_last_tree": mip_res.get("nodes_last_tree", 0),
                "mip_pruned_count": len(bounds) - len(safe_moves),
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

        # 3. Hand-Crafted C++ NNUE UCI Engine (Titan-AB v3 or Valkyrie-X v3)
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
