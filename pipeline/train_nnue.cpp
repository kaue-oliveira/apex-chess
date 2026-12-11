/*
 * pipeline/train_nnue.cpp — AVX2/FMA Multi-Threaded C++ SCReLU NNUE v4 Trainer
 *
 * Trains our (4 King Buckets x 768 -> 512) x 2 -> 8 Output Buckets SCReLU NNUE:
 *  - Horizontal King Mirroring + 4 King Buckets + 8 Material-Phase Output Buckets
 *  - Hand-written AVX2/FMA inner loops (8 floats/instruction across all CPU cores!)
 *  - Sparse Feature Transformer backprop (only active pieces updated per position)
 *  - Exact Bullet/Stockfish Sigmoid-MSE Loss blending search score + game WDL
 *  - AdamW + Cosine Annealing + exact int16 quantization (|out_w_q| <= 127 for madd_epi16!)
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
#include <random>
#include <string>
#include <thread>
#include <vector>

#if defined(__AVX2__)
#include <immintrin.h>
#define TR_AVX2 1
#else
#define TR_AVX2 0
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

constexpr int INP   = nnue::INPUT_SIZE;          // 3072
constexpr int HID   = nnue::HIDDEN_SIZE;         // 512
constexpr int N_OB  = nnue::NUM_OUTPUT_BUCKETS;  // 8
constexpr int OUT_W = 2 * HID;                   // 1024

struct Gradients {
    std::vector<float> ft_w;
    std::vector<float> ft_b;
    std::vector<float> out_w; // N_OB * OUT_W
    float out_b[N_OB]{};
    double loss_sum = 0.0;

    Gradients() : ft_w(INP * HID, 0.0f), ft_b(HID, 0.0f), out_w(N_OB * OUT_W, 0.0f) {}

    void zero() {
        std::fill(ft_w.begin(), ft_w.end(), 0.0f);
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

inline float sigmoidf(float x) {
    return 1.0f / (1.0f + std::exp(-x));
}

inline void vec_add(float* __restrict__ dst, const float* __restrict__ src, int n) {
#if TR_AVX2
    for (int i = 0; i < n; i += 8) {
        __m256 a = _mm256_loadu_ps(dst + i);
        __m256 b = _mm256_loadu_ps(src + i);
        _mm256_storeu_ps(dst + i, _mm256_add_ps(a, b));
    }
#else
    for (int i = 0; i < n; ++i) dst[i] += src[i];
#endif
}

inline void extract_features(const TrainingSample& s, int* wf, int* bf, int& nfeat, int& ob) {
    U64 b = s.occ;
    int sqs[32];
    Piece pcs[32];
    int wksq = 4, bksq = 60;
    nfeat = 0;
    while (b && nfeat < 32) {
        int sq = pop_lsb(b);
        uint8_t raw = (nfeat & 1) ? (s.pcs[nfeat >> 1] >> 4) : (s.pcs[nfeat >> 1] & 0xF);
        Piece pc = Piece(raw);
        sqs[nfeat] = sq;
        pcs[nfeat] = pc;
        if (pc == WK) wksq = sq;
        else if (pc == BK) bksq = sq;
        nfeat++;
    }
    ob = nnue::output_bucket(nfeat);
    for (int i = 0; i < nfeat; ++i) {
        wf[i] = nnue::feature_idx(WHITE, wksq, pcs[i], sqs[i]);
        bf[i] = nnue::feature_idx(BLACK, bksq, pcs[i], sqs[i]);
    }
}

void adam_step(
    float* w,
    const float* g,
    AdamState& st,
    size_t n,
    float lr,
    float inv_batch,
    float wd,
    float bc1,
    float bc2,
    float clamp_val
) {
    constexpr float b1 = 0.9f, b2 = 0.999f, eps = 1e-8f;
    for (size_t i = 0; i < n; ++i) {
        float gi = g[i] * inv_batch;
        st.m[i] = b1 * st.m[i] + (1.0f - b1) * gi;
        st.v[i] = b2 * st.v[i] + (1.0f - b2) * gi * gi;
        float mh = st.m[i] / bc1;
        float vh = st.v[i] / bc2;
        float wi = w[i] * (1.0f - lr * wd) - lr * mh / (std::sqrt(vh) + eps);
        w[i] = std::clamp(wi, -clamp_val, clamp_val);
    }
}

int main(int argc, char** argv) {
    std::string data_path = "data/selfplay.bin";
    std::string out_path  = "data/valkyrie.nnue";
    std::string init_path = "";
    int epochs = 30;
    int batch_size = 8192;
    int num_threads = std::max(1, int(std::thread::hardware_concurrency()));
    float lr_start = 0.0045f;
    float lr_end   = 0.00025f;
    float wdl_lambda = 0.35f;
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
    if (!in) { std::cerr << "[train_nnue] Cannot open: " << data_path << std::endl; return 1; }
    size_t fsize = size_t(in.tellg());
    size_t n_total = fsize / sizeof(TrainingSample);
    in.seekg(0);
    std::vector<TrainingSample> samples(n_total);
    in.read(reinterpret_cast<char*>(samples.data()), std::streamsize(n_total * sizeof(TrainingSample)));
    in.close();

    if (n_total < 1000) { std::cerr << "[train_nnue] Too few samples: " << n_total << std::endl; return 1; }

    std::mt19937_64 rng(seed);
    std::shuffle(samples.begin(), samples.end(), rng);

    size_t n_val = std::clamp<size_t>(n_total / 25, 2000, 25000);
    size_t n_train = n_total - n_val;

    std::cout << "[train_nnue v4] Loaded " << n_total << " positions (" << n_train << " train, " << n_val
              << " val) | arch=(4x768->512)x2->8 | threads=" << num_threads
              << " epochs=" << epochs << " wdl=" << wdl_lambda << std::endl;

    std::vector<float> ft_w(INP * HID, 0.0f);
    std::vector<float> ft_b(HID, 0.0f);
    std::vector<float> out_w(N_OB * OUT_W, 0.0f);
    std::vector<float> out_b(N_OB, 0.0f);

    nnue::Network warm;
    if (!init_path.empty() && warm.load(init_path)) {
        std::cout << "[train_nnue v4] Warm-starting from " << init_path << std::endl;
        for (int f = 0; f < INP; ++f)
            for (int h = 0; h < HID; ++h)
                ft_w[f * HID + h] = float(warm.ft_weights[f][h]) / float(nnue::QA);
        for (int h = 0; h < HID; ++h) ft_b[h] = float(warm.ft_bias[h]) / float(nnue::QA);
        for (int ob = 0; ob < N_OB; ++ob) {
            for (int i = 0; i < OUT_W; ++i)
                out_w[ob * OUT_W + i] = float(warm.out_weights[ob][i]) / float(nnue::QB);
            out_b[ob] = float(warm.out_bias[ob]) / float(nnue::QA * nnue::QB);
        }
    } else {
        std::normal_distribution<float> d_ft(0.0f, 1.0f / std::sqrt(32.0f * float(HID)));
        std::normal_distribution<float> d_out(0.0f, 1.0f / std::sqrt(float(OUT_W)));
        // Shared initial base across all 4 king buckets so rare buckets start warm!
        for (int bf = 0; bf < nnue::BASE_FEATURES; ++bf) {
            for (int h = 0; h < HID; ++h) {
                float val = d_ft(rng);
                for (int kb = 0; kb < nnue::NUM_KING_BUCKETS; ++kb) {
                    ft_w[(kb * nnue::BASE_FEATURES + bf) * HID + h] = val;
                }
            }
        }
        for (float& x : ft_b) x = 0.05f;
        for (int i = 0; i < OUT_W; ++i) {
            float val = d_out(rng);
            for (int ob = 0; ob < N_OB; ++ob) out_w[ob * OUT_W + i] = val;
        }
    }

    AdamState st_ft_w(ft_w.size()), st_ft_b(ft_b.size()), st_out_w(out_w.size()), st_out_b(out_b.size());
    std::vector<Gradients> tgrads(num_threads);
    std::vector<size_t> order(n_train);
    for (size_t i = 0; i < n_train; ++i) order[i] = i;

    int step = 0;
    double best_val_loss = 1e9;
    std::vector<float> best_ft_w = ft_w, best_ft_b = ft_b, best_out_w = out_w, best_out_b = out_b;

    auto eval_loss_range = [&](size_t start, size_t end) -> double {
        double total = 0.0;
        alignas(32) float hw[HID], hb[HID];
        int wf[32], bf[32], nf = 0, ob = 0;
        for (size_t idx = start; idx < end; ++idx) {
            const TrainingSample& s = samples[idx];
            extract_features(s, wf, bf, nf, ob);
            std::memcpy(hw, ft_b.data(), HID * sizeof(float));
            std::memcpy(hb, ft_b.data(), HID * sizeof(float));
            for (int k = 0; k < nf; ++k) {
                vec_add(hw, &ft_w[wf[k] * HID], HID);
                vec_add(hb, &ft_w[bf[k] * HID], HID);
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
                    int wf[32], bf[32], nf = 0, ob = 0;

                    for (size_t k = s0; k < s1; ++k) {
                        const TrainingSample& s = samples[order[k]];
                        extract_features(s, wf, bf, nf, ob);

                        std::memcpy(hw, ft_b.data(), HID * sizeof(float));
                        std::memcpy(hb, ft_b.data(), HID * sizeof(float));
                        for (int j = 0; j < nf; ++j) {
                            vec_add(hw, &ft_w[wf[j] * HID], HID);
                            vec_add(hb, &ft_w[bf[j] * HID], HID);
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
                            vec_add(&g.ft_w[wf[j] * HID], dw, HID);
                            vec_add(&g.ft_w[bf[j] * HID], db, HID);
                        }
                    }
                });
            }
            for (auto& th : threads) th.join();

            Gradients& total_g = tgrads[0];
            for (int t = 1; t < num_threads; ++t) {
                total_g.loss_sum += tgrads[t].loss_sum;
                for (int ob = 0; ob < N_OB; ++ob) total_g.out_b[ob] += tgrads[t].out_b[ob];
                vec_add(total_g.out_w.data(), tgrads[t].out_w.data(), int(total_g.out_w.size()));
                vec_add(total_g.ft_b.data(),  tgrads[t].ft_b.data(),  int(total_g.ft_b.size()));
                vec_add(total_g.ft_w.data(),  tgrads[t].ft_w.data(),  int(total_g.ft_w.size()));
            }

            ep_loss += total_g.loss_sum;
            ep_cnt += bsz;

            step++;
            float bc1 = 1.0f - std::pow(0.9f, float(step));
            float bc2 = 1.0f - std::pow(0.999f, float(step));
            float inv_b = 1.0f / float(bsz);

            // Clamp ft_w to [-1.98, 1.98] and out_w to [-1.98, 1.98] (|out_w_q| <= 127 -> exact int16 madd_epi16!)
            adam_step(ft_w.data(), total_g.ft_w.data(), st_ft_w, ft_w.size(), lr, inv_b, 1e-4f, bc1, bc2, 1.98f);
            adam_step(ft_b.data(), total_g.ft_b.data(), st_ft_b, ft_b.size(), lr, inv_b, 0.0f,  bc1, bc2, 1.98f);
            adam_step(out_w.data(), total_g.out_w.data(), st_out_w, out_w.size(), lr, inv_b, 1e-4f, bc1, bc2, 1.98f);
            adam_step(out_b.data(), total_g.out_b, st_out_b, out_b.size(), lr, inv_b, 0.0f, bc1, bc2, 7.9f);
        }

        double train_loss = ep_loss / double(ep_cnt);
        double val_loss = eval_loss_range(n_train, n_total);
        if (val_loss < best_val_loss) {
            best_val_loss = val_loss;
            best_ft_w = ft_w; best_ft_b = ft_b; best_out_w = out_w; best_out_b = out_b;
        }
        double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::cout << "  Epoch " << std::setw(2) << ep << "/" << epochs
                  << " | lr=" << std::fixed << std::setprecision(5) << lr
                  << " | train_loss=" << std::setprecision(6) << train_loss
                  << " | val_loss=" << val_loss
                  << " | " << std::setprecision(1) << sec << "s" << std::endl;
    }

    nnue::Network net;
    for (int f = 0; f < INP; ++f) {
        for (int h = 0; h < HID; ++h) {
            int q = int(std::lround(best_ft_w[f * HID + h] * float(nnue::QA)));
            net.ft_weights[f][h] = int16_t(std::clamp(q, -32000, 32000));
        }
    }
    for (int h = 0; h < HID; ++h) {
        int q = int(std::lround(best_ft_b[h] * float(nnue::QA)));
        net.ft_bias[h] = int16_t(std::clamp(q, -32000, 32000));
    }
    for (int ob = 0; ob < N_OB; ++ob) {
        for (int i = 0; i < OUT_W; ++i) {
            int q = int(std::lround(best_out_w[ob * OUT_W + i] * float(nnue::QB)));
            net.out_weights[ob][i] = int16_t(std::clamp(q, -127, 127));
        }
        net.out_bias[ob] = int32_t(std::lround(best_out_b[ob] * float(nnue::QA * nnue::QB)));
    }

    if (!net.save(out_path)) {
        std::cerr << "[train_nnue v4] Failed to save: " << out_path << std::endl;
        return 1;
    }
    std::cout << "[train_nnue v4] Saved quantized King-Bucketed SCReLU NNUE -> " << out_path
              << " (best_val_loss=" << std::fixed << std::setprecision(6) << best_val_loss << ")" << std::endl;
    return 0;
}
