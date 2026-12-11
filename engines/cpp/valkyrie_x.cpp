/*
 * valkyrie_x.cpp — Valkyrie-X v5 (Sharp Tactical Grandmaster Engine)
 *
 * 100% hand-crafted C++20 engine powered by search_v5.hpp:
 *   - Factorized AVX2 8-King-Bucket SCReLU NNUE ((8x768->768)x2->8, valkyrie.nnue)
 *   - Lazy NNUE Accumulator + 5-Stage MovePicker + Threat-Aware LMR + 5-Way CorrHist
 *   - Double Singular Extensions + Multi-Cut + ProbCut + Capture-History LMR + Lazy SMP
 */

#include "search_v5.hpp"

int main(int argc, char** argv) {
    engine_v5::EngineProfile profile;
    profile.id_name           = "Valkyrie-X v5 (Factorized 8-KB NNUE-768 Tactical)";
    profile.default_nnue_file = "valkyrie.nnue";
    profile.style             = engine_v5::Style::TACTICAL;
    profile.contempt_mg       = 0;
    profile.flair_margin_cp   = 0;
    profile.protect_king_sacs = false;
    profile.allow_double_ext  = true;
    profile.lmr_divisor_x100  = 215;
    profile.rfp_margin_imp    = 58;
    profile.rfp_margin_non    = 74;
    profile.probcut_margin    = 165;
    return engine_v5::run_uci_main(profile, argc, argv);
}
