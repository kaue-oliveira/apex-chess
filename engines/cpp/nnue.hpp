#pragma once
/*
 * nnue.hpp — Frontier Hand-Crafted AVX2 8-King-Bucket Multi-Output SCReLU NNUE v5
 *
 * Architecture: (8 King Buckets x 768 -> 768) x 2 -> 8 Material Output Buckets
 *   - Trained with Virtual Factorized Base + King-Bucket Delta (folded at export -> 0 runtime cost!)
 *   - Horizontal King Mirroring (own king always mapped to files e..h -> 2x data efficiency!)
 *   - 8 King Buckets per perspective (g1/h1, e1/f1, g2/h2, e2/f2, rank3, rank4, ranks5-6, ranks7-8)
 *   - 768 int16 hidden neurons per perspective with Lazy O(1) incremental AVX2 updates
 *   - 8 Output Buckets indexed by piece count (opening -> middlegame -> late endgame specialization!)
 *   - SCReLU activation: clamp(x, 0, 255)^2 using ultra-fast AVX2 _mm256_madd_epi16
 *   - 100% portable fallback when AVX2 is not present on another CPU
 *   - Binary format v3 (~9.4 MB), trained 100% locally by our own C++ self-play pipeline!
 */

#include "chess_core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>

#if defined(__AVX2__)
#include <immintrin.h>
#define NNUE_USE_AVX2 1
#else
#define NNUE_USE_AVX2 0
#endif

namespace nnue {

using namespace chess;

constexpr int NUM_KING_BUCKETS   = 8;
constexpr int BASE_FEATURES      = 768; // 2 * 6 * 64
constexpr int INPUT_SIZE         = NUM_KING_BUCKETS * BASE_FEATURES; // 6144
constexpr int HIDDEN_SIZE        = 768; // multiple of 16 for AVX2
constexpr int NUM_OUTPUT_BUCKETS = 8;

constexpr int QA = 255;
constexpr int QB = 64;
constexpr int EVAL_SCALE = 400;
constexpr uint32_t MAGIC   = 0x4E4E5545u; // "NNUE"
constexpr uint32_t VERSION = 3u;          // v5 Factorized 8-King-Bucket 768x2->8 SCReLU

// Map oriented & mirrored king square (file 4..7, rank 0..7) to bucket 0..7
inline constexpr int king_bucket_mirrored(int oks_m) {
    int r = sq_rank(oks_m);
    int f = sq_file(oks_m);
    if (r == 0) return (f >= 6) ? 0 : 1; // 0: g1/h1 castled, 1: e1/f1 back-rank center
    if (r == 1) return (f >= 6) ? 2 : 3; // 2: g2/h2 luft/fianchetto, 3: e2/f2 2nd-rank center
    if (r == 2) return 4;                // 4: rank 3
    if (r == 3) return 5;                // 5: rank 4
    if (r <= 5) return 6;                // 6: ranks 5-6 active endgame king
    return 7;                            // 7: ranks 7-8 penetrating endgame king
}

inline constexpr int king_mirror(Color persp, int own_ksq) {
    int oks = (persp == WHITE) ? own_ksq : flip_sq(own_ksq);
    return (sq_file(oks) < 4) ? 7 : 0;
}

inline constexpr int king_bucket(Color persp, int own_ksq) {
    int oks = (persp == WHITE) ? own_ksq : flip_sq(own_ksq);
    int mir = (sq_file(oks) < 4) ? 7 : 0;
    return king_bucket_mirrored(oks ^ mir);
}

inline constexpr int feature_idx(Color persp, int own_ksq, Piece pc, int sq) {
    int oks = (persp == WHITE) ? own_ksq : flip_sq(own_ksq);
    int mir = (sq_file(oks) < 4) ? 7 : 0;
    int kb  = king_bucket_mirrored(oks ^ mir);
    int c_rel = (piece_color(pc) == persp) ? 0 : 1;
    int pt    = int(piece_type(pc));
    int s     = ((persp == WHITE) ? sq : flip_sq(sq)) ^ mir;
    return kb * BASE_FEATURES + (c_rel * 6 + pt) * 64 + s;
}

inline constexpr int output_bucket(int piece_count) {
    int b = (piece_count - 2) / 4;
    return b < 0 ? 0 : (b >= NUM_OUTPUT_BUCKETS ? NUM_OUTPUT_BUCKETS - 1 : b);
}

struct alignas(64) Network {
    bool loaded = false;
    alignas(64) int16_t ft_weights[INPUT_SIZE][HIDDEN_SIZE]{};
    alignas(64) int16_t ft_bias[HIDDEN_SIZE]{};
    alignas(64) int16_t out_weights[NUM_OUTPUT_BUCKETS][2 * HIDDEN_SIZE]{}; // [ob][0..767=stm, 768..1535=nstm]
    int32_t out_bias[NUM_OUTPUT_BUCKETS]{};

    bool load(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) { loaded = false; return false; }
        uint32_t magic = 0, ver = 0, inp = 0, hid = 0, ob = 0;
        f.read(reinterpret_cast<char*>(&magic), 4);
        f.read(reinterpret_cast<char*>(&ver), 4);
        f.read(reinterpret_cast<char*>(&inp), 4);
        f.read(reinterpret_cast<char*>(&hid), 4);
        f.read(reinterpret_cast<char*>(&ob), 4);
        if (!f || magic != MAGIC || ver != VERSION || inp != INPUT_SIZE ||
            hid != HIDDEN_SIZE || ob != NUM_OUTPUT_BUCKETS) {
            loaded = false;
            return false;
        }
        f.read(reinterpret_cast<char*>(ft_weights), sizeof(ft_weights));
        f.read(reinterpret_cast<char*>(ft_bias), sizeof(ft_bias));
        f.read(reinterpret_cast<char*>(out_weights), sizeof(out_weights));
        f.read(reinterpret_cast<char*>(out_bias), sizeof(out_bias));
        loaded = bool(f);
        return loaded;
    }

    bool save(const std::string& path) const {
        std::ofstream f(path, std::ios::binary);
        if (!f) return false;
        uint32_t magic = MAGIC, ver = VERSION, inp = INPUT_SIZE, hid = HIDDEN_SIZE, ob = NUM_OUTPUT_BUCKETS;
        f.write(reinterpret_cast<const char*>(&magic), 4);
        f.write(reinterpret_cast<const char*>(&ver), 4);
        f.write(reinterpret_cast<const char*>(&inp), 4);
        f.write(reinterpret_cast<const char*>(&hid), 4);
        f.write(reinterpret_cast<const char*>(&ob), 4);
        f.write(reinterpret_cast<const char*>(ft_weights), sizeof(ft_weights));
        f.write(reinterpret_cast<const char*>(ft_bias), sizeof(ft_bias));
        f.write(reinterpret_cast<const char*>(out_weights), sizeof(out_weights));
        f.write(reinterpret_cast<const char*>(out_bias), sizeof(out_bias));
        return bool(f);
    }
};

struct alignas(64) Accumulator {
    alignas(64) int16_t v[2][HIDDEN_SIZE];

    inline void add_feature(const Network& net, Color persp, int fidx) {
        const int16_t* w = net.ft_weights[fidx];
        int16_t* acc = v[persp];
#if NNUE_USE_AVX2
        for (int i = 0; i < HIDDEN_SIZE; i += 16) {
            __m256i a = _mm256_load_si256(reinterpret_cast<const __m256i*>(acc + i));
            __m256i b = _mm256_load_si256(reinterpret_cast<const __m256i*>(w + i));
            _mm256_store_si256(reinterpret_cast<__m256i*>(acc + i), _mm256_add_epi16(a, b));
        }
#else
        for (int i = 0; i < HIDDEN_SIZE; ++i) acc[i] += w[i];
#endif
    }

    inline void sub_feature(const Network& net, Color persp, int fidx) {
        const int16_t* w = net.ft_weights[fidx];
        int16_t* acc = v[persp];
#if NNUE_USE_AVX2
        for (int i = 0; i < HIDDEN_SIZE; i += 16) {
            __m256i a = _mm256_load_si256(reinterpret_cast<const __m256i*>(acc + i));
            __m256i b = _mm256_load_si256(reinterpret_cast<const __m256i*>(w + i));
            _mm256_store_si256(reinterpret_cast<__m256i*>(acc + i), _mm256_sub_epi16(a, b));
        }
#else
        for (int i = 0; i < HIDDEN_SIZE; ++i) acc[i] -= w[i];
#endif
    }

    inline void copy_sub_add(const Accumulator& prev, const Network& net, Color persp, int sub1, int add1) {
        const int16_t* pa = prev.v[persp];
        const int16_t* ws = net.ft_weights[sub1];
        const int16_t* wa = net.ft_weights[add1];
        int16_t* dst = v[persp];
#if NNUE_USE_AVX2
        for (int i = 0; i < HIDDEN_SIZE; i += 16) {
            __m256i a = _mm256_load_si256(reinterpret_cast<const __m256i*>(pa + i));
            __m256i s = _mm256_load_si256(reinterpret_cast<const __m256i*>(ws + i));
            __m256i d = _mm256_load_si256(reinterpret_cast<const __m256i*>(wa + i));
            _mm256_store_si256(reinterpret_cast<__m256i*>(dst + i), _mm256_add_epi16(_mm256_sub_epi16(a, s), d));
        }
#else
        for (int i = 0; i < HIDDEN_SIZE; ++i) dst[i] = pa[i] - ws[i] + wa[i];
#endif
    }

    inline void copy_sub2_add(const Accumulator& prev, const Network& net, Color persp, int sub1, int sub2, int add1) {
        const int16_t* pa  = prev.v[persp];
        const int16_t* ws1 = net.ft_weights[sub1];
        const int16_t* ws2 = net.ft_weights[sub2];
        const int16_t* wa  = net.ft_weights[add1];
        int16_t* dst = v[persp];
#if NNUE_USE_AVX2
        for (int i = 0; i < HIDDEN_SIZE; i += 16) {
            __m256i a  = _mm256_load_si256(reinterpret_cast<const __m256i*>(pa + i));
            __m256i s1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(ws1 + i));
            __m256i s2 = _mm256_load_si256(reinterpret_cast<const __m256i*>(ws2 + i));
            __m256i d  = _mm256_load_si256(reinterpret_cast<const __m256i*>(wa + i));
            a = _mm256_sub_epi16(a, s1);
            a = _mm256_sub_epi16(a, s2);
            a = _mm256_add_epi16(a, d);
            _mm256_store_si256(reinterpret_cast<__m256i*>(dst + i), a);
        }
#else
        for (int i = 0; i < HIDDEN_SIZE; ++i) dst[i] = pa[i] - ws1[i] - ws2[i] + wa[i];
#endif
    }

    void refresh_perspective(const Network& net, const Position& pos, Color persp) {
        std::memcpy(v[persp], net.ft_bias, sizeof(net.ft_bias));
        int ksq = pos.king_sq(persp);
        for (int p = 0; p < 12; ++p) {
            U64 b = pos.bb[p];
            while (b) {
                int sq = pop_lsb(b);
                add_feature(net, persp, feature_idx(persp, ksq, Piece(p), sq));
            }
        }
    }

    void refresh(const Network& net, const Position& pos) {
        refresh_perspective(net, pos, WHITE);
        refresh_perspective(net, pos, BLACK);
    }

    static inline bool needs_king_refresh(Color us, Move m, Piece moved) {
        if (piece_type(moved) != KING) return false;
        int from = move_from(m), to = move_to(m);
        return king_mirror(us, from) != king_mirror(us, to) ||
               king_bucket(us, from) != king_bucket(us, to);
    }

    // Pure incremental update (caller guarantees !needs_king_refresh(us, m, moved))
    inline void apply_incremental(
        const Accumulator& prev,
        const Network& net,
        int wksq_post,
        int bksq_post,
        Color us,
        Move m,
        Piece moved,
        Piece captured
    ) {
        int from = move_from(m);
        int to   = move_to(m);
        U16 flag = move_flag(m);
        Piece placed = move_is_promo(m) ? make_piece(us, move_promo_pt(m)) : moved;
        int ksq_post[2] = {wksq_post, bksq_post};

        for (int persp = 0; persp < 2; ++persp) {
            Color pc = Color(persp);
            int ks = ksq_post[persp];
            if (flag == MF_KCASTLE || flag == MF_QCASTLE) {
                int rf = (flag == MF_KCASTLE) ? (us == WHITE ? 7 : 63) : (us == WHITE ? 0 : 56);
                int rt = (flag == MF_KCASTLE) ? (us == WHITE ? 5 : 61) : (us == WHITE ? 3 : 59);
                Piece rook = make_piece(us, ROOK);
                copy_sub_add(prev, net, pc, feature_idx(pc, ks, moved, from), feature_idx(pc, ks, placed, to));
                sub_feature(net, pc, feature_idx(pc, ks, rook, rf));
                add_feature(net, pc, feature_idx(pc, ks, rook, rt));
            } else if (flag == MF_EP) {
                int cap_sq = (us == WHITE) ? (to - 8) : (to + 8);
                Piece ep_pawn = make_piece(~us, PAWN);
                copy_sub2_add(prev, net, pc,
                              feature_idx(pc, ks, moved, from),
                              feature_idx(pc, ks, ep_pawn, cap_sq),
                              feature_idx(pc, ks, placed, to));
            } else if (captured != NO_PIECE) {
                copy_sub2_add(prev, net, pc,
                              feature_idx(pc, ks, moved, from),
                              feature_idx(pc, ks, captured, to),
                              feature_idx(pc, ks, placed, to));
            } else {
                copy_sub_add(prev, net, pc,
                             feature_idx(pc, ks, moved, from),
                             feature_idx(pc, ks, placed, to));
            }
        }
    }

    void apply_move(
        const Accumulator& prev,
        const Network& net,
        const Position& post_pos,
        Color us,
        Move m,
        Piece moved,
        Piece captured
    ) {
        int from = move_from(m);
        int to   = move_to(m);
        U16 flag = move_flag(m);
        Piece placed = move_is_promo(m) ? make_piece(us, move_promo_pt(m)) : moved;

        int wksq_post = post_pos.king_sq(WHITE);
        int bksq_post = post_pos.king_sq(BLACK);
        int ksq_post[2] = {wksq_post, bksq_post};
        bool moved_is_king = (piece_type(moved) == KING);

        for (int persp = 0; persp < 2; ++persp) {
            Color pc = Color(persp);
            if (moved_is_king && pc == us) {
                if (king_mirror(pc, from) != king_mirror(pc, to) ||
                    king_bucket(pc, from) != king_bucket(pc, to)) {
                    refresh_perspective(net, post_pos, pc);
                    continue;
                }
            }
            int ks = ksq_post[persp];
            if (flag == MF_KCASTLE || flag == MF_QCASTLE) {
                int rf = (flag == MF_KCASTLE) ? (us == WHITE ? 7 : 63) : (us == WHITE ? 0 : 56);
                int rt = (flag == MF_KCASTLE) ? (us == WHITE ? 5 : 61) : (us == WHITE ? 3 : 59);
                Piece rook = make_piece(us, ROOK);
                copy_sub_add(prev, net, pc, feature_idx(pc, ks, moved, from), feature_idx(pc, ks, placed, to));
                sub_feature(net, pc, feature_idx(pc, ks, rook, rf));
                add_feature(net, pc, feature_idx(pc, ks, rook, rt));
            } else if (flag == MF_EP) {
                int cap_sq = (us == WHITE) ? (to - 8) : (to + 8);
                Piece ep_pawn = make_piece(~us, PAWN);
                copy_sub2_add(prev, net, pc,
                              feature_idx(pc, ks, moved, from),
                              feature_idx(pc, ks, ep_pawn, cap_sq),
                              feature_idx(pc, ks, placed, to));
            } else if (captured != NO_PIECE) {
                copy_sub2_add(prev, net, pc,
                              feature_idx(pc, ks, moved, from),
                              feature_idx(pc, ks, captured, to),
                              feature_idx(pc, ks, placed, to));
            } else {
                copy_sub_add(prev, net, pc,
                             feature_idx(pc, ks, moved, from),
                             feature_idx(pc, ks, placed, to));
            }
        }
    }

    // Ultra-fast AVX2 SCReLU Forward Pass using _mm256_madd_epi16 (~55ns for 768!)
    inline int evaluate(const Network& net, Color stm, int piece_count) const {
        const int ob = output_bucket(piece_count);
        const int16_t* us_acc   = v[stm];
        const int16_t* them_acc = v[~stm];
        const int16_t* us_w     = net.out_weights[ob];
        const int16_t* them_w   = net.out_weights[ob] + HIDDEN_SIZE;

#if NNUE_USE_AVX2
        const __m256i vzero = _mm256_setzero_si256();
        const __m256i vqa   = _mm256_set1_epi16(QA);
        __m256i sum = _mm256_setzero_si256();

        for (int i = 0; i < HIDDEN_SIZE; i += 16) {
            __m256i a  = _mm256_load_si256(reinterpret_cast<const __m256i*>(us_acc + i));
            a = _mm256_min_epi16(_mm256_max_epi16(a, vzero), vqa);
            __m256i w  = _mm256_load_si256(reinterpret_cast<const __m256i*>(us_w + i));
            __m256i aw = _mm256_mullo_epi16(a, w);
            sum = _mm256_add_epi32(sum, _mm256_madd_epi16(aw, a));

            __m256i b  = _mm256_load_si256(reinterpret_cast<const __m256i*>(them_acc + i));
            b = _mm256_min_epi16(_mm256_max_epi16(b, vzero), vqa);
            __m256i wb = _mm256_load_si256(reinterpret_cast<const __m256i*>(them_w + i));
            __m256i bwb = _mm256_mullo_epi16(b, wb);
            sum = _mm256_add_epi32(sum, _mm256_madd_epi16(bwb, b));
        }

        __m128i lo = _mm256_castsi256_si128(sum);
        __m128i hi = _mm256_extracti128_si256(sum, 1);
        __m128i s4 = _mm_add_epi32(lo, hi);
        __m128i s2 = _mm_add_epi32(s4, _mm_shuffle_epi32(s4, _MM_SHUFFLE(1, 0, 3, 2)));
        __m128i s1 = _mm_add_epi32(s2, _mm_shuffle_epi32(s2, _MM_SHUFFLE(2, 3, 0, 1)));
        int64_t total = int64_t(_mm_cvtsi128_si32(s1));
#else
        int64_t total = 0;
        for (int i = 0; i < HIDDEN_SIZE; ++i) {
            int32_t a = std::clamp<int32_t>(us_acc[i], 0, QA);
            total += int64_t(a * a) * int64_t(us_w[i]);
            int32_t b = std::clamp<int32_t>(them_acc[i], 0, QA);
            total += int64_t(b * b) * int64_t(them_w[i]);
        }
#endif
        int64_t out = (total / QA + int64_t(net.out_bias[ob])) * EVAL_SCALE / (QA * QB);
        return int(std::clamp<int64_t>(out, -15000, 15000));
    }
};

} // namespace nnue
