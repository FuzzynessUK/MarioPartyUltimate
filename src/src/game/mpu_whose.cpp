// The players' costumes, where two may be the same character in different ones: whose model a file is read for. The games
// ask by character, so it goes by the player whose character was looked up just before (include/mpu_player_watch.h for
// MP3's code and the patches, ultimate_vm.cpp for MP1's and MP2's). Where a scene looks everybody up first and loads after,
// the reads of one model are counted. With no character twice it is always that character's one player.
#include "recomp.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include "mpu_whose.h"

bool mpu_vm_minigame(); // (ultimate_vm.cpp)
int mpu_vm_program();

int mpu_costumes[8] = { 0 }; // by character: the last player's who has it

namespace {
    int party_chr[4] = { -1, -1, -1, -1 }, party_costume[4] = {}, party_pad[4] = { 0, 1, 2, 3 }; // by the party's places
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
        int32_t last[8];                // by character: who was looked up last
        int32_t order[4];               // the party as looked up last, the latest at the end (till the first model)
        int32_t loads;                  // the players' models read
    } s;
    void begin(int scene) {
        for (int c = 0; c < 8; c++) s.current[c] = -1, s.scan[c] = 0;
        for (int32_t& m : s.models) m = 0;
        for (int32_t& l : s.last) l = -1;
        for (int i = 0; i < 4; i++) s.order[i] = i;
        s.count = s.loads = 0;
        s.scene = scene;
    }
    // Every minigame of the three was played once with four different characters, and whose each model was written down.
    // A minigame reads the model of the player it looked up last. These don't: they look everybody up first, or each one
    // only after the model (`each` models a player, in the order of the look-ups, or back from the last).
    struct Way { int scene, players, each; bool back; };
    const Way ways[] = {
        { 0x07, 4, 1, true }, { 0x08, 4, 2, false }, { 0x0F, 4, 2, false }, { 0x16, 4, 1, false },
        { 0x25, 4, 1, false }, { 0x31, 2, 2, false },
        { 0x218, 4, 1, false }, // MP2's 26th
    };
    const Way* way_of(int scene) {
        for (const Way& w : ways) if (w.scene == scene) return &w;
        return nullptr;
    }
}

void mpu_wear(const int (&chrs)[4], const int (&costumes)[4], const int (&pads)[4]) {
    for (int& c : mpu_costumes) c = 0;
    unsigned seen = 0;
    twice = false;
    for (int p = 0; p < 4; p++) {
        party_chr[p] = chrs[p] < 0 ? -1 : chrs[p] & 7;
        party_costume[p] = costumes[p] % 6;
        party_pad[p] = pads[p] & 3;
        if (party_chr[p] < 0) continue;
        twice |= (seen >> party_chr[p] & 1) != 0;
        seen |= 1u << party_chr[p];
        mpu_costumes[party_chr[p]] = party_costume[p];
    }
    begin(-1);
}
static int place_of(int pad) {
    for (int p = 0; p < 4; p++) if (party_pad[p] == pad) return p;
    return -1;
}
int mpu_costume_of(int pad, int chr) {
    const int p = place_of(pad);
    if (p >= 0 && party_chr[p] == (chr & 7)) return party_costume[p];
    return mpu_costumes[chr & 7];
}
// mpu_outfit(controller, character): what the player at a controller wears as that character (0 their own clothes, 1..5 a land's).
extern "C" void mpu_outfit(uint8_t*, recomp_context* ctx) { ctx->r2 = (gpr)(int32_t)mpu_costume_of(int(ctx->r4) & 3, int(ctx->r5) & 7); }
extern "C" void mpu_character_read(uint8_t* rdram, uint32_t player) {
    // Tests: MPU_LOG_WHOSE=3 with four different characters: every look-up, and below whose each model really is.
    static const bool truth = std::getenv("MPU_LOG_WHOSE") != nullptr && std::getenv("MPU_LOG_WHOSE")[0] == '3';
    if (truth && player < 4) fprintf(stderr, "[T] r %u\n", player + 1);
    if (!twice || player > 3) return;
    // (the game's players stand in turn order; the controller, at 2, says who this is)
    const int place = place_of(rdram[(0x000D1108 + player * 0x38 + 2) ^ 3]);
    if (place < 0) return;
    const uint32_t stands = player;
    player = uint32_t(place);
    const int chr = party_chr[player];
    static const bool log = std::getenv("MPU_LOG_WHOSE") != nullptr && std::getenv("MPU_LOG_WHOSE")[0] == '2';
    if (log) fprintf(stderr, "[whose] read place %u, who stands %u.\n", player + 1, stands + 1);
    if (chr < 0) return;
    int32_t scene;
    memcpy(&scene, rdram + 0x000CE200, 4);
    if (scene != s.scene) begin(scene);
    s.last[chr] = int32_t(player);
    if (s.loads == 0) {
        int i = 0;
        while (i < 3 && s.order[i] != int32_t(player)) i++;
        for (; i < 3; i++) s.order[i] = s.order[i + 1];
        s.order[3] = int32_t(player);
    }
    s.scan[chr] = (s.scan[chr] >> player & 1) ? 1u << player : s.scan[chr] | 1u << player;
}
int mpu_worn_by(int chr, uint32_t file, int scene, bool read) {
    chr &= 7;
    static const bool truth = std::getenv("MPU_LOG_WHOSE") != nullptr && std::getenv("MPU_LOG_WHOSE")[0] == '3';
    if (truth) for (int p = 0; p < 4; p++) if (party_chr[p] == chr) fprintf(stderr, "[T] %s %d %X %X\n", read ? "L" : "a", p + 1, scene, file);
    if (!twice) return mpu_costumes[chr];
    int who[4], n = 0;
    for (int p = 0; p < 4; p++) if (party_chr[p] == chr) who[n++] = p;
    if (n > 0 && scene != s.scene) begin(scene);
    const int nth = s.loads;
    if (read && n > 0) s.loads++;
    if (n < 2) return mpu_costumes[chr];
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
    int player = -1;
    if (scene > 0 && (scene < 0x47 || (scene == 0x48 && mpu_vm_minigame()))) {
        if (const Way* w = way_of(scene == 0x48 ? mpu_vm_program() : scene)) {
            const int k = nth / w->each % w->players; // (the first one looked up first either way)
            const int p = s.order[4 - w->players + (w->back ? (w->players - k) % w->players : k)];
            if (party_chr[p] == chr) player = p;
        }
        if (player < 0) player = s.last[chr];
    }
    if (player >= 0) {}
    else if (s.scan[chr] == 0 && s.current[chr] >= 0 && had[s.current[chr]] == 0) player = s.current[chr]; // (another of the same one's: high and low)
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
