"""End-to-End Test Suite for ApexChess Trainer (Profile, Radar, Analyzer, Auto-Puzzles, Drills, Adaptive ELO, Hints)."""

from __future__ import annotations

import json
import os
import sys
import tempfile
import threading
import time
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)

import app as arena_app
from engines.manager import EngineManager
from trainer.db import TrainerDB


def main():
    with tempfile.TemporaryDirectory() as tmpdir:
        db_path = os.path.join(tmpdir, "test_trainer.db")
        arena_app.ENGINE_MGR = EngineManager(threads_per_engine=2)
        arena_app.SESSION = arena_app.GameSession(arena_app.ENGINE_MGR)
        arena_app.TRAINER_DB = TrainerDB(db_path=db_path)

        server = arena_app._bind_server_auto_port("127.0.0.1", 0)
        port = server.server_address[1]
        base = f"http://127.0.0.1:{port}"
        th = threading.Thread(target=server.serve_forever, daemon=True)
        th.start()

        def api_get(path: str):
            with urllib.request.urlopen(base + path, timeout=30) as r:
                return json.loads(r.read().decode("utf-8"))

        def api_post(path: str, payload: dict):
            req = urllib.request.Request(
                base + path,
                data=json.dumps(payload).encode("utf-8"),
                headers={"Content-Type": "application/json"},
                method="POST",
            )
            with urllib.request.urlopen(req, timeout=60) as r:
                return json.loads(r.read().decode("utf-8"))

        try:
            # 1. Profile + Pentagon Radar (5 axes) + Personalized Plan (uncalibrated ELO until 1st game!)
            prof = api_get("/api/trainer/profile")
            assert len(prof["radar"]) == 5, f"Expected 5 radar axes, got {len(prof['radar'])}"
            assert prof["elo_calibrated"] is False and prof["estimated_elo"] is None
            assert prof["plan"]["weakest_axis"]["key"] in ("opening", "tactics", "strategy", "endgame", "defense")
            print(f"[PASS] Profile & 5-axis Pentagon Radar loaded (uncalibrated ELO until 1st game, plan='{prof['plan']['focus_title']}')")

            # 2. Update profile settings (name + target ELO without forcing manual ELO)
            prof2 = api_post("/api/trainer/profile", {"player_name": "Kaue", "target_elo": 2200})
            assert prof2["player_name"] == "Kaue" and prof2["target_elo"] == 2200 and prof2["elo_calibrated"] is False
            print("[PASS] Profile settings persistence verified (preserves uncalibrated ELO)")

            # 3. 52 Curated Thematic Drills
            drills = api_get("/api/trainer/drills")["drills"]
            assert len(drills) == 52, f"Expected 52 drills, got {len(drills)}"
            cats = {d["category"] for d in drills}
            assert cats == {"opening", "tactics", "strategy", "endgame", "defense"}
            print(f"[PASS] All 52 thematic drills verified across all 5 Pentagon categories")

            # 4. Complete a drill -> radar updates!
            dc = api_post("/api/trainer/drill_complete", {"drill_id": "tac_opera_mate", "category": "tactics", "completed": True, "moves_taken": 1})
            tac_val = next(x["value"] for x in dc["profile"]["radar"] if x["key"] == "tactics")
            assert tac_val > 50.0, f"Expected tactics radar > 50 after drill, got {tac_val}"
            print(f"[PASS] Drill completion boosted Tactics axis -> {tac_val}/100")

            # 5. Adaptive ELO Sparring + Live 3-Stage Coach Hints
            st = api_post("/api/new_game", {
                "mode": "human_white",
                "black_engine": "valkyrie",
                "black_time": 0.4,
                "ai_target_elo": 1400,
            })
            assert st["ai_target_elo"] == 1400
            h1 = api_post("/api/trainer/hint", {"level": 1})
            h2 = api_post("/api/trainer/hint", {"level": 2})
            h3 = api_post("/api/trainer/hint", {"level": 3})
            assert h1["highlight_sq"] and h2["arrow"] and h3["best_san"]
            print(f"[PASS] 3-Stage Coach Hints verified: {h3['best_san']} ({h3['eval_text']})")

            # Play a short game with an intentional blunder (1.f3 e5 2.g4 Qh4# — Fool's Mate!)
            st = api_post("/api/human_move", {"uci": "f2f3"})
            st = api_post("/api/ai_move", {"game_id": st["game_id"]})
            assert st["last_ai_info"].get("calibrated_elo") == 1400
            print(f"[PASS] Adaptive ~1400 ELO AI replied: {st['moves_san'][-1]}")

            # 6. Post-Game Move-by-Move Analyzer + Auto-Puzzle Extraction!
            report = api_post("/api/trainer/analyze", {
                "initial_fen": "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
                "moves_uci": ["f2f3", "e7e5", "g2g4", "d8h4"],
                "mode": "human_white",
                "user_color": "white",
                "result": "0-1",
                "termination": "Xeque-mate",
                "save": True,
            })
            assert report["game_id"] is not None
            assert len(report["moves"]) == 4
            assert report["summary"]["counts"]["blunder"] >= 1, f"Expected g4 blunder: {report['summary']}"
            assert report["profile"]["elo_calibrated"] is True and report["profile"]["estimated_elo"] is not None
            print(f"[PASS] Post-game analyzer calibrated ELO -> {report['profile']['estimated_elo']} & detected blunder (accuracy={report['summary']['accuracy_pct']}%, puzzles={report['summary']['puzzles_created']})")

            # 7. Verify auto-extracted puzzle & mastery update
            puzzles = api_get("/api/trainer/puzzles")["puzzles"]
            assert len(puzzles) >= 1, "Expected at least 1 auto-extracted puzzle from blunder!"
            p0 = puzzles[0]
            pa = api_post("/api/trainer/puzzle_attempt", {"puzzle_id": p0["id"], "solved": True})
            assert pa["puzzle"]["mastered"] == 1
            print(f"[PASS] Auto-puzzle extracted from blunder (played {p0['played_move_san']} vs best {p0['best_move_san']}) & mastered!")

            # 8. Verify game history listing & detail retrieval
            hist = api_get("/api/trainer/games")["games"]
            assert len(hist) == 1
            detail = api_get(f"/api/trainer/game?id={hist[0]['id']}")
            assert len(detail["analysis"]) == 4
            print(f"[PASS] Game history & saved full analysis retrieval verified")

            # 9. Verify Opening Repertoire (10 lines) & completion
            reps = api_get("/api/trainer/repertoire")["lines"]
            assert len(reps) == 10
            rc = api_post("/api/trainer/repertoire_complete", {"line_id": "rep_italian_giuoco"})
            assert rc["profile"]["openings_completed"] == 1
            print(f"[PASS] Opening Repertoire (10 lines) & completion verified")

            # 10. Verify Puzzle Rush & high score persistence
            rush = api_get("/api/trainer/rush_puzzles")
            assert len(rush["puzzles"]) >= 16
            rs = api_post("/api/trainer/rush_score", {"score": 7})
            assert rs["profile"]["rush_high_score"] == 7
            print(f"[PASS] Puzzle Rush ({len(rush['puzzles'])} puzzles) & high score persistence verified")

            # 11. Verify PGN Import + Live FEN/MIP Laboratory
            pgn_rep = api_post("/api/trainer/import_pgn", {"pgn": "1. e4 e5 2. Qh5 Nc6 3. Bc4 Nf6 4. Qxf7# 1-0", "user_color": "black"})
            assert len(pgn_rep["moves"]) == 7
            lab = api_post("/api/trainer/lab_eval", {
                "fen": "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
                "engine_id": "mip",
                "time_limit": 0.5,
            })
            assert lab["best_move_uci"] == "h5f7" and lab["status"] == "PROVEN_WIN"
            print(f"[PASS] PGN Import & Live FEN/MIP Laboratory verified (Qxf7# PROVEN_WIN)")

            # 12. Verify Infinite AI Exercise Generator + Reset Profile!
            gen_pz = api_post("/api/trainer/generate_puzzle", {"theme": "any"})["puzzle"]
            assert gen_pz["fen"] and gen_pz["best_move_uci"]
            rst = api_post("/api/trainer/reset", {"keep_name": True})
            assert rst["elo_calibrated"] is False and rst["estimated_elo"] is None and rst["games_played"] == 0 and rst["rush_high_score"] == 0
            print(f"[PASS] Infinite AI Exercise Generator ({gen_pz['best_move_san']}) & Profile Reset (-> uncalibrated ELO) verified!")

            print("\nALL APEXCHESS TRAINER END-TO-END TESTS PASSED!")
        finally:
            server.shutdown()
            server.server_close()
            arena_app.ENGINE_MGR.close_all()


if __name__ == "__main__":
    main()
