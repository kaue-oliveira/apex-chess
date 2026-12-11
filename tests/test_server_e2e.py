"""End-to-end integration test for the Chess Arena HTTP server and all 3 engines."""

import json
import subprocess
import sys
import time
import urllib.request


BASE = "http://127.0.0.1:18765"


def api_get(path: str):
    with urllib.request.urlopen(BASE + path, timeout=15) as r:
        assert r.status == 200
        return json.loads(r.read().decode("utf-8"))


def api_post(path: str, payload: dict):
    data = json.dumps(payload).encode("utf-8")
    req = urllib.request.Request(
        BASE + path,
        data=data,
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    with urllib.request.urlopen(req, timeout=20) as r:
        assert r.status == 200
        return json.loads(r.read().decode("utf-8"))


def main():
    proc = subprocess.Popen(
        [sys.executable, "app.py", "--port", "18765", "--no-browser", "--threads", "4"],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        # Wait for server startup
        for _ in range(30):
            try:
                cfg = api_get("/api/config")
                break
            except Exception:
                time.sleep(0.15)
        else:
            raise RuntimeError("Server did not start in time")

        # 1. Verify static assets & config
        for asset in ["/", "/style.css", "/app.js"]:
            with urllib.request.urlopen(BASE + asset, timeout=5) as r:
                assert r.status == 200 and len(r.read()) > 500
        engine_ids = [e["id"] for e in cfg["engines"]]
        assert engine_ids == ["mip_apex", "titan", "valkyrie", "tal", "mip"], f"Unexpected engines: {engine_ids}"
        print("[PASS] Static assets & /api/config verified:", engine_ids)

        # 2. Human White vs Valkyrie-X v3 (NNUE, custom black_time=0.4s)
        st = api_post("/api/new_game", {
            "mode": "human_white",
            "black_engine": "valkyrie",
            "black_time": 0.4,
        })
        assert st["turn"] == "white" and not st["is_ai_turn"]
        st = api_post("/api/human_move", {"uci": "e2e4"})
        assert st["turn"] == "black" and st["is_ai_turn"]
        st = api_post("/api/ai_move", {"game_id": st["game_id"]})
        assert st["turn"] == "white" and len(st["moves_uci"]) == 2
        assert st["last_ai_info"]["engine_id"] == "valkyrie"
        assert st["last_ai_info"]["nnue_loaded"] is True
        print(f"[PASS] Human(W) vs Valkyrie-X v3(B): 1.e4 {st['moves_san'][1]} (nnue={st['last_ai_info']['nnue_loaded']}, depth={st['last_ai_info']['depth']})")

        # 3. Undo back to White's turn
        st = api_post("/api/undo", {})
        assert len(st["moves_uci"]) == 0 and st["turn"] == "white"
        print("[PASS] Undo verified")

        # 4. Human Black vs Titan-AB v3 (NNUE, custom white_time=0.4s)
        st = api_post("/api/new_game", {
            "mode": "human_black",
            "white_engine": "titan",
            "white_time": 0.4,
        })
        assert st["is_ai_turn"] and st["current_player"] == "titan"
        st = api_post("/api/ai_move", {"game_id": st["game_id"]})
        assert st["turn"] == "black" and not st["is_ai_turn"]
        assert st["last_ai_info"]["engine_id"] == "titan"
        assert st["last_ai_info"]["nnue_loaded"] is True
        print(f"[PASS] Titan-AB v3(W) vs Human(B): 1.{st['moves_san'][0]} (nnue={st['last_ai_info']['nnue_loaded']}, depth={st['last_ai_info']['depth']})")

        # 5. MIP-Apex v3 on Mate-in-1 -> must use EXACT_MIP_PROOF!
        st = api_post("/api/new_game", {
            "mode": "ai_vs_ai",
            "white_engine": "mip_apex",
            "black_engine": "valkyrie",
            "white_time": 2.0,
            "black_time": 0.3,
            "fen": "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
        })
        st = api_post("/api/ai_move", {"game_id": st["game_id"]})
        assert st["is_game_over"] and st["game_over"]["winner"] == "white"
        assert st["last_ai_info"]["decided_by"] == "EXACT_MIP_PROOF"
        assert st["last_ai_info"]["status"] == "PROVEN_WIN"
        assert st["last_ai_info"]["best_move_uci"] == "h5f7"
        print(f"[PASS] MIP-Apex v3 Mate-in-1: {st['last_ai_info']['best_move_san']} via {st['last_ai_info']['decided_by']}")

        # 6. MIP-Apex v3 on Startpos -> must prune via MIP and play strong NNUE move (NOT g1h3)!
        st = api_post("/api/new_game", {
            "mode": "ai_vs_ai",
            "white_engine": "mip_apex",
            "black_engine": "titan",
            "white_time": 0.8,
            "black_time": 0.4,
        })
        st = api_post("/api/ai_move", {"game_id": st["game_id"]})
        assert st["last_ai_info"]["decided_by"] in (
            "PARALLEL_MIP_VERIFIED_NNUE",
            "MIP_PRUNED_NNUE_RESCUE",
            "MIP_PRUNED_NNUE_SEARCH",
        )
        assert st["last_ai_info"]["best_move_uci"] != "g1h3"
        assert st["last_ai_info"]["nnue_loaded"] is True
        print(f"[PASS] MIP-Apex v4 Startpos: 1.{st['moves_san'][0]} (MIP T={st['last_ai_info']['max_depth_completed']}, NNUE d={st['last_ai_info']['depth']}, via={st['last_ai_info']['decided_by']})")

        # 7. Tal-Romantic v3 (NNUE + Romantic Gambit Book + King-Hunt)
        st = api_post("/api/new_game", {
            "mode": "human_black",
            "white_engine": "tal",
            "white_time": 0.4,
        })
        st = api_post("/api/ai_move", {"game_id": st["game_id"]})
        assert st["last_ai_info"]["engine_id"] == "tal"
        assert st["last_ai_info"]["nnue_loaded"] is True
        print(f"[PASS] Tal-Romantic v3(W): 1.{st['moves_san'][0]} (nnue={st['last_ai_info']['nnue_loaded']})")

        # 8. Pure Exact MIP (.md mode) still works cleanly
        st = api_post("/api/new_game", {
            "mode": "ai_vs_ai",
            "white_engine": "mip",
            "black_engine": "valkyrie",
            "white_time": 1.0,
            "black_time": 0.3,
            "fen": "k7/8/2K5/8/8/8/8/1R6 w - - 0 1",
        })
        st = api_post("/api/ai_move", {"game_id": st["game_id"]})
        assert st["last_ai_info"]["status"] == "PROVEN_WIN"
        assert st["last_ai_info"]["best_move_uci"] == "c6c7"
        print(f"[PASS] Pure Exact MIP (.md) M2: {st['last_ai_info']['best_move_san']} T={st['last_ai_info']['max_depth_completed']}")

        # 9. Threefold repetition rule: NOT over at 2x (can decline!), ends cleanly in draw at 3x!
        st = api_post("/api/new_game", {"mode": "human_vs_human"})
        for u in ["g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1"]:
            st = api_post("/api/human_move", {"uci": u})
            assert not st["is_game_over"], f"Should NOT be over prematurely after {u}"
        # 8th ply (f6g8) reaches starting position for the 3rd time -> draw!
        st = api_post("/api/human_move", {"uci": "f6g8"})
        assert st["is_game_over"] and st["game_over"]["winner"] == "draw"
        assert "Repetição Tripla" in st["game_over"]["reason"]
        print(f"[PASS] Threefold Repetition rule verified: {st['game_over']['reason']}")

        print("\nALL END-TO-END SERVER TESTS PASSED!")
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except Exception:
            proc.kill()


if __name__ == "__main__":
    main()
