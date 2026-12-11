/*
 * pipeline/train_nnue.cpp — 16-Core AVX2/FMA Factorized Trainer for SCReLU NNUE v5
 *
 * Trains our hand-crafted (8 King Buckets x 768 -> 768) x 2 -> 8 Output Buckets SCReLU NNUE:
 *   - Virtual Factorized Feature Transformer:
 *       effective_w(kb, bf) = base_ft_w[bf] + bucket_ft_w[kb * 768 + bf]
 *     where `base_ft_w` learns from 100% of ALL positions and `bucket_ft_w` learns only
 *     the king-bucket-specific delta with stronger L2 decay (5e-4) -> zero rare-bucket
 *     overfitting, folded at export time into `ft_weights` with ZERO runtime cost!
 *   - Horizontal King Mirroring (own king always on files e..h -> 2x data efficiency)
 *   - AdamW + Cosine Annealing + AVX2/FMA inner loops
 *   - Exact int16 quantization clamped to [-127, 127] for _mm256_madd_epi16 inference
 */

#include "../engines/cpp/chess_core.hpp"
#include "../engines/cpp/nnue.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#if defined(__AVX2__)
#include <immintrin.h>
#endif

using namespace chess;

struct alignas(32) TrainingSample {
    uint64_t occ;
    uint8_t  pcs[16];
    int16_t  score;
    uint8_t  stm;
    uint8_t  wdl;
    uint32_t reserved;
};
static_assert(sizeof(TrainingSample) == 32, "TrainingSample must be 32 bytes");

constexpr int N_KB  = nnue::NUM_KING_BUCKETS;   // 8
constexpr int BASE  = nnue::BASE_FEATURES;      // 768
constexpr int INP   = nnue::INPUT_SIZE;         // 6144
constexpr int HID   = nnue::HIDDEN_SIZE;        // 768
constexpr int OUT_W = 2 * HID;                  // 1536
constexpr int N_OB  = nnue::NUM_OUTPUT_BUCKETS; // 8

inline float sigmoidf(float x) {
    return 1.0f / (1.0f + std::exp(-x));
}

inline void vec_add(float* __restrict dst, const float* __restrict src, int n) {
#if defined(__AVX2__)
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 a = _mm256_loadu_ps(dst + i);
        __m256 b = _mm256_loadu_ps(src + i);
        _mm256_storeu_ps(dst + i, _mm256_add_ps(a, b));
    }
    for (; i < n; ++i) dst[i] += src[i];
#else
    for (int i = 0; i < n; ++i) dst[i] += src[i];
#endif
}

inline void vec_add2(float* __restrict dst, const float* __restrict s1, const float* __restrict s2, int n) {
#if defined(__AVX2__)
    int i = 0;
    for (; i + 8 <= n; i += 8) {
        __m256 a = _mm256_loadu_ps(dst + i);
        __m256 b = _mm256_loadu_ps(s1 + i);
        __m256 c = _mm256_loadu_ps(s2 + i);
        _mm256_storeu_ps(dst + i, _mm256_add_ps(a, _mm256_add_ps(b, c)));
    }
    for (; i < n; ++i) dst[i] += s1[i] + s2[i];
#else
    for (int i = 0; i < n; ++i) dst[i] += s1[i] + s2[i];
#endif
}

// Extract both base feature index (0..767) and full bucketed index (0..6143)
inline void extract_features(
    const TrainingSample& s,
    int* w_base, int* w_full,
    int* b_base, int* b_full,
    int& n_feat, int& ob
) {
    U64 b = s.occ;
    int idx = 0;
    int pcs_sq[32];
    Piece pcs_code[32];
    int wksq = 4, bksq = 60;

    while (b && idx < 32) {
        int sq = pop_lsb(b);
        uint8_t byte = s.pcs[idx >> 1];
        Piece pc = Piece((idx & 1) ? (byte >> 4) : (byte & 0xF));
        pcs_sq[idx] = sq;
        pcs_code[idx] = pc;
        if (pc == WK) wksq = sq;
        else if (pc == BK) bksq = sq;
        idx++;
    }

    int w_mir = nnue::king_mirror(WHITE, wksq);
    int w_kb  = nnue::king_bucket(WHITE, wksq) * BASE;
    int b_mir = nnue::king_mirror(BLACK, bksq);
    int b_kb  = nnue::king_bucket(BLACK, bksq) * BASE;

    n_feat = idx;
    ob = nnue::output_bucket(idx);

    for (int i = 0; i < idx; ++i) {
        Piece pc = pcs_code[i];
        int sq = pcs_sq[i];
        int pt = int(piece_type(pc));
        int wc_rel = (piece_color(pc) == WHITE) ? 0 : 1;
        int bc_rel = 1 - wc_rel;

        int wb = (wc_rel * 6 + pt) * 64 + (sq ^ w_mir);
        int bb = (bc_rel * 6 + pt) * 64 + (flip_sq(sq) ^ b_mir);

        w_base[i] = wb;
        w_full[i] = w_kb + wb;
        b_base[i] = bb;
        b_full[i] = b_kb + bb;
    }
}

struct Gradients {
    std::vector<float> base_w;   // BASE * HID
    std::vector<float> bucket_w; // INP * HID
    std::vector<float> ft_b;     // HID
    std::vector<float> out_w;    // N_OB * OUT_W
    float out_b[N_OB]{};
    double loss_sum = 0.0;

    Gradients()
        : base_w(BASE * HID, 0.0f),
          bucket_w(INP * HID, 0.0f),
          ft_b(HID, 0.0f),
          out_w(N_OB * OUT_W, 0.0f) {}

    void zero() {
        std::fill(base_w.begin(), base_w.end(), 0.0f);
        std::fill(bucket_w.begin(), bucket_w.end(), 0.0f);
        std::fill(ft_b.begin(), ft_b.end(), 0.0f);
        std::fill(out_w.begin(), out_w.end(), 0.0f);
        std::memset(out_b, 0, sizeof(out_b));
        loss_sum = 0.0;
    }
};

struct AdamState {
    std::vector<float> m, v;
    explicit AdamState(size_t n) : m(n, 0.0f), v(n, 0.0f) {}
};

inline void adam_step(
    float* params, const float* grads, AdamState& st, size_t n,
    float lr, float inv_batch, float wd, float bc1, float bc2, float clamp_lim
) {
    constexpr float b1 = 0.9f, b2 = 0.999f, eps = 1e-8f;
    for (size_t i = 0; i < n; ++i) {
        float g = grads[i] * inv_batch;
        st.m[i] = b1 * st.m[i] + (1.0f - b1) * g;
        st.v[i] = b2 * st.v[i] + (1.0f - b2) * g * g;
        float mh = st.m[i] / bc1;
        float vh = st.v[i] / bc2;
        float p = params[i] * (1.0f - lr * wd) - lr * mh / (std::sqrt(vh) + eps);
        params[i] = std::clamp(p, -clamp_lim, clamp_lim);
    }
}

int main(int argc, char** argv) {
    std::string data_path = "data/selfplay.bin";
    std::string out_path  = "data/valkyrie.nnue";
    std::string init_path = "";
    int epochs = 26;
    int batch_size = 16384;
    int num_threads = std::max(1, int(std::thread::hardware_concurrency()));
    float lr_start = 0.005f;
    float lr_end   = 0.00025f;
    float wdl_lambda = 0.08f;
    uint64_t seed = 42;

    for (int i = 1; i + 1 < argc; ++i) {
        std::string a = argv[i];
        if (a == "--data") data_path = argv[++i];
        else if (a == "--out") out_path = argv[++i];
        else if (a == "--init") init_path = argv[++i];
        else if (a == "--epochs") epochs = std::stoi(argv[++i]);
        else if (a == "--batch") batch_size = std::stoi(argv[++i]);
        else if (a == "--threads") num_threads = std::clamp(std::stoi(argv[++i]), 1, 32);
        else if (a == "--lr") lr_start = std::stof(argv[++i]);
        else if (a == "--wdl") wdl_lambda = std::stof(argv[++i]);
        else if (a == "--seed") seed = std::stoull(argv[++i]);
    }

    std::ifstream in(data_path, std::ios::binary | std::ios::ate);
    if (!in) { std::cerr << "[train_nnue v5] Cannot open: " << data_path << std::endl; return 1; }
    size_t fsize = size_t(in.tellg());
    size_t n_total = fsize / sizeof(TrainingSample);
    in.seekg(0);
    std::vector<TrainingSample> samples(n_total);
    in.read(reinterpret_cast<char*>(samples.data()), std::streamsize(n_total * sizeof(TrainingSample)));
    in.close();

    if (n_total < 1000) { std::cerr << "[train_nnue v5] Too few samples: " << n_total << std::endl; return 1; }

    std::mt19937_64 rng(seed);
    std::shuffle(samples.begin(), samples.end(), rng);

    size_t n_val = std::min<size_t>(25000, n_total / 25);
    size_t n_train = n_total - n_val;

    std::cout << "[train_nnue v5] Loaded " << n_total << " positions (" << n_train << " train, " << n_val
              << " val) | arch=Factorized(8x768->768)x2->8 | threads=" << num_threads
              << " epochs=" << epochs << " batch=" << batch_size << " wdl=" << wdl_lambda << std::endl;

    std::vector<float> base_w(BASE * HID, 0.0f);
    std::vector<float> bucket_w(INP * HID, 0.0f);
    std::vector<float> ft_b(HID, 0.0f);
    std::vector<float> out_w(N_OB * OUT_W, 0.0f);
    std::vector<float> out_b(N_OB, 0.0f);

    auto warm = std::make_unique<nnue::Network>();
    if (!init_path.empty() && warm->load(init_path)) {
        std::cout << "[train_nnue v5] Warm-starting (factorized decomposition) from " << init_path << std::endl;
        // Exact decomposition: base_w = mean across 8 king buckets, bucket_w = residual!
        for (int bf = 0; bf < BASE; ++bf) {
            for (int h = 0; h < HID; ++h) {
                float sum = 0.0f;
                for (int kb = 0; kb < N_KB; ++kb) sum += float(warm->ft_weights[kb * BASE + bf][h]) / float(nnue::QA);
                float mean = sum / float(N_KB);
                base_w[bf * HID + h] = mean;
                for (int kb = 0; kb < N_KB; ++kb) {
                    bucket_w[(kb * BASE + bf) * HID + h] =
                        float(warm->ft_weights[kb * BASE + bf][h]) / float(nnue::QA) - mean;
                }
            }
        }
        for (int h = 0; h < HID; ++h) ft_b[h] = float(warm->ft_bias[h]) / float(nnue::QA);
        for (int ob = 0; ob < N_OB; ++ob) {
            for (int i = 0; i < OUT_W; ++i)
                out_w[ob * OUT_W + i] = float(warm->out_weights[ob][i]) / float(nnue::QB);
            out_b[ob] = float(warm->out_bias[ob]) / float(nnue::QA * nnue::QB);
        }
    } else {
        std::normal_distribution<float> d_ft(0.0f, 1.0f / std::sqrt(32.0f * float(HID)));
        std::normal_distribution<float> d_out(0.0f, 1.0f / std::sqrt(float(OUT_W)));
        for (float& x : base_w) x = d_ft(rng);
        // bucket_w starts at 0.0 -> every bucket starts with identical shared base and diverges only with evidence!
        for (float& x : ft_b) x = 0.05f;
        for (int i = 0; i < OUT_W; ++i) {
            float val = d_out(rng);
            for (int ob = 0; ob < N_OB; ++ob) out_w[ob * OUT_W + i] = val;
        }
    }

    AdamState st_base(base_w.size()), st_bucket(bucket_w.size()), st_ft_b(ft_b.size());
    AdamState st_out_w(out_w.size()), st_out_b(out_b.size());
    std::vector<Gradients> tgrads(num_threads);
    std::vector<size_t> order(n_train);
    for (size_t i = 0; i < n_train; ++i) order[i] = i;

    int step = 0;
    double best_val_loss = 1e9;
    std::vector<float> best_base = base_w, best_bucket = bucket_w;
    std::vector<float> best_ft_b = ft_b, best_out_w = out_w, best_out_b = out_b;

    auto eval_loss_range = [&](size_t start, size_t end) -> double {
        double total = 0.0;
        alignas(32) float hw[HID], hb[HID];
        int wb[32], wf[32], bb[32], bf[32], nf = 0, ob = 0;
        for (size_t idx = start; idx < end; ++idx) {
            const TrainingSample& s = samples[idx];
            extract_features(s, wb, wf, bb, bf, nf, ob);
            std::memcpy(hw, ft_b.data(), HID * sizeof(float));
            std::memcpy(hb, ft_b.data(), HID * sizeof(float));
            for (int k = 0; k < nf; ++k) {
                vec_add2(hw, &base_w[wb[k] * HID], &bucket_w[wf[k] * HID], HID);
                vec_add2(hb, &base_w[bb[k] * HID], &bucket_w[bf[k] * HID], HID);
            }
            const float* us_h = (s.stm == WHITE) ? hw : hb;
            const float* th_h = (s.stm == WHITE) ? hb : hw;
            const float* ow = &out_w[ob * OUT_W];
            float z = out_b[ob];
            for (int h = 0; h < HID; ++h) {
                float a = std::clamp(us_h[h], 0.0f, 1.0f);
                float b = std::clamp(th_h[h], 0.0f, 1.0f);
                z += (a * a) * ow[h] + (b * b) * ow[HID + h];
            }
            float pred = sigmoidf(z);
            float stm_sc = (s.stm == WHITE) ? float(s.score) : float(-s.score);
            float stm_wdl = (s.stm == WHITE) ? (s.wdl * 0.5f) : ((2 - s.wdl) * 0.5f);
            float tgt = wdl_lambda * stm_wdl + (1.0f - wdl_lambda) * sigmoidf(stm_sc / float(nnue::EVAL_SCALE));
            float diff = pred - tgt;
            total += double(diff * diff);
        }
        return total / double(std::max<size_t>(1, end - start));
    };

    auto t0 = std::chrono::steady_clock::now();

    for (int ep = 1; ep <= epochs; ++ep) {
        std::shuffle(order.begin(), order.end(), rng);
        float progress = float(ep - 1) / float(std::max(1, epochs - 1));
        float lr = lr_end + 0.5f * (lr_start - lr_end) * (1.0f + std::cos(3.14159265f * progress));

        double ep_loss = 0.0;
        size_t ep_cnt = 0;

        for (size_t b0 = 0; b0 < n_train; b0 += size_t(batch_size)) {
            size_t b1 = std::min(n_train, b0 + size_t(batch_size));
            size_t bsz = b1 - b0;

            std::vector<std::thread> threads;
            size_t chunk = (bsz + num_threads - 1) / num_threads;

            for (int t = 0; t < num_threads; ++t) {
                size_t s0 = b0 + t * chunk;
                size_t s1 = std::min(b1, s0 + chunk);
                tgrads[t].zero();
                if (s0 >= s1) continue;

                threads.emplace_back([&, t, s0, s1]() {
                    Gradients& g = tgrads[t];
                    alignas(32) float hw[HID], hb[HID], dus[HID], dth[HID];
                    int wb[32], wf[32], bb[32], bf[32], nf = 0, ob = 0;

                    for (size_t k = s0; k < s1; ++k) {
                        const TrainingSample& s = samples[order[k]];
                        extract_features(s, wb, wf, bb, bf, nf, ob);

                        std::memcpy(hw, ft_b.data(), HID * sizeof(float));
                        std::memcpy(hb, ft_b.data(), HID * sizeof(float));
                        for (int j = 0; j < nf; ++j) {
                            vec_add2(hw, &base_w[wb[j] * HID], &bucket_w[wf[j] * HID], HID);
                            vec_add2(hb, &base_w[bb[j] * HID], &bucket_w[bf[j] * HID], HID);
                        }

                        const float* us_h = (s.stm == WHITE) ? hw : hb;
                        const float* th_h = (s.stm == WHITE) ? hb : hw;
                        const float* ow = &out_w[ob * OUT_W];
                        float* gow = &g.out_w[ob * OUT_W];

                        float z = out_b[ob];
                        for (int h = 0; h < HID; ++h) {
                            float a = std::clamp(us_h[h], 0.0f, 1.0f);
                            float b = std::clamp(th_h[h], 0.0f, 1.0f);
                            z += (a * a) * ow[h] + (b * b) * ow[HID + h];
                        }

                        float pred = sigmoidf(z);
                        float stm_sc = (s.stm == WHITE) ? float(s.score) : float(-s.score);
                        float stm_wdl = (s.stm == WHITE) ? (s.wdl * 0.5f) : ((2 - s.wdl) * 0.5f);
                        float tgt = wdl_lambda * stm_wdl + (1.0f - wdl_lambda) * sigmoidf(stm_sc / float(nnue::EVAL_SCALE));

                        float diff = pred - tgt;
                        g.loss_sum += double(diff * diff);
                        float dz = 2.0f * diff * pred * (1.0f - pred);
                        g.out_b[ob] += dz;

                        for (int h = 0; h < HID; ++h) {
                            float au = std::clamp(us_h[h], 0.0f, 1.0f);
                            float at = std::clamp(th_h[h], 0.0f, 1.0f);
                            gow[h]       += dz * (au * au);
                            gow[HID + h] += dz * (at * at);

                            float du = (us_h[h] > 0.0f && us_h[h] < 1.0f) ? (dz * ow[h] * 2.0f * us_h[h]) : 0.0f;
                            float dt = (th_h[h] > 0.0f && th_h[h] < 1.0f) ? (dz * ow[HID + h] * 2.0f * th_h[h]) : 0.0f;
                            dus[h] = du;
                            dth[h] = dt;
                            g.ft_b[h] += du + dt;
                        }

                        const float* dw = (s.stm == WHITE) ? dus : dth;
                        const float* db = (s.stm == WHITE) ? dth : dus;
                        for (int j = 0; j < nf; ++j) {
                            vec_add(&g.base_w[wb[j] * HID], dw, HID);
                            vec_add(&g.bucket_w[wf[j] * HID], dw, HID);
                            vec_add(&g.base_w[bb[j] * HID], db, HID);
                            vec_add(&g.bucket_w[bf[j] * HID], db, HID);
                        }
                    }
                });
            }
            for (auto& th : threads) th.join();

            Gradients& total_g = tgrads[0];
            for (int t = 1; t < num_threads; ++t) {
                total_g.loss_sum += tgrads[t].loss_sum;
                for (int ob = 0; ob < N_OB; ++ob) total_g.out_b[ob] += tgrads[t].out_b[ob];
                vec_add(total_g.out_w.data(),    tgrads[t].out_w.data(),    int(total_g.out_w.size()));
                vec_add(total_g.ft_b.data(),     tgrads[t].ft_b.data(),     int(total_g.ft_b.size()));
                vec_add(total_g.base_w.data(),   tgrads[t].base_w.data(),   int(total_g.base_w.size()));
                vec_add(total_g.bucket_w.data(), tgrads[t].bucket_w.data(), int(total_g.bucket_w.size()));
            }

            ep_loss += total_g.loss_sum;
            ep_cnt += bsz;

            step++;
            float bc1 = 1.0f - std::pow(0.9f, float(step));
            float bc2 = 1.0f - std::pow(0.999f, float(step));
            float inv_b = 1.0f / float(bsz);

            // Stronger L2 decay on bucket_w (6e-4) vs base_w (1e-4) -> prevents rare-bucket overfitting!
            adam_step(base_w.data(),   total_g.base_w.data(),   st_base,   base_w.size(),   lr, inv_b, 1e-4f, bc1, bc2, 1.98f);
            adam_step(bucket_w.data(), total_g.bucket_w.data(), st_bucket, bucket_w.size(), lr, inv_b, 6e-4f, bc1, bc2, 1.50f);
            adam_step(ft_b.data(),     total_g.ft_b.data(),     st_ft_b,   ft_b.size(),     lr, inv_b, 0.0f,  bc1, bc2, 1.98f);
            adam_step(out_w.data(),    total_g.out_w.data(),    st_out_w,  out_w.size(),    lr, inv_b, 1e-4f, bc1, bc2, 1.98f);
            adam_step(out_b.data(),    total_g.out_b,           st_out_b,  out_b.size(),    lr, inv_b, 0.0f,  bc1, bc2, 7.9f);
        }

        double train_loss = ep_loss / double(ep_cnt);
        double val_loss = eval_loss_range(n_train, n_total);
        if (val_loss < best_val_loss) {
            best_val_loss = val_loss;
            best_base = base_w; best_bucket = bucket_w;
            best_ft_b = ft_b; best_out_w = out_w; best_out_b = out_b;
        }
        double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::cout << "  Epoch " << std::setw(2) << ep << "/" << epochs
                  << " | lr=" << std::fixed << std::setprecision(5) << lr
                  << " | train_loss=" << std::setprecision(6) << train_loss
                  << " | val_loss=" << val_loss
                  << " | " << std::setprecision(1) << sec << "s" << std::endl;
    }

    // Fold virtual base_w + bucket_w into single quantized ft_weights[6144][768] (ZERO runtime cost!)
    auto net = std::make_unique<nnue::Network>();
    for (int kb = 0; kb < N_KB; ++kb) {
        for (int bf = 0; bf < BASE; ++bf) {
            int f = kb * BASE + bf;
            for (int h = 0; h < HID; ++h) {
                float eff = best_base[bf * HID + h] + best_bucket[f * HID + h];
                int q = int(std::lround(std::clamp(eff, -1.98f, 1.98f) * float(nnue::QA)));
                net->ft_weights[f][h] = int16_t(std::clamp(q, -32000, 32000));
            }
        }
    }
    for (int h = 0; h < HID; ++h) {
        int q = int(std::lround(best_ft_b[h] * float(nnue::QA)));
        net->ft_bias[h] = int16_t(std::clamp(q, -32000, 32000));
    }
    for (int ob = 0; ob < N_OB; ++ob) {
        for (int i = 0; i < OUT_W; ++i) {
            int q = int(std::lround(best_out_w[ob * OUT_W + i] * float(nnue::QB)));
            net->out_weights[ob][i] = int16_t(std::clamp(q, -127, 127));
        }
        net->out_bias[ob] = int32_t(std::lround(best_out_b[ob] * float(nnue::QA * nnue::QB)));
    }

    if (!net->save(out_path)) {
        std::cerr << "[train_nnue v5] Failed to save: " << out_path << std::endl;
        return 1;
    }
    std::cout << "[train_nnue v5] Saved Factorized 8-KB SCReLU NNUE -> " << out_path
              << " (best_val_loss=" << std::fixed << std::setprecision(6) << best_val_loss << ")" << std::endl;
    return 0;
}
