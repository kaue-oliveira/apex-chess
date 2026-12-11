/*
 * tal_romantic.cpp — Tal-Romantic v4 (Creative & Romantic Grandmaster Engine)
 *
 * 100% hand-crafted C++20 engine powered by search_v4.hpp:
 *   - Pure AVX2 King-Bucketed Multi-Output SCReLU NNUE ((4x768->512)x2->8, tal.nnue)
 *   - Romantic gambit repertoire (King's Gambit, Evans, Danish, Fried Liver, Latvian, etc.)
 *   - Phase-tapered middlegame contempt (+18 cp -> 0 cp in endgames)
 *   - King-zone sacrifice protection + Soundness-guarded 8 cp creative flair selection
 *   - Double Singular Extensions + Quad Correction History + Lazy SMP
 */

#include "search_v4.hpp"

int main(int argc, char** argv) {
    engine_v4::EngineProfile profile;
    profile.id_name           = "Tal-Romantic v4 (King-Bucket NNUE-512x2->8 Romantic)";
    profile.default_nnue_file = "tal.nnue";
    profile.style             = engine_v4::Style::ROMANTIC;
    profile.contempt_mg       = 18;
    profile.flair_margin_cp   = 8;
    profile.protect_king_sacs = true;
    profile.allow_double_ext  = true;
    profile.lmr_divisor_x100  = 222;
    profile.rfp_margin_imp    = 62;
    profile.rfp_margin_non    = 78;
    profile.probcut_margin    = 175;
    return engine_v4::run_uci_main(profile, argc, argv);
}
