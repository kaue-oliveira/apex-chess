"""Post-Game Analyzer, Opening Classifier, Move Quality Grader & Auto-Puzzle Extractor.

Uses our own hand-crafted v5 C++ engines (no external engines) to evaluate every ply,
classify moves (Brilhante, Excelente, Bom, Imprecisão, Erro, Blunder), score the 5
Pentagon axes (Abertura, Tática, Estratégia, Finais, Defesa), diagnose recurring weak
spots in Portuguese, and extract mistakes into the user's spaced-repetition puzzle queue.
"""

from __future__ import annotations

import math
from typing import Any, Dict, List, Optional, Tuple

import chess

# Compact built-in opening classifier (UCI prefix -> Portuguese opening name)
OPENING_PREFIXES: List[Tuple[Tuple[str, ...], str]] = [
    (("e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6"), "Defesa Siciliana — Najdorf"),
    (("e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "g7g6"), "Defesa Siciliana — Dragão"),
    (("e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e5"), "Defesa Siciliana — Sveshnikov"),
    (("e2e4", "c7c5", "d2d4", "c5d4", "c2c3"), "Gambito Smith-Morra"),
    (("e2e4", "c7c5"), "Defesa Siciliana"),
    (("e2e4", "e7e5", "f2f4"), "Gambito do Rei"),
    (("e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "b2b4"), "Gambito Evans"),
    (("e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "f3g5"), "Ataque Fegatello / Dois Cavalos"),
    (("e2e4", "e7e5", "g1f3", "b8c6", "f1c4"), "Abertura Italiana"),
    (("e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8f6"), "Abertura Espanhola (Ruy Lopez) — Berlim"),
    (("e2e4", "e7e5", "g1f3", "b8c6", "f1b5"), "Abertura Espanhola (Ruy Lopez)"),
    (("e2e4", "e7e5", "g1f3", "b8c6", "d2d4"), "Abertura Escocesa"),
    (("e2e4", "e7e5", "g1f3", "g8f6"), "Defesa Petrov"),
    (("e2e4", "e7e5", "d2d4", "e5d4", "c2c3"), "Gambito Dinamarquês"),
    (("e2e4", "e7e5", "b1c3"), "Abertura Vienense"),
    (("e2e4", "e7e5"), "Abertura do Peão do Rei"),
    (("e2e4", "e7e6", "d2d4", "d7d5"), "Defesa Francesa"),
    (("e2e4", "e7e6"), "Defesa Francesa"),
    (("e2e4", "c7c6", "d2d4", "d7d5"), "Defesa Caro-Kann"),
    (("e2e4", "c7c6"), "Defesa Caro-Kann"),
    (("e2e4", "d7d5"), "Defesa Escandinava"),
    (("e2e4", "d7d6"), "Defesa Pirc"),
    (("d2d4", "d7d5", "c2c4", "c7c6"), "Defesa Eslava"),
    (("d2d4", "d7d5", "c2c4", "d5c4"), "Gambito da Dama Aceito"),
    (("d2d4", "d7d5", "c2c4", "e7e6"), "Gambito da Dama Recusado"),
    (("d2d4", "d7d5", "c2c4"), "Gambito da Dama"),
    (("d2d4", "d7d5", "c1f4"), "Sistema Londres"),
    (("d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4"), "Defesa Nimzo-Índia"),
    (("d2d4", "g8f6", "c2c4", "e7e6", "g2g3"), "Abertura Catalã"),
    (("d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5"), "Defesa Grünfeld"),
    (("d2d4", "g8f6", "c2c4", "g7g6"), "Defesa Índia do Rei"),
    (("d2d4", "g8f6", "c2c4", "c7c5", "d4d5", "b7b5"), "Gambito Benko"),
    (("d2d4", "g8f6", "c1f4"), "Sistema Londres"),
    (("d2d4", "g8f6"), "Defesas Índias"),
    (("d2d4", "d7d5"), "Abertura do Peão da Dama"),
    (("c2c4",), "Abertura Inglesa"),
    (("g1f3",), "Abertura Réti"),
]

PIECE_PT_NAME = {
    chess.PAWN: "peão",
    chess.KNIGHT: "cavalo",
    chess.BISHOP: "bispo",
    chess.ROOK: "torre",
    chess.QUEEN: "dama",
    chess.KING: "rei",
}
PIECE_VAL = {chess.PAWN: 1, chess.KNIGHT: 3, chess.BISHOP: 3, chess.ROOK: 5, chess.QUEEN: 9, chess.KING: 0}


def detect_opening(moves_uci: List[str]) -> str:
    mv_tuple = tuple(moves_uci)
    for prefix, name in OPENING_PREFIXES:
        if len(mv_tuple) >= len(prefix) and mv_tuple[: len(prefix)] == prefix:
            return name
    return "Abertura Livre / Posição Personalizada"


def cp_to_win_pct(cp: int) -> float:
    """Standard smooth centipawn -> winning percentage [0..100] (Lichess/Stockfish WDL curve)."""
    clamped = max(-2500, min(2500, cp))
    return 50.0 + 50.0 * (2.0 / (1.0 + math.exp(-0.00368208 * clamped)) - 1.0)


def score_to_white_cp(score_type: str, score_value: int, turn_is_white: bool) -> int:
    if score_type == "mate":
        if score_value == 0:
            raw = -10000
        else:
            raw = 10000 - abs(score_value) * 10 if score_value > 0 else -(10000 - abs(score_value) * 10)
    else:
        raw = int(score_value)
    return raw if turn_is_white else -raw


def _board_phase(board: chess.Board, ply_idx: int) -> str:
    non_king_pieces = len(board.piece_map()) - 2
    queens = len(board.pieces(chess.QUEEN, chess.WHITE)) + len(board.pieces(chess.QUEEN, chess.BLACK))
    if ply_idx < 18 and non_king_pieces >= 22:
        return "opening"
    if non_king_pieces <= 10 or (queens == 0 and non_king_pieces <= 14):
        return "endgame"
    return "middlegame"


def _material_balance(board: chess.Board, color: chess.Color) -> int:
    s = 0
    for pt, v in PIECE_VAL.items():
        s += (len(board.pieces(pt, color)) - len(board.pieces(pt, not color))) * v
    return s


def _explain_move(
    board_before: chess.Board,
    played_mv: chess.Move,
    best_mv: Optional[chess.Move],
    best_san: str,
    played_san: str,
    quality: str,
    phase: str,
    cp_loss: int,
    eval_before_stm: int,
    eval_after_stm: int,
    best_pv_san: List[str],
) -> Tuple[str, str]:
    """Generate a human-readable Portuguese explanation and primary weakness theme."""
    pv_hint = f" (linha: {' '.join(best_pv_san[:5])})" if best_pv_san else ""
    if quality == "brilliant":
        return "tactics", f"Lance brilhante ({played_san})! Encontrou uma ideia forçada de alto nível."
    if quality == "excellent":
        return phase if phase != "middlegame" else "strategy", f"Excelente lance ({played_san}) — escolha precisa da engine."
    if quality == "good":
        return phase if phase != "middlegame" else "strategy", f"Bom lance ({played_san}), mantém a posição sólida."

    # Diagnose WHY an inaccuracy / mistake / blunder happened!
    if eval_after_stm <= -8000 and eval_before_stm > -8000:
        return "defense", f"Permitiu xeque-mate forçado após {played_san}! A defesa correta era {best_san}{pv_hint}."
    if eval_before_stm >= 8000 and eval_after_stm < 5000:
        return "tactics", f"Deixou escapar um xeque-mate forçado! {best_san} finalizava a partida{pv_hint}."

    # Check if the played move hung a piece on the destination square (attacked and undefended/under-defended)
    b_after = board_before.copy()
    b_after.push(played_mv)
    moved_pc = b_after.piece_at(played_mv.to_square)
    us = board_before.turn
    them = not us
    if moved_pc and moved_pc.piece_type != chess.PAWN:
        attackers = b_after.attackers(them, played_mv.to_square)
        defenders = b_after.attackers(us, played_mv.to_square)
        if attackers and (not defenders or any(PIECE_VAL[b_after.piece_at(sq).piece_type] < PIECE_VAL[moved_pc.piece_type] for sq in attackers if b_after.piece_at(sq))):
            pname = PIECE_PT_NAME[moved_pc.piece_type]
            return "tactics", f"{played_san} deixou o(a) {pname} vulnerável em {chess.square_name(played_mv.to_square)} (-{cp_loss/100:.1f} peões). Prefira {best_san}{pv_hint}."

    # Missed tactical capture / check?
    if best_mv and (board_before.is_capture(best_mv) or board_before.gives_check(best_mv)):
        if eval_before_stm <= -100:
            return "defense", f"Sob pressão, {best_san} era o recurso defensivo tático necessário{pv_hint}."
        return "tactics", f"Perdeu um golpe tático: {best_san} ganhava vantagem clara (-{cp_loss/100:.1f} peões){pv_hint}."

    if eval_before_stm <= -120:
        return "defense", f"Em posição difícil, {played_san} facilitou o ataque adversário. O melhor recurso defensivo era {best_san}{pv_hint}."
    if phase == "opening":
        return "opening", f"Imprecisão na abertura ({played_san}): {best_san} desenvolvia com mais harmonia e controle central{pv_hint}."
    if phase == "endgame":
        return "endgame", f"Erro técnico no final ({played_san}, -{cp_loss/100:.1f} peões): {best_san} mantinha a técnica exata{pv_hint}."
    return "strategy", f"Decisão posicional imprecisa ({played_san}, -{cp_loss/100:.1f} peões): {best_san} garantia plano superior{pv_hint}."


def analyze_game(
    engine_manager: Any,
    initial_fen: str,
    moves_uci: List[str],
    user_color: str = "white",
    time_per_ply_s: float = 0.14,
) -> Dict[str, Any]:
    """Run full move-by-move analysis using our own hand-crafted v5 engine."""
    board = chess.Board(initial_fen)
    opening_name = detect_opening(moves_uci) if initial_fen == chess.STARTING_FEN else "Posição Personalizada"

    # Dedicated analyzer engine (uses Valkyrie-X v5 with OwnBook disabled for pure objective eval!)
    eng = engine_manager._get_uci("trainer_analyzer", "valkyrie")
    eng.new_game()

    # Evaluate every position from ply 0..N
    pos_evals: List[Dict[str, Any]] = []
    hist_so_far: List[str] = []

    def eval_current_pos(b: chess.Board, h: List[str]) -> Dict[str, Any]:
        if b.is_checkmate():
            w_cp = -10000 if b.turn == chess.WHITE else 10000
            return {"white_cp": w_cp, "best_uci": None, "pv_uci": [], "pv_san": [], "score_type": "mate", "score_value": 0}
        if b.is_stalemate() or b.is_insufficient_material() or b.is_repetition(3) or b.halfmove_clock >= 100:
            return {"white_cp": 0, "best_uci": None, "pv_uci": [], "pv_san": [], "score_type": "cp", "score_value": 0}
        res = eng.search(initial_fen, h, time_per_ply_s)
        w_cp = score_to_white_cp(res["score_type"], res["score_value"], b.turn == chess.WHITE)
        pv_san = engine_manager._pv_to_san(b.fen(), res.get("pv_uci", []))
        return {
            "white_cp": w_cp,
            "best_uci": res["best_move_uci"],
            "pv_uci": res.get("pv_uci", []),
            "pv_san": pv_san,
            "score_type": res["score_type"],
            "score_value": res["score_value"],
        }

    # Initial position eval
    pos_evals.append(eval_current_pos(board, hist_so_far))
    boards_before: List[chess.Board] = []
    moves_san: List[str] = []

    for uci in moves_uci:
        mv = chess.Move.from_uci(uci)
        if mv not in board.legal_moves:
            break
        boards_before.append(board.copy())
        moves_san.append(board.san(mv))
        board.push(mv)
        hist_so_far.append(uci)
        pos_evals.append(eval_current_pos(board, hist_so_far))

    # Grade every ply
    move_analyses: List[Dict[str, Any]] = []
    extracted_puzzles: List[Dict[str, Any]] = []

    counts = {"brilliant": 0, "excellent": 0, "good": 0, "inaccuracy": 0, "mistake": 0, "blunder": 0}
    user_accs_w: List[Tuple[float, float]] = []  # (move_acc, weight)
    user_cpl: List[int] = []
    axis_buckets: Dict[str, List[Tuple[float, float]]] = {
        "opening": [],
        "tactics": [],
        "strategy": [],
        "endgame": [],
        "defense": [],
    }
    theme_errors: Dict[str, int] = {"opening": 0, "tactics": 0, "strategy": 0, "endgame": 0, "defense": 0}

    for i, uci in enumerate(hist_so_far):
        b_pre = boards_before[i]
        mv = chess.Move.from_uci(uci)
        san = moves_san[i]
        mover_is_white = (b_pre.turn == chess.WHITE)
        mover_color = "white" if mover_is_white else "black"

        pre = pos_evals[i]
        post = pos_evals[i + 1]

        eval_before_stm = pre["white_cp"] if mover_is_white else -pre["white_cp"]
        eval_after_stm = post["white_cp"] if mover_is_white else -post["white_cp"]

        win_before = cp_to_win_pct(eval_before_stm)
        win_after = cp_to_win_pct(eval_after_stm)
        win_loss = max(0.0, win_before - win_after)
        cp_loss = max(0, min(1500, eval_before_stm - eval_after_stm))

        best_uci = pre["best_uci"]
        best_mv = chess.Move.from_uci(best_uci) if best_uci else None
        best_san = b_pre.san(best_mv) if (best_mv and best_mv in b_pre.legal_moves) else (best_uci or san)

        # Detect mate blunders / missed mates explicitly (WDL curve saturates when already losing!)
        blundered_into_mate = (eval_after_stm <= -8000 and eval_before_stm > -8000 and best_uci != uci)
        missed_forced_mate = (eval_before_stm >= 8000 and eval_after_stm < 5000 and best_uci != uci)

        # Combine Lichess WDL accuracy with centipawn safeguard so huge material/mate blunders never score 99%
        wdl_acc = max(0.0, min(100.0, 103.1668 * math.exp(-0.04354 * win_loss) - 3.1669))
        cp_acc = 100.0 * math.exp(-0.0042 * cp_loss)
        if blundered_into_mate:
            move_acc = min(wdl_acc, 10.0)
        elif missed_forced_mate:
            move_acc = min(wdl_acc, 20.0)
        elif abs(eval_before_stm) < 800:
            move_acc = min(wdl_acc, 0.55 * wdl_acc + 0.45 * cp_acc)
        elif cp_loss >= 150:
            move_acc = min(wdl_acc, cp_acc + 15.0)
        else:
            move_acc = wdl_acc
        move_acc = max(0.0, min(100.0, move_acc))

        # Detect Brilliant move: matches top engine choice, sacrifices material or gives check/tactical blow, keeps >= +150 cp!
        b_post = b_pre.copy()
        b_post.push(mv)
        mat_drop = _material_balance(b_pre, b_pre.turn) - _material_balance(b_post, b_pre.turn)
        is_sac = mat_drop >= 2 or (not b_pre.is_capture(mv) and b_post.attackers(not b_pre.turn, mv.to_square) and not b_post.attackers(b_pre.turn, mv.to_square) and PIECE_VAL[b_post.piece_at(mv.to_square).piece_type] >= 3)

        if blundered_into_mate or missed_forced_mate:
            quality = "blunder"
            symbol = "??"
        elif best_uci == uci and is_sac and eval_after_stm >= 150 and i >= 6:
            quality = "brilliant"
            symbol = "!!"
        elif best_uci == uci or (win_loss <= 1.8 and cp_loss <= 25):
            quality = "excellent"
            symbol = "!"
        elif win_loss <= 5.0 and cp_loss <= 65:
            quality = "good"
            symbol = ""
        elif win_loss <= 11.0 and cp_loss <= 135:
            quality = "inaccuracy"
            symbol = "?!"
        elif win_loss <= 21.0 and cp_loss <= 280:
            quality = "mistake"
            symbol = "?"
        else:
            quality = "blunder"
            symbol = "??"

        phase = _board_phase(b_pre, i)
        theme, explanation = _explain_move(
            b_pre, mv, best_mv, best_san, san, quality, phase, cp_loss,
            eval_before_stm, eval_after_stm, pre["pv_san"]
        )

        move_analyses.append({
            "ply": i + 1,
            "move_number": (i // 2) + 1,
            "side": mover_color,
            "fen_before": b_pre.fen(),
            "fen_after": b_post.fen(),
            "uci": uci,
            "san": san,
            "best_uci": best_uci or uci,
            "best_san": best_san,
            "eval_white_cp": post["white_cp"],
            "eval_before_white_cp": pre["white_cp"],
            "cp_loss": cp_loss,
            "win_loss": round(win_loss, 1),
            "accuracy": round(move_acc, 1),
            "quality": quality,
            "symbol": symbol,
            "phase": phase,
            "theme": theme,
            "explanation": explanation,
            "pv_san": pre["pv_san"][:6],
        })

        # Track metrics for the target user side (or both if human_vs_human)
        is_user_move = (user_color == "both") or (mover_color == user_color)
        if is_user_move:
            counts[quality] += 1
            n_legal = b_pre.legal_moves.count()
            # Weight moves realistically: forced/already-mated moves don't inflate accuracy; blunders carry full weight!
            if n_legal <= 1:
                mv_weight = 0.0
            elif eval_before_stm <= -8000:
                mv_weight = 0.05
            elif quality == "blunder":
                mv_weight = 1.6
            elif quality == "mistake":
                mv_weight = 1.25
            elif abs(eval_before_stm) >= 700:
                mv_weight = 0.20
            else:
                mv_weight = 1.0

            if mv_weight > 0.0:
                user_accs_w.append((move_acc, mv_weight))
            user_cpl.append(cp_loss)

            # Populate 5 radar axes (weighted identically so dead-lost moves don't inflate Defense!)
            if mv_weight > 0.0:
                if phase == "opening":
                    axis_buckets["opening"].append((move_acc, mv_weight))
                elif phase == "endgame":
                    axis_buckets["endgame"].append((move_acc, mv_weight))
                else:
                    if best_mv and (b_pre.is_capture(best_mv) or b_pre.gives_check(best_mv) or abs(eval_before_stm) >= 350):
                        axis_buckets["tactics"].append((move_acc, mv_weight))
                    else:
                        axis_buckets["strategy"].append((move_acc, mv_weight))

                if eval_before_stm <= -80 or b_pre.is_check():
                    axis_buckets["defense"].append((move_acc, mv_weight))
                if quality == "blunder" and theme == "tactics":
                    axis_buckets["tactics"].append((move_acc, mv_weight))

            if quality in ("mistake", "blunder"):
                theme_errors[theme] = theme_errors.get(theme, 0) + (2 if quality == "blunder" else 1)
                # Extract auto-puzzle if best move is distinct and meaningful!
                if best_uci and best_uci != uci and cp_loss >= 140 and abs(eval_before_stm) < 9500:
                    extracted_puzzles.append({
                        "fen": b_pre.fen(),
                        "side_to_move": mover_color,
                        "best_move_uci": best_uci,
                        "best_move_san": best_san,
                        "played_move_uci": uci,
                        "played_move_san": san,
                        "cp_loss": cp_loss,
                        "theme": theme,
                        "explanation": explanation,
                    })

    def _blend_weighted_acc(pairs: List[Tuple[float, float]]) -> float:
        tot_w = sum(w for _, w in pairs)
        if tot_w <= 1e-9:
            return 50.0
        w_mean = sum(a * w for a, w in pairs) / tot_w
        h_mean = tot_w / sum(w / max(8.0, a) for a, w in pairs)
        return round(0.55 * w_mean + 0.45 * h_mean, 1)

    overall_acc = _blend_weighted_acc(user_accs_w) if user_accs_w else 50.0
    overall_acpl = round(sum(user_cpl) / len(user_cpl), 1) if user_cpl else 0.0

    phase_scores: Dict[str, Optional[float]] = {}
    for axis, vals in axis_buckets.items():
        phase_scores[axis] = _blend_weighted_acc(vals) if vals else None

    # Build top human-friendly weakness insights
    weaknesses: List[Dict[str, Any]] = []
    axis_pt = {
        "opening": ("Abertura", "Pratique princípios de desenvolvimento, controle do centro e roque rápido."),
        "tactics": ("Tática & Cálculo", "Treine checagem de xeques, capturas e peças sem defesa antes de cada lance."),
        "strategy": ("Estratégia & Posicional", "Foque em melhorar a pior peça, controlar casas fracas e planejar rupturas."),
        "endgame": ("Finais & Técnica", "Treine oposição de reis, peões passados e atividade da torre nos finais."),
        "defense": ("Defesa & Segurança do Rei", "Sob ataque, busque trocas de peças atacantes e contra-jogo central."),
    }
    ranked_themes = sorted(theme_errors.items(), key=lambda x: x[1], reverse=True)
    for t_key, err_score in ranked_themes:
        if err_score > 0:
            lbl, tip = axis_pt[t_key]
            weaknesses.append({
                "axis": t_key,
                "label": lbl,
                "severity": err_score,
                "tip": tip,
            })
    if not weaknesses:
        weaknesses.append({
            "axis": "strategy",
            "label": "Partida Sólida!",
            "severity": 0,
            "tip": "Nenhum erro grave detectado — tente subir o nível de ELO da IA para se desafiar ainda mais.",
        })

    return {
        "opening_name": opening_name,
        "summary": {
            "accuracy_pct": overall_acc,
            "acpl": overall_acpl,
            "counts": counts,
            "phase_scores": phase_scores,
            "weaknesses": weaknesses[:3],
            "puzzles_created": len(extracted_puzzles),
        },
        "moves": move_analyses,
        "extracted_puzzles": extracted_puzzles[:8],  # Top 8 most instructive mistakes per game
    }
