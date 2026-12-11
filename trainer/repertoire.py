"""Interactive Opening Repertoire Trainer (10 Lines) & Graduated Puzzle Rush Bank (16 Verified Puzzles)."""

from __future__ import annotations

from typing import Any, Dict, List

import chess

# ============================================================
# 10 Interactive Opening Repertoire Lines (Step-by-step coaching)
# ============================================================
OPENING_LINES: List[Dict[str, Any]] = [
    {
        "id": "rep_italian_giuoco",
        "name": "Abertura Italiana (Giuoco Piano)",
        "side": "white",
        "level": "Iniciante / Intermediário",
        "description": "Controle clássico do centro, desenvolvimento rápido e ataque seguro sobre f7.",
        "steps": [
            {"uci": "e2e4", "note": "Domina o centro e abre diagonais para Dama e Bispo."},
            {"uci": "e7e5", "note": "As Pretas respondem simetricamente lutando pelo centro."},
            {"uci": "g1f3", "note": "Desenvolve o cavalo atacando o peão de e5."},
            {"uci": "b8c6", "note": "Defende e5 desenvolvendo uma peça."},
            {"uci": "f1c4", "note": "Bispo italiano mirando o ponto mais fraco das Pretas: f7!"},
            {"uci": "f8c5", "note": "As Pretas também desenvolvem o bispo ativamente."},
            {"uci": "c2c3", "note": "Prepara o avanço central d4 com ganho de tempo sobre o bispo."},
            {"uci": "g8f6", "note": "Pretas contra-atacam e4."},
            {"uci": "d2d4", "note": "Ruptura central imediata! Brancas tomam iniciativa."},
            {"uci": "e5d4", "note": "Pretas capturam para não perder espaço."},
            {"uci": "c3d4", "note": "Centro ideal de peões (d4+e4) atacando o bispo em c5!"},
        ],
    },
    {
        "id": "rep_ruy_lopez",
        "name": "Abertura Espanhola (Ruy Lopez)",
        "side": "white",
        "level": "Intermediário / Avançado",
        "description": "A abertura mais respeitada da história do xadrez — pressão estratégica de longo prazo.",
        "steps": [
            {"uci": "e2e4", "note": "Ocupa o centro imediatamente."},
            {"uci": "e7e5", "note": "Resposta clássica."},
            {"uci": "g1f3", "note": "Desenvolve atacando e5."},
            {"uci": "b8c6", "note": "Defende e5."},
            {"uci": "f1b5", "note": "A marca da Ruy Lopez: pressiona o defensor de e5!"},
            {"uci": "a7a6", "note": "Defesa Morphy, questionando o bispo."},
            {"uci": "b5a4", "note": "Mantém a pressão na diagonal a4-e8."},
            {"uci": "g8f6", "note": "Contra-ataca o peão de e4."},
            {"uci": "e1g1", "note": "Roque rápido! Se Cxe4, Te1 recupera com grande ataque."},
            {"uci": "f8e7", "note": "Pretas fecham a coluna 'e' para preparar o roque."},
            {"uci": "f1e1", "note": "Defende e4 e agora ameaça de verdade Bxc6 + Cxe5!"},
        ],
    },
    {
        "id": "rep_qgd_white",
        "name": "Gambito da Dama (Variante das Trocas)",
        "side": "white",
        "level": "Intermediário",
        "description": "Estrutura sólida com plano claro de ataque de minorias na ala da dama.",
        "steps": [
            {"uci": "d2d4", "note": "Controla o centro com apoio imediato da Dama."},
            {"uci": "d7d5", "note": "Pretas firmam presença em d5."},
            {"uci": "c2c4", "note": "Gambito da Dama: ataca o centro preto pela lateral."},
            {"uci": "e7e6", "note": "Gambito da Dama Recusado."},
            {"uci": "b1c3", "note": "Aumenta a pressão sobre d5."},
            {"uci": "g8f6", "note": "Desenvolve e reforça d5."},
            {"uci": "c4d5", "note": "Define a estrutura central (Variante das Trocas)."},
            {"uci": "e6d5", "note": "Retoma de peão mantendo controle central."},
            {"uci": "c1g5", "note": "Crava o cavalo de f6 e desenvolve o bispo antes de fechar com e3!"},
            {"uci": "f8e7", "note": "Desfaz a cravada."},
            {"uci": "e2e3", "note": "Solidez total, preparando Bd3, Dc2 e ataque de minorias."},
        ],
    },
    {
        "id": "rep_london",
        "name": "Sistema Londres (Universal)",
        "side": "white",
        "level": "Iniciante / Intermediário",
        "description": "Esquema sólido, fácil de aprender e perigoso com planos de ataque no roque.",
        "steps": [
            {"uci": "d2d4", "note": "Início sólido no centro."},
            {"uci": "d7d5", "note": "Resposta clássica."},
            {"uci": "c1f4", "note": "Tira o bispo da cadeia de peões antes de jogar e3!"},
            {"uci": "g8f6", "note": "Desenvolvimento natural das Pretas."},
            {"uci": "e2e3", "note": "Reforça d4 e abre caminho para o bispo de f1."},
            {"uci": "c7c5", "note": "Pretas tentam desafiar o centro."},
            {"uci": "c2c3", "note": "Constrói a pirâmide sólida de peões (c3-d4-e3)."},
            {"uci": "b8c6", "note": "Desenvolvimento preto."},
            {"uci": "b1d2", "note": "Desenvolve o cavalo mantendo c3 firme e apoiando Ce5."},
            {"uci": "e7e6", "note": "Pretas preparam Bd6 e O-O."},
            {"uci": "g1f3", "note": "Completa a estrutura ideal do Londres pronta para Bd3 e Ce5!"},
        ],
    },
    {
        "id": "rep_kings_gambit",
        "name": "Gambito do Rei (Estilo Romântico / Tal)",
        "side": "white",
        "level": "Intermediário / Agressivo",
        "description": "Sacrifício de peão no lance 2 por coluna 'f' aberta, centro dominante e ataque ao rei!",
        "steps": [
            {"uci": "e2e4", "note": "Abertura aguda pelo centro."},
            {"uci": "e7e5", "note": "Resposta clássica."},
            {"uci": "f2f4", "note": "Gambito do Rei! Desvia o peão de e5 e abre a coluna 'f'."},
            {"uci": "e5f4", "note": "Gambito do Rei Aceito."},
            {"uci": "g1f3", "note": "Impede Dh4+ e desenvolve atacando o centro."},
            {"uci": "g7g5", "note": "Pretas tentam segurar o peão extra."},
            {"uci": "f1c4", "note": "Aponta direto para o ponto f7!"},
            {"uci": "f8g7", "note": "Desenvolve e protege a grande diagonal."},
            {"uci": "e1g1", "note": "Ativa a torre na coluna 'f' semiaberta sobre f4 e f7!"},
        ],
    },
    {
        "id": "rep_evans_gambit",
        "name": "Gambito Evans (Morphy / Kasparov)",
        "side": "white",
        "level": "Intermediário / Agressivo",
        "description": "Sacrifício romântico de b4 para ganhar tempos explosivos e construir um centro arrasador.",
        "steps": [
            {"uci": "e2e4", "note": "Centro primeiro."},
            {"uci": "e7e5", "note": "Simétrico."},
            {"uci": "g1f3", "note": "Ataca e5."},
            {"uci": "b8c6", "note": "Defende e5."},
            {"uci": "f1c4", "note": "Italiana."},
            {"uci": "f8c5", "note": "Bispo em c5 — o alvo do Gambito Evans!"},
            {"uci": "b2b4", "note": "Gambito Evans! Desvia o bispo para jogar c3 e d4 com tempo!"},
            {"uci": "c5b4", "note": "Pretas aceitam o peão."},
            {"uci": "c2c3", "note": "Ganha mais um tempo sobre o bispo."},
            {"uci": "b4a5", "note": "Recuo principal das Pretas."},
            {"uci": "d2d4", "note": "Explosão no centro com desenvolvimento relâmpago!"},
        ],
    },
    {
        "id": "rep_sicilian_najdorf",
        "name": "Defesa Siciliana Najdorf (de Pretas)",
        "side": "black",
        "level": "Avançado / Dinâmico",
        "description": "A defesa favorita de Fischer, Kasparov e Carlsen para jogar pela vitória de Pretas contra 1.e4!",
        "steps": [
            {"uci": "e2e4", "note": "Brancas abrem com 1.e4."},
            {"uci": "c7c5", "note": "Luta assimétrica pelo centro (troca peão lateral por central)."},
            {"uci": "g1f3", "note": "Prepara d4."},
            {"uci": "d7d6", "note": "Controla e5 e abre o bispo de c8."},
            {"uci": "d2d4", "note": "Siciliana Aberta."},
            {"uci": "c5d4", "note": "Elimina o peão central branco e abre a coluna 'c' para a torre!"},
            {"uci": "f3d4", "note": "Retoma de cavalo."},
            {"uci": "g8f6", "note": "Desenvolve atacando e4 imediatamente."},
            {"uci": "b1c3", "note": "Defende e4."},
            {"uci": "a7a6", "note": "O famoso lance Najdorf! Impede Bb5/Cb5 e prepara e5 ou b5."},
            {"uci": "c1e3", "note": "Ataque Inglês."},
            {"uci": "e7e5", "note": "Expulsa o cavalo central e conquista espaço imediato!"},
        ],
    },
    {
        "id": "rep_caro_kann",
        "name": "Defesa Caro-Kann (de Pretas)",
        "side": "black",
        "level": "Iniciante / Sólida",
        "description": "Ultra-sólida contra 1.e4, sem prender o bispo de casas claras e com finais excelentes.",
        "steps": [
            {"uci": "e2e4", "note": "Brancas jogam 1.e4."},
            {"uci": "c7c6", "note": "Prepara d5 mantendo a diagonal do bispo de c8 aberta!"},
            {"uci": "d2d4", "note": "Brancas tomam o centro."},
            {"uci": "d7d5", "note": "Desafia e4 imediatamente."},
            {"uci": "b1c3", "note": "Linha Clássica."},
            {"uci": "d5e4", "note": "Resolve a tensão central."},
            {"uci": "c3e4", "note": "Cavalo branco centralizado."},
            {"uci": "c8f5", "note": "A grande vantagem da Caro-Kann: desenvolve o bispo fora da cadeia com tempo!"},
            {"uci": "e4g3", "note": "Brancas atacam o bispo."},
            {"uci": "f5g6", "note": "Recua seguro mantendo a diagonal h7-b1."},
        ],
    },
    {
        "id": "rep_french_winawer",
        "name": "Defesa Francesa (Contra-Ataque em d4)",
        "side": "black",
        "level": "Intermediário",
        "description": "Estrutura resiliente que bombardeia a cadeia de peões branca com c5 e f6.",
        "steps": [
            {"uci": "e2e4", "note": "Brancas jogam 1.e4."},
            {"uci": "e7e6", "note": "Prepara d5 com sólido apoio."},
            {"uci": "d2d4", "note": "Centro branco."},
            {"uci": "d7d5", "note": "Ataca e4."},
            {"uci": "e4e5", "note": "Variante do Avanço."},
            {"uci": "c7c5", "note": "Golpe imediato na base da cadeia de peões em d4!"},
            {"uci": "c2c3", "note": "Brancas reforçam d4."},
            {"uci": "b8c6", "note": "Mais pressão sobre d4."},
            {"uci": "g1f3", "note": "Defende d4 novamente."},
            {"uci": "d8b6", "note": "Aumenta a pressão sobre d4 e b2 simultaneamente!"},
        ],
    },
    {
        "id": "rep_kings_indian",
        "name": "Defesa Índia do Rei (de Pretas)",
        "side": "black",
        "level": "Intermediário / Agressivo",
        "description": "Deixa as Brancas ocuparem o centro para depois explodi-lo com e5 e ataque furioso na ala do rei!",
        "steps": [
            {"uci": "d2d4", "note": "Brancas abrem com 1.d4."},
            {"uci": "g8f6", "note": "Controla e4 e mantém flexibilidade."},
            {"uci": "c2c4", "note": "Espaço na ala da dama."},
            {"uci": "g7g6", "note": "Prepara o fianchetto do bispo monstro em g7."},
            {"uci": "b1c3", "note": "Desenvolve preparando e4."},
            {"uci": "f8g7", "note": "O bispo da Índia do Rei domina toda a diagonal h8-a1."},
            {"uci": "e2e4", "note": "Centro clássico branco."},
            {"uci": "d7d6", "note": "Impede e5 e prepara o contra-golpe e7-e5!"},
            {"uci": "g1f3", "note": "Desenvolvimento natural."},
            {"uci": "e8g8", "note": "Rei seguro antes da tempestade."},
            {"uci": "f1e2", "note": "Brancas preparam O-O."},
            {"uci": "e7e5", "note": "Contra-ataque temático no centro, iniciando o jogo dinâmico!"},
        ],
    },
]

# Verify every single move in every repertoire line at import time!
for _line in OPENING_LINES:
    _b = chess.Board()
    for _st in _line["steps"]:
        _mv = chess.Move.from_uci(_st["uci"])
        assert _mv in _b.legal_moves, f"Illegal repertoire move {_st['uci']} in {_line['id']}"
        _st["san"] = _b.san(_mv)
        _st["fen_before"] = _b.fen()
        _st["side"] = "white" if _b.turn == chess.WHITE else "black"
        _b.push(_mv)
        _st["fen_after"] = _b.fen()


# ============================================================
# Graduated Puzzle Rush Bank (16 Verified Tactical Puzzles, 900 -> 2100 ELO)
# ============================================================
RUSH_PUZZLES: List[Dict[str, Any]] = [
    {
        "id": "rush_01", "rating": 900, "theme": "tactics",
        "fen": "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4",
        "best_uci": "h5f7", "note": "Mate do Pastor clássico (Dxf7#)!",
    },
    {
        "id": "rush_02", "rating": 950, "theme": "tactics",
        "fen": "3r2k1/p4ppp/8/8/8/8/P4PPP/3R2K1 w - - 0 1",
        "best_uci": "d1d8", "note": "Mate do corredor imediato (Txd8#)!",
    },
    {
        "id": "rush_03", "rating": 1000, "theme": "defense",
        "fen": "r1bqkbnr/pppp1ppp/2n5/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR b KQkq - 3 3",
        "best_uci": "g7g6", "note": "Defende f7 atacando a Dama branca com tempo!",
    },
    {
        "id": "rush_04", "rating": 1050, "theme": "tactics",
        "fen": "r5rk/6pp/8/6N1/8/1Q6/8/7K w - - 0 1",
        "best_uci": "g5f7", "note": "Mate sufocado em 1 lance (Cf7#)!",
    },
    {
        "id": "rush_05", "rating": 1150, "theme": "tactics",
        "fen": "4kb1r/p2n1ppp/4q3/4p1B1/4P3/1Q6/PPP2PPP/2KR4 w k - 0 1",
        "best_uci": "b3b8", "note": "Sacrifício da Ópera de Paul Morphy (Db8+!) forçando Td8#!",
    },
    {
        "id": "rush_06", "rating": 1200, "theme": "tactics",
        "fen": "r4r1k/6pp/7N/8/8/1Q6/8/7K w - - 0 1",
        "best_uci": "b3g8", "note": "Dg8+! força Txg8 e Cf7# é mate sufocado!",
    },
    {
        "id": "rush_07", "rating": 1300, "theme": "endgame",
        "fen": "8/8/4k3/8/3P4/4K3/8/8 w - - 0 1",
        "best_uci": "e3e4", "note": "Re4! toma a oposição direta — único lance vencedor!",
    },
    {
        "id": "rush_08", "rating": 1350, "theme": "tactics",
        "fen": "r1bq2rk/pp3pbp/2p1p1pQ/7P/3P4/2PB1N2/PP3PPR/2KR4 w - - 0 1",
        "best_uci": "h6h7", "note": "WAC.004 — Dxh7+! sacrifica a Dama abrindo mate na coluna 'h'!",
    },
    {
        "id": "rush_09", "rating": 1450, "theme": "tactics",
        "fen": "6bk/7p/5K2/8/8/8/8/1Q6 w - - 0 1",
        "best_uci": "b1g1", "note": "Dg1! (ou Db7/Db8) tira todas as defesas e força mate em 2!",
        "accepted_uci": ["b1g1", "b1b7", "b1b8"],
    },
    {
        "id": "rush_10", "rating": 1500, "theme": "tactics",
        "fen": "4k1r1/2p3r1/1pR1p3/3pP2p/3P2qP/P4N2/1PQ4P/5R1K b - - 0 1",
        "best_uci": "g4f3", "note": "WAC.012 — Dxf3+! desvia a torre de f1 para mate em g1!",
    },
    {
        "id": "rush_11", "rating": 1600, "theme": "tactics",
        "fen": "r1b1kb1r/3q1ppp/pBp1pn2/8/Np3P2/5B2/PPP3PP/R2Q1RK1 w kq - 0 1",
        "best_uci": "f3c6", "note": "WAC.011 — Bxc6! ganha a Dama aproveitando a cravada sobre a torre em a8!",
    },
    {
        "id": "rush_12", "rating": 1700, "theme": "tactics",
        "fen": "2rr3k/pp3pp1/1nnqbN1p/3pN3/2pP4/2P3Q1/PPB4P/R4RK1 w - - 0 1",
        "best_uci": "g3g6", "note": "WAC.001 — Dg6! ameaça Dxh7# e se fxg6, Cxg6#!",
    },
    {
        "id": "rush_13", "rating": 1800, "theme": "tactics",
        "fen": "2br2k1/2q3rn/p2NppQ1/2p1P3/Pp5R/4P3/1P3PPP/3R2K1 w - - 0 1",
        "best_uci": "h4h7", "note": "WAC.010 — Txh7! destrói o escudo do rei preto com ataque decisivo!",
    },
    {
        "id": "rush_14", "rating": 1900, "theme": "tactics",
        "fen": "r2q1b1r/1pN1n1pp/p1n3k1/4Pb2/2BP4/8/PPP3PP/R1BQ1RK1 w - - 0 1",
        "best_uci": "d1g4", "note": "Dg4+! (ou Bf7+) expõe o rei preto no meio do tabuleiro para mate!",
        "accepted_uci": ["d1g4", "c4f7"],
    },
    {
        "id": "rush_15", "rating": 2000, "theme": "endgame",
        "fen": "1K1k4/1P6/8/8/8/8/r7/2R5 w - - 0 1",
        "best_uci": "c1d1", "note": "Posição de Lucena: Td1+! afasta o rei antes de construir a ponte na 4ª fileira!",
        "accepted_uci": ["c1d1", "c1c4"],
    },
    {
        "id": "rush_16", "rating": 2100, "theme": "endgame",
        "fen": "8/3k4/8/8/3PK3/8/8/8 w - - 0 1",
        "best_uci": "e4e5", "note": "Oposição exata KPK: Re5! ou Rd5! garante a promoção (1.d5?? empata)!",
        "accepted_uci": ["e4e5", "e4d5"],
    },
]

# Verify every Rush puzzle FEN & move at import time!
for _rp in RUSH_PUZZLES:
    _b = chess.Board(_rp["fen"])
    assert _b.is_valid(), f"Invalid rush FEN: {_rp['id']}"
    _mv = chess.Move.from_uci(_rp["best_uci"])
    assert _mv in _b.legal_moves, f"Illegal rush move {_rp['best_uci']} in {_rp['id']}"
    _rp["best_san"] = _b.san(_mv)
    _rp["side"] = "white" if _b.turn == chess.WHITE else "black"
    if "accepted_uci" not in _rp:
        _rp["accepted_uci"] = [_rp["best_uci"]]
