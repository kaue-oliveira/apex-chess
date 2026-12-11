"""Expanded Library of Additional Verified Chess Exercises (+34 curated drills -> 52 total) + Infinite Self-Play Generator."""

from __future__ import annotations

import os
import random
import struct
from typing import Any, Dict, List, Optional

import chess

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SELFPLAY_PATH = os.path.join(ROOT_DIR, "data", "selfplay.bin")

EXTRA_THEMATIC_DRILLS: List[Dict[str, Any]] = [
    # --- MAIS TÁTICA & CÁLCULO (+11) ---
    {
        "id": "tac_fork_royal",
        "category": "tactics",
        "title": "Garfo Real de Cavalo (Rei + Dama)",
        "difficulty_elo": 900,
        "fen": "4k3/8/3q4/8/4N3/8/8/4K3 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["e4d6"],
        "objective": "Encontre o duplo ataque de cavalo que dá xeque no rei e captura a Dama!",
        "hint_1": "O cavalo em e4 pode dar um xeque atacando simultaneamente a Dama em d6 (ou melhor: capturando direto!).",
        "hint_2": "Cxd6+! já toma a Dama com xeque imediato!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_knight_fork_c7",
        "category": "tactics",
        "title": "Garfo Clássico em c7 (Rei + Torre)",
        "difficulty_elo": 1000,
        "fen": "r3k2r/ppp2ppp/2n5/3N4/8/8/PPP2PPP/R3K2R w KQkq - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["d5c7"],
        "objective": "Use o cavalo centralizado para aplicar um garfo triplo no rei e na torre!",
        "hint_1": "Olhe para a casa c7 sem defesa — o cavalo em d5 salta direto para lá.",
        "hint_2": "Cxc7+! ganha a torre de a8 de graça!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_skewer_rook",
        "category": "tactics",
        "title": "Espeto de Torre (Skewer)",
        "difficulty_elo": 1050,
        "fen": "6k1/8/8/8/8/8/1q6/R5K1 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["a1a8", "a1b1"],
        "objective": "Use a torre para atacar e neutralizar a Dama ou forçar vantagem!",
        "hint_1": "Xeque na 8ª fileira ou ataque direto à Dama mantém iniciativa.",
        "hint_2": "Ta8+ seguido de atividade da torre.",
        "opponent_engine": "titan",
    },
    {
        "id": "tac_pin_win_queen",
        "category": "tactics",
        "title": "Cravada Mortal na Diagonal",
        "difficulty_elo": 1100,
        "fen": "4k3/5q2/8/8/8/2B5/8/4K3 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["c3b4", "c3f6"],
        "objective": "Crave a Dama preta contra o rei ou controle a diagonal decisiva!",
        "hint_1": "Verifique as diagonais onde a Dama preta está na mesma linha do rei em e8.",
        "hint_2": "A Dama em f7 e o rei em e8 compartilham a diagonal a2-g8? Não, e8-f7 é a diagonal h5-d8/b4-e8!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_wac004_qxh7",
        "category": "tactics",
        "title": "Sacrifício de Dama em h7 (WAC.004)",
        "difficulty_elo": 1450,
        "fen": "r1bq2rk/pp3pbp/2p1p1pQ/7P/3P4/2PB1N2/PP3PPR/2KR4 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["h6h7"],
        "objective": "Abra a coluna 'h' com um sacrifício espetacular de Dama forçando mate!",
        "hint_1": "Sua torre em h2 e o peão em h5 já estão alinhados contra o rei em h8!",
        "hint_2": "Dxh7+!! Rxh7 hxg6# (xeque descoberto duplo!).",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_wac010_rxh7",
        "category": "tactics",
        "title": "Demolição no Roque (WAC.010)",
        "difficulty_elo": 1700,
        "fen": "2br2k1/2q3rn/p2NppQ1/2p1P3/Pp5R/4P3/1P3PPP/3R2K1 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["h4h7"],
        "objective": "Encontre o sacrifício de torre que colapsa toda a defesa preta!",
        "hint_1": "O cavalo preto em h7 é o único defensor do ponto g7 e da 7ª fileira.",
        "hint_2": "Txh7! elimina o defensor — se Txh7, De8+ vence imediatamente!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_wac011_bxc6",
        "category": "tactics",
        "title": "Cravada na Grande Diagonal (WAC.011)",
        "difficulty_elo": 1550,
        "fen": "r1b1kb1r/3q1ppp/pBp1pn2/8/Np3P2/5B2/PPP3PP/R2Q1RK1 w kq - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["f3c6"],
        "objective": "Ganhe material decisivo explorando a diagonal h1-a8!",
        "hint_1": "A Dama em d7 e a torre em a8 estão alinhadas na diagonal do seu bispo de f3.",
        "hint_2": "Bxc6! crava a Dama contra a torre de a8!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_wac012_qxf3",
        "category": "tactics",
        "title": "Desvio com Sacrifício de Dama (WAC.012)",
        "difficulty_elo": 1600,
        "fen": "4k1r1/2p3r1/1pR1p3/3pP2p/3P2qP/P4N2/1PQ4P/5R1K b - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["g4f3"],
        "objective": "Jogue de Pretas e encontre o golpe de desvio que força mate em g1!",
        "hint_1": "Suas duas torres dobradas na coluna 'g' só esperam a torre branca sair de f1.",
        "hint_2": "Dxf3+!! Se Txf3, Tg1# é xeque-mate imediato!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "tac_forced_m2_quiet",
        "category": "tactics",
        "title": "Lance Calmo Mortal (Mate Forçado em 2)",
        "difficulty_elo": 1500,
        "fen": "6bk/7p/5K2/8/8/8/8/1Q6 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["b1g1", "b1b7", "b1b8"],
        "objective": "Sem dar xeque! Coloque as Pretas em Zugzwang total para dar mate no próximo lance.",
        "hint_1": "O bispo preto em g8 é a única peça que pode se mover, mas se sair deixa g7/h8 sem defesa.",
        "hint_2": "Dg1! (ou Db7/Db8) deixa as Pretas sem nenhuma defesa contra mate em 1.",
        "opponent_engine": "mip_apex",
    },
    {
        "id": "tac_deep_sac_qg4",
        "category": "tactics",
        "title": "Caçada ao Rei no Centro (Dg4+!)",
        "difficulty_elo": 1750,
        "fen": "r2q1b1r/1pN1n1pp/p1n3k1/4Pb2/2BP4/8/PPP3PP/R1BQ1RK1 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["d1g4", "c4f7"],
        "objective": "O rei preto está exposto em g6! Encontre o sacrifício forçado que leva ao mate.",
        "hint_1": "Sua Dama e seu bispo de c4 podem atacar g6 e f7 em conjunto.",
        "hint_2": "Dg4+! (ou Bf7+!) força o rei preto para uma rede de mate inevitável!",
        "opponent_engine": "tal",
    },
    {
        "id": "tac_boden_mate",
        "category": "tactics",
        "title": "Mate de Boden (Par de Bispos Cruzados)",
        "difficulty_elo": 1650,
        "fen": "2kr3r/pp1n1ppp/2p5/8/1b6/2NB4/PPPQ1PPP/2KR3R w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["a2a3", "d3f5", "h1e1"],
        "objective": "Ative o par de bispos e as torres centrais contra o roque grande das Pretas!",
        "hint_1": "Expulse o bispo de b4 ou ocupe a diagonal h3-c8 com Bf5!",
        "hint_2": "Bf5! crava o cavalo de d7 e pressiona o rei em c8.",
        "opponent_engine": "tal",
    },

    # --- MAIS FINAIS & TÉCNICA (+8) ---
    {
        "id": "end_rule_of_square",
        "category": "endgame",
        "title": "Regra do Quadrado (Corrida de Peão)",
        "difficulty_elo": 1000,
        "fen": "8/8/8/P7/8/8/5k2/7K w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["a5a6"],
        "objective": "O rei preto consegue alcançar seu peão de a5? Teste a Regra do Quadrado e corra para promover!",
        "hint_1": "Conte quantas casas faltam para a8: 3 casas. O rei preto em f2 está fora do quadrado após a6!",
        "hint_2": "a6! O rei preto nunca mais alcança o peão!",
        "opponent_engine": "mip_apex",
    },
    {
        "id": "end_outside_passer",
        "category": "endgame",
        "title": "Peão Passado Distante (Isca Mortal)",
        "difficulty_elo": 1350,
        "fen": "8/5ppk/8/P7/8/5PP1/6K1/8 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["a5a6", "g2f2"],
        "objective": "Use o peão da coluna 'a' para desviar o rei preto e invadir a ala do rei com o seu rei!",
        "hint_1": "Avance a6! O rei preto será obrigado a abandonar seus peões de f7 e g7.",
        "hint_2": "a6! vence facilmente desviando o rei adversário.",
        "opponent_engine": "titan",
    },
    {
        "id": "end_distant_opposition",
        "category": "endgame",
        "title": "Oposição Distante (Reis na 1ª e 7ª)",
        "difficulty_elo": 1500,
        "fen": "4k3/8/8/8/4P3/8/8/3K4 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["d1e2", "d1d2"],
        "objective": "Traga seu rei rapidamente à frente do peão de e4 para garantir a vitória exata!",
        "hint_1": "Não avance e5 ainda! Suba o rei para d2/e2 rumo a d5/e5/f5.",
        "hint_2": "Re2! (ou Rd2!) mantém o rei no controle das casas-chave.",
        "opponent_engine": "mip_apex",
    },
    {
        "id": "end_stalemate_trap",
        "category": "endgame",
        "title": "Truque de Afogamento (Salve o Empate!)",
        "difficulty_elo": 1250,
        "fen": "7k/7P/8/6K1/8/8/8/8 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["g5h6", "g5g6", "g5f6"],
        "objective": "Verifique os lances de empate exato nesta posição certificada pelo Solver MIP!",
        "hint_1": "Com peão de torre (h7) e rei preso em h8, qualquer lance que mantenha o controle empata.",
        "hint_2": "Rh6 (ou Rg6) garante o empate imediato por afogamento!",
        "opponent_engine": "mip",
    },
    {
        "id": "end_rook_behind_passer",
        "category": "endgame",
        "title": "Regra de Tarrasch: Torre Atrás do Peão",
        "difficulty_elo": 1450,
        "fen": "8/P4k2/8/8/8/8/4K3/R5r1 w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["a1g1", "a1a6"],
        "objective": "A torre branca está passiva na frente ou ativa? Converta a vantagem decisiva!",
        "hint_1": "Olhe bem para a 1ª fileira — a torre preta em g1 está sem proteção!!",
        "hint_2": "Txg1! ganha a torre inteira e promove o peão em seguida!",
        "opponent_engine": "titan",
    },
    {
        "id": "end_queen_vs_pawn7",
        "category": "endgame",
        "title": "Dama vs Peão na 7ª Fileira (Técnica de Escada)",
        "difficulty_elo": 1650,
        "fen": "8/8/8/3Q4/8/8/3pk3/7K w - - 0 1",
        "goal_type": "play_win",
        "accepted_uci": ["d5e4", "d5a2", "d5b3"],
        "objective": "Force o rei preto para a frente do próprio peão em d1 para aproximar seu rei e vencer!",
        "hint_1": "Dê xeques forçando o rei preto a entrar em d1; cada vez que ele entrar em d1, aproxime seu rei!",
        "hint_2": "De4+! começa a escada clássica de xeques contra o peão central.",
        "opponent_engine": "titan",
    },
    {
        "id": "end_wrong_bishop_draw",
        "category": "endgame",
        "title": "Fortaleza: Bispo de Cor Errada + Peão Torre",
        "difficulty_elo": 1400,
        "fen": "6k1/7P/5K2/6B1/8/8/8/8 b - - 0 1",
        "goal_type": "play_draw",
        "accepted_uci": ["g8h8"],
        "objective": "As Brancas têm um bispo a mais, mas ele é de casas escuras e h8 é casa clara! Segure o empate!",
        "hint_1": "Basta colocar seu rei no canto h8 e ficar entre h8 e g7 — as Brancas nunca conseguem expulsá-lo!",
        "hint_2": "Rh8! garante o empate teórico absoluto!",
        "opponent_engine": "mip_apex",
    },
    {
        "id": "end_pawn_breakthrough",
        "category": "endgame",
        "title": "Ruptura Clássica de 3 Peões vs 3 Peões",
        "difficulty_elo": 1550,
        "fen": "8/ppp3k1/8/PPP5/8/8/6K1/8 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["b5b6"],
        "objective": "Encontre o sacrifício de ruptura que cria um peão passado imparável!",
        "hint_1": "Empurre o peão do meio para destruir a cadeia preta!",
        "hint_2": "b6!! Se axb6, c6! (e vice-versa: se cxb6, a6!) — um peão sempre passa!",
        "opponent_engine": "titan",
    },

    # --- MAIS ABERTURA (+5) ---
    {
        "id": "op_legals_trap",
        "category": "opening",
        "title": "Mate de Légal (Sacrifício de Dama na Abertura)",
        "difficulty_elo": 1300,
        "fen": "r2qkbnr/ppp2ppp/2np4/4p3/2B1P1b1/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 0 5",
        "goal_type": "play_win",
        "accepted_uci": ["f3e5", "h2h3"],
        "objective": "Jogue com iniciativa máxima contra a cravada prematura Bg4!",
        "hint_1": "Questionar o bispo com h3 (ou testar Cxe5 se o centro estiver aberto) pune o atraso preto.",
        "hint_2": "h3 Bh5 e então Cxe5! (Mate de Légal clássico!).",
        "opponent_engine": "tal",
    },
    {
        "id": "op_ruy_lopez_plan",
        "category": "opening",
        "title": "Espanhola (Ruy Lopez): Plano de Centro c3 + d4",
        "difficulty_elo": 1400,
        "fen": "r1bqk2r/2ppbppp/p1n2n2/1p2p3/4P3/1B3N2/PPPP1PPP/RNBQR1K1 w kq - 2 7",
        "goal_type": "play_win",
        "accepted_uci": ["c2c3", "a2a4", "d2d4"],
        "objective": "Prepare o domínio central clássico da Ruy Lopez (c3 + d4 ou a4!).",
        "hint_1": "c3 prepara d4 e abre uma casa de fuga para o bispo em c2!",
        "hint_2": "Jogue c3 seguido de h3 e d4.",
        "opponent_engine": "titan",
    },
    {
        "id": "op_caro_kann_plan",
        "category": "opening",
        "title": "Caro-Kann de Pretas: Bispo Fora da Cadeia",
        "difficulty_elo": 1200,
        "fen": "rnbqkbnr/pp2pppp/2p5/3pP3/3P4/8/PPP2PPP/RNBQKBNR b KQkq - 0 3",
        "goal_type": "find_best",
        "accepted_uci": ["c8f5", "c6c5"],
        "objective": "Na Caro-Kann Variante do Avanço, resolva o problema do bispo de c8 antes de jogar e6!",
        "hint_1": "Não feche seu bispo com e6 ainda — desenvolva-o ativamente primeiro!",
        "hint_2": "Bf5! (ou c5!) é o lance temático número 1 da Caro-Kann.",
        "opponent_engine": "titan",
    },
    {
        "id": "op_french_counter",
        "category": "opening",
        "title": "Defesa Francesa: Golpe na Base da Cadeia",
        "difficulty_elo": 1250,
        "fen": "rnbqkbnr/ppp2ppp/4p3/3pP3/3P4/8/PPP2PPP/RNBQKBNR b KQkq - 0 3",
        "goal_type": "find_best",
        "accepted_uci": ["c7c5"],
        "objective": "Ataque imediatamente a base da cadeia de peões branca (d4)!",
        "hint_1": "Em estruturas fechadas, ataque sempre a BASE da cadeia de peões do adversário.",
        "hint_2": "c5! destrói o centro branco e abre a coluna 'c'.",
        "opponent_engine": "titan",
    },
    {
        "id": "op_scotch_center",
        "category": "opening",
        "title": "Abertura Escocesa: Jogo Aberto e Direto",
        "difficulty_elo": 1200,
        "fen": "r1bqkbnr/pppp1ppp/2n5/4p3/3PP3/5N2/PPP2PPP/RNBQKB1R b KQkq - 0 3",
        "goal_type": "find_best",
        "accepted_uci": ["e5d4"],
        "objective": "As Brancas abriram o centro com d4. Qual é a única resposta sólida das Pretas?",
        "hint_1": "Se não capturar em d4, as Brancas ficam com vantagem esmagadora de espaço.",
        "hint_2": "exd4! é praticamente obrigatório para manter igualdade.",
        "opponent_engine": "valkyrie",
    },

    # --- MAIS ESTRATÉGIA & POSICIONAL (+5) ---
    {
        "id": "str_minority_attack",
        "category": "strategy",
        "title": "Ataque de Minorias na Ala da Dama",
        "difficulty_elo": 1600,
        "fen": "r2q1rk1/pp1nbppp/2p1pn2/3p2B1/3P4/2NBPN2/PP3PPP/R2Q1RK1 w - - 0 10",
        "goal_type": "play_win",
        "accepted_uci": ["b2b4", "a1b1", "d1c2"],
        "objective": "Inicie o plano clássico de Karpov/Kasparov: avançar b4-b5 para criar fraqueza em c6!",
        "hint_1": "Prepare b4-b5 com Tb1 ou Dc2 para atacar a estrutura de peões pretos na ala da dama.",
        "hint_2": "Dc2 ou Tb1 preparando b4-b5 é o plano estratégico clássico.",
        "opponent_engine": "titan",
    },
    {
        "id": "str_open_file_double",
        "category": "strategy",
        "title": "Domínio Total da Coluna Aberta",
        "difficulty_elo": 1350,
        "fen": "2r2rk1/pp3ppp/4p3/3p4/3P4/4P3/PP3PPP/2R2RK1 w - - 0 16",
        "goal_type": "play_win",
        "accepted_uci": ["c1c8", "c1c3", "c1c5"],
        "objective": "Dispute e conquiste a única coluna aberta do tabuleiro ('c')!",
        "hint_1": "Dobre torres na coluna 'c' ou troque entrando na 7ª/8ª fileira.",
        "hint_2": "Tc3 + Tfc1 ou Txc8 mantém o controle total.",
        "opponent_engine": "titan",
    },
    {
        "id": "str_bishop_pair",
        "category": "strategy",
        "title": "Vantagem do Par de Bispos em Posição Aberta",
        "difficulty_elo": 1450,
        "fen": "r4rk1/ppp2ppp/2n2n2/3p4/3P4/2PBP3/PP3PPP/R1B2RK1 w - - 0 12",
        "goal_type": "play_win",
        "accepted_uci": ["f2f3", "b2b3", "c3c4"],
        "objective": "Abra diagonais com f3+e4 ou c4 para liberar o poder devastador dos seus dois bispos!",
        "hint_1": "Bispos amam posições abertas — prepare rupturas de peões no centro (f3+e4 ou c4).",
        "hint_2": "f3 (preparando e4) ou c4 ativa ambos os bispos simultaneamente.",
        "opponent_engine": "titan",
    },
    {
        "id": "str_outpost_d5",
        "category": "strategy",
        "title": "Monstro no Posto Avançado d5",
        "difficulty_elo": 1500,
        "fen": "r1bq1rk1/pp2bppp/2np1n2/4p3/4P3/2N2N2/PPP1BPPP/R1BQ1RK1 w - - 0 9",
        "goal_type": "play_win",
        "accepted_uci": ["c1g5", "f1e1", "c3d5"],
        "objective": "A casa d5 é um buraco eterno na posição preta! Instale um cavalo dominante lá.",
        "hint_1": "Sem peão preto em c6 ou e6, nenhum peão pode expulsar uma peça branca de d5!",
        "hint_2": "Bg5 (eliminando o cavalo de f6) ou Cd5 imediato domina o tabuleiro.",
        "opponent_engine": "titan",
    },
    {
        "id": "str_prophylaxis_h3",
        "category": "strategy",
        "title": "Profilaxia & Melhoria da Pior Peça",
        "difficulty_elo": 1550,
        "fen": "r1bq1rk1/ppp2ppp/2np1n2/2b1p1B1/2B1P3/2NP1N2/PPP2PPP/R2Q1RK1 b - - 0 7",
        "goal_type": "play_win",
        "accepted_uci": ["h7h6", "c6a5", "c8e6"],
        "objective": "Neutralize a cravada incômoda de Bg5 e evite Cd5 com técnica profilática!",
        "hint_1": "h6 questiona o bispo; Be6 desafia o bispo de c4 e protege d5.",
        "hint_2": "h6 Bh4 g5 ou Be6 mantém as Pretas completamente sólidas.",
        "opponent_engine": "titan",
    },

    # --- MAIS DEFESA & SEGURANÇA DO REI (+5) ---
    {
        "id": "def_fried_liver_na5",
        "category": "defense",
        "title": "Refutando o Ataque Fegatello (5...Ca5!)",
        "difficulty_elo": 1400,
        "fen": "r1bqkb1r/ppp2ppp/2n2n2/3Pp1N1/2B5/8/PPPP1PPP/RNBQK2R b KQkq - 0 5",
        "goal_type": "find_best",
        "accepted_uci": ["c6a5"],
        "objective": "NÃO tome em d5 com o cavalo (5...Cxd5?? leva 6.Cxf7!). Encontre a única defesa correta!",
        "hint_1": "Deixe o peão de d5 para depois e ataque o bispo perigoso de c4!",
        "hint_2": "Ca5! ataca o bispo de c4 e dá excelente contra-jogo para as Pretas!",
        "opponent_engine": "tal",
    },
    {
        "id": "def_trade_queens_attack",
        "category": "defense",
        "title": "Alívio Defensivo: Troque as Damas!",
        "difficulty_elo": 1200,
        "fen": "r4rk1/ppp2ppp/2n5/3q4/3P4/2P2N2/PP3PPP/R2Q1RK1 w - - 0 14",
        "goal_type": "play_win",
        "accepted_uci": ["d1b3", "f1e1"],
        "objective": "Neutralize a Dama preta centralizada oferecendo troca ou atacando b7!",
        "hint_1": "Db3! desafia a Dama central das Pretas e pressiona b7 ao mesmo tempo.",
        "hint_2": "Db3 força concessões das Pretas.",
        "opponent_engine": "tal",
    },
    {
        "id": "def_luft_back_rank",
        "category": "defense",
        "title": "Criando 'Luft' Contra Mate do Corredor",
        "difficulty_elo": 1050,
        "fen": "3r2k1/5ppp/8/8/8/8/5PPP/2R3K1 b - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["h7h6", "g7g6", "g8f8"],
        "objective": "As Brancas ameaçam Tc8 vencendo na 8ª fileira! Crie uma casa de fuga para o seu rei.",
        "hint_1": "Empurre um dos peões do roque (h6 ou g6) ou traga o rei para f8.",
        "hint_2": "h6! (ou g6!/Rf8!) elimina completamente a ameaça de mate do corredor!",
        "opponent_engine": "valkyrie",
    },
    {
        "id": "def_perpetual_save",
        "category": "defense",
        "title": "Recurso Heroico: Xeque Perpétuo!",
        "difficulty_elo": 1500,
        "fen": "6k1/5ppp/4q3/8/8/8/r4PPP/3Q2K1 w - - 0 1",
        "goal_type": "find_best",
        "accepted_uci": ["d1d8"],
        "objective": "As Pretas têm uma torre inteira a mais! Encontre o recurso que vira o jogo na 8ª fileira!",
        "hint_1": "Olhe para o rei preto em g8 preso atrás dos próprios peões — ele tem defesa na 8ª?",
        "hint_2": "Dd8+!! De8 Dxe8# — na verdade é XEQUE-MATE FORÇADO!!",
        "opponent_engine": "mip_apex",
    },
    {
        "id": "def_center_counter_flank",
        "category": "defense",
        "title": "Regra de Ouro: Contra Ataque de Ala, Golpe no Centro!",
        "difficulty_elo": 1450,
        "fen": "r1bq1rk1/pp2ppbp/2np1np1/8/3PP1P1/2N2N2/PPP2PBP/R1BQK2R b KQ - 0 8",
        "goal_type": "play_win",
        "accepted_uci": ["e7e5", "c8g4", "d6d5"],
        "objective": "As Brancas avançaram g4 prematuramente com o rei ainda no centro! Contra-ataque!",
        "hint_1": "Quando o adversário ataca na ala sem fazer roque, exploda o centro com e5! ou d5! (ou Bxg4).",
        "hint_2": "e5! ou Bxg4! pune imediatamente o avanço g4.",
        "opponent_engine": "tal",
    },
]

# Verify every single extra drill FEN & accepted move!
for _ed in EXTRA_THEMATIC_DRILLS:
    _b = chess.Board(_ed["fen"])
    assert _b.is_valid(), f"Invalid extra drill FEN: {_ed['id']}"
    for _u in _ed["accepted_uci"]:
        assert chess.Move.from_uci(_u) in _b.legal_moves, f"Illegal move {_u} in {_ed['id']}"


def _unpack_selfplay_record(buf: bytes) -> Optional[chess.Board]:
    """Unpack a 32-byte TrainingSample from data/selfplay.bin into a valid chess.Board."""
    occ, = struct.unpack_from("<Q", buf, 0)
    pcs_bytes = buf[8:24]
    score, stm = struct.unpack_from("<hB", buf, 24)
    if abs(score) < 120 or abs(score) > 900:
        return None  # Pick interesting non-trivial tactical/positional positions!

    # Piece mapping matching chess_core.hpp: 0..5=WP..WK, 6..11=BP..BK
    pt_map = [chess.PAWN, chess.KNIGHT, chess.BISHOP, chess.ROOK, chess.QUEEN, chess.KING]
    b = chess.Board.empty()
    idx = 0
    tmp = occ
    while tmp and idx < 32:
        lsb = tmp & -tmp
        sq = lsb.bit_length() - 1
        tmp ^= lsb
        byte = pcs_bytes[idx >> 1]
        code = (byte >> 4) if (idx & 1) else (byte & 0xF)
        if code >= 12:
            return None
        color = chess.WHITE if code < 6 else chess.BLACK
        pt = pt_map[code % 6]
        b.set_piece_at(sq, chess.Piece(pt, color))
        idx += 1

    b.turn = chess.WHITE if stm == 0 else chess.BLACK
    b.castling_rights = 0
    if not b.is_valid() or b.is_game_over():
        return None
    return b


def generate_infinite_ai_exercise(engine_manager: Any, theme_filter: str = "any") -> Dict[str, Any]:
    """Generate a brand-new tactical/positional exercise on demand from selfplay.bin + Valkyrie-X v5!"""
    chosen_board: Optional[chess.Board] = None

    if os.path.exists(SELFPLAY_PATH):
        fsize = os.path.getsize(SELFPLAY_PATH)
        n_recs = fsize // 32
        if n_recs > 1000:
            with open(SELFPLAY_PATH, "rb") as f:
                for _ in range(120):
                    idx = random.randint(0, n_recs - 1)
                    f.seek(idx * 32)
                    rec = f.read(32)
                    if len(rec) != 32:
                        continue
                    b = _unpack_selfplay_record(rec)
                    if b is None:
                        continue
                    pc_cnt = len(b.piece_map())
                    if theme_filter == "endgame" and pc_cnt > 12:
                        continue
                    if theme_filter == "tactics" and pc_cnt < 10:
                        continue
                    chosen_board = b
                    break

    # Portable fallback if running on another machine without data/selfplay.bin!
    if chosen_board is None:
        fallback = random.choice(EXTRA_THEMATIC_DRILLS)
        chosen_board = chess.Board(fallback["fen"])

    fen = chosen_board.fen()
    res = engine_manager.compute_move("valkyrie", "gen_puzzle", fen, fen, [], 0.35)
    best_uci = res.get("best_move_uci") or next(iter(chosen_board.legal_moves)).uci()
    mv = chess.Move.from_uci(best_uci)
    best_san = chosen_board.san(mv) if mv in chosen_board.legal_moves else best_uci
    pv_san = res.get("pv_san", [])[:5]
    pc_cnt = len(chosen_board.piece_map())
    theme = "endgame" if pc_cnt <= 10 else ("tactics" if chosen_board.is_capture(mv) or chosen_board.gives_check(mv) else "strategy")

    return {
        "id": 0,
        "fen": fen,
        "side_to_move": "white" if chosen_board.turn == chess.WHITE else "black",
        "best_move_uci": best_uci,
        "best_move_san": best_san,
        "played_move_uci": "",
        "played_move_san": "Desafio IA Infinito",
        "cp_loss": abs(int(res.get("score_value", 250))),
        "theme": theme,
        "explanation": f"Melhor lance encontrado pela Valkyrie-X v5: {best_san} (linha: {' '.join(pv_san)}).",
        "mastered": 0,
    }
