/*
 * pipeline/datagen.cpp — 16-Core C++ Self-Play Training Data Generator
 *
 * Generates high-quality, filtered quiet chess positions with deep search scores
 * and exact WDL game outcomes (32 bytes/sample) for training our SCReLU NNUE.
 * Supports iterative RL bootstrapping (can load an existing .nnue network!).
 */

#include "../engines/cpp/chess_core.hpp"
#include "../engines/cpp/nnue.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

using namespace chess;

// Compact 32-byte binary training record
struct alignas(32) TrainingSample {
    uint64_t occ;     // bitboard of all pieces
    uint8_t  pcs[16]; // 4-bit piece code (0..11) per bit in occ (LSB order)
    int16_t  score;   // White-perspective centipawn search score
    uint8_t  stm;     // 0=WHITE, 1=BLACK
    uint8_t  wdl;     // 2=White win, 1=Draw, 0=Black win
    uint32_t reserved;
};
static_assert(sizeof(TrainingSample) == 32, "TrainingSample must be 32 bytes");

inline TrainingSample pack_sample(const Position& pos, int white_score, uint8_t wdl) {
    TrainingSample s{};
    s.occ = pos.occ[BOTH];
    U64 b = s.occ;
    int idx = 0;
    while (b && idx < 32) {
        int sq = pop_lsb(b);
        uint8_t pc = uint8_t(pos.board[sq]) & 0xF;
        if (idx & 1) s.pcs[idx >> 1] |= uint8_t(pc << 4);
        else s.pcs[idx >> 1] = pc;
        idx++;
    }
    s.score = int16_t(std::clamp(white_score, -30000, 30000));
    s.stm = uint8_t(pos.side);
    s.wdl = wdl;
    s.reserved = 0;
    return s;
}

// ============================================================
// Lightweight Fast Searcher (uses Rich HCE or Loaded NNUE + HCE)
// ============================================================
namespace dg {

constexpr int INF = 32000;
constexpr int MATE_SCORE = 31000;
constexpr int MATE_BOUND = 30000;
constexpr int MAX_PLY = 64;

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

int MG_T[12][64], EG_T[12][64], LMR[64][64];
nnue::Network GLOBAL_NET;

void init() {
    tables::init();
    kpk::init();
    for (int pt = 0; pt < 6; ++pt) {
        for (int sq = 0; sq < 64; ++sq) {
            MG_T[pt][sq] = MG_VAL[pt] + MG_PST[pt][flip_sq(sq)];
            EG_T[pt][sq] = EG_VAL[pt] + EG_PST[pt][flip_sq(sq)];
            MG_T[pt + 6][sq] = MG_VAL[pt] + MG_PST[pt][sq];
            EG_T[pt + 6][sq] = EG_VAL[pt] + EG_PST[pt][sq];
        }
    }
    for (int d = 0; d < 64; ++d)
        for (int m = 0; m < 64; ++m)
            LMR[d][m] = (d == 0 || m == 0) ? 0 : std::max(0, int(0.70 + std::log(double(d)) * std::log(double(m)) / 2.2));
}

inline int manhattan(int a, int b) { return std::abs(sq_file(a) - sq_file(b)) + std::abs(sq_rank(a) - sq_rank(b)); }
inline int cdist(int sq) { int f = sq_file(sq), r = sq_rank(sq); return std::max(3 - f, f - 4) + std::max(3 - r, r - 4); }

int eval_hce(const Position& pos) {
    U64 wp = pos.bb[WP], bp = pos.bb[BP];
    int wksq = pos.king_sq(WHITE), bksq = pos.king_sq(BLACK);
    int ksq[2] = {wksq, bksq};

    if ((pos.occ[BOTH] ^ (wp | bp | sq_bb(wksq) | sq_bb(bksq))) == 0) {
        int wpc = popcount(wp), bpc = popcount(bp);
        if (wpc == 1 && bpc == 0) {
            int psq = lsb(wp);
            if (!kpk::probe(WHITE, wksq, bksq, psq, pos.side)) return 0;
            int sc = 720 + sq_rank(psq) * 48 + (14 - manhattan(wksq, psq)) * 8;
            return (pos.side == WHITE) ? sc : -sc;
        }
        if (bpc == 1 && wpc == 0) {
            int psq = lsb(bp);
            if (!kpk::probe(BLACK, bksq, wksq, psq, pos.side)) return 0;
            int sc = 720 + (7 - sq_rank(psq)) * 48 + (14 - manhattan(bksq, psq)) * 8;
            return (pos.side == BLACK) ? sc : -sc;
        }
    }

    int mg[2] = {0, 0}, eg[2] = {0, 0}, phase = 0;
    for (int c = 0; c < 2; ++c) {
        for (int pt = 0; pt < 6; ++pt) {
            int p = c * 6 + pt;
            U64 b = pos.bb[p];
            phase += popcount(b) * PHASE_WEIGHT[pt];
            while (b) { int sq = pop_lsb(b); mg[c] += MG_T[p][sq]; eg[c] += EG_T[p][sq]; }
        }
    }
    U64 all_p = wp | bp;
    U64 wp_atk = ((wp & ~FILE_A) << 7) | ((wp & ~FILE_H) << 9);
    U64 bp_atk = ((bp & ~FILE_H) >> 7) | ((bp & ~FILE_A) >> 9);
    U64 patk[2] = {wp_atk, bp_atk};

    constexpr int PMG[8] = {0, 8, 14, 26, 48, 86, 140, 0};
    constexpr int PEG[8] = {0, 14, 26, 46, 84, 148, 238, 0};

    for (int c = 0; c < 2; ++c) {
        int them = c ^ 1;
        U64 ours_p = pos.pieces(Color(c), PAWN);
        U64 theirs_p = pos.pieces(Color(them), PAWN);
        U64 tmp = ours_p;
        while (tmp) {
            int sq = pop_lsb(tmp);
            int f = sq_file(sq);
            int r = (c == WHITE) ? sq_rank(sq) : (7 - sq_rank(sq));
            if (ours_p & FILE_MASKS[f] & tables::FORWARD_RANKS[c][sq_rank(sq)]) { mg[c] -= 13; eg[c] -= 23; }
            if ((ours_p & tables::ADJACENT_FILES[f]) == 0) { mg[c] -= 14; eg[c] -= 19; }
            if ((patk[c] & sq_bb(sq)) || (ours_p & tables::ADJACENT_FILES[f] & RANK_MASKS[sq_rank(sq)])) {
                mg[c] += 7 + r * 2; eg[c] += 9 + r * 2;
            }
            if ((theirs_p & tables::PASSED_MASK[c][sq]) == 0 &&
                (ours_p & FILE_MASKS[f] & tables::FORWARD_RANKS[c][sq_rank(sq)]) == 0) {
                mg[c] += PMG[r]; eg[c] += PEG[r];
                if (r >= 3) {
                    int stop = (c == WHITE) ? (sq + 8) : (sq - 8);
                    int w = (r - 2) * (r - 2);
                    eg[c] += manhattan(stop, ksq[them]) * w * 4 - manhattan(stop, ksq[c]) * w * 2;
                }
            }
        }

        U64 safe_mob = ~pos.occ[c] & ~patk[them];
        if (popcount(pos.pieces(Color(c), BISHOP)) >= 2) { mg[c] += 35; eg[c] += 55; }

        U64 kz = tables::KING_ATK[ksq[them]] | sq_bb(ksq[them]);
        int kac = 0, kau = 0;

        U64 b = pos.pieces(Color(c), KNIGHT);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::KNIGHT_ATK[sq];
            int mob = popcount(a & safe_mob);
            mg[c] += (mob - 4) * 4; eg[c] += (mob - 4) * 4;
            if (a & kz) { kac++; kau += 2 * popcount(a & kz); }
        }
        b = pos.pieces(Color(c), BISHOP);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::bishop_attacks(sq, pos.occ[BOTH]);
            int mob = popcount(a & safe_mob);
            mg[c] += (mob - 6) * 4; eg[c] += (mob - 6) * 5;
            if (a & kz) { kac++; kau += 2 * popcount(a & kz); }
        }
        b = pos.pieces(Color(c), ROOK);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::rook_attacks(sq, pos.occ[BOTH]);
            int mob = popcount(a & safe_mob);
            mg[c] += (mob - 7) * 3; eg[c] += (mob - 7) * 4;
            if (a & kz) { kac++; kau += 3 * popcount(a & kz); }
            U64 fm = FILE_MASKS[sq_file(sq)];
            if (!(all_p & fm)) { mg[c] += 25; eg[c] += 13; }
            else if (!(ours_p & fm)) { mg[c] += 13; eg[c] += 6; }
        }
        b = pos.pieces(Color(c), QUEEN);
        while (b) {
            int sq = pop_lsb(b);
            U64 a = tables::queen_attacks(sq, pos.occ[BOTH]);
            int mob = popcount(a & safe_mob);
            mg[c] += (mob - 14) * 2; eg[c] += (mob - 14) * 3;
            if (a & kz) { kac++; kau += 5 * popcount(a & kz); }
        }
        if (kac >= 2 && pos.pieces(Color(c), QUEEN)) {
            int d = std::min(30, kau + kac * 2);
            mg[c] += d * d;
        }

        // Pawn threats on enemy pieces
        U64 enemy_maj = pos.pieces(Color(them), ROOK) | pos.pieces(Color(them), QUEEN);
        U64 enemy_min = pos.pieces(Color(them), KNIGHT) | pos.pieces(Color(them), BISHOP);
        mg[c] += popcount(patk[c] & enemy_min) * 40 + popcount(patk[c] & enemy_maj) * 65;
        eg[c] += popcount(patk[c] & enemy_min) * 30 + popcount(patk[c] & enemy_maj) * 50;

        // King shield
        int kf = sq_file(ksq[c]), kr = sq_rank(ksq[c]);
        if ((c == WHITE && kr <= 1) || (c == BLACK && kr >= 6)) {
            for (int f = std::max(0, kf - 1); f <= std::min(7, kf + 1); ++f) {
                U64 fm = FILE_MASKS[f];
                if (ours_p & fm & (c == WHITE ? RANK_2 : RANK_7)) mg[c] += 16;
                else if (ours_p & fm & (c == WHITE ? RANK_3 : RANK_6)) mg[c] += 8;
                else mg[c] -= 18;
            }
        }
    }

    int mgp = std::min(24, phase), egp = 24 - mgp;
    int mgs = mg[WHITE] - mg[BLACK], egs = eg[WHITE] - eg[BLACK];
    if (mgp <= 6) {
        if (egs > 250 && !pos.has_non_pawn_material(BLACK) && bp == 0)
            egs += cdist(bksq) * 28 + (14 - manhattan(wksq, bksq)) * 14;
        else if (egs < -250 && !pos.has_non_pawn_material(WHITE) && wp == 0)
            egs -= cdist(wksq) * 28 + (14 - manhattan(wksq, bksq)) * 14;
    }
    int sc = (mgs * mgp + egs * egp) / 24 + (pos.side == WHITE ? 12 : -12);
    return (pos.side == WHITE) ? sc : -sc;
}

struct SmallTTEntry {
    U64 key = 0;
    Move move = MOVE_NONE;
    int16_t score = 0;
    int8_t depth = -1;
    U8 flag = 0;
};

struct SelfPlayWorker {
    Position pos;
    std::vector<SmallTTEntry> tt;
    U64 tt_mask;
    int16_t hist[2][64][64]{};
    Move killers[MAX_PLY][2]{};
    nnue::Accumulator acc_stack[MAX_PLY + 2]{};
    U64 nodes = 0;
    U64 node_limit = 15000;
    bool stop = false;
    bool use_nnue = false;

    SelfPlayWorker() : tt(1 << 16), tt_mask((1 << 16) - 1) {}

    void reset_for_game() {
        std::fill(tt.begin(), tt.end(), SmallTTEntry{});
        std::memset(hist, 0, sizeof(hist));
        std::memset(killers, 0, sizeof(killers));
    }

    inline int evaluate(int ply) const {
        int hce = eval_hce(pos);
        if (!use_nnue) return hce;
        int nn = acc_stack[ply].evaluate(GLOBAL_NET, pos.side);
        return (nn * 65 + hce * 35) / 100;
    }

    static constexpr int MVV[7] = {100, 320, 330, 500, 950, 20000, 0};

    int qsearch(int alpha, int beta, int ply) {
        nodes++;
        if (nodes >= node_limit) { stop = true; return 0; }
        if (ply >= MAX_PLY - 1) return evaluate(ply);
        bool in_chk = pos.in_check();
        int best = -INF;
        if (!in_chk) {
            int sp = evaluate(ply);
            if (sp >= beta) return sp;
            if (sp > alpha) alpha = sp;
            best = sp;
        }
        MoveList ml;
        pos.generate_moves(ml, !in_chk);
        int scs[256];
        for (int i = 0; i < ml.count; ++i) {
            Move m = ml.moves[i];
            if (move_is_tactical(m)) {
                int v = (move_flag(m) == MF_EP) ? 100 : (pos.board[move_to(m)] != NO_PIECE ? MVV[piece_type(pos.board[move_to(m)])] : 0);
                scs[i] = 100000 + v * 16 - MVV[piece_type(pos.board[move_from(m)])];
            } else scs[i] = hist[pos.side][move_from(m)][move_to(m)];
        }
        int legal = 0;
        UndoState u;
        for (int i = 0; i < ml.count; ++i) {
            int bi = i;
            for (int j = i + 1; j < ml.count; ++j) if (scs[j] > scs[bi]) bi = j;
            std::swap(ml.moves[i], ml.moves[bi]);
            std::swap(scs[i], scs[bi]);
            Move m = ml.moves[i];
            if (!in_chk && pos.see(m) < 0) continue;
            Piece moved = pos.board[move_from(m)];
            Piece cap = pos.board[move_to(m)];
            Color us = pos.side;
            if (!pos.make_move(m, u)) continue;
            if (use_nnue) acc_stack[ply + 1].apply_move(acc_stack[ply], GLOBAL_NET, us, m, moved, cap);
            legal++;
            int sc = -qsearch(-beta, -alpha, ply + 1);
            pos.unmake_legal_move(m, u);
            if (stop) return 0;
            if (sc > best) {
                best = sc;
                if (sc > alpha) { alpha = sc; if (alpha >= beta) return beta; }
            }
        }
        if (in_chk && legal == 0) return -MATE_SCORE + ply;
        return best;
    }

    int search(int alpha, int beta, int depth, int ply, bool allow_null, Move& out_best) {
        if (nodes >= node_limit) { stop = true; return 0; }
        bool is_root = (ply == 0);
        bool is_pv = (beta - alpha > 1);
        if (!is_root) {
            if (pos.is_draw(ply)) return 0;
            if (ply >= MAX_PLY - 1) return evaluate(ply);
        }
        bool in_chk = pos.in_check();
        if (in_chk && depth < 1) depth = 1;
        if (depth <= 0) return qsearch(alpha, beta, ply);
        nodes++;

        SmallTTEntry& te = tt[pos.key & tt_mask];
        Move tt_move = MOVE_NONE;
        if (te.key == pos.key) {
            tt_move = te.move;
            if (!is_pv && !is_root && te.depth >= depth) {
                int s = te.score;
                if (s > MATE_BOUND) s -= ply; else if (s < -MATE_BOUND) s += ply;
                if (te.flag == 1) return s;
                if (te.flag == 2 && s >= beta) return s;
                if (te.flag == 3 && s <= alpha) return s;
            }
        }

        int eval = in_chk ? -INF : evaluate(ply);
        if (!is_pv && !in_chk) {
            if (depth <= 6 && std::abs(beta) < MATE_BOUND && eval - 75 * depth >= beta) return eval;
            if (allow_null && depth >= 3 && eval >= beta && pos.has_non_pawn_material(pos.side)) {
                UndoState u;
                pos.make_null_move(u);
                if (use_nnue) acc_stack[ply + 1] = acc_stack[ply];
                Move dummy;
                int sc = -search(-beta, -beta + 1, depth - 3 - depth / 6, ply + 1, false, dummy);
                pos.unmake_null_move(u);
                if (stop) return 0;
                if (sc >= beta) return sc >= MATE_BOUND ? beta : sc;
            }
        }

        MoveList ml;
        pos.generate_moves(ml, false);
        int scs[256];
        for (int i = 0; i < ml.count; ++i) {
            Move m = ml.moves[i];
            if (m == tt_move) scs[i] = 10000000;
            else if (move_is_tactical(m)) {
                int v = (move_flag(m) == MF_EP) ? 100 : (pos.board[move_to(m)] != NO_PIECE ? MVV[piece_type(pos.board[move_to(m)])] : 0);
                scs[i] = (pos.see(m) >= 0 ? 2000000 : -1000000) + v * 16 - MVV[piece_type(pos.board[move_from(m)])];
            } else if (m == killers[ply][0]) scs[i] = 900000;
            else if (m == killers[ply][1]) scs[i] = 800000;
            else scs[i] = hist[pos.side][move_from(m)][move_to(m)];
        }

        int orig_alpha = alpha;
        int best_sc = -INF;
        Move best_m = MOVE_NONE;
        int legal = 0;
        UndoState u;

        for (int i = 0; i < ml.count; ++i) {
            int bi = i;
            for (int j = i + 1; j < ml.count; ++j) if (scs[j] > scs[bi]) bi = j;
            std::swap(ml.moves[i], ml.moves[bi]);
            std::swap(scs[i], scs[bi]);
            Move m = ml.moves[i];
            bool tact = move_is_tactical(m);
            if (!is_root && !is_pv && !in_chk && legal > 0 && !tact && depth <= 3 && eval + 110 * depth + 60 <= alpha) continue;

            Piece moved = pos.board[move_from(m)];
            Piece cap = pos.board[move_to(m)];
            Color us = pos.side;
            if (!pos.make_move(m, u)) continue;
            if (use_nnue) acc_stack[ply + 1].apply_move(acc_stack[ply], GLOBAL_NET, us, m, moved, cap);
            legal++;
            bool gchk = pos.in_check();
            int nd = depth - 1 + (gchk ? 1 : 0);
            Move child_b;
            int sc;
            if (legal == 1) {
                sc = -search(-beta, -alpha, nd, ply + 1, true, child_b);
            } else {
                int R = (depth >= 3 && legal >= 3 && !tact && !in_chk && !gchk) ? LMR[std::min(63, depth)][std::min(63, legal)] : 0;
                R = std::clamp(R, 0, std::max(0, nd - 1));
                sc = -search(-alpha - 1, -alpha, nd - R, ply + 1, true, child_b);
                if (sc > alpha && R > 0) sc = -search(-alpha - 1, -alpha, nd, ply + 1, true, child_b);
                if (sc > alpha && sc < beta) sc = -search(-beta, -alpha, nd, ply + 1, true, child_b);
            }
            pos.unmake_legal_move(m, u);
            if (stop) return 0;

            if (sc > best_sc) {
                best_sc = sc;
                best_m = m;
                if (sc > alpha) {
                    alpha = sc;
                    if (alpha >= beta) {
                        if (!tact) {
                            killers[ply][1] = killers[ply][0];
                            killers[ply][0] = m;
                            int16_t& h = hist[pos.side][move_from(m)][move_to(m)];
                            int b = std::min(1500, depth * depth * 16);
                            h = int16_t(std::clamp(int(h) + b - (int(h) * b) / 16384, -16384, 16384));
                        }
                        break;
                    }
                }
            }
        }
        if (legal == 0) return in_chk ? (-MATE_SCORE + ply) : 0;

        out_best = best_m;
        int ts = best_sc;
        if (ts > MATE_BOUND) ts += ply; else if (ts < -MATE_BOUND) ts -= ply;
        te.key = pos.key;
        te.move = best_m;
        te.score = int16_t(ts);
        te.depth = int8_t(depth);
        te.flag = (best_sc <= orig_alpha) ? 3 : (best_sc >= beta ? 2 : 1);
        return best_sc;
    }

    std::pair<Move, int> pick_move(U64 budget_nodes) {
        nodes = 0;
        node_limit = budget_nodes;
        stop = false;
        if (use_nnue) acc_stack[0].refresh(GLOBAL_NET, pos);

        Move best_m = MOVE_NONE;
        int best_sc = 0;
        for (int d = 1; d <= 16; ++d) {
            Move m = MOVE_NONE;
            int sc = search(-INF, INF, d, 0, true, m);
            if (stop && d > 1) break;
            if (m != MOVE_NONE) { best_m = m; best_sc = sc; }
            if (std::abs(best_sc) > MATE_BOUND) break;
        }
        return {best_m, best_sc};
    }
};

} // namespace dg

int main(int argc, char** argv) {
    int num_threads = 16;
    uint64_t target_samples = 300000;
    uint64_t nodes_per_move = 12000;
    std::string out_path = "data/selfplay.bin";
    std::string nnue_path = "";
    bool append = false;

    for (int i = 1; i + 1 < argc; ++i) {
        std::string a = argv[i];
        if (a == "--threads") num_threads = std::clamp(std::stoi(argv[++i]), 1, 32);
        else if (a == "--samples") target_samples = std::stoull(argv[++i]);
        else if (a == "--nodes") nodes_per_move = std::stoull(argv[++i]);
        else if (a == "--out") out_path = argv[++i];
        else if (a == "--nnue") nnue_path = argv[++i];
        else if (a == "--append") append = (std::stoi(argv[++i]) != 0);
    }

    dg::init();
    bool has_nnue = false;
    if (!nnue_path.empty()) {
        has_nnue = dg::GLOBAL_NET.load(nnue_path);
        std::cout << "[datagen] NNUE " << nnue_path << (has_nnue ? " LOADED" : " not found (using HCE)") << std::endl;
    }

    std::ios::openmode mode = std::ios::binary | (append ? std::ios::app : std::ios::trunc);
    std::ofstream out(out_path, mode);
    if (!out) {
        std::cerr << "Cannot open output file: " << out_path << std::endl;
        return 1;
    }

    std::atomic<uint64_t> total_samples{0};
    std::atomic<uint64_t> total_games{0};
    std::mutex file_mtx;
    auto t0 = std::chrono::steady_clock::now();

    std::cout << "[datagen] Starting " << num_threads << " threads -> target " << target_samples
              << " quiet positions (" << nodes_per_move << " nodes/move) -> " << out_path << std::endl;

    std::vector<std::thread> workers;
    for (int t = 0; t < num_threads; ++t) {
        workers.emplace_back([&, t]() {
            dg::SelfPlayWorker w;
            w.use_nnue = has_nnue;
            std::mt19937_64 rng(0x9e3779b97f4a7c15ULL ^ (uint64_t(t + 1) * 0xbf58476d1ce4e5b9ULL) ^
                                uint64_t(std::chrono::high_resolution_clock::now().time_since_epoch().count()));

            struct PendingPos {
                Position pos;
                int white_score;
            };
            std::vector<PendingPos> game_buf;
            game_buf.reserve(256);

            while (total_samples.load(std::memory_order_relaxed) < target_samples) {
                w.reset_for_game();
                w.pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
                game_buf.clear();

                // 7 to 9 random legal opening plies for huge positional diversity
                int rand_plies = 7 + int(rng() % 3);
                bool valid_opening = true;
                for (int r = 0; r < rand_plies; ++r) {
                    MoveList ml;
                    w.pos.generate_moves(ml, false);
                    std::vector<Move> legals;
                    UndoState u;
                    for (int i = 0; i < ml.count; ++i) {
                        if (w.pos.make_move(ml.moves[i], u)) {
                            legals.push_back(ml.moves[i]);
                            w.pos.unmake_legal_move(ml.moves[i], u);
                        }
                    }
                    if (legals.empty()) { valid_opening = false; break; }
                    Move rm = legals[rng() % legals.size()];
                    w.pos.make_move(rm, u);
                }
                if (!valid_opening || w.pos.is_draw(0)) continue;

                // Play game with deep fixed-node search
                uint8_t wdl = 1; // 1 = draw
                int win_streak = 0, loss_streak = 0, draw_streak = 0;

                for (int ply = 0; ply < 220; ++ply) {
                    if (w.pos.is_draw(0)) { wdl = 1; break; }

                    auto [bm, sc] = w.pick_move(nodes_per_move);
                    if (bm == MOVE_NONE) {
                        if (w.pos.in_check()) wdl = (w.pos.side == WHITE) ? 0 : 2;
                        else wdl = 1;
                        break;
                    }

                    int white_sc = (w.pos.side == WHITE) ? sc : -sc;

                    // Record ONLY quiet, non-check, non-extreme positions (high signal-to-noise!)
                    if (ply >= 2 && !w.pos.in_check() && !move_is_tactical(bm) && std::abs(white_sc) < 2500) {
                        game_buf.push_back(PendingPos{w.pos, white_sc});
                    }

                    // Adjudication
                    if (white_sc > 1200) { win_streak++; loss_streak = 0; draw_streak = 0; }
                    else if (white_sc < -1200) { loss_streak++; win_streak = 0; draw_streak = 0; }
                    else if (ply >= 60 && std::abs(white_sc) < 15) { draw_streak++; win_streak = 0; loss_streak = 0; }
                    else { win_streak = loss_streak = draw_streak = 0; }

                    if (win_streak >= 5) { wdl = 2; break; }
                    if (loss_streak >= 5) { wdl = 0; break; }
                    if (draw_streak >= 10) { wdl = 1; break; }

                    UndoState u;
                    if (!w.pos.make_move(bm, u)) { wdl = 1; break; }
                }

                // Flush game samples to disk
                if (!game_buf.empty()) {
                    std::vector<TrainingSample> packed;
                    packed.reserve(game_buf.size());
                    for (const auto& pp : game_buf) {
                        packed.push_back(pack_sample(pp.pos, pp.white_score, wdl));
                    }
                    std::lock_guard<std::mutex> lk(file_mtx);
                    out.write(reinterpret_cast<const char*>(packed.data()),
                              std::streamsize(packed.size() * sizeof(TrainingSample)));
                    uint64_t now_s = total_samples.fetch_add(packed.size(), std::memory_order_relaxed) + packed.size();
                    uint64_t now_g = total_games.fetch_add(1, std::memory_order_relaxed) + 1;
                    if (now_g % 100 == 0 || now_s >= target_samples) {
                        double sec = std::max(0.001, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
                        std::cout << "  games=" << now_g << " samples=" << now_s << "/" << target_samples
                                  << " (" << int(now_s / sec) << " pos/s, " << std::fixed << std::setprecision(1) << sec << "s)"
                                  << std::endl;
                    }
                }
            }
        });
    }

    for (auto& th : workers) th.join();
    out.flush();
    double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::cout << "[datagen] Done! " << total_samples.load() << " positions from "
              << total_games.load() << " games in " << std::fixed << std::setprecision(1) << sec << "s." << std::endl;
    return 0;
}
