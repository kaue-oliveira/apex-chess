/*
 * titan_ab.cpp — Titan-AB v4 (Positional Grandmaster Engine)
 *
 * 100% hand-crafted C++20 engine powered by search_v4.hpp:
 *   - Pure AVX2 King-Bucketed Multi-Output SCReLU NNUE ((4x768->512)x2->8, titan.nnue)
 *   - Positional opening repertoire + opposite-colored bishop endgame precision
 *   - Safe, deep LMR + Quad Correction History + 4-Ply Continuation History + Lazy SMP
 */

#include "search_v4.hpp"

int main(int argc, char** argv) {
    engine_v4::EngineProfile profile;
    profile.id_name           = "Titan-AB v4 (King-Bucket NNUE-512x2->8 Positional)";
    profile.default_nnue_file = "titan.nnue";
    profile.style             = engine_v4::Style::POSITIONAL;
    profile.contempt_mg       = 0;
    profile.flair_margin_cp   = 0;
    profile.protect_king_sacs = false;
    profile.allow_double_ext  = false;
    profile.lmr_divisor_x100  = 228;
    profile.rfp_margin_imp    = 62;
    profile.rfp_margin_non    = 78;
    profile.probcut_margin    = 175;
    return engine_v4::run_uci_main(profile, argc, argv);
}
