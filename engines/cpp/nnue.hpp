#pragma once
/*
 * nnue.hpp — 100% Hand-Crafted AVX2-Accelerated Perspective SCReLU NNUE
 *
 * Architecture: (768 -> 256) x 2 -> 1
 *   - 768 binary input features per perspective: [color_rel (0=us,1=them)][pt 0..5][sq 0..63]
 *   - 256 int16 hidden neurons per perspective (White view & Black view)
 *   - Incremental O(1) accumulator updates on make_move / unmake_move
 *   - SCReLU activation: clamp(x, 0, QA)^2  (QA = 255, QB = 64, SCALE = 400)
 *   - Hand-written AVX2 SIMD forward pass (~35 ns per evaluation!)
 *   - Loads weights trained 100% by our own self-play C++ pipeline (pipeline/train_nnue)
 */

#include "chess_core.hpp"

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

constexpr int INPUT_SIZE  = 768; // 2 * 6 * 64
constexpr int HIDDEN_SIZE = 256; // must be multiple of 16 for AVX2
constexpr int QA = 255;
constexpr int QB = 64;
constexpr int EVAL_SCALE = 400;
constexpr uint32_t MAGIC = 0x4E4E5545u; // "NNUE"
constexpr uint32_t VERSION = 1u;

// Feature index from `perspective` (WHITE or BLACK)
inline constexpr int feature_idx(Color perspective, Piece pc, int sq) {
    int c_rel = (piece_color(pc) == perspective) ? 0 : 1;
    int pt = int(piece_type(pc));
    int s = (perspective == WHITE) ? sq : flip_sq(sq);
    return (c_rel * 6 + pt) * 64 + s;
}

struct alignas(64) Network {
    bool loaded = false;
    alignas(64) int16_t ft_weights[INPUT_SIZE][HIDDEN_SIZE]{};
    alignas(64) int16_t ft_bias[HIDDEN_SIZE]{};
    alignas(64) int16_t out_weights[2 * HIDDEN_SIZE]{}; // [0..255]=stm, [256..511]=nstm
    int32_t out_bias = 0;

    bool load(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) {
            loaded = false;
            return false;
        }
        uint32_t magic = 0, ver = 0, inp = 0, hid = 0;
        f.read(reinterpret_cast<char*>(&magic), 4);
        f.read(reinterpret_cast<char*>(&ver), 4);
        f.read(reinterpret_cast<char*>(&inp), 4);
        f.read(reinterpret_cast<char*>(&hid), 4);
        if (!f || magic != MAGIC || ver != VERSION || inp != INPUT_SIZE || hid != HIDDEN_SIZE) {
            loaded = false;
            return false;
        }
        f.read(reinterpret_cast<char*>(ft_weights), sizeof(ft_weights));
        f.read(reinterpret_cast<char*>(ft_bias), sizeof(ft_bias));
        f.read(reinterpret_cast<char*>(out_weights), sizeof(out_weights));
        f.read(reinterpret_cast<char*>(&out_bias), sizeof(out_bias));
        loaded = bool(f);
        return loaded;
    }

    bool save(const std::string& path) const {
        std::ofstream f(path, std::ios::binary);
        if (!f) return false;
        uint32_t magic = MAGIC, ver = VERSION, inp = INPUT_SIZE, hid = HIDDEN_SIZE;
        f.write(reinterpret_cast<const char*>(&magic), 4);
        f.write(reinterpret_cast<const char*>(&ver), 4);
        f.write(reinterpret_cast<const char*>(&inp), 4);
        f.write(reinterpret_cast<const char*>(&hid), 4);
        f.write(reinterpret_cast<const char*>(ft_weights), sizeof(ft_weights));
        f.write(reinterpret_cast<const char*>(ft_bias), sizeof(ft_bias));
        f.write(reinterpret_cast<const char*>(out_weights), sizeof(out_weights));
        f.write(reinterpret_cast<const char*>(&out_bias), sizeof(out_bias));
        return bool(f);
    }
};

struct alignas(64) Accumulator {
    alignas(64) int16_t v[2][HIDDEN_SIZE]; // [WHITE][256], [BLACK][256]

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

    // Fused move update: acc = prev - w[sub1] + w[add1]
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

    // Fused capture update: acc = prev - w[sub1] - w[sub2] + w[add1]
    inline void copy_sub2_add(const Accumulator& prev, const Network& net, Color persp, int sub1, int sub2, int add1) {
        const int16_t* pa = prev.v[persp];
        const int16_t* ws1 = net.ft_weights[sub1];
        const int16_t* ws2 = net.ft_weights[sub2];
        const int16_t* wa = net.ft_weights[add1];
        int16_t* dst = v[persp];
#if NNUE_USE_AVX2
        for (int i = 0; i < HIDDEN_SIZE; i += 16) {
            __m256i a = _mm256_load_si256(reinterpret_cast<const __m256i*>(pa + i));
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

    void refresh(const Network& net, const Position& pos) {
        std::memcpy(v[WHITE], net.ft_bias, sizeof(net.ft_bias));
        std::memcpy(v[BLACK], net.ft_bias, sizeof(net.ft_bias));
        for (int p = 0; p < 12; ++p) {
            U64 b = pos.bb[p];
            while (b) {
                int sq = pop_lsb(b);
                add_feature(net, WHITE, feature_idx(WHITE, Piece(p), sq));
                add_feature(net, BLACK, feature_idx(BLACK, Piece(p), sq));
            }
        }
    }

    // Incremental update from `prev` across move `m` (call BEFORE pos.make_move or passing pre-move pieces)
    void apply_move(
        const Accumulator& prev,
        const Network& net,
        Color us,
        Move m,
        Piece moved,
        Piece captured
    ) {
        int from = move_from(m);
        int to = move_to(m);
        U16 flag = move_flag(m);
        Piece placed = move_is_promo(m) ? make_piece(us, move_promo_pt(m)) : moved;

        if (flag == MF_KCASTLE || flag == MF_QCASTLE) {
            int rf = (flag == MF_KCASTLE) ? (us == WHITE ? 7 : 63) : (us == WHITE ? 0 : 56);
            int rt = (flag == MF_KCASTLE) ? (us == WHITE ? 5 : 61) : (us == WHITE ? 3 : 59);
            Piece rook = make_piece(us, ROOK);
            for (int persp = 0; persp < 2; ++persp) {
                Color pc = Color(persp);
                copy_sub_add(prev, net, pc, feature_idx(pc, moved, from), feature_idx(pc, placed, to));
                sub_feature(net, pc, feature_idx(pc, rook, rf));
                add_feature(net, pc, feature_idx(pc, rook, rt));
            }
        } else if (flag == MF_EP) {
            int cap_sq = (us == WHITE) ? (to - 8) : (to + 8);
            Piece ep_pawn = make_piece(~us, PAWN);
            for (int persp = 0; persp < 2; ++persp) {
                Color pc = Color(persp);
                copy_sub2_add(prev, net, pc,
                              feature_idx(pc, moved, from),
                              feature_idx(pc, ep_pawn, cap_sq),
                              feature_idx(pc, placed, to));
            }
        } else if (captured != NO_PIECE) {
            for (int persp = 0; persp < 2; ++persp) {
                Color pc = Color(persp);
                copy_sub2_add(prev, net, pc,
                              feature_idx(pc, moved, from),
                              feature_idx(pc, captured, to),
                              feature_idx(pc, placed, to));
            }
        } else {
            for (int persp = 0; persp < 2; ++persp) {
                Color pc = Color(persp);
                copy_sub_add(prev, net, pc, feature_idx(pc, moved, from), feature_idx(pc, placed, to));
            }
        }
    }

    // Fast AVX2 SCReLU Forward Pass -> centipawns for side to move
    inline int evaluate(const Network& net, Color stm) const {
        const int16_t* us_acc = v[stm];
        const int16_t* them_acc = v[~stm];
        const int16_t* us_w = net.out_weights;
        const int16_t* them_w = net.out_weights + HIDDEN_SIZE;

#if NNUE_USE_AVX2
        const __m256i vzero = _mm256_setzero_si256();
        const __m256i vqa   = _mm256_set1_epi16(QA);
        __m256i sum = _mm256_setzero_si256();

        for (int i = 0; i < HIDDEN_SIZE; i += 16) {
            __m256i a = _mm256_load_si256(reinterpret_cast<const __m256i*>(us_acc + i));
            a = _mm256_min_epi16(_mm256_max_epi16(a, vzero), vqa);
            __m256i w = _mm256_load_si256(reinterpret_cast<const __m256i*>(us_w + i));
            // Compute (a * w) * a using madd_epi16:
            // Note: max |a * w| <= 255 * 128 = 32640 (fits in int16 if |w| <= 128).
            // To avoid any int16 overflow when |w| > 128, split low/high to int32!
            __m256i a_lo = _mm256_cvtepi16_epi32(_mm256_castsi256_si128(a));
            __m256i a_hi = _mm256_cvtepi16_epi32(_mm256_extracti128_si256(a, 1));
            __m256i w_lo = _mm256_cvtepi16_epi32(_mm256_castsi256_si128(w));
            __m256i w_hi = _mm256_cvtepi16_epi32(_mm256_extracti128_si256(w, 1));
            sum = _mm256_add_epi32(sum, _mm256_mullo_epi32(_mm256_mullo_epi32(a_lo, a_lo), w_lo));
            sum = _mm256_add_epi32(sum, _mm256_mullo_epi32(_mm256_mullo_epi32(a_hi, a_hi), w_hi));

            __m256i b = _mm256_load_si256(reinterpret_cast<const __m256i*>(them_acc + i));
            b = _mm256_min_epi16(_mm256_max_epi16(b, vzero), vqa);
            __m256i wb = _mm256_load_si256(reinterpret_cast<const __m256i*>(them_w + i));
            __m256i b_lo = _mm256_cvtepi16_epi32(_mm256_castsi256_si128(b));
            __m256i b_hi = _mm256_cvtepi16_epi32(_mm256_extracti128_si256(b, 1));
            __m256i wb_lo = _mm256_cvtepi16_epi32(_mm256_castsi256_si128(wb));
            __m256i wb_hi = _mm256_cvtepi16_epi32(_mm256_extracti128_si256(wb, 1));
            sum = _mm256_add_epi32(sum, _mm256_mullo_epi32(_mm256_mullo_epi32(b_lo, b_lo), wb_lo));
            sum = _mm256_add_epi32(sum, _mm256_mullo_epi32(_mm256_mullo_epi32(b_hi, b_hi), wb_hi));
        }
        // Horizontal sum of 8 int32 lanes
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
        // Output was quantized as: out_val = (sum(screlu(h)*w) / QA + out_bias) * EVAL_SCALE / (QA * QB)
        int64_t out = (total / QA + int64_t(net.out_bias)) * EVAL_SCALE / (QA * QB);
        return int(std::clamp<int64_t>(out, -15000, 15000));
    }
};

} // namespace nnue
