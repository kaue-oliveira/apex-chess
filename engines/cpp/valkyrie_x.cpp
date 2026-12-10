/*
 * Valkyrie-X v3 — Frontier Hand-Crafted NNUE + Tactical Apex C++ Chess Engine
 *
 * 100% written from scratch in C++ with zero external chess libraries or weights.
 * Architecture (distinct from Titan-AB v3):
 *  - AVX2 Incremental Perspective SCReLU NNUE (768->256)x2->1 trained by our own pipeline
 *  - Adaptive NNUE + Dynamic Threat/Safe-Check/Space/KBNK/KPK HCE Hybrid
 *  - 4-Bucket 64-Byte Cache-Line-Aligned Lockless TT (256 MB) + Prefetch + TT-PV tracking
 *  - Portable Auto-Detected Multi-Threaded Lazy SMP + Best-Thread Consensus Voting
 *  - 4-Ply Continuation History (1-ply + 2-ply + 4-ply!) + Capture History
 *  - Triple Correction History (Pawn + White Non-Pawn + Black Non-Pawn)
 *  - Singular + Double + Multi-Cut + Negative Extensions + ProbCut + LMR Deeper/Shallower Re-search
 *  - Built-in Sharp Tactical GM Opening Book + UCI `searchmoves` support (used by MIP-Apex!)
 */

#include "chess_core.hpp"
#include "nnue.hpp"
#include "opening_book.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>

using namespace chess;

namespace valkyrie {

constexpr int INF = 32000;
constexpr int MATE_SCORE = 31000;
constexpr int MATE_BOUND = 30000;
constexpr int MAX_PLY = 128;

constexpr int MG_VAL[6] = {90, 345, 375, 495, 1040, 0};
constexpr int EG_VAL[6] = {102, 295, 315, 535, 960, 0};
constexpr int PHASE_WEIGHT[6] = {0, 1, 1, 2, 4, 0};

constexpr int MG_PST[6][64] = {
    { 0,0,0,0,0,0,0,0, 95,128,72,102,82,118,42,-5, -4,12,30,38,70,62,26,-15,
      -12,14,12,28,30,18,16,-20, -22,0,4,20,24,10,8,-22, -22,-4,-2,-6,8,6,28,-12,
      -30,2,-16,-22,-16,22,36,-18, 0,0,0,0,0,0,0,0 },
    { -150,-78,-32,-40,45,-75,-18,-100, -64,-30,68,42,30,66,12,-14, -40,56,42,72,88,124,74,38,
      -6,20,26,58,44,70,24,20, -10,8,20,18,32,24,22,-6, -20,-4,16,14,22,22,24,-14,
      -28,-46,-10,0,4,18,-12,-18, -95,-24,-52,-30,-16,-24,-20,-24 },
    { -24,6,-70,-32,-22,-36,8,-8, -22,18,-12,-8,32,58,20,-40, -12,36,44,42,38,52,38,0,
      -2,10,24,52,42,40,12,0, -4,16,18,30,36,16,14,6, 2,18,18,18,18,28,20,12,
      6,20,18,4,10,22,34,4, -30,-4,-12,-18,-12,-10,-34,-20 },
    { 30,40,34,52,62,14,32,40, 26,34,58,64,78,66,30,42, -4,20,28,38,22,44,58,18,
      -20,-10,10,26,26,34,-6,-18, -32,-22,-10,2,10,-4,6,-20, -40,-22,-14,-14,4,2,-4,-30,
      -38,-14,-18,-8,0,10,-4,-62, -16,-10,4,20,18,10,-30,-22 },
    { -24,2,28,16,54,42,42,40, -20,-32,-2,4,-10,52,28,48, -10,-14,10,12,30,54,46,52,
      -22,-22,-12,-10,2,18,2,4, -6,-22,-6,-6,2,0,6,0, -12,4,-8,0,-2,4,14,6,
      -30,-6,10,4,10,14,0,2, -2,-16,-8,10,-12,-22,-28,-44 },
    { -60,20,14,-18,-54,-32,4,14, 26,-2,-20,-8,-10,-6,-34,-26, -8,22,0,-18,-22,4,20,-20,
      -16,-20,-14,-28,-32,-26,-16,-34, -44,-4,-26,-38,-46,-42,-32,-48, -14,-14,-22,-46,-44,-30,-16,-26,
      2,8,-8,-62,-42,-16,10,10, -12,38,14,-50,6,-24,28,16 }
};

constexpr int EG_PST[6][64] = {
    { 0,0,0,0,0,0,0,0, 184,178,162,140,150,138,168,190, 98,104,88,72,62,58,84,86,
      34,26,16,8,2,6,18,18, 14,10,-2,-6,-6,-6,4,0, 4,6,-4,2,2,-4,0,-6,
      12,8,8,10,12,2,2,-6, 0,0,0,0,0,0,0,0 },
    { -54,-34,-12,-24,-28,-24,-56,-90, -22,-6,-20,0,-6,-22,-22,-48, -20,-16,12,12,2,-6,-16,-36,
      -14,6,24,26,26,14,10,-14, -16,-4,18,28,20,18,6,-16, -20,0,2,16,12,0,-18,-20,
      -38,-18,-8,-4,0,-18,-20,-40, -26,-46,-20,-14,-20,-16,-44,-58 },
    { -12,-18,-10,-6,-6,-8,-16,-22, -6,-2,8,-10,-2,-10,-2,-12, 4,-6,2,2,0,8,2,6,
      -2,10,14,12,16,12,6,4, -4,6,14,20,10,12,0,-6, -10,0,10,12,14,6,-6,-12,
      -12,-16,-6,0,6,-8,-14,-24, -20,-8,-20,-4,-8,-14,-4,-16 },
    { 14,12,18,16,14,14,10,6, 12,14,14,12,0,4,10,4, 8,8,8,6,6,-2,-4,-2,
      4,4,14,2,4,2,0,2, 4,6,8,4,-4,-6,-8,-10, -4,0,-4,0,-6,-10,-8,-14,
      -6,-6,0,2,-8,-8,-10,-2, -8,2,4,0,-4,-12,4,-18 },
    { -8,20,22,26,26,20,12,18, -14,20,32,40,56,26,30,2, -18,8,12,48,46,36,20,10,
      4,22,26,46,56,42,54,34, -16,26,20,46,32,34,38,24, -14,-24,14,8,10,18,10,6,
      -20,-22,-28,-14,-14,-22,-32,-30, -30,-26,-20,-40,-4,-30,-18,-38 },
    { -68,-32,-16,-16,-10,14,4,-16, -10,18,16,18,18,38,24,12, 12,18,24,18,22,44,42,14,
      -6,24,26,30,28,34,28,4, -16,-2,22,26,28,24,10,-10, -18,-2,12,22,24,18,8,-8,
      -24,-10,4,14,16,6,-4,-16, -50,-32,-20,-10,-26,-12,-22,-40 }
};

int MG_TABLE[12][64], EG_TABLE[12][64], LMR_TABLE[64][64];
constexpr int PASSED_MG[8] = {0, 8, 14, 26, 48, 86, 140, 0};
constexpr int PASSED_EG[8] = {0, 14, 26, 46, 84, 148, 238, 0};
constexpr int KBNK_LIGHT[64] = {
    7,6,5,4,3,2,1,0, 6,5,4,3,2,1,0,1, 5,4,3,2,1,0,1,2, 4,3,2,1,0,1,2,3,
    3,2,1,0,1,2,3,4, 2,1,0,1,2,3,4,5, 1,0,1,2,3,4,5,6, 0,1,2,3,4,5,6,7
};

nnue::Network NET;
int NNUE_WEIGHT = 60; // % blend of NNUE vs Dynamic Threat HCE
book::OpeningBook BOOK;
bool USE_BOOK = true;

void init_tables() {
    for (int pt = 0; pt < 6; ++pt) {
        for (int sq = 0; sq < 64; ++sq) {
            MG_TABLE[pt][sq]     = MG_VAL[pt] + MG_PST[pt][flip_sq(sq)];
            EG_TABLE[pt][sq]     = EG_VAL[pt] + EG_PST[pt][flip_sq(sq)];
            MG_TABLE[pt + 6][sq] = MG_VAL[pt] + MG_PST[pt][sq];
            EG_TABLE[pt + 6][sq] = EG_VAL[pt] + EG_PST[pt][sq];
        }
    }
    for (int d = 0; d < 64; ++d)
        for (int m = 0; m < 64; ++m)
            LMR_TABLE[d][m] = (d == 0 || m == 0) ? 0 : std::max(0, int(0.65 + std::log(double(d)) * std::log(double(m)) / 2.15));
}

struct PawnEntry {
    U64 key = 0;
    int16_t mg = 0;
    int16_t eg = 0;
    U64 passed[2] = {0, 0};
};
constexpr int PAWN_TT_SIZE = 16384;
constexpr int PAWN_TT_MASK = PAWN_TT_SIZE - 1;

inline int manhattan_dist(int s1, int s2) { return std::abs(sq_file(s1) - sq_file(s2)) + std::abs(sq_rank(s1) - sq_rank(s2)); }
inline int center_dist(int sq) { int f = sq_file(sq), r = sq_rank(sq); return std::max(3 - f, f - 4) + std::max(3 - r, r - 4); }

int evaluate_hce(const Position& pos, PawnEntry* pawn_tt, bool& is_exact_kpk) {
    is_exact_kpk = false;
    U64 wp = pos.bb[WP], bp = pos.bb[BP];
    int wksq = pos.king_sq(WHITE), bksq = pos.king_sq(BLACK);
    int ksq[2] = {wksq, bksq};

    if ((pos.occ[BOTH] ^ (wp | bp | sq_bb(wksq) | sq_bb(bksq))) == 0) {
        int wpc = popcount(wp), bpc = popcount(bp);
        if (wpc == 1 && bpc == 0) {
            is_exact_kpk = true;
            int psq = lsb(wp);
            if (!kpk::probe(WHITE, wksq, bksq, psq, pos.side)) return 0;
            int sc = 720 + sq_rank(psq) * 48 + (14 - manhattan_dist(wksq, psq)) * 8;
            return (pos.side == WHITE) ? sc : -sc;
        }
        if (bpc == 1 && wpc == 0) {
            is_exact_kpk = true;
            int psq = lsb(bp);
            if (!kpk::probe(BLACK, bksq, wksq, psq, pos.side)) return 0;
            int sc = 720 + (7 - sq_rank(psq)) * 48 + (14 - manhattan_dist(bksq, psq)) * 8;
            return (pos.side == BLACK) ? sc : -sc;
        }
    }

    int mg[2] = {0, 0}, eg[2] = {0, 0}, phase = 0;
    int total_pawns = popcount(wp) + popcount(bp);

    for (int c = 0; c < 2; ++c) {
        for (int pt = 0; pt < 6; ++pt) {
            int p = c * 6 + pt;
            U64 b = pos.bb[p];
            int cnt = popcount(b);
            phase += cnt * PHASE_WEIGHT[pt];
            if (pt == KNIGHT && cnt > 0) { int adj = (total_pawns - 10) * 3 * cnt; mg[c] += adj; eg[c] += adj; }
            else if (pt == ROOK && cnt > 0) { int adj = (10 - total_pawns) * 4 * cnt; mg[c] += adj; eg[c] += adj; }
            while (b) { int sq = pop_lsb(b); mg[c] += MG_TABLE[p][sq]; eg[c] += EG_TABLE[p][sq]; }
        }
    }

    U64 all_pawns = wp | bp;
    U64 wp_atk = ((wp & ~FILE_A) << 7) | ((wp & ~FILE_H) << 9);
    U64 bp_atk = ((bp & ~FILE_H) >> 7) | ((bp & ~FILE_A) >> 9);
    U64 pawn_atk[2] = {wp_atk, bp_atk};

    PawnEntry& pe = pawn_tt[pos.pawn_key & PAWN_TT_MASK];
    U64 passed_bb[2];
    if (pe.key == pos.pawn_key) {
        mg[WHITE] += pe.mg; eg[WHITE] += pe.eg;
        passed_bb[WHITE] = pe.passed[WHITE]; passed_bb[BLACK] = pe.passed[BLACK];
    } else {
        int pmg = 0, peg = 0;
        U64 pass[2] = {0, 0};
        for (int c = 0; c < 2; ++c) {
            int sign = (c == WHITE) ? 1 : -1;
            U64 ours = (c == WHITE) ? wp : bp, theirs = (c == WHITE) ? bp : wp;
            U64 tmp = ours;
            while (tmp) {
                int sq = pop_lsb(tmp);
                int f = sq_file(sq);
                int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
                if (ours & FILE_MASKS[f] & tables::FORWARD_RANKS[c][sq_rank(sq)]) { pmg -= sign * 13; peg -= sign * 24; }
                bool iso = (ours & tables::ADJACENT_FILES[f]) == 0;
                if (iso) { pmg -= sign * 15; peg -= sign * 20; }
                bool defended = (pawn_atk[c] & sq_bb(sq)) != 0;
                bool phalanx = (ours & tables::ADJACENT_FILES[f] & RANK_MASKS[sq_rank(sq)]) != 0;
                if (defended || phalanx) { int b = (defended ? 9 : 6) + r * 2; pmg += sign * b; peg += sign * (b + 3); }
                else if (!iso) {
                    int stop = (c == WHITE) ? (sq + 8) : (sq - 8);
                    U64 behind_adj = ours & tables::ADJACENT_FILES[f] & ~tables::FORWARD_RANKS[c][sq_rank(sq)];
                    if (!behind_adj && (pawn_atk[c ^ 1] & sq_bb(stop))) { pmg -= sign * 11; peg -= sign * 13; }
                }
                if ((theirs & tables::PASSED_MASK[c][sq]) == 0 &&
                    (ours & FILE_MASKS[f] & tables::FORWARD_RANKS[c][sq_rank(sq)]) == 0) {
                    pass[c] |= sq_bb(sq);
                    pmg += sign * PASSED_MG[r]; peg += sign * PASSED_EG[r];
                    if (defended) { pmg += sign * (r * 4); peg += sign * (r * 7); }
                }
            }
        }
        pe.key = pos.pawn_key; pe.mg = int16_t(pmg); pe.eg = int16_t(peg);
        pe.passed[WHITE] = pass[WHITE]; pe.passed[BLACK] = pass[BLACK];
        mg[WHITE] += pmg; eg[WHITE] += peg;
        passed_bb[WHITE] = pass[WHITE]; passed_bb[BLACK] = pass[BLACK];
    }

    if ((pos.bb[WK] & (sq_bb(5) | sq_bb(6))) && (pos.bb[WR] & (sq_bb(7) | sq_bb(6) | sq_bb(15)))) mg[WHITE] -= 48;
    if ((pos.bb[WK] & (sq_bb(1) | sq_bb(2))) && (pos.bb[WR] & (sq_bb(0) | sq_bb(1) | sq_bb(8))))  mg[WHITE] -= 48;
    if ((pos.bb[BK] & (sq_bb(61) | sq_bb(62))) && (pos.bb[BR] & (sq_bb(63) | sq_bb(62) | sq_bb(55)))) mg[BLACK] -= 48;
    if ((pos.bb[BK] & (sq_bb(57) | sq_bb(58))) && (pos.bb[BR] & (sq_bb(56) | sq_bb(57) | sq_bb(48)))) mg[BLACK] -= 48;

    U64 atk_by_pt[2][6]{};
    U64 atk_all[2] = {pawn_atk[WHITE], pawn_atk[BLACK]};
    U64 atk_twice[2] = {0, 0};
    atk_by_pt[WHITE][PAWN] = pawn_atk[WHITE]; atk_by_pt[BLACK][PAWN] = pawn_atk[BLACK];
    atk_by_pt[WHITE][KING] = tables::KING_ATK[ksq[WHITE]]; atk_by_pt[BLACK][KING] = tables::KING_ATK[ksq[BLACK]];
    atk_twice[WHITE] = atk_all[WHITE] & atk_by_pt[WHITE][KING]; atk_all[WHITE] |= atk_by_pt[WHITE][KING];
    atk_twice[BLACK] = atk_all[BLACK] & atk_by_pt[BLACK][KING]; atk_all[BLACK] |= atk_by_pt[BLACK][KING];

    U64 king_ring[2];
    for (int c = 0; c < 2; ++c) {
        U64 kr = tables::KING_ATK[ksq[c]] | sq_bb(ksq[c]);
        kr |= (c == WHITE) ? (kr << 8) : (kr >> 8);
        king_ring[c] = kr;
    }

    int k_atk_cnt[2] = {0, 0}, k_atk_wt[2] = {0, 0};
    for (int c = 0; c < 2; ++c) {
        int them = c ^ 1;
        U64 occ_all = pos.occ[BOTH], safe_mob = ~pos.occ[c] & ~pawn_atk[them];
        U64 ours_p = pos.pieces(Color(c), PAWN), theirs_p = pos.pieces(Color(them), PAWN);

        if (popcount(pos.pieces(Color(c), BISHOP)) >= 2) { mg[c] += 36; eg[c] += 58; }

        U64 b = pos.pieces(Color(c), KNIGHT);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::KNIGHT_ATK[sq];
            atk_twice[c] |= atk_all[c] & a; atk_all[c] |= a; atk_by_pt[c][KNIGHT] |= a;
            int mob = popcount(a & safe_mob); mg[c] += (mob - 4) * 5; eg[c] += (mob - 4) * 4;
            if (a & king_ring[them]) { k_atk_cnt[c]++; k_atk_wt[c] += 22 + 8 * popcount(a & king_ring[them]); }
            int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
            if (r >= 3 && r <= 5 && (pawn_atk[c] & sq_bb(sq)) &&
                !(theirs_p & tables::ADJACENT_FILES[sq_file(sq)] & tables::FORWARD_RANKS[c][sq_rank(sq)])) {
                mg[c] += 28; eg[c] += 18;
            }
        }
        b = pos.pieces(Color(c), BISHOP);
        U64 occ_no_q = occ_all ^ pos.pieces(Color(c), QUEEN);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::bishop_attacks(sq, occ_no_q);
            atk_twice[c] |= atk_all[c] & a; atk_all[c] |= a; atk_by_pt[c][BISHOP] |= a;
            int mob = popcount(a & safe_mob); mg[c] += (mob - 6) * 5; eg[c] += (mob - 6) * 5;
            if (a & king_ring[them]) { k_atk_cnt[c]++; k_atk_wt[c] += 20 + 8 * popcount(a & king_ring[them]); }
            U64 sc = (sq_bb(sq) & LIGHT_SQUARES) ? LIGHT_SQUARES : DARK_SQUARES;
            int os = popcount(ours_p & sc); mg[c] -= os * 3; eg[c] -= os * 5;
        }
        b = pos.pieces(Color(c), ROOK);
        U64 occ_no_rq = occ_all ^ pos.pieces(Color(c), ROOK) ^ pos.pieces(Color(c), QUEEN);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::rook_attacks(sq, occ_no_rq);
            atk_twice[c] |= atk_all[c] & a; atk_all[c] |= a; atk_by_pt[c][ROOK] |= a;
            int mob = popcount(a & safe_mob); mg[c] += (mob - 7) * 3; eg[c] += (mob - 7) * 4;
            if (a & king_ring[them]) { k_atk_cnt[c]++; k_atk_wt[c] += 30 + 10 * popcount(a & king_ring[them]); }
            U64 fm = FILE_MASKS[sq_file(sq)];
            if (!(all_pawns & fm)) { mg[c] += 26; eg[c] += 14; }
            else if (!(ours_p & fm)) { mg[c] += 14; eg[c] += 7; }
            int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
            int ekr = (c == WHITE) ? sq_rank(ksq[them]) : (7 - sq_rank(ksq[them]));
            if (r == 6 && (ekr == 7 || (theirs_p & (c == WHITE ? RANK_7 : RANK_2)))) { mg[c] += 24; eg[c] += 36; }
        }
        b = pos.pieces(Color(c), QUEEN);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::queen_attacks(sq, occ_all);
            atk_twice[c] |= atk_all[c] & a; atk_all[c] |= a; atk_by_pt[c][QUEEN] |= a;
            int mob = popcount(a & safe_mob); mg[c] += (mob - 14) * 2; eg[c] += (mob - 14) * 4;
            if (a & king_ring[them]) { k_atk_cnt[c]++; k_atk_wt[c] += 48 + 14 * popcount(a & king_ring[them]); }
        }
    }

    for (int c = 0; c < 2; ++c) {
        int them = c ^ 1;
        U64 pb = passed_bb[c];
        while (pb) {
            int sq = pop_lsb(pb);
            int f = sq_file(sq);
            int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
            int stop = (c == WHITE) ? (sq + 8) : (sq - 8);
            if (r >= 3) {
                int w = (r - 2) * (r - 2);
                eg[c] += manhattan_dist(stop, ksq[them]) * w * 5 - manhattan_dist(stop, ksq[c]) * w * 2;
                U64 ahead = FILE_MASKS[f] & tables::FORWARD_RANKS[c][sq_rank(sq)];
                if (!(pos.occ[BOTH] & sq_bb(stop))) {
                    mg[c] += r * 5; eg[c] += r * 12;
                    if (!(ahead & (pos.occ[them] | atk_all[them]))) eg[c] += r * 14;
                }
                U64 behind = FILE_MASKS[f] & tables::FORWARD_RANKS[them][sq_rank(sq)];
                if (behind & pos.pieces(Color(c), ROOK)) { mg[c] += 10; eg[c] += 26; }
                if (behind & pos.pieces(Color(them), ROOK)) { mg[c] -= 8; eg[c] -= 22; }
                if (!pos.has_non_pawn_material(Color(them))) {
                    int promo_sq = make_sq(f, c == WHITE ? 7 : 0);
                    int steps = 7 - r - (r == 1 ? 1 : 0);
                    int ek_dist = std::max(std::abs(sq_file(ksq[them]) - sq_file(promo_sq)),
                                           std::abs(sq_rank(ksq[them]) - sq_rank(promo_sq)));
                    if (pos.side != Color(c)) ek_dist--;
                    if (steps < ek_dist) eg[c] += 480;
                }
            }
        }
    }

    // Threat Evaluation
    for (int c = 0; c < 2; ++c) {
        int them = c ^ 1;
        U64 em = pos.pieces(Color(them), KNIGHT) | pos.pieces(Color(them), BISHOP);
        U64 er = pos.pieces(Color(them), ROOK), eq = pos.pieces(Color(them), QUEEN);
        U64 enp = pos.occ[them] ^ pos.pieces(Color(them), PAWN) ^ pos.pieces(Color(them), KING);
        mg[c] += popcount(pawn_atk[c] & em) * 45 + popcount(pawn_atk[c] & er) * 68 + popcount(pawn_atk[c] & eq) * 88;
        eg[c] += popcount(pawn_atk[c] & em) * 34 + popcount(pawn_atk[c] & er) * 50 + popcount(pawn_atk[c] & eq) * 66;
        U64 ma = atk_by_pt[c][KNIGHT] | atk_by_pt[c][BISHOP];
        mg[c] += popcount(ma & er) * 40 + popcount(ma & eq) * 60 + popcount(atk_by_pt[c][ROOK] & eq) * 46;
        eg[c] += popcount(ma & er) * 32 + popcount(ma & eq) * 48 + popcount(atk_by_pt[c][ROOK] & eq) * 36;
        int hc = popcount(enp & atk_all[c] & ~atk_all[them]);
        mg[c] += hc * 36; eg[c] += hc * 28;
        U64 empty = ~pos.occ[BOTH], op = pos.pieces(Color(c), PAWN);
        U64 p1 = (c == WHITE) ? ((op << 8) & empty) : ((op >> 8) & empty);
        U64 sp = p1 & ~pawn_atk[them] & (atk_all[c] | ~atk_all[them]);
        U64 pa = (c == WHITE) ? (((sp & ~FILE_A) << 7) | ((sp & ~FILE_H) << 9)) : (((sp & ~FILE_H) >> 7) | ((sp & ~FILE_A) >> 9));
        int pt = popcount(pa & enp);
        mg[c] += pt * 18; eg[c] += pt * 12;
    }

    if (phase >= 12) {
        constexpr U64 CF = FILE_C | FILE_D | FILE_E | FILE_F;
        U64 ws = (CF & (RANK_2 | RANK_3 | RANK_4)) & ~wp & ~bp_atk;
        U64 bs = (CF & (RANK_5 | RANK_6 | RANK_7)) & ~bp & ~wp_atk;
        U64 wb = (wp >> 8) | (wp >> 16) | (wp >> 24), bb_ = (bp << 8) | (bp << 16) | (bp << 24);
        mg[WHITE] += ((popcount(ws) + popcount(ws & wb & ~atk_all[BLACK])) * popcount(pos.occ[WHITE])) / 10;
        mg[BLACK] += ((popcount(bs) + popcount(bs & bb_ & ~atk_all[WHITE])) * popcount(pos.occ[BLACK])) / 10;
    }

    for (int c = 0; c < 2; ++c) {
        int them = c ^ 1;
        int kf = sq_file(ksq[c]), kr = sq_rank(ksq[c]);
        U64 ours_p = pos.pieces(Color(c), PAWN), theirs_p = pos.pieces(Color(them), PAWN);
        if ((c == WHITE && kr <= 1) || (c == BLACK && kr >= 6)) {
            for (int f = std::max(0, kf - 1); f <= std::min(7, kf + 1); ++f) {
                U64 fm = FILE_MASKS[f];
                if (ours_p & fm & (c == WHITE ? RANK_2 : RANK_7)) mg[c] += 18;
                else if (ours_p & fm & (c == WHITE ? RANK_3 : RANK_6)) mg[c] += 9;
                else mg[c] -= 20;
                if (theirs_p & fm & (c == WHITE ? (RANK_3 | RANK_4) : (RANK_6 | RANK_5))) mg[c] -= 11;
            }
        }
        if (k_atk_cnt[c] >= 2 || (k_atk_cnt[c] >= 1 && pos.pieces(Color(c), QUEEN))) {
            int ek = ksq[them];
            U64 weak = atk_all[c] & ~atk_twice[them] & (~atk_all[them] | atk_by_pt[them][KING] | atk_by_pt[them][QUEEN]);
            U64 safe_sq = ~pos.occ[c] & (~atk_all[them] | (weak & atk_twice[c]));
            U64 rchk = tables::rook_attacks(ek, pos.occ[BOTH]), bchk = tables::bishop_attacks(ek, pos.occ[BOTH]);
            int danger = k_atk_wt[c]
                + 34 * popcount(atk_by_pt[c][KNIGHT] & tables::KNIGHT_ATK[ek] & safe_sq)
                + 30 * popcount(atk_by_pt[c][BISHOP] & bchk & safe_sq)
                + 42 * popcount(atk_by_pt[c][ROOK]   & rchk & safe_sq)
                + 52 * popcount(atk_by_pt[c][QUEEN]  & (rchk | bchk) & safe_sq)
                + 16 * popcount(weak & king_ring[them])
                + 3 * popcount((rchk | bchk) & ~pos.occ[them]);
            if (!pos.pieces(Color(c), QUEEN)) danger = (danger * 55) / 100;
            if (danger > 0) { mg[c] += std::min(950, (danger * danger) / 180); eg[c] += danger / 4; }
        }
    }

    int mg_phase = std::min(24, phase), eg_phase = 24 - mg_phase;
    int mg_score = mg[WHITE] - mg[BLACK], eg_score = eg[WHITE] - eg[BLACK];

    if (eg_score != 0 && all_pawns != 0) {
        bool bf = (all_pawns & (FILE_A | FILE_B | FILE_C | FILE_D)) && (all_pawns & (FILE_E | FILE_F | FILE_G | FILE_H));
        int cplx = 8 * popcount(all_pawns) + (bf ? 18 : 0) + (phase == 0 ? 20 : 0) - 32;
        eg_score += (eg_score > 0 ? 1 : -1) * std::max(cplx, -std::abs(eg_score));
    }
    if (mg_phase <= 6) {
        if (eg_score > 250 && !pos.has_non_pawn_material(BLACK) && bp == 0) {
            if (wp == 0 && pos.bb[WR] == 0 && pos.bb[WQ] == 0 && popcount(pos.bb[WB]) == 1 && popcount(pos.bb[WN]) == 1) {
                int cd = (pos.bb[WB] & LIGHT_SQUARES) ? KBNK_LIGHT[ksq[BLACK]] : KBNK_LIGHT[flip_sq(ksq[BLACK])];
                eg_score += (7 - cd) * 55 + (14 - manhattan_dist(wksq, bksq)) * 18;
            } else eg_score += center_dist(bksq) * 30 + (14 - manhattan_dist(wksq, bksq)) * 15;
        } else if (eg_score < -250 && !pos.has_non_pawn_material(WHITE) && wp == 0) {
            if (bp == 0 && pos.bb[BR] == 0 && pos.bb[BQ] == 0 && popcount(pos.bb[BB]) == 1 && popcount(pos.bb[BN]) == 1) {
                int cd = (pos.bb[BB] & LIGHT_SQUARES) ? KBNK_LIGHT[ksq[WHITE]] : KBNK_LIGHT[flip_sq(ksq[WHITE])];
                eg_score -= (7 - cd) * 55 + (14 - manhattan_dist(wksq, bksq)) * 18;
            } else eg_score -= center_dist(wksq) * 30 + (14 - manhattan_dist(wksq, bksq)) * 15;
        }
    }
    if (mg_phase == 2 && popcount(pos.bb[WB]) == 1 && popcount(pos.bb[BB]) == 1) {
        if (((pos.bb[WB] & LIGHT_SQUARES) != 0) != ((pos.bb[BB] & LIGHT_SQUARES) != 0))
            eg_score = (eg_score * 52) / 100;
    }

    int score = (mg_score * mg_phase + eg_score * eg_phase) / 24 + (pos.side == WHITE ? 14 : -14);
    return (pos.side == WHITE) ? score : -score;
}

// ============================================================
// 4-Bucket 64-Byte Cache-Line Lockless TT (with TT-PV bit!)
// ============================================================
enum TTFlag : U8 { TT_NONE = 0, TT_EXACT = 1, TT_LOWER = 2, TT_UPPER = 3 };
struct TTSlot { U64 key_xor; U64 data; };
struct alignas(64) TTBucket { TTSlot slots[4]; };

inline U64 pack_tt(Move m, int score, int depth, U8 flag, U8 gen, bool tt_pv) {
    U64 d = U64(m);
    d |= U64(uint16_t(int16_t(score))) << 16;
    d |= U64(U8(std::clamp(depth + 1, 0, 255))) << 32;
    d |= U64(flag & 3) << 40;
    d |= U64(gen & 63) << 42;
    d |= U64(tt_pv ? 1 : 0) << 48;
    return d;
}

class TranspositionTable {
public:
    std::vector<TTBucket> table;
    U64 mask = 0;
    U8 generation = 0;

    void resize_mb(size_t mb) {
        size_t bytes = mb * 1024ULL * 1024ULL;
        size_t count = 1;
        while (count * 2 * sizeof(TTBucket) <= bytes) count <<= 1;
        table.assign(count, TTBucket{{{0, 0}, {0, 0}, {0, 0}, {0, 0}}});
        mask = count - 1;
    }
    void clear() { std::fill(table.begin(), table.end(), TTBucket{{{0, 0}, {0, 0}, {0, 0}, {0, 0}}}); generation = 0; }
    void next_gen() { generation = U8((generation + 1) & 63); }
    inline void prefetch(U64 key) const { __builtin_prefetch(&table[key & mask]); }

    inline bool probe(U64 key, Move& out_move, int& out_score, int& out_depth, U8& out_flag, bool& out_pv) const {
        const TTBucket& b = table[key & mask];
        for (int s = 0; s < 4; ++s) {
            U64 d = b.slots[s].data;
            U64 k = b.slots[s].key_xor ^ d;
            if (k == key && d != 0) {
                out_move = Move(d & 0xFFFF);
                out_score = int(int16_t((d >> 16) & 0xFFFF));
                out_depth = int((d >> 32) & 0xFF) - 1;
                out_flag = U8((d >> 40) & 3);
                out_pv = ((d >> 48) & 1) != 0;
                return true;
            }
        }
        return false;
    }

    inline void store(U64 key, Move m, int score, int depth, U8 flag, bool tt_pv) {
        TTBucket& b = table[key & mask];
        U64 new_d = pack_tt(m, score, depth, flag, generation, tt_pv);
        int replace_idx = 0, worst_q = 999999;
        for (int s = 0; s < 4; ++s) {
            U64 d = b.slots[s].data;
            U64 k = b.slots[s].key_xor ^ d;
            if (d == 0) { replace_idx = s; break; }
            int dep = int((d >> 32) & 0xFF) - 1;
            U8 gen = U8((d >> 42) & 63);
            if (k == key) {
                if (flag == TT_EXACT || depth >= dep - 2 || gen != generation) {
                    if (m == MOVE_NONE) new_d = pack_tt(Move(d & 0xFFFF), score, depth, flag, generation, tt_pv);
                    b.slots[s].key_xor = key ^ new_d;
                    b.slots[s].data = new_d;
                }
                return;
            }
            int q = dep - (gen != generation ? 64 : 0);
            if (q < worst_q) { worst_q = q; replace_idx = s; }
        }
        b.slots[replace_idx].key_xor = key ^ new_d;
        b.slots[replace_idx].data = new_d;
    }
};

inline int score_to_tt(int sc, int ply) { return sc > MATE_BOUND ? sc + ply : (sc < -MATE_BOUND ? sc - ply : sc); }
inline int score_from_tt(int sc, int ply) { return sc > MATE_BOUND ? sc - ply : (sc < -MATE_BOUND ? sc + ply : sc); }

// ============================================================
// Valkyrie-X v3 Search Worker (4-Ply ContHist + Triple CorrHist + LMR Deeper)
// ============================================================
TranspositionTable TT;
std::atomic<bool> STOP_FLAG{false};
std::atomic<U64> GLOBAL_NODES{0};
std::chrono::steady_clock::time_point DEADLINE;
bool HAS_DEADLINE = false;
std::mutex IO_MUTEX;
std::vector<Move> ROOT_FILTER;

constexpr int CORR_SIZE = 16384;
constexpr int CORR_MASK = CORR_SIZE - 1;

struct ContHistTable {
    int16_t data[12][64][12][64];
    void clear() { std::memset(data, 0, sizeof(data)); }
    void age() {
        int16_t* p = &data[0][0][0][0];
        for (size_t i = 0; i < 12 * 64 * 12 * 64; ++i) p[i] >>= 2;
    }
};

struct Worker {
    int tid = 0;
    Position pos;
    U64 nodes = 0;
    int seldepth = 0;

    Move killers[MAX_PLY][2]{};
    Move countermoves[12][64]{};
    int16_t history[2][64][64]{};
    int16_t cap_hist[12][64][7]{};
    std::unique_ptr<ContHistTable> cont_hist;

    int16_t pawn_corr[2][CORR_SIZE]{};
    int16_t np_corr[2][2][CORR_SIZE]{};

    int static_eval_stack[MAX_PLY]{};
    Move move_stack[MAX_PLY]{};
    Piece piece_stack[MAX_PLY]{};
    Move excluded_stack[MAX_PLY]{};
    nnue::Accumulator acc_stack[MAX_PLY + 2]{};

    Move pv_table[MAX_PLY][MAX_PLY]{};
    int pv_len[MAX_PLY]{};
    std::vector<PawnEntry> pawn_tt;

    Worker(int id) : tid(id), cont_hist(std::make_unique<ContHistTable>()), pawn_tt(PAWN_TT_SIZE) {
        cont_hist->clear();
    }

    void age_heuristics() {
        for (int c = 0; c < 2; ++c)
            for (int f = 0; f < 64; ++f)
                for (int t = 0; t < 64; ++t) history[c][f][t] >>= 2;
        for (int p = 0; p < 12; ++p)
            for (int t = 0; t < 64; ++t)
                for (int c = 0; c < 7; ++c) cap_hist[p][t][c] >>= 2;
        cont_hist->age();
    }

    inline int raw_evaluate(int ply) {
        bool is_kpk = false;
        int hce = evaluate_hce(pos, pawn_tt.data(), is_kpk);
        if (is_kpk || !NET.loaded || NNUE_WEIGHT <= 0) return hce;
        int nn = acc_stack[ply].evaluate(NET, pos.side);
        if (NNUE_WEIGHT >= 100) return nn;
        return (nn * NNUE_WEIGHT + hce * (100 - NNUE_WEIGHT)) / 100;
    }

    inline int correct_eval(int raw_eval) const {
        int pc  = pawn_corr[pos.side][pos.pawn_key & CORR_MASK];
        int npw = np_corr[pos.side][WHITE][pos.nonpawn_key[WHITE] & CORR_MASK];
        int npb = np_corr[pos.side][BLACK][pos.nonpawn_key[BLACK] & CORR_MASK];
        int corr = (pc * 2 + npw + npb) / 512;
        return std::clamp(raw_eval + corr, -MATE_BOUND + 1, MATE_BOUND - 1);
    }

    inline void update_corr_entry(int16_t& e, int scaled, int w) {
        e = int16_t(std::clamp((int(e) * (256 - w) + scaled * w) / 256, -24576, 24576));
    }

    inline void update_corr(int diff, int depth) {
        int w = std::min(16, depth * depth + 2 * depth + 1);
        int sc = std::clamp(diff * 256, -24576, 24576);
        update_corr_entry(pawn_corr[pos.side][pos.pawn_key & CORR_MASK], sc, w);
        update_corr_entry(np_corr[pos.side][WHITE][pos.nonpawn_key[WHITE] & CORR_MASK], sc, w);
        update_corr_entry(np_corr[pos.side][BLACK][pos.nonpawn_key[BLACK] & CORR_MASK], sc, w);
    }

    inline void update_stat(int16_t& e, int bonus) {
        int cl = std::clamp(bonus, -16384, 16384);
        e = int16_t(std::clamp(int(e) + cl - (int(e) * std::abs(cl)) / 16384, -16384, 16384));
    }

    // 1-ply + 2-ply + 4-ply Continuation History!
    inline int get_quiet_history(Color side, Piece pc, Move m, int ply) const {
        int to = move_to(m);
        int h = history[side][move_from(m)][to];
        if (ply >= 1 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE)
            h += cont_hist->data[piece_stack[ply - 1]][move_to(move_stack[ply - 1])][pc][to];
        if (ply >= 2 && move_stack[ply - 2] != MOVE_NONE && piece_stack[ply - 2] != NO_PIECE)
            h += cont_hist->data[piece_stack[ply - 2]][move_to(move_stack[ply - 2])][pc][to];
        if (ply >= 4 && move_stack[ply - 4] != MOVE_NONE && piece_stack[ply - 4] != NO_PIECE)
            h += cont_hist->data[piece_stack[ply - 4]][move_to(move_stack[ply - 4])][pc][to] / 2;
        return h;
    }

    inline void update_quiet_history(Color side, Piece pc, Move m, int ply, int bonus) {
        int to = move_to(m);
        update_stat(history[side][move_from(m)][to], bonus);
        if (ply >= 1 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 1]][move_to(move_stack[ply - 1])][pc][to], bonus);
        if (ply >= 2 && move_stack[ply - 2] != MOVE_NONE && piece_stack[ply - 2] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 2]][move_to(move_stack[ply - 2])][pc][to], bonus);
        if (ply >= 4 && move_stack[ply - 4] != MOVE_NONE && piece_stack[ply - 4] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 4]][move_to(move_stack[ply - 4])][pc][to], bonus / 2);
    }

    inline bool check_time() {
        if ((nodes & 2047) == 0) {
            if (HAS_DEADLINE && std::chrono::steady_clock::now() >= DEADLINE) {
                STOP_FLAG.store(true, std::memory_order_relaxed);
                return true;
            }
        }
        return STOP_FLAG.load(std::memory_order_relaxed);
    }

    static constexpr int MVV_VAL[7] = {100, 325, 340, 510, 975, 20000, 0};

    void score_moves(const MoveList& ml, int* scores, Move tt_move, int ply) const {
        Move cm = MOVE_NONE;
        if (ply > 0 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE)
            cm = countermoves[piece_stack[ply - 1]][move_to(move_stack[ply - 1])];
        for (int i = 0; i < ml.count; ++i) {
            Move m = ml.moves[i];
            if (m == tt_move) scores[i] = 10000000;
            else if (move_is_tactical(m)) {
                Piece moved = pos.board[move_from(m)];
                PieceType cap_pt = (move_flag(m) == MF_EP) ? PAWN
                                 : (pos.board[move_to(m)] != NO_PIECE ? piece_type(pos.board[move_to(m)]) : NO_PT);
                int victim = (cap_pt != NO_PT) ? MVV_VAL[cap_pt] : 0;
                int pb = move_is_promo(m) ? MVV_VAL[move_promo_pt(m)] : 0;
                int mvv = victim * 16 - MVV_VAL[piece_type(moved)] + pb * 16 + cap_hist[moved][move_to(m)][cap_pt] / 4;
                scores[i] = (pos.see(m) >= 0) ? (2000000 + mvv) : (-1000000 + mvv);
            } else if (m == killers[ply][0]) scores[i] = 1000000;
            else if (m == killers[ply][1]) scores[i] = 900000;
            else if (m == cm) scores[i] = 800000;
            else scores[i] = get_quiet_history(pos.side, pos.board[move_from(m)], m, ply);
        }
    }

    inline Move pick_next(MoveList& ml, int* scores, int idx) {
        int best = idx;
        for (int j = idx + 1; j < ml.count; ++j) if (scores[j] > scores[best]) best = j;
        if (best != idx) { std::swap(ml.moves[idx], ml.moves[best]); std::swap(scores[idx], scores[best]); }
        return ml.moves[idx];
    }

    int qsearch(int alpha, int beta, int ply) {
        nodes++;
        if (ply > seldepth) seldepth = ply;
        if (check_time()) return 0;
        if (pos.is_draw(ply)) return 0;
        if (ply >= MAX_PLY - 1) return correct_eval(raw_evaluate(ply));

        int orig_alpha = alpha;
        bool is_pv = (beta - alpha > 1);

        Move tt_move = MOVE_NONE;
        int tt_score = 0, tt_depth = 0;
        U8 tt_flag = TT_NONE;
        bool tt_pv = is_pv;
        if (TT.probe(pos.key, tt_move, tt_score, tt_depth, tt_flag, tt_pv)) {
            tt_score = score_from_tt(tt_score, ply);
            if (!is_pv) {
                if (tt_flag == TT_EXACT) return tt_score;
                if (tt_flag == TT_LOWER && tt_score >= beta) return tt_score;
                if (tt_flag == TT_UPPER && tt_score <= alpha) return tt_score;
            }
        }

        bool in_chk = pos.in_check();
        int best_score = -INF;
        if (!in_chk) {
            int sp = correct_eval(raw_evaluate(ply));
            if (sp >= beta) return sp;
            if (sp > alpha) alpha = sp;
            best_score = sp;
        }

        MoveList ml;
        pos.generate_moves(ml, !in_chk);
        int scores[256];
        for (int i = 0; i < ml.count; ++i) {
            Move m = ml.moves[i];
            if (m == tt_move) scores[i] = 1000000;
            else if (move_is_tactical(m)) {
                Piece moved = pos.board[move_from(m)];
                PieceType cap_pt = (move_flag(m) == MF_EP) ? PAWN
                                 : (pos.board[move_to(m)] != NO_PIECE ? piece_type(pos.board[move_to(m)]) : NO_PT);
                int v = (cap_pt != NO_PT) ? MVV_VAL[cap_pt] : 0;
                int pb = move_is_promo(m) ? MVV_VAL[move_promo_pt(m)] : 0;
                scores[i] = 100000 + v * 16 - MVV_VAL[piece_type(moved)] + pb * 16 + cap_hist[moved][move_to(m)][cap_pt] / 8;
            } else scores[i] = get_quiet_history(pos.side, pos.board[move_from(m)], m, ply);
        }

        int legal = 0;
        Move best_move = MOVE_NONE;
        UndoState u;
        for (int i = 0; i < ml.count; ++i) {
            Move m = pick_next(ml, scores, i);
            if (!in_chk) {
                if (!move_is_promo(m)) {
                    int gain = (move_flag(m) == MF_EP) ? 100
                             : (pos.board[move_to(m)] != NO_PIECE ? MVV_VAL[piece_type(pos.board[move_to(m)])] : 0);
                    if (best_score + gain + 190 < alpha) continue;
                }
                if (pos.see(m) < 0) continue;
            }
            Piece moved = pos.board[move_from(m)], cap = pos.board[move_to(m)];
            Color us = pos.side;
            if (!pos.make_move(m, u)) continue;
            TT.prefetch(pos.key);
            if (NET.loaded && NNUE_WEIGHT > 0) acc_stack[ply + 1].apply_move(acc_stack[ply], NET, us, m, moved, cap);
            legal++;
            int sc = -qsearch(-beta, -alpha, ply + 1);
            pos.unmake_legal_move(m, u);
            if (STOP_FLAG.load(std::memory_order_relaxed)) return 0;

            if (sc > best_score) {
                best_score = sc;
                best_move = m;
                if (sc > alpha) {
                    alpha = sc;
                    if (alpha >= beta) break;
                }
            }
        }
        if (in_chk && legal == 0) return -MATE_SCORE + ply;
        U8 flag = (best_score >= beta) ? TT_LOWER : (best_score > orig_alpha ? TT_EXACT : TT_UPPER);
        TT.store(pos.key, best_move, score_to_tt(best_score, ply), 0, flag, is_pv || tt_pv);
        return best_score;
    }

    int negamax(int alpha, int beta, int depth, int ply, bool allow_null) {
        pv_len[ply] = 0;
        if (ply > seldepth) seldepth = ply;
        if (check_time()) return 0;

        bool is_root = (ply == 0);
        bool is_pv = (beta - alpha > 1);
        Move excluded = excluded_stack[ply];

        if (!is_root) {
            if (pos.is_draw(ply)) return 0;
            if (ply >= MAX_PLY - 1) return correct_eval(raw_evaluate(ply));
            alpha = std::max(alpha, -MATE_SCORE + ply);
            beta = std::min(beta, MATE_SCORE - ply - 1);
            if (alpha >= beta) return alpha;
        }

        bool in_chk = pos.in_check();
        if (in_chk && depth < 1) depth = 1;
        if (depth <= 0) return qsearch(alpha, beta, ply);

        nodes++;

        Move tt_move = MOVE_NONE;
        int tt_score = 0, tt_depth = 0;
        U8 tt_flag = TT_NONE;
        bool tt_pv = is_pv;
        bool tt_hit = false;
        if (excluded == MOVE_NONE) {
            bool probed_pv = false;
            tt_hit = TT.probe(pos.key, tt_move, tt_score, tt_depth, tt_flag, probed_pv);
            if (tt_hit) {
                tt_pv = is_pv || probed_pv;
                tt_score = score_from_tt(tt_score, ply);
                if (!is_pv && !is_root && tt_depth >= depth) {
                    if (tt_flag == TT_EXACT) return tt_score;
                    if (tt_flag == TT_LOWER && tt_score >= beta) return tt_score;
                    if (tt_flag == TT_UPPER && tt_score <= alpha) return tt_score;
                }
            }
        }

        int raw_eval = in_chk ? (-INF) : correct_eval(raw_evaluate(ply));
        static_eval_stack[ply] = raw_eval;
        int eval = raw_eval;
        if (!in_chk && tt_hit) {
            if (tt_flag == TT_EXACT || (tt_flag == TT_LOWER && tt_score > eval) || (tt_flag == TT_UPPER && tt_score < eval))
                eval = tt_score;
        }
        bool improving = !in_chk && ply >= 2 && static_eval_stack[ply - 2] != -INF && raw_eval > static_eval_stack[ply - 2];

        if (!is_pv && !in_chk && excluded == MOVE_NONE) {
            if (depth <= 7 && std::abs(beta) < MATE_BOUND) {
                int margin = (improving ? 60 : 75) * depth;
                if (eval - margin >= beta) return eval;
            }
            if (depth <= 3 && eval + 235 * depth < alpha) {
                int q = qsearch(alpha, beta, ply);
                if (q < alpha) return q;
            }
            if (allow_null && depth >= 3 && eval >= beta && pos.has_non_pawn_material(pos.side)) {
                int R = 3 + depth / 5 + std::min((eval - beta) / 180, 3);
                UndoState u;
                pos.make_null_move(u);
                if (NET.loaded && NNUE_WEIGHT > 0) acc_stack[ply + 1] = acc_stack[ply];
                move_stack[ply] = MOVE_NONE; piece_stack[ply] = NO_PIECE; excluded_stack[ply + 1] = MOVE_NONE;
                int sc = -negamax(-beta, -beta + 1, depth - 1 - R, ply + 1, false);
                pos.unmake_null_move(u);
                if (STOP_FLAG.load(std::memory_order_relaxed)) return 0;
                if (sc >= beta) {
                    if (sc >= MATE_BOUND) sc = beta;
                    if (depth < 12) return sc;
                    int vsc = negamax(beta - 1, beta, depth - 1 - R, ply, false);
                    if (vsc >= beta) return sc;
                }
            }
            // ProbCut
            if (depth >= 5 && std::abs(beta) < MATE_BOUND &&
                (!tt_hit || tt_depth < depth - 3 || tt_score >= beta + 170)) {
                int pc_beta = beta + 170;
                int pc_depth = depth - 4;
                MoveList cml;
                pos.generate_moves(cml, true);
                int cscores[256];
                for (int i = 0; i < cml.count; ++i) {
                    Move cm = cml.moves[i];
                    int v = (move_flag(cm) == MF_EP) ? 100
                          : (pos.board[move_to(cm)] != NO_PIECE ? MVV_VAL[piece_type(pos.board[move_to(cm)])] : 0);
                    cscores[i] = v * 16 - MVV_VAL[piece_type(pos.board[move_from(cm)])];
                }
                UndoState pu;
                for (int i = 0; i < cml.count; ++i) {
                    Move cm = pick_next(cml, cscores, i);
                    if (pos.see(cm) < pc_beta - raw_eval) continue;
                    Piece mpc = pos.board[move_from(cm)], cpc = pos.board[move_to(cm)];
                    Color us = pos.side;
                    if (!pos.make_move(cm, pu)) continue;
                    TT.prefetch(pos.key);
                    if (NET.loaded && NNUE_WEIGHT > 0) acc_stack[ply + 1].apply_move(acc_stack[ply], NET, us, cm, mpc, cpc);
                    move_stack[ply] = cm; piece_stack[ply] = mpc; excluded_stack[ply + 1] = MOVE_NONE;
                    int psc = -qsearch(-pc_beta, -pc_beta + 1, ply + 1);
                    if (psc >= pc_beta) psc = -negamax(-pc_beta, -pc_beta + 1, pc_depth, ply + 1, true);
                    pos.unmake_legal_move(cm, pu);
                    if (STOP_FLAG.load(std::memory_order_relaxed)) return 0;
                    if (psc >= pc_beta) {
                        TT.store(pos.key, cm, score_to_tt(psc, ply), pc_depth + 1, TT_LOWER, tt_pv);
                        return psc;
                    }
                }
            }
        }

        if (depth >= 4 && tt_move == MOVE_NONE && excluded == MOVE_NONE) depth--;

        MoveList ml;
        pos.generate_moves(ml, false);
        int scores[256];
        score_moves(ml, scores, tt_move, ply);

        int orig_alpha = alpha;
        Move best_move = MOVE_NONE;
        int best_score = -INF;
        int legal_moves = 0;

        Move quiet_tried[256]; Piece quiet_pieces[256]; int quiet_count = 0;
        Move cap_tried[256]; Piece cap_pieces[256]; PieceType cap_victims[256]; int cap_count = 0;

        UndoState u;
        for (int i = 0; i < ml.count; ++i) {
            Move m = pick_next(ml, scores, i);
            if (m == excluded) continue;
            if (is_root && !ROOT_FILTER.empty()) {
                if (std::find(ROOT_FILTER.begin(), ROOT_FILTER.end(), m) == ROOT_FILTER.end()) continue;
            }

            bool is_tact = move_is_tactical(m);
            bool is_killer = (m == killers[ply][0] || m == killers[ply][1]);
            Piece moved_piece = pos.board[move_from(m)];
            Piece cap_piece = pos.board[move_to(m)];
            PieceType cap_pt = (move_flag(m) == MF_EP) ? PAWN : (cap_piece != NO_PIECE ? piece_type(cap_piece) : NO_PT);
            bool is_bad_tact = is_tact && scores[i] < 0;
            int qhist = is_tact ? 0 : get_quiet_history(pos.side, moved_piece, m, ply);

            if (!is_root && !is_pv && !in_chk && best_score > -MATE_BOUND && legal_moves > 0) {
                if (!is_tact && !is_killer) {
                    if (depth <= 5 && legal_moves >= (improving ? (5 + depth * depth) : (3 + depth * depth / 2))) continue;
                    if (depth <= 4 && raw_eval + 100 * depth + 65 <= alpha) continue;
                    if (depth <= 3 && qhist < -3200 * depth) continue;
                    if (depth <= 6 && pos.see(m) < -24 * depth * depth) continue;
                }
                if (is_bad_tact && depth <= 5 && pos.see(m) < -65 * depth) continue;
            }

            int ext = 0;
            if (!is_root && depth >= 8 && m == tt_move && excluded == MOVE_NONE &&
                tt_hit && tt_depth >= depth - 3 && (tt_flag == TT_LOWER || tt_flag == TT_EXACT) &&
                std::abs(tt_score) < MATE_BOUND) {
                int s_beta = std::max(-MATE_BOUND + 1, tt_score - 2 * depth);
                int s_depth = (depth - 1) / 2;
                excluded_stack[ply] = m;
                int s_score = negamax(s_beta - 1, s_beta, s_depth, ply, false);
                excluded_stack[ply] = MOVE_NONE;
                if (STOP_FLAG.load(std::memory_order_relaxed)) return 0;
                if (s_score < s_beta) {
                    ext = 1;
                    if (!is_pv && s_score < s_beta - 50 && ply < MAX_PLY / 2) ext = 2;
                } else if (s_beta >= beta) return s_beta;
                else if (tt_score >= beta) ext = -1;
            }

            if (ext == 0 && piece_type(moved_piece) == PAWN) {
                int tr = (pos.side == WHITE) ? sq_rank(move_to(m)) : (7 - sq_rank(move_to(m)));
                if (tr == 6) ext = 1;
            }

            Color us = pos.side;
            if (!pos.make_move(m, u)) continue;
            TT.prefetch(pos.key);
            if (NET.loaded && NNUE_WEIGHT > 0) acc_stack[ply + 1].apply_move(acc_stack[ply], NET, us, m, moved_piece, cap_piece);
            legal_moves++;
            move_stack[ply] = m; piece_stack[ply] = moved_piece; excluded_stack[ply + 1] = MOVE_NONE;

            bool gives_check = pos.in_check();
            if (ext == 0 && gives_check && !is_bad_tact) ext = 1;

            int new_depth = depth - 1 + ext;
            int sc = 0;
            if (legal_moves == 1) {
                sc = -negamax(-beta, -alpha, new_depth, ply + 1, true);
            } else {
                int R = 0;
                if (depth >= 3 && legal_moves >= 3 && !is_tact && !in_chk && !gives_check) {
                    R = LMR_TABLE[std::min(63, depth)][std::min(63, legal_moves)];
                    if (tt_pv) R--;
                    if (improving) R--;
                    if (is_killer) R--;
                    R -= qhist / 5000;
                    R = std::clamp(R, 0, new_depth - 1);
                }
                sc = -negamax(-alpha - 1, -alpha, new_depth - R, ply + 1, true);
                if (sc > alpha && R > 0) {
                    // Stockfish-style deeper / shallower LMR re-search adjustment!
                    int re_depth = new_depth;
                    if (sc > best_score + 60 + 2 * new_depth) re_depth++;
                    else if (sc < best_score + new_depth) re_depth = std::max(1, re_depth - 1);
                    sc = -negamax(-alpha - 1, -alpha, re_depth, ply + 1, true);
                }
                if (sc > alpha && sc < beta) {
                    sc = -negamax(-beta, -alpha, new_depth, ply + 1, true);
                }
            }

            pos.unmake_legal_move(m, u);
            if (STOP_FLAG.load(std::memory_order_relaxed)) return 0;

            if (sc > best_score) {
                best_score = sc;
                best_move = m;
                if (sc > alpha) {
                    alpha = sc;
                    pv_table[ply][0] = m;
                    int cl = pv_len[ply + 1];
                    if (cl > 0) std::memcpy(&pv_table[ply][1], &pv_table[ply + 1][0], cl * sizeof(Move));
                    pv_len[ply] = cl + 1;
                    if (alpha >= beta) {
                        int bonus = std::min(2000, depth * depth * 18);
                        if (!is_tact) {
                            if (m != killers[ply][0]) { killers[ply][1] = killers[ply][0]; killers[ply][0] = m; }
                            if (ply > 0 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE)
                                countermoves[piece_stack[ply - 1]][move_to(move_stack[ply - 1])] = m;
                            update_quiet_history(pos.side, moved_piece, m, ply, bonus);
                            for (int q = 0; q < quiet_count; ++q)
                                update_quiet_history(pos.side, quiet_pieces[q], quiet_tried[q], ply, -bonus);
                        } else {
                            update_stat(cap_hist[moved_piece][move_to(m)][cap_pt], bonus);
                        }
                        for (int c = 0; c < cap_count; ++c)
                            update_stat(cap_hist[cap_pieces[c]][move_to(cap_tried[c])][cap_victims[c]], -bonus);
                        break;
                    }
                }
            }
            if (!is_tact) { if (quiet_count < 256) { quiet_tried[quiet_count] = m; quiet_pieces[quiet_count++] = moved_piece; } }
            else { if (cap_count < 256) { cap_tried[cap_count] = m; cap_pieces[cap_count] = moved_piece; cap_victims[cap_count++] = cap_pt; } }
        }

        if (legal_moves == 0) return (excluded != MOVE_NONE) ? alpha : (in_chk ? (-MATE_SCORE + ply) : 0);

        if (excluded == MOVE_NONE) {
            U8 flag = (best_score <= orig_alpha) ? TT_UPPER : (best_score >= beta ? TT_LOWER : TT_EXACT);
            TT.store(pos.key, best_move, score_to_tt(best_score, ply), depth, flag, tt_pv);
            if (!in_chk && (best_move == MOVE_NONE || !move_is_tactical(best_move)) &&
                std::abs(best_score) < MATE_BOUND &&
                ((flag == TT_EXACT) || (flag == TT_LOWER && best_score > raw_eval) || (flag == TT_UPPER && best_score < raw_eval))) {
                update_corr(best_score - raw_eval, depth);
            }
        }
        return best_score;
    }

    void search_root(int max_depth, Move& out_best, int& out_score, int& out_depth, std::vector<Move>& out_pv) {
        age_heuristics();
        nodes = 0;
        seldepth = 0;
        std::memset(excluded_stack, 0, sizeof(excluded_stack));
        if (NET.loaded && NNUE_WEIGHT > 0) acc_stack[0].refresh(NET, pos);

        Move best_move = MOVE_NONE;
        int best_score = 0, completed_depth = 0;
        std::vector<Move> best_pv;

        MoveList ml;
        pos.generate_moves(ml, false);
        UndoState u;
        for (int i = 0; i < ml.count; ++i) {
            if (!ROOT_FILTER.empty() && std::find(ROOT_FILTER.begin(), ROOT_FILTER.end(), ml.moves[i]) == ROOT_FILTER.end())
                continue;
            if (pos.make_move(ml.moves[i], u)) {
                best_move = ml.moves[i];
                pos.unmake_legal_move(ml.moves[i], u);
                break;
            }
        }
        if (best_move == MOVE_NONE) { out_best = MOVE_NONE; return; }

        int prev_score = 0;
        for (int d = 1; d <= max_depth; ++d) {
            if (tid > 0 && d > 1 && ((d + tid) % 3 == 0)) continue;
            int alpha = -INF, beta = INF;
            int delta = 15 + (tid % 4) * 5;
            if (d >= 5) { alpha = std::max(-INF, prev_score - delta); beta = std::min(INF, prev_score + delta); }

            int sc = 0;
            while (true) {
                sc = negamax(alpha, beta, d, 0, true);
                if (STOP_FLAG.load(std::memory_order_relaxed)) break;
                if (sc <= alpha) { beta = (alpha + beta) / 2; alpha = std::max(-INF, alpha - delta); delta = (delta * 3) / 2 + 10; }
                else if (sc >= beta) { beta = std::min(INF, beta + delta); delta = (delta * 3) / 2 + 10; }
                else break;
            }
            if (STOP_FLAG.load(std::memory_order_relaxed)) {
                if (d == 1 && pv_len[0] > 0) { best_move = pv_table[0][0]; best_score = sc; completed_depth = 1; }
                break;
            }

            prev_score = sc;
            if (pv_len[0] > 0) {
                best_move = pv_table[0][0];
                best_score = sc;
                completed_depth = d;
                best_pv.assign(pv_table[0], pv_table[0] + pv_len[0]);
            }
            if (tid == 0) {
                GLOBAL_NODES.fetch_add(nodes, std::memory_order_relaxed);
                nodes = 0;
                std::lock_guard<std::mutex> lk(IO_MUTEX);
                std::cout << "info depth " << d << " seldepth " << seldepth << " score ";
                if (std::abs(best_score) > MATE_BOUND) {
                    int mm = (MATE_SCORE - std::abs(best_score) + 1) / 2;
                    std::cout << "mate " << (best_score > 0 ? mm : -mm);
                } else std::cout << "cp " << best_score;
                std::cout << " nodes " << GLOBAL_NODES.load(std::memory_order_relaxed) << " pv";
                for (Move pm : best_pv) std::cout << " " << move_to_uci(pm);
                std::cout << std::endl;
            }
            if (tid == 0 && std::abs(best_score) > MATE_BOUND && d >= 6) {
                STOP_FLAG.store(true, std::memory_order_relaxed);
                break;
            }
        }
        GLOBAL_NODES.fetch_add(nodes, std::memory_order_relaxed);
        out_best = best_move; out_score = best_score; out_depth = completed_depth; out_pv = best_pv;
    }
};

int select_best_thread(const std::vector<Move>& moves, const std::vector<int>& scores, const std::vector<int>& depths) {
    int n = int(moves.size());
    if (n <= 1) return 0;
    int min_sc = scores[0];
    for (int t = 1; t < n; ++t) if (moves[t] != MOVE_NONE && depths[t] > 0) min_sc = std::min(min_sc, scores[t]);
    std::unordered_map<Move, int64_t> votes;
    for (int t = 0; t < n; ++t) {
        if (moves[t] == MOVE_NONE || depths[t] <= 0) continue;
        if (scores[t] > MATE_BOUND) {
            int bm = t;
            for (int k = 0; k < n; ++k) if (moves[k] != MOVE_NONE && scores[k] > scores[bm]) bm = k;
            return bm;
        }
        votes[moves[t]] += int64_t(scores[t] - min_sc + 14) * int64_t(depths[t]);
    }
    int best_t = 0;
    for (int t = 1; t < n; ++t) {
        if (moves[t] == MOVE_NONE || depths[t] <= 0) continue;
        if (votes[moves[t]] > votes[moves[best_t]] || (votes[moves[t]] == votes[moves[best_t]] && depths[t] > depths[best_t]))
            best_t = t;
    }
    return best_t;
}

std::string find_default_nnue(const char* argv0, const std::string& filename) {
    namespace fs = std::filesystem;
    std::vector<fs::path> cands = {
        fs::path("data") / filename,
        fs::path(argv0).parent_path().parent_path().parent_path() / "data" / filename,
    };
    for (const auto& p : cands) {
        if (fs::exists(p)) return p.string();
    }
    return "";
}

void run_uci(int default_threads, const std::string& nnue_path) {
    tables::init();
    kpk::init();
    init_tables();
    BOOK.init_tactical();
    TT.resize_mb(256);

    if (!nnue_path.empty()) NET.load(nnue_path);

    int num_threads = default_threads;
    Position root_pos;
    bool from_startpos = true;
    uint64_t book_seed = uint64_t(std::chrono::high_resolution_clock::now().time_since_epoch().count());

    std::vector<std::unique_ptr<Worker>> workers;
    auto ensure_workers = [&](int n) {
        if (int(workers.size()) != n) {
            workers.clear();
            for (int t = 0; t < n; ++t) workers.push_back(std::make_unique<Worker>(t));
        }
    };
    ensure_workers(num_threads);

    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) continue;

        if (cmd == "uci") {
            std::cout << "id name Valkyrie-X 3.0 (Hand-Crafted C++ AVX2 SCReLU-NNUE + 4-Ply ContHist + Singular/ProbCut)\n"
                      << "id author Antigravity\n"
                      << "option name Threads type spin default " << num_threads << " min 1 max 32\n"
                      << "option name Hash type spin default 256 min 4 max 1024\n"
                      << "option name NNUEWeight type spin default " << NNUE_WEIGHT << " min 0 max 100\n"
                      << "option name OwnBook type check default true\n"
                      << "info string NNUE " << (NET.loaded ? "LOADED" : "OFF (HCE)") << "\n"
                      << "uciok" << std::endl;
        } else if (cmd == "isready") {
            std::cout << "readyok" << std::endl;
        } else if (cmd == "ucinewgame") {
            TT.clear();
            workers.clear();
            ensure_workers(num_threads);
            book_seed ^= 0xbf58476d1ce4e5b9ULL;
        } else if (cmd == "setoption") {
            std::string tok, name, val;
            iss >> tok >> name >> tok >> val;
            if (name == "Threads") { num_threads = std::clamp(std::stoi(val), 1, 32); ensure_workers(num_threads); }
            else if (name == "Hash") TT.resize_mb(std::clamp(std::stoi(val), 4, 1024));
            else if (name == "NNUEWeight") NNUE_WEIGHT = std::clamp(std::stoi(val), 0, 100);
            else if (name == "OwnBook") USE_BOOK = (val == "true" || val == "1");
        } else if (cmd == "position") {
            std::string sub;
            iss >> sub;
            if (sub == "startpos") {
                from_startpos = true;
                root_pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
                iss >> sub;
            } else if (sub == "fen") {
                from_startpos = false;
                std::string fen, part;
                for (int k = 0; k < 6 && (iss >> part); ++k) {
                    if (part == "moves") { sub = "moves"; break; }
                    if (!fen.empty()) fen += " ";
                    fen += part;
                }
                root_pos.set_fen(fen);
                if (sub != "moves") iss >> sub;
            }
            if (sub == "moves") {
                std::string mstr;
                while (iss >> mstr) root_pos.push_uci(mstr);
            }
        } else if (cmd == "perft") {
            int d = 4; iss >> d;
            auto t0 = std::chrono::steady_clock::now();
            U64 n = root_pos.perft(d);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::cout << "perft " << d << " nodes " << n << " time_ms " << std::fixed << std::setprecision(2) << ms << std::endl;
        } else if (cmd == "go") {
            int movetime_ms = 1000, max_depth = 64;
            HAS_DEADLINE = false;
            ROOT_FILTER.clear();
            std::string tok;
            while (iss >> tok) {
                if (tok == "movetime") { iss >> movetime_ms; HAS_DEADLINE = true; }
                else if (tok == "depth") { iss >> max_depth; }
                else if (tok == "infinite") { HAS_DEADLINE = false; }
                else if (tok == "searchmoves") {
                    MoveList ml; root_pos.generate_moves(ml, false);
                    std::string ms;
                    while (iss >> ms) {
                        for (int i = 0; i < ml.count; ++i)
                            if (move_to_uci(ml.moves[i]) == ms) ROOT_FILTER.push_back(ml.moves[i]);
                    }
                }
            }
            if (!HAS_DEADLINE && max_depth == 64) { HAS_DEADLINE = true; movetime_ms = 1000; }

            if (USE_BOOK && from_startpos && ROOT_FILTER.empty() && root_pos.fullmove <= 12) {
                Move bm = BOOK.probe(root_pos, book_seed ^ root_pos.key);
                if (bm != MOVE_NONE) {
                    std::cout << "info depth 1 seldepth 1 score cp 15 nodes 1 nps 1000 time 1 pv "
                              << move_to_uci(bm) << "\nbestmove " << move_to_uci(bm) << std::endl;
                    continue;
                }
            }

            auto t_start = std::chrono::steady_clock::now();
            if (HAS_DEADLINE) DEADLINE = t_start + std::chrono::milliseconds(std::max(10, movetime_ms - 15));
            STOP_FLAG.store(false, std::memory_order_relaxed);
            GLOBAL_NODES.store(0, std::memory_order_relaxed);
            TT.next_gen();

            ensure_workers(num_threads);
            std::vector<std::thread> threads;
            std::vector<Move> best_moves(num_threads, MOVE_NONE);
            std::vector<int> best_scores(num_threads, 0);
            std::vector<int> best_depths(num_threads, 0);
            std::vector<std::vector<Move>> best_pvs(num_threads);

            for (int t = 0; t < num_threads; ++t) workers[t]->pos = root_pos;
            for (int t = 1; t < num_threads; ++t) {
                threads.emplace_back([&, t]() {
                    workers[t]->search_root(max_depth, best_moves[t], best_scores[t], best_depths[t], best_pvs[t]);
                });
            }
            workers[0]->search_root(max_depth, best_moves[0], best_scores[0], best_depths[0], best_pvs[0]);
            STOP_FLAG.store(true, std::memory_order_relaxed);
            for (auto& th : threads) th.join();

            int wt = select_best_thread(best_moves, best_scores, best_depths);
            int max_sel = 0;
            for (int t = 0; t < num_threads; ++t) max_sel = std::max(max_sel, workers[t]->seldepth);

            double elapsed_s = std::max(0.001, std::chrono::duration<double>(std::chrono::steady_clock::now() - t_start).count());
            U64 total_nodes = GLOBAL_NODES.load(std::memory_order_relaxed);
            U64 nps = U64(double(total_nodes) / elapsed_s);

            std::cout << "info depth " << best_depths[wt] << " seldepth " << max_sel << " score ";
            if (std::abs(best_scores[wt]) > MATE_BOUND) {
                int mm = (MATE_SCORE - std::abs(best_scores[wt]) + 1) / 2;
                std::cout << "mate " << (best_scores[wt] > 0 ? mm : -mm);
            } else std::cout << "cp " << best_scores[wt];
            std::cout << " nodes " << total_nodes << " nps " << nps << " time " << int(elapsed_s * 1000.0) << " pv";
            for (Move pm : best_pvs[wt]) std::cout << " " << move_to_uci(pm);
            std::cout << "\nbestmove " << move_to_uci(best_moves[wt]) << std::endl;
        } else if (cmd == "quit") break;
    }
}

} // namespace valkyrie

int main(int argc, char** argv) {
    int hw = std::max(1, int(std::thread::hardware_concurrency()));
    int threads = std::clamp(hw > 4 ? hw - 2 : hw, 1, 16);
    std::string nnue_path = valkyrie::find_default_nnue(argv[0], "valkyrie.nnue");

    for (int i = 1; i + 1 < argc; ++i) {
        std::string a = argv[i];
        if (a == "--threads") threads = std::clamp(std::stoi(argv[++i]), 1, 32);
        else if (a == "--nnue") nnue_path = argv[++i];
        else if (a == "--nnue-weight") valkyrie::NNUE_WEIGHT = std::clamp(std::stoi(argv[++i]), 0, 100);
        else if (a == "--nobook") { valkyrie::USE_BOOK = false; --i; }
    }
    valkyrie::run_uci(threads, nnue_path);
    return 0;
}
