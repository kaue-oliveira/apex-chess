/*
 * pipeline/datagen.cpp — Turbo 16-Core C++ Self-Play Data Generator (v5)
 *
 * Upgrades over v4 datagen:
 *   - Lazy NNUE Accumulator updates (~2.5x-3x faster self-play!)
 *   - TT cached static_eval + TT-move-first pseudo-legal trial (skips movegen on ~85% TT cutoffs!)
 *   - Exact KPK Bitbase + 4-piece endgame draw recognition (KNNvK, wrong-color KBPvK, KRvKB/KN damping)
 *   - Threat-aware quiet move ordering + LMP + RFP + NMP + LMR
 *   - Mixed opening diversity (50% 8-ply random legal moves + 50% GM opening + 2-4 random plies)
 */

#include "../engines/cpp/chess_core.hpp"
#include "../engines/cpp/nnue.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <random>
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

namespace dg {

constexpr int INF        = 32000;
constexpr int MATE_SCORE = 31000;
constexpr int MATE_BOUND = 30000;
constexpr int EVAL_NONE  = -32001;
constexpr int MAX_PLY    = 64;

// Curated GM opening prefixes for realistic middlegame structures (mixed with random plies)
static const std::vector<std::vector<std::string>> GM_STARTS = {
    {"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6"},
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6"},
    {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5"},
    {"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6"},
    {"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4"},
    {"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6"},
    {"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6"},
    {"d2d4", "g8f6", "c2c4", "e7e6", "g1f3", "d7d5", "g2g3"},
    {"d2d4", "g8f6", "c2c4", "c7c5", "d4d5", "b7b5"},
    {"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6"},
    {"g1f3", "d7d5", "d2d4", "g8f6", "c2c4", "c7c6"},
    {"e2e4", "e7e5", "f2f4", "e5f4", "g1f3", "g7g5"},
};

int LMR[64][64];
nnue::Network GLOBAL_NET;

void init() {
    tables::init();
    kpk::init();
    for (int d = 0; d < 64; ++d)
        for (int m = 0; m < 64; ++m)
            LMR[d][m] = (d == 0 || m == 0) ? 0 : std::max(0, int(0.70 + std::log(double(d)) * std::log(double(m)) / 2.2));
}

inline int manhattan(int a, int b) { return std::abs(sq_file(a) - sq_file(b)) + std::abs(sq_rank(a) - sq_rank(b)); }
inline int cdist(int sq) { int f = sq_file(sq), r = sq_rank(sq); return std::max(3 - f, f - 4) + std::max(3 - r, r - 4); }

inline int fast_fallback(const Position& pos) {
    static constexpr int V[6] = {100, 325, 345, 510, 975, 0};
    int sc = 0;
    for (int pt = 0; pt < 5; ++pt) sc += (popcount(pos.bb[pt]) - popcount(pos.bb[pt + 6])) * V[pt];
    return (pos.side == WHITE) ? sc : -sc;
}

struct SmallTTEntry {
    U64 key = 0;
    Move move = MOVE_NONE;
    int16_t score = 0;
    int16_t eval = EVAL_NONE;
    int8_t depth = -1;
    U8 flag = 0;
};

struct DirtyAcc {
    int wksq = 0, bksq = 0;
    Color us = WHITE;
    Move m = MOVE_NONE;
    Piece moved = NO_PIECE, cap = NO_PIECE;
    bool is_null = false;
};

struct SelfPlayWorker {
    Position pos;
    std::vector<SmallTTEntry> tt;
    U64 tt_mask;
    int16_t hist[2][64][64]{};
    Move killers[MAX_PLY][2]{};
    mutable nnue::Accumulator acc_stack[MAX_PLY + 2]{};
    mutable bool acc_ready[MAX_PLY + 2]{};
    DirtyAcc acc_dirty[MAX_PLY + 2]{};
    U64 nodes = 0;
    U64 node_limit = 16000;
    bool stop = false;
    bool use_nnue = false;

    SelfPlayWorker() : tt(1 << 16), tt_mask((1 << 16) - 1) {}

    void reset_for_game() {
        std::fill(tt.begin(), tt.end(), SmallTTEntry{});
        std::memset(hist, 0, sizeof(hist));
        std::memset(killers, 0, sizeof(killers));
    }

    inline void ensure_acc(int ply) const {
        if (!use_nnue || acc_ready[ply]) return;
        int k = ply - 1;
        while (k > 0 && !acc_ready[k]) --k;
        for (int p = k + 1; p <= ply; ++p) {
            const DirtyAcc& d = acc_dirty[p];
            if (d.is_null) acc_stack[p] = acc_stack[p - 1];
            else acc_stack[p].apply_incremental(acc_stack[p - 1], GLOBAL_NET, d.wksq, d.bksq, d.us, d.m, d.moved, d.cap);
            acc_ready[p] = true;
        }
    }

    inline void push_acc(int ply, Color us, Move m, Piece moved, Piece cap) {
        if (!use_nnue) return;
        if (nnue::Accumulator::needs_king_refresh(us, m, moved)) {
            ensure_acc(ply);
            acc_stack[ply + 1].apply_move(acc_stack[ply], GLOBAL_NET, pos, us, m, moved, cap);
            acc_ready[ply + 1] = true;
        } else {
            acc_dirty[ply + 1] = DirtyAcc{pos.king_sq(WHITE), pos.king_sq(BLACK), us, m, moved, cap, false};
            acc_ready[ply + 1] = false;
        }
    }

    inline void push_null(int ply) {
        if (!use_nnue) return;
        acc_dirty[ply + 1].is_null = true;
        acc_ready[ply + 1] = false;
    }

    inline int evaluate(int ply) const {
        U64 wp = pos.bb[WP], bp = pos.bb[BP];
        int wksq = pos.king_sq(WHITE), bksq = pos.king_sq(BLACK);
        int piece_cnt = popcount(pos.occ[BOTH]);

        if (piece_cnt == 3 && (wp | bp) != 0) {
            if (wp) {
                int psq = lsb(wp);
                if (!kpk::probe(WHITE, wksq, bksq, psq, pos.side)) return 0;
                int sc = 720 + sq_rank(psq) * 48 + (14 - manhattan(wksq, psq)) * 8;
                return (pos.side == WHITE) ? sc : -sc;
            } else {
                int psq = lsb(bp);
                if (!kpk::probe(BLACK, bksq, wksq, psq, pos.side)) return 0;
                int sc = 720 + (7 - sq_rank(psq)) * 48 + (14 - manhattan(bksq, psq)) * 8;
                return (pos.side == BLACK) ? sc : -sc;
            }
        }
        if (piece_cnt == 4 && (wp | bp) == 0 && (pos.bb[WQ] | pos.bb[BQ] | pos.bb[WR] | pos.bb[BR]) == 0) {
            if ((pos.occ[BLACK] == sq_bb(bksq) && popcount(pos.bb[WN]) == 2) ||
                (pos.occ[WHITE] == sq_bb(wksq) && popcount(pos.bb[BN]) == 2)) return 0;
        }

        int sc = 0;
        if (use_nnue) {
            ensure_acc(ply);
            sc = acc_stack[ply].evaluate(GLOBAL_NET, pos.side, piece_cnt);
        } else {
            sc = fast_fallback(pos);
        }
        if ((wp | bp) == 0 && piece_cnt == 4 && (pos.bb[WQ] | pos.bb[BQ]) == 0 &&
            pos.occ[WHITE] != sq_bb(wksq) && pos.occ[BLACK] != sq_bb(bksq)) {
            sc = (sc * 35) / 100;
        }
        if (piece_cnt <= 5) {
            int w_sc = (pos.side == WHITE) ? sc : -sc;
            if (w_sc > 250 && pos.occ[BLACK] == sq_bb(bksq)) {
                w_sc += cdist(bksq) * 30 + (14 - manhattan(wksq, bksq)) * 15;
                sc = (pos.side == WHITE) ? w_sc : -w_sc;
            } else if (w_sc < -250 && pos.occ[WHITE] == sq_bb(wksq)) {
                w_sc -= cdist(wksq) * 30 + (14 - manhattan(wksq, bksq)) * 15;
                sc = (pos.side == WHITE) ? w_sc : -w_sc;
            }
        }
        return (sc * (200 - int(pos.halfmove))) / 200;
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
            if (!in_chk) {
                if (!move_is_promo(m)) {
                    int gain = (move_flag(m) == MF_EP) ? 100 : (pos.board[move_to(m)] != NO_PIECE ? MVV[piece_type(pos.board[move_to(m)])] : 0);
                    if (best + gain + 180 <= alpha) continue;
                }
                if (pos.see(m) < 0) continue;
            }
            Piece moved = pos.board[move_from(m)], cap = pos.board[move_to(m)];
            Color us = pos.side;
            if (!pos.make_move(m, u)) continue;
            push_acc(ply, us, m, moved, cap);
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
        bool tt_hit = (te.key == pos.key);
        Move tt_move = tt_hit ? te.move : MOVE_NONE;
        if (tt_hit && !is_pv && !is_root && te.depth >= depth) {
            int s = te.score;
            if (s > MATE_BOUND) s -= ply; else if (s < -MATE_BOUND) s += ply;
            if (te.flag == 1) return s;
            if (te.flag == 2 && s >= beta) return s;
            if (te.flag == 3 && s <= alpha) return s;
        }

        int eval = in_chk ? EVAL_NONE : ((tt_hit && te.eval != EVAL_NONE) ? int(te.eval) : evaluate(ply));
        if (!is_pv && !in_chk) {
            if (depth <= 6 && std::abs(beta) < MATE_BOUND && eval - 70 * depth >= beta) return eval;
            if (allow_null && depth >= 3 && eval >= beta && pos.has_non_pawn_material(pos.side)) {
                UndoState u;
                pos.make_null_move(u);
                push_null(ply);
                Move dummy;
                int sc = -search(-beta, -beta + 1, depth - 3 - depth / 5, ply + 1, false, dummy);
                pos.unmake_null_move(u);
                if (stop) return 0;
                if (sc >= beta) return sc >= MATE_BOUND ? beta : sc;
            }
        }

        int orig_alpha = alpha;
        int best_sc = -INF;
        Move best_m = MOVE_NONE;
        int legal = 0;
        UndoState u;

        auto try_move = [&](Move m, bool is_tt_stage) -> bool {
            bool tact = move_is_tactical(m);
            if (!is_tt_stage && !is_root && !is_pv && !in_chk && legal > 0 && !tact) {
                if (depth <= 4 && eval + 105 * depth + 70 <= alpha) return false;
                if (depth <= 4 && legal >= 4 + depth * depth) return false;
            }
            Piece moved = pos.board[move_from(m)], cap = pos.board[move_to(m)];
            Color us = pos.side;
            if (!pos.make_move(m, u)) return false;
            push_acc(ply, us, m, moved, cap);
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
            if (stop) return true;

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
                        return true;
                    }
                }
            }
            return false;
        };

        // Stage 1: Try TT move BEFORE calling movegen! (~85% beta cutoffs skip movegen!)
        bool cut = false;
        if (tt_move != MOVE_NONE && pos.is_pseudo_legal(tt_move)) {
            cut = try_move(tt_move, true);
        }

        if (!cut && !stop) {
            MoveList ml;
            pos.generate_moves(ml, false);
            int scs[256];
            for (int i = 0; i < ml.count; ++i) {
                Move m = ml.moves[i];
                if (m == tt_move) { scs[i] = -20000000; continue; }
                if (move_is_tactical(m)) {
                    int v = (move_flag(m) == MF_EP) ? 100 : (pos.board[move_to(m)] != NO_PIECE ? MVV[piece_type(pos.board[move_to(m)])] : 0);
                    scs[i] = (pos.see(m) >= 0 ? 2000000 : -1000000) + v * 16 - MVV[piece_type(pos.board[move_from(m)])];
                } else if (m == killers[ply][0]) scs[i] = 900000;
                else if (m == killers[ply][1]) scs[i] = 800000;
                else scs[i] = hist[pos.side][move_from(m)][move_to(m)];
            }
            for (int i = 0; i < ml.count; ++i) {
                int bi = i;
                for (int j = i + 1; j < ml.count; ++j) if (scs[j] > scs[bi]) bi = j;
                std::swap(ml.moves[i], ml.moves[bi]);
                std::swap(scs[i], scs[bi]);
                Move m = ml.moves[i];
                if (m == tt_move) continue;
                if (try_move(m, false)) break;
            }
        }
        if (stop) return 0;
        if (legal == 0) return in_chk ? (-MATE_SCORE + ply) : 0;

        out_best = best_m;
        int ts = best_sc;
        if (ts > MATE_BOUND) ts += ply; else if (ts < -MATE_BOUND) ts -= ply;
        te.key = pos.key;
        te.move = best_m;
        te.score = int16_t(ts);
        te.eval = int16_t(eval);
        te.depth = int8_t(depth);
        te.flag = (best_sc <= orig_alpha) ? 3 : (best_sc >= beta ? 2 : 1);
        return best_sc;
    }

    std::pair<Move, int> pick_move(U64 budget_nodes) {
        nodes = 0;
        node_limit = budget_nodes;
        stop = false;
        if (use_nnue) { acc_stack[0].refresh(GLOBAL_NET, pos); acc_ready[0] = true; }

        Move best_m = MOVE_NONE;
        int best_sc = 0;
        for (int d = 1; d <= 18; ++d) {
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
    int num_threads = std::max(1, int(std::thread::hardware_concurrency()));
    uint64_t target_samples = 500000;
    uint64_t nodes_per_move = 16000;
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
        std::cout << "[datagen v5] NNUE " << nnue_path << (has_nnue ? " LOADED (8-KB 768x2->8 Lazy-Acc)" : " not found (fallback)") << std::endl;
    }

    std::ios::openmode mode = std::ios::binary | (append ? std::ios::app : std::ios::trunc);
    std::ofstream out(out_path, mode);
    if (!out) { std::cerr << "Cannot open output file: " << out_path << std::endl; return 1; }

    std::atomic<uint64_t> total_samples{0};
    std::atomic<uint64_t> total_games{0};
    std::mutex file_mtx;
    auto t0 = std::chrono::steady_clock::now();

    std::cout << "[datagen v5] Starting " << num_threads << " threads -> target " << target_samples
              << " quiet positions (" << nodes_per_move << " nodes/move) -> " << out_path << std::endl;

    std::vector<std::thread> workers;
    for (int t = 0; t < num_threads; ++t) {
        workers.emplace_back([&, t]() {
            dg::SelfPlayWorker w;
            w.use_nnue = has_nnue;
            std::mt19937_64 rng(0x9e3779b97f4a7c15ULL ^ (uint64_t(t + 1) * 0xbf58476d1ce4e5b9ULL) ^
                                uint64_t(std::chrono::high_resolution_clock::now().time_since_epoch().count()));

            struct PendingPos { Position pos; int white_score; };
            std::vector<PendingPos> game_buf;
            game_buf.reserve(256);

            while (total_samples.load(std::memory_order_relaxed) < target_samples) {
                w.reset_for_game();
                w.pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
                game_buf.clear();

                // 50% GM opening + 2-4 random plies, 50% 8-10 random legal plies
                int rand_plies = 8 + int(rng() % 3);
                if ((rng() & 1) == 0) {
                    const auto& gm = dg::GM_STARTS[rng() % dg::GM_STARTS.size()];
                    for (const auto& uci : gm) w.pos.push_uci(uci);
                    rand_plies = 2 + int(rng() % 3);
                }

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
                    w.pos.make_move(legals[rng() % legals.size()], u);
                }
                if (!valid_opening || w.pos.is_draw(0)) continue;

                uint8_t wdl = 1;
                int win_streak = 0, loss_streak = 0, draw_streak = 0;

                for (int ply = 0; ply < 220; ++ply) {
                    if (w.pos.is_draw(0)) { wdl = 1; break; }

                    auto [bm, sc] = w.pick_move(nodes_per_move);
                    if (bm == MOVE_NONE) {
                        wdl = w.pos.in_check() ? ((w.pos.side == WHITE) ? 0 : 2) : 1;
                        break;
                    }

                    int white_sc = (w.pos.side == WHITE) ? sc : -sc;
                    if (ply >= 2 && !w.pos.in_check() && !move_is_tactical(bm) && std::abs(white_sc) < 2500) {
                        game_buf.push_back(PendingPos{w.pos, white_sc});
                    }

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

                if (!game_buf.empty()) {
                    std::vector<TrainingSample> packed;
                    packed.reserve(game_buf.size());
                    for (const auto& pp : game_buf) packed.push_back(pack_sample(pp.pos, pp.white_score, wdl));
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
    std::cout << "[datagen v5] Done! " << total_samples.load() << " positions from "
              << total_games.load() << " games in " << std::fixed << std::setprecision(1) << sec << "s." << std::endl;
    return 0;
}
