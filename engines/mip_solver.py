"""Exact Anytime Mixed-Integer Programming (MIP) Chess Solver.

Implements the exact, zero-heuristic MIP formulation over iterative deepening
horizons T = 1, 2, 3, ... using HiGHS (highspy) and python-chess (full FIDE rules).
"""

from __future__ import annotations

import json
import sys
import time
from collections import Counter
from dataclasses import dataclass
from typing import Dict, List, Optional, Tuple

import chess
import highspy
import numpy as np


@dataclass
class GameTree:
    """Exact game DAG/tree up to horizon T."""

    num_nodes: int
    root_id: int
    root_move_children: List[Tuple[str, int]]  # (move_uci, child_node_id)
    node_types: List[int]  # 0=MAX, 1=MIN, 2=TERM, 3=HOR
    terminal_values: Dict[int, float]  # node_id -> {-1.0, 0.0, +1.0}
    children: Dict[int, List[int]]  # node_id -> list of child_ids
    horizon_nodes: List[int]
    aborted_by_timeout: bool = False


# Node type constants
NODE_MAX = 0
NODE_MIN = 1
NODE_TERM = 2
NODE_HOR = 3


def _exact_terminal_value(
    board: chess.Board,
    root_turn: chess.Color,
    rep_count: int,
    legal_moves: Optional[List[chess.Move]] = None,
) -> Optional[float]:
    """Return exact FIDE terminal payoff in {-1.0, 0.0, +1.0}, or None if non-terminal.

    Avoids python-chess's `claim_draw=True` quirk where a node with a forced
    checkmate in 1 is prematurely labeled a draw just because a repeating move
    also exists. Instead, checks exact terminal states that have actually been
    reached on the board:
      - Checkmate -> +1 (root wins) or -1 (root loses)
      - Stalemate -> 0
      - Insufficient material -> 0
      - 50-move rule reached (halfmove_clock >= 100) -> 0
      - Threefold repetition reached on board (rep_count >= 3) -> 0
    """
    if legal_moves is None:
        has_legal = any(board.generate_legal_moves())
    else:
        has_legal = len(legal_moves) > 0

    if not has_legal:
        if board.is_check():
            # Side to move is checkmated
            return -1.0 if board.turn == root_turn else 1.0
        # Stalemate
        return 0.0

    if board.halfmove_clock >= 100 or rep_count >= 3 or board.is_insufficient_material():
        return 0.0

    return None


def _compute_initial_rev_counts(board: chess.Board) -> Counter:
    """Count exact occurrences of positions since the last irreversible move."""
    counts: Counter = Counter()
    if board.move_stack:
        tmp = board.copy(stack=True)
        steps = min(tmp.halfmove_clock, len(tmp.move_stack))
        counts[tmp._transposition_key()] += 1
        for _ in range(steps):
            tmp.pop()
            counts[tmp._transposition_key()] += 1
    else:
        counts[board._transposition_key()] = 1
    return counts


def _build_game_tree(
    root_board: chess.Board,
    candidate_moves: List[chess.Move],
    resolved_moves: Dict[str, int],
    horizon: int,
    deadline: Optional[float],
) -> GameTree:
    """Build exact game tree/DAG up to depth `horizon` for candidate root moves.

    Uses mathematically exact transposition merging at the same depth by
    including the exact multiset of reversible positions since the last
    irreversible move (preserving exact 3-fold/5-fold repetition counts and
    halfmove_clock).
    """
    root_turn = root_board.turn
    node_types: List[int] = [NODE_MAX]
    terminal_values: Dict[int, float] = {}
    children: Dict[int, List[int]] = {0: []}
    horizon_nodes: List[int] = []
    root_move_children: List[Tuple[str, int]] = []

    # Per-depth transposition table: depth -> {exact_state_key: node_id}
    trans_tables: List[Dict[tuple, int]] = [{} for _ in range(horizon + 1)]
    base_rev_counts = _compute_initial_rev_counts(root_board)

    node_counter = 0
    aborted = False

    def check_timeout() -> bool:
        nonlocal aborted
        if deadline is not None and time.monotonic() >= deadline:
            aborted = True
            return True
        return False

    def expand(board: chess.Board, depth: int, rev_counts: Counter) -> int:
        nonlocal node_counter, aborted
        if aborted:
            return -1
        node_counter += 1
        if (node_counter & 255) == 0 and check_timeout():
            return -1

        tkey = board._transposition_key()
        rep_count = rev_counts[tkey]

        # Generate legal moves only when needed (or once if non-terminal)
        if depth >= horizon:
            # At horizon we still MUST check exact terminal states first!
            term_val = _exact_terminal_value(board, root_turn, rep_count)
            if term_val is not None:
                nid = len(node_types)
                node_types.append(NODE_TERM)
                terminal_values[nid] = term_val
                return nid
            nid = len(node_types)
            node_types.append(NODE_HOR)
            horizon_nodes.append(nid)
            return nid

        legal = list(board.generate_legal_moves())
        term_val = _exact_terminal_value(board, root_turn, rep_count, legal_moves=legal)
        if term_val is not None:
            nid = len(node_types)
            node_types.append(NODE_TERM)
            terminal_values[nid] = term_val
            return nid

        # Exact transposition lookup at this depth (multiset preserves exact repetition counts!)
        state_key = (tkey, board.halfmove_clock, frozenset(rev_counts.items()))
        tt = trans_tables[depth]
        existing = tt.get(state_key)
        if existing is not None:
            return existing

        nid = len(node_types)
        ntype = NODE_MAX if board.turn == root_turn else NODE_MIN
        node_types.append(ntype)
        child_list: List[int] = []
        children[nid] = child_list
        tt[state_key] = nid

        for move in legal:
            if aborted:
                return -1
            is_irrev = board.is_capture(move) or board.piece_type_at(move.from_square) == chess.PAWN
            board.push(move)
            next_tkey = board._transposition_key()
            if is_irrev:
                next_counts = Counter({next_tkey: 1})
                cid = expand(board, depth + 1, next_counts)
            else:
                rev_counts[next_tkey] += 1
                cid = expand(board, depth + 1, rev_counts)
                if rev_counts[next_tkey] == 1:
                    del rev_counts[next_tkey]
                else:
                    rev_counts[next_tkey] -= 1
            board.pop()
            if cid < 0:
                return -1
            child_list.append(cid)

        return nid

    work_board = root_board.copy(stack=True)
    work_counts = base_rev_counts.copy()

    for move in candidate_moves:
        if check_timeout():
            break
        uci = move.uci()
        if uci in resolved_moves:
            # Already proven exact value (L[a] == U[a]) from a shallower depth
            nid = len(node_types)
            node_types.append(NODE_TERM)
            terminal_values[nid] = float(resolved_moves[uci])
            children[0].append(nid)
            root_move_children.append((uci, nid))
            continue

        is_irrev = work_board.is_capture(move) or work_board.piece_type_at(move.from_square) == chess.PAWN
        work_board.push(move)
        next_tkey = work_board._transposition_key()
        if is_irrev:
            next_counts = Counter({next_tkey: 1})
            cid = expand(work_board, 1, next_counts)
        else:
            work_counts[next_tkey] += 1
            cid = expand(work_board, 1, work_counts)
            if work_counts[next_tkey] == 1:
                del work_counts[next_tkey]
            else:
                work_counts[next_tkey] -= 1
        work_board.pop()
        if cid < 0:
            break
        children[0].append(cid)
        root_move_children.append((uci, cid))

    return GameTree(
        num_nodes=len(node_types),
        root_id=0,
        root_move_children=root_move_children,
        node_types=node_types,
        terminal_values=terminal_values,
        children=children,
        horizon_nodes=horizon_nodes,
        aborted_by_timeout=aborted,
    )


def _solve_mip_instance(
    tree: GameTree,
    horizon_value: float,
    time_limit: Optional[float],
) -> Tuple[highspy.HighsModelStatus, Optional[np.ndarray]]:
    """Construct and solve the exact MIP model in HiGHS.

    Variables:
      - v_u in [-1, 1] (continuous) for each node u in V
      - x_{u,w} in {0, 1} (binary) for each u in V_MAX and w in N(u)

    Objective:
      max v_{s0} + eps * sum_{w in N(s0)} v_w
    (Exact: because the minimax vector V* is the componentwise maximum of all
    feasible v vectors, this simultaneously maximizes v_{s0} and every v_w.)
    """
    num_nodes = tree.num_nodes
    node_types = tree.node_types
    children = tree.children

    max_x_start: Dict[int, int] = {}
    num_x = 0
    num_rows = 0
    num_nnz = 0

    for u in range(num_nodes):
        nt = node_types[u]
        if nt == NODE_MAX:
            ch = children[u]
            deg = len(ch)
            max_x_start[u] = num_nodes + num_x
            num_x += deg
            num_rows += 1 + deg
            num_nnz += deg + 3 * deg
        elif nt == NODE_MIN:
            ch = children[u]
            deg = len(ch)
            num_rows += deg
            num_nnz += 2 * deg

    num_cols = num_nodes + num_x

    col_lower = np.full(num_cols, -1.0, dtype=np.float64)
    col_upper = np.full(num_cols, 1.0, dtype=np.float64)
    col_cost = np.zeros(num_cols, dtype=np.float64)

    if num_x > 0:
        col_lower[num_nodes:] = 0.0
        col_upper[num_nodes:] = 1.0

    # Fix terminal nodes: v_u = r_u
    for u, val in tree.terminal_values.items():
        col_lower[u] = val
        col_upper[u] = val

    # Fix horizon nodes: v_u = horizon_value (-1 for Pessimistic, +1 for Optimistic)
    for u in tree.horizon_nodes:
        col_lower[u] = horizon_value
        col_upper[u] = horizon_value

    # Objective: max v_{s0} + eps * sum_{w in N(s0)} v_w
    col_cost[tree.root_id] = 1.0
    root_children = children[tree.root_id]
    if root_children:
        eps = 0.05 / max(1, len(root_children))
        for w in root_children:
            col_cost[w] += eps

    integrality = [highspy.HighsVarType.kContinuous] * num_nodes + [
        highspy.HighsVarType.kInteger
    ] * num_x

    row_lower = np.empty(num_rows, dtype=np.float64)
    row_upper = np.empty(num_rows, dtype=np.float64)
    a_start = np.empty(num_rows + 1, dtype=np.int32)
    a_index = np.empty(num_nnz, dtype=np.int32)
    a_value = np.empty(num_nnz, dtype=np.float64)

    neg_inf = -highspy.kHighsInf
    r_idx = 0
    nz_idx = 0

    for u in range(num_nodes):
        nt = node_types[u]
        if nt == NODE_MAX:
            ch = children[u]
            x0 = max_x_start[u]
            deg = len(ch)

            # sum_{w in N(u)} x_{u,w} = 1
            a_start[r_idx] = nz_idx
            row_lower[r_idx] = 1.0
            row_upper[r_idx] = 1.0
            for k in range(deg):
                a_index[nz_idx] = x0 + k
                a_value[nz_idx] = 1.0
                nz_idx += 1
            r_idx += 1

            # v_u - v_w + 2 * x_{u,w} <= 2  (i.e. v_u <= v_w + 2*(1 - x_{u,w}))
            for k, w in enumerate(ch):
                a_start[r_idx] = nz_idx
                row_lower[r_idx] = neg_inf
                row_upper[r_idx] = 2.0
                a_index[nz_idx] = u
                a_value[nz_idx] = 1.0
                a_index[nz_idx + 1] = w
                a_value[nz_idx + 1] = -1.0
                a_index[nz_idx + 2] = x0 + k
                a_value[nz_idx + 2] = 2.0
                nz_idx += 3
                r_idx += 1

        elif nt == NODE_MIN:
            ch = children[u]
            # v_u - v_w <= 0  (i.e. v_u <= v_w)
            for w in ch:
                a_start[r_idx] = nz_idx
                row_lower[r_idx] = neg_inf
                row_upper[r_idx] = 0.0
                a_index[nz_idx] = u
                a_value[nz_idx] = 1.0
                a_index[nz_idx + 1] = w
                a_value[nz_idx + 1] = -1.0
                nz_idx += 2
                r_idx += 1

    a_start[r_idx] = nz_idx

    lp = highspy.HighsLp()
    lp.num_col_ = num_cols
    lp.num_row_ = num_rows
    lp.col_cost_ = col_cost
    lp.col_lower_ = col_lower
    lp.col_upper_ = col_upper
    lp.row_lower_ = row_lower
    lp.row_upper_ = row_upper
    lp.integrality_ = integrality
    lp.sense_ = highspy.ObjSense.kMaximize
    lp.a_matrix_.format_ = highspy.MatrixFormat.kRowwise
    lp.a_matrix_.start_ = a_start
    lp.a_matrix_.index_ = a_index
    lp.a_matrix_.value_ = a_value

    h = highspy.Highs()
    h.setOptionValue("output_flag", False)
    h.setOptionValue("log_to_console", False)
    h.setOptionValue("mip_rel_gap", 0.0)
    h.setOptionValue("mip_abs_gap", 1e-9)
    h.setOptionValue("threads", 1)
    if time_limit is not None:
        h.setOptionValue("time_limit", max(0.001, float(time_limit)))

    h.passModel(lp)
    h.run()

    status = h.getModelStatus()
    info = h.getInfo()
    sol_values: Optional[np.ndarray] = None
    if info.primal_solution_status == highspy.SolutionStatus.kSolutionStatusFeasible:
        sol_values = np.asarray(h.getSolution().col_value, dtype=np.float64)

    return status, sol_values


def _quantize_bound(val: float) -> int:
    """Snap a mathematically discrete value in {-1, 0, +1} safely."""
    if val > 0.5:
        return 1
    if val < -0.5:
        return -1
    return 0


def solve_mip_exact(
    fen: str,
    time_limit: Optional[float] = 3.0,
    move_history_uci: Optional[List[str]] = None,
    initial_fen: Optional[str] = None,
    max_horizon: Optional[int] = None,
) -> Dict:
    """Solve chess position `fen` using the Exact Anytime MIP algorithm."""
    start_time = time.monotonic()
    has_limit = time_limit is not None and time_limit > 0
    deadline = (start_time + float(time_limit)) if has_limit else None

    if move_history_uci:
        board = chess.Board(initial_fen) if initial_fen else chess.Board()
        for uci in move_history_uci:
            board.push_uci(uci)
    else:
        board = chess.Board(fen)

    legal_moves = list(board.generate_legal_moves())
    init_counts = _compute_initial_rev_counts(board)
    root_term = _exact_terminal_value(
        board, board.turn, init_counts[board._transposition_key()], legal_moves=legal_moves
    )
    if root_term is not None:
        if root_term == 1.0:
            st = "PROVEN_WIN"
        elif root_term == -1.0:
            st = "PROVEN_LOSS"
        else:
            st = "PROVEN_DRAW"
        return {
            "best_move_uci": None,
            "status": st,
            "max_depth_completed": 0,
            "elapsed_seconds": round(time.monotonic() - start_time, 6),
            "move_bounds": {},
            "nodes_last_tree": 1,
            "horizon_nodes_last_tree": 0,
        }

    # Initialize exact bounds L[a] = -1, U[a] = +1 for all a in A(s_0)
    L: Dict[str, int] = {m.uci(): -1 for m in legal_moves}
    U: Dict[str, int] = {m.uci(): 1 for m in legal_moves}
    resolved_moves: Dict[str, int] = {}

    best_move_uci: str = legal_moves[0].uci()
    status = "TIME_LIMIT_REACHED"
    max_depth_completed = 0
    last_tree_nodes = 1
    last_horizon_nodes = len(legal_moves)

    T = 1
    while True:
        if max_horizon is not None and T > max_horizon:
            break

        if deadline is not None:
            remaining = deadline - time.monotonic()
            if remaining <= 0.002:
                break
        else:
            remaining = None

        candidates = [m for m in legal_moves if U[m.uci()] > -1]
        if not candidates:
            status = "PROVEN_LOSS"
            break

        tree = _build_game_tree(board, candidates, resolved_moves, T, deadline)
        if tree.aborted_by_timeout:
            break

        last_tree_nodes = tree.num_nodes
        last_horizon_nodes = len(tree.horizon_nodes)

        # --- Step A: Pessimistic MIP (v_u = -1 for u in V_HOR) ---
        if deadline is not None:
            remaining = deadline - time.monotonic()
            if remaining <= 0.002:
                break
        else:
            remaining = None

        pess_status, pess_sol = _solve_mip_instance(tree, horizon_value=-1.0, time_limit=remaining)

        if pess_sol is not None:
            for uci, child_id in tree.root_move_children:
                lb = _quantize_bound(float(pess_sol[child_id]))
                if lb > L[uci]:
                    L[uci] = lb
                    if lb == 1:
                        best_move_uci = uci

            root_pess = _quantize_bound(float(pess_sol[tree.root_id]))
            if root_pess == 1:
                for uci, child_id in tree.root_move_children:
                    if L[uci] == 1:
                        best_move_uci = uci
                        break
                status = "PROVEN_WIN"
                if pess_status == highspy.HighsModelStatus.kOptimal:
                    max_depth_completed = T
                break

        if pess_status != highspy.HighsModelStatus.kOptimal:
            break

        # If V_HOR is empty, the entire subtree terminated in real FIDE outcomes!
        if not tree.horizon_nodes:
            for uci, child_id in tree.root_move_children:
                exact_val = _quantize_bound(float(pess_sol[child_id]))
                L[uci] = exact_val
                U[uci] = exact_val
                resolved_moves[uci] = exact_val
            max_depth_completed = T
            max_val = max(L.values())
            if max_val == 1:
                status = "PROVEN_WIN"
            elif max_val == 0:
                status = "PROVEN_DRAW"
            else:
                status = "PROVEN_LOSS"
            break

        # --- Step B: Optimistic MIP (v_u = +1 for u in V_HOR) ---
        if deadline is not None:
            remaining = deadline - time.monotonic()
            if remaining <= 0.002:
                break
        else:
            remaining = None

        opt_status, opt_sol = _solve_mip_instance(tree, horizon_value=1.0, time_limit=remaining)

        if opt_status != highspy.HighsModelStatus.kOptimal or opt_sol is None:
            break

        for uci, child_id in tree.root_move_children:
            ub = _quantize_bound(float(opt_sol[child_id]))
            if ub < U[uci]:
                U[uci] = ub
            if L[uci] == U[uci]:
                resolved_moves[uci] = L[uci]

        max_depth_completed = T

        max_L = max(L.values())
        max_U = max(U.values())

        if max_L == 1:
            status = "PROVEN_WIN"
            break
        if max_U == -1:
            status = "PROVEN_LOSS"
            break
        if max_L == 0 and max_U == 0:
            status = "PROVEN_DRAW"
            break

        T += 1

    # Lexicographic selection of best move by (L[a], U[a]) descending
    best_move_uci = max(
        (m.uci() for m in legal_moves),
        key=lambda uci: (L[uci], U[uci]),
    )

    elapsed = time.monotonic() - start_time
    return {
        "best_move_uci": best_move_uci,
        "status": status,
        "max_depth_completed": max_depth_completed,
        "elapsed_seconds": round(elapsed, 6),
        "move_bounds": {m.uci(): [L[m.uci()], U[m.uci()]] for m in legal_moves},
        "nodes_last_tree": last_tree_nodes,
        "horizon_nodes_last_tree": last_horizon_nodes,
    }


if __name__ == "__main__":
    fen_arg = sys.argv[1] if len(sys.argv) > 1 else chess.STARTING_FEN
    tl_arg = float(sys.argv[2]) if len(sys.argv) > 2 else 3.0
    result = solve_mip_exact(fen_arg, time_limit=tl_arg)
    print(json.dumps(result, indent=2))
