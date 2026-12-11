/*
 * titan_ab.cpp — Titan-AB v5 (Positional Grandmaster Engine)
 *
 * 100% hand-crafted C++20 engine powered by search_v5.hpp:
 *   - Factorized AVX2 8-King-Bucket SCReLU NNUE ((8x768->768)x2->8, titan.nnue)
 *   - Lazy NNUE Accumulator + 5-Stage MovePicker + Threat-Aware LMR + 5-Way CorrHist
 *   - Positional GM opening repertoire + opposite-colored bishop & 4-piece endgame precision
 */

#include "search_v5.hpp"

int main(int argc, char** argv) {
    engine_v5::EngineProfile profile;
    profile.id_name           = "Titan-AB v5 (Factorized 8-KB NNUE-768 Positional)";
    profile.default_nnue_file = "titan.nnue";
    profile.style             = engine_v5::Style::POSITIONAL;
    profile.contempt_mg       = 0;
    profile.flair_margin_cp   = 0;
    profile.protect_king_sacs = false;
    profile.allow_double_ext  = false;
    profile.lmr_divisor_x100  = 228;
    profile.rfp_margin_imp    = 62;
    profile.rfp_margin_non    = 78;
    profile.probcut_margin    = 175;
    return engine_v5::run_uci_main(profile, argc, argv);
}
