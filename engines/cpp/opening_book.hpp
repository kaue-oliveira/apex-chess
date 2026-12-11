#pragma once
/*
 * opening_book.hpp — Compact Hand-Crafted Grandmaster Opening Book (Zero External Files)
 *
 * Precomputes Zobrist position keys at startup for curated 2700+ GM theoretical lines
 * (Sicilian Najdorf/Sveshnikov/Classical, Ruy Lopez, Italian, French, Caro-Kann,
 *  Queen's Gambit, Slav, Nimzo-Indian, Catalan, King's Indian, Grunfeld, English, Reti).
 * Deterministic or weighted selection for rich, ultra-strong openings.
 */

#include "chess_core.hpp"

#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace book {

using namespace chess;

struct BookEntry {
    Move move;
    int weight;
};

class OpeningBook {
public:
    std::unordered_map<U64, std::vector<BookEntry>> table;

    void add_line(const std::vector<std::string>& uci_moves, int weight = 10) {
        Position p;
        for (const auto& uci : uci_moves) {
            MoveList ml;
            p.generate_moves(ml, false);
            Move found = MOVE_NONE;
            for (int i = 0; i < ml.count; ++i) {
                if (move_to_uci(ml.moves[i]) == uci) {
                    found = ml.moves[i];
                    break;
                }
            }
            if (found == MOVE_NONE) break;

            auto& vec = table[p.key];
            bool exists = false;
            for (auto& e : vec) {
                if (e.move == found) {
                    e.weight += weight;
                    exists = true;
                    break;
                }
            }
            if (!exists) vec.push_back(BookEntry{found, weight});

            UndoState u;
            if (!p.make_move(found, u)) break;
        }
    }

    void init_positional() {
        table.clear();
        // Queen's Gambit Declined / Exchange / Catalan / Slav / Nimzo / English / Ruy Lopez
        add_line({"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c4d5", "e6d5", "c1g5", "f8e7", "e2e3", "c7c6", "f1d3"}, 14);
        add_line({"d2d4", "d7d5", "c2c4", "c7c6", "g1f3", "g8f6", "b1c3", "d5c4", "a2a4", "c8f5", "e2e3", "e7e6", "f1c4"}, 12);
        add_line({"d2d4", "g8f6", "c2c4", "e7e6", "g2g3", "d7d5", "f1g2", "f8e7", "g1f3", "e8g8", "e1g1", "d5c4"}, 14);
        add_line({"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "e2e3", "e8g8", "f1d3", "d7d5", "g1f3", "c7c5"}, 12);
        add_line({"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "g1f3", "e8g8", "f1e2", "e7e5", "e1g1"}, 12);
        add_line({"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c4d5", "f6d5", "e2e4", "d5c3", "b2c3", "f8g7", "g1f3"}, 10);
        add_line({"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "f8b4", "f1g2", "e8g8", "e1g1"}, 10);
        add_line({"c2c4", "c7c5", "b1c3", "b8c6", "g2g3", "g7g6", "f1g2", "f8g7", "g1f3", "g8f6", "e1g1"}, 10);
        add_line({"g1f3", "d7d5", "d2d4", "g8f6", "c2c4", "e7e6", "g2g3", "f8e7", "f1g2", "e8g8", "e1g1"}, 10);
        // Solid responses as Black vs 1.e4
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "g8f6", "e1g1", "f6e4", "d2d4", "f8e7"}, 14);
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "f1e1", "b7b5", "a4b3", "d7d6"}, 12);
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "c2c3", "g8f6", "d2d3", "d7d6", "e1g1"}, 12);
        add_line({"e2e4", "c7c6", "d2d4", "d7d5", "b1c3", "d5e4", "c3e4", "c8f5", "e4g3", "f5g6", "h2h4", "h7h6"}, 10);
        add_line({"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "g8f6", "e4e5", "f6d7", "f2f4", "c7c5", "g1f3", "b8c6"}, 10);
        add_line({"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "f1e2", "e7e5"}, 12);
    }

    void init_tactical() {
        table.clear();
        // Sharp Sicilian Najdorf, Sveshnikov, Ruy Lopez, Italian, Scotch, French Winawer, Grunfeld, KID
        add_line({"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "a7a6", "c1e3", "e7e5", "d4b3", "c8e6", "f2f3"}, 16);
        add_line({"e2e4", "c7c5", "g1f3", "b8c6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "e7e5", "d4b5", "d7d6", "c1g5", "a7a6"}, 14);
        add_line({"e2e4", "c7c5", "g1f3", "e7e6", "d2d4", "c5d4", "f3d4", "b8c6", "b1c3", "d8c7", "c1e3", "a7a6"}, 12);
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "f1e1", "b7b5", "a4b3", "e8g8", "c2c3"}, 14);
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "d2d3", "f8c5", "c2c3", "d7d6", "e1g1", "a7a6"}, 12);
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "e5d4", "f3d4", "g8f6", "d4c6", "b7c6", "e4e5", "d8e7"}, 10);
        add_line({"e2e4", "e7e6", "d2d4", "d7d5", "b1c3", "f8b4", "e4e5", "c7c5", "a2a3", "b4c3", "b2c3", "g8e7"}, 12);
        add_line({"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "g1f3", "e7e6", "f1e2", "c6c5", "c1e3"}, 10);
        // Sharp responses vs 1.d4 / 1.c4 / 1.Nf3
        add_line({"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "d7d5", "c4d5", "f6d5", "e2e4", "d5c3", "b2c3", "f8g7", "f1c4", "c7c5"}, 14);
        add_line({"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "g1f3", "e8g8", "f1e2", "e7e5", "e1g1", "b8c6"}, 14);
        add_line({"d2d4", "g8f6", "c2c4", "e7e6", "b1c3", "f8b4", "d1c2", "e8g8", "a2a3", "b4c3", "c2c3", "d7d5"}, 12);
        add_line({"d2d4", "d7d5", "c2c4", "e7e6", "b1c3", "g8f6", "c1g5", "f8e7", "e2e3", "e8g8", "g1f3", "h7h6"}, 12);
        add_line({"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "d7d5", "c4d5", "f6d5", "f1g2", "d5b6"}, 10);
        add_line({"g1f3", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "d2d4", "e8g8", "f1e2", "e7e5"}, 10);
    }

    void init_romantic() {
        table.clear();
        // Classic Romantic White Gambits & Fierce Attacks (Morphy, Anderssen, Tal, Nezhmetdinov!)
        // 1. King's Gambit (2.f4!)
        add_line({"e2e4", "e7e5", "f2f4", "e5f4", "g1f3", "g7g5", "f1c4", "f8g7", "e1g1", "d7d6", "d2d4"}, 18);
        add_line({"e2e4", "e7e5", "f2f4", "e5f4", "g1f3", "d7d5", "e4d5", "g8f6", "f1b5", "c7c6", "d5c6"}, 14);
        add_line({"e2e4", "e7e5", "f2f4", "f8c5", "g1f3", "d7d6", "c2c3", "g8f6", "d2d4"}, 12);
        // 2. Evans Gambit (4.b4!)
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5", "b2b4", "c5b4", "c2c3", "b4a5", "d2d4", "e5d4", "e1g1"}, 18);
        // 3. Fried Liver / Two Knights Attack (4.Ng5!)
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "g8f6", "f3g5", "d7d5", "e4d5", "c6a5", "c4b5", "c7c6", "d5c6"}, 16);
        // 4. Scotch Gambit (4.Bc4!)
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "d2d4", "e5d4", "f1c4", "g8f6", "e1g1", "f6e4", "f1e1"}, 14);
        // 5. Danish Gambit (3.c3!)
        add_line({"e2e4", "e7e5", "d2d4", "e5d4", "c2c3", "d4c3", "f1c4", "c3b2", "c1b2"}, 12);
        // 6. Vienna Gambit (3.f4!)
        add_line({"e2e4", "e7e5", "b1c3", "g8f6", "f2f4", "d7d5", "f4e5", "f6e4", "g1f3"}, 12);
        // 7. Smith-Morra Gambit & Yugoslav Dragon Attack vs Sicilian
        add_line({"e2e4", "c7c5", "d2d4", "c5d4", "c2c3", "d4c3", "b1c3", "b8c6", "g1f3", "d7d6", "f1c4"}, 16);
        add_line({"e2e4", "c7c5", "g1f3", "d7d6", "d2d4", "c5d4", "f3d4", "g8f6", "b1c3", "g7g6", "c1e3", "f8g7", "f2f3", "e8g8", "d1d2", "b8c6", "f1c4", "c8d7", "e1c1"}, 16);
        // 8. French Milner-Barry / Winawer Poisoned Pawn & Caro-Kann Fantasy/Tal Attack
        add_line({"e2e4", "e7e6", "d2d4", "d7d5", "e4e5", "c7c5", "c2c3", "b8c6", "g1f3", "d8b6", "f1d3"}, 12);
        add_line({"e2e4", "c7c6", "d2d4", "d7d5", "e4e5", "c8f5", "h2h4", "h7h5", "c2c4"}, 14);
        // Sharp Romantic Black Weapons (Sicilian Dragon/Najdorf, Benko Gambit, King's Indian, Marshall!)
        add_line({"d2d4", "g8f6", "c2c4", "c7c5", "d4d5", "b7b5", "c4b5", "a7a6", "b5a6", "g7g6", "b1c3", "f8g7"}, 18);
        add_line({"d2d4", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "g1f3", "e8g8", "f1e2", "e7e5", "e1g1", "b8c6", "d4d5", "c6e7"}, 16);
        add_line({"d2d4", "d7d5", "c2c4", "e7e5", "d4e5", "d5d4", "g1f3", "b8c6"}, 12); // Albin Countergambit
        add_line({"e2e4", "e7e5", "g1f3", "b8c6", "f1b5", "a7a6", "b5a4", "g8f6", "e1g1", "f8e7", "f1e1", "b7b5", "a4b3", "e8g8", "c2c3", "d7d5"}, 16); // Marshall Attack!
        add_line({"c2c4", "e7e5", "b1c3", "g8f6", "g1f3", "b8c6", "g2g3", "f8c5", "f1g2", "e8g8", "e1g1", "d7d6"}, 12);
        add_line({"g1f3", "g8f6", "c2c4", "g7g6", "b1c3", "f8g7", "e2e4", "d7d6", "d2d4", "e8g8", "f1e2", "e7e5"}, 12);
    }

    Move probe(const Position& pos, uint64_t seed) const {
        auto it = table.find(pos.key);
        if (it == table.end() || it->second.empty()) return MOVE_NONE;
        const auto& vec = it->second;
        int total_w = 0;
        for (const auto& e : vec) total_w += e.weight;
        if (total_w <= 0) return MOVE_NONE;
        int pick = int(seed % uint64_t(total_w));
        int acc = 0;
        for (const auto& e : vec) {
            acc += e.weight;
            if (pick < acc) {
                // Verify legality defensively
                MoveList ml;
                pos.generate_moves(ml, false);
                for (int i = 0; i < ml.count; ++i) {
                    if (ml.moves[i] == e.move) return e.move;
                }
                return MOVE_NONE;
            }
        }
        return MOVE_NONE;
    }
};

} // namespace book
