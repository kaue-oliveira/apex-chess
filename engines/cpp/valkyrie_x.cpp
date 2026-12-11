/*
 * valkyrie_x.cpp — Valkyrie-X v4 (Sharp Tactical Grandmaster Engine)
 *
 * 100% hand-crafted C++20 engine powered by search_v4.hpp:
 *   - Pure AVX2 King-Bucketed Multi-Output SCReLU NNUE ((4x768->512)x2->8, valkyrie.nnue)
 *   - Sharp tactical opening repertoire + Double Singular Extensions + Multi-Cut
 *   - Aggressive CutNode-Aware LMR + ProbCut + Quad Correction History + Lazy SMP
 */

#include "search_v4.hpp"

int main(int argc, char** argv) {
    engine_v4::EngineProfile profile;
    profile.id_name           = "Valkyrie-X v4 (King-Bucket NNUE-512x2->8 Tactical)";
    profile.default_nnue_file = "valkyrie.nnue";
    profile.style             = engine_v4::Style::TACTICAL;
    profile.contempt_mg       = 0;
    profile.flair_margin_cp   = 0;
    profile.protect_king_sacs = false;
    profile.allow_double_ext  = true;
    profile.lmr_divisor_x100  = 215;
    profile.rfp_margin_imp    = 58;
    profile.rfp_margin_non    = 74;
    profile.probcut_margin    = 165;
    return engine_v4::run_uci_main(profile, argc, argv);
}
