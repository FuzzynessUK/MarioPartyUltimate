// Which player a character's file is read for, where two players share a stand-in: Daisy plays as Peach and Waluigi as
// Luigi, so with both of a pair playing, the file asked for doesn't say whose it is (ultimate_helper.cpp's
// mpu_swap_file). Counting reads doesn't either: Bash 'n' Cash loads the player in the Bowser suit from another file
// than the rest, 1 vs. 3 games load the one first, some scenes load only the winner. What does is the player whose
// character the game looked up just before (mpu_character_read, from include/mpu_player_watch.h).
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

namespace mpu_pick {
    struct Pair {
        int stand_in = 0;                // the character both are to the game
        std::vector<int> players;        // request's player numbers (GwPlayer.port) using it, in order
        std::vector<bool> swapped;       // ... and whether each is really Daisy / Waluigi
        int looked_up = -1;              // index of the one whose character was read last, since the last file of theirs
        unsigned scan = 0;               // the players (bits by index) looked up since then, once each
        bool sure = false;               // the game says outright whose the next file is (mpu_for_player)
        int spoke = -1;                  // the same, kept (whose voice a sound is, mpu_voices.h)
        int current = -1;                // index of the one files were last read for
        bool counting = false;           // this scene looks the characters up before it loads any: count reads
        std::vector<std::pair<uint32_t, int>> reads; // file, times read in this scene
        std::vector<std::pair<uint32_t, int>> models; // model file, for whom (index), in this scene
    };
    inline Pair pairs[2];
    inline int hero = -1; // in a board's ending, the winner (request's player number)

    // A board's ending plays an expression only on its hero's face, and loads it before it looks the hero up: the
    // winner's, if the pair is theirs. Returns whether it is, `is_swapped` whether that is Daisy / Waluigi.
    inline bool heros(int k, bool& is_swapped) {
        const Pair& p = pairs[k];
        for (size_t i = 0; i < p.players.size(); i++) {
            if (p.players[i] == hero) { is_swapped = p.swapped[i]; return true; }
        }
        return false;
    }

    inline bool alone = false; // a minigame of one player (MP2's item minigames): everything is theirs
    inline int each = 1; // how often the scene makes each player's model, one after the other (Balloon Burst: from near and from afar)

    inline void scene(bool one_player = false, int times = 1) {
        alone = one_player;
        each = times;
        for (Pair& p : pairs) {
            p.reads.clear();
            p.models.clear();
            p.current = -1;
            p.counting = false;
            p.scan = 0;
            p.looked_up = -1; // the scene before's says nothing of this one
        }
    }
    inline void party(const int32_t (&chars)[4]) {
        for (int k = 0; k < 2; k++) {
            Pair& p = pairs[k];
            p = Pair{};
            p.stand_in = k + 1;
            for (int i = 0; i < 4; i++) {
                if (chars[i] != k + 1 && chars[i] != k + 6) continue;
                p.players.push_back(i);
                p.swapped.push_back(chars[i] == k + 6);
            }
        }
    }
    // The game read the character (`chr`) of the player at request number `port`. Returns the pair it is of, or -1.
    // Another character's look-up ends this pair's: what is loaded next is likely that player's.
    inline int looked_up(int port, int chr) {
        int of = -1;
        for (int k = 0; k < 2; k++) {
            Pair& p = pairs[k];
            int at = -1;
            if (chr == p.stand_in) {
                for (size_t i = 0; i < p.players.size(); i++) {
                    if (p.players[i] == port) at = (int)i;
                }
            }
            p.looked_up = at;
            p.sure = false;
            if (at >= 0) {
                p.spoke = at;
                // Both looked up one after the other says nothing: a scene that reads everyone's character first and
                // loads after (Grab Bag, Look Away). Read again, it is that player's.
                p.scan = (p.scan >> at & 1) ? 1u << at : p.scan | 1u << at;
            }
            if (at >= 0) of = k;
        }
        return of;
    }
    // Whether the file is read for Daisy / Waluigi.
    inline bool swapped(int k, uint32_t file, bool model) {
        Pair& p = pairs[k];
        if (p.players.empty()) return false;
        if (p.sure && p.looked_up >= 0) {
            const int who = p.looked_up;
            p.sure = false;
            p.looked_up = -1;
            p.scan = 0;
            return p.swapped[who];
        }
        int nth = 0;
        bool found = false;
        for (auto& r : p.reads) {
            if (r.first == file) { nth = r.second++; found = true; break; }
        }
        if (!found) p.reads.push_back({ file, 1 });
        if (p.players.size() == 1) return p.swapped[0];
        int count = (int)p.players.size();
        int who;
        const bool scanned = !alone && (p.scan & (p.scan - 1)) != 0;
        if (p.looked_up >= 0 || scanned) {
            who = scanned ? nth % count : p.looked_up;
            p.looked_up = -1;
            p.scan = 0;
        } else if ((p.counting && !alone) || p.current < 0) {
            who = nth % count;
        } else {
            who = p.current;
        }
        // (A board's ending can make its hero twice: there the look-up is believed.)
        if (model && !alone && hero < 0) {
            // The same model again for the same player: it is the other's.
            int made = 0;
            for (auto& m : p.models) {
                if (m.first == file && m.second == who && !p.counting && nth < count * each && ++made >= each) {
                    who = (who + 1) % count;
                    p.counting = true;
                    break;
                }
            }
            p.models.push_back({ file, who });
        }
        p.current = who;
        static const bool log = std::getenv("MPU_LOG_READS") != nullptr;
        if (log) fprintf(stderr, "[ultimate-pick] %X/%X for player %d%s\n", file >> 16, file & 0xFFFF, p.players[who], p.counting ? " (counted)" : "");
        return p.swapped[who];
    }
}
