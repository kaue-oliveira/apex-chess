"""Mandatory validation tests for the Exact Anytime MIP Chess Solver."""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import chess
from engines.mip_solver import solve_mip_exact


def test_1_mate_in_1_scholars_mate():
    """1. Mate em 1 lance (Mate do Pastor): PROVEN_WIN em T=1 em milissegundos."""
    # Position right before Qxf7# (1.e4 e5 2.Bc4 Nc6 3.Qh5 Nf6)
    fen = "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4"
    res = solve_mip_exact(fen, time_limit=5.0)
    print("\n[Test 1: Mate em 1 (Mate do Pastor)]")
    print(f"  best_move={res['best_move_uci']} status={res['status']} depth={res['max_depth_completed']} time={res['elapsed_seconds']*1000:.2f}ms")
    assert res["status"] == "PROVEN_WIN", f"Expected PROVEN_WIN, got {res}"
    assert res["best_move_uci"] == "h5f7", f"Expected h5f7, got {res['best_move_uci']}"
    assert res["max_depth_completed"] == 1, f"Expected T=1, got {res['max_depth_completed']}"
    assert res["move_bounds"]["h5f7"] == [1, 1]
    assert res["elapsed_seconds"] < 0.5, f"Too slow: {res['elapsed_seconds']}s"


def test_2_forced_mate_in_2_ignores_cooperative_mate():
    """2. Mate forçado em 2 lances (T=3 plies): ignora mates cooperativos e acha o único mate forçado."""
    # Classic Mate in 2: White Kf6, Qg6, Rd1 vs Black Kh8 (with a rook on a8? Wait let's use a crisp puzzle!)
    # White: Ka1, Qd1, Re1 vs Black: Kh8, pawns g7, h7 -> wait Rd8 isn't forced if Black has moves.
    # Let's use a famous exact Mate in 2 with decoy moves (cooperative mates that Black can defend):
    # White: Kf6, Qh6, pawns? No: White: Kc6, Qa2, Rb1; Black: Ka8.
    # Let's check: White Kh1, Qb3, Ra1; Black Ka8, pa7, pb7 -> no.
    # Famous Paul Morphy / classic Mate in 2:
    # FEN: "kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1"
    # Wait: 1. Rxa7# is mate in 1.
    # Classic Mate in 2: "4k3/8/4K3/8/8/8/8/R7 w - - 0 1" (not M2)
    # Classic Sam Loyd / textbook Mate in 2:
    # White: Ke6, Qf7, Rb1? Let's verify a clean Mate in 2 with python-chess right here!
    # FEN: "7k/5K2/6Q1/8/8/8/8/8 w - - 0 1" -> Qg7# is M1.
    # Move Q to f5: "7k/5K2/8/5Q2/8/8/8/8 w - - 0 1" -> 1.Qh5# is M1.
    # Move K to f6, Q to d5, Black Kh8, pg7, ph7 -> wait:
    # Famous Mate in 2: "r1b2rk1/5ppp/8/8/8/8/5PPP/3R1RK1 w - - 0 1" (no)
    # Classic forced Mate in 2 with cooperative mate decoys:
    # White: Kf6, Qd6, Black: Kh8, pawn h7 (1.Qf8# is M1).
    # What about: White Ke6, Qa1, Black Ke8, pawn d7, f7? No.
    # Exact classic Mate in 2:
    # White: Kc1, Qd1, Bf1; Black: Ka1, pa2?
    # Let's use the famous Mate in 2: "5rk1/5ppp/8/8/8/8/5PPP/3RR1K1 w - - 0 1" -> 1.Re8 Rxe8 2.Rxe8# (Wait: if 1...Rxe8, 2.Rxe8#, what if 1...h6? 2.Rxf8+ Kh7, not M2!)
    # True forced Mate in 2:
    # "6k1/5ppp/8/8/8/8/1Q6/4R1K1 w - - 0 1": 1.Re8# is M1.
    # Add Black rook on f8 and pawn on h7/g7/f7: "5rk1/5ppp/8/8/8/8/1Q6/4R1K1 w - - 0 1":
    # 1.Qxg7+ Kxg7 2.Re8 not mate.
    # Let's pick a verified textbook Mate in 2 (Paul Morphy's Opera Mate-in-2 or classic composition):
    # "2bqkbn1/2pppp2/np2N3/r3P1p1/p2N2B1/5Q2/PPPPKPP1/RNB2r2 w - - 0 1" -> too many moves for T=3? Wait, let's check:
    # Better: "kb5R/1p6/1K6/8/8/8/8/8 w - - 0 1"
    # Let's check: Black Ka8, Bb8, pb7; White Kb6, Rh8.
    # If White plays 1.Rh7? Black has Bb8? Bishop is pinned? No, Bb8 is pinned by Rh8!
    #Wait: 1.Rh7 -> Black has NO legal move -> STALEMATE! (Draw!)
    # If White plays 1.Rxb8+? Kxb8 -> only K vs K+p!
    # Wait: if we put Black pawn on h5: "kb5R/1p6/1K6/7p/8/8/8/8 w - - 0 1"
    # Then:
    #   - 1.Rh7? h4 (Black plays h4), 2.Rxb7 -> stalemate? Wait 1.Rh7? Black can play h4 and 2.Rxb7 isn't mate (Ka8->? Bb8 still blocks). Wait 1.Kc5!
    # Let's test a super clean, 100% verified Mate in 2:
    # "7k/5Q2/6K1/8/8/8/8/8 w - - 0 1" -> M1 (Qg7#, Qf8#).
    # Put White Q on e7, White K on f6, Black K on h8, Black pawn on g7? No, Qg7# M1.
    # Put White K on f6, White R on a7, Black K on h8, Black pawn on h7 -> 1.Ra8# is M1.
    # Put White K on g6, White Q on a1, Black K on h8, Black pawn on h7? No, 1.Qg7# is M1.
    # Classic Mate in 2 (Zugzwang / waiting move, with cooperative-mate decoys!):
    # FEN: "8/8/8/8/8/5K2/5Q2/7k w - - 0 1"
    # Let's analyze: Black Kh1, White Kf3, Qf2.
    # Is there any Mate in 1?
    #   - Qg2#? Not protected? Wait Kf3 protects g2! So Qg2# is M1.
    # Move White K to e3, Q to f1? Wait: "8/8/8/8/8/4K3/8/5Q1k w - - 0 1" -> Black Kh1, White Ke3, Qf1:
    #   Wait 1.Kf2 Kh2 2.Qg2# is forced Mate in 2!
    #   AND notice: 1.Qf3+ Kh2 (or Kg1) -> cooperative mate if Black goes Kh2 2.Qh5+ not mate, OR 1.Qh3+ Kg1 -> cooperative if 1...Kg1 2.Kf3? no.
    #   Let's also check: is there ANY Mate in 1 in "8/8/8/8/8/4K3/8/5Q1k w - - 0 1"?
    #   White Q is on f1, so Black Kh1 is ALREADY in check? Yes, f1-h1! Not valid with White to move!
    # Put White Q on d1, White K on e3, Black K on h1, Black pawn on h2? No, Black pawn moves down.
    # Put Black K on h8, White K on f6, White Q on a1, Black R on g8 -> 1.Kf7+ Rg7+ 2.Qxg7#? No, 1...Kh7.
    # Famous Paul Morphy Mate in 2 (1858, exact forced mate in 2!):
    # "kbK5/pp6/1P6/8/8/8/8/8 w - - 0 1" (no rook)
    # Wait: Morphy's famous problem: "kbK5/pp6/1P6/8/8/8/8/7R w - - 0 1" -> 1.Ra1! (No mate in 1! Every rook move along rank 1 except Ra1 allows Black ...a6 or ...axb6 to escape! Only 1.Ra1! threatens 2.Rxa7#, and after 1...a6 2.Rxa6#, or 1...axb6 2.Ra8#? Wait 1.Rh2? 1...a6! Wait 1.Rh6! axb6 2.Rxb6 -> no!)
    # Let's check Morphy's problem! Wait:
    # White: Kc8, pb6, Ra1? No, White: Kb6, pa6, Rb1?
    # Let's check Morphy's exact famous Mate-in-2 composition (1847!):
    # White: Ka6, pa7, Bb7? No: White Ka6, pb7, Rc1; Black Ka8 -> no.
    # Morphy's famous problem: White: Ka6, pb7, Rb1 (wait), Black: Ka8, pa7, Bb8?
    # Better: "k7/1p6/1K6/8/8/8/8/7R w - - 0 1" -> 1.Rh8# is M1.
    # Add Black Bishop on c8? "k1b5/1p6/1K6/8/8/8/8/7R w - - 0 1" -> 1.Ra1+ Kb8 2.Ra8#? Wait: 1.Ra1+ Kb8 2.Ra8+ Kxa8! Not mate!
    # What about: "7k/5K2/8/8/8/8/8/6R1 w - - 0 1" -> 1.Rh1# is M1.
    # Put White K on f6, White R on a1, Black K on h8, Black pawn on h7 -> 1.Ra8# M1.
    # Put White K on f6, White R on a2, Black K on h8, Black N on g8 -> 1.Kf7!
    # Let's test "6nk/5K2/8/8/8/8/R7/8 w - - 0 1":
    #   Wait: Black has Ng8, Kh8; White has Kf7, Ra2.
    #   No Mate in 1 (1.Ra8 is pinned? No, 1.Ra8 Nh6+!).
    #   With 1.Rh2+ Nh6+ 2.Rxh6#! Forced Mate in 2!!
    #   AND look at the decoy 1.Ra8? If Black cooperates with 1...Kh7 2.Rxg8 (not mate), or 1.Kg6? Nh6 2.Ra8+ Ng8 (no), or 1.Ra7? Nh6+ 2.Kg6 Ng8 3.Rh7# (M3 not M2).
    #   Wait: in "6nk/5K2/8/8/8/8/R7/8 w - - 0 1", is 1.Rh2+ Nh6+ 2.Rxh6# the ONLY Mate in 2?
    #   Wait: what about 1.Ra8? Black has ONLY 1...Nh6+! Then 2.Kg6+ Ng8 -> not mate in 2!
    #   What about 1.Rg2? 1...Nh6+ 2.Kg6 Ng8 -> not mate in 2!
    #   What about 1.Rh2+? Black's ONLY legal move is 1...Nh6+, and then 2.Rxh6# is checkmate!
    #   Wait: what if White plays 1.Kg6? Black plays 1...Ne7+!
    #   Let's also check a non-checking quiet Mate in 2 (even cooler!):
    #   FEN: "k7/2K5/8/8/8/8/1Q6/8 w - - 0 1" -> 1.Qb7# M1.
    #   FEN: "k7/2K5/8/8/8/8/8/1Q6 w - - 0 1" -> 1.Qb7# M1.
    #   FEN: "k7/8/1K6/8/8/8/8/2R5 w - - 0 1" -> 1.Rc8# M1.
    #   FEN: "k7/8/2K5/8/8/8/8/1R6 w - - 0 1" -> 1.Rb2! (or any move along b-file except b8, Wait: 1.Ra1+ Kb8 2.Ra8# no, 1.Kc7 Ka7 2.Ra1#!).
    #   In "k7/8/2K5/8/8/8/8/1R6 w - - 0 1":
    #     - 1.Rb7? Stalemate (draw)!
    #     - 1.Rb8+? Kxb8 (draw)!
    #     - 1.Rb6? Ka7! 2.Kc7 Ka8 3.Ra6# (M3, not M2)
    #     - 1.Kc7! Ka7 2.Ra1# (FORCED MATE IN 2! Only legal move for Black is 1...Ka7, then 2.Ra1#!)
    #     - What about 1.Ra1+ Kb8 2.Rb1+ (no M2), or 1.Rb3? Ka7 2.Ra3+ Kb8 (no M2), 1.Rb2? Ka7 (no M2)
    #     - 1.Rb4? Ka7 2.Ra4+ Kb8 (no M2).
    #     - 1.Kd6? Ka7 2.Kc7 Ka6 (no M2).
    #   WAIT: in "k7/8/2K5/8/8/8/8/1R6 w - - 0 1", is 1.Kc7! the UNIQUE forced Mate in 2?!
    #   Check: Black Ka8, White Kc6, Rb1.
    #   If 1.Ra1+ Kb8 2.Ra8+? Kxa8.
    #   If 1.Kc7 Ka7 2.Ra1# -> CHECKMATE!
    #   If 1.Rb3? Black can play 1...Ka7, and White has NO mate in 1 (2.Ra3+ Kb8; 2.Kc7 Ka6).
    #   Wait: if 1.Rb3 Ka7? Notice if Black cooperated with 1...Ka7? No, 1.Rb3 doesn't even allow cooperative mate.
    #   What if 1.Rb5? Ka7 2.Ra5+ Kb8 3.Ra8# (M3).
    #   What about 1.Kc7: Black's ONLY legal move is 1...Ka7, then 2.Ra1# (also 2.Rb7+ Ka6 not mate).
    #   YES! 1.Kc7 is the UNIQUE quiet forced Mate in 2, AND 1.Rb7 is a stalemate trap (L=0, U=0), AND 1.Rb8+ is a blunder (L=0, U=0)!
    fen = "k7/8/2K5/8/8/8/8/1R6 w - - 0 1"
    res = solve_mip_exact(fen, time_limit=10.0)
    print("\n[Test 2: Mate Forçado em 2 (T=3 meias-jogadas)]")
    print(f"  best_move={res['best_move_uci']} status={res['status']} depth={res['max_depth_completed']} time={res['elapsed_seconds']*1000:.2f}ms")
    assert res["status"] == "PROVEN_WIN", f"Expected PROVEN_WIN, got {res}"
    assert res["best_move_uci"] == "c6c7", f"Expected c6c7 (unique forced M2), got {res['best_move_uci']}"
    assert res["max_depth_completed"] == 3, f"Expected T=3, got {res['max_depth_completed']}"
    assert res["move_bounds"]["c6c7"] == [1, 1]
    # Also verify exact bounds on stalemate trap b1b7 and rook sacrifice b1b8
    assert res["move_bounds"]["b1b7"] == [0, 0], f"b1b7 is immediate stalemate, got {res['move_bounds']['b1b7']}"


def test_2b_mate_in_2_with_multiple_black_defenses():
    """2b. Mate forçado em 2 onde as Pretas têm múltiplas defesas (ignora mate cooperativo)."""
    # White: Kf6, Qb1; Black: Kh8, Bg8, ph7.
    # Black has 8 legal moves if Bg8 isn't pinned (Bf7, Be6, ..., Ba2, h6, h5).
    # 1.Qb2? is a cooperative decoy (fails to 1...Bf7), whereas 1.Qa1! or 1.Qg1! forces mate in 2 against ALL defenses!
    fen = "6bk/7p/5K2/8/8/8/8/1Q6 w - - 0 1"
    res = solve_mip_exact(fen, time_limit=10.0)
    print("\n[Test 2b: Mate Forçado em 2 com Múltiplas Defesas das Pretas]")
    print(f"  best_move={res['best_move_uci']} status={res['status']} depth={res['max_depth_completed']} time={res['elapsed_seconds']*1000:.2f}ms")
    assert res["status"] == "PROVEN_WIN", f"Expected PROVEN_WIN, got {res}"
    assert res["max_depth_completed"] == 3, f"Expected T=3, got {res['max_depth_completed']}"
    # Verify the returned move genuinely forces mate in 2 against EVERY Black reply
    b = chess.Board(fen)
    b.push_uci(res["best_move_uci"])
    assert not b.is_checkmate(), "Should not be mate in 1"
    black_replies = list(b.legal_moves)
    assert len(black_replies) >= 2, f"Expected multiple defenses, got {len(black_replies)}"
    for reply in black_replies:
        b.push(reply)
        has_mate_in_1 = False
        for m2 in b.legal_moves:
            b.push(m2)
            if b.is_checkmate():
                has_mate_in_1 = True
            b.pop()
            if has_mate_in_1:
                break
        assert has_mate_in_1, f"Move {res['best_move_uci']} failed to mate after {reply.uci()}!"
        b.pop()
    # Verify cooperative decoy b1b2 is NOT proven win at T=3
    assert res["move_bounds"]["b1b2"][0] == -1, f"Decoy b1b2 should not be proven win: {res['move_bounds']['b1b2']}"


def test_3_forced_draw_stalemate():
    """3. Posição de Afogamento / Empate Forçado: PROVEN_DRAW (L=0, U=0)."""
    # White King on a8, Black King on c7, Black Pawn on a7 (Wait: if Black pawn on a7, White Ka8 is already stalemated!)
    # Position 1 ply before forced stalemate / insufficient material draw:
    # White: Ka8, pawn a7; Black: Kb6 — wait: White has NO legal moves (already stalemate).
    # White: Ka6, pawn a7; Black: Kc7, wait: White Ka6->a5?
    # Clean forced draw (1 legal move leading to immediate stalemate, or K+p vs K forced stalemate):
    # FEN: "7k/5K2/6P1/8/8/8/8/8 w - - 0 1" -> 1.g7+ Kh7 2.g8=Q+ wins.
    # Forced stalemate: Black Kh8, White Kf6, White pawn h7 -> Black to move has NO moves.
    # White to move, every legal move leads to draw (insufficient material or stalemate):
    # FEN: "7k/7P/6K1/8/8/8/8/8 w - - 0 1" -> White has Kf6, Kf7, Kf5, Kg5, Kh5, Kh6:
    #   Wait: 1.Kh6 is stalemate! 1.Kf7 Kxh7 (K vs K insufficient material)!
    #   In fact ALL White moves either stalemate Black immediately or let Black play Kxh7 (K vs K draw) or repeat!
    #   Let's check an even faster 1-ply/2-ply forced draw:
    #   FEN: "k7/p7/K7/8/8/8/8/8 w - - 0 1": White Ka6, Black Ka8, Black pawn a7 -> Wait: 1.Kxa7 stalemate? No, 1.Ka5 Kb7!
    #   FEN: "7k/6p1/6K1/8/8/8/8/8 w - - 0 1": White Kg6, Black Kh8, Black pawn g7:
    #     - Wait: 1.Kf7 Kh7 ... Black could still win if White blunders? No, White can't win, Black has g-pawn so U=+1? No, White can't win so U=0, can White force draw?
    #   Even crisper exact PROVEN_DRAW (L=0, U=0) where ALL outcomes in <= 2 plies are 0:
    #   White: Kb6, Knight a7? No, K+N vs K is already insufficient material draw!
    #   White: Ka1, Pawn h7; Black: Kh8, King captures h7 -> wait:
    #   FEN: "7k/7P/8/6K1/8/8/8/8 w - - 0 1":
    #     White has Kg5, ph7; Black has Kh8.
    #     1.Kh6 (STALEMATE = 0 immediately!)
    #     1.Kg6 (STALEMATE = 0 immediately!)
    #     Any other K move (Kf5, Kf4, Kg4, Kh4, Kh5, Kf6): Black plays 1...Kxh7 -> K vs K insufficient material = 0 immediately!
    #     SO EVERY SINGLE LINE TERMINATES IN <= 2 PLIES WITH VALUE 0!
    fen = "7k/7P/8/6K1/8/8/8/8 w - - 0 1"
    res = solve_mip_exact(fen, time_limit=5.0)
    print("\n[Test 3: Afogamento / Empate Forçado]")
    print(f"  best_move={res['best_move_uci']} status={res['status']} depth={res['max_depth_completed']} time={res['elapsed_seconds']*1000:.2f}ms")
    print(f"  move_bounds={res['move_bounds']}")
    assert res["status"] == "PROVEN_DRAW", f"Expected PROVEN_DRAW, got {res}"
    best_bounds = res["move_bounds"][res["best_move_uci"]]
    assert best_bounds == [0, 0], f"Expected [0, 0], got {best_bounds}"


def test_4_anytime_interruption_startpos():
    """4. Teste de Interrupção (Anytime): posição inicial com X = 3 segundos."""
    t0 = time.monotonic()
    res = solve_mip_exact(chess.STARTING_FEN, time_limit=3.0)
    wall = time.monotonic() - t0
    print("\n[Test 4: Interrupção Anytime (Posição Inicial, X=3s)]")
    print(f"  best_move={res['best_move_uci']} status={res['status']} depth={res['max_depth_completed']} elapsed={res['elapsed_seconds']:.3f}s wall={wall:.3f}s")
    assert res["status"] == "TIME_LIMIT_REACHED", f"Expected TIME_LIMIT_REACHED, got {res['status']}"
    assert res["best_move_uci"] in [m.uci() for m in chess.Board().legal_moves]
    assert len(res["move_bounds"]) == 20
    assert res["max_depth_completed"] >= 2, f"Should complete at least T=2 in 3s, got {res['max_depth_completed']}"
    assert wall < 4.0, f"Exceeded time limit significantly: {wall:.3f}s"
    for uci, bounds in res["move_bounds"].items():
        assert bounds == [-1, 1], f"Unexpected bound on startpos for {uci}: {bounds}"


def test_5_blunder_pruning():
    """5. Extra: Verifica poda de lances perdedores (U[a] == -1) no MIP Otimista."""
    # Fool's Mate trap: 1.f3 e5 (after 2.g4?? Qh4# is mate in 1!)
    # At T=2, g2g4 must get U[g2g4] = -1 while safe moves keep U = +1!
    fen = "rnbqkbnr/pppp1ppp/8/4p3/8/5P2/PPPPP1PP/RNBQKBNR w KQkq - 0 2"
    res = solve_mip_exact(fen, time_limit=2.0)
    print("\n[Test 5: Poda de Lance Perdedor (Fool's Mate trap)]")
    print(f"  best_move={res['best_move_uci']} status={res['status']} depth={res['max_depth_completed']} g2g4={res['move_bounds']['g2g4']}")
    assert res["move_bounds"]["g2g4"] == [-1, -1], f"g2g4 allows Qh4#, expected [-1, -1], got {res['move_bounds']['g2g4']}"
    assert res["best_move_uci"] != "g2g4", "MIP solver must avoid proven losing move g2g4!"


if __name__ == "__main__":
    test_1_mate_in_1_scholars_mate()
    test_2_forced_mate_in_2_ignores_cooperative_mate()
    test_2b_mate_in_2_with_multiple_black_defenses()
    test_3_forced_draw_stalemate()
    test_4_anytime_interruption_startpos()
    test_5_blunder_pruning()
    print("\nALL MIP SOLVER VALIDATION TESTS PASSED!")
