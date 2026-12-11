"""Self-Play Reinforcement Learning & NNUE Training Pipeline Orchestrator.

Runs iterative generations completely locally (100% portable across machines):
  1. Auto-detects CPU cores and compiles pipeline binaries if needed.
  2. Generates filtered high-depth self-play positions (datagen) using current best NNUE (or HCE for Gen 1).
  3. Trains candidate SCReLU NNUE weights (train_nnue) with AdamW + Cosine Annealing.
  4. Benchmarks candidate vs incumbent in a color-swapped GM-opening match (arena.py).
  5. Automatically promotes the new .nnue weights if they prove equal/stronger!
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATAGEN_BIN = os.path.join(ROOT, "pipeline", "bin", "datagen")
TRAIN_BIN = os.path.join(ROOT, "pipeline", "bin", "train_nnue")
VALKYRIE_BIN = os.path.join(ROOT, "engines", "bin", "valkyrie_x")
TITAN_BIN = os.path.join(ROOT, "engines", "bin", "titan_ab")
TAL_BIN = os.path.join(ROOT, "engines", "bin", "tal_romantic")
DATA_DIR = os.path.join(ROOT, "data")


def run_cmd(cmd: list[str]):
    print(f"\n>>> {' '.join(cmd)}")
    subprocess.run(cmd, check=True)


def main():
    parser = argparse.ArgumentParser(description="Iterative Self-Play + SCReLU NNUE Training Pipeline")
    parser.add_argument("--generations", type=int, default=1, help="Number of RL self-play generations")
    parser.add_argument("--samples", type=int, default=500000, help="New self-play positions per generation")
    parser.add_argument("--nodes", type=int, default=16000, help="Search nodes per move during self-play")
    parser.add_argument("--epochs", type=int, default=20, help="Training epochs per generation")
    parser.add_argument("--batch", type=int, default=16384, help="Mini-batch size for NNUE training")
    parser.add_argument("--threads", type=int, default=os.cpu_count() or 4, help="CPU threads to use")
    parser.add_argument("--arena-pairs", type=int, default=6, help="Opening pairs (2x games) for promotion test")
    parser.add_argument("--arena-ms", type=int, default=150, help="Movetime (ms) in promotion match")
    args = parser.parse_args()

    os.makedirs(DATA_DIR, exist_ok=True)
    selfplay_path = os.path.join(DATA_DIR, "selfplay.bin")
    valkyrie_nnue = os.path.join(DATA_DIR, "valkyrie.nnue")
    titan_nnue = os.path.join(DATA_DIR, "titan.nnue")
    tal_nnue = os.path.join(DATA_DIR, "tal.nnue")

    if not (os.path.exists(DATAGEN_BIN) and os.path.exists(TRAIN_BIN)):
        run_cmd([os.path.join(ROOT, "build_engines.sh")])

    for gen in range(1, args.generations + 1):
        print(f"\n============================================================")
        print(f"  PIPELINE GENERATION {gen}/{args.generations}  (threads={args.threads})")
        print(f"============================================================")

        # 1. Self-play data generation (bootstraps from current valkyrie.nnue if present!)
        dg_cmd = [
            DATAGEN_BIN,
            "--threads", str(args.threads),
            "--samples", str(args.samples),
            "--nodes", str(args.nodes),
            "--out", selfplay_path,
            "--append", "1" if os.path.exists(selfplay_path) else "0",
        ]
        if os.path.exists(valkyrie_nnue):
            dg_cmd += ["--nnue", valkyrie_nnue]
        run_cmd(dg_cmd)

        # 2. Train Valkyrie-X v5 candidate NNUE (low-WDL blend 0.07)
        cand_v = os.path.join(DATA_DIR, "valkyrie_candidate.nnue")
        tv_cmd = [
            TRAIN_BIN,
            "--data", selfplay_path,
            "--out", cand_v,
            "--epochs", str(args.epochs),
            "--batch", str(args.batch),
            "--threads", str(args.threads),
            "--wdl", "0.07",
            "--seed", str(100 + gen),
        ]
        if os.path.exists(valkyrie_nnue):
            tv_cmd += ["--init", valkyrie_nnue, "--lr", "0.0025"]
        run_cmd(tv_cmd)

        # 3. Train Titan-AB v5 candidate NNUE (positional blend 0.03, different seed)
        cand_t = os.path.join(DATA_DIR, "titan_candidate.nnue")
        tt_cmd = [
            TRAIN_BIN,
            "--data", selfplay_path,
            "--out", cand_t,
            "--epochs", str(args.epochs),
            "--batch", str(args.batch),
            "--threads", str(args.threads),
            "--wdl", "0.03",
            "--seed", str(500 + gen),
        ]
        if os.path.exists(titan_nnue):
            tt_cmd += ["--init", titan_nnue, "--lr", "0.0025"]
        run_cmd(tt_cmd)

        # 3b. Train Tal-Romantic v5 candidate NNUE (sharp romantic WDL blend 0.11)
        cand_r = os.path.join(DATA_DIR, "tal_candidate.nnue")
        tr_cmd = [
            TRAIN_BIN,
            "--data", selfplay_path,
            "--out", cand_r,
            "--epochs", str(args.epochs),
            "--batch", str(args.batch),
            "--threads", str(args.threads),
            "--wdl", "0.11",
            "--seed", str(1960 + gen),
        ]
        if os.path.exists(tal_nnue):
            tr_cmd += ["--init", tal_nnue, "--lr", "0.0025"]
        run_cmd(tr_cmd)

        # 4. Promote (if first gen, promote directly; otherwise run Arena verification!)
        if not os.path.exists(valkyrie_nnue) or args.arena_pairs <= 0:
            shutil.move(cand_v, valkyrie_nnue)
            shutil.move(cand_t, titan_nnue)
            shutil.move(cand_r, tal_nnue)
            print("[pipeline] Promoted initial NNUE weights -> data/{valkyrie,titan,tal}.nnue")
        else:
            from pipeline.arena import UCIRunner, run_match
            a_threads = max(1, min(4, args.threads // 2))
            for label, binary, cand, prod in [
                ("Valkyrie-X", VALKYRIE_BIN, cand_v, valkyrie_nnue),
                ("Titan-AB", TITAN_BIN, cand_t, titan_nnue),
                ("Tal-Romantic", TAL_BIN, cand_r, tal_nnue),
            ]:
                if not os.path.exists(binary):
                    shutil.move(cand, prod)
                    continue
                ea = UCIRunner(binary, threads=a_threads, nnue_path=cand)
                eb = UCIRunner(binary, threads=a_threads, nnue_path=prod)
                try:
                    res = run_match(ea, f"{label}(New)", eb, f"{label}(Old)", pairs=args.arena_pairs, movetime_ms=args.arena_ms)
                finally:
                    ea.close()
                    eb.close()
                if res["wins"] >= res["losses"]:
                    shutil.move(cand, prod)
                    print(f"[pipeline] PROMOTED {label} new NNUE! (ELO {res['elo_diff']:+.1f} ± {res['elo_ci95']:.1f})")
                else:
                    os.remove(cand)
                    print(f"[pipeline] Kept previous {label} NNUE (candidate ELO {res['elo_diff']:+.1f})")


if __name__ == "__main__":
    sys.path.insert(0, ROOT)
    main()
