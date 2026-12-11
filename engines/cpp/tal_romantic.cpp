/*
 * tal_romantic.cpp — Tal-Romantic v5 (Creative & Romantic Grandmaster Engine)
 *
 * 100% hand-crafted C++20 engine powered by search_v5.hpp:
 *   - Factorized AVX2 8-King-Bucket SCReLU NNUE ((8x768->768)x2->8, tal.nnue)
 *   - Romantic gambit repertoire + Phase-tapered middlegame contempt (+18 -> 0 endgame)
 *   - King-zone sacrifice protection + Soundness-guarded 8 cp creative flair
 *   - Lazy NNUE Accumulator + Threat-Aware LMR + 5-Way CorrHist + Double Singular Ext
 */

#include "search_v5.hpp"

int main(int argc, char** argv) {
    engine_v5::EngineProfile profile;
    profile.id_name           = "Tal-Romantic v5 (Factorized 8-KB NNUE-768 Romantic)";
    profile.default_nnue_file = "tal.nnue";
    profile.style             = engine_v5::Style::ROMANTIC;
    profile.contempt_mg       = 18;
    profile.flair_margin_cp   = 8;
    profile.protect_king_sacs = true;
    profile.allow_double_ext  = true;
    profile.lmr_divisor_x100  = 222;
    profile.rfp_margin_imp    = 62;
    profile.rfp_margin_non    = 78;
    profile.probcut_margin    = 175;
    return engine_v5::run_uci_main(profile, argc, argv);
}
