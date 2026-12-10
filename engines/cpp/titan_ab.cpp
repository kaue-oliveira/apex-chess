/*
 * Titan-AB v3 — Frontier Hand-Crafted NNUE + Positional C++ Chess Engine
 *
 * 100% written from scratch in C++ with zero external chess libraries or weights.
 * Architecture:
 *  - AVX2 Incremental Perspective SCReLU NNUE (768->256)x2->1 trained by our own pipeline
 *  - Adaptive NNUE + PeSTO Positional HCE Hybrid + Exact Retrograde KPK Bitbase
 *  - 4-Bucket 64-Byte Cache-Line-Aligned Lockless TT (256 MB) + Prefetch + TT-PV tracking
 *  - Portable Auto-Detected Multi-Threaded Lazy SMP + Best-Thread Consensus Voting
 *  - Continuation History (1-ply + 2-ply) + Capture History + Dual Correction History
 *  - ProbCut, Singular + Multi-Cut + Negative Extensions, QSearch TT, Null Move Verification,
 *    RFP, Razoring, IIR, LMP, Quiet SEE Pruning, History-Adjusted LMR, Check Extensions
 *  - Built-in Positional GM Opening Book + UCI `searchmoves` support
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

namespace titan {

constexpr int INF = 32000;
constexpr int MATE_SCORE = 31000;
constexpr int MATE_BOUND = 30000;
constexpr int MAX_PLY = 128;

// ============================================================
// Tapered Positional HCE Tables (MG & EG, Rank 8 -> Rank 1)
// ============================================================
constexpr int MG_VAL[6] = {82, 337, 365, 477, 1025, 0};
constexpr int EG_VAL[6] = {94, 281, 297, 512, 936, 0};
constexpr int PHASE_WEIGHT[6] = {0, 1, 1, 2, 4, 0};

constexpr int MG_PST[6][64] = {
    { 0,0,0,0,0,0,0,0, 98,134,61,95,68,126,34,-11, -6,7,26,31,65,56,25,-20,
      -14,13,6,21,23,12,17,-23, -27,-2,-5,12,17,6,10,-25, -26,-4,-4,-10,3,3,33,-12,
      -35,-1,-20,-23,-15,24,38,-22, 0,0,0,0,0,0,0,0 },
    { -167,-89,-34,-49,61,-97,-15,-107, -73,-41,72,36,23,62,7,-17, -47,60,37,65,84,129,73,44,
      -9,17,19,53,37,69,18,22, -13,4,16,13,28,19,21,-8, -23,-9,12,10,19,17,25,-16,
      -29,-53,-12,-3,-1,18,-14,-19, -105,-21,-58,-33,-17,-28,-19,-23 },
    { -29,4,-82,-37,-25,-42,7,-8, -26,16,-18,-13,30,59,18,-47, -16,37,43,40,35,50,37,-2,
      -4,5,19,50,37,37,7,-2, -6,13,13,26,34,12,10,4, 0,15,15,15,14,27,18,10,
      4,15,16,0,7,21,33,1, -33,-3,-14,-21,-13,-12,-39,-21 },
    { 32,42,32,51,63,9,31,43, 27,32,58,62,80,67,26,44, -5,19,26,36,17,45,61,16,
      -24,-11,7,26,24,35,-8,-20, -36,-26,-12,-1,9,-7,6,-23, -45,-25,-16,-17,3,0,-5,-33,
      -44,-16,-20,-9,-1,11,-6,-71, -19,-13,1,17,16,7,-37,-26 },
    { -28,0,29,12,59,44,43,45, -24,-39,-5,1,-16,57,28,54, -13,-17,7,8,29,56,47,57,
      -27,-27,-16,-16,-1,17,-2,1, -9,-26,-9,-10,-2,-4,3,-3, -14,2,-11,-2,-5,2,14,5,
      -35,-8,11,2,8,15,-3,1, -1,-18,-9,10,-15,-25,-31,-50 },
    { -65,23,16,-15,-56,-34,2,13, 29,-1,-20,-7,-8,-4,-38,-29, -9,24,2,-16,-20,6,22,-22,
      -17,-20,-12,-27,-30,-25,-14,-36, -49,-1,-27,-39,-46,-44,-33,-51, -14,-14,-22,-46,-44,-30,-15,-27,
      1,7,-8,-64,-43,-16,9,8, -15,36,12,-54,8,-28,24,14 }
};

constexpr int EG_PST[6][64] = {
    { 0,0,0,0,0,0,0,0, 178,173,158,134,147,132,165,187, 94,100,85,67,56,53,82,84,
      32,24,13,5,-2,4,17,17, 13,9,-3,-7,-7,-8,3,-1, 4,7,-6,1,0,-5,-1,-8,
      13,8,8,10,13,0,2,-7, 0,0,0,0,0,0,0,0 },
    { -58,-38,-13,-28,-31,-27,-63,-99, -25,-8,-25,-2,-9,-25,-24,-52, -24,-20,10,9,-1,-9,-19,-41,
      -17,3,22,22,22,11,8,-18, -18,-6,16,25,16,17,4,-18, -23,-3,-1,15,10,-3,-20,-22,
      -42,-20,-10,-5,-2,-20,-23,-44, -29,-51,-23,-15,-22,-18,-50,-64 },
    { -14,-21,-11,-8,-7,-9,-17,-24, -8,-4,7,-12,-3,-13,-4,-14, 2,-8,0,-1,-2,6,0,4,
      -3,9,12,9,14,10,3,2, -6,3,13,19,7,10,-3,-9, -12,-3,8,10,13,3,-7,-15,
      -14,-18,-7,-1,4,-9,-15,-27, -23,-9,-23,-5,-9,-16,-5,-17 },
    { 13,10,18,15,12,12,8,5, 11,13,13,11,-3,3,8,3, 7,7,7,5,4,-3,-5,-3,
      4,3,13,1,2,1,-1,2, 3,5,8,4,-5,-6,-8,-11, -4,0,-5,-1,-7,-12,-8,-16,
      -6,-6,0,2,-9,-9,-11,-3, -9,2,3,-1,-5,-13,4,-20 },
    { -9,22,22,27,27,19,10,20, -17,20,32,41,58,25,30,0, -20,6,9,49,47,35,19,9,
      3,22,24,45,57,40,57,36, -18,28,19,47,31,34,39,23, -16,-27,15,6,9,17,10,5,
      -22,-23,-30,-16,-16,-23,-36,-32, -33,-28,-22,-43,-5,-32,-20,-41 },
    { -74,-35,-18,-18,-11,15,4,-17, -12,17,14,17,17,38,23,11, 10,17,23,15,20,45,44,13,
      -8,22,24,27,26,33,26,3, -18,-4,21,24,27,23,9,-11, -19,-3,11,21,23,16,7,-9,
      -27,-11,4,13,14,4,-5,-17, -53,-34,-21,-11,-28,-14,-24,-43 }
};

int MG_TABLE[12][64], EG_TABLE[12][64], LMR_TABLE[64][64];
constexpr int PASSED_MG[8] = {0, 6, 12, 22, 42, 78, 130, 0};
constexpr int PASSED_EG[8] = {0, 12, 22, 40, 75, 135, 220, 0};
constexpr int KING_DANGER[32] = {
    0, 0, 2, 5, 10, 18, 28, 42, 60, 82, 108, 138, 172, 210, 250, 295,
    340, 385, 430, 475, 520, 560, 600, 640, 680, 720, 750, 780, 810, 840, 870, 900
};

nnue::Network NET;
int NNUE_WEIGHT = 55; // % blend of NNUE vs HCE when NNUE is loaded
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
            LMR_TABLE[d][m] = (d == 0 || m == 0) ? 0 : std::max(0, int(0.72 + std::log(double(d)) * std::log(double(m)) / 2.20));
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
    for (int c = 0; c < 2; ++c) {
        for (int pt = 0; pt < 6; ++pt) {
            int p = c * 6 + pt;
            U64 b = pos.bb[p];
            phase += popcount(b) * PHASE_WEIGHT[pt];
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
        mg[WHITE] += pe.mg;
        eg[WHITE] += pe.eg;
        passed_bb[WHITE] = pe.passed[WHITE];
        passed_bb[BLACK] = pe.passed[BLACK];
    } else {
        int pmg = 0, peg = 0;
        U64 pass[2] = {0, 0};
        for (int c = 0; c < 2; ++c) {
            int sign = (c == WHITE) ? 1 : -1;
            U64 ours = (c == WHITE) ? wp : bp;
            U64 theirs = (c == WHITE) ? bp : wp;
            U64 tmp = ours;
            while (tmp) {
                int sq = pop_lsb(tmp);
                int f = sq_file(sq);
                int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
                if (ours & FILE_MASKS[f] & tables::FORWARD_RANKS[c][sq_rank(sq)]) { pmg -= sign * 12; peg -= sign * 22; }
                bool iso = (ours & tables::ADJACENT_FILES[f]) == 0;
                if (iso) { pmg -= sign * 14; peg -= sign * 18; }
                bool defended = (pawn_atk[c] & sq_bb(sq)) != 0;
                bool phalanx = (ours & tables::ADJACENT_FILES[f] & RANK_MASKS[sq_rank(sq)]) != 0;
                if (defended || phalanx) {
                    int b = (defended ? 8 : 5) + r * 2;
                    pmg += sign * b; peg += sign * (b + 2);
                } else if (!iso) {
                    int stop = (c == WHITE) ? (sq + 8) : (sq - 8);
                    U64 behind_adj = ours & tables::ADJACENT_FILES[f] & ~tables::FORWARD_RANKS[c][sq_rank(sq)];
                    if (!behind_adj && (pawn_atk[c ^ 1] & sq_bb(stop))) { pmg -= sign * 10; peg -= sign * 12; }
                }
                if ((theirs & tables::PASSED_MASK[c][sq]) == 0 &&
                    (ours & FILE_MASKS[f] & tables::FORWARD_RANKS[c][sq_rank(sq)]) == 0) {
                    pass[c] |= sq_bb(sq);
                    pmg += sign * PASSED_MG[r]; peg += sign * PASSED_EG[r];
                    if (defended) { pmg += sign * (r * 3); peg += sign * (r * 6); }
                }
            }
        }
        pe.key = pos.pawn_key; pe.mg = int16_t(pmg); pe.eg = int16_t(peg);
        pe.passed[WHITE] = pass[WHITE]; pe.passed[BLACK] = pass[BLACK];
        mg[WHITE] += pmg; eg[WHITE] += peg;
        passed_bb[WHITE] = pass[WHITE]; passed_bb[BLACK] = pass[BLACK];
    }

    for (int c = 0; c < 2; ++c) {
        U64 pb = passed_bb[c];
        while (pb) {
            int sq = pop_lsb(pb);
            int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
            int stop = (c == WHITE) ? (sq + 8) : (sq - 8);
            if (r >= 3) {
                int w = (r - 2) * (r - 2);
                eg[c] += manhattan_dist(stop, ksq[c ^ 1]) * w * 4 - manhattan_dist(stop, ksq[c]) * w * 2;
                if (!(pos.occ[BOTH] & sq_bb(stop))) { mg[c] += r * 4; eg[c] += r * 10; }
                if (!pos.has_non_pawn_material(Color(c ^ 1))) {
                    int promo_sq = make_sq(sq_file(sq), c == WHITE ? 7 : 0);
                    int steps = 7 - r - (r == 1 ? 1 : 0);
                    int ek_dist = std::max(std::abs(sq_file(ksq[c ^ 1]) - sq_file(promo_sq)),
                                           std::abs(sq_rank(ksq[c ^ 1]) - sq_rank(promo_sq)));
                    if (pos.side != Color(c)) ek_dist--;
                    if (steps < ek_dist) eg[c] += 450;
                }
            }
        }
    }

    if ((pos.bb[WK] & (sq_bb(5) | sq_bb(6))) && (pos.bb[WR] & (sq_bb(7) | sq_bb(6) | sq_bb(15)))) mg[WHITE] -= 45;
    if ((pos.bb[WK] & (sq_bb(1) | sq_bb(2))) && (pos.bb[WR] & (sq_bb(0) | sq_bb(1) | sq_bb(8))))  mg[WHITE] -= 45;
    if ((pos.bb[BK] & (sq_bb(61) | sq_bb(62))) && (pos.bb[BR] & (sq_bb(63) | sq_bb(62) | sq_bb(55)))) mg[BLACK] -= 45;
    if ((pos.bb[BK] & (sq_bb(57) | sq_bb(58))) && (pos.bb[BR] & (sq_bb(56) | sq_bb(57) | sq_bb(48)))) mg[BLACK] -= 45;

    U64 king_zone[2];
    for (int c = 0; c < 2; ++c) {
        U64 kz = tables::KING_ATK[ksq[c]] | sq_bb(ksq[c]);
        kz |= (c == WHITE) ? (kz << 8) : (kz >> 8);
        king_zone[c] = kz;
    }

    int atk_units[2] = {0, 0}, atk_count[2] = {0, 0};
    for (int c = 0; c < 2; ++c) {
        int them = c ^ 1;
        U64 safe_mob = ~pos.occ[c] & ~pawn_atk[them];
        U64 occ_all = pos.occ[BOTH];
        U64 ours_p = pos.pieces(Color(c), PAWN);
        U64 theirs_p = pos.pieces(Color(them), PAWN);

        if (popcount(pos.pieces(Color(c), BISHOP)) >= 2) { mg[c] += 36; eg[c] += 56; }

        U64 b = pos.pieces(Color(c), KNIGHT);
        while (b) {
            int sq = pop_lsb(b);
            U64 atk = tables::KNIGHT_ATK[sq];
            int mob = popcount(atk & safe_mob);
            mg[c] += (mob - 4) * 4; eg[c] += (mob - 4) * 4;
            if (atk & king_zone[them]) { atk_count[c]++; atk_units[c] += 2 * popcount(atk & king_zone[them]); }
            int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
            if (r >= 3 && r <= 5 && (pawn_atk[c] & sq_bb(sq))) {
                if (!(theirs_p & tables::ADJACENT_FILES[sq_file(sq)] & tables::FORWARD_RANKS[c][sq_rank(sq)])) {
                    mg[c] += 26; eg[c] += 16;
                }
            }
        }
        b = pos.pieces(Color(c), BISHOP);
        U64 occ_no_q = occ_all ^ pos.pieces(Color(c), QUEEN);
        while (b) {
            int sq = pop_lsb(b);
            U64 atk = tables::bishop_attacks(sq, occ_no_q);
            int mob = popcount(atk & safe_mob);
            mg[c] += (mob - 6) * 4; eg[c] += (mob - 6) * 5;
            if (atk & king_zone[them]) { atk_count[c]++; atk_units[c] += 2 * popcount(atk & king_zone[them]); }
        }
        b = pos.pieces(Color(c), ROOK);
        U64 occ_no_rq = occ_all ^ pos.pieces(Color(c), ROOK) ^ pos.pieces(Color(c), QUEEN);
        while (b) {
            int sq = pop_lsb(b);
            U64 atk = tables::rook_attacks(sq, occ_no_rq);
            int mob = popcount(atk & safe_mob);
            mg[c] += (mob - 7) * 3; eg[c] += (mob - 7) * 4;
            if (atk & king_zone[them]) { atk_count[c]++; atk_units[c] += 3 * popcount(atk & king_zone[them]); }
            U64 fm = FILE_MASKS[sq_file(sq)];
            if (!(all_pawns & fm)) { mg[c] += 25; eg[c] += 13; }
            else if (!(ours_p & fm)) { mg[c] += 13; eg[c] += 6; }
            int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
            int ekr = (c == WHITE) ? sq_rank(ksq[them]) : (7 - sq_rank(ksq[them]));
            if (r == 6 && (ekr == 7 || (theirs_p & (c == WHITE ? RANK_7 : RANK_2)))) { mg[c] += 22; eg[c] += 34; }
        }
        b = pos.pieces(Color(c), QUEEN);
        while (b) {
            int sq = pop_lsb(b);
            U64 atk = tables::queen_attacks(sq, occ_all);
            int mob = popcount(atk & safe_mob);
            mg[c] += (mob - 14) * 2; eg[c] += (mob - 14) * 3;
            if (atk & king_zone[them]) { atk_count[c]++; atk_units[c] += 5 * popcount(atk & king_zone[them]); }
        }

        // Pawn threats on enemy minors/majors
        U64 em = pos.pieces(Color(them), KNIGHT) | pos.pieces(Color(them), BISHOP);
        U64 er = pos.pieces(Color(them), ROOK);
        U64 eq = pos.pieces(Color(them), QUEEN);
        mg[c] += popcount(pawn_atk[c] & em) * 38 + popcount(pawn_atk[c] & er) * 60 + popcount(pawn_atk[c] & eq) * 80;
        eg[c] += popcount(pawn_atk[c] & em) * 28 + popcount(pawn_atk[c] & er) * 44 + popcount(pawn_atk[c] & eq) * 60;

        int kf = sq_file(ksq[c]), kr = sq_rank(ksq[c]);
        if ((c == WHITE && kr <= 1) || (c == BLACK && kr >= 6)) {
            for (int f = std::max(0, kf - 1); f <= std::min(7, kf + 1); ++f) {
                U64 fm = FILE_MASKS[f];
                if (ours_p & fm & (c == WHITE ? RANK_2 : RANK_7)) mg[c] += 16;
                else if (ours_p & fm & (c == WHITE ? RANK_3 : RANK_6)) mg[c] += 8;
                else mg[c] -= 18;
                if (theirs_p & fm & (c == WHITE ? (RANK_3 | RANK_4) : (RANK_6 | RANK_5))) mg[c] -= 10;
            }
        }
    }

    for (int c = 0; c < 2; ++c) {
        if (atk_count[c] >= 2 && pos.pieces(Color(c), QUEEN))
            mg[c] += KING_DANGER[std::min(31, atk_units[c] + atk_count[c] * 2)];
        else if (atk_count[c] >= 3)
            mg[c] += KING_DANGER[std::min(31, atk_units[c])] / 2;
    }

    int mg_phase = std::min(24, phase), eg_phase = 24 - mg_phase;
    int mg_score = mg[WHITE] - mg[BLACK], eg_score = eg[WHITE] - eg[BLACK];

    if (eg_score != 0 && all_pawns != 0) {
        bool bf = (all_pawns & (FILE_A | FILE_B | FILE_C | FILE_D)) && (all_pawns & (FILE_E | FILE_F | FILE_G | FILE_H));
        int cplx = 8 * popcount(all_pawns) + (bf ? 16 : 0) + (phase == 0 ? 20 : 0) - 32;
        eg_score += (eg_score > 0 ? 1 : -1) * std::max(cplx, -std::abs(eg_score));
    }
    if (mg_phase <= 6) {
        if (eg_score > 250 && !pos.has_non_pawn_material(BLACK) && bp == 0)
            eg_score += center_dist(bksq) * 28 + (14 - manhattan_dist(wksq, bksq)) * 14;
        else if (eg_score < -250 && !pos.has_non_pawn_material(WHITE) && wp == 0)
            eg_score -= center_dist(wksq) * 28 + (14 - manhattan_dist(wksq, bksq)) * 14;
    }
    if (mg_phase == 2 && popcount(pos.bb[WB]) == 1 && popcount(pos.bb[BB]) == 1) {
        if (((pos.bb[WB] & LIGHT_SQUARES) != 0) != ((pos.bb[BB] & LIGHT_SQUARES) != 0))
            eg_score = (eg_score * 55) / 100;
    }

    int score = (mg_score * mg_phase + eg_score * eg_phase) / 24 + (pos.side == WHITE ? 12 : -12);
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
// Titan-AB v3 Search Worker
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

    inline int get_quiet_history(Color side, Piece pc, Move m, int ply) const {
        int to = move_to(m);
        int h = history[side][move_from(m)][to];
        if (ply >= 1 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE)
            h += cont_hist->data[piece_stack[ply - 1]][move_to(move_stack[ply - 1])][pc][to];
        if (ply >= 2 && move_stack[ply - 2] != MOVE_NONE && piece_stack[ply - 2] != NO_PIECE)
            h += cont_hist->data[piece_stack[ply - 2]][move_to(move_stack[ply - 2])][pc][to];
        return h;
    }

    inline void update_quiet_history(Color side, Piece pc, Move m, int ply, int bonus) {
        int to = move_to(m);
        update_stat(history[side][move_from(m)][to], bonus);
        if (ply >= 1 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 1]][move_to(move_stack[ply - 1])][pc][to], bonus);
        if (ply >= 2 && move_stack[ply - 2] != MOVE_NONE && piece_stack[ply - 2] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 2]][move_to(move_stack[ply - 2])][pc][to], bonus);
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

    static constexpr int MVV_VAL[7] = {100, 320, 330, 500, 950, 20000, 0};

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
                    if (best_score + gain + 200 < alpha) continue;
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
                int margin = (improving ? 62 : 76) * depth;
                if (eval - margin >= beta) return eval;
            }
            if (depth <= 2 && eval + 260 * depth < alpha) {
                int q = qsearch(alpha, beta, ply);
                if (q < alpha) return q;
            }
            if (allow_null && depth >= 3 && eval >= beta && pos.has_non_pawn_material(pos.side)) {
                int R = 3 + depth / 6 + std::min((eval - beta) / 190, 3);
                UndoState u;
                pos.make_null_move(u);
                if (NET.loaded && NNUE_WEIGHT > 0) acc_stack[ply + 1] = acc_stack[ply];
                move_stack[ply] = MOVE_NONE;
                piece_stack[ply] = NO_PIECE;
                excluded_stack[ply + 1] = MOVE_NONE;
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
                (!tt_hit || tt_depth < depth - 3 || tt_score >= beta + 175)) {
                int pc_beta = beta + 175;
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
                    if (depth <= 4 && raw_eval + 105 * depth + 65 <= alpha) continue;
                    if (depth <= 3 && qhist < -3500 * depth) continue;
                    if (depth <= 6 && pos.see(m) < -24 * depth * depth) continue;
                }
                if (is_bad_tact && depth <= 5 && pos.see(m) < -68 * depth) continue;
            }

            // Singular / Multi-Cut / Negative Extension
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
                if (s_score < s_beta) ext = 1;
                else if (s_beta >= beta) return s_beta;
                else if (tt_score >= beta) ext = -1;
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
                    R -= qhist / 4800;
                    R = std::clamp(R, 0, new_depth - 1);
                }
                sc = -negamax(-alpha - 1, -alpha, new_depth - R, ply + 1, true);
                if (sc > alpha && R > 0) sc = -negamax(-alpha - 1, -alpha, new_depth, ply + 1, true);
                if (sc > alpha && sc < beta) sc = -negamax(-beta, -alpha, new_depth, ply + 1, true);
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
                        int bonus = std::min(2000, depth * depth * 17);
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
            int delta = 15 + (tid % 4) * 4;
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
    BOOK.init_positional();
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
            std::cout << "id name Titan-AB 3.0 (Hand-Crafted C++ AVX2 SCReLU-NNUE + Lazy-SMP)\n"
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
            book_seed ^= 0x9e3779b97f4a7c15ULL;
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

            // Instant GM Opening Book probe (only on standard startpos games without searchmoves)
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

} // namespace titan

int main(int argc, char** argv) {
    int hw = std::max(1, int(std::thread::hardware_concurrency()));
    int threads = std::clamp(hw > 4 ? hw - 2 : hw, 1, 16);
    std::string nnue_path = titan::find_default_nnue(argv[0], "titan.nnue");

    for (int i = 1; i + 1 < argc; ++i) {
        std::string a = argv[i];
        if (a == "--threads") threads = std::clamp(std::stoi(argv[++i]), 1, 32);
        else if (a == "--nnue") nnue_path = argv[++i];
        else if (a == "--nnue-weight") titan::NNUE_WEIGHT = std::clamp(std::stoi(argv[++i]), 0, 100);
        else if (a == "--nobook") { titan::USE_BOOK = false; --i; }
    }
    titan::run_uci(threads, nnue_path);
    return 0;
}
