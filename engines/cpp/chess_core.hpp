#pragma once
/*
 * chess_core.hpp — 100% hand-crafted 64-bit Bitboard Chess Core
 *
 * Features:
 *  - Full FIDE chess rules (castling, en passant, promotions, 50-move rule,
 *    repetition detection, insufficient material)
 *  - Hardware BMI2 _pext_u64 sliding attack generation (with portable fallback)
 *  - Incremental Zobrist hashing (full key + pawn-only key)
 *  - Fast pseudo-legal & legal move generation + tactical (captures/promos) generator
 *  - Static Exchange Evaluation (SEE)
 *  - FEN & UCI move parser/serializer + Perft verifier
 */

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#if defined(__BMI2__) && !defined(DISABLE_BMI2)
#include <immintrin.h>
#define USE_PEXT 1
#else
#define USE_PEXT 0
#endif

namespace chess {

using U64 = uint64_t;
using U32 = uint32_t;
using U16 = uint16_t;
using U8  = uint8_t;

enum Color : int { WHITE = 0, BLACK = 1, BOTH = 2 };
enum PieceType : int { PAWN = 0, KNIGHT = 1, BISHOP = 2, ROOK = 3, QUEEN = 4, KING = 5, NO_PT = 6 };
enum Piece : int {
    WP = 0, WN = 1, WB = 2, WR = 3, WQ = 4, WK = 5,
    BP = 6, BN = 7, BB = 8, BR = 9, BQ = 10, BK = 11,
    NO_PIECE = 12
};

inline constexpr Color operator~(Color c) { return Color(c ^ 1); }
inline constexpr Piece make_piece(Color c, PieceType pt) { return Piece(c * 6 + pt); }
inline constexpr PieceType piece_type(Piece p) { return p == NO_PIECE ? NO_PT : PieceType(p % 6); }
inline constexpr Color piece_color(Piece p) { return Color(p / 6); }

inline constexpr int sq_file(int sq) { return sq & 7; }
inline constexpr int sq_rank(int sq) { return sq >> 3; }
inline constexpr int make_sq(int f, int r) { return (r << 3) | f; }
inline constexpr int flip_sq(int sq) { return sq ^ 56; }
inline constexpr U64 sq_bb(int sq) { return 1ULL << sq; }

inline int lsb(U64 b) { return __builtin_ctzll(b); }
inline int msb(U64 b) { return 63 - __builtin_clzll(b); }
inline int pop_lsb(U64& b) {
    int s = __builtin_ctzll(b);
    b &= b - 1;
    return s;
}
inline int popcount(U64 b) { return __builtin_popcountll(b); }

constexpr U64 FILE_A = 0x0101010101010101ULL;
constexpr U64 FILE_B = FILE_A << 1;
constexpr U64 FILE_C = FILE_A << 2;
constexpr U64 FILE_D = FILE_A << 3;
constexpr U64 FILE_E = FILE_A << 4;
constexpr U64 FILE_F = FILE_A << 5;
constexpr U64 FILE_G = FILE_A << 6;
constexpr U64 FILE_H = FILE_A << 7;

constexpr U64 RANK_1 = 0x00000000000000FFULL;
constexpr U64 RANK_2 = RANK_1 << 8;
constexpr U64 RANK_3 = RANK_1 << 16;
constexpr U64 RANK_4 = RANK_1 << 24;
constexpr U64 RANK_5 = RANK_1 << 32;
constexpr U64 RANK_6 = RANK_1 << 40;
constexpr U64 RANK_7 = RANK_1 << 48;
constexpr U64 RANK_8 = RANK_1 << 56;

constexpr U64 FILE_MASKS[8] = {FILE_A, FILE_B, FILE_C, FILE_D, FILE_E, FILE_F, FILE_G, FILE_H};
constexpr U64 RANK_MASKS[8] = {RANK_1, RANK_2, RANK_3, RANK_4, RANK_5, RANK_6, RANK_7, RANK_8};
constexpr U64 LIGHT_SQUARES = 0x55AA55AA55AA55AAULL;
constexpr U64 DARK_SQUARES  = 0xAA55AA55AA55AA55ULL;

// Move encoding (16-bit):
// bits 0-5:   from square (0..63)
// bits 6-11:  to square (0..63)
// bits 12-15: flags
//   0: quiet
//   1: double pawn push
//   2: king castle
//   3: queen castle
//   4: capture
//   5: ep capture
//   8: knight promo
//   9: bishop promo
//   10: rook promo
//   11: queen promo
//   12: knight promo capture
//   13: bishop promo capture
//   14: rook promo capture
//   15: queen promo capture
using Move = U16;
constexpr Move MOVE_NONE = 0;

enum MoveFlag : U16 {
    MF_QUIET = 0,
    MF_DOUBLE_PUSH = 1,
    MF_KCASTLE = 2,
    MF_QCASTLE = 3,
    MF_CAPTURE = 4,
    MF_EP = 5,
    MF_PROMO_N = 8,
    MF_PROMO_B = 9,
    MF_PROMO_R = 10,
    MF_PROMO_Q = 11,
    MF_PROMO_CAP_N = 12,
    MF_PROMO_CAP_B = 13,
    MF_PROMO_CAP_R = 14,
    MF_PROMO_CAP_Q = 15
};

inline constexpr Move encode_move(int from, int to, U16 flag = MF_QUIET) {
    return Move((from & 63) | ((to & 63) << 6) | (flag << 12));
}
inline constexpr int move_from(Move m) { return m & 63; }
inline constexpr int move_to(Move m) { return (m >> 6) & 63; }
inline constexpr U16 move_flag(Move m) { return (m >> 12) & 15; }
inline constexpr bool move_is_capture(Move m) { return (move_flag(m) & 4) != 0; }
inline constexpr bool move_is_promo(Move m) { return (move_flag(m) & 8) != 0; }
inline constexpr bool move_is_tactical(Move m) { return (move_flag(m) & 12) != 0; }
inline constexpr PieceType move_promo_pt(Move m) { return PieceType((move_flag(m) & 3) + 1); }

inline std::string move_to_uci(Move m) {
    if (m == MOVE_NONE) return "0000";
    int f = move_from(m), t = move_to(m);
    std::string s;
    s += char('a' + sq_file(f));
    s += char('1' + sq_rank(f));
    s += char('a' + sq_file(t));
    s += char('1' + sq_rank(t));
    if (move_is_promo(m)) {
        static const char pc[4] = {'n', 'b', 'r', 'q'};
        s += pc[move_flag(m) & 3];
    }
    return s;
}

// ============================================================
// Attack Tables & Zobrist Keys
// ============================================================
namespace tables {

inline U64 KNIGHT_ATK[64];
inline U64 KING_ATK[64];
inline U64 PAWN_ATK[2][64];
inline U64 BETWEEN_BB[64][64];
inline U64 LINE_BB[64][64];
inline U64 PASSED_MASK[2][64];
inline U64 ADJACENT_FILES[8];
inline U64 FORWARD_RANKS[2][8];

inline U64 ROOK_MASK[64];
inline U64 BISHOP_MASK[64];

#if USE_PEXT
inline int ROOK_OFFSET[64];
inline int BISHOP_OFFSET[64];
inline std::vector<U64> ROOK_TABLE;
inline std::vector<U64> BISHOP_TABLE;
#endif

// Zobrist keys
inline U64 ZOB_PIECE[12][64];
inline U64 ZOB_CASTLE[16];
inline U64 ZOB_EP[65]; // 64 = no ep
inline U64 ZOB_SIDE;

// Castling rights mask per square
inline U8 CASTLE_MASK[64];

inline U64 splitmix64(U64& state) {
    U64 z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

inline U64 rook_attacks_slow(int sq, U64 occ) {
    U64 atk = 0;
    int f = sq_file(sq), r = sq_rank(sq);
    for (int rr = r + 1; rr < 8; ++rr) { U64 b = sq_bb(make_sq(f, rr)); atk |= b; if (occ & b) break; }
    for (int rr = r - 1; rr >= 0; --rr) { U64 b = sq_bb(make_sq(f, rr)); atk |= b; if (occ & b) break; }
    for (int ff = f + 1; ff < 8; ++ff) { U64 b = sq_bb(make_sq(ff, r)); atk |= b; if (occ & b) break; }
    for (int ff = f - 1; ff >= 0; --ff) { U64 b = sq_bb(make_sq(ff, r)); atk |= b; if (occ & b) break; }
    return atk;
}

inline U64 bishop_attacks_slow(int sq, U64 occ) {
    U64 atk = 0;
    int f = sq_file(sq), r = sq_rank(sq);
    for (int ff = f + 1, rr = r + 1; ff < 8 && rr < 8; ++ff, ++rr) { U64 b = sq_bb(make_sq(ff, rr)); atk |= b; if (occ & b) break; }
    for (int ff = f - 1, rr = r + 1; ff >= 0 && rr < 8; --ff, ++rr) { U64 b = sq_bb(make_sq(ff, rr)); atk |= b; if (occ & b) break; }
    for (int ff = f + 1, rr = r - 1; ff < 8 && rr >= 0; ++ff, --rr) { U64 b = sq_bb(make_sq(ff, rr)); atk |= b; if (occ & b) break; }
    for (int ff = f - 1, rr = r - 1; ff >= 0 && rr >= 0; --ff, --rr) { U64 b = sq_bb(make_sq(ff, rr)); atk |= b; if (occ & b) break; }
    return atk;
}

inline U64 rook_mask_calc(int sq) {
    U64 m = 0;
    int f = sq_file(sq), r = sq_rank(sq);
    for (int rr = r + 1; rr < 7; ++rr) m |= sq_bb(make_sq(f, rr));
    for (int rr = r - 1; rr > 0; --rr) m |= sq_bb(make_sq(f, rr));
    for (int ff = f + 1; ff < 7; ++ff) m |= sq_bb(make_sq(ff, r));
    for (int ff = f - 1; ff > 0; --ff) m |= sq_bb(make_sq(ff, r));
    return m;
}

inline U64 bishop_mask_calc(int sq) {
    U64 m = 0;
    int f = sq_file(sq), r = sq_rank(sq);
    for (int ff = f + 1, rr = r + 1; ff < 7 && rr < 7; ++ff, ++rr) m |= sq_bb(make_sq(ff, rr));
    for (int ff = f - 1, rr = r + 1; ff > 0 && rr < 7; --ff, ++rr) m |= sq_bb(make_sq(ff, rr));
    for (int ff = f + 1, rr = r - 1; ff < 7 && rr > 0; ++ff, --rr) m |= sq_bb(make_sq(ff, rr));
    for (int ff = f - 1, rr = r - 1; ff > 0 && rr > 0; --ff, --rr) m |= sq_bb(make_sq(ff, rr));
    return m;
}

inline bool initialized = false;

inline void init() {
    if (initialized) return;
    initialized = true;

    // Knight, King, Pawn attacks
    static const int kn_df[8] = {-2,-1,1,2,2,1,-1,-2};
    static const int kn_dr[8] = {-1,-2,-2,-1,1,2,2,1};
    for (int sq = 0; sq < 64; ++sq) {
        int f = sq_file(sq), r = sq_rank(sq);
        U64 ka = 0, na = 0;
        for (int i = 0; i < 8; ++i) {
            int nf = f + kn_df[i], nr = r + kn_dr[i];
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) na |= sq_bb(make_sq(nf, nr));
        }
        for (int df = -1; df <= 1; ++df) {
            for (int dr = -1; dr <= 1; ++dr) {
                if (df == 0 && dr == 0) continue;
                int nf = f + df, nr = r + dr;
                if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) ka |= sq_bb(make_sq(nf, nr));
            }
        }
        KNIGHT_ATK[sq] = na;
        KING_ATK[sq] = ka;

        U64 wpa = 0, bpa = 0;
        if (r < 7) {
            if (f > 0) wpa |= sq_bb(make_sq(f - 1, r + 1));
            if (f < 7) wpa |= sq_bb(make_sq(f + 1, r + 1));
        }
        if (r > 0) {
            if (f > 0) bpa |= sq_bb(make_sq(f - 1, r - 1));
            if (f < 7) bpa |= sq_bb(make_sq(f + 1, r - 1));
        }
        PAWN_ATK[WHITE][sq] = wpa;
        PAWN_ATK[BLACK][sq] = bpa;

        CASTLE_MASK[sq] = 15;
    }
    CASTLE_MASK[0]  = 15 & ~2;  // a1 -> WQ
    CASTLE_MASK[4]  = 15 & ~3;  // e1 -> WK, WQ
    CASTLE_MASK[7]  = 15 & ~1;  // h1 -> WK
    CASTLE_MASK[56] = 15 & ~8;  // a8 -> BQ
    CASTLE_MASK[60] = 15 & ~12; // e8 -> BK, BQ
    CASTLE_MASK[63] = 15 & ~4;  // h8 -> BK

    for (int f = 0; f < 8; ++f) {
        ADJACENT_FILES[f] = (f > 0 ? FILE_MASKS[f - 1] : 0ULL) | (f < 7 ? FILE_MASKS[f + 1] : 0ULL);
    }
    for (int r = 0; r < 8; ++r) {
        U64 wf = 0, bf = 0;
        for (int rr = r + 1; rr < 8; ++rr) wf |= RANK_MASKS[rr];
        for (int rr = r - 1; rr >= 0; --rr) bf |= RANK_MASKS[rr];
        FORWARD_RANKS[WHITE][r] = wf;
        FORWARD_RANKS[BLACK][r] = bf;
    }
    for (int sq = 0; sq < 64; ++sq) {
        int f = sq_file(sq), r = sq_rank(sq);
        U64 span = FILE_MASKS[f] | ADJACENT_FILES[f];
        PASSED_MASK[WHITE][sq] = span & FORWARD_RANKS[WHITE][r];
        PASSED_MASK[BLACK][sq] = span & FORWARD_RANKS[BLACK][r];
    }

    // Line & Between bitboards
    for (int s1 = 0; s1 < 64; ++s1) {
        for (int s2 = 0; s2 < 64; ++s2) {
            BETWEEN_BB[s1][s2] = 0;
            LINE_BB[s1][s2] = 0;
            if (s1 == s2) continue;
            U64 r1 = rook_attacks_slow(s1, 0), r2 = rook_attacks_slow(s2, 0);
            if (r1 & sq_bb(s2)) {
                LINE_BB[s1][s2] = (r1 & r2) | sq_bb(s1) | sq_bb(s2);
                BETWEEN_BB[s1][s2] = rook_attacks_slow(s1, sq_bb(s2)) & rook_attacks_slow(s2, sq_bb(s1));
            }
            U64 b1 = bishop_attacks_slow(s1, 0), b2 = bishop_attacks_slow(s2, 0);
            if (b1 & sq_bb(s2)) {
                LINE_BB[s1][s2] = (b1 & b2) | sq_bb(s1) | sq_bb(s2);
                BETWEEN_BB[s1][s2] = bishop_attacks_slow(s1, sq_bb(s2)) & bishop_attacks_slow(s2, sq_bb(s1));
            }
        }
    }

    // PEXT slider tables (102,400 rook entries + 5,248 bishop entries = ~860 KB total!)
    for (int sq = 0; sq < 64; ++sq) {
        ROOK_MASK[sq] = rook_mask_calc(sq);
        BISHOP_MASK[sq] = bishop_mask_calc(sq);
    }

#if USE_PEXT
    int r_total = 0, b_total = 0;
    for (int sq = 0; sq < 64; ++sq) {
        ROOK_OFFSET[sq] = r_total;
        r_total += 1 << popcount(ROOK_MASK[sq]);
        BISHOP_OFFSET[sq] = b_total;
        b_total += 1 << popcount(BISHOP_MASK[sq]);
    }
    ROOK_TABLE.resize(r_total);
    BISHOP_TABLE.resize(b_total);
    for (int sq = 0; sq < 64; ++sq) {
        U64 rmask = ROOK_MASK[sq];
        U64 sub = 0;
        do {
            U64 idx = _pext_u64(sub, rmask);
            ROOK_TABLE[ROOK_OFFSET[sq] + idx] = rook_attacks_slow(sq, sub);
            sub = (sub - rmask) & rmask;
        } while (sub);

        U64 bmask = BISHOP_MASK[sq];
        sub = 0;
        do {
            U64 idx = _pext_u64(sub, bmask);
            BISHOP_TABLE[BISHOP_OFFSET[sq] + idx] = bishop_attacks_slow(sq, sub);
            sub = (sub - bmask) & bmask;
        } while (sub);
    }
#endif

    // Deterministic Zobrist keys
    U64 seed = 0x517cc1b727220a95ULL;
    for (int p = 0; p < 12; ++p)
        for (int sq = 0; sq < 64; ++sq)
            ZOB_PIECE[p][sq] = splitmix64(seed);
    for (int c = 0; c < 16; ++c) ZOB_CASTLE[c] = splitmix64(seed);
    for (int ep = 0; ep < 65; ++ep) ZOB_EP[ep] = splitmix64(seed);
    ZOB_SIDE = splitmix64(seed);
}

inline U64 rook_attacks(int sq, U64 occ) {
#if USE_PEXT
    return ROOK_TABLE[ROOK_OFFSET[sq] + _pext_u64(occ, ROOK_MASK[sq])];
#else
    return rook_attacks_slow(sq, occ);
#endif
}

inline U64 bishop_attacks(int sq, U64 occ) {
#if USE_PEXT
    return BISHOP_TABLE[BISHOP_OFFSET[sq] + _pext_u64(occ, BISHOP_MASK[sq])];
#else
    return bishop_attacks_slow(sq, occ);
#endif
}

inline U64 queen_attacks(int sq, U64 occ) {
    return rook_attacks(sq, occ) | bishop_attacks(sq, occ);
}

} // namespace tables

// ============================================================
// Board Representation
// ============================================================
struct UndoState {
    U64 key;
    U64 pawn_key;
    U64 nonpawn_key[2];
    U8 castle;
    U8 ep_sq; // 64 = none
    U16 halfmove;
    Piece captured;
};

struct MoveList {
    Move moves[256];
    int count = 0;
    inline void add(Move m) { moves[count++] = m; }
};

class Position {
public:
    U64 bb[12]{};
    U64 occ[3]{}; // WHITE, BLACK, BOTH
    Piece board[64]{};
    Color side = WHITE;
    U8 castle = 0; // bit0=WK, bit1=WQ, bit2=BK, bit3=BQ
    U8 ep_sq = 64; // 64 = none
    U16 halfmove = 0;
    U16 fullmove = 1;
    U64 key = 0;
    U64 pawn_key = 0;
    U64 nonpawn_key[2] = {0, 0};

    std::vector<U64> history_keys;

    Position() {
        tables::init();
        set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    }

    void clear() {
        std::memset(bb, 0, sizeof(bb));
        std::memset(occ, 0, sizeof(occ));
        for (int i = 0; i < 64; ++i) board[i] = NO_PIECE;
        side = WHITE;
        castle = 0;
        ep_sq = 64;
        halfmove = 0;
        fullmove = 1;
        key = 0;
        pawn_key = 0;
        nonpawn_key[0] = 0;
        nonpawn_key[1] = 0;
        history_keys.clear();
    }

    bool set_fen(const std::string& fen) {
        clear();
        std::istringstream ss(fen);
        std::string placement, turn_s, cast_s, ep_s;
        if (!(ss >> placement >> turn_s >> cast_s >> ep_s)) return false;

        int r = 7, f = 0;
        for (char c : placement) {
            if (c == '/') { r--; f = 0; }
            else if (c >= '1' && c <= '8') { f += (c - '0'); }
            else {
                Piece p = NO_PIECE;
                switch (c) {
                    case 'P': p = WP; break; case 'N': p = WN; break; case 'B': p = WB; break;
                    case 'R': p = WR; break; case 'Q': p = WQ; break; case 'K': p = WK; break;
                    case 'p': p = BP; break; case 'n': p = BN; break; case 'b': p = BB; break;
                    case 'r': p = BR; break; case 'q': p = BQ; break; case 'k': p = BK; break;
                    default: return false;
                }
                int sq = make_sq(f, r);
                board[sq] = p;
                bb[p] |= sq_bb(sq);
                occ[piece_color(p)] |= sq_bb(sq);
                f++;
            }
        }
        occ[BOTH] = occ[WHITE] | occ[BLACK];

        side = (turn_s == "b") ? BLACK : WHITE;
        castle = 0;
        for (char c : cast_s) {
            if (c == 'K') castle |= 1;
            else if (c == 'Q') castle |= 2;
            else if (c == 'k') castle |= 4;
            else if (c == 'q') castle |= 8;
        }
        ep_sq = 64;
        if (ep_s != "-" && ep_s.size() == 2) {
            int ef = ep_s[0] - 'a', er = ep_s[1] - '1';
            if (ef >= 0 && ef < 8 && er >= 0 && er < 8) ep_sq = make_sq(ef, er);
        }
        int hm = 0, fm = 1;
        if (ss >> hm) halfmove = U16(hm);
        if (ss >> fm) fullmove = U16(fm);

        recompute_keys();
        history_keys.reserve(512);
        history_keys.push_back(key);
        return true;
    }

    void recompute_keys() {
        key = 0;
        pawn_key = 0;
        nonpawn_key[0] = 0;
        nonpawn_key[1] = 0;
        for (int sq = 0; sq < 64; ++sq) {
            Piece p = board[sq];
            if (p != NO_PIECE) {
                U64 zk = tables::ZOB_PIECE[p][sq];
                key ^= zk;
                if (p == WP || p == BP) pawn_key ^= zk;
                else nonpawn_key[piece_color(p)] ^= zk;
            }
        }
        key ^= tables::ZOB_CASTLE[castle];
        key ^= tables::ZOB_EP[ep_sq];
        if (side == BLACK) key ^= tables::ZOB_SIDE;
    }

    inline int king_sq(Color c) const {
        return lsb(bb[make_piece(c, KING)]);
    }

    inline U64 pieces(Color c, PieceType pt) const {
        return bb[make_piece(c, pt)];
    }

    inline bool has_non_pawn_material(Color c) const {
        return (pieces(c, KNIGHT) | pieces(c, BISHOP) | pieces(c, ROOK) | pieces(c, QUEEN)) != 0;
    }

    // Is square `sq` attacked by side `attacker`?
    inline bool is_attacked_by(int sq, Color attacker, U64 occupied) const {
        if (tables::PAWN_ATK[~attacker][sq] & pieces(attacker, PAWN)) return true;
        if (tables::KNIGHT_ATK[sq] & pieces(attacker, KNIGHT)) return true;
        if (tables::KING_ATK[sq] & pieces(attacker, KING)) return true;
        U64 bq = pieces(attacker, BISHOP) | pieces(attacker, QUEEN);
        if (tables::bishop_attacks(sq, occupied) & bq) return true;
        U64 rq = pieces(attacker, ROOK) | pieces(attacker, QUEEN);
        if (tables::rook_attacks(sq, occupied) & rq) return true;
        return false;
    }

    inline bool is_attacked_by(int sq, Color attacker) const {
        return is_attacked_by(sq, attacker, occ[BOTH]);
    }

    inline bool in_check(Color c) const {
        return is_attacked_by(king_sq(c), ~c, occ[BOTH]);
    }

    inline bool in_check() const {
        return in_check(side);
    }

    inline U64 attackers_to(int sq, U64 occupied) const {
        return (tables::PAWN_ATK[BLACK][sq] & bb[WP])
             | (tables::PAWN_ATK[WHITE][sq] & bb[BP])
             | (tables::KNIGHT_ATK[sq] & (bb[WN] | bb[BN]))
             | (tables::KING_ATK[sq] & (bb[WK] | bb[BK]))
             | (tables::bishop_attacks(sq, occupied) & (bb[WB] | bb[BB] | bb[WQ] | bb[BQ]))
             | (tables::rook_attacks(sq, occupied) & (bb[WR] | bb[BR] | bb[WQ] | bb[BQ]));
    }

    // Make move (returns false if own king is left in check, automatically unmaking it!)
    inline bool make_move(Move m, UndoState& u) {
        u.key = key;
        u.pawn_key = pawn_key;
        u.nonpawn_key[0] = nonpawn_key[0];
        u.nonpawn_key[1] = nonpawn_key[1];
        u.castle = castle;
        u.ep_sq = ep_sq;
        u.halfmove = halfmove;

        int from = move_from(m);
        int to = move_to(m);
        U16 flag = move_flag(m);
        Color us = side;
        Color them = ~us;
        Piece moved = board[from];
        Piece cap = board[to];
        u.captured = cap;

        // XOR out old castle & ep
        key ^= tables::ZOB_CASTLE[castle];
        key ^= tables::ZOB_EP[ep_sq];
        ep_sq = 64;

        U64 from_bb = sq_bb(from);
        U64 to_bb = sq_bb(to);

        // Remove moved piece from `from`
        bb[moved] ^= from_bb;
        occ[us] ^= from_bb;
        board[from] = NO_PIECE;
        key ^= tables::ZOB_PIECE[moved][from];
        if (piece_type(moved) == PAWN) pawn_key ^= tables::ZOB_PIECE[moved][from];
        else nonpawn_key[us] ^= tables::ZOB_PIECE[moved][from];

        // Handle capture
        if (flag == MF_EP) {
            int cap_sq = (us == WHITE) ? (to - 8) : (to + 8);
            Piece ep_pawn = make_piece(them, PAWN);
            U64 cap_bb = sq_bb(cap_sq);
            bb[ep_pawn] ^= cap_bb;
            occ[them] ^= cap_bb;
            board[cap_sq] = NO_PIECE;
            key ^= tables::ZOB_PIECE[ep_pawn][cap_sq];
            pawn_key ^= tables::ZOB_PIECE[ep_pawn][cap_sq];
            u.captured = ep_pawn;
        } else if (cap != NO_PIECE) {
            bb[cap] ^= to_bb;
            occ[them] ^= to_bb;
            key ^= tables::ZOB_PIECE[cap][to];
            if (piece_type(cap) == PAWN) pawn_key ^= tables::ZOB_PIECE[cap][to];
            else nonpawn_key[them] ^= tables::ZOB_PIECE[cap][to];
        }

        // Place moved/promoted piece on `to`
        Piece placed = move_is_promo(m) ? make_piece(us, move_promo_pt(m)) : moved;
        bb[placed] ^= to_bb;
        occ[us] ^= to_bb;
        board[to] = placed;
        key ^= tables::ZOB_PIECE[placed][to];
        if (piece_type(placed) == PAWN) pawn_key ^= tables::ZOB_PIECE[placed][to];
        else nonpawn_key[us] ^= tables::ZOB_PIECE[placed][to];

        // Handle castling rook movement
        if (flag == MF_KCASTLE) {
            int rf = (us == WHITE) ? 7 : 63;
            int rt = (us == WHITE) ? 5 : 61;
            Piece rook = make_piece(us, ROOK);
            U64 r_bb = sq_bb(rf) | sq_bb(rt);
            bb[rook] ^= r_bb;
            occ[us] ^= r_bb;
            board[rf] = NO_PIECE;
            board[rt] = rook;
            U64 rk = tables::ZOB_PIECE[rook][rf] ^ tables::ZOB_PIECE[rook][rt];
            key ^= rk;
            nonpawn_key[us] ^= rk;
        } else if (flag == MF_QCASTLE) {
            int rf = (us == WHITE) ? 0 : 56;
            int rt = (us == WHITE) ? 3 : 59;
            Piece rook = make_piece(us, ROOK);
            U64 r_bb = sq_bb(rf) | sq_bb(rt);
            bb[rook] ^= r_bb;
            occ[us] ^= r_bb;
            board[rf] = NO_PIECE;
            board[rt] = rook;
            U64 rk = tables::ZOB_PIECE[rook][rf] ^ tables::ZOB_PIECE[rook][rt];
            key ^= rk;
            nonpawn_key[us] ^= rk;
        } else if (flag == MF_DOUBLE_PUSH) {
            ep_sq = U8((us == WHITE) ? (from + 8) : (from - 8));
        }

        occ[BOTH] = occ[WHITE] | occ[BLACK];
        castle &= tables::CASTLE_MASK[from] & tables::CASTLE_MASK[to];
        halfmove = (piece_type(moved) == PAWN || cap != NO_PIECE || flag == MF_EP) ? 0 : U16(halfmove + 1);
        if (us == BLACK) fullmove++;

        side = them;
        key ^= tables::ZOB_CASTLE[castle];
        key ^= tables::ZOB_EP[ep_sq];
        key ^= tables::ZOB_SIDE;

        if (in_check(us)) {
            unmake_move(m, u);
            return false;
        }
        history_keys.push_back(key);
        return true;
    }

    inline void unmake_move(Move m, const UndoState& u, bool pop_hist = false) {
        if (pop_hist && !history_keys.empty()) history_keys.pop_back();
        Color them = side;
        Color us = ~them;
        side = us;
        if (us == BLACK) fullmove--;

        int from = move_from(m);
        int to = move_to(m);
        U16 flag = move_flag(m);

        U64 from_bb = sq_bb(from);
        U64 to_bb = sq_bb(to);

        Piece placed = board[to];
        Piece moved = move_is_promo(m) ? make_piece(us, PAWN) : placed;

        bb[placed] ^= to_bb;
        occ[us] ^= to_bb;
        board[to] = NO_PIECE;

        bb[moved] ^= from_bb;
        occ[us] ^= from_bb;
        board[from] = moved;

        if (flag == MF_EP) {
            int cap_sq = (us == WHITE) ? (to - 8) : (to + 8);
            Piece ep_pawn = make_piece(them, PAWN);
            U64 cap_bb = sq_bb(cap_sq);
            bb[ep_pawn] ^= cap_bb;
            occ[them] ^= cap_bb;
            board[cap_sq] = ep_pawn;
        } else if (u.captured != NO_PIECE) {
            bb[u.captured] ^= to_bb;
            occ[them] ^= to_bb;
            board[to] = u.captured;
        }

        if (flag == MF_KCASTLE) {
            int rf = (us == WHITE) ? 7 : 63;
            int rt = (us == WHITE) ? 5 : 61;
            Piece rook = make_piece(us, ROOK);
            U64 r_bb = sq_bb(rf) | sq_bb(rt);
            bb[rook] ^= r_bb;
            occ[us] ^= r_bb;
            board[rt] = NO_PIECE;
            board[rf] = rook;
        } else if (flag == MF_QCASTLE) {
            int rf = (us == WHITE) ? 0 : 56;
            int rt = (us == WHITE) ? 3 : 59;
            Piece rook = make_piece(us, ROOK);
            U64 r_bb = sq_bb(rf) | sq_bb(rt);
            bb[rook] ^= r_bb;
            occ[us] ^= r_bb;
            board[rt] = NO_PIECE;
            board[rf] = rook;
        }

        occ[BOTH] = occ[WHITE] | occ[BLACK];
        key = u.key;
        pawn_key = u.pawn_key;
        nonpawn_key[0] = u.nonpawn_key[0];
        nonpawn_key[1] = u.nonpawn_key[1];
        castle = u.castle;
        ep_sq = u.ep_sq;
        halfmove = u.halfmove;
    }

    // Convenience helper for make/unmake with automatic history pop
    inline void unmake_legal_move(Move m, const UndoState& u) {
        unmake_move(m, u, true);
    }

    inline void make_null_move(UndoState& u) {
        u.key = key;
        u.pawn_key = pawn_key;
        u.castle = castle;
        u.ep_sq = ep_sq;
        u.halfmove = halfmove;
        u.captured = NO_PIECE;

        key ^= tables::ZOB_EP[ep_sq];
        ep_sq = 64;
        key ^= tables::ZOB_EP[64];
        side = ~side;
        key ^= tables::ZOB_SIDE;
        halfmove++;
        history_keys.push_back(key);
    }

    inline void unmake_null_move(const UndoState& u) {
        if (!history_keys.empty()) history_keys.pop_back();
        side = ~side;
        key = u.key;
        pawn_key = u.pawn_key;
        castle = u.castle;
        ep_sq = u.ep_sq;
        halfmove = u.halfmove;
    }

    // Check repetition / 50-move / insufficient material draw
    inline bool is_draw(int search_ply) const {
        if (halfmove >= 100) return true;
        // Repetition check: look back up to halfmove plies in steps of 2
        int n = int(history_keys.size());
        int limit = std::max(0, n - 1 - int(halfmove));
        int reps = 0;
        for (int i = n - 3; i >= limit; i -= 2) {
            if (history_keys[i] == key) {
                // Inside search tree (i >= root), 2-fold is enough to score as draw;
                // across game history, require 3-fold (2 previous occurrences)
                if (i >= n - 1 - search_ply) return true;
                if (++reps >= 2) return true;
            }
        }
        // Insufficient material (K vs K, K+N vs K, K+B vs K)
        if ((bb[WP] | bb[BP] | bb[WR] | bb[BR] | bb[WQ] | bb[BQ]) == 0) {
            int minors = popcount(bb[WN] | bb[BN] | bb[WB] | bb[BB]);
            if (minors <= 1) return true;
            if (minors == 2 && bb[WN] == 0 && bb[BN] == 0) {
                // K+B vs K+B on same color squares
                U64 bishops = bb[WB] | bb[BB];
                if ((bishops & LIGHT_SQUARES) == 0 || (bishops & DARK_SQUARES) == 0)
                    return true;
            }
        }
        return false;
    }

    // Pseudo-legal move generator (tactical_only = captures + promotions)
    void generate_moves(MoveList& ml, bool tactical_only = false) const {
        ml.count = 0;
        Color us = side;
        Color them = ~us;
        U64 own = occ[us];
        U64 enemy = occ[them];
        U64 empty = ~occ[BOTH];

        // 1. Pawns
        U64 pawns = pieces(us, PAWN);
        if (us == WHITE) {
            U64 promo_rank = pawns & RANK_7;
            U64 normal = pawns & ~RANK_7;

            if (!tactical_only) {
                U64 push1 = (normal << 8) & empty;
                U64 push2 = ((push1 & RANK_3) << 8) & empty;
                while (push1) { int to = pop_lsb(push1); ml.add(encode_move(to - 8, to, MF_QUIET)); }
                while (push2) { int to = pop_lsb(push2); ml.add(encode_move(to - 16, to, MF_DOUBLE_PUSH)); }
            }
            // Normal captures
            U64 capL = ((normal & ~FILE_A) << 7) & enemy;
            U64 capR = ((normal & ~FILE_H) << 9) & enemy;
            while (capL) { int to = pop_lsb(capL); ml.add(encode_move(to - 7, to, MF_CAPTURE)); }
            while (capR) { int to = pop_lsb(capR); ml.add(encode_move(to - 9, to, MF_CAPTURE)); }

            // Promotions
            if (promo_rank) {
                U64 pp = (promo_rank << 8) & empty;
                while (pp) {
                    int to = pop_lsb(pp);
                    ml.add(encode_move(to - 8, to, MF_PROMO_Q));
                    if (!tactical_only) {
                        ml.add(encode_move(to - 8, to, MF_PROMO_R));
                        ml.add(encode_move(to - 8, to, MF_PROMO_B));
                        ml.add(encode_move(to - 8, to, MF_PROMO_N));
                    } else {
                        ml.add(encode_move(to - 8, to, MF_PROMO_N));
                    }
                }
                U64 pcL = ((promo_rank & ~FILE_A) << 7) & enemy;
                U64 pcR = ((promo_rank & ~FILE_H) << 9) & enemy;
                while (pcL) {
                    int to = pop_lsb(pcL);
                    ml.add(encode_move(to - 7, to, MF_PROMO_CAP_Q));
                    ml.add(encode_move(to - 7, to, MF_PROMO_CAP_R));
                    ml.add(encode_move(to - 7, to, MF_PROMO_CAP_B));
                    ml.add(encode_move(to - 7, to, MF_PROMO_CAP_N));
                }
                while (pcR) {
                    int to = pop_lsb(pcR);
                    ml.add(encode_move(to - 9, to, MF_PROMO_CAP_Q));
                    ml.add(encode_move(to - 9, to, MF_PROMO_CAP_R));
                    ml.add(encode_move(to - 9, to, MF_PROMO_CAP_B));
                    ml.add(encode_move(to - 9, to, MF_PROMO_CAP_N));
                }
            }
            // En passant
            if (ep_sq < 64) {
                U64 ep_atk = tables::PAWN_ATK[BLACK][ep_sq] & normal;
                while (ep_atk) { int from = pop_lsb(ep_atk); ml.add(encode_move(from, ep_sq, MF_EP)); }
            }
        } else {
            U64 promo_rank = pawns & RANK_2;
            U64 normal = pawns & ~RANK_2;

            if (!tactical_only) {
                U64 push1 = (normal >> 8) & empty;
                U64 push2 = ((push1 & RANK_6) >> 8) & empty;
                while (push1) { int to = pop_lsb(push1); ml.add(encode_move(to + 8, to, MF_QUIET)); }
                while (push2) { int to = pop_lsb(push2); ml.add(encode_move(to + 16, to, MF_DOUBLE_PUSH)); }
            }
            U64 capL = ((normal & ~FILE_H) >> 7) & enemy;
            U64 capR = ((normal & ~FILE_A) >> 9) & enemy;
            while (capL) { int to = pop_lsb(capL); ml.add(encode_move(to + 7, to, MF_CAPTURE)); }
            while (capR) { int to = pop_lsb(capR); ml.add(encode_move(to + 9, to, MF_CAPTURE)); }

            if (promo_rank) {
                U64 pp = (promo_rank >> 8) & empty;
                while (pp) {
                    int to = pop_lsb(pp);
                    ml.add(encode_move(to + 8, to, MF_PROMO_Q));
                    if (!tactical_only) {
                        ml.add(encode_move(to + 8, to, MF_PROMO_R));
                        ml.add(encode_move(to + 8, to, MF_PROMO_B));
                        ml.add(encode_move(to + 8, to, MF_PROMO_N));
                    } else {
                        ml.add(encode_move(to + 8, to, MF_PROMO_N));
                    }
                }
                U64 pcL = ((promo_rank & ~FILE_H) >> 7) & enemy;
                U64 pcR = ((promo_rank & ~FILE_A) >> 9) & enemy;
                while (pcL) {
                    int to = pop_lsb(pcL);
                    ml.add(encode_move(to + 7, to, MF_PROMO_CAP_Q));
                    ml.add(encode_move(to + 7, to, MF_PROMO_CAP_R));
                    ml.add(encode_move(to + 7, to, MF_PROMO_CAP_B));
                    ml.add(encode_move(to + 7, to, MF_PROMO_CAP_N));
                }
                while (pcR) {
                    int to = pop_lsb(pcR);
                    ml.add(encode_move(to + 9, to, MF_PROMO_CAP_Q));
                    ml.add(encode_move(to + 9, to, MF_PROMO_CAP_R));
                    ml.add(encode_move(to + 9, to, MF_PROMO_CAP_B));
                    ml.add(encode_move(to + 9, to, MF_PROMO_CAP_N));
                }
            }
            if (ep_sq < 64) {
                U64 ep_atk = tables::PAWN_ATK[WHITE][ep_sq] & normal;
                while (ep_atk) { int from = pop_lsb(ep_atk); ml.add(encode_move(from, ep_sq, MF_EP)); }
            }
        }

        U64 targets = tactical_only ? enemy : ~own;

        // 2. Knights
        U64 knights = pieces(us, KNIGHT);
        while (knights) {
            int from = pop_lsb(knights);
            U64 atk = tables::KNIGHT_ATK[from] & targets;
            U64 caps = atk & enemy;
            while (caps) { int to = pop_lsb(caps); ml.add(encode_move(from, to, MF_CAPTURE)); }
            if (!tactical_only) {
                U64 quiets = atk & empty;
                while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
            }
        }

        // 3. Bishops
        U64 bishops = pieces(us, BISHOP);
        while (bishops) {
            int from = pop_lsb(bishops);
            U64 atk = tables::bishop_attacks(from, occ[BOTH]) & targets;
            U64 caps = atk & enemy;
            while (caps) { int to = pop_lsb(caps); ml.add(encode_move(from, to, MF_CAPTURE)); }
            if (!tactical_only) {
                U64 quiets = atk & empty;
                while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
            }
        }

        // 4. Rooks
        U64 rooks = pieces(us, ROOK);
        while (rooks) {
            int from = pop_lsb(rooks);
            U64 atk = tables::rook_attacks(from, occ[BOTH]) & targets;
            U64 caps = atk & enemy;
            while (caps) { int to = pop_lsb(caps); ml.add(encode_move(from, to, MF_CAPTURE)); }
            if (!tactical_only) {
                U64 quiets = atk & empty;
                while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
            }
        }

        // 5. Queens
        U64 queens = pieces(us, QUEEN);
        while (queens) {
            int from = pop_lsb(queens);
            U64 atk = tables::queen_attacks(from, occ[BOTH]) & targets;
            U64 caps = atk & enemy;
            while (caps) { int to = pop_lsb(caps); ml.add(encode_move(from, to, MF_CAPTURE)); }
            if (!tactical_only) {
                U64 quiets = atk & empty;
                while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
            }
        }

        // 6. King + Castling
        int ksq = king_sq(us);
        U64 katk = tables::KING_ATK[ksq] & targets;
        U64 kcaps = katk & enemy;
        while (kcaps) { int to = pop_lsb(kcaps); ml.add(encode_move(ksq, to, MF_CAPTURE)); }
        if (!tactical_only) {
            U64 kquiets = katk & empty;
            while (kquiets) { int to = pop_lsb(kquiets); ml.add(encode_move(ksq, to, MF_QUIET)); }

            if (us == WHITE) {
                if ((castle & 1) && !(occ[BOTH] & 0x60ULL)) {
                    if (!is_attacked_by(4, BLACK) && !is_attacked_by(5, BLACK) && !is_attacked_by(6, BLACK))
                        ml.add(encode_move(4, 6, MF_KCASTLE));
                }
                if ((castle & 2) && !(occ[BOTH] & 0x0EULL)) {
                    if (!is_attacked_by(4, BLACK) && !is_attacked_by(3, BLACK) && !is_attacked_by(2, BLACK))
                        ml.add(encode_move(4, 2, MF_QCASTLE));
                }
            } else {
                if ((castle & 4) && !(occ[BOTH] & (0x60ULL << 56))) {
                    if (!is_attacked_by(60, WHITE) && !is_attacked_by(61, WHITE) && !is_attacked_by(62, WHITE))
                        ml.add(encode_move(60, 62, MF_KCASTLE));
                }
                if ((castle & 8) && !(occ[BOTH] & (0x0EULL << 56))) {
                    if (!is_attacked_by(60, WHITE) && !is_attacked_by(59, WHITE) && !is_attacked_by(58, WHITE))
                        ml.add(encode_move(60, 58, MF_QCASTLE));
                }
            }
        }
    }

    // Quiet-only pseudo-legal move generator (for staged lazy move picking!)
    void generate_quiets(MoveList& ml) const {
        ml.count = 0;
        Color us = side;
        U64 empty = ~occ[BOTH];

        // 1. Quiet pawn pushes (excluding promotions, which are in tactical stage)
        U64 pawns = pieces(us, PAWN);
        if (us == WHITE) {
            U64 normal = pawns & ~RANK_7;
            U64 push1 = (normal << 8) & empty;
            U64 push2 = ((push1 & RANK_3) << 8) & empty;
            while (push1) { int to = pop_lsb(push1); ml.add(encode_move(to - 8, to, MF_QUIET)); }
            while (push2) { int to = pop_lsb(push2); ml.add(encode_move(to - 16, to, MF_DOUBLE_PUSH)); }
            // Underpromotions R/B (Q & N are generated in tactical stage)
            U64 promo_rank = pawns & RANK_7;
            if (promo_rank) {
                U64 pp = (promo_rank << 8) & empty;
                while (pp) {
                    int to = pop_lsb(pp);
                    ml.add(encode_move(to - 8, to, MF_PROMO_R));
                    ml.add(encode_move(to - 8, to, MF_PROMO_B));
                }
            }
        } else {
            U64 normal = pawns & ~RANK_2;
            U64 push1 = (normal >> 8) & empty;
            U64 push2 = ((push1 & RANK_6) >> 8) & empty;
            while (push1) { int to = pop_lsb(push1); ml.add(encode_move(to + 8, to, MF_QUIET)); }
            while (push2) { int to = pop_lsb(push2); ml.add(encode_move(to + 16, to, MF_DOUBLE_PUSH)); }
            U64 promo_rank = pawns & RANK_2;
            if (promo_rank) {
                U64 pp = (promo_rank >> 8) & empty;
                while (pp) {
                    int to = pop_lsb(pp);
                    ml.add(encode_move(to + 8, to, MF_PROMO_R));
                    ml.add(encode_move(to + 8, to, MF_PROMO_B));
                }
            }
        }

        // 2. Knights
        U64 knights = pieces(us, KNIGHT);
        while (knights) {
            int from = pop_lsb(knights);
            U64 quiets = tables::KNIGHT_ATK[from] & empty;
            while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
        }
        // 3. Bishops
        U64 bishops = pieces(us, BISHOP);
        while (bishops) {
            int from = pop_lsb(bishops);
            U64 quiets = tables::bishop_attacks(from, occ[BOTH]) & empty;
            while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
        }
        // 4. Rooks
        U64 rooks = pieces(us, ROOK);
        while (rooks) {
            int from = pop_lsb(rooks);
            U64 quiets = tables::rook_attacks(from, occ[BOTH]) & empty;
            while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
        }
        // 5. Queens
        U64 queens = pieces(us, QUEEN);
        while (queens) {
            int from = pop_lsb(queens);
            U64 quiets = tables::queen_attacks(from, occ[BOTH]) & empty;
            while (quiets) { int to = pop_lsb(quiets); ml.add(encode_move(from, to, MF_QUIET)); }
        }
        // 6. King + Castling
        int ksq = king_sq(us);
        U64 kquiets = tables::KING_ATK[ksq] & empty;
        while (kquiets) { int to = pop_lsb(kquiets); ml.add(encode_move(ksq, to, MF_QUIET)); }

        if (us == WHITE) {
            if ((castle & 1) && !(occ[BOTH] & 0x60ULL)) {
                if (!is_attacked_by(4, BLACK) && !is_attacked_by(5, BLACK) && !is_attacked_by(6, BLACK))
                    ml.add(encode_move(4, 6, MF_KCASTLE));
            }
            if ((castle & 2) && !(occ[BOTH] & 0x0EULL)) {
                if (!is_attacked_by(4, BLACK) && !is_attacked_by(3, BLACK) && !is_attacked_by(2, BLACK))
                    ml.add(encode_move(4, 2, MF_QCASTLE));
            }
        } else {
            if ((castle & 4) && !(occ[BOTH] & (0x60ULL << 56))) {
                if (!is_attacked_by(60, WHITE) && !is_attacked_by(61, WHITE) && !is_attacked_by(62, WHITE))
                    ml.add(encode_move(60, 62, MF_KCASTLE));
            }
            if ((castle & 8) && !(occ[BOTH] & (0x0EULL << 56))) {
                if (!is_attacked_by(60, WHITE) && !is_attacked_by(59, WHITE) && !is_attacked_by(58, WHITE))
                    ml.add(encode_move(60, 58, MF_QCASTLE));
            }
        }
    }

    // Fast O(1) pseudo-legal move validation (for TT move, Killers, Countermoves before movegen!)
    inline bool is_pseudo_legal(Move m) const {
        if (m == MOVE_NONE) return false;
        int from = move_from(m);
        int to = move_to(m);
        U16 flag = move_flag(m);
        Piece moved = board[from];
        if (moved == NO_PIECE || piece_color(moved) != side) return false;

        PieceType pt = piece_type(moved);
        Piece dst = board[to];
        Color us = side;
        Color them = ~us;

        if (flag == MF_KCASTLE) {
            if (pt != KING) return false;
            if (us == WHITE) {
                return from == 4 && to == 6 && (castle & 1) && !(occ[BOTH] & 0x60ULL) &&
                       !is_attacked_by(4, BLACK) && !is_attacked_by(5, BLACK) && !is_attacked_by(6, BLACK);
            }
            return from == 60 && to == 62 && (castle & 4) && !(occ[BOTH] & (0x60ULL << 56)) &&
                   !is_attacked_by(60, WHITE) && !is_attacked_by(61, WHITE) && !is_attacked_by(62, WHITE);
        }
        if (flag == MF_QCASTLE) {
            if (pt != KING) return false;
            if (us == WHITE) {
                return from == 4 && to == 2 && (castle & 2) && !(occ[BOTH] & 0x0EULL) &&
                       !is_attacked_by(4, BLACK) && !is_attacked_by(3, BLACK) && !is_attacked_by(2, BLACK);
            }
            return from == 60 && to == 58 && (castle & 8) && !(occ[BOTH] & (0x0EULL << 56)) &&
                   !is_attacked_by(60, WHITE) && !is_attacked_by(59, WHITE) && !is_attacked_by(58, WHITE);
        }
        if (flag == MF_EP) {
            return pt == PAWN && to == int(ep_sq) && dst == NO_PIECE &&
                   (tables::PAWN_ATK[them][to] & sq_bb(from)) != 0;
        }

        // Capture vs non-capture flag consistency
        bool is_cap = (flag & 4) != 0;
        if (is_cap) {
            if (dst == NO_PIECE || piece_color(dst) != them || piece_type(dst) == KING) return false;
        } else {
            if (dst != NO_PIECE) return false;
        }

        if (pt == PAWN) {
            int fr = sq_rank(from), tr = sq_rank(to);
            bool is_promo = (flag & 8) != 0;
            if (is_promo != (tr == 0 || tr == 7)) return false;
            if (flag == MF_DOUBLE_PUSH) {
                if (us == WHITE) return fr == 1 && to == from + 16 && board[from + 8] == NO_PIECE;
                return fr == 6 && to == from - 16 && board[from - 8] == NO_PIECE;
            }
            if (is_cap) {
                return (tables::PAWN_ATK[us][from] & sq_bb(to)) != 0;
            }
            return to == (us == WHITE ? from + 8 : from - 8);
        }

        if ((flag & 8) != 0 || flag == MF_DOUBLE_PUSH) return false;

        U64 to_bb = sq_bb(to);
        if (pt == KNIGHT) return (tables::KNIGHT_ATK[from] & to_bb) != 0;
        if (pt == KING)   return (tables::KING_ATK[from] & to_bb) != 0;
        if (pt == BISHOP) return (tables::bishop_attacks(from, occ[BOTH]) & to_bb) != 0;
        if (pt == ROOK)   return (tables::rook_attacks(from, occ[BOTH]) & to_bb) != 0;
        if (pt == QUEEN)  return (tables::queen_attacks(from, occ[BOTH]) & to_bb) != 0;
        return false;
    }

    // Parse and apply a UCI move string
    bool push_uci(const std::string& uci) {
        MoveList ml;
        generate_moves(ml, false);
        for (int i = 0; i < ml.count; ++i) {
            if (move_to_uci(ml.moves[i]) == uci) {
                UndoState u;
                return make_move(ml.moves[i], u);
            }
        }
        return false;
    }

    // Static Exchange Evaluation (SEE): returns true if SEE(m) >= threshold
    static constexpr int SEE_VAL[7] = {100, 320, 330, 500, 950, 20000, 0};

    int see(Move m) const {
        int from = move_from(m);
        int to = move_to(m);
        U16 flag = move_flag(m);

        Piece moved = board[from];
        PieceType attacker_pt = piece_type(moved);
        int gain[32];
        int d = 0;

        if (flag == MF_EP) {
            gain[0] = SEE_VAL[PAWN];
        } else if (board[to] != NO_PIECE) {
            gain[0] = SEE_VAL[piece_type(board[to])];
        } else {
            gain[0] = 0;
        }
        if (move_is_promo(m)) {
            PieceType promo = move_promo_pt(m);
            gain[0] += SEE_VAL[promo] - SEE_VAL[PAWN];
            attacker_pt = promo;
        }

        U64 occupied = occ[BOTH] ^ sq_bb(from);
        if (flag == MF_EP) {
            int cap_sq = (side == WHITE) ? (to - 8) : (to + 8);
            occupied ^= sq_bb(cap_sq);
        }

        U64 all_attackers = attackers_to(to, occupied) & occupied;
        U64 diag_sliders = bb[WB] | bb[BB] | bb[WQ] | bb[BQ];
        U64 orth_sliders = bb[WR] | bb[BR] | bb[WQ] | bb[BQ];

        Color stm = ~side;
        int next_val = SEE_VAL[attacker_pt];

        while (true) {
            U64 stm_atk = all_attackers & occ[stm];
            if (!stm_atk) break;

            // Find least valuable attacker
            PieceType lva = NO_PT;
            U64 lva_bb = 0;
            for (int pt = PAWN; pt <= KING; ++pt) {
                U64 sub = stm_atk & pieces(stm, PieceType(pt));
                if (sub) {
                    lva = PieceType(pt);
                    lva_bb = sub & -sub; // isolate LSB
                    break;
                }
            }
            if (lva == NO_PT) break;

            d++;
            gain[d] = next_val - gain[d - 1];
            if (std::max(-gain[d - 1], gain[d]) < 0) break; // pruning

            next_val = SEE_VAL[lva];
            occupied ^= lva_bb;

            // Reveal x-ray attackers
            if (lva == PAWN || lva == BISHOP || lva == QUEEN)
                all_attackers |= tables::bishop_attacks(to, occupied) & diag_sliders;
            if (lva == ROOK || lva == QUEEN)
                all_attackers |= tables::rook_attacks(to, occupied) & orth_sliders;
            all_attackers &= occupied;
            stm = ~stm;
        }

        while (--d >= 0) {
            gain[d] = -std::max(-gain[d], gain[d + 1]);
        }
        return gain[0];
    }

    // Perft for 100% move-generator verification
    U64 perft(int depth) {
        if (depth == 0) return 1;
        MoveList ml;
        generate_moves(ml, false);
        U64 nodes = 0;
        UndoState u;
        for (int i = 0; i < ml.count; ++i) {
            if (make_move(ml.moves[i], u)) {
                nodes += (depth == 1) ? 1 : perft(depth - 1);
                unmake_legal_move(ml.moves[i], u);
            }
        }
        return nodes;
    }
};

// ============================================================
// Exact Retrograde-Solved KPK (King + Pawn vs King) Bitbase
// Generated 100% in-memory at startup (~2 ms, 196,608 states)
// ============================================================
namespace kpk {

constexpr int N_STATES = 2 * 24 * 64 * 64;
inline U8 TABLE[N_STATES]; // 0=UNK, 1=INV, 2=DRAW, 3=WIN
inline bool kpk_ready = false;

inline int idx(int stm, int pidx, int wk, int bk) {
    return (((stm * 24 + pidx) * 64 + wk) * 64 + bk);
}

inline void init() {
    if (kpk_ready) return;
    kpk_ready = true;
    tables::init();
    std::memset(TABLE, 0, sizeof(TABLE));

    // Initial classification
    for (int stm = 0; stm < 2; ++stm) {
        for (int pidx = 0; pidx < 24; ++pidx) {
            int f = pidx & 3;
            int r = (pidx >> 2) + 1; // 1..6
            int psq = make_sq(f, r);
            U64 patk = tables::PAWN_ATK[WHITE][psq];

            for (int wk = 0; wk < 64; ++wk) {
                for (int bk = 0; bk < 64; ++bk) {
                    int id = idx(stm, pidx, wk, bk);
                    if (wk == bk || wk == psq || bk == psq || (tables::KING_ATK[wk] & sq_bb(bk))) {
                        TABLE[id] = 1; // INVALID
                        continue;
                    }
                    if (stm == 0 && (patk & sq_bb(bk))) {
                        TABLE[id] = 1; // INVALID (Black king in check on White's turn)
                        continue;
                    }
                    if (stm == 0) {
                        // White to move: check immediate safe promotion
                        if (r == 6) {
                            int promo = psq + 8;
                            if (promo != wk && promo != bk) {
                                if (!(tables::KING_ATK[bk] & sq_bb(promo)) || (tables::KING_ATK[wk] & sq_bb(promo))) {
                                    TABLE[id] = 3; // WIN
                                }
                            }
                        }
                    } else {
                        // Black to move: check capture of pawn or stalemate
                        if ((tables::KING_ATK[bk] & sq_bb(psq)) && !(tables::KING_ATK[wk] & sq_bb(psq))) {
                            TABLE[id] = 2; // DRAW
                            continue;
                        }
                        U64 bmoves = tables::KING_ATK[bk] & ~tables::KING_ATK[wk] & ~patk & ~sq_bb(wk);
                        if (bmoves == 0) {
                            TABLE[id] = 2; // STALEMATE = DRAW
                        }
                    }
                }
            }
        }
    }

    // Retrograde propagation until fixed point
    bool changed = true;
    while (changed) {
        changed = false;
        for (int stm = 0; stm < 2; ++stm) {
            for (int pidx = 0; pidx < 24; ++pidx) {
                int f = pidx & 3;
                int r = (pidx >> 2) + 1;
                int psq = make_sq(f, r);
                U64 patk = tables::PAWN_ATK[WHITE][psq];

                for (int wk = 0; wk < 64; ++wk) {
                    for (int bk = 0; bk < 64; ++bk) {
                        int id = idx(stm, pidx, wk, bk);
                        if (TABLE[id] != 0) continue;

                        if (stm == 0) {
                            bool all_draw = true;
                            U8 res = 0;

                            // White king moves
                            U64 wmoves = tables::KING_ATK[wk] & ~tables::KING_ATK[bk] & ~sq_bb(psq) & ~sq_bb(bk);
                            while (wmoves) {
                                int nwk = pop_lsb(wmoves);
                                U8 v = TABLE[idx(1, pidx, nwk, bk)];
                                if (v == 3) { res = 3; break; }
                                if (v != 2) all_draw = false;
                            }
                            // Pawn pushes
                            if (res == 0 && r < 6) {
                                int p1 = psq + 8;
                                if (p1 != wk && p1 != bk) {
                                    U8 v = TABLE[idx(1, pidx + 4, wk, bk)];
                                    if (v == 3) res = 3;
                                    else if (v != 2) all_draw = false;

                                    if (res == 0 && r == 1) {
                                        int p2 = psq + 16;
                                        if (p2 != wk && p2 != bk) {
                                            U8 v2 = TABLE[idx(1, pidx + 8, wk, bk)];
                                            if (v2 == 3) res = 3;
                                            else if (v2 != 2) all_draw = false;
                                        }
                                    }
                                }
                            }
                            if (res == 3) { TABLE[id] = 3; changed = true; }
                            else if (all_draw) { TABLE[id] = 2; changed = true; }
                        } else {
                            bool all_win = true;
                            U8 res = 0;
                            U64 bmoves = tables::KING_ATK[bk] & ~tables::KING_ATK[wk] & ~patk & ~sq_bb(wk);
                            while (bmoves) {
                                int nbk = pop_lsb(bmoves);
                                if (nbk == psq) { res = 2; break; } // safe capture already handled, extra guard
                                U8 v = TABLE[idx(0, pidx, wk, nbk)];
                                if (v == 2) { res = 2; break; }
                                if (v != 3) all_win = false;
                            }
                            if (res == 2) { TABLE[id] = 2; changed = true; }
                            else if (all_win) { TABLE[id] = 3; changed = true; }
                        }
                    }
                }
            }
        }
    }

    for (int i = 0; i < N_STATES; ++i) {
        if (TABLE[i] == 0) TABLE[i] = 2; // unresolved cycles are draws
    }
}

// Returns true if `strong` wins the KPK position, false if drawn.
inline bool probe(Color strong, int sk, int wk_enemy, int psq, Color side_to_move) {
    int stm = (side_to_move == strong) ? 0 : 1;
    if (strong == BLACK) {
        sk = flip_sq(sk);
        wk_enemy = flip_sq(wk_enemy);
        psq = flip_sq(psq);
    }
    if (sq_file(psq) >= 4) {
        sk ^= 7;
        wk_enemy ^= 7;
        psq ^= 7;
    }
    int f = sq_file(psq);
    int r = sq_rank(psq);
    if (r < 1 || r > 6) return true;
    int pidx = (r - 1) * 4 + f;
    return TABLE[idx(stm, pidx, sk, wk_enemy)] == 3;
}

} // namespace kpk

} // namespace chess
