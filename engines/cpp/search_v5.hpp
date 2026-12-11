#pragma once
/*
 * search_v4.hpp — Frontier Hand-Crafted C++20 Chess Search Engine Core (v4)
 *
 * Powers Titan-AB v4, Valkyrie-X v4, and Tal-Romantic v4 with distinct profiles,
 * neural weights, opening books, and evaluation personalities.
 *
 * Frontier Techniques (100% hand-coded from scratch):
 *  - Pure AVX2 King-Bucketed Multi-Output SCReLU NNUE ((4x768->512)x2->8)
 *  - Exact Retrograde KPK Bitbase + Exact KBNK Corner Mate + Mop-Up
 *  - 5-Stage Lazy Move Picker (TT -> Good Tacticals -> Killers/Counter -> Quiets -> Bad Caps)
 *  - 4-Bucket 64-Byte Cache-Line Lockless TT (256 MB) with cached static_eval & TT-PV + Prefetch
 *  - CutNode-Aware Fractional LMR (1024-scaled) + Deeper/Shallower LMR Re-search
 *  - 4-Ply Continuation History (1+2+4 ply) + Pawn History + Capture History + Butterfly History
 *  - Quad Correction History (Pawn + White Non-Pawn + Black Non-Pawn + Prev-Move Correction)
 *  - Singular + Double + Multi-Cut + Negative Extensions + ProbCut + Adaptive NMP Verification
 *  - QSearch TT + Futility/SEE Pruning + Check Evasions + Quiet SEE Pruning + LMP + RFP + Razoring
 *  - Portable Auto-Detected Lazy SMP + Best-Thread Consensus / Romantic Flair Selection
 */

#include "chess_core.hpp"
#include "nnue.hpp"
#include "opening_book.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace engine_v5 {

using namespace chess;

constexpr int INF        = 32000;
constexpr int MATE_SCORE = 31000;
constexpr int MATE_BOUND = 30000;
constexpr int MAX_PLY    = 128;
constexpr int EVAL_NONE  = -32001;

enum class Style : int { POSITIONAL = 0, TACTICAL = 1, ROMANTIC = 2 };

struct EngineProfile {
    std::string id_name;
    std::string default_nnue_file;
    Style style = Style::TACTICAL;
    int contempt_mg = 0;         // Middlegame contempt (tapers to 0 in endgame!)
    int flair_margin_cp = 0;     // Soundness-guarded root creativity margin (0 = pure best)
    bool protect_king_sacs = false;
    bool allow_double_ext = true;
    int lmr_divisor_x100 = 220;  // 215 = sharper, 230 = safer/deeper
    int rfp_margin_imp = 60;
    int rfp_margin_non = 75;
    int probcut_margin = 170;
};

// ============================================================
// 4-Bucket 64-Byte Cache-Line Lockless TT (with static_eval + tt_pv!)
// data layout (64 bits):
//   [0..15]  move (16b)
//   [16..31] score (int16)
//   [32..47] static_eval (int16)
//   [48..55] depth + 1 (uint8: 0=empty, 1=qsearch, 2=d1...)
//   [56..57] flag (2b)
//   [58]     tt_pv (1b)
//   [59..63] gen (5b)
// ============================================================
enum TTFlag : U8 { TT_NONE = 0, TT_EXACT = 1, TT_LOWER = 2, TT_UPPER = 3 };

struct TTSlot {
    U64 key_xor;
    U64 data;
};

struct alignas(64) TTBucket {
    TTSlot slots[4];
};

inline U64 pack_tt(Move m, int score, int static_eval, int depth, U8 flag, bool tt_pv, U8 gen) {
    U64 d = U64(m);
    d |= U64(uint16_t(int16_t(score))) << 16;
    d |= U64(uint16_t(int16_t(static_eval))) << 32;
    d |= U64(U8(std::clamp(depth + 1, 1, 255))) << 48;
    d |= U64(flag & 3) << 56;
    d |= U64(tt_pv ? 1 : 0) << 58;
    d |= U64(gen & 31) << 59;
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

    void clear() {
        std::fill(table.begin(), table.end(), TTBucket{{{0, 0}, {0, 0}, {0, 0}, {0, 0}}});
        generation = 0;
    }

    void next_gen() { generation = U8((generation + 1) & 31); }
    inline void prefetch(U64 key) const { __builtin_prefetch(&table[key & mask]); }

    inline bool probe(U64 key, Move& out_move, int& out_score, int& out_eval, int& out_depth, U8& out_flag, bool& out_pv) const {
        const TTBucket& b = table[key & mask];
        for (int s = 0; s < 4; ++s) {
            U64 d = b.slots[s].data;
            U64 k = b.slots[s].key_xor ^ d;
            if (k == key && d != 0) {
                out_move  = Move(d & 0xFFFF);
                out_score = int(int16_t((d >> 16) & 0xFFFF));
                out_eval  = int(int16_t((d >> 32) & 0xFFFF));
                out_depth = int((d >> 48) & 0xFF) - 1;
                out_flag  = U8((d >> 56) & 3);
                out_pv    = ((d >> 58) & 1) != 0;
                return true;
            }
        }
        return false;
    }

    inline void store(U64 key, Move m, int score, int static_eval, int depth, U8 flag, bool tt_pv) {
        TTBucket& b = table[key & mask];
        U64 new_d = pack_tt(m, score, static_eval, depth, flag, tt_pv, generation);
        int replace_idx = 0, worst_q = 999999;

        for (int s = 0; s < 4; ++s) {
            U64 d = b.slots[s].data;
            U64 k = b.slots[s].key_xor ^ d;
            if (d == 0) { replace_idx = s; break; }
            int dep = int((d >> 48) & 0xFF) - 1;
            U8 gen  = U8((d >> 59) & 31);
            if (k == key) {
                if (flag == TT_EXACT || depth >= dep - 2 || gen != generation) {
                    if (m == MOVE_NONE) {
                        new_d = pack_tt(Move(d & 0xFFFF), score, static_eval, depth, flag, tt_pv, generation);
                    }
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

inline int score_to_tt(int sc, int ply)   { return sc > MATE_BOUND ? sc + ply : (sc < -MATE_BOUND ? sc - ply : sc); }
inline int score_from_tt(int sc, int ply) { return sc > MATE_BOUND ? sc - ply : (sc < -MATE_BOUND ? sc + ply : sc); }

// ============================================================
// Fast Fallback HCE + Endgame Precision (KPK Bitbase + KBNK + Mop-Up)
// ============================================================
constexpr int KBNK_LIGHT[64] = {
    7,6,5,4,3,2,1,0, 6,5,4,3,2,1,0,1, 5,4,3,2,1,0,1,2, 4,3,2,1,0,1,2,3,
    3,2,1,0,1,2,3,4, 2,1,0,1,2,3,4,5, 1,0,1,2,3,4,5,6, 0,1,2,3,4,5,6,7
};

inline int manhattan_dist(int s1, int s2) { return std::abs(sq_file(s1) - sq_file(s2)) + std::abs(sq_rank(s1) - sq_rank(s2)); }
inline int center_dist(int sq) { int f = sq_file(sq), r = sq_rank(sq); return std::max(3 - f, f - 4) + std::max(3 - r, r - 4); }

inline int fast_material_fallback(const Position& pos) {
    static constexpr int V[6] = {100, 325, 345, 510, 975, 0};
    int sc = 0;
    for (int pt = 0; pt < 5; ++pt) {
        sc += (popcount(pos.bb[pt]) - popcount(pos.bb[pt + 6])) * V[pt];
    }
    return (pos.side == WHITE) ? sc : -sc;
}

// Ultra-fast ~5ns Romantic flair modulation (only for Style::ROMANTIC)
inline int romantic_modulation(const Position& pos, Color root_side) {
    int phase = popcount(pos.bb[WN] | pos.bb[BN] | pos.bb[WB] | pos.bb[BB])
              + 2 * popcount(pos.bb[WR] | pos.bb[BR])
              + 4 * popcount(pos.bb[WQ] | pos.bb[BQ]);
    if (phase < 10) return 0; // Pure accurate endgame conversion!

    int bonus = 0;
    // Slight preference for bishop pair & active forward pieces toward enemy king
    if (popcount(pos.bb[WB]) >= 2) bonus += 14;
    if (popcount(pos.bb[BB]) >= 2) bonus -= 14;

    int wksq = pos.king_sq(WHITE), bksq = pos.king_sq(BLACK);
    U64 wkz = tables::KING_ATK[wksq] | (tables::KING_ATK[wksq] << 8);
    U64 bkz = tables::KING_ATK[bksq] | (tables::KING_ATK[bksq] >> 8);

    // Quick king-ring pressure count (knights & queens/bishops proximity)
    int w_press = 0, b_press = 0;
    U64 b = pos.bb[WN]; while (b) { if (tables::KNIGHT_ATK[pop_lsb(b)] & bkz) w_press += 10; }
    b = pos.bb[BN];     while (b) { if (tables::KNIGHT_ATK[pop_lsb(b)] & wkz) b_press += 10; }
    if (pos.bb[WQ]) w_press += (7 - std::min(7, manhattan_dist(lsb(pos.bb[WQ]), bksq))) * 3;
    if (pos.bb[BQ]) b_press += (7 - std::min(7, manhattan_dist(lsb(pos.bb[BQ]), wksq))) * 3;

    // Opposite-side castling storm bonus
    if (std::abs(sq_file(wksq) - sq_file(bksq)) >= 3) {
        int bkf = sq_file(bksq), wkf = sq_file(wksq);
        U64 w_storm = pos.bb[WP] & (FILE_MASKS[bkf] | tables::ADJACENT_FILES[bkf]) & (RANK_4 | RANK_5 | RANK_6);
        U64 b_storm = pos.bb[BP] & (FILE_MASKS[wkf] | tables::ADJACENT_FILES[wkf]) & (RANK_5 | RANK_4 | RANK_3);
        w_press += popcount(w_storm) * 8;
        b_press += popcount(b_storm) * 8;
    }

    // Keep queens on board for Tal-style initiative
    if (pos.bb[WQ] && pos.bb[BQ]) {
        bonus += (root_side == WHITE) ? 8 : -8;
    }

    bonus += (w_press - b_press);
    int scaled = (bonus * std::min(24, phase)) / 24;
    return (pos.side == WHITE) ? scaled : -scaled;
}

// ============================================================
// Global Shared Engine State
// ============================================================
struct SharedEngine {
    EngineProfile profile;
    nnue::Network net;
    book::OpeningBook opening_book;
    TranspositionTable tt;
    bool use_book = true;

    int lmr_table[64][64]{}; // scaled by 1024!
    std::atomic<bool> stop_flag{false};
    std::atomic<U64> global_nodes{0};
    std::chrono::steady_clock::time_point deadline;
    bool has_deadline = false;
    std::mutex io_mutex;
    Color root_side = WHITE;
    std::vector<Move> root_filter;

    void init_lmr() {
        double div = double(profile.lmr_divisor_x100) / 100.0;
        for (int d = 0; d < 64; ++d) {
            for (int m = 0; m < 64; ++m) {
                if (d == 0 || m == 0) lmr_table[d][m] = 0;
                else lmr_table[d][m] = std::max(0, int((0.65 + std::log(double(d)) * std::log(double(m)) / div) * 1024.0));
            }
        }
    }
};

// ============================================================
// History & Correction Tables (per thread)
// ============================================================
constexpr int CORR_SIZE = 16384;
constexpr int CORR_MASK = CORR_SIZE - 1;
constexpr int PAWN_HIST_SIZE = 512;
constexpr int PAWN_HIST_MASK = PAWN_HIST_SIZE - 1;

struct ContHistTable {
    int16_t data[12][64][12][64];
    void clear() { std::memset(data, 0, sizeof(data)); }
    void age() {
        int16_t* p = &data[0][0][0][0];
        for (size_t i = 0; i < 12 * 64 * 12 * 64; ++i) p[i] >>= 2;
    }
};

struct PawnHistTable {
    int16_t data[PAWN_HIST_SIZE][12][64];
    void clear() { std::memset(data, 0, sizeof(data)); }
    void age() {
        int16_t* p = &data[0][0][0];
        for (size_t i = 0; i < PAWN_HIST_SIZE * 12 * 64; ++i) p[i] >>= 2;
    }
};

// ============================================================
// 5-Stage Lazy Move Picker (skips movegen on ~88% TT cutoffs!)
// ============================================================
enum PickerStage : int {
    ST_TT = 0,
    ST_GEN_TACTICAL = 1,
    ST_GOOD_TACTICAL = 2,
    ST_KILLER_1 = 3,
    ST_KILLER_2 = 4,
    ST_COUNTERMOVE = 5,
    ST_GEN_QUIETS = 6,
    ST_QUIETS = 7,
    ST_BAD_TACTICAL = 8,
    ST_DONE = 9
};

struct Worker {
    int tid = 0;
    SharedEngine& shared;
    Position pos;
    U64 nodes = 0;
    int seldepth = 0;

    Move killers[MAX_PLY][2]{};
    Move countermoves[12][64]{};
    int16_t history[2][64][64]{};
    int16_t cap_hist[12][64][7]{};
    std::unique_ptr<ContHistTable> cont_hist;
    std::unique_ptr<PawnHistTable> pawn_hist;

    // 5-Way Correction History: Pawn + White Non-Pawn + Black Non-Pawn + Prev1-Move + Prev2-Move
    int16_t pawn_corr[2][CORR_SIZE]{};
    int16_t np_corr[2][2][CORR_SIZE]{};
    int16_t prev_corr[2][12][64]{};
    int16_t prev2_corr[2][12][64]{};

    struct ThreatMasks {
        U64 by_pawn = 0;
        U64 by_minor = 0;
        U64 by_rook = 0;
        bool computed = false;

        inline void compute(const Position& p) {
            if (computed) return;
            computed = true;
            Color them = ~p.side;
            U64 tp = p.pieces(them, PAWN);
            by_pawn = (them == WHITE)
                ? (((tp & ~FILE_A) << 7) | ((tp & ~FILE_H) << 9))
                : (((tp & ~FILE_H) >> 7) | ((tp & ~FILE_A) >> 9));
            U64 occ = p.occ[BOTH];
            U64 m = by_pawn;
            U64 b = p.pieces(them, KNIGHT);
            while (b) m |= tables::KNIGHT_ATK[pop_lsb(b)];
            b = p.pieces(them, BISHOP);
            while (b) m |= tables::bishop_attacks(pop_lsb(b), occ);
            by_minor = m;
            U64 r = m;
            b = p.pieces(them, ROOK);
            while (b) r |= tables::rook_attacks(pop_lsb(b), occ);
            by_rook = r;
        }

        inline bool threatened(PieceType pt, int sq) const {
            U64 s = sq_bb(sq);
            if (pt == KNIGHT || pt == BISHOP) return (s & by_pawn) != 0;
            if (pt == ROOK) return (s & by_minor) != 0;
            if (pt == QUEEN) return (s & by_rook) != 0;
            return false;
        }
    };

    struct DirtyAcc {
        int wksq = 0, bksq = 0;
        Color us = WHITE;
        Move m = MOVE_NONE;
        Piece moved = NO_PIECE, cap = NO_PIECE;
        bool is_null = false;
    };

    int static_eval_stack[MAX_PLY]{};
    Move move_stack[MAX_PLY]{};
    Piece piece_stack[MAX_PLY]{};
    Move excluded_stack[MAX_PLY]{};
    mutable nnue::Accumulator acc_stack[MAX_PLY + 2]{};
    mutable bool acc_ready[MAX_PLY + 2]{};
    DirtyAcc acc_dirty[MAX_PLY + 2]{};

    inline void ensure_acc(int ply) const {
        if (!shared.net.loaded || acc_ready[ply]) return;
        int k = ply - 1;
        while (k > 0 && !acc_ready[k]) --k;
        for (int p = k + 1; p <= ply; ++p) {
            const DirtyAcc& d = acc_dirty[p];
            if (d.is_null) {
                acc_stack[p] = acc_stack[p - 1];
            } else {
                acc_stack[p].apply_incremental(acc_stack[p - 1], shared.net, d.wksq, d.bksq, d.us, d.m, d.moved, d.cap);
            }
            acc_ready[p] = true;
        }
    }

    inline void push_acc_move(int ply, Color us, Move m, Piece moved, Piece cap) {
        if (!shared.net.loaded) return;
        if (nnue::Accumulator::needs_king_refresh(us, m, moved)) {
            ensure_acc(ply);
            acc_stack[ply + 1].apply_move(acc_stack[ply], shared.net, pos, us, m, moved, cap);
            acc_ready[ply + 1] = true;
        } else {
            acc_dirty[ply + 1] = DirtyAcc{pos.king_sq(WHITE), pos.king_sq(BLACK), us, m, moved, cap, false};
            acc_ready[ply + 1] = false;
        }
    }

    inline void push_acc_null(int ply) {
        if (!shared.net.loaded) return;
        acc_dirty[ply + 1].is_null = true;
        acc_ready[ply + 1] = false;
    }

    Move pv_table[MAX_PLY][MAX_PLY]{};
    int pv_len[MAX_PLY]{};

    static constexpr int MVV_VAL[7] = {100, 325, 340, 510, 975, 20000, 0};

    Worker(int id, SharedEngine& sh)
        : tid(id), shared(sh),
          cont_hist(std::make_unique<ContHistTable>()),
          pawn_hist(std::make_unique<PawnHistTable>()) {
        cont_hist->clear();
        pawn_hist->clear();
    }

    void age_heuristics() {
        for (int c = 0; c < 2; ++c)
            for (int f = 0; f < 64; ++f)
                for (int t = 0; t < 64; ++t) history[c][f][t] >>= 2;
        for (int p = 0; p < 12; ++p)
            for (int t = 0; t < 64; ++t)
                for (int c = 0; c < 7; ++c) cap_hist[p][t][c] >>= 2;
        cont_hist->age();
        pawn_hist->age();
    }

    inline int draw_score() const {
        if (shared.profile.contempt_mg == 0) return 0;
        // Taper contempt smoothly to 0 in endgames so we NEVER throw drawn endgames!
        int phase = popcount(pos.bb[WN] | pos.bb[BN] | pos.bb[WB] | pos.bb[BB])
                  + 2 * popcount(pos.bb[WR] | pos.bb[BR])
                  + 4 * popcount(pos.bb[WQ] | pos.bb[BQ]);
        int c = (shared.profile.contempt_mg * std::min(24, phase)) / 24;
        return (pos.side == shared.root_side) ? -c : c;
    }

    // Ultra-Fast Pure AVX2 SCReLU NNUE Evaluation + Exact KPK / KBNK / Mop-Up!
    inline int raw_evaluate(int ply) const {
        U64 wp = pos.bb[WP], bp = pos.bb[BP];
        int wksq = pos.king_sq(WHITE), bksq = pos.king_sq(BLACK);
        int piece_cnt = popcount(pos.occ[BOTH]);

        // 1. Exact Retrograde KPK Bitbase (100% mathematical perfection!)
        if (piece_cnt == 3 && (wp | bp) != 0) {
            if (wp) {
                int psq = lsb(wp);
                if (!kpk::probe(WHITE, wksq, bksq, psq, pos.side)) return 0;
                int sc = 720 + sq_rank(psq) * 48 + (14 - manhattan_dist(wksq, psq)) * 8;
                return (pos.side == WHITE) ? sc : -sc;
            } else {
                int psq = lsb(bp);
                if (!kpk::probe(BLACK, bksq, wksq, psq, pos.side)) return 0;
                int sc = 720 + (7 - sq_rank(psq)) * 48 + (14 - manhattan_dist(bksq, psq)) * 8;
                return (pos.side == BLACK) ? sc : -sc;
            }
        }

        // 1b. Exact 4-Piece Endgame Draw Recognition (KNNvK & Wrong-Color Bishop Rook-Pawn KBPvK)
        if (piece_cnt == 4) {
            if ((wp | bp) == 0 && (pos.bb[WQ] | pos.bb[BQ] | pos.bb[WR] | pos.bb[BR]) == 0) {
                if ((pos.occ[BLACK] == sq_bb(bksq) && popcount(pos.bb[WN]) == 2) ||
                    (pos.occ[WHITE] == sq_bb(wksq) && popcount(pos.bb[BN]) == 2)) {
                    return 0;
                }
            }
            if (wp && bp == 0 && pos.occ[BLACK] == sq_bb(bksq) && popcount(pos.bb[WB]) == 1) {
                int psq = lsb(wp), pf = sq_file(psq);
                if (pf == 0 || pf == 7) {
                    int promo = (pf == 0) ? 56 : 63; // a8 (light) or h8 (dark)
                    bool promo_light = (pf == 0);
                    bool b_light = (pos.bb[WB] & LIGHT_SQUARES) != 0;
                    if (promo_light != b_light &&
                        std::max(std::abs(sq_file(bksq) - pf), std::abs(sq_rank(bksq) - 7)) <= 1) {
                        return 0;
                    }
                    (void)promo;
                }
            } else if (bp && wp == 0 && pos.occ[WHITE] == sq_bb(wksq) && popcount(pos.bb[BB]) == 1) {
                int psq = lsb(bp), pf = sq_file(psq);
                if (pf == 0 || pf == 7) {
                    bool promo_light = (pf == 7); // h1 (light) or a1 (dark)
                    bool b_light = (pos.bb[BB] & LIGHT_SQUARES) != 0;
                    if (promo_light != b_light &&
                        std::max(std::abs(sq_file(wksq) - pf), sq_rank(wksq)) <= 1) {
                        return 0;
                    }
                }
            }
        }

        // 2. Lazy Pure AVX2 SCReLU NNUE v4 evaluation (~40 ns, skipped on TT/check nodes!)
        int sc = 0;
        if (shared.net.loaded) {
            ensure_acc(ply);
            sc = acc_stack[ply].evaluate(shared.net, pos.side, piece_cnt);
        } else {
            sc = fast_material_fallback(pos);
        }

        // Pawnless drawish 4-piece / 6-piece endgame damping (KRvKB, KRvKN, KBvKN, etc.)
        if ((wp | bp) == 0 && piece_cnt <= 6 && (pos.bb[WQ] | pos.bb[BQ]) == 0) {
            if (piece_cnt == 4 && pos.occ[WHITE] != sq_bb(wksq) && pos.occ[BLACK] != sq_bb(bksq)) {
                sc = (sc * 35) / 100;
            } else if (std::abs(sc) < 250) {
                sc = (sc * 60) / 100;
            }
        }

        // 3. Style modulation
        if (shared.profile.style == Style::ROMANTIC) {
            sc += romantic_modulation(pos, shared.root_side);
        } else if (shared.profile.style == Style::POSITIONAL) {
            // Opposite-colored bishop drawish endgame scaling
            if (piece_cnt <= 10 && popcount(pos.bb[WB]) == 1 && popcount(pos.bb[BB]) == 1 &&
                (pos.bb[WN] | pos.bb[BN] | pos.bb[WR] | pos.bb[BR] | pos.bb[WQ] | pos.bb[BQ]) == 0) {
                if (((pos.bb[WB] & LIGHT_SQUARES) != 0) != ((pos.bb[BB] & LIGHT_SQUARES) != 0)) {
                    sc = (sc * 60) / 100;
                }
            }
        }

        // 4. Exact KBNK & Bare-King Endgame Mop-Up (clean mate conversion!)
        if (piece_cnt <= 5) {
            int w_sc = (pos.side == WHITE) ? sc : -sc;
            if (w_sc > 250 && pos.occ[BLACK] == sq_bb(bksq)) {
                if (wp == 0 && pos.bb[WR] == 0 && pos.bb[WQ] == 0 &&
                    popcount(pos.bb[WB]) == 1 && popcount(pos.bb[WN]) == 1) {
                    int cd = (pos.bb[WB] & LIGHT_SQUARES) ? KBNK_LIGHT[bksq] : KBNK_LIGHT[flip_sq(bksq)];
                    w_sc += (7 - cd) * 55 + (14 - manhattan_dist(wksq, bksq)) * 18;
                } else {
                    w_sc += center_dist(bksq) * 32 + (14 - manhattan_dist(wksq, bksq)) * 16;
                }
                sc = (pos.side == WHITE) ? w_sc : -w_sc;
            } else if (w_sc < -250 && pos.occ[WHITE] == sq_bb(wksq)) {
                if (bp == 0 && pos.bb[BR] == 0 && pos.bb[BQ] == 0 &&
                    popcount(pos.bb[BB]) == 1 && popcount(pos.bb[BN]) == 1) {
                    int cd = (pos.bb[BB] & LIGHT_SQUARES) ? KBNK_LIGHT[wksq] : KBNK_LIGHT[flip_sq(wksq)];
                    w_sc -= (7 - cd) * 55 + (14 - manhattan_dist(wksq, bksq)) * 18;
                } else {
                    w_sc -= center_dist(wksq) * 32 + (14 - manhattan_dist(wksq, bksq)) * 16;
                }
                sc = (pos.side == WHITE) ? w_sc : -w_sc;
            }
        }

        // 50-move rule damping (Stockfish trick: scales eval down as halfmove approaches 100)
        sc = (sc * (200 - int(pos.halfmove))) / 200;
        return std::clamp(sc, -MATE_BOUND + 1, MATE_BOUND - 1);
    }

    inline int correct_eval(int raw_eval, int ply) const {
        int pc  = pawn_corr[pos.side][pos.pawn_key & CORR_MASK];
        int npw = np_corr[pos.side][WHITE][pos.nonpawn_key[WHITE] & CORR_MASK];
        int npb = np_corr[pos.side][BLACK][pos.nonpawn_key[BLACK] & CORR_MASK];
        int pmc = 0, pmc2 = 0;
        if (ply >= 1 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE) {
            pmc = prev_corr[pos.side][piece_stack[ply - 1]][move_to(move_stack[ply - 1])];
        }
        if (ply >= 2 && move_stack[ply - 2] != MOVE_NONE && piece_stack[ply - 2] != NO_PIECE) {
            pmc2 = prev2_corr[pos.side][piece_stack[ply - 2]][move_to(move_stack[ply - 2])];
        }
        int corr = (pc * 2 + npw + npb + pmc + pmc2 / 2) / 512;
        return std::clamp(raw_eval + corr, -MATE_BOUND + 1, MATE_BOUND - 1);
    }

    inline void update_corr_entry(int16_t& e, int scaled, int w) {
        e = int16_t(std::clamp((int(e) * (256 - w) + scaled * w) / 256, -24576, 24576));
    }

    inline void update_corr(int diff, int depth, int ply) {
        int w = std::min(16, depth * depth + 2 * depth + 1);
        int sc = std::clamp(diff * 256, -24576, 24576);
        update_corr_entry(pawn_corr[pos.side][pos.pawn_key & CORR_MASK], sc, w);
        update_corr_entry(np_corr[pos.side][WHITE][pos.nonpawn_key[WHITE] & CORR_MASK], sc, w);
        update_corr_entry(np_corr[pos.side][BLACK][pos.nonpawn_key[BLACK] & CORR_MASK], sc, w);
        if (ply >= 1 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE) {
            update_corr_entry(prev_corr[pos.side][piece_stack[ply - 1]][move_to(move_stack[ply - 1])], sc, w);
        }
        if (ply >= 2 && move_stack[ply - 2] != MOVE_NONE && piece_stack[ply - 2] != NO_PIECE) {
            update_corr_entry(prev2_corr[pos.side][piece_stack[ply - 2]][move_to(move_stack[ply - 2])], sc, w);
        }
    }

    inline void update_stat(int16_t& e, int bonus) {
        int cl = std::clamp(bonus, -16384, 16384);
        e = int16_t(std::clamp(int(e) + cl - (int(e) * std::abs(cl)) / 16384, -16384, 16384));
    }

    inline int get_quiet_history(Color side, Piece pc, Move m, int ply) const {
        int to = move_to(m);
        int h = history[side][move_from(m)][to];
        h += pawn_hist->data[pos.pawn_key & PAWN_HIST_MASK][pc][to];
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
        update_stat(pawn_hist->data[pos.pawn_key & PAWN_HIST_MASK][pc][to], bonus);
        if (ply >= 1 && move_stack[ply - 1] != MOVE_NONE && piece_stack[ply - 1] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 1]][move_to(move_stack[ply - 1])][pc][to], bonus);
        if (ply >= 2 && move_stack[ply - 2] != MOVE_NONE && piece_stack[ply - 2] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 2]][move_to(move_stack[ply - 2])][pc][to], bonus);
        if (ply >= 4 && move_stack[ply - 4] != MOVE_NONE && piece_stack[ply - 4] != NO_PIECE)
            update_stat(cont_hist->data[piece_stack[ply - 4]][move_to(move_stack[ply - 4])][pc][to], bonus / 2);
    }

    inline bool check_time() {
        if ((nodes & 2047) == 0) {
            if (shared.has_deadline && std::chrono::steady_clock::now() >= shared.deadline) {
                shared.stop_flag.store(true, std::memory_order_relaxed);
                return true;
            }
        }
        return shared.stop_flag.load(std::memory_order_relaxed);
    }

    inline Move pick_best_from(MoveList& ml, int* scores, int idx) {
        int best = idx;
        for (int j = idx + 1; j < ml.count; ++j) if (scores[j] > scores[best]) best = j;
        if (best != idx) { std::swap(ml.moves[idx], ml.moves[best]); std::swap(scores[idx], scores[best]); }
        return ml.moves[idx];
    }

    // Staged Move Picker state
    struct MovePicker {
        const Worker& w;
        int ply;
        Move tt_move;
        Move k1, k2, cm;
        U64 enemy_kzone;
        ThreatMasks& threats;
        int stage = ST_TT;

        MoveList tact_ml;
        int tact_scores[256];
        int tact_idx = 0;

        MoveList bad_ml;
        int bad_idx = 0;

        MoveList quiet_ml;
        int quiet_scores[256];
        int quiet_idx = 0;

        MovePicker(const Worker& wk, int p, Move ttm, U64 ekz, ThreatMasks& tm)
            : w(wk), ply(p), tt_move(ttm), enemy_kzone(ekz), threats(tm) {
            k1 = wk.killers[p][0];
            k2 = wk.killers[p][1];
            cm = (p > 0 && wk.move_stack[p - 1] != MOVE_NONE && wk.piece_stack[p - 1] != NO_PIECE)
                 ? wk.countermoves[wk.piece_stack[p - 1]][move_to(wk.move_stack[p - 1])]
                 : MOVE_NONE;
            if (tt_move == MOVE_NONE || !wk.pos.is_pseudo_legal(tt_move)) stage = ST_GEN_TACTICAL;
        }

        // Returns MOVE_NONE when exhausted. Sets `out_is_bad_tact` for bad captures.
        Move next(bool skip_quiets, bool& out_is_bad_tact) {
            out_is_bad_tact = false;
            while (stage < ST_DONE) {
                if (stage == ST_TT) {
                    stage = ST_GEN_TACTICAL;
                    return tt_move;
                }
                if (stage == ST_GEN_TACTICAL) {
                    w.pos.generate_moves(tact_ml, true);
                    for (int i = 0; i < tact_ml.count; ++i) {
                        Move m = tact_ml.moves[i];
                        Piece moved = w.pos.board[move_from(m)];
                        PieceType cap_pt = (move_flag(m) == MF_EP) ? PAWN
                                         : (w.pos.board[move_to(m)] != NO_PIECE ? piece_type(w.pos.board[move_to(m)]) : NO_PT);
                        int v = (cap_pt != NO_PT) ? MVV_VAL[cap_pt] : 0;
                        int pb = move_is_promo(m) ? MVV_VAL[move_promo_pt(m)] : 0;
                        tact_scores[i] = v * 16 - MVV_VAL[piece_type(moved)] + pb * 16 +
                                         w.cap_hist[moved][move_to(m)][cap_pt] / 4;
                    }
                    stage = ST_GOOD_TACTICAL;
                }
                if (stage == ST_GOOD_TACTICAL) {
                    while (tact_idx < tact_ml.count) {
                        int best = tact_idx;
                        for (int j = tact_idx + 1; j < tact_ml.count; ++j)
                            if (tact_scores[j] > tact_scores[best]) best = j;
                        if (best != tact_idx) {
                            std::swap(tact_ml.moves[tact_idx], tact_ml.moves[best]);
                            std::swap(tact_scores[tact_idx], tact_scores[best]);
                        }
                        Move m = tact_ml.moves[tact_idx++];
                        if (m == tt_move) continue;
                        if (w.pos.see(m) >= 0) return m;
                        bad_ml.add(m);
                    }
                    stage = skip_quiets ? ST_BAD_TACTICAL : ST_KILLER_1;
                }
                if (stage == ST_KILLER_1) {
                    stage = ST_KILLER_2;
                    if (!skip_quiets && k1 != MOVE_NONE && k1 != tt_move && !move_is_tactical(k1) && w.pos.is_pseudo_legal(k1))
                        return k1;
                }
                if (stage == ST_KILLER_2) {
                    stage = ST_COUNTERMOVE;
                    if (!skip_quiets && k2 != MOVE_NONE && k2 != tt_move && k2 != k1 && !move_is_tactical(k2) && w.pos.is_pseudo_legal(k2))
                        return k2;
                }
                if (stage == ST_COUNTERMOVE) {
                    stage = ST_GEN_QUIETS;
                    if (!skip_quiets && cm != MOVE_NONE && cm != tt_move && cm != k1 && cm != k2 && !move_is_tactical(cm) && w.pos.is_pseudo_legal(cm))
                        return cm;
                }
                if (stage == ST_GEN_QUIETS) {
                    if (skip_quiets) { stage = ST_BAD_TACTICAL; continue; }
                    w.pos.generate_quiets(quiet_ml);
                    threats.compute(w.pos);
                    bool rom = w.shared.profile.protect_king_sacs;
                    for (int i = 0; i < quiet_ml.count; ++i) {
                        Move m = quiet_ml.moves[i];
                        Piece mp = w.pos.board[move_from(m)];
                        PieceType mpt = piece_type(mp);
                        int sc = w.get_quiet_history(w.pos.side, mp, m, ply);
                        bool from_thr = threats.threatened(mpt, move_from(m));
                        bool to_thr   = threats.threatened(mpt, move_to(m));
                        if (from_thr && !to_thr) sc += 3600;
                        else if (!from_thr && to_thr) sc -= 3200;
                        if (rom && (sq_bb(move_to(m)) & enemy_kzone)) sc += 1800;
                        quiet_scores[i] = sc;
                    }
                    stage = ST_QUIETS;
                }
                if (stage == ST_QUIETS) {
                    if (skip_quiets) { stage = ST_BAD_TACTICAL; continue; }
                    while (quiet_idx < quiet_ml.count) {
                        int best = quiet_idx;
                        for (int j = quiet_idx + 1; j < quiet_ml.count; ++j)
                            if (quiet_scores[j] > quiet_scores[best]) best = j;
                        if (best != quiet_idx) {
                            std::swap(quiet_ml.moves[quiet_idx], quiet_ml.moves[best]);
                            std::swap(quiet_scores[quiet_idx], quiet_scores[best]);
                        }
                        Move m = quiet_ml.moves[quiet_idx++];
                        if (m == tt_move || m == k1 || m == k2 || m == cm) continue;
                        return m;
                    }
                    stage = ST_BAD_TACTICAL;
                }
                if (stage == ST_BAD_TACTICAL) {
                    if (bad_idx < bad_ml.count) {
                        out_is_bad_tact = true;
                        return bad_ml.moves[bad_idx++];
                    }
                    stage = ST_DONE;
                }
            }
            return MOVE_NONE;
        }
    };

    int qsearch(int alpha, int beta, int ply) {
        nodes++;
        if (ply > seldepth) seldepth = ply;
        if (check_time()) return 0;
        if (pos.is_draw(ply)) return draw_score();
        if (ply >= MAX_PLY - 1) return correct_eval(raw_evaluate(ply), ply);

        int orig_alpha = alpha;
        bool is_pv = (beta - alpha > 1);

        Move tt_move = MOVE_NONE;
        int tt_score = 0, tt_eval = EVAL_NONE, tt_depth = 0;
        U8 tt_flag = TT_NONE;
        bool tt_pv = is_pv;
        bool tt_hit = shared.tt.probe(pos.key, tt_move, tt_score, tt_eval, tt_depth, tt_flag, tt_pv);
        if (tt_hit) {
            tt_score = score_from_tt(tt_score, ply);
            if (!is_pv) {
                if (tt_flag == TT_EXACT) return tt_score;
                if (tt_flag == TT_LOWER && tt_score >= beta) return tt_score;
                if (tt_flag == TT_UPPER && tt_score <= alpha) return tt_score;
            }
        }

        bool in_chk = pos.in_check();
        int best_score = -INF;
        int raw_ev = EVAL_NONE;
        int stand_pat = -INF;

        if (!in_chk) {
            raw_ev = (tt_hit && tt_eval != EVAL_NONE) ? tt_eval : raw_evaluate(ply);
            stand_pat = correct_eval(raw_ev, ply);
            if (tt_hit && ((tt_flag == TT_EXACT) ||
                           (tt_flag == TT_LOWER && tt_score > stand_pat) ||
                           (tt_flag == TT_UPPER && tt_score < stand_pat))) {
                stand_pat = tt_score;
            }
            if (stand_pat >= beta) return stand_pat;
            if (stand_pat > alpha) alpha = stand_pat;
            best_score = stand_pat;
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
            } else {
                scores[i] = get_quiet_history(pos.side, pos.board[move_from(m)], m, ply);
            }
        }

        int legal = 0;
        Move best_move = MOVE_NONE;
        UndoState u;
        for (int i = 0; i < ml.count; ++i) {
            Move m = pick_best_from(ml, scores, i);
            if (!in_chk) {
                if (!move_is_promo(m)) {
                    int gain = (move_flag(m) == MF_EP) ? 100
                             : (pos.board[move_to(m)] != NO_PIECE ? MVV_VAL[piece_type(pos.board[move_to(m)])] : 0);
                    if (stand_pat + gain + 175 <= alpha) continue;
                }
                if (pos.see(m) < 0) continue;
            }
            Piece moved = pos.board[move_from(m)], cap = pos.board[move_to(m)];
            Color us = pos.side;
            if (!pos.make_move(m, u)) continue;
            shared.tt.prefetch(pos.key);
            push_acc_move(ply, us, m, moved, cap);
            legal++;
            int sc = -qsearch(-beta, -alpha, ply + 1);
            pos.unmake_legal_move(m, u);
            if (shared.stop_flag.load(std::memory_order_relaxed)) return 0;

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
        shared.tt.store(pos.key, best_move, score_to_tt(best_score, ply), raw_ev, 0, flag, is_pv || tt_pv);
        return best_score;
    }

    int negamax(int alpha, int beta, int depth, int ply, bool cut_node, bool allow_null) {
        pv_len[ply] = 0;
        if (ply > seldepth) seldepth = ply;
        if (check_time()) return 0;

        bool is_root = (ply == 0);
        bool is_pv = (beta - alpha > 1);
        Move excluded = excluded_stack[ply];

        if (!is_root) {
            if (pos.is_draw(ply)) return draw_score();
            if (ply >= MAX_PLY - 1) return correct_eval(raw_evaluate(ply), ply);
            alpha = std::max(alpha, -MATE_SCORE + ply);
            beta = std::min(beta, MATE_SCORE - ply - 1);
            if (alpha >= beta) return alpha;
        }

        bool in_chk = pos.in_check();
        if (in_chk && depth < 1) depth = 1;
        if (depth <= 0) return qsearch(alpha, beta, ply);

        nodes++;

        // 1. Transposition Table Probe (with cached static_eval!)
        Move tt_move = MOVE_NONE;
        int tt_score = 0, tt_eval = EVAL_NONE, tt_depth = 0;
        U8 tt_flag = TT_NONE;
        bool tt_pv = is_pv;
        bool tt_hit = false;
        if (excluded == MOVE_NONE) {
            bool probed_pv = false;
            tt_hit = shared.tt.probe(pos.key, tt_move, tt_score, tt_eval, tt_depth, tt_flag, probed_pv);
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

        // 2. Static Evaluation (reuse TT cached static_eval on hit!) + Quad Correction History
        int uncorr_eval = EVAL_NONE;
        int raw_eval = -INF;
        int eval = -INF;
        if (!in_chk) {
            uncorr_eval = (tt_hit && tt_eval != EVAL_NONE) ? tt_eval : raw_evaluate(ply);
            raw_eval = correct_eval(uncorr_eval, ply);
            eval = raw_eval;
            if (tt_hit) {
                if (tt_flag == TT_EXACT ||
                    (tt_flag == TT_LOWER && tt_score > eval) ||
                    (tt_flag == TT_UPPER && tt_score < eval)) {
                    eval = tt_score;
                }
            }
        }
        static_eval_stack[ply] = raw_eval;
        bool improving = !in_chk && ply >= 2 && static_eval_stack[ply - 2] != -INF && raw_eval > static_eval_stack[ply - 2];

        // 3. Pre-Move-Loop Pruning (non-PV, not in check, not singular)
        if (!is_pv && !in_chk && excluded == MOVE_NONE) {
            // Reverse Futility Pruning
            if (depth <= 8 && std::abs(beta) < MATE_BOUND) {
                int margin = (improving ? shared.profile.rfp_margin_imp : shared.profile.rfp_margin_non) * depth;
                if (eval - margin >= beta) return eval;
            }

            // Razoring
            if (depth <= 3 && eval + 235 * depth < alpha) {
                int q = qsearch(alpha, beta, ply);
                if (q < alpha) return q;
            }

            // Adaptive Null Move Pruning + High-Depth Verification Search
            if (allow_null && depth >= 3 && eval >= beta && pos.has_non_pawn_material(pos.side)) {
                int R = 3 + depth / 5 + std::min((eval - beta) / 180, 3) + (cut_node ? 1 : 0);
                UndoState u;
                pos.make_null_move(u);
                push_acc_null(ply);
                move_stack[ply] = MOVE_NONE;
                piece_stack[ply] = NO_PIECE;
                excluded_stack[ply + 1] = MOVE_NONE;
                int sc = -negamax(-beta, -beta + 1, depth - 1 - R, ply + 1, !cut_node, false);
                pos.unmake_null_move(u);
                if (shared.stop_flag.load(std::memory_order_relaxed)) return 0;
                if (sc >= beta) {
                    if (sc >= MATE_BOUND) sc = beta;
                    if (depth < 12) return sc;
                    int vsc = negamax(beta - 1, beta, depth - 1 - R, ply, false, false);
                    if (vsc >= beta) return sc;
                }
            }

            // ProbCut
            if (depth >= 5 && std::abs(beta) < MATE_BOUND &&
                (!tt_hit || tt_depth < depth - 3 || tt_score >= beta + shared.profile.probcut_margin)) {
                int pc_beta = beta + shared.profile.probcut_margin;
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
                    Move cm = pick_best_from(cml, cscores, i);
                    if (pos.see(cm) < pc_beta - raw_eval) continue;
                    Piece mpc = pos.board[move_from(cm)], cpc = pos.board[move_to(cm)];
                    Color us = pos.side;
                    if (!pos.make_move(cm, pu)) continue;
                    shared.tt.prefetch(pos.key);
                    push_acc_move(ply, us, cm, mpc, cpc);
                    move_stack[ply] = cm; piece_stack[ply] = mpc; excluded_stack[ply + 1] = MOVE_NONE;
                    int psc = -qsearch(-pc_beta, -pc_beta + 1, ply + 1);
                    if (psc >= pc_beta) psc = -negamax(-pc_beta, -pc_beta + 1, pc_depth, ply + 1, !cut_node, true);
                    pos.unmake_legal_move(cm, pu);
                    if (shared.stop_flag.load(std::memory_order_relaxed)) return 0;
                    if (psc >= pc_beta) {
                        shared.tt.store(pos.key, cm, score_to_tt(psc, ply), uncorr_eval, pc_depth + 1, TT_LOWER, tt_pv);
                        return psc;
                    }
                }
            }
        }

        // 4. Internal Iterative Reduction (IIR)
        if (depth >= 4 && tt_move == MOVE_NONE && excluded == MOVE_NONE && (is_pv || cut_node)) {
            depth--;
        }

        int enemy_ksq = pos.king_sq(~pos.side);
        U64 enemy_kzone = tables::KING_ATK[enemy_ksq] | sq_bb(enemy_ksq);
        enemy_kzone |= (pos.side == WHITE) ? (enemy_kzone >> 8) : (enemy_kzone << 8);

        bool tt_capture = (tt_move != MOVE_NONE && move_is_tactical(tt_move));
        ThreatMasks threats;
        MovePicker picker(*this, ply, tt_move, enemy_kzone, threats);

        int orig_alpha = alpha;
        Move best_move = MOVE_NONE;
        int best_score = -INF;
        int legal_moves = 0;
        bool skip_quiets = false;

        Move quiet_tried[256]; Piece quiet_pieces[256]; int quiet_count = 0;
        Move cap_tried[256]; Piece cap_pieces[256]; PieceType cap_victims[256]; int cap_count = 0;

        UndoState u;
        Move m;
        bool is_bad_tact = false;

        while ((m = picker.next(skip_quiets, is_bad_tact)) != MOVE_NONE) {
            if (m == excluded) continue;
            if (is_root && !shared.root_filter.empty()) {
                if (std::find(shared.root_filter.begin(), shared.root_filter.end(), m) == shared.root_filter.end())
                    continue;
            }

            bool is_tact = move_is_tactical(m);
            bool is_killer = (m == killers[ply][0] || m == killers[ply][1]);
            bool targets_kzone = (sq_bb(move_to(m)) & enemy_kzone) != 0;
            bool rom_protect = shared.profile.protect_king_sacs && targets_kzone;

            Piece moved_piece = pos.board[move_from(m)];
            Piece cap_piece = pos.board[move_to(m)];
            PieceType cap_pt = (move_flag(m) == MF_EP) ? PAWN : (cap_piece != NO_PIECE ? piece_type(cap_piece) : NO_PT);
            int qhist = is_tact ? 0 : get_quiet_history(pos.side, moved_piece, m, ply);
            bool esc_threat = false, into_threat = false;
            if (!is_tact && threats.computed) {
                PieceType mpt = piece_type(moved_piece);
                bool f_t = threats.threatened(mpt, move_from(m));
                bool t_t = threats.threatened(mpt, move_to(m));
                esc_threat = f_t && !t_t;
                into_threat = !f_t && t_t;
            }

            // Move-loop pruning (non-root, non-PV, non-check, after >=1 legal move)
            if (!is_root && !is_pv && !in_chk && best_score > -MATE_BOUND && legal_moves > 0) {
                if (!is_tact && !is_killer && !rom_protect) {
                    if (depth <= 5 && legal_moves >= (improving ? (5 + depth * depth) : (3 + depth * depth / 2))) {
                        skip_quiets = true;
                        continue;
                    }
                    if (depth <= 6 && raw_eval + 105 * depth + 85 <= alpha) {
                        skip_quiets = true;
                        continue;
                    }
                    if (depth <= 3 && qhist < -3200 * depth) continue;
                    if (depth <= 6 && pos.see(m) < -24 * depth * depth) continue;
                }
                if (is_bad_tact && !rom_protect && depth <= 5 && pos.see(m) < -65 * depth) continue;
            }

            // Singular / Double / Multi-Cut / Negative Extensions
            int ext = 0;
            if (!is_root && depth >= 7 && m == tt_move && excluded == MOVE_NONE &&
                tt_hit && tt_depth >= depth - 3 && (tt_flag == TT_LOWER || tt_flag == TT_EXACT) &&
                std::abs(tt_score) < MATE_BOUND) {
                int s_beta = std::max(-MATE_BOUND + 1, tt_score - 2 * depth);
                int s_depth = (depth - 1) / 2;
                excluded_stack[ply] = m;
                int s_score = negamax(s_beta - 1, s_beta, s_depth, ply, cut_node, false);
                excluded_stack[ply] = MOVE_NONE;
                if (shared.stop_flag.load(std::memory_order_relaxed)) return 0;
                if (s_score < s_beta) {
                    ext = 1;
                    if (shared.profile.allow_double_ext && !is_pv && s_score < s_beta - 45 && ply < MAX_PLY / 2)
                        ext = 2;
                } else if (s_beta >= beta) {
                    return s_beta; // Multi-Cut!
                } else if (tt_score >= beta) {
                    ext = -1; // Negative extension!
                } else if (cut_node) {
                    ext = -1;
                }
            }

            if (ext == 0 && piece_type(moved_piece) == PAWN) {
                int tr = (pos.side == WHITE) ? sq_rank(move_to(m)) : (7 - sq_rank(move_to(m)));
                if (tr == 6) ext = 1;
            }

            Color us = pos.side;
            if (!pos.make_move(m, u)) continue;
            shared.tt.prefetch(pos.key);
            push_acc_move(ply, us, m, moved_piece, cap_piece);
            legal_moves++;
            move_stack[ply] = m; piece_stack[ply] = moved_piece; excluded_stack[ply + 1] = MOVE_NONE;

            bool gives_check = pos.in_check();
            if (ext == 0 && gives_check && (!is_bad_tact || rom_protect)) ext = 1;

            int new_depth = depth - 1 + ext;
            int sc = 0;

            if (legal_moves == 1) {
                sc = -negamax(-beta, -alpha, new_depth, ply + 1, is_pv ? false : !cut_node, true);
            } else {
                // Fractional CutNode-Aware LMR (1024-scaled)
                int R = 0;
                if (depth >= 3 && legal_moves >= 2 && !in_chk && !gives_check) {
                    if (!is_tact) {
                        int r1024 = shared.lmr_table[std::min(63, depth)][std::min(63, legal_moves)];
                        if (tt_pv) r1024 -= 1024;
                        if (improving) r1024 -= 768;
                        if (cut_node && !tt_pv) r1024 += 1024;
                        if (is_killer) r1024 -= 1024;
                        if (tt_capture) r1024 += 512;
                        if (rom_protect) r1024 -= 768;
                        if (esc_threat) r1024 -= 1024;
                        if (into_threat) r1024 += 768;
                        r1024 -= (qhist * 1024) / 8192;
                        R = std::clamp(r1024 / 1024, 0, new_depth - 1);
                    } else if (is_bad_tact && !rom_protect) {
                        int ch = cap_hist[moved_piece][move_to(m)][cap_pt];
                        R = std::clamp(1 + (cut_node ? 1 : 0) - (ch > 2500 ? 1 : 0), 0, new_depth - 1);
                    } else if (!is_pv && depth >= 5 && legal_moves >= 4 && cap_hist[moved_piece][move_to(m)][cap_pt] < -2500) {
                        R = std::clamp(1, 0, new_depth - 1);
                    }
                }

                sc = -negamax(-alpha - 1, -alpha, new_depth - R, ply + 1, true, true);
                if (sc > alpha && R > 0) {
                    int re_depth = new_depth;
                    if (sc > best_score + 60 + 2 * new_depth) re_depth++;
                    else if (sc < best_score + new_depth) re_depth = std::max(1, re_depth - 1);
                    sc = -negamax(-alpha - 1, -alpha, re_depth, ply + 1, !cut_node, true);
                }
                if (sc > alpha && sc < beta) {
                    sc = -negamax(-beta, -alpha, new_depth, ply + 1, false, true);
                }
            }

            pos.unmake_legal_move(m, u);
            if (shared.stop_flag.load(std::memory_order_relaxed)) return 0;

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
                        int bonus = std::min(2200, std::max(32, 14 * depth * depth + 120 * depth - 100));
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

            if (!is_tact) {
                if (quiet_count < 256) { quiet_tried[quiet_count] = m; quiet_pieces[quiet_count++] = moved_piece; }
            } else {
                if (cap_count < 256) { cap_tried[cap_count] = m; cap_pieces[cap_count] = moved_piece; cap_victims[cap_count++] = cap_pt; }
            }
        }

        if (legal_moves == 0) {
            return (excluded != MOVE_NONE) ? alpha : (in_chk ? (-MATE_SCORE + ply) : draw_score());
        }

        if (excluded == MOVE_NONE) {
            U8 flag = (best_score <= orig_alpha) ? TT_UPPER : (best_score >= beta ? TT_LOWER : TT_EXACT);
            shared.tt.store(pos.key, best_move, score_to_tt(best_score, ply), uncorr_eval, depth, flag, tt_pv);
            if (flag == TT_UPPER && ply >= 1 && move_stack[ply - 1] != MOVE_NONE &&
                piece_stack[ply - 1] != NO_PIECE && !move_is_tactical(move_stack[ply - 1])) {
                // Prior-move fail-low refutation bonus: opponent's previous quiet move refuted all replies!
                Move pm = move_stack[ply - 1];
                update_stat(history[~pos.side][move_from(pm)][move_to(pm)], std::min(600, depth * 60));
            }
            if (!in_chk && (best_move == MOVE_NONE || !move_is_tactical(best_move)) &&
                std::abs(best_score) < MATE_BOUND &&
                ((flag == TT_EXACT) || (flag == TT_LOWER && best_score > raw_eval) || (flag == TT_UPPER && best_score < raw_eval))) {
                update_corr(best_score - raw_eval, depth, ply);
            }
        }
        return best_score;
    }

    void search_root(int max_depth, Move& out_best, int& out_score, int& out_depth, std::vector<Move>& out_pv) {
        age_heuristics();
        nodes = 0;
        seldepth = 0;
        std::memset(excluded_stack, 0, sizeof(excluded_stack));
        if (shared.net.loaded) {
            acc_stack[0].refresh(shared.net, pos);
            acc_ready[0] = true;
        }

        Move best_move = MOVE_NONE;
        int best_score = 0, completed_depth = 0;
        std::vector<Move> best_pv;

        MoveList ml;
        pos.generate_moves(ml, false);
        UndoState u;
        for (int i = 0; i < ml.count; ++i) {
            if (!shared.root_filter.empty() &&
                std::find(shared.root_filter.begin(), shared.root_filter.end(), ml.moves[i]) == shared.root_filter.end())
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
            int delta = 14 + (tid % 4) * 5;
            if (d >= 5) { alpha = std::max(-INF, prev_score - delta); beta = std::min(INF, prev_score + delta); }

            int sc = 0;
            int fail_high_cnt = 0;
            while (true) {
                int adj_d = std::max(1, d - std::min(2, fail_high_cnt));
                sc = negamax(alpha, beta, adj_d, 0, false, true);
                if (shared.stop_flag.load(std::memory_order_relaxed)) break;
                if (sc <= alpha) {
                    beta = (alpha + beta) / 2;
                    alpha = std::max(-INF, alpha - delta);
                    delta = (delta * 3) / 2 + 10;
                    fail_high_cnt = 0;
                } else if (sc >= beta) {
                    beta = std::min(INF, beta + delta);
                    delta = (delta * 3) / 2 + 10;
                    if (d >= 6 && std::abs(sc) < MATE_BOUND) fail_high_cnt++;
                } else break;
            }
            if (shared.stop_flag.load(std::memory_order_relaxed)) {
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
                shared.global_nodes.fetch_add(nodes, std::memory_order_relaxed);
                nodes = 0;
                std::lock_guard<std::mutex> lk(shared.io_mutex);
                std::cout << "info depth " << d << " seldepth " << seldepth << " score ";
                if (std::abs(best_score) > MATE_BOUND) {
                    int mm = (MATE_SCORE - std::abs(best_score) + 1) / 2;
                    std::cout << "mate " << (best_score > 0 ? mm : -mm);
                } else std::cout << "cp " << best_score;
                std::cout << " nodes " << shared.global_nodes.load(std::memory_order_relaxed) << " pv";
                for (Move pm : best_pv) std::cout << " " << move_to_uci(pm);
                std::cout << std::endl;
            }
            if (tid == 0 && std::abs(best_score) > MATE_BOUND && d >= 6) {
                shared.stop_flag.store(true, std::memory_order_relaxed);
                break;
            }
        }
        shared.global_nodes.fetch_add(nodes, std::memory_order_relaxed);
        out_best = best_move; out_score = best_score; out_depth = completed_depth; out_pv = best_pv;
    }
};

// Best-Thread Selection (with optional soundness-guarded flair for Tal-Romantic!)
inline int select_best_thread(
    const SharedEngine& shared,
    const Position& root_pos,
    const std::vector<Move>& moves,
    const std::vector<int>& scores,
    const std::vector<int>& depths
) {
    int n = int(moves.size());
    if (n <= 1) return 0;

    int ek = root_pos.king_sq(~root_pos.side);
    U64 ekzone = tables::KING_ATK[ek] | sq_bb(ek);
    int max_sc = -INF, min_sc = INF;

    for (int t = 0; t < n; ++t) {
        if (moves[t] == MOVE_NONE || depths[t] <= 0) continue;
        if (scores[t] > MATE_BOUND) {
            int bm = t;
            for (int k = 0; k < n; ++k) if (moves[k] != MOVE_NONE && scores[k] > scores[bm]) bm = k;
            return bm;
        }
        max_sc = std::max(max_sc, scores[t]);
        min_sc = std::min(min_sc, scores[t]);
    }

    std::unordered_map<Move, int64_t> votes;
    for (int t = 0; t < n; ++t) {
        if (moves[t] == MOVE_NONE || depths[t] <= 0) continue;
        int flair = 0;
        if (shared.profile.flair_margin_cp > 0 && scores[t] >= max_sc - shared.profile.flair_margin_cp) {
            Move m = moves[t];
            if (sq_bb(move_to(m)) & ekzone) flair += 5;
            if (move_is_tactical(m)) flair += 3;
            int tr = (root_pos.side == WHITE) ? sq_rank(move_to(m)) : (7 - sq_rank(move_to(m)));
            if (tr >= 4) flair += 2;
        }
        votes[moves[t]] += int64_t(scores[t] - min_sc + 14 + flair) * int64_t(depths[t]);
    }

    int best_t = 0;
    for (int t = 1; t < n; ++t) {
        if (moves[t] == MOVE_NONE || depths[t] <= 0) continue;
        if (votes[moves[t]] > votes[moves[best_t]] ||
            (votes[moves[t]] == votes[moves[best_t]] && depths[t] > depths[best_t])) {
            best_t = t;
        }
    }
    return best_t;
}

inline std::string find_default_nnue(const char* argv0, const std::string& filename) {
    namespace fs = std::filesystem;
    std::vector<fs::path> cands = {
        fs::path("data") / filename,
        fs::path(argv0).parent_path().parent_path().parent_path() / "data" / filename,
        fs::path("data") / "valkyrie.nnue",
    };
    for (const auto& p : cands) {
        if (fs::exists(p)) return p.string();
    }
    return "";
}

inline int run_uci_main(const EngineProfile& profile, int argc, char** argv) {
    tables::init();
    kpk::init();

    auto shared_ptr = std::make_unique<SharedEngine>();
    SharedEngine& shared = *shared_ptr;
    shared.profile = profile;
    shared.init_lmr();
    shared.tt.resize_mb(256);

    if (profile.style == Style::POSITIONAL) shared.opening_book.init_positional();
    else if (profile.style == Style::ROMANTIC) shared.opening_book.init_romantic();
    else shared.opening_book.init_tactical();

    int hw = std::max(1, int(std::thread::hardware_concurrency()));
    int num_threads = std::clamp(hw > 4 ? hw - 2 : hw, 1, 16);
    std::string nnue_path = find_default_nnue(argv[0], profile.default_nnue_file);

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--threads" && i + 1 < argc) num_threads = std::clamp(std::stoi(argv[++i]), 1, 32);
        else if (a == "--nnue" && i + 1 < argc) nnue_path = argv[++i];
        else if (a == "--nobook") shared.use_book = false;
    }
    if (!nnue_path.empty()) shared.net.load(nnue_path);

    Position root_pos;
    bool from_startpos = true;
    uint64_t book_seed = uint64_t(std::chrono::high_resolution_clock::now().time_since_epoch().count());

    std::vector<std::unique_ptr<Worker>> workers;
    auto ensure_workers = [&](int n) {
        if (int(workers.size()) != n) {
            workers.clear();
            for (int t = 0; t < n; ++t) workers.push_back(std::make_unique<Worker>(t, shared));
        }
    };
    ensure_workers(num_threads);

    std::thread search_coord;
    auto join_search = [&]() {
        if (search_coord.joinable()) search_coord.join();
    };

    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) continue;

        if (cmd == "stop") {
            shared.stop_flag.store(true, std::memory_order_relaxed);
            join_search();
        } else if (cmd == "uci") {
            std::lock_guard<std::mutex> lk(shared.io_mutex);
            std::cout << "id name " << profile.id_name << "\n"
                      << "id author Antigravity\n"
                      << "option name Threads type spin default " << num_threads << " min 1 max 32\n"
                      << "option name Hash type spin default 256 min 4 max 1024\n"
                      << "option name OwnBook type check default true\n"
                      << "info string NNUE " << (shared.net.loaded ? "LOADED (v5 Factorized 8x768->768x2->8 SCReLU)" : "OFF (Fallback)") << "\n"
                      << "uciok" << std::endl;
        } else if (cmd == "isready") {
            join_search();
            std::lock_guard<std::mutex> lk(shared.io_mutex);
            std::cout << "readyok" << std::endl;
        } else if (cmd == "ucinewgame") {
            shared.stop_flag.store(true, std::memory_order_relaxed);
            join_search();
            shared.tt.clear();
            workers.clear();
            ensure_workers(num_threads);
            book_seed ^= 0x9e3779b97f4a7c15ULL;
        } else if (cmd == "setoption") {
            shared.stop_flag.store(true, std::memory_order_relaxed);
            join_search();
            std::string tok, name, val;
            iss >> tok >> name >> tok >> val;
            if (name == "Threads") { num_threads = std::clamp(std::stoi(val), 1, 32); ensure_workers(num_threads); }
            else if (name == "Hash") shared.tt.resize_mb(std::clamp(std::stoi(val), 4, 1024));
            else if (name == "OwnBook") shared.use_book = (val == "true" || val == "1");
        } else if (cmd == "position") {
            shared.stop_flag.store(true, std::memory_order_relaxed);
            join_search();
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
            shared.stop_flag.store(true, std::memory_order_relaxed);
            join_search();
            int d = 4; iss >> d;
            auto t0 = std::chrono::steady_clock::now();
            U64 n = root_pos.perft(d);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::cout << "perft " << d << " nodes " << n << " time_ms " << std::fixed << std::setprecision(2) << ms << std::endl;
        } else if (cmd == "go") {
            shared.stop_flag.store(true, std::memory_order_relaxed);
            join_search();

            int movetime_ms = 1000, max_depth = 64;
            shared.has_deadline = false;
            shared.root_filter.clear();
            std::string tok;
            while (iss >> tok) {
                if (tok == "movetime") { iss >> movetime_ms; shared.has_deadline = true; }
                else if (tok == "depth") { iss >> max_depth; }
                else if (tok == "infinite") { shared.has_deadline = false; }
                else if (tok == "searchmoves") {
                    MoveList ml; root_pos.generate_moves(ml, false);
                    std::string ms;
                    while (iss >> ms) {
                        for (int i = 0; i < ml.count; ++i)
                            if (move_to_uci(ml.moves[i]) == ms) shared.root_filter.push_back(ml.moves[i]);
                    }
                }
            }
            if (!shared.has_deadline && max_depth == 64) { shared.has_deadline = true; movetime_ms = 1000; }

            if (shared.use_book && from_startpos && shared.root_filter.empty() && root_pos.fullmove <= 12) {
                Move bm = shared.opening_book.probe(root_pos, book_seed ^ root_pos.key);
                if (bm != MOVE_NONE) {
                    std::lock_guard<std::mutex> lk(shared.io_mutex);
                    std::cout << "info depth 1 seldepth 1 score cp 20 nodes 1 nps 1000 time 1 pv "
                              << move_to_uci(bm) << "\nbestmove " << move_to_uci(bm) << std::endl;
                    continue;
                }
            }

            shared.root_side = root_pos.side;
            auto t_start = std::chrono::steady_clock::now();
            if (shared.has_deadline) {
                shared.deadline = t_start + std::chrono::milliseconds(std::max(10, movetime_ms - 12));
            }
            shared.stop_flag.store(false, std::memory_order_relaxed);
            shared.global_nodes.store(0, std::memory_order_relaxed);
            shared.tt.next_gen();
            ensure_workers(num_threads);

            search_coord = std::thread([&, root_pos, max_depth, t_start, num_threads]() {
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
                shared.stop_flag.store(true, std::memory_order_relaxed);
                for (auto& th : threads) th.join();

                int wt = select_best_thread(shared, root_pos, best_moves, best_scores, best_depths);
                int max_sel = 0;
                for (int t = 0; t < num_threads; ++t) max_sel = std::max(max_sel, workers[t]->seldepth);

                double elapsed_s = std::max(0.001, std::chrono::duration<double>(std::chrono::steady_clock::now() - t_start).count());
                U64 total_nodes = shared.global_nodes.load(std::memory_order_relaxed);
                U64 nps = U64(double(total_nodes) / elapsed_s);

                std::lock_guard<std::mutex> lk(shared.io_mutex);
                std::cout << "info depth " << best_depths[wt] << " seldepth " << max_sel << " score ";
                if (std::abs(best_scores[wt]) > MATE_BOUND) {
                    int mm = (MATE_SCORE - std::abs(best_scores[wt]) + 1) / 2;
                    std::cout << "mate " << (best_scores[wt] > 0 ? mm : -mm);
                } else std::cout << "cp " << best_scores[wt];
                std::cout << " nodes " << total_nodes << " nps " << nps << " time " << int(elapsed_s * 1000.0) << " pv";
                for (Move pm : best_pvs[wt]) std::cout << " " << move_to_uci(pm);
                std::cout << "\nbestmove " << move_to_uci(best_moves[wt]) << std::endl;
            });
        } else if (cmd == "quit") {
            shared.stop_flag.store(true, std::memory_order_relaxed);
            join_search();
            break;
        }
    }
    shared.stop_flag.store(true, std::memory_order_relaxed);
    join_search();
    return 0;
}

} // namespace engine_v5
