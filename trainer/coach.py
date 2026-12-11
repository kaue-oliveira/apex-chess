"""Adaptive ELO Sparring, Personalized Training Plan, 18 Curated Thematic Drills & Live Coach Hints."""

from __future__ import annotations

import math
import random
from typing import Any, Dict, List, Optional

import chess

# ============================================================
# Curated Library of 18 Verified Thematic Interactive Drills
# Covering all 5 Pentagon Axes: opening, tactics, strategy, endgame, defense
# ============================================================
THEMATIC_DRILLS: List[Dict[str, Any]] = [
    # --- TÁTICA & CÁLCULO ---
    {
        "id": "tac_opera_mate",
        "category": "tactics",
        "title": "Sacrifício da Ópera (Paul Morphy)",
        "difficulty_elo": 1200,
        "fen": "4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["b3b8"],
        "objective": "Encontre o sacrifício de Dama que força mate em 2 lances!",
        "hint_1": "Olhe para a coluna 'd' aberta e a cravada no cavalo de d7. Sua Dama pode desviar esse cavalo.",
        "hint_2": "A casa-chave é b8: após o sacrifício, a torre em d1 dará mate no corredor!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_smothered_m2",
        "category": "tactics",
        "title": "Mate Sufocado Clássico",
        "difficulty_elo": 1350,
        "fen": "r4r1k/6pp/7N/8/8/1Q6/8/7K w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["b3g8"],
        "objective": "O rei preto está preso no canto. Execute o sacrifício de Dama do mate sufocado!",
        "hint_1": "Sua Dama pode forçar a torre preta a trancar o próprio rei em h8.",
        "hint_2": "Jogue Dg8+! Se as Pretas tomarem de torre (Txg8), Cf7# é mate sufocado.",
        "opponent_engine": "tal",
    },
    {
        "id": "tac_wac001_qg6",
        "category": "tactics",
        "title": "Desvio Mortal no Roque (WAC.001)",
        "difficulty_elo": 1650,
        "fen": "2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["g3g6"],
        "objective": "Encontre o golpe devastador de Dama que cria ameaças imparáveis de mate em h7 e g7.",
        "hint_1": "O peão de f7 está sobrecarregado e o cavalo de f6 corta fugas do rei em h8.",
        "hint_2": "Considere colocar a Dama em g6! Se fxg6, Cxg6# é xeque-mate.",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_greek_gift",
        "category": "tactics",
        "title": "Sacrifício Grego Clássico (Bxh7+!)",
        "difficulty_elo": 1500,
        "fen": "r1bq1rk1/pppn1ppp/4pn2/3p4/3P4/2NBPN2/PPP2PPP/R1BQ1RK1 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["e3e4", "c3e4", "d3h7"],
        "objective": "Abra o centro e lance um ataque decisivo contra o roque preto contra a IA.",
        "hint_1": "Rupturas centrais (e4!) abrem diagonais para seus bispos apontados ao roque.",
        "hint_2": "Prepare e4 ou ataque direto na ala do rei mantendo desenvolvimento máximo.",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_back_rank",
        "category": "tactics",
        "title": "Mate do Corredor e Desvio",
        "difficulty_elo": 1150,
        "fen": "3r2k1/p4ppp/8/8/8/8/P4PPP/3R2K1 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["d1d8"],
        "objective": "Explore a fraqueza da 8ª fileira das Pretas imediatamente!",
        "hint_1": "O rei preto não tem casa de fuga ('luft') na 7ª fileira.",
        "hint_2": "Txd8# é xeque-mate imediato!",
        "opponent_engine": "titan",
    },
    # --- FINAIS & TÉCNICA ---
    {
        "id": "end_kpk_opp",
        "category": "endgame",
        "title": "Final KPK: Oposição Direta (Bitbase Exata)",
        "difficulty_elo": 1100,
        "fen": "8/3k4/8/8/3PK3/8/8/8 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["e4d5", "e4e5"],
        "objective": "Converta a vantagem e promova o peão! Cuidado: 1.d5?? empata na hora.",
        "hint_1": "Em finais de rei e peão, o REI precisa ir na frente do peão para dominar as casas-chave!",
        "hint_2": "Jogue Re5! ou Rd5! ocupando a 5ª fileira antes de avançar o peão.",
        "opponent_engine": "mip_apex",
    },
    {
        "id": "end_kpk_only",
        "category": "endgame",
        "title": "Final KPK: Lance Único de Oposição",
        "difficulty_elo": 1400,
        "fen": "8/8/4k3/8/3P4/4K3/8/8 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["e3e4"],
        "objective": "Existe apenas UM lance vencedor nesta posição. Encontre-o para tomar a oposição!",
        "hint_1": "Você precisa ficar cara a cara com o rei preto com 1 casa entre os reis.",
        "hint_2": "Re4! toma a oposição direta e força o rei preto a ceder espaço.",
        "opponent_engine": "mip_apex",
    },
    {
        "id": "end_lucena",
        "category": "endgame",
        "title": "Posição de Lucena (Construindo a Ponte)",
        "difficulty_elo": 1600,
        "fen": "1K1k4/1P6/8/8/8/8/r7/2R5 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["c1d1", "c1c4"],
        "objective": "Posição clássica de Lucena: corte o rei preto e construa a ponte na 4ª fileira para vencer!",
        "hint_1": "Primeiro afaste o rei preto da coluna do peão com xeque, depois leve sua torre para a 4ª fileira.",
        "hint_2": "Td1+! empurra o rei para a coluna 'e', preparando Tc4! (a ponte) para bloquear os xeques.",
        "opponent_engine": "titan",
    },
    {
        "id": "end_philidor_draw",
        "category": "endgame",
        "title": "Defesa de Philidor (Segure o Empate!)",
        "difficulty_elo": 1550,
        "fen": "4k3/R7/8/4PK2/8/8/r7/8 b - - 0 1",
        "goal_type": "play_draw",
        "accepted_uci": ["a2a6", "a2b2"],
        "objective": "Você tem um peão a menos no final de torres. Use a técnica de Philidor para empatar contra a IA!",
        "hint_1": "Mantenha sua torre na 6ª fileira (3ª das Pretas) para impedir o rei branco de avançar.",
        "hint_2": "Ta6! Quando o peão avançar para e6, desça a torre para a 1ª fileira e dê xeques por trás!",
        "opponent_engine": "titan",
    },
    # --- ABERTURA & DESENVOLVIMENTO ---
    {
        "id": "op_italian_center",
        "category": "opening",
        "title": "Abertura Italiana: Domínio do Centro",
        "difficulty_elo": 1150,
        "fen": "r1bqk1nr/pppp1ppp/2n5/2b1p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4",
        "goal_type": "play_win",
        "accepted_uci": ["c2c3", "e1g1", "b2b4", "d2d3"],
        "objective": "Jogue a partir da Italiana Clássica aplicando princípios de centro, roque e desenvolvimento!",
        "hint_1": "Prepare d4 com c3!, faça o roque (O-O) ou arrisque o Gambito Evans (b4!).",
        "hint_2": "c3 seguido de d4 constrói um centro ideal de peões com tempo sobre o bispo.",
        "opponent_engine": "titan",
    },
    {
        "id": "op_qgd_structure",
        "category": "opening",
        "title": "Gambito da Dama: Pressão Central",
        "difficulty_elo": 1350,
        "fen": "rnbqkb1r/ppp2ppp/4pn2/3p4/2PP4/2N5/PP2PPPP/R1BQKBNR w KQkq - 2 4",
        "goal_type": "play_win",
        "accepted_uci": ["c4d5", "g1f3", "c1g5"],
        "objective": "Desenvolva com harmonia e pressione o centro preto na estrutura do Gambito da Dama.",
        "hint_1": "Cravar o cavalo com Bg5 ou trocar em d5 + Cf3 mantém forte pressão posicional.",
        "hint_2": "cxd5 exd5 Bg5 é a Variante das Trocas clássica, muito instrutiva.",
        "opponent_engine": "titan",
    },
    {
        "id": "op_sicilian_dev",
        "category": "opening",
        "title": "Contra a Siciliana: Desenvolvimento Rápido",
        "difficulty_elo": 1400,
        "fen": "rnbqkbnr/pp2pppp/3p4/8/3NP3/8/PPP2PPP/RNBQKB1R w KQkq - 0 5",
        "goal_type": "play_win",
        "accepted_uci": ["b1c3", "f1b5", "c2c4"],
        "objective": "Aproveite sua vantagem de espaço na Siciliana Aberta desenvolvendo peças ativas.",
        "hint_1": "Desenvolva o cavalo da dama para c3 protegendo e4, ou jogue c4 (Maróczy).",
        "hint_2": "Cc3 seguido de Be3, f3 e Dd2 prepara um plano clássico de ataque.",
        "opponent_engine": "valkyrie",
    },
    # --- ESTRATÉGIA & POSICIONAL ---
    {
        "id": "str_good_knight",
        "category": "strategy",
        "title": "Posto Avançado & Bispo Mau",
        "difficulty_elo": 1450,
        "fen": "r2q1rk1/pp2bppp/2n1pn2/2pp4/3P4/2PBPN2/PP1N1PPP/R1BQ1RK1 w - - 0 9",
        "goal_type": "play_win",
        "accepted_uci": ["d4c5", "f3e5", "d1e2"],
        "objective": "Domine as casas centrais e ative suas peças melhorando o bispo de c1.",
        "hint_1": "Busque planos que liberem seu bispo de c1 (como dxc5 + e4 ou Ce5).",
        "hint_2": "dxc5 Bxc5 e4! ou De2 preparando e4 liberta todo o jogo das Brancas.",
        "opponent_engine": "titan",
    },
    {
        "id": "str_7th_rank",
        "category": "strategy",
        "title": "Invasão na 7ª Fileira",
        "difficulty_elo": 1300,
        "fen": "2r3k1/1p3ppp/p3p3/3p4/3P4/P3P3/1P3PPP/2R3K1 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["c1c8"],
        "objective": "Aproveite a coluna aberta 'c' para dominar o final de torres!",
        "hint_1": "Olhe para o final da coluna 'c' — quem controla a coluna aberta dita o jogo!",
        "hint_2": "Txc8# já dá mate do corredor na hora!",
        "opponent_engine": "titan",
    },
    {
        "id": "str_isolated_queen_pawn",
        "category": "strategy",
        "title": "Bloqueio do Peão Isolado (IQP)",
        "difficulty_elo": 1550,
        "fen": "r2q1rk1/pp2bppp/2n1pn2/3p4/8/1PN1PN2/PB2BPPP/R2Q1RK1 b - - 0 11",
        "goal_type": "play_win",
        "accepted_uci": ["a8c8", "d8a5", "e7d6"],
        "objective": "Jogue com as Pretas ativando torres e peças menores em torno do peão isolado em d5.",
        "hint_1": "Com peão isolado, evite trocas desnecessárias e busque jogo ativo de peças (Tac8, Bd6).",
        "hint_2": "Tac8 ocupa a coluna semiaberta e prepara pressão sobre c3.",
        "opponent_engine": "titan",
    },
    # --- DEFESA & SEGURANÇA DO REI ---
    {
        "id": "def_scholars_defense",
        "category": "defense",
        "title": "Neutralizando o Mate do Pastor",
        "difficulty_elo": 950,
        "fen": "r1bqkbnr/pppp1ppp/2n5/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 3 3",
        "goal_type": "find_best",
        "accepted_uci": ["g7g6"],
        "objective": "As Brancas ameaçam Qxf7#! Defenda o mate ganhando tempo sobre a Dama branca.",
        "hint_1": "Não jogue Cf6 (pois Dxe5+ ou captura f7 continua perigosa) — bloqueie a ação da Dama atacando-a!",
        "hint_2": "g6! ataca a Dama e fecha a 5ª fileira (depois de Df3, aí sim Cf6!).",
        "opponent_engine": "tal",
    },
    {
        "id": "def_kings_gambit",
        "category": "defense",
        "title": "Defesa Contra o Gambito do Rei (vs Tal)",
        "difficulty_elo": 1450,
        "fen": "rnbqkbnr/pppp1ppp/8/8/4Pp2/5N2/PPPP2PP/RNBQKB1R b KQkq - 1 3",
        "goal_type": "play_win",
        "accepted_uci": ["g7g5", "d7d5", "g8f6"],
        "objective": "Segure o ataque romântico de Tal-Romantic no Gambito do Rei e contra-ataque no centro!",
        "hint_1": "Contra o Gambito do Rei, d5! (contra-golpe central) ou g5/Cf6 são as defesas mais confiáveis.",
        "hint_2": "Jogue d5! devolvendo o peão em troca de desenvolvimento super rápido e rei seguro.",
        "opponent_engine": "tal",
    },
    {
        "id": "def_castling_escape",
        "category": "defense",
        "title": "Recurso Defensivo Sob Pressão",
        "difficulty_elo": 1500,
        "fen": "r1bqk2r/pppp1ppp/2n2n2/2b1p1N1/2B1P3/8/PPPP1PPP/RNBQK2R b KQkq - 5 4",
        "goal_type": "find_best",
        "accepted_uci": ["d7d5", "e8g8"],
        "objective": "As Brancas atacam f7 com Bispo e Cavalo! Encontre a defesa correta.",
        "hint_1": "Com o bispo em c5 já desenvolvido, o roque (O-O) ou o contra-ataque d5! salvam f7.",
        "hint_2": "O-O! defende f7 com a torre e coloca seu rei em segurança imediata.",
        "opponent_engine": "tal",
    },
]

# Verify every drill FEN at import time and merge expanded exercise bank (52 curated drills total!)
from trainer.exercises_extra import EXTRA_THEMATIC_DRILLS

THEMATIC_DRILLS.extend(EXTRA_THEMATIC_DRILLS)
for _d in THEMATIC_DRILLS:
    assert chess.Board(_d["fen"]).is_valid(), f"Invalid drill FEN: {_d['id']}"


def recommend_training_plan(profile: Dict[str, Any]) -> Dict[str, Any]:
    """Build a personalized training recommendation targeting the user's weakest Pentagon axis."""
    weak = profile["weakest_axis"]
    calibrated = bool(profile.get("elo_calibrated", True))
    elo = profile["estimated_elo"] if profile.get("estimated_elo") is not None else 1200
    axis = weak["key"]

    if not calibrated:
        matching_drills = [d for d in THEMATIC_DRILLS if d["category"] == "tactics"]
        return {
            "focus_title": "Partida de Calibração Inicial",
            "reason": "Jogue sua 1ª partida contra a IA para estimarmos seu ELO real (baseado na sua precisão e desempenho) e mapear os 5 eixos do seu Pentágono!",
            "recommended_engine": "titan",
            "recommended_mode": "human_white",
            "target_elo": 1200,
            "drill_category": "tactics",
            "weakest_axis": weak,
            "pending_puzzles": profile["pending_puzzles"],
            "suggested_drills": matching_drills[:3],
        }

    plan_map = {
        "opening": {
            "focus_title": "Fortalecer Aberturas & Desenvolvimento",
            "reason": f"Seu eixo de Abertura está em {weak['value']}/100 — melhorar os primeiros 10 lances evita posições perdidas cedo.",
            "recommended_engine": "titan",
            "recommended_mode": "human_white",
            "target_elo": max(900, min(2800, elo + 50)),
            "drill_category": "opening",
        },
        "tactics": {
            "focus_title": "Afiar Tática & Cálculo",
            "reason": f"Seu eixo de Tática está em {weak['value']}/100 — praticar golpes táticos e checar peças soltas vai subir seu ELO rápido.",
            "recommended_engine": "valkyrie",
            "recommended_mode": "human_white",
            "target_elo": max(900, min(2800, elo + 40)),
            "drill_category": "tactics",
        },
        "strategy": {
            "focus_title": "Evoluir Estratégia & Meio-Jogo",
            "reason": f"Seu eixo de Estratégia está em {weak['value']}/100 — sparring posicional contra o Titan-AB vai afiar seus planos.",
            "recommended_engine": "titan",
            "recommended_mode": "human_white",
            "target_elo": max(900, min(2800, elo + 60)),
            "drill_category": "strategy",
        },
        "endgame": {
            "focus_title": "Dominar Finais & Técnica de Conversão",
            "reason": f"Seu eixo de Finais está em {weak['value']}/100 — dominar oposição e finais de torre salva muitos pontos.",
            "recommended_engine": "mip_apex",
            "recommended_mode": "human_white",
            "target_elo": max(900, min(2800, elo + 40)),
            "drill_category": "endgame",
        },
        "defense": {
            "focus_title": "Blindar Defesa & Segurança do Rei",
            "reason": f"Seu eixo de Defesa está em {weak['value']}/100 — enfrentar os ataques do Tal-Romantic calibrado ao seu nível vai fortalecer sua frieza defensiva.",
            "recommended_engine": "tal",
            "recommended_mode": "human_black",
            "target_elo": max(900, min(2800, elo + 20)),
            "drill_category": "defense",
        },
    }
    rec = plan_map.get(axis, plan_map["tactics"])
    matching_drills = [d for d in THEMATIC_DRILLS if d["category"] == rec["drill_category"]]
    return {
        **rec,
        "weakest_axis": weak,
        "pending_puzzles": profile["pending_puzzles"],
        "suggested_drills": matching_drills[:3],
    }


def compute_adaptive_ai_move(
    engine_manager: Any,
    engine_id: str,
    side_slot: str,
    initial_fen: str,
    current_fen: str,
    move_history_uci: List[str],
    time_limit_s: float,
    target_elo: Optional[int] = None,
) -> Dict[str, Any]:
    """Play at full strength when target_elo is None or >= 2900; otherwise calibrate naturally to target_elo!"""
    if target_elo is None or target_elo >= 2900 or engine_id == "mip":
        return engine_manager.compute_move(engine_id, side_slot, initial_fen, current_fen, move_history_uci, time_limit_s)

    board = chess.Board(current_fen)
    legal_moves = list(board.legal_moves)
    if len(legal_moves) <= 1:
        return engine_manager.compute_move(engine_id, side_slot, initial_fen, current_fen, move_history_uci, min(time_limit_s, 0.25))

    # Map target_elo [700..2850] -> controlled search budget + human-like inaccuracy tolerance
    elo = max(700, min(2850, int(target_elo)))
    # At 2500+ play top move with scaled think time; below 2500 sample realistically from top candidate moves!
    if elo >= 2500:
        scaled_t = min(time_limit_s, 0.10 + ((elo - 2500) / 350.0) * min(0.8, time_limit_s))
        res = engine_manager.compute_move(engine_id, side_slot, initial_fen, current_fen, move_history_uci, max(0.06, scaled_t))
        res["calibrated_elo"] = elo
        return res

    # Fast top-move evaluation via our own hand-crafted engine
    base_eid = "valkyrie" if engine_id == "mip_apex" else engine_id
    eng = engine_manager._get_uci(f"adaptive_{side_slot}", base_eid)
    # 1. Get the engine's best move cleanly (very fast: 60-120ms)
    best_res = eng.search(initial_fen, move_history_uci, min(0.12, max(0.05, time_limit_s * 0.4)))
    best_uci = best_res["best_move_uci"]

    # Chance of playing the exact best move scales smoothly with ELO:
    # 800 -> ~30%, 1200 -> ~48%, 1600 -> ~65%, 2000 -> ~80%, 2400 -> ~93%
    p_best = min(0.95, max(0.25, 0.25 + (elo - 700) / 2450.0))
    if random.random() < p_best or not best_uci:
        best_res["pv_san"] = engine_manager._pv_to_san(current_fen, best_res.get("pv_uci", []))
        return {
            "engine_id": engine_id,
            "engine_name": f"{engine_manager._get_catalog_short(engine_id)} (Nível ~{elo} ELO)",
            "engine_type": "uci",
            "calibrated_elo": elo,
            **best_res,
        }

    # Otherwise, pick a realistic human-like alternative (avoiding absurd immediate queen hangs above 1100 ELO!)
    sample_cands = [m for m in legal_moves if m.uci() != best_uci]
    random.shuffle(sample_cands)
    sample_cands = sample_cands[: min(6, len(sample_cands))]
    scored: List[tuple[int, str, Dict[str, Any]]] = []
    max_cp_drop = int(max(35, (2550 - elo) * 0.24))  # e.g. 1200 ELO -> up to ~320cp inaccuracy, 1800 -> ~180cp
    best_cp = best_res["score_value"] if best_res["score_type"] == "cp" else (9000 if best_res["score_value"] > 0 else -9000)

    for m in sample_cands:
        cand_res = eng.search(initial_fen, move_history_uci, 0.05, searchmoves=[m.uci()])
        c_cp = cand_res["score_value"] if cand_res["score_type"] == "cp" else (9000 if cand_res["score_value"] > 0 else -9000)
        drop = max(0, best_cp - c_cp)
        if drop <= max_cp_drop:
            scored.append((drop, m.uci(), cand_res))

    if scored:
        # Softmax weighted toward smaller drops (natural human inaccuracy!)
        temp = max(30.0, (2500 - elo) * 0.12)
        weights = [math.exp(-d / temp) for d, _, _ in scored]
        chosen = random.choices(scored, weights=weights, k=1)[0][2]
        chosen["pv_san"] = engine_manager._pv_to_san(current_fen, chosen.get("pv_uci", []))
        return {
            "engine_id": engine_id,
            "engine_name": f"{engine_manager._get_catalog_short(engine_id)} (Nível ~{elo} ELO)",
            "engine_type": "uci",
            "calibrated_elo": elo,
            **chosen,
        }

    best_res["pv_san"] = engine_manager._pv_to_san(current_fen, best_res.get("pv_uci", []))
    return {
        "engine_id": engine_id,
        "engine_name": f"{engine_manager._get_catalog_short(engine_id)} (Nível ~{elo} ELO)",
        "engine_type": "uci",
        "calibrated_elo": elo,
        **best_res,
    }


def compute_coach_hint(
    engine_manager: Any,
    initial_fen: str,
    current_fen: str,
    move_history_uci: List[str],
    level: int = 1,
) -> Dict[str, Any]:
    """Compute a progressive 3-level live coach hint using our own v5 engine."""
    board = chess.Board(current_fen)
    if board.is_game_over():
        return {"level": level, "message": "A partida já terminou!", "arrow": None}

    res = engine_manager.compute_move("valkyrie", "coach_hint", initial_fen, current_fen, move_history_uci, 0.35)
    best_uci = res.get("best_move_uci")
    if not best_uci:
        return {"level": level, "message": "Nenhum lance legal encontrado.", "arrow": None}

    mv = chess.Move.from_uci(best_uci)
    san = board.san(mv)
    pc = board.piece_at(mv.from_square)
    piece_names = {
        chess.PAWN: "Peão",
        chess.KNIGHT: "Cavalo",
        chess.BISHOP: "Bispo",
        chess.ROOK: "Torre",
        chess.QUEEN: "Dama",
        chess.KING: "Rei",
    }
    pname = piece_names.get(pc.piece_type if pc else chess.PAWN, "Peça")
    from_sq = chess.square_name(mv.from_square)
    to_sq = chess.square_name(mv.to_square)

    # Identify tactical/strategic motif
    motifs = []
    if board.gives_check(mv):
        motifs.append("xeque forçado")
    if board.is_capture(mv):
        motifs.append("captura tática")
    if board.is_castling(mv):
        motifs.append("segurança do rei (roque)")
    if mv.promotion:
        motifs.append("promoção de peão")
    if not motifs:
        motifs.append("melhoria posicional / atividade")
    motif_str = ", ".join(motifs)

    pv_san = res.get("pv_san", [])[:6]
    sc_txt = (
        f"Mate em {abs(res['score_value'])}"
        if res.get("score_type") == "mate"
        else f"{res.get('score_value', 0) / 100:+.2f} peões"
    )

    if level <= 1:
        return {
            "level": 1,
            "highlight_sq": from_sq,
            "arrow": None,
            "message": f"Dica 1/3 — Observe seu(sua) {pname} em {from_sq}. Busque uma ideia de {motif_str}.",
            "eval_text": sc_txt,
        }
    if level == 2:
        return {
            "level": 2,
            "highlight_sq": from_sq,
            "arrow": {"from": from_sq, "to": to_sq},
            "message": f"Dica 2/3 — Mova o(a) {pname} de {from_sq} para {to_sq} ({motif_str}).",
            "eval_text": sc_txt,
        }
    return {
        "level": 3,
        "highlight_sq": from_sq,
        "arrow": {"from": from_sq, "to": to_sq},
        "best_uci": best_uci,
        "best_san": san,
        "pv_san": pv_san,
        "message": f"Dica 3/3 — Melhor lance: {san} ({sc_txt}). Linha principal: {' '.join(pv_san)}",
        "eval_text": sc_txt,
    }
