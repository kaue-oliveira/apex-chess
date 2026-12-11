"""Portable SQLite persistence for ApexChess Trainer (Profile, Radar Skills, Games, Auto-Puzzles, Drills)."""

from __future__ import annotations

import json
import math
import os
import sqlite3
import threading
import time
from typing import Any, Dict, List, Optional

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_DB_PATH = os.path.join(ROOT_DIR, "data", "trainer.db")

RADAR_AXES = [
    ("opening", "Abertura", "Desenvolvimento, centro e segurança inicial"),
    ("tactics", "Tática", "Cálculo, golpes táticos, garfos e mates"),
    ("strategy", "Estratégia", "Planos de meio-jogo, atividade e estrutura"),
    ("endgame", "Finais", "Técnica de conversão, oposição e precisão"),
    ("defense", "Defesa", "Resiliência sob pressão e segurança do rei"),
]


class TrainerDB:
    """Thread-safe local SQLite store inside data/trainer.db (100% portable across computers)."""

    def __init__(self, db_path: str = DEFAULT_DB_PATH):
        self.db_path = db_path
        os.makedirs(os.path.dirname(self.db_path), exist_ok=True)
        self._lock = threading.Lock()
        self._init_schema()

    def _connect(self) -> sqlite3.Connection:
        conn = sqlite3.connect(self.db_path, check_same_thread=False)
        conn.row_factory = sqlite3.Row
        return conn

    def _init_schema(self):
        with self._lock, self._connect() as conn:
            conn.executescript(
                """
                CREATE TABLE IF NOT EXISTS profile (
                    id INTEGER PRIMARY KEY CHECK (id = 1),
                    player_name TEXT NOT NULL DEFAULT 'Jogador',
                    estimated_elo REAL NOT NULL DEFAULT 1200.0,
                    elo_calibrated INTEGER NOT NULL DEFAULT 0,
                    target_elo INTEGER NOT NULL DEFAULT 1800,
                    games_played INTEGER NOT NULL DEFAULT 0,
                    games_won INTEGER NOT NULL DEFAULT 0,
                    games_drawn INTEGER NOT NULL DEFAULT 0,
                    games_lost INTEGER NOT NULL DEFAULT 0,
                    puzzles_solved INTEGER NOT NULL DEFAULT 0,
                    drills_completed INTEGER NOT NULL DEFAULT 0,
                    score_opening REAL NOT NULL DEFAULT 50.0,
                    score_tactics REAL NOT NULL DEFAULT 50.0,
                    score_strategy REAL NOT NULL DEFAULT 50.0,
                    score_endgame REAL NOT NULL DEFAULT 50.0,
                    score_defense REAL NOT NULL DEFAULT 50.0,
                    score_precision REAL NOT NULL DEFAULT 50.0,
                    elo_history_json TEXT NOT NULL DEFAULT '[]',
                    rush_high_score INTEGER NOT NULL DEFAULT 0,
                    streak_days INTEGER NOT NULL DEFAULT 1,
                    last_active_day TEXT NOT NULL DEFAULT '',
                    updated_at REAL NOT NULL DEFAULT 0
                );

                INSERT OR IGNORE INTO profile (id, updated_at) VALUES (1, strftime('%s','now'));

                CREATE TABLE IF NOT EXISTS opening_progress (
                    line_id TEXT PRIMARY KEY,
                    attempts INTEGER NOT NULL DEFAULT 0,
                    completed INTEGER NOT NULL DEFAULT 0,
                    last_played_at REAL NOT NULL DEFAULT 0
                );

                CREATE TABLE IF NOT EXISTS games (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    created_at REAL NOT NULL,
                    mode TEXT NOT NULL,
                    user_color TEXT NOT NULL,
                    opponent_id TEXT NOT NULL,
                    opponent_name TEXT NOT NULL,
                    opponent_elo INTEGER NOT NULL DEFAULT 0,
                    result TEXT NOT NULL,
                    termination TEXT NOT NULL,
                    opening_name TEXT NOT NULL DEFAULT 'Abertura Livre',
                    initial_fen TEXT NOT NULL,
                    moves_uci_json TEXT NOT NULL,
                    moves_san_json TEXT NOT NULL,
                    accuracy_pct REAL,
                    acpl REAL,
                    brilliants INTEGER NOT NULL DEFAULT 0,
                    excellents INTEGER NOT NULL DEFAULT 0,
                    goods INTEGER NOT NULL DEFAULT 0,
                    inaccuracies INTEGER NOT NULL DEFAULT 0,
                    mistakes INTEGER NOT NULL DEFAULT 0,
                    blunders INTEGER NOT NULL DEFAULT 0,
                    phase_scores_json TEXT NOT NULL DEFAULT '{}',
                    weaknesses_json TEXT NOT NULL DEFAULT '[]',
                    analysis_json TEXT NOT NULL DEFAULT '[]'
                );

                CREATE TABLE IF NOT EXISTS puzzles (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    created_at REAL NOT NULL,
                    source_game_id INTEGER,
                    fen TEXT NOT NULL,
                    side_to_move TEXT NOT NULL,
                    best_move_uci TEXT NOT NULL,
                    best_move_san TEXT NOT NULL,
                    played_move_uci TEXT NOT NULL,
                    played_move_san TEXT NOT NULL,
                    cp_loss INTEGER NOT NULL,
                    theme TEXT NOT NULL,
                    explanation TEXT NOT NULL,
                    attempts INTEGER NOT NULL DEFAULT 0,
                    solved_count INTEGER NOT NULL DEFAULT 0,
                    mastered INTEGER NOT NULL DEFAULT 0,
                    next_review_at REAL NOT NULL DEFAULT 0
                );

                CREATE TABLE IF NOT EXISTS drill_progress (
                    drill_id TEXT PRIMARY KEY,
                    category TEXT NOT NULL,
                    attempts INTEGER NOT NULL DEFAULT 0,
                    completed INTEGER NOT NULL DEFAULT 0,
                    best_moves INTEGER NOT NULL DEFAULT 0,
                    last_played_at REAL NOT NULL DEFAULT 0
                );
                """
            )
            # Safe forward migration if DB already existed before new columns
            cols = {r[1] for r in conn.execute("PRAGMA table_info(profile)").fetchall()}
            if "rush_high_score" not in cols:
                conn.execute("ALTER TABLE profile ADD COLUMN rush_high_score INTEGER NOT NULL DEFAULT 0")
            if "streak_days" not in cols:
                conn.execute("ALTER TABLE profile ADD COLUMN streak_days INTEGER NOT NULL DEFAULT 1")
            if "last_active_day" not in cols:
                conn.execute("ALTER TABLE profile ADD COLUMN last_active_day TEXT NOT NULL DEFAULT ''")
            if "elo_calibrated" not in cols:
                conn.execute("ALTER TABLE profile ADD COLUMN elo_calibrated INTEGER NOT NULL DEFAULT 0")
                conn.execute("UPDATE profile SET elo_calibrated = 1 WHERE games_played > 0")

    def get_profile(self) -> Dict[str, Any]:
        with self._lock, self._connect() as conn:
            row = conn.execute("SELECT * FROM profile WHERE id = 1").fetchone()
            pending_puzzles = conn.execute("SELECT COUNT(*) FROM puzzles WHERE mastered = 0").fetchone()[0]
            total_puzzles = conn.execute("SELECT COUNT(*) FROM puzzles").fetchone()[0]
            drills_done = conn.execute("SELECT COUNT(*) FROM drill_progress WHERE completed = 1").fetchone()[0]
            openings_done = conn.execute("SELECT COUNT(*) FROM opening_progress WHERE completed = 1").fetchone()[0]
            opening_rows = conn.execute(
                """
                SELECT opening_name, COUNT(*) as cnt,
                       AVG(accuracy_pct) as avg_acc,
                       SUM(CASE WHEN (result='1-0' AND user_color='white') OR (result='0-1' AND user_color='black') THEN 1 ELSE 0 END) as wins,
                       SUM(CASE WHEN result='1/2-1/2' THEN 1 ELSE 0 END) as draws
                FROM games
                WHERE user_color IN ('white', 'black')
                GROUP BY opening_name
                ORDER BY cnt DESC LIMIT 8
                """
            ).fetchall()

        p = dict(row)
        radar = [
            {"key": k, "label": lbl, "desc": desc, "value": round(float(p[f"score_{k}"]), 1)}
            for k, lbl, desc in RADAR_AXES
        ]
        weakest = min(radar, key=lambda x: x["value"])
        strongest = max(radar, key=lambda x: x["value"])
        try:
            elo_hist = json.loads(p.get("elo_history_json") or "[]")
        except Exception:
            elo_hist = []

        opening_stats = [
            {
                "opening_name": r["opening_name"],
                "games": int(r["cnt"]),
                "avg_accuracy": round(float(r["avg_acc"] or 0.0), 1),
                "wins": int(r["wins"] or 0),
                "draws": int(r["draws"] or 0),
                "losses": int(r["cnt"]) - int(r["wins"] or 0) - int(r["draws"] or 0),
            }
            for r in opening_rows
        ]

        missions = [
            {"id": "m_game", "label": "Analisar pelo menos 1 partida completa", "done": int(p["games_played"]) >= 1},
            {"id": "m_puz", "label": "Corrigir 3 erros da fila de revisão", "done": int(p["puzzles_solved"]) >= 3},
            {"id": "m_drill", "label": f"Concluir 1 treino de {weakest['label']}", "done": int(drills_done) >= 1},
            {"id": "m_rep", "label": "Dominar 1 linha no Repertório de Aberturas", "done": int(openings_done) >= 1},
            {"id": "m_rush", "label": "Fazer 5+ pontos no Puzzle Rush", "done": int(p.get("rush_high_score") or 0) >= 5},
        ]

        calibrated = bool(p.get("elo_calibrated") or int(p["games_played"]) > 0)
        return {
            "player_name": p["player_name"],
            "estimated_elo": int(round(p["estimated_elo"])) if calibrated else None,
            "elo_calibrated": calibrated,
            "target_elo": int(p["target_elo"]),
            "games_played": int(p["games_played"]),
            "games_won": int(p["games_won"]),
            "games_drawn": int(p["games_drawn"]),
            "games_lost": int(p["games_lost"]),
            "puzzles_solved": int(p["puzzles_solved"]),
            "pending_puzzles": int(pending_puzzles),
            "total_puzzles": int(total_puzzles),
            "drills_completed": int(drills_done),
            "openings_completed": int(openings_done),
            "rush_high_score": int(p.get("rush_high_score") or 0),
            "streak_days": int(p.get("streak_days") or 1),
            "precision_score": round(float(p["score_precision"]), 1),
            "radar": radar,
            "weakest_axis": weakest,
            "strongest_axis": strongest,
            "elo_history": elo_hist[-30:],
            "opening_stats": opening_stats,
            "missions": missions,
        }

    def update_profile_settings(self, player_name: Optional[str] = None, target_elo: Optional[int] = None, estimated_elo: Optional[int] = None) -> Dict[str, Any]:
        with self._lock, self._connect() as conn:
            if player_name is not None and player_name.strip():
                conn.execute("UPDATE profile SET player_name = ?, updated_at = ? WHERE id = 1", (player_name.strip()[:32], time.time()))
            if target_elo is not None:
                te = max(800, min(3200, int(target_elo)))
                conn.execute("UPDATE profile SET target_elo = ?, updated_at = ? WHERE id = 1", (te, time.time()))
            if estimated_elo is not None:
                ee = max(500, min(3000, int(estimated_elo)))
                conn.execute("UPDATE profile SET estimated_elo = ?, elo_calibrated = 1, updated_at = ? WHERE id = 1", (float(ee), time.time()))
        return self.get_profile()

    def record_analyzed_game(
        self,
        *,
        mode: str,
        user_color: str,
        opponent_id: str,
        opponent_name: str,
        opponent_elo: int,
        result: str,
        termination: str,
        opening_name: str,
        initial_fen: str,
        moves_uci: List[str],
        moves_san: List[str],
        summary: Dict[str, Any],
        move_analyses: List[Dict[str, Any]],
        extracted_puzzles: List[Dict[str, Any]],
    ) -> int:
        now = time.time()
        with self._lock, self._connect() as conn:
            cur = conn.execute(
                """
                INSERT INTO games (
                    created_at, mode, user_color, opponent_id, opponent_name, opponent_elo,
                    result, termination, opening_name, initial_fen, moves_uci_json, moves_san_json,
                    accuracy_pct, acpl, brilliants, excellents, goods, inaccuracies, mistakes, blunders,
                    phase_scores_json, weaknesses_json, analysis_json
                ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                """,
                (
                    now,
                    mode,
                    user_color,
                    opponent_id,
                    opponent_name,
                    int(opponent_elo),
                    result,
                    termination,
                    opening_name,
                    initial_fen,
                    json.dumps(moves_uci),
                    json.dumps(moves_san),
                    summary["accuracy_pct"],
                    summary["acpl"],
                    summary["counts"]["brilliant"],
                    summary["counts"]["excellent"],
                    summary["counts"]["good"],
                    summary["counts"]["inaccuracy"],
                    summary["counts"]["mistake"],
                    summary["counts"]["blunder"],
                    json.dumps(summary["phase_scores"]),
                    json.dumps(summary["weaknesses"]),
                    json.dumps(move_analyses),
                ),
            )
            game_id = int(cur.lastrowid)

            # Insert auto-extracted puzzles (deduplicate by FEN)
            for pz in extracted_puzzles:
                exists = conn.execute("SELECT id FROM puzzles WHERE fen = ? AND mastered = 0", (pz["fen"],)).fetchone()
                if not exists:
                    conn.execute(
                        """
                        INSERT INTO puzzles (
                            created_at, source_game_id, fen, side_to_move,
                            best_move_uci, best_move_san, played_move_uci, played_move_san,
                            cp_loss, theme, explanation, next_review_at
                        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                        """,
                        (
                            now,
                            game_id,
                            pz["fen"],
                            pz["side_to_move"],
                            pz["best_move_uci"],
                            pz["best_move_san"],
                            pz["played_move_uci"],
                            pz["played_move_san"],
                            int(pz["cp_loss"]),
                            pz["theme"],
                            pz["explanation"],
                            now,
                        ),
                    )

            # Update player profile ELO + 5-axis radar (only if human actually played!)
            if user_color in ("white", "black"):
                row = dict(conn.execute("SELECT * FROM profile WHERE id = 1").fetchone())
                cur_elo = float(row["estimated_elo"])
                calibrated = bool(row.get("elo_calibrated") or int(row["games_played"]) > 0)
                played = int(row["games_played"])
                won = int(row["games_won"])
                drawn = int(row["games_drawn"])
                lost = int(row["games_lost"])

                user_score = 0.5
                if (result == "1-0" and user_color == "white") or (result == "0-1" and user_color == "black"):
                    user_score = 1.0
                    won += 1
                elif result == "1/2-1/2":
                    user_score = 0.5
                    drawn += 1
                else:
                    user_score = 0.0
                    lost += 1

                # Estimate realistic performance ELO from weighted accuracy + ACPL + blunder rate + result
                acc = max(0.0, min(100.0, float(summary["accuracy_pct"])))
                acpl = max(0.0, float(summary.get("acpl") or 0.0))
                cnts = summary.get("counts") or {}
                user_moves = max(1, sum(int(v) for v in cnts.values()))
                blunders = int(cnts.get("blunder") or 0)
                mistakes = int(cnts.get("mistake") or 0)

                if acc <= 50.0:
                    acc_elo = 350.0 + (acc / 50.0) * 550.0          # 350..900
                elif acc <= 85.0:
                    acc_elo = 900.0 + ((acc - 50.0) / 35.0) * 950.0  # 900..1850
                else:
                    acc_elo = 1850.0 + ((acc - 85.0) / 15.0) * 700.0 # 1850..2550

                acpl_elo = max(350.0, min(2600.0, 2700.0 - 440.0 * math.log(max(8.0, acpl) / 6.0)))
                skill_elo = 0.60 * acc_elo + 0.40 * acpl_elo

                # Penalize high blunder/mistake rate and quick checkmate losses
                err_rate = (blunders + 0.4 * mistakes) / user_moves
                skill_elo -= min(380.0, err_rate * 520.0)
                if user_score == 0.0 and user_moves <= 12:
                    skill_elo = min(skill_elo, 450.0 + user_moves * 50.0)

                opp = float(opponent_elo) if opponent_elo > 0 else skill_elo
                if user_score == 1.0:
                    perf_elo = min(skill_elo + 350.0, max(skill_elo + 60.0, 0.65 * (skill_elo + 90.0) + 0.35 * (opp + 200.0)))
                elif user_score == 0.5:
                    perf_elo = 0.75 * skill_elo + 0.25 * min(opp, skill_elo + 250.0)
                else:
                    # Losing to a 3050 engine NEVER inflates ELO above actual move quality!
                    perf_elo = min(skill_elo - 40.0, 0.75 * (skill_elo - 40.0) + 0.25 * (opp - 120.0))
                perf_elo = max(400.0, min(2850.0, perf_elo))

                if not calibrated:
                    # First calibration game: directly adopt performance ELO (no fake 1200 anchor!)
                    new_elo = perf_elo
                elif played < 4:
                    # Provisional placement games: converge quickly toward true strength
                    new_elo = max(500.0, min(3000.0, 0.55 * cur_elo + 0.45 * perf_elo))
                else:
                    delta = max(-60.0, min(60.0, 0.22 * (perf_elo - cur_elo)))
                    new_elo = max(500.0, min(3000.0, cur_elo + delta))

                # Blend radar scores via EMA (faster adaptation on first calibration game!)
                alpha = 0.70 if played == 0 else (0.45 if played < 5 else 0.25)
                ps = summary["phase_scores"]
                new_scores = {}
                for axis in ("opening", "tactics", "strategy", "endgame", "defense"):
                    old_v = float(row[f"score_{axis}"])
                    obs_v = ps.get(axis)
                    if obs_v is not None:
                        new_scores[axis] = max(5.0, min(99.0, (1.0 - alpha) * old_v + alpha * float(obs_v)))
                    else:
                        new_scores[axis] = old_v
                new_prec = max(5.0, min(99.0, (1.0 - alpha) * float(row["score_precision"]) + alpha * float(summary["accuracy_pct"])))

                try:
                    hist = json.loads(row.get("elo_history_json") or "[]")
                except Exception:
                    hist = []
                hist.append({"t": int(now), "elo": int(round(new_elo)), "acc": round(summary["accuracy_pct"], 1)})
                hist = hist[-50:]

                conn.execute(
                    """
                    UPDATE profile SET
                        estimated_elo = ?, elo_calibrated = 1, games_played = ?, games_won = ?, games_drawn = ?, games_lost = ?,
                        score_opening = ?, score_tactics = ?, score_strategy = ?, score_endgame = ?,
                        score_defense = ?, score_precision = ?, elo_history_json = ?, updated_at = ?
                    WHERE id = 1
                    """,
                    (
                        new_elo,
                        played + 1,
                        won,
                        drawn,
                        lost,
                        new_scores["opening"],
                        new_scores["tactics"],
                        new_scores["strategy"],
                        new_scores["endgame"],
                        new_scores["defense"],
                        new_prec,
                        json.dumps(hist),
                        now,
                    ),
                )
        return game_id

    def list_games(self, limit: int = 30) -> List[Dict[str, Any]]:
        with self._lock, self._connect() as conn:
            rows = conn.execute(
                """
                SELECT id, created_at, mode, user_color, opponent_id, opponent_name, opponent_elo,
                       result, termination, opening_name, accuracy_pct, acpl,
                       brilliants, excellents, goods, inaccuracies, mistakes, blunders,
                       phase_scores_json, weaknesses_json, moves_san_json
                FROM games ORDER BY created_at DESC LIMIT ?
                """,
                (limit,),
            ).fetchall()
        out = []
        for r in rows:
            d = dict(r)
            d["move_count"] = len(json.loads(d.pop("moves_san_json") or "[]"))
            d["phase_scores"] = json.loads(d.pop("phase_scores_json") or "{}")
            d["weaknesses"] = json.loads(d.pop("weaknesses_json") or "[]")
            out.append(d)
        return out

    def get_game(self, game_id: int) -> Optional[Dict[str, Any]]:
        with self._lock, self._connect() as conn:
            row = conn.execute("SELECT * FROM games WHERE id = ?", (game_id,)).fetchone()
        if not row:
            return None
        d = dict(row)
        d["moves_uci"] = json.loads(d.pop("moves_uci_json") or "[]")
        d["moves_san"] = json.loads(d.pop("moves_san_json") or "[]")
        d["phase_scores"] = json.loads(d.pop("phase_scores_json") or "{}")
        d["weaknesses"] = json.loads(d.pop("weaknesses_json") or "[]")
        d["analysis"] = json.loads(d.pop("analysis_json") or "[]")
        return d

    def list_puzzles(self, include_mastered: bool = False, limit: int = 40) -> List[Dict[str, Any]]:
        with self._lock, self._connect() as conn:
            if include_mastered:
                rows = conn.execute(
                    "SELECT * FROM puzzles ORDER BY mastered ASC, cp_loss DESC, created_at DESC LIMIT ?",
                    (limit,),
                ).fetchall()
            else:
                rows = conn.execute(
                    "SELECT * FROM puzzles WHERE mastered = 0 ORDER BY next_review_at ASC, cp_loss DESC LIMIT ?",
                    (limit,),
                ).fetchall()
        return [dict(r) for r in rows]

    def record_puzzle_attempt(self, puzzle_id: int, solved: bool) -> Optional[Dict[str, Any]]:
        now = time.time()
        with self._lock, self._connect() as conn:
            row = conn.execute("SELECT * FROM puzzles WHERE id = ?", (puzzle_id,)).fetchone()
            if not row:
                return None
            p = dict(row)
            attempts = int(p["attempts"]) + 1
            solved_count = int(p["solved_count"]) + (1 if solved else 0)
            mastered = 1 if solved_count >= 2 or (solved and attempts == 1) else 0
            next_review = now + (86400.0 * (2 ** solved_count) if solved else 300.0)
            conn.execute(
                "UPDATE puzzles SET attempts = ?, solved_count = ?, mastered = ?, next_review_at = ? WHERE id = ?",
                (attempts, solved_count, mastered, next_review, puzzle_id),
            )
            if solved:
                # Reward Tactics/theme radar gently on puzzle mastery!
                theme_col = {
                    "opening": "score_opening",
                    "tactics": "score_tactics",
                    "strategy": "score_strategy",
                    "endgame": "score_endgame",
                    "defense": "score_defense",
                }.get(p["theme"], "score_tactics")
                conn.execute(
                    f"UPDATE profile SET puzzles_solved = puzzles_solved + 1, "
                    f"{theme_col} = MIN(99.0, {theme_col} + 0.8), updated_at = ? WHERE id = 1",
                    (now,),
                )
            updated = conn.execute("SELECT * FROM puzzles WHERE id = ?", (puzzle_id,)).fetchone()
        return dict(updated) if updated else None

    def get_drill_progress(self) -> Dict[str, Dict[str, Any]]:
        with self._lock, self._connect() as conn:
            rows = conn.execute("SELECT * FROM drill_progress").fetchall()
        return {r["drill_id"]: dict(r) for r in rows}

    def record_drill_result(self, drill_id: str, category: str, completed: bool, moves_taken: int) -> Dict[str, Any]:
        now = time.time()
        with self._lock, self._connect() as conn:
            row = conn.execute("SELECT * FROM drill_progress WHERE drill_id = ?", (drill_id,)).fetchone()
            if row:
                attempts = int(row["attempts"]) + 1
                was_done = int(row["completed"])
                is_done = 1 if (was_done or completed) else 0
                best_m = int(row["best_moves"])
                if completed and (best_m == 0 or moves_taken < best_m):
                    best_m = moves_taken
                conn.execute(
                    "UPDATE drill_progress SET attempts = ?, completed = ?, best_moves = ?, last_played_at = ? WHERE drill_id = ?",
                    (attempts, is_done, best_m, now, drill_id),
                )
            else:
                was_done = 0
                conn.execute(
                    "INSERT INTO drill_progress (drill_id, category, attempts, completed, best_moves, last_played_at) VALUES (?, ?, 1, ?, ?, ?)",
                    (drill_id, category, 1 if completed else 0, moves_taken if completed else 0, now),
                )
            if completed:
                col = {
                    "opening": "score_opening",
                    "tactics": "score_tactics",
                    "strategy": "score_strategy",
                    "endgame": "score_endgame",
                    "defense": "score_defense",
                }.get(category, "score_tactics")
                bump = 2.5 if not was_done else 0.7
                conn.execute(
                    f"UPDATE profile SET {col} = MIN(99.0, {col} + ?), updated_at = ? WHERE id = 1",
                    (bump, now),
                )
        return self.get_profile()

    def get_opening_progress(self) -> Dict[str, Dict[str, Any]]:
        with self._lock, self._connect() as conn:
            rows = conn.execute("SELECT * FROM opening_progress").fetchall()
        return {r["line_id"]: dict(r) for r in rows}

    def record_opening_complete(self, line_id: str) -> Dict[str, Any]:
        now = time.time()
        with self._lock, self._connect() as conn:
            row = conn.execute("SELECT * FROM opening_progress WHERE line_id = ?", (line_id,)).fetchone()
            was_done = bool(row and row["completed"])
            if row:
                conn.execute(
                    "UPDATE opening_progress SET attempts = attempts + 1, completed = 1, last_played_at = ? WHERE line_id = ?",
                    (now, line_id),
                )
            else:
                conn.execute(
                    "INSERT INTO opening_progress (line_id, attempts, completed, last_played_at) VALUES (?, 1, 1, ?)",
                    (line_id, now),
                )
            bump = 2.5 if not was_done else 0.6
            conn.execute(
                "UPDATE profile SET score_opening = MIN(99.0, score_opening + ?), updated_at = ? WHERE id = 1",
                (bump, now),
            )
        return self.get_profile()

    def record_rush_score(self, score: int) -> Dict[str, Any]:
        now = time.time()
        sc = max(0, int(score))
        with self._lock, self._connect() as conn:
            conn.execute(
                "UPDATE profile SET rush_high_score = MAX(rush_high_score, ?), "
                "score_tactics = MIN(99.0, score_tactics + ?), updated_at = ? WHERE id = 1",
                (sc, min(3.0, sc * 0.25), now),
            )
        return self.get_profile()

    def reset_profile(self, keep_name: bool = True) -> Dict[str, Any]:
        """Reset player stats, radar, game history, auto-puzzles, drills & opening progress."""
        now = time.time()
        with self._lock, self._connect() as conn:
            name = "Jogador"
            if keep_name:
                row = conn.execute("SELECT player_name FROM profile WHERE id = 1").fetchone()
                if row and row["player_name"]:
                    name = row["player_name"]
            conn.executescript(
                """
                DELETE FROM games;
                DELETE FROM puzzles;
                DELETE FROM drill_progress;
                DELETE FROM opening_progress;
                """
            )
            conn.execute(
                """
                UPDATE profile SET
                    player_name = ?,
                    estimated_elo = 1200.0,
                    elo_calibrated = 0,
                    target_elo = 1800,
                    games_played = 0,
                    games_won = 0,
                    games_drawn = 0,
                    games_lost = 0,
                    puzzles_solved = 0,
                    drills_completed = 0,
                    score_opening = 50.0,
                    score_tactics = 50.0,
                    score_strategy = 50.0,
                    score_endgame = 50.0,
                    score_defense = 50.0,
                    score_precision = 50.0,
                    elo_history_json = '[]',
                    rush_high_score = 0,
                    streak_days = 1,
                    updated_at = ?
                WHERE id = 1
                """,
                (name, now),
            )
        return self.get_profile()
