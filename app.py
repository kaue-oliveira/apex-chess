"""Interactive Chess Arena & Personal Trainer Server — ApexChess v5.

Run with:
    ./run.sh
Then open http://127.0.0.1:8765 in your browser.
"""

from __future__ import annotations

import argparse
import atexit
import errno
import io
import json
import mimetypes
import os
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import Any, Dict, List, Optional
from urllib.parse import parse_qs, urlparse

import chess
import chess.pgn

from engines.manager import ENGINE_CATALOG, EngineManager
from trainer.analyzer import analyze_game, detect_opening
from trainer.coach import (
    THEMATIC_DRILLS,
    compute_adaptive_ai_move,
    compute_coach_hint,
    recommend_training_plan,
)
from trainer.db import TrainerDB
from trainer.exercises_extra import generate_infinite_ai_exercise
from trainer.repertoire import OPENING_LINES, RUSH_PUZZLES

ROOT_DIR = os.path.dirname(os.path.abspath(__file__))
STATIC_DIR = os.path.join(ROOT_DIR, "static")

PRESET_POSITIONS = [
    {
        "id": "startpos",
        "name": "Posição Inicial Padrão",
        "fen": chess.STARTING_FEN,
        "note": "Partida completa a partir da posição inicial.",
    },
    {
        "id": "scholars_mate",
        "name": "Mate do Pastor (M1 — Teste MIP)",
        "fen": "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
        "note": "Brancas jogam e dão mate em 1 (Qxf7#). MIP prova em T=1.",
    },
    {
        "id": "mate_in_2",
        "name": "Mate Forçado em 2 (T=3 — Teste MIP)",
        "fen": "6bk/7p/5K2/8/8/8/8/1Q6 w - - 0 1",
        "note": "Múltiplas defesas das Pretas e iscas cooperativas; MIP prova o mate forçado em T=3.",
    },
    {
        "id": "stalemate_draw",
        "name": "Afogamento / Empate Forçado (Teste MIP)",
        "fen": "7k/7P/8/6K1/8/8/8/8 w - - 0 1",
        "note": "Todas as linhas terminam em empate exato (L=0, U=0).",
    },
    {
        "id": "wac001",
        "name": "Sacrifício de Dama (WAC.001)",
        "fen": "2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - 0 1",
        "note": "Brancas jogam 1.Qg6!! forçando mate inevitável.",
    },
    {
        "id": "philidor_smothered",
        "name": "Mate Sufocado em 4 (Philidor)",
        "fen": "r4r1k/6pp/8/6N1/8/1Q6/8/7K w - - 0 1",
        "note": "1.Nf7+ Kg8 2.Nh6+ Kh8 3.Qg8+ Rxg8 4.Nf7#!",
    },
    {
        "id": "kpk_opposition",
        "name": "Final Rei+Peão vs Rei (Bitbase KPK)",
        "fen": "8/3k4/8/8/3PK3/8/8/8 w - - 0 1",
        "note": "Oposição exata: 1.Ke5! ou 1.Kd5! vence; 1.d5?? empata.",
    },
]

TERMINATION_PT = {
    chess.Termination.CHECKMATE: "Xeque-mate",
    chess.Termination.STALEMATE: "Empate por Afogamento",
    chess.Termination.INSUFFICIENT_MATERIAL: "Empate por Material Insuficiente",
    chess.Termination.SEVENTYFIVE_MOVES: "Empate pela Regra dos 75 Lances (FIDE)",
    chess.Termination.FIVEFOLD_REPETITION: "Empate por Repetição Quíntupla (FIDE)",
    chess.Termination.FIFTY_MOVES: "Empate pela Regra dos 50 Lances",
    chess.Termination.THREEFOLD_REPETITION: "Empate por Repetição Tripla",
}


class GameSession:
    """Thread-safe chess game state (no clock limit for human player)."""

    def __init__(self, engine_manager: EngineManager):
        self.engine_manager = engine_manager
        self.lock = threading.Lock()
        self.game_id = 0
        self.initial_fen = chess.STARTING_FEN
        self.board = chess.Board()
        self.mode = "human_white"  # human_white | human_black | ai_vs_ai | human_vs_human
        self.white_player = "human"  # human | mip | titan | valkyrie
        self.black_player = "valkyrie"
        self.white_time = 2.0  # seconds per AI move
        self.black_time = 2.0  # seconds per AI move
        self.ai_target_elo: Optional[int] = None  # None = Full v5 strength (~3100+ ELO)
        self.active_drill_id: Optional[str] = None
        self.moves_uci: List[str] = []
        self.moves_san: List[str] = []
        self.last_ai_info: Optional[Dict[str, Any]] = None
        self.last_eval_white_cp: Optional[int] = 0
        self.last_eval_label: str = "0.00"
        self.ai_thinking = False
        self.started = False

    def new_game(self, cfg: Dict[str, Any]) -> Dict[str, Any]:
        mode = cfg.get("mode", "human_white")
        fen = (cfg.get("fen") or chess.STARTING_FEN).strip()
        try:
            test_board = chess.Board(fen)
            if not test_board.is_valid():
                raise ValueError("Posição FEN inválida (verifique reis e xeque).")
        except Exception as exc:
            raise ValueError(f"FEN inválido: {exc}") from exc

        white_engine = cfg.get("white_engine", "titan")
        black_engine = cfg.get("black_engine", "valkyrie")
        white_time = max(0.1, min(300.0, float(cfg.get("white_time", 2.0))))
        black_time = max(0.1, min(300.0, float(cfg.get("black_time", 2.0))))
        raw_target_elo = cfg.get("ai_target_elo")
        ai_target_elo = None
        if raw_target_elo not in (None, "", 0, "0", "max", "full"):
            ai_target_elo = max(700, min(3200, int(raw_target_elo)))
        drill_id = cfg.get("drill_id") or None

        if mode == "human_white":
            wp, bp = "human", black_engine
        elif mode == "human_black":
            wp, bp = white_engine, "human"
        elif mode == "ai_vs_ai":
            wp, bp = white_engine, black_engine
        elif mode == "human_vs_human":
            wp, bp = "human", "human"
        else:
            raise ValueError(f"Modo desconhecido: {mode}")

        for p in (wp, bp):
            if p != "human" and p not in ENGINE_CATALOG:
                raise ValueError(f"Engine desconhecida: {p}")

        with self.lock:
            self.game_id += 1
            self.initial_fen = fen
            self.board = chess.Board(fen)
            self.mode = mode
            self.white_player = wp
            self.black_player = bp
            self.white_time = white_time
            self.black_time = black_time
            self.ai_target_elo = ai_target_elo
            self.active_drill_id = drill_id
            self.moves_uci = []
            self.moves_san = []
            self.last_ai_info = None
            self.last_eval_white_cp = 0
            self.last_eval_label = "0.00"
            self.ai_thinking = False
            self.started = True

        self.engine_manager.reset_for_new_game()
        return self.snapshot()

    def _current_player(self) -> str:
        return self.white_player if self.board.turn == chess.WHITE else self.black_player

    def _captured_pieces(self) -> Dict[str, List[str]]:
        start_counts = {
            "P": 8, "N": 2, "B": 2, "R": 2, "Q": 1,
            "p": 8, "n": 2, "b": 2, "r": 2, "q": 1,
        }
        cur_counts = {k: 0 for k in start_counts}
        for sq in chess.SQUARES:
            p = self.board.piece_at(sq)
            if p and p.symbol() in cur_counts:
                cur_counts[p.symbol()] += 1
        # Pieces captured by White are missing Black pieces, and vice-versa
        by_white: List[str] = []
        by_black: List[str] = []
        for sym in ["q", "r", "b", "n", "p"]:
            missing = max(0, start_counts[sym] - cur_counts[sym])
            by_white.extend([sym] * missing)
        for sym in ["Q", "R", "B", "N", "P"]:
            missing = max(0, start_counts[sym] - cur_counts[sym])
            by_black.extend([sym] * missing)
        return {"by_white": by_white, "by_black": by_black}

    def _exact_game_over(self) -> Optional[Dict[str, Any]]:
        """Check exact FIDE game termination on the actual board state.

        Unlike python-chess's `outcome(claim_draw=True)` (which prematurely ends
        the game one ply early when a repeating move merely exists), this allows
        players and AIs to freely accept OR decline a repetition, ending in
        Threefold Repetition Draw only once the 3rd occurrence is actually
        reached on the board (`is_repetition(3)`).
        """
        outcome = self.board.outcome(claim_draw=False)
        if outcome is not None:
            if outcome.winner is None:
                winner_text = "Empate (½ - ½)"
            elif outcome.winner == chess.WHITE:
                winner_text = "Vitória das Brancas (1 - 0)"
            else:
                winner_text = "Vitória das Pretas (0 - 1)"
            reason = TERMINATION_PT.get(outcome.termination, str(outcome.termination.name))
            return {
                "result": outcome.result(),
                "winner": "white" if outcome.winner is True else ("black" if outcome.winner is False else "draw"),
                "winner_text": winner_text,
                "reason": reason,
            }
        if self.board.is_repetition(3):
            return {
                "result": "1/2-1/2",
                "winner": "draw",
                "winner_text": "Empate (½ - ½)",
                "reason": "Empate por Repetição Tripla (mesma posição 3 vezes)",
            }
        if self.board.halfmove_clock >= 100:
            return {
                "result": "1/2-1/2",
                "winner": "draw",
                "winner_text": "Empate (½ - ½)",
                "reason": "Empate pela Regra dos 50 Lances",
            }
        return None

    def snapshot(self) -> Dict[str, Any]:
        with self.lock:
            game_over_info = self._exact_game_over()
            is_over = game_over_info is not None

            legal_moves = [m.uci() for m in self.board.legal_moves] if not is_over else []
            check_sq = None
            if self.board.is_check():
                ksq = self.board.king(self.board.turn)
                if ksq is not None:
                    check_sq = chess.square_name(ksq)

            last_move = None
            if self.moves_uci:
                lm = self.moves_uci[-1]
                last_move = {"uci": lm, "from": lm[:2], "to": lm[2:4]}

            return {
                "game_id": self.game_id,
                "started": self.started,
                "mode": self.mode,
                "fen": self.board.fen(),
                "initial_fen": self.initial_fen,
                "turn": "white" if self.board.turn == chess.WHITE else "black",
                "white_player": self.white_player,
                "black_player": self.black_player,
                "white_time": self.white_time,
                "black_time": self.black_time,
                "ai_target_elo": self.ai_target_elo,
                "active_drill_id": self.active_drill_id,
                "opening_name": detect_opening(self.moves_uci) if self.initial_fen == chess.STARTING_FEN else "Posição Personalizada",
                "current_player": self._current_player(),
                "is_ai_turn": (not is_over) and (self._current_player() != "human"),
                "ai_thinking": self.ai_thinking,
                "legal_moves": legal_moves,
                "moves_uci": list(self.moves_uci),
                "moves_san": list(self.moves_san),
                "last_move": last_move,
                "in_check": self.board.is_check(),
                "check_square": check_sq,
                "is_game_over": is_over,
                "game_over": game_over_info,
                "captured": self._captured_pieces(),
                "last_ai_info": self.last_ai_info,
                "eval_white_cp": self.last_eval_white_cp,
                "eval_label": self.last_eval_label,
                "fullmove_number": self.board.fullmove_number,
                "halfmove_clock": self.board.halfmove_clock,
            }

    def apply_human_move(self, uci: str) -> Dict[str, Any]:
        with self.lock:
            if self._exact_game_over() is not None:
                raise ValueError("A partida já terminou.")
            if self._current_player() != "human":
                raise ValueError("Não é a vez do jogador humano.")
            mv = chess.Move.from_uci(uci)
            if mv not in self.board.legal_moves:
                raise ValueError(f"Lance ilegal: {uci}")
            san = self.board.san(mv)
            self.board.push(mv)
            self.moves_uci.append(uci)
            self.moves_san.append(san)
        return self.snapshot()

    def undo(self) -> Dict[str, Any]:
        with self.lock:
            if not self.moves_uci:
                return self.snapshot()
            self.game_id += 1
            # In human vs AI, undo back to human's turn (up to 2 plies)
            steps = 1
            if self.mode in ("human_white", "human_black"):
                human_color = chess.WHITE if self.mode == "human_white" else chess.BLACK
                if self.board.turn == human_color and len(self.moves_uci) >= 2:
                    steps = 2
            for _ in range(min(steps, len(self.moves_uci))):
                self.board.pop()
                self.moves_uci.pop()
                self.moves_san.pop()
            self.last_ai_info = None
            self.ai_thinking = False
        return self.snapshot()

    def compute_and_apply_ai_move(self, expected_game_id: Optional[int] = None) -> Dict[str, Any]:
        with self.lock:
            if expected_game_id is not None and expected_game_id != self.game_id:
                return self.snapshot()
            if self._exact_game_over() is not None:
                return self.snapshot()
            player = self._current_player()
            if player == "human":
                return self.snapshot()
            if self.ai_thinking:
                raise ValueError("IA já está pensando no lance atual.")

            gid = self.game_id
            turn = self.board.turn
            side_slot = "white" if turn == chess.WHITE else "black"
            time_limit = self.white_time if turn == chess.WHITE else self.black_time
            init_fen = self.initial_fen
            cur_fen = self.board.fen()
            hist = list(self.moves_uci)
            target_elo = self.ai_target_elo
            self.ai_thinking = True

        try:
            ai_res = compute_adaptive_ai_move(
                engine_manager=self.engine_manager,
                engine_id=player,
                side_slot=side_slot,
                initial_fen=init_fen,
                current_fen=cur_fen,
                move_history_uci=hist,
                time_limit_s=time_limit,
                target_elo=target_elo,
            )
        finally:
            with self.lock:
                if self.game_id == gid:
                    self.ai_thinking = False

        with self.lock:
            # Ignore stale result if game was reset/undone while engine was thinking
            if self.game_id != gid:
                return self.snapshot()

            best_uci = ai_res.get("best_move_uci")
            if best_uci:
                mv = chess.Move.from_uci(best_uci)
                if mv not in self.board.legal_moves:
                    # Extreme fallback: first legal move
                    mv = next(iter(self.board.legal_moves))
                    best_uci = mv.uci()
                    ai_res["best_move_uci"] = best_uci

                san = self.board.san(mv)
                ai_res["best_move_san"] = san
                ai_res["played_by"] = side_slot
                self.board.push(mv)
                self.moves_uci.append(best_uci)
                self.moves_san.append(san)
                self.last_ai_info = ai_res

                # Update evaluation bar from White's perspective
                if ai_res["engine_type"] == "uci" or (
                    ai_res["engine_type"] == "mip_apex" and ai_res.get("decided_by") != "EXACT_MIP_PROOF"
                ):
                    sign = 1 if turn == chess.WHITE else -1
                    stype = ai_res.get("score_type", "cp")
                    sval = int(ai_res.get("score_value", 0)) * sign
                    if stype == "mate":
                        self.last_eval_white_cp = 10000 if sval > 0 else -10000
                        self.last_eval_label = f"M{abs(sval)}" if sval > 0 else f"-M{abs(sval)}"
                    else:
                        self.last_eval_white_cp = sval
                        self.last_eval_label = f"{sval / 100.0:+.2f}"
                else:
                    # Exact MIP solver bounds -> exact bar
                    st = ai_res.get("status", "TIME_LIMIT_REACHED")
                    sign = 1 if turn == chess.WHITE else -1
                    if st == "PROVEN_WIN":
                        self.last_eval_white_cp = 10000 * sign
                        self.last_eval_label = "VITÓRIA" if sign > 0 else "-VITÓRIA"
                    elif st == "PROVEN_LOSS":
                        self.last_eval_white_cp = -10000 * sign
                        self.last_eval_label = "DERROTA" if sign > 0 else "+VITÓRIA"
                    elif st == "PROVEN_DRAW":
                        self.last_eval_white_cp = 0
                        self.last_eval_label = "EMPATE 0"
                    else:
                        self.last_eval_label = f"T={ai_res.get('max_depth_completed', 0)}"

        return self.snapshot()


ENGINE_MGR: Optional[EngineManager] = None
SESSION: Optional[GameSession] = None
TRAINER_DB: Optional[TrainerDB] = None


class ChessHTTPHandler(BaseHTTPRequestHandler):
    def log_message(self, format: str, *args: Any) -> None:
        # Quiet clean server logging (suppress static asset spam)
        if args and str(args[0]).startswith(("POST ", "GET /api/")):
            super().log_message(format, *args)

    def _send_json(self, payload: Any, status: int = 200):
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _read_json(self) -> Dict[str, Any]:
        length = int(self.headers.get("Content-Length", "0"))
        if length <= 0:
            return {}
        raw = self.rfile.read(length)
        return json.loads(raw.decode("utf-8"))

    def do_GET(self):
        parsed = urlparse(self.path)
        path = parsed.path

        if path == "/api/config":
            engines_public = [
                {k: v for k, v in meta.items() if k not in ("binary", "nnue")}
                for meta in ENGINE_CATALOG.values()
            ]
            self._send_json({
                "engines": engines_public,
                "presets": PRESET_POSITIONS,
            })
            return

        if path == "/api/state":
            assert SESSION is not None
            self._send_json(SESSION.snapshot())
            return

        if path == "/api/trainer/profile":
            assert TRAINER_DB is not None
            prof = TRAINER_DB.get_profile()
            prof["plan"] = recommend_training_plan(prof)
            self._send_json(prof)
            return

        if path == "/api/trainer/games":
            assert TRAINER_DB is not None
            self._send_json({"games": TRAINER_DB.list_games(limit=30)})
            return

        if path == "/api/trainer/game":
            assert TRAINER_DB is not None
            qs = parse_qs(parsed.query)
            gid_str = (qs.get("id") or [""])[0]
            if not gid_str.isdigit():
                self._send_json({"error": "ID de partida inválido"}, status=400)
                return
            g = TRAINER_DB.get_game(int(gid_str))
            if not g:
                self._send_json({"error": "Partida não encontrada"}, status=404)
                return
            self._send_json(g)
            return

        if path == "/api/trainer/puzzles":
            assert TRAINER_DB is not None
            qs = parse_qs(parsed.query)
            inc_all = (qs.get("all") or ["0"])[0] == "1"
            self._send_json({"puzzles": TRAINER_DB.list_puzzles(include_mastered=inc_all, limit=50)})
            return

        if path == "/api/trainer/drills":
            assert TRAINER_DB is not None
            prog = TRAINER_DB.get_drill_progress()
            drills = []
            for d in THEMATIC_DRILLS:
                p = prog.get(d["id"], {})
                drills.append({
                    **d,
                    "attempts": int(p.get("attempts", 0)),
                    "completed": bool(p.get("completed", 0)),
                    "best_moves": int(p.get("best_moves", 0)),
                })
            self._send_json({"drills": drills})
            return

        if path == "/api/trainer/repertoire":
            assert TRAINER_DB is not None
            prog = TRAINER_DB.get_opening_progress()
            lines = []
            for ln in OPENING_LINES:
                p = prog.get(ln["id"], {})
                lines.append({
                    **ln,
                    "attempts": int(p.get("attempts", 0)),
                    "completed": bool(p.get("completed", 0)),
                })
            self._send_json({"lines": lines})
            return

        if path == "/api/trainer/rush_puzzles":
            assert TRAINER_DB is not None
            # Mix curated graduated rush puzzles + user's own extracted mistakes for a personalized Rush!
            user_puz = TRAINER_DB.list_puzzles(include_mastered=False, limit=10)
            combined = list(RUSH_PUZZLES)
            for idx, up in enumerate(user_puz):
                combined.insert(
                    min(len(combined), 4 + idx * 2),
                    {
                        "id": f"user_{up['id']}",
                        "rating": 1350 + min(600, int(up["cp_loss"])),
                        "theme": up["theme"],
                        "fen": up["fen"],
                        "side": up["side_to_move"],
                        "best_uci": up["best_move_uci"],
                        "best_san": up["best_move_san"],
                        "accepted_uci": [up["best_move_uci"]],
                        "note": f"Seu erro anterior ({up['played_move_san']})! {up['explanation']}",
                    },
                )
            self._send_json({"puzzles": combined, "high_score": TRAINER_DB.get_profile()["rush_high_score"]})
            return

        # Serve static files
        if path == "/":
            rel = "index.html"
        else:
            rel = path.lstrip("/")
        full_path = os.path.normpath(os.path.join(STATIC_DIR, rel))
        if not full_path.startswith(STATIC_DIR) or not os.path.isfile(full_path):
            self.send_error(404, "Not Found")
            return

        ctype, _ = mimetypes.guess_type(full_path)
        if not ctype:
            ctype = "application/octet-stream"
        with open(full_path, "rb") as f:
            data = f.read()
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        assert SESSION is not None
        parsed = urlparse(self.path)
        path = parsed.path

        try:
            body = self._read_json()
            if path == "/api/new_game":
                snap = SESSION.new_game(body)
                self._send_json(snap)
            elif path == "/api/human_move":
                uci = body.get("uci", "")
                snap = SESSION.apply_human_move(uci)
                self._send_json(snap)
            elif path == "/api/ai_move":
                gid = body.get("game_id")
                snap = SESSION.compute_and_apply_ai_move(expected_game_id=gid)
                self._send_json(snap)
            elif path == "/api/undo":
                snap = SESSION.undo()
                self._send_json(snap)
            elif path == "/api/trainer/profile":
                assert TRAINER_DB is not None
                prof = TRAINER_DB.update_profile_settings(
                    player_name=body.get("player_name"),
                    target_elo=body.get("target_elo"),
                    estimated_elo=body.get("estimated_elo"),
                )
                prof["plan"] = recommend_training_plan(prof)
                self._send_json(prof)
            elif path == "/api/trainer/reset":
                assert TRAINER_DB is not None
                keep_name = bool(body.get("keep_name", True))
                prof = TRAINER_DB.reset_profile(keep_name=keep_name)
                prof["plan"] = recommend_training_plan(prof)
                self._send_json(prof)
            elif path == "/api/trainer/generate_puzzle":
                assert ENGINE_MGR is not None
                theme = str(body.get("theme") or "any")
                pz = generate_infinite_ai_exercise(ENGINE_MGR, theme_filter=theme)
                self._send_json({"puzzle": pz})
            elif path == "/api/trainer/hint":
                assert ENGINE_MGR is not None
                snap = SESSION.snapshot()
                fen = body.get("fen") or snap["fen"]
                init_fen = body.get("initial_fen") or (snap["initial_fen"] if not body.get("fen") else fen)
                hist = body.get("moves_uci") if "moves_uci" in body else (snap["moves_uci"] if not body.get("fen") else [])
                level = int(body.get("level", 1))
                hint = compute_coach_hint(ENGINE_MGR, init_fen, fen, hist, level=level)
                self._send_json(hint)
            elif path == "/api/trainer/analyze":
                assert ENGINE_MGR is not None and TRAINER_DB is not None
                snap = SESSION.snapshot()
                init_fen = body.get("initial_fen") or snap["initial_fen"]
                moves_uci = body.get("moves_uci") if "moves_uci" in body else snap["moves_uci"]
                if not moves_uci:
                    raise ValueError("Nenhuma jogada para analisar ainda.")
                mode = body.get("mode") or snap["mode"]
                user_color = body.get("user_color")
                if not user_color:
                    if mode == "human_white":
                        user_color = "white"
                    elif mode == "human_black":
                        user_color = "black"
                    else:
                        user_color = "both"

                save_to_db = bool(body.get("save", True))
                report = analyze_game(ENGINE_MGR, init_fen, moves_uci, user_color=user_color, time_per_ply_s=0.12)

                game_id = None
                if save_to_db:
                    opp_id = snap["black_player"] if user_color == "white" else snap["white_player"]
                    opp_name = ENGINE_CATALOG.get(opp_id, {}).get("short_name", opp_id)
                    opp_elo = snap["ai_target_elo"] or (3050 if opp_id in ("valkyrie", "mip_apex") else (3000 if opp_id == "titan" else 2920))
                    go_info = snap.get("game_over") or {}
                    res_str = body.get("result") or go_info.get("result") or "*"
                    term_str = body.get("termination") or go_info.get("reason") or "Análise em andamento"
                    game_id = TRAINER_DB.record_analyzed_game(
                        mode=mode,
                        user_color=user_color,
                        opponent_id=opp_id,
                        opponent_name=opp_name,
                        opponent_elo=int(opp_elo),
                        result=res_str,
                        termination=term_str,
                        opening_name=report["opening_name"],
                        initial_fen=init_fen,
                        moves_uci=moves_uci,
                        moves_san=[m["san"] for m in report["moves"]],
                        summary=report["summary"],
                        move_analyses=report["moves"],
                        extracted_puzzles=report["extracted_puzzles"],
                    )
                prof = TRAINER_DB.get_profile()
                prof["plan"] = recommend_training_plan(prof)
                self._send_json({
                    "game_id": game_id,
                    "opening_name": report["opening_name"],
                    "summary": report["summary"],
                    "moves": report["moves"],
                    "initial_fen": init_fen,
                    "profile": prof,
                })
            elif path == "/api/trainer/import_pgn":
                assert ENGINE_MGR is not None and TRAINER_DB is not None
                pgn_text = str(body.get("pgn") or "").strip()
                if not pgn_text:
                    raise ValueError("Cole um PGN válido para analisar.")
                game_obj = chess.pgn.read_game(io.StringIO(pgn_text))
                if game_obj is None:
                    raise ValueError("Não foi possível interpretar o PGN enviado.")
                init_fen = game_obj.board().fen()
                moves_uci = [m.uci() for m in game_obj.mainline_moves()]
                if not moves_uci:
                    raise ValueError("O PGN não contém lances.")
                user_color = body.get("user_color") or "white"
                if user_color not in ("white", "black", "both"):
                    user_color = "white"
                report = analyze_game(ENGINE_MGR, init_fen, moves_uci, user_color=user_color, time_per_ply_s=0.12)
                hdr = game_obj.headers
                res_str = hdr.get("Result", "*")
                opp_name = hdr.get("Black" if user_color == "white" else "White", "PGN Importado")
                game_id = TRAINER_DB.record_analyzed_game(
                    mode="pgn_import",
                    user_color=user_color,
                    opponent_id="pgn",
                    opponent_name=opp_name[:32],
                    opponent_elo=int(TRAINER_DB.get_profile()["estimated_elo"]),
                    result=res_str,
                    termination="Partida PGN Importada",
                    opening_name=report["opening_name"],
                    initial_fen=init_fen,
                    moves_uci=moves_uci,
                    moves_san=[m["san"] for m in report["moves"]],
                    summary=report["summary"],
                    move_analyses=report["moves"],
                    extracted_puzzles=report["extracted_puzzles"],
                )
                prof = TRAINER_DB.get_profile()
                prof["plan"] = recommend_training_plan(prof)
                self._send_json({
                    "game_id": game_id,
                    "opening_name": report["opening_name"],
                    "summary": report["summary"],
                    "moves": report["moves"],
                    "initial_fen": init_fen,
                    "profile": prof,
                })
            elif path == "/api/trainer/puzzle_attempt":
                assert TRAINER_DB is not None
                pid = int(body.get("puzzle_id", 0))
                solved = bool(body.get("solved", False))
                updated = TRAINER_DB.record_puzzle_attempt(pid, solved)
                if not updated:
                    raise ValueError("Puzzle não encontrado.")
                prof = TRAINER_DB.get_profile()
                prof["plan"] = recommend_training_plan(prof)
                self._send_json({"puzzle": updated, "profile": prof})
            elif path == "/api/trainer/drill_complete":
                assert TRAINER_DB is not None
                did = str(body.get("drill_id", ""))
                cat = str(body.get("category", "tactics"))
                completed = bool(body.get("completed", True))
                moves_taken = int(body.get("moves_taken", 1))
                prof = TRAINER_DB.record_drill_result(did, cat, completed, moves_taken)
                prof["plan"] = recommend_training_plan(prof)
                self._send_json({"profile": prof})
            elif path == "/api/trainer/repertoire_complete":
                assert TRAINER_DB is not None
                lid = str(body.get("line_id", ""))
                prof = TRAINER_DB.record_opening_complete(lid)
                prof["plan"] = recommend_training_plan(prof)
                self._send_json({"profile": prof})
            elif path == "/api/trainer/rush_score":
                assert TRAINER_DB is not None
                sc = int(body.get("score", 0))
                prof = TRAINER_DB.record_rush_score(sc)
                prof["plan"] = recommend_training_plan(prof)
                self._send_json({"profile": prof})
            elif path == "/api/trainer/lab_eval":
                assert ENGINE_MGR is not None
                fen = str(body.get("fen") or chess.STARTING_FEN).strip()
                b = chess.Board(fen)
                if not b.is_valid():
                    raise ValueError("Posição FEN inválida.")
                engine_id = str(body.get("engine_id") or "valkyrie")
                if engine_id not in ENGINE_CATALOG:
                    engine_id = "valkyrie"
                budget = max(0.15, min(10.0, float(body.get("time_limit", 1.0))))
                res = ENGINE_MGR.compute_move(engine_id, "lab", fen, fen, [], budget)
                best_uci = res.get("best_move_uci")
                best_san = ""
                if best_uci:
                    mv = chess.Move.from_uci(best_uci)
                    if mv in b.legal_moves:
                        best_san = b.san(mv)
                res["best_move_san"] = best_san
                res["fen"] = fen
                self._send_json(res)
            else:
                self._send_json({"error": "Endpoint não encontrado"}, status=404)
        except ValueError as exc:
            self._send_json({"error": str(exc)}, status=400)
        except Exception as exc:
            self._send_json({"error": f"Erro interno: {exc}"}, status=500)


class ReusableThreadingHTTPServer(ThreadingHTTPServer):
    allow_reuse_address = True


def _bind_server_auto_port(host: str, start_port: int) -> ReusableThreadingHTTPServer:
    """Bind to `start_port`, automatically falling back to the next free port if busy."""
    if start_port == 0:
        return ReusableThreadingHTTPServer((host, 0), ChessHTTPHandler)
    for port in range(start_port, start_port + 50):
        try:
            return ReusableThreadingHTTPServer((host, port), ChessHTTPHandler)
        except OSError as exc:
            if exc.errno != errno.EADDRINUSE:
                raise
    return ReusableThreadingHTTPServer((host, 0), ChessHTTPHandler)


def main():
    global ENGINE_MGR, SESSION, TRAINER_DB
    parser = argparse.ArgumentParser(description="ApexChess v5 — Arena & Plataforma de Treino Pessoal")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765, help="Porta inicial (muda automaticamente se já estiver em uso)")
    parser.add_argument("--threads", type=int, default=None, help="Threads por engine C++ (padrão: auto-detectado)")
    parser.add_argument("--no-browser", action="store_true", help="Não abrir navegador automaticamente")
    args = parser.parse_args()

    ENGINE_MGR = EngineManager(threads_per_engine=args.threads)
    SESSION = GameSession(ENGINE_MGR)
    TRAINER_DB = TrainerDB()
    atexit.register(ENGINE_MGR.close_all)

    server = _bind_server_auto_port(args.host, args.port)
    actual_port = server.server_address[1]
    url = f"http://{args.host}:{actual_port}"
    print(f"\n==============================================================")
    print(f"  APEXCHESS v5 — ARENA & TREINADOR PESSOAL (NNUE-768 + MIP)")
    if actual_port != args.port and args.port != 0:
        print(f"  Porta {args.port} ocupada -> usando porta livre: {actual_port}")
    print(f"  Servidor rodando em: {url}")
    print(f"  Threads C++ Lazy-SMP: {ENGINE_MGR.threads} (auto-adaptável)")
    print(f"  Banco de Treino Local: {TRAINER_DB.db_path}")
    print(f"  Pressione Ctrl+C para encerrar.")
    print(f"==============================================================\n", flush=True)

    if not args.no_browser:
        threading.Timer(0.6, lambda: webbrowser.open(url)).start()

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nEncerrando servidor e engines...")
    finally:
        server.server_close()
        ENGINE_MGR.close_all()


if __name__ == "__main__":
    main()
