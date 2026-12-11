"""Automated Tournament Arena & ELO / SPRT Evaluator for Chess Engines.

Runs paired games (color-swapped per opening) from a curated 24-opening GM book
to eliminate first-move bias and compute exact W/D/L, ELO difference, and 95% CI.
"""

from __future__ import annotations

import argparse
import math
import os
import subprocess
import sys
import time
from typing import Dict, List, Optional, Tuple

import chess

# 24 balanced Grandmaster opening positions (UCI move sequences from startpos)
GM_OPENINGS: List[Tuple[str, List[str]]] = [
    ("Sicilian Najdorf", ["e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6"]),
    ("Sicilian Sveshnikov", ["e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e5"]),
    ("Ruy Lopez Morphy", ["e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7"]),
    ("Ruy Lopez Berlin", ["e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8f6", "e1g1", "f6e4"]),
    ("Italian Giuoco Piano", ["e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6"]),
    ("French Winawer", ["e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4"]),
    ("French Classical", ["e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "c1g5", "f8e7"]),
    ("Caro-Kann Classical", ["e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4", "c3e4", "c8f5"]),
    ("Caro-Kann Advance", ["e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "g1f3", "e7e6"]),
    ("Queen's Gambit Declined", ["d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7"]),
    ("Slav Defense", ["d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4"]),
    ("Nimzo-Indian", ["d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "e2e3", "e8g8"]),
    ("Queen's Indian", ["d2d4", "g8f6", "c2c4", "e7e6", "g1f3", "b7b6", "g2g3", "c8b7"]),
    ("King's Indian Classical", ["d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "g1f3", "e8g8"]),
    ("Grunfeld Exchange", ["d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c4d5", "f6d5", "e2e4", "d5c3", "b2c3", "f8g7"]),
    ("Catalan Open", ["d2d4", "g8f6", "c2c4", "e7e6", "g2g3", "d7d5", "f1g2", "d5c4"]),
    ("English Symmetrical", ["c2c4", "c7c5", "b1c3", "b8c6", "g2g3", "g7g6", "f1g2", "f8g7"]),
    ("English Reversed Sicilian", ["c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "f8b4"]),
    ("Reti Opening", ["g1f3", "d7d5", "c2c4", "e7e6", "g2g3", "g8f6", "f1g2", "f8e7"]),
    ("Scotch Game", ["e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "e5d4", "f3d4", "g8f6"]),
    ("Petroff Defense", ["e2e4", "e7e5", "g1f3", "g8f6", "f3e5", "d7d6", "e5f3", "f6e4"]),
    ("Pirc Defense", ["e2e4", "d7d6", "d2d4", "g8f6", "b1c3", "g7g6", "g1f3", "f8g7"]),
    ("Dutch Leningrad", ["d2d4", "f7f5", "g2g3", "g8f6", "f1g2", "g7g6", "g1f3", "f8g7"]),
    ("Benoni Modern", ["d2d4", "g8f6", "c2c4", "c7c5", "d4d5", "e7e6", "b1c3", "e6d5", "c4d5", "d7d6"]),
]


class UCIRunner:
    def __init__(self, binary: str, threads: int = 2, nnue_path: Optional[str] = None, nnue_weight: Optional[int] = None):
        cmd = [binary, "--threads", str(threads)]
        if nnue_path is not None:
            cmd += ["--nnue", nnue_path]
        if nnue_weight is not None:
            cmd += ["--nnue-weight", str(nnue_weight)]
        self.proc = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            text=True,
            bufsize=1,
        )
        self._send("uci")
        self._wait("uciok")
        self._send("isready")
        self._wait("readyok")

    def _send(self, s: str):
        assert self.proc.stdin is not None
        self.proc.stdin.write(s + "\n")
        self.proc.stdin.flush()

    def _wait(self, prefix: str) -> List[str]:
        assert self.proc.stdout is not None
        lines = []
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
        self._send("ucinewgame")
        self._send("isready")
        self._wait("readyok")

    def go(self, moves: List[str], movetime_ms: int) -> Tuple[str, Optional[int]]:
        cmd = "position startpos"
        if moves:
            cmd += " moves " + " ".join(moves)
        self._send(cmd)
        self._send(f"go movetime {movetime_ms}")
        lines = self._wait("bestmove")
        bm = lines[-1].split()[1] if lines else "0000"
        last_cp: Optional[int] = None
        for l in lines:
            if l.startswith("info ") and " score " in l:
                toks = l.split()
                for i, t in enumerate(toks):
                    if t == "score" and i + 2 < len(toks):
                        if toks[i + 1] == "cp":
                            last_cp = int(toks[i + 2])
                        elif toks[i + 1] == "mate":
                            mv = int(toks[i + 2])
                            last_cp = 10000 if mv > 0 else -10000
        return bm, last_cp

    def close(self):
        try:
            self._send("quit")
            self.proc.wait(timeout=2)
        except Exception:
            self.proc.kill()


def elo_diff_and_ci(wins: int, draws: int, losses: int) -> Tuple[float, float]:
    n = wins + draws + losses
    if n == 0:
        return 0.0, 0.0
    score = (wins + 0.5 * draws) / n
    score_c = max(0.001, min(0.999, score))
    elo = -400.0 * math.log10(1.0 / score_c - 1.0)
    # Standard error of score
    w_p, d_p, l_p = wins / n, draws / n, losses / n
    var = w_p * (1.0 - score) ** 2 + d_p * (0.5 - score) ** 2 + l_p * (0.0 - score) ** 2
    se = math.sqrt(var / n)
    lo = max(0.001, min(0.999, score - 1.96 * se))
    hi = max(0.001, min(0.999, score + 1.96 * se))
    elo_lo = -400.0 * math.log10(1.0 / lo - 1.0)
    elo_hi = -400.0 * math.log10(1.0 / hi - 1.0)
    return elo, 0.5 * (elo_hi - elo_lo)


def run_match(
    eng_a: UCIRunner,
    name_a: str,
    eng_b: UCIRunner,
    name_b: str,
    pairs: int = 10,
    movetime_ms: int = 150,
    verbose: bool = True,
) -> Dict:
    wins = draws = losses = 0
    t0 = time.monotonic()

    for p_idx in range(pairs):
        op_name, op_moves = GM_OPENINGS[p_idx % len(GM_OPENINGS)]
        for side_a_white in (True, False):
            eng_a.new_game()
            eng_b.new_game()
            board = chess.Board()
            moves = list(op_moves)
            for u in moves:
                board.push_uci(u)

            adjudicate_w = 0
            adjudicate_b = 0
            adjudicate_d = 0
            result_a: Optional[float] = None

            while not board.is_game_over(claim_draw=True) and len(moves) < 220:
                is_a_turn = (board.turn == chess.WHITE) == side_a_white
                eng = eng_a if is_a_turn else eng_b
                bm, cp = eng.go(moves, movetime_ms)
                mv = chess.Move.from_uci(bm)
                if mv not in board.legal_moves:
                    # Forfeit on illegal move
                    result_a = 0.0 if is_a_turn else 1.0
                    break
                board.push(mv)
                moves.append(bm)

                if cp is not None:
                    w_cp = cp if (board.turn == chess.BLACK) else -cp
                    if w_cp > 900:
                        adjudicate_w += 1
                        adjudicate_b = adjudicate_d = 0
                    elif w_cp < -900:
                        adjudicate_b += 1
                        adjudicate_w = adjudicate_d = 0
                    elif len(moves) > 70 and abs(w_cp) < 12:
                        adjudicate_d += 1
                        adjudicate_w = adjudicate_b = 0
                    else:
                        adjudicate_w = adjudicate_b = adjudicate_d = 0

                    if adjudicate_w >= 6:
                        result_a = 1.0 if side_a_white else 0.0
                        break
                    if adjudicate_b >= 6:
                        result_a = 0.0 if side_a_white else 1.0
                        break
                    if adjudicate_d >= 12:
                        result_a = 0.5
                        break

            if result_a is None:
                out = board.outcome(claim_draw=True)
                if out is None or out.winner is None:
                    result_a = 0.5
                else:
                    a_won = (out.winner == chess.WHITE) == side_a_white
                    result_a = 1.0 if a_won else 0.0

            if result_a == 1.0:
                wins += 1
            elif result_a == 0.0:
                losses += 1
            else:
                draws += 1

        if verbose:
            elo, ci = elo_diff_and_ci(wins, draws, losses)
            print(
                f"  Pair {p_idx+1:2d}/{pairs} ({op_name:24s}) | "
                f"{name_a} vs {name_b}: +{wins} ={draws} -{losses} | "
                f"ELO {elo:+.1f} ± {ci:.1f}"
            )

    elo, ci = elo_diff_and_ci(wins, draws, losses)
    elapsed = time.monotonic() - t0
    return {
        "wins": wins,
        "draws": draws,
        "losses": losses,
        "games": wins + draws + losses,
        "elo_diff": round(elo, 1),
        "elo_ci95": round(ci, 1),
        "elapsed_seconds": round(elapsed, 1),
    }


def main():
    parser = argparse.ArgumentParser(description="Automated Chess Engine Match Arena")
    parser.add_argument("--a", required=True, help="Engine A binary path")
    parser.add_argument("--b", required=True, help="Engine B binary path")
    parser.add_argument("--name-a", default="EngineA")
    parser.add_argument("--name-b", default="EngineB")
    parser.add_argument("--nnue-a", default=None)
    parser.add_argument("--nnue-b", default=None)
    parser.add_argument("--weight-a", type=int, default=None)
    parser.add_argument("--weight-b", type=int, default=None)
    parser.add_argument("--pairs", type=int, default=8)
    parser.add_argument("--movetime", type=int, default=150)
    parser.add_argument("--threads", type=int, default=4)
    args = parser.parse_args()

    a = UCIRunner(args.a, threads=args.threads, nnue_path=args.nnue_a, nnue_weight=args.weight_a)
    b = UCIRunner(args.b, threads=args.threads, nnue_path=args.nnue_b, nnue_weight=args.weight_b)
    try:
        res = run_match(a, args.name_a, b, args.name_b, pairs=args.pairs, movetime_ms=args.movetime)
        print(f"\nFINAL: {args.name_a} vs {args.name_b}: +{res['wins']} ={res['draws']} -{res['losses']} "
              f"(ELO {res['elo_diff']:+.1f} ± {res['elo_ci95']:.1f}, {res['elapsed_seconds']}s)")
    finally:
        a.close()
        b.close()


if __name__ == "__main__":
    main()
