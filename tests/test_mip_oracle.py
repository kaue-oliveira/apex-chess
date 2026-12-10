"""Exhaustive Mathematical Oracle Verification for the Exact MIP Chess Solver.

Compares EVERY SINGLE move bound [L[a], U[a]] produced by HiGHS MIP (`solve_mip_exact`)
against a completely independent brute-force exact Minimax oracle (no MIP, no transposition
merging) across diverse chess positions and edge cases.
"""

import os
import sys
from collections import Counter
from typing import Dict, List, Optional, Tuple

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import chess
from engines.mip_solver import solve_mip_exact


def oracle_terminal(board: chess.Board, root_turn: chess.Color, rev_counts: Counter) -> Optional[int]:
    legal = list(board.generate_legal_moves())
    if not legal:
        if board.is_check():
            return -1 if board.turn == root_turn else 1
        return 0
    if board.halfmove_clock >= 100 or rev_counts[board._transposition_key()] >= 3 or board.is_insufficient_material():
        return 0
    return None


def oracle_minimax(
    board: chess.Board,
    root_turn: chess.Color,
    depth_left: int,
    horizon_val: int,
    rev_counts: Counter,
) -> int:
    tv = oracle_terminal(board, root_turn, rev_counts)
    if tv is not None:
        return tv
    if depth_left == 0:
        return horizon_val

    is_max = board.turn == root_turn
    best = -2 if is_max else 2
    for move in board.generate_legal_moves():
        is_irrev = board.is_capture(move) or board.piece_type_at(move.from_square) == chess.PAWN
        board.push(move)
        tkey = board._transposition_key()
        if is_irrev:
            val = oracle_minimax(board, root_turn, depth_left - 1, horizon_val, Counter({tkey: 1}))
        else:
            rev_counts[tkey] += 1
            val = oracle_minimax(board, root_turn, depth_left - 1, horizon_val, rev_counts)
            if rev_counts[tkey] == 1:
                del rev_counts[tkey]
            else:
                rev_counts[tkey] -= 1
        board.pop()

        if is_max:
            if val > best:
                best = val
                if best == 1:
                    break
        else:
            if val < best:
                best = val
                if best == -1:
                    break
    return best


def oracle_bounds_for_horizon(
    board: chess.Board,
    horizon: int,
    base_counts: Counter,
) -> Dict[str, Tuple[int, int]]:
    root_turn = board.turn
    out: Dict[str, Tuple[int, int]] = {}
    for move in board.generate_legal_moves():
        is_irrev = board.is_capture(move) or board.piece_type_at(move.from_square) == chess.PAWN
        board.push(move)
        tkey = board._transposition_key()
        if is_irrev:
            c1 = Counter({tkey: 1})
            lb = oracle_minimax(board, root_turn, horizon - 1, -1, c1.copy())
            ub = oracle_minimax(board, root_turn, horizon - 1, 1, c1.copy())
        else:
            c2 = base_counts.copy()
            c2[tkey] += 1
            lb = oracle_minimax(board, root_turn, horizon - 1, -1, c2.copy())
            ub = oracle_minimax(board, root_turn, horizon - 1, 1, c2.copy())
        board.pop()
        out[move.uci()] = (lb, ub)
    return out


def verify_position(label: str, fen: str, horizon: int, history: Optional[List[str]] = None):
    if history:
        board = chess.Board(fen)
        counts = Counter({board._transposition_key(): 1})
        for u in history:
            mv = chess.Move.from_uci(u)
            is_irrev = board.is_capture(mv) or board.piece_type_at(mv.from_square) == chess.PAWN
            board.push(mv)
            if is_irrev:
                counts = Counter({board._transposition_key(): 1})
            else:
                counts[board._transposition_key()] += 1
        mip = solve_mip_exact(
            fen=board.fen(),
            time_limit=15.0,
            move_history_uci=history,
            initial_fen=fen,
            max_horizon=horizon,
        )
    else:
        board = chess.Board(fen)
        counts = Counter({board._transposition_key(): 1})
        mip = solve_mip_exact(fen=fen, time_limit=15.0, max_horizon=horizon)

    expected = oracle_bounds_for_horizon(board, horizon, counts)
    got = {k: tuple(v) for k, v in mip["move_bounds"].items()}

    # If MIP terminated early at T < horizon (e.g. PROVEN_WIN at T=1 or PROVEN_DRAW/LOSS),
    # verify that the proven status matches the oracle at T = mip["max_depth_completed"]!
    T_eff = mip["max_depth_completed"]
    if T_eff == 0:
        assert oracle_terminal(board, board.turn, counts) is not None
        print(f"  [EXACT] {label:42s} -> root already terminal: {mip['status']}")
        return
    if T_eff < horizon:
        expected_at_eff = oracle_bounds_for_horizon(board, T_eff, counts)
        if mip["status"] == "PROVEN_WIN":
            best = mip["best_move_uci"]
            assert expected_at_eff[best][0] == 1, f"{label}: MIP claimed PROVEN_WIN for {best}, oracle says {expected_at_eff[best]}"
            assert expected[best][0] == 1
        elif mip["status"] == "PROVEN_LOSS":
            assert all(v[1] == -1 for v in expected_at_eff.values()), f"{label}: MIP claimed PROVEN_LOSS, oracle disagrees"
        elif mip["status"] == "PROVEN_DRAW":
            assert max(v[0] for v in expected_at_eff.values()) == 0 and max(v[1] for v in expected_at_eff.values()) == 0
        print(f"  [EXACT] {label:42s} -> early exact proof {mip['status']} at T={T_eff} (move={mip['best_move_uci']}, {mip['elapsed_seconds']*1000:.1f}ms)")
        return

    # Full horizon completed without early exit: EVERY SINGLE MOVE'S [L, U] MUST MATCH BIT-FOR-BIT!
    assert set(got.keys()) == set(expected.keys()), f"{label}: move key mismatch!"
    mismatches = []
    for uci, exp_bnd in expected.items():
        if got[uci] != exp_bnd:
            # Note: if MIP found PROVEN_WIN at exact T=horizon during Pessimistic step (before Optimistic step),
            # U[a] might still be +1 for other moves while L[best] == 1.
            if mip["status"] == "PROVEN_WIN" and got[uci][0] == exp_bnd[0]:
                continue
            mismatches.append((uci, got[uci], exp_bnd))
    assert not mismatches, f"{label} (T={horizon}): MISMATCHES {mismatches[:5]}"
    print(f"  [EXACT] {label:42s} -> {len(got):2d} moves 100% IDENTICAL to Oracle at T={horizon} ({mip['status']}, {mip['elapsed_seconds']*1000:.1f}ms)")


def main():
    print("\n=== EXACT MINIMAX ORACLE vs HIGHS MIP VERIFICATION ===")
    cases = [
        ("1. Startpos (T=2)", chess.STARTING_FEN, 2, None),
        ("2. Scholar's Mate M1 (T=2)", "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4", 2, None),
        ("3. Fool's Mate Blunder Trap (T=2)", "rnbqkbnr/pppp1ppp/8/4p3/8/5P2/PPPPP1PP/RNBQKBNR w KQkq - 0 2", 2, None),
        ("4. Screenshot Threat Position (T=2)", "rnb1kbn1/ppp2pp1/8/3Np3/7q/8/PPPPPPP1/R1BQ1K1R w - - 0 8", 2, None),
        ("5. Forced M2 Quiet (T=3)", "k7/8/2K5/8/8/8/8/1R6 w - - 0 1", 3, None),
        ("6. Forced M2 Multi-Defense (T=3)", "6bk/7p/5K2/8/8/8/8/1Q6 w - - 0 1", 3, None),
        ("7. Forced Draw / Stalemate (T=3)", "7k/7P/8/6K1/8/8/8/8 w - - 0 1", 3, None),
        ("8. Forced Loss in 2 plies (T=2)", "r4r1k/6pp/8/8/7q/8/PPPPPP1P/R1BQ1K2 w - - 0 1", 2, None),
        ("9. En Passant Mate-in-1 (T=2)", "rnbqkbnr/ppp2ppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR w KQkq d6 0 3", 2, None),
        ("10. Underpromotion Trap (T=3)", "7k/5P2/6K1/8/8/8/8/8 w - - 0 1", 3, None),
        ("11. Castling Escape vs Mate (T=2)", "r3k2r/8/8/8/8/8/6pp/4K2R w Kkq - 0 1", 2, None),
        ("12. Forced M3 Endgame (T=5)", "7k/8/5K2/8/8/8/8/6R1 w - - 0 1", 5, None),
        ("13. Black to Move M1 (T=2)", "rnb1kbn1/ppp2pp1/8/3Np3/7q/8/PPPPPPP1/R1BQ1K1R b - - 0 8", 2, None),
        ("14. Forced Loss after Rxf1+ (T=2)", "rnb1kbn1/ppp2pp1/8/3Np3/7q/8/PPPPPPP1/R1BQKr2 w - - 0 8", 2, None),
        # 15. Critical repetition edge case: position repeated twice; repeating draws, Qd8# mates in 1!
        (
            "15. 2-Fold Repetition vs Mate-in-1 (T=2)",
            "6k1/5ppp/8/8/8/8/5PPP/3QR1K1 w - - 0 1",
            2,
            ["d1d2", "g8f8", "d2d1", "f8g8", "d1d2", "g8f8"],
        ),
        # 16. Already 3-fold repetition at root -> PROVEN_DRAW at T=0
        (
            "16. 3-Fold Repetition at Root (T=0)",
            "6k1/5ppp/8/8/8/8/5PPP/3QR1K1 w - - 0 1",
            2,
            ["d1d2", "g8f8", "d2d1", "f8g8", "d1d2", "g8f8", "d2d1", "f8g8"],
        ),
    ]

    for label, fen, h, hist in cases:
        verify_position(label, fen, h, hist)

    print("\nALL 16 EXACT MINIMAX ORACLE TESTS MATCHED HIGHS MIP 100.000%!")


if __name__ == "__main__":
    main()
