/*
 * pipeline/train_nnue.cpp — 100% Hand-Crafted Multi-Threaded C++ SCReLU NNUE Trainer
 *
 * Trains our (768 -> 256)x2 -> 1 perspective SCReLU NNUE using:
 *  - Exact Bullet/Stockfish Sigmoid-MSE Loss blending deep search score + game WDL
 *  - Sparse Feature Transformer backprop (only active ~20-32 piece features updated)
 *  - Multi-threaded parallel batch gradient reduction across all CPU cores
 *  - AdamW optimizer with Cosine Annealing learning rate schedule & weight clamping
 *  - Exact int16 quantization matching engines/cpp/nnue.hpp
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

constexpr int INP = nnue::INPUT_SIZE;    // 768
constexpr int HID = nnue::HIDDEN_SIZE;   // 256
constexpr int OUT_W = 2 * HID;           // 512

struct Gradients {
    std::vector<float> ft_w;
    std::vector<float> ft_b;
    std::vector<float> out_w;
    float out_b = 0.0f;
    double loss_sum = 0.0;

    Gradients() : ft_w(INP * HID, 0.0f), ft_b(HID, 0.0f), out_w(OUT_W, 0.0f) {}

    void zero() {
        std::fill(ft_w.begin(), ft_w.end(), 0.0f);
        std::fill(ft_b.begin(), ft_b.end(), 0.0f);
        std::fill(out_w.begin(), out_w.end(), 0.0f);
        out_b = 0.0f;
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

inline void extract_features(const TrainingSample& s, int* wf, int* bf, int& nfeat) {
    U64 b = s.occ;
    nfeat = 0;
    while (b && nfeat < 32) {
        int sq = pop_lsb(b);
        uint8_t raw = (nfeat & 1) ? (s.pcs[nfeat >> 1] >> 4) : (s.pcs[nfeat >> 1] & 0xF);
        Piece pc = Piece(raw);
        wf[nfeat] = nnue::feature_idx(WHITE, pc, sq);
        bf[nfeat] = nnue::feature_idx(BLACK, pc, sq);
        nfeat++;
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
    int epochs = 25;
    int batch_size = 4096;
    int num_threads = std::max(1, int(std::thread::hardware_concurrency()));
    float lr_start = 0.004f;
    float lr_end   = 0.0003f;
    float wdl_lambda = 0.35f; // blend 35% game outcome WDL + 65% deep search score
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

    // Load dataset
    std::ifstream in(data_path, std::ios::binary | std::ios::ate);
    if (!in) {
        std::cerr << "[train_nnue] Cannot open dataset: " << data_path << std::endl;
        return 1;
    }
    size_t fsize = size_t(in.tellg());
    size_t n_total = fsize / sizeof(TrainingSample);
    in.seekg(0);
    std::vector<TrainingSample> samples(n_total);
    in.read(reinterpret_cast<char*>(samples.data()), std::streamsize(n_total * sizeof(TrainingSample)));
    in.close();

    if (n_total < 1000) {
        std::cerr << "[train_nnue] Too few samples: " << n_total << std::endl;
        return 1;
    }

    std::mt19937_64 rng(seed);
    std::shuffle(samples.begin(), samples.end(), rng);

    size_t n_val = std::max<size_t>(1000, n_total / 20);
    size_t n_train = n_total - n_val;

    std::cout << "[train_nnue] Loaded " << n_total << " positions (" << n_train << " train, " << n_val
              << " val) | threads=" << num_threads << " epochs=" << epochs << " wdl=" << wdl_lambda << std::endl;

    // Initialize float32 weights (Kaiming/Xavier init or warm-start from existing .nnue)
    std::vector<float> ft_w(INP * HID, 0.0f);
    std::vector<float> ft_b(HID, 0.0f);
    std::vector<float> out_w(OUT_W, 0.0f);
    float out_b = 0.0f;

    nnue::Network warm;
    if (!init_path.empty() && warm.load(init_path)) {
        std::cout << "[train_nnue] Warm-starting from " << init_path << std::endl;
        for (int f = 0; f < INP; ++f)
            for (int h = 0; h < HID; ++h)
                ft_w[f * HID + h] = float(warm.ft_weights[f][h]) / float(nnue::QA);
        for (int h = 0; h < HID; ++h) ft_b[h] = float(warm.ft_bias[h]) / float(nnue::QA);
        for (int i = 0; i < OUT_W; ++i) out_w[i] = float(warm.out_weights[i]) / float(nnue::QB);
        out_b = float(warm.out_bias) / float(nnue::QA * nnue::QB);
    } else {
        std::normal_distribution<float> d_ft(0.0f, 1.0f / std::sqrt(32.0f * float(HID)));
        std::normal_distribution<float> d_out(0.0f, 1.0f / std::sqrt(float(OUT_W)));
        for (float& x : ft_w) x = d_ft(rng);
        for (float& x : ft_b) x = 0.05f;
        for (float& x : out_w) x = d_out(rng);
        out_b = 0.0f;
    }

    AdamState st_ft_w(ft_w.size()), st_ft_b(ft_b.size()), st_out_w(out_w.size()), st_out_b(1);
    std::vector<Gradients> tgrads(num_threads);
    std::vector<size_t> order(n_train);
    for (size_t i = 0; i < n_train; ++i) order[i] = i;

    int step = 0;
    double best_val_loss = 1e9;
    std::vector<float> best_ft_w = ft_w, best_ft_b = ft_b, best_out_w = out_w;
    float best_out_b = out_b;

    auto eval_loss_range = [&](size_t start, size_t end) -> double {
        double total = 0.0;
        float hw[HID], hb[HID];
        int wf[32], bf[32], nf = 0;
        for (size_t idx = start; idx < end; ++idx) {
            const TrainingSample& s = samples[idx];
            extract_features(s, wf, bf, nf);
            std::memcpy(hw, ft_b.data(), HID * sizeof(float));
            std::memcpy(hb, ft_b.data(), HID * sizeof(float));
            for (int k = 0; k < nf; ++k) {
                const float* roww = &ft_w[wf[k] * HID];
                const float* rowb = &ft_w[bf[k] * HID];
                for (int h = 0; h < HID; ++h) {
                    hw[h] += roww[h];
                    hb[h] += rowb[h];
                }
            }
            const float* us_h = (s.stm == WHITE) ? hw : hb;
            const float* th_h = (s.stm == WHITE) ? hb : hw;
            float z = out_b;
            for (int h = 0; h < HID; ++h) {
                float a = std::clamp(us_h[h], 0.0f, 1.0f);
                float b = std::clamp(th_h[h], 0.0f, 1.0f);
                z += (a * a) * out_w[h] + (b * b) * out_w[HID + h];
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
                    float hw[HID], hb[HID], dus[HID], dth[HID];
                    int wf[32], bf[32], nf = 0;

                    for (size_t k = s0; k < s1; ++k) {
                        const TrainingSample& s = samples[order[k]];
                        extract_features(s, wf, bf, nf);

                        std::memcpy(hw, ft_b.data(), HID * sizeof(float));
                        std::memcpy(hb, ft_b.data(), HID * sizeof(float));
                        for (int j = 0; j < nf; ++j) {
                            const float* roww = &ft_w[wf[j] * HID];
                            const float* rowb = &ft_w[bf[j] * HID];
                            for (int h = 0; h < HID; ++h) {
                                hw[h] += roww[h];
                                hb[h] += rowb[h];
                            }
                        }

                        const float* us_h = (s.stm == WHITE) ? hw : hb;
                        const float* th_h = (s.stm == WHITE) ? hb : hw;

                        float z = out_b;
                        for (int h = 0; h < HID; ++h) {
                            float a = std::clamp(us_h[h], 0.0f, 1.0f);
                            float b = std::clamp(th_h[h], 0.0f, 1.0f);
                            z += (a * a) * out_w[h] + (b * b) * out_w[HID + h];
                        }

                        float pred = sigmoidf(z);
                        float stm_sc = (s.stm == WHITE) ? float(s.score) : float(-s.score);
                        float stm_wdl = (s.stm == WHITE) ? (s.wdl * 0.5f) : ((2 - s.wdl) * 0.5f);
                        float tgt = wdl_lambda * stm_wdl + (1.0f - wdl_lambda) * sigmoidf(stm_sc / float(nnue::EVAL_SCALE));

                        float diff = pred - tgt;
                        g.loss_sum += double(diff * diff);
                        float dz = 2.0f * diff * pred * (1.0f - pred);
                        g.out_b += dz;

                        for (int h = 0; h < HID; ++h) {
                            float au = std::clamp(us_h[h], 0.0f, 1.0f);
                            float at = std::clamp(th_h[h], 0.0f, 1.0f);
                            g.out_w[h]       += dz * (au * au);
                            g.out_w[HID + h] += dz * (at * at);

                            float du = (us_h[h] > 0.0f && us_h[h] < 1.0f) ? (dz * out_w[h] * 2.0f * us_h[h]) : 0.0f;
                            float dt = (th_h[h] > 0.0f && th_h[h] < 1.0f) ? (dz * out_w[HID + h] * 2.0f * th_h[h]) : 0.0f;
                            dus[h] = du;
                            dth[h] = dt;
                            g.ft_b[h] += du + dt;
                        }

                        const float* dw = (s.stm == WHITE) ? dus : dth;
                        const float* db = (s.stm == WHITE) ? dth : dus;
                        for (int j = 0; j < nf; ++j) {
                            float* gw = &g.ft_w[wf[j] * HID];
                            float* gb = &g.ft_w[bf[j] * HID];
                            for (int h = 0; h < HID; ++h) {
                                gw[h] += dw[h];
                                gb[h] += db[h];
                            }
                        }
                    }
                });
            }
            for (auto& th : threads) th.join();

            // Reduce gradients into tgrads[0]
            Gradients& total_g = tgrads[0];
            for (int t = 1; t < num_threads; ++t) {
                total_g.loss_sum += tgrads[t].loss_sum;
                total_g.out_b += tgrads[t].out_b;
                for (size_t i = 0; i < total_g.out_w.size(); ++i) total_g.out_w[i] += tgrads[t].out_w[i];
                for (size_t i = 0; i < total_g.ft_b.size(); ++i) total_g.ft_b[i] += tgrads[t].ft_b[i];
                for (size_t i = 0; i < total_g.ft_w.size(); ++i) total_g.ft_w[i] += tgrads[t].ft_w[i];
            }

            ep_loss += total_g.loss_sum;
            ep_cnt += bsz;

            step++;
            float bc1 = 1.0f - std::pow(0.9f, float(step));
            float bc2 = 1.0f - std::pow(0.999f, float(step));
            float inv_b = 1.0f / float(bsz);

            adam_step(ft_w.data(), total_g.ft_w.data(), st_ft_w, ft_w.size(), lr, inv_b, 1e-4f, bc1, bc2, 1.98f);
            adam_step(ft_b.data(), total_g.ft_b.data(), st_ft_b, ft_b.size(), lr, inv_b, 0.0f,  bc1, bc2, 1.98f);
            adam_step(out_w.data(), total_g.out_w.data(), st_out_w, out_w.size(), lr, inv_b, 1e-4f, bc1, bc2, 7.9f);
            adam_step(&out_b, &total_g.out_b, st_out_b, 1, lr, inv_b, 0.0f, bc1, bc2, 7.9f);
        }

        double train_loss = ep_loss / double(ep_cnt);
        double val_loss = eval_loss_range(n_train, n_total);
        if (val_loss < best_val_loss) {
            best_val_loss = val_loss;
            best_ft_w = ft_w;
            best_ft_b = ft_b;
            best_out_w = out_w;
            best_out_b = out_b;
        }
        double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::cout << "  Epoch " << std::setw(2) << ep << "/" << epochs
                  << " | lr=" << std::fixed << std::setprecision(5) << lr
                  << " | train_loss=" << std::setprecision(6) << train_loss
                  << " | val_loss=" << val_loss
                  << " | " << std::setprecision(1) << sec << "s" << std::endl;
    }

    // Quantize best weights into exact nnue::Network binary format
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
    for (int i = 0; i < OUT_W; ++i) {
        int q = int(std::lround(best_out_w[i] * float(nnue::QB)));
        net.out_weights[i] = int16_t(std::clamp(q, -32000, 32000));
    }
    net.out_bias = int32_t(std::lround(best_out_b * float(nnue::QA * nnue::QB)));

    if (!net.save(out_path)) {
        std::cerr << "[train_nnue] Failed to save network to: " << out_path << std::endl;
        return 1;
    }
    std::cout << "[train_nnue] Saved quantized SCReLU NNUE -> " << out_path
              << " (best_val_loss=" << std::fixed << std::setprecision(6) << best_val_loss << ")" << std::endl;
    return 0;
}
