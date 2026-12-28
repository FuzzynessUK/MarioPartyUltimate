// The players' costumes, where two may be the same character in different ones: whose model a file is read for. The games
// ask by character, so it goes by the player whose character was looked up just before (include/mpu_player_watch.h for
// MP3's code and the patches, ultimate_vm.cpp for MP1's and MP2's). Where a scene looks everybody up first and loads after,
// the reads of one model are counted. With no character twice it is always that character's one player.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include "mpu_whose.h"

int mpu_costumes[8] = { 0 }; // by character: the last player's who has it

namespace {
    int party_chr[4] = { -1, -1, -1, -1 }, party_costume[4] = {};
    bool twice = false;
    struct Read { uint32_t file; int32_t of[4]; }; // a model's file, and how often each player had it
    // (plain numbers only: an online minigame that goes back a few frames puts it all back)
    struct State {
        int32_t scene, unused[4]; // the scene
        int32_t current[8];             // by character: whose its last model was
        int32_t models[4];              // the models each player had
        uint32_t scan[8];               // ... and the players looked up since then
        Read reads[24];
        int32_t count;
    } s;
    void begin(int scene) {
        for (int c = 0; c < 8; c++) s.current[c] = -1, s.scan[c] = 0;
        for (int32_t& m : s.models) m = 0;
        s.count = 0;
        s.scene = scene;
    }
}

void mpu_wear(const int (&chrs)[4], const int (&costumes)[4]) {
    for (int& c : mpu_costumes) c = 0;
    unsigned seen = 0;
    twice = false;
    for (int p = 0; p < 4; p++) {
        party_chr[p] = chrs[p] < 0 ? -1 : chrs[p] & 7;
        party_costume[p] = costumes[p] % 6;
        if (party_chr[p] < 0) continue;
        twice |= (seen >> party_chr[p] & 1) != 0;
        seen |= 1u << party_chr[p];
        mpu_costumes[party_chr[p]] = party_costume[p];
    }
    begin(-1);
}
int mpu_costume_of(int player, int chr) {
    if (player >= 0 && player < 4 && party_chr[player] == (chr & 7)) return party_costume[player];
    return mpu_costumes[chr & 7];
}
extern "C" void mpu_character_read(uint32_t player) {
    if (!twice || player > 3) return;
    const int chr = party_chr[player];
    static const bool log = std::getenv("MPU_LOG_WHOSE") != nullptr && std::getenv("MPU_LOG_WHOSE")[0] == '2';
    if (log) fprintf(stderr, "[whose] read %u\n", player + 1);
    if (chr < 0) return;
    s.scan[chr] = (s.scan[chr] >> player & 1) ? 1u << player : s.scan[chr] | 1u << player;
}
int mpu_worn_by(int chr, uint32_t file, int scene, bool read) {
    chr &= 7;
    if (!twice) return mpu_costumes[chr];
    int who[4], n = 0;
    for (int p = 0; p < 4; p++) if (party_chr[p] == chr) who[n++] = p;
    if (n < 2) return mpu_costumes[chr];
    if (scene != s.scene) begin(scene);
    int at = 0;
    while (at < s.count && s.reads[at].file != file) at++;
    static const int32_t none[4] = {};
    const int32_t* const had = at < s.count ? s.reads[at].of : none;
    // Several looked up says nothing by itself: then it is one who has not had this model, before that one who has had
    // fewer of any (a 1 vs. 3 game makes the one's from another file first).
    auto next = [&] {
        int best = who[0];
        for (int k = 1; k < n; k++) if (had[who[k]] < had[best] || (had[who[k]] == had[best] && s.models[who[k]] < s.models[best])) best = who[k];
        return best;
    };
    int player;
    if (s.scan[chr] == 0 && s.current[chr] >= 0 && had[s.current[chr]] == 0) player = s.current[chr]; // (another of the same one's: high and low)
    else if (s.scan[chr] != 0 && (s.scan[chr] & (s.scan[chr] - 1)) == 0) player = __builtin_ctz(s.scan[chr]);
    else player = next();
    if (read) {
        if (at == s.count && s.count < 24) s.reads[s.count++] = { file, { 0, 0, 0, 0 } };
        if (at < s.count) s.reads[at].of[player]++;
        s.models[player]++;
        s.current[chr] = player;
        s.scan[chr] = 0;
        static const bool log = std::getenv("MPU_LOG_WHOSE") != nullptr;
        if (log) fprintf(stderr, "[whose] scene %X file %X: player %d, costume %d\n", scene, file, player + 1, party_costume[player]);
    }
    return party_costume[player];
}
void mpu_whose_scene() { begin(-1); }
void mpu_whose_state(const std::function<void(void*, size_t)>& add) { add(&s, sizeof s); }
