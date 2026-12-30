// A match online (the engine's netplay: lib/mario-party-engine/docs/netplay.md) for Ultimate. The game itself is kept in
// step by the engine: every copy starts from its boot and plays the same pads. What is Ultimate's own and not in the
// game's memory (the party set up in the room, costumes, the options, a saved party) goes from the host to every copy
// with the match's save (mp_netplay::set_extra_save), and the natives that would ask this copy's own menus say that.
#include "ultimate_online.h"
#include "mpu_whose.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "recomp.h"
#include "librecomp/helpers.hpp"
#include "librecomp/addresses.hpp"
#include "librecomp/game.hpp"

#include "../../lib/mario-party-engine/src/netplay/engine_native.h"

void mpu_players_open();  // ultimate_places.inl
void mpu_request_reset(); // ultimate_ui.cpp: back to the title
void mpu_vm_forget();     // ultimate_vm.cpp: the other game's code is not in memory any more

bool mpu_vm_minigame_played(); // ultimate_vm.cpp
bool mpu_vm_lone_player();
namespace {
    std::vector<int32_t> given;
    std::vector<uint8_t> given_save;
    bool played = false;
    std::mutex why_mutex;
    std::string ended_why;
    constexpr char kMark[4] = { 'M', 'P', 'U', '5' };
    constexpr size_t kMostSave = 0x10000;

    std::vector<uint8_t> take() { // the host's
        int32_t v[kOnlineWords] = {};
        mpu_online_party(v);
        std::vector<uint8_t> out(kMark, kMark + 4);
        for (int32_t w : v) for (int k = 0; k < 4; k++) out.push_back((uint8_t)((uint32_t)w >> (k * 8)));
        const std::vector<uint8_t> save = mpu_online_own_save();
        out.insert(out.end(), save.begin(), save.end());
        return out;
    }
    // Numbers of a party a menu could have made (the bytes come over the network).
    bool sane(const std::vector<int32_t>& v) {
        auto in = [&](int i, int from, int to) { return v[i] >= from && v[i] <= to; };
        bool ok = (in(0, 1, 14) || in(0, 100, 105)) && in(1, 1, 99) && in(14, 0, 4) && in(15, 0, 4) && in(16, 0, 0x7FFFF) && (v[16] >> 13 & 3) != 3 && (v[16] >> 15 & 3) != 3 && (v[16] & 0xFF) <= 4 && (v[16] >> 10 & 3) != 3 && ((v[17] & 0x40000000) == 0 || (v[17] & 3) == 1) && (v[17] >> 28 & 3) != 3 && (v[17] >> 5 & 3) != 3 && in(18, 0, 7);
        for (int i = 0; i < 4; i++) ok = ok && in(2 + i, 0, 7) && in(6 + i, 0, 1) && in(10 + i, 0, 2) && in(19 + i, 0, 9) && in(28 + i, 0, 5);
        for (int i = 23; i < 28; i++) ok = ok && in(i, 0, 2);
        ok = ok && in(36, 0, 4) && (v[36] == 3 ? in(37, 0, 5) : in(37, 1, v[36] == 4 ? 255 : 50)) && in(38, 0, 3) && in(39, 0, 1) && in(40, 0, 15) && in(kOnlineWords - 1, 0, 13) && (v[kOnlineWords - 1] >> 1 & 3) != 3 && ((uint32_t)v[kExtrasWord] >= 2) && (v[kExtrasWord] >> 23 & 3) != 3 && (v[kExtrasWord] >> 25 & 3) != 3 && (v[kExtrasWord] >> 3 & 3) != 3 && (v[kExtrasWord] >> 5 & 3) != 3 && (v[kExtrasWord] >> 1 & 3) != 0 && (v[kExtrasWord] >> 27 & 5) != 5; // (the pool: any bits; names: read letter by letter)
        return ok;
    }
    void use(const std::vector<uint8_t>& in) {
        given.clear();
        given_save.clear();
        played = false;
        const size_t head = 4 + kOnlineWords * 4;
        if (in.size() < head || in.size() > head + kMostSave || std::memcmp(in.data(), kMark, 4) != 0) {
            fprintf(stderr, "[ultimate-online] no party came with the match (%zu bytes)\n", in.size());
            return;
        }
        for (int i = 0; i < kOnlineWords; i++) {
            uint32_t w = 0;
            for (int k = 0; k < 4; k++) w |= (uint32_t)in[4 + i * 4 + k] << (k * 8);
            given.push_back((int32_t)w);
        }
        if (!sane(given)) {
            fprintf(stderr, "[ultimate-online] the host's party is not one a menu makes:");
            for (int32_t w : given) fprintf(stderr, " %X", w);
            fprintf(stderr, "\n");
            given.clear();
            return;
        }
        given_save.assign(in.begin() + head, in.end());
        fprintf(stderr, "[ultimate-online] the host's party: board %d, %d turns, players %d %d %d %d, computers %d%d%d%d, saved %zu\n", given[0], given[1], given[2], given[3], given[4], given[5],
            given[6], given[7], given[8], given[9], given_save.size());
    }
    // --- the places at the table: whose controller plays which player now ---
    // Every copy changes them on the same frame, from what the agreed pads say: a guest who is gone reads netplay::GONE;
    // the host's Change Ports (the escape menu) goes with the host's own pad, as buttons no N64 pad has (kPlaces) and the
    // order's number where the stick is.
    constexpr uint32_t kPlaces = 0x00C0u << 16;
    int from[4] = { 0, 1, 2, 3 };  // the match's port each of the game's four plays from
    bool gone[4] = {};             // by the match's port
    int since[4] = {};             // frames since that place's player went
    std::atomic<bool> changed{ false };
    std::atomic<int> asked{ -1 };
    std::vector<uint32_t> taken_out; // ... and their addresses, for the room after the match
    std::atomic<int> take_out{ 0 }; // the seat the host sends away (done on the game's thread)
    std::mutex places_mutex;       // (the escape menu reads them on another thread)
    void order_of(int n, int out[4]) { // the n'th of the 24 orders of four
        int left[4] = { 0, 1, 2, 3 }, k = 4, f = 6;
        n %= 24;
        for (int i = 0; i < 4; i++) {
            const int at = n / f;
            n %= f;
            out[i] = left[at];
            for (int j = at; j + 1 < k; j++) left[j] = left[j + 1];
            k--;
            f = k > 1 ? f / k : 1;
        }
    }
    void before(netplay::Inputs& local) {
        if (const int s = take_out.exchange(0); s > 0 && mpu_online_host()) {
            if (const uint32_t ip = mp_netplay::session()->drop(s); ip != 0) taken_out.push_back(ip);
        }
        // tests: MPU_LAB_SWAP=<frame>,<place>,<place> as the Players page's buttons; MPU_LAB_KICK=<frame>,<place>;
        // MPU_LAB_PLAYERS=<frame> opens that page.
        static const char* const lab[3] = { std::getenv("MPU_LAB_SWAP"), std::getenv("MPU_LAB_KICK"), std::getenv("MPU_LAB_PLAYERS") };
        static int frames = 0;
        frames++;
        int f = 0, a = 0, b = 0;
        if (lab[0] && std::sscanf(lab[0], "%d,%d,%d", &f, &a, &b) == 3 && f == frames) mpu_online_swap(a, b);
        if (lab[1] && std::sscanf(lab[1], "%d,%d", &f, &a) == 2 && f == frames) mpu_online_take_out(a);
        if (lab[2] && std::atoi(lab[2]) == frames) mpu_players_open();
        const int n = asked.exchange(-1);
        if (n >= 0 && mpu_online_host()) local.pads[0][0] = kPlaces | uint32_t(n) << 8;
    }
    void after(netplay::Inputs& agreed) {
        netplay::Session* s = mp_netplay::session();
        std::lock_guard lock{ places_mutex };
        for (int p = 0; p < 4; p++) {
            for (int r = 0; r < netplay::READS; r++) {
                uint32_t& pad = agreed.pads[p][r];
                const uint32_t mark = pad & kPlaces;
                if (mark == kPlaces) {
                    if (s != nullptr && s->port_seat(p) == 0) { order_of(int(pad >> 8 & 0xFF), from); changed = true; }
                    pad = 0;
                } else if (mark == netplay::GONE) {
                    if (!gone[p]) { gone[p] = true; changed = true; fprintf(stderr, "[ultimate-online] the player of port %d is gone: the computer plays on\n", p + 1); }
                }
                pad &= ~kPlaces;
            }
        }
        netplay::Inputs by_place = agreed;
        for (int p = 0; p < 4; p++) {
            for (int r = 0; r < netplay::READS; r++) by_place.pads[p][r] = agreed.pads[from[p]][r];
            by_place.err[p] = agreed.err[from[p]];
            // The game may be waiting for the one who went: their A now and then, until it has taken the computer up.
            if (gone[from[p]] && ++since[from[p]] < 900 && since[from[p]] % 40 < 3) for (int r = 0; r < netplay::READS; r++) by_place.pads[p][r] = 0x8000u << 16;
        }
        agreed = by_place;
        static const bool log_pads = std::getenv("MPU_LAB_PADS") != nullptr; // a test's: every press the game is given
        static uint32_t held[4] = {};
        for (int p = 0; log_pads && p < 4; p++) {
            const uint32_t now = (agreed.pads[p][0] | agreed.pads[p][netplay::READS - 1]) >> 16;
            if (now != held[p]) fprintf(stderr, "[pads] %u: P%d %04X err %X\n", s != nullptr ? s->frame_number() : 0u, p + 1, now, agreed.err[p]);
            held[p] = now;
        }
    }
    bool computer(int p);
    // (mpu_vm_minigame_played: ultimate_vm.cpp)
    // Whose turn it is on a board (golf: netplay::Session::set_turn), the match's port: that player's own copy is ahead, with
    // no delay on their buttons, and what the others press goes through it. -1, everyone's frames, with each one's delay:
    // the opening (all four hit their order's dice), the minigames and their rules, the results, the menus.
    bool turns_on = false; // the board's turns have begun
    // Which controllers a board's events have read of late (mpu_board_pad; the frames are in the game's own memory, NETPLAY_STATE).
    // One player's alone, on turn or not (whom a Boo robs), is golf with that player's copy ahead; several at once (the
    // snowball, Big Boo, dice thrown together) are played on guesses, as a minigame is.
    uint32_t frame_at = 0, read_at = 0;
    struct Pressers { bool all = false; int one = -1; };
    Pressers pressers(uint8_t* rdram, int on_turn) {
        constexpr uint32_t Lately = 45, Together = 3;
        Pressers p;
        if (frame_at == 0) return p;
        const uint32_t now = (uint32_t)MEM_W(0, (gpr)(int32_t)frame_at);
        const uint32_t robbed = (uint32_t)MEM_W(20, (gpr)(int32_t)read_at); // (netplay.c's mpu_robbed_for)
        if (robbed > now && robbed - now <= 900) {
            const int whom = (int)MEM_W(24, (gpr)(int32_t)read_at);
            int people = 0;
            for (int k = 0; k < 4; k++) if ((whom == 4 || whom == k) && k != on_turn && !computer(k)) people++, p.one = k;
            p.all = whom == 4 && people > 0; // (Big Boo: everybody together, however many they are)
            if (p.all) p.one = -1;
            return p;
        }
        int others = 0;
        bool his = false;
        for (int k = 0; k < 4; k++) {
            const uint32_t at = (uint32_t)MEM_W(k * 4, (gpr)(int32_t)read_at);
            if (at == 0 || now + 1 - at > Lately) continue;
            if (k == on_turn) his = now + 1 - at <= Together;
            else if (!computer(k)) others++, p.one = k;
        }
        p.all = others > 1 || (others == 1 && his);
        if (others != 1 || his) p.one = -1;
        return p;
    }
    // The board the match is on, whoever's turn it is: -1 none, else 1.
    bool on_board(uint8_t* rdram) {
        const int32_t ov = MEM_W(0, (gpr)(int32_t)0x800CE200);
        const bool duel = given.size() > 36 && given[36] == 3;
        return given.size() > 36 && (given[36] == 0 || duel) && (duel ? ov >= 0x5B && ov <= 0x60 : ov >= 0x47 && ov <= 0x4D);
    }
    // The controller of the player on turn: the players stand in the order of their turns, each with their own.
    int pad_on_turn(uint8_t* rdram) {
        const int who = (int)(int8_t)MEM_B(0, (gpr)(int32_t)0x800CD067);
        return who < 0 || who > 3 ? -1 : (int)MEM_BU(who * 0x38, (gpr)(int32_t)0x800D110A) & 3;
    }
    int turn_of(uint8_t* rdram) {
        auto s8_at = [&](uint32_t a) { return (int)(int8_t)MEM_B(0, (gpr)(int32_t)a); };
        const int32_t ov = MEM_W(0, (gpr)(int32_t)0x800CE200);     // omovl
        const int32_t mode = MEM_W(0, (gpr)(int32_t)0x800D1240);   // mbGameMode: 0 to 0x13, 1 on in a turn
        const int who = pad_on_turn(rdram);                        // (GwSystem.current_player_index's)
        const bool duel = given.size() > 36 && given[36] == 3;     // Duel Mode: its boards count a turn the same way
        const bool board = duel ? ov >= 0x5B && ov <= 0x60 : ov >= 0x47 && ov <= 0x4D; // (0x47: MP1's and MP2's)
        const bool theirs = (ov >= 0x3B && ov <= 0x40) || (ov >= 0x42 && ov <= 0x46) || ov == 0x6A || (duel && ov == 0x5A); // item, Game Guy, Chance Time, the way from a duel board to them
        static const bool say = std::getenv("MPU_PAD_LOG") != nullptr; // tests: what decides it, as it changes
        if (say && frame_at != 0) {
            static int was[7] = { -9 };
            const uint32_t now = (uint32_t)MEM_W(0, (gpr)(int32_t)frame_at), robbed = (uint32_t)MEM_W(20, (gpr)(int32_t)read_at);
            const int is[7] = { ov, mode > 0 ? 1 : mode, who, mpu_vm_minigame_played(), mpu_vm_lone_player(), robbed > now ? 1 : 0, robbed > now ? (int)MEM_W(24, (gpr)(int32_t)read_at) : -1 };
            if (std::memcmp(was, is, sizeof is) != 0) fprintf(stderr, "[lead] frame %u: scene %X mode %d on turn %d minigame %d lone %d robbed %d pad %d\n", now, is[0], mode, is[2], is[3], is[4], is[5], is[6]);
            std::memcpy(was, is, sizeof is);
        }
        if (given.size() <= 36 || (given[36] != 0 && !duel) || who < 0 || who > 3) return -1;
        if (board && mode >= 1 && mode <= 0x13) turns_on = true;
        if (!turns_on || (!board && !theirs)) return -1;
        if (mpu_vm_minigame_played() && !mpu_vm_lone_player()) return -1; // (MP1's and MP2's run in a board's scene)
        std::lock_guard lock{ places_mutex };
        if (board && !duel) if (const Pressers p = pressers(rdram, who); p.one >= 0) return from[p.one]; // (a duel board's turn is one player's to its end)
        if (!computer(who)) return from[who];
        netplay::Session* s = mp_netplay::session();
        for (int p = 0; s != nullptr && p < 4; p++) if (s->port_seat(p) == 0) return p; // a computer's: the host's copy
        return -1;
    }
    // A minigame (not one a board's turn is led in): played on guesses, with one frame of delay on one's own buttons. MP1's and
    // MP2's are in a board's scene; what their interpreter keeps is put back with the game (mpu_vm_state).
    bool rolling(uint8_t* rdram) {
        static const bool off = std::getenv("MPNET_NO_ROLLBACK") != nullptr; // tests (every copy the same)
        const int32_t ov = MEM_W(0, (gpr)(int32_t)0x800CE200); // omovl
        if (!off && on_board(rdram) && !mpu_vm_minigame_played()) {
            static const bool golf = std::getenv("MPNET_BOARD_GOLF") != nullptr; // tests: the events as golf
            std::lock_guard lock{ places_mutex };
            return !golf && given[36] != 3 && pressers(rdram, pad_on_turn(rdram)).all;
        }
        return !off && ((ov >= 0x01 && ov <= 0x3A) || ov == 0x41 || (mpu_vm_minigame_played() && !mpu_vm_lone_player()));
    }
    bool computer(int p) { return (size_t(6 + from[p]) < given.size() && given[6 + from[p]] != 0) || gone[from[p]]; }
    void places_anew() {
        std::lock_guard lock{ places_mutex };
        for (int p = 0; p < 4; p++) { from[p] = p; gone[p] = false; since[p] = 0; }
        changed = false;
        asked = -1;
        turns_on = false;
    }
    void message(const std::string&, const std::string& text) { // the match is over or couldn't begin: the title says so
        mpu_match_helpers_stop();
        std::lock_guard lock{ why_mutex };
        if (!ended_why.empty() || text == "You left the match") return;
        ended_why = text;
        mpu_request_reset();
    }
}

#include <algorithm>
#include <functional>
#include <utility>
bool mpu_online() { return mp_netplay::session() != nullptr && mp_netplay::playing(); }
// patches/tile_now.h's: whether a board's tiles are read and decompressed where they are asked for, and the bytes.
extern "C" void mpu_tiles_now(uint8_t* rdram, recomp_context* ctx) {
#ifdef MP_ROLLBACK_PROOF
    _return<int32_t>(ctx, 1);
#else
    _return<int32_t>(ctx, mpu_online());
#endif
}
extern "C" void mpu_rom_read(uint8_t* rdram, recomp_context* ctx) {
    recomp::do_rom_read(rdram, ctx->r4, (uint32_t)ctx->r5 | recomp::rom_base, (uint32_t)ctx->r6);
}
bool mpu_online_rumble() { // whether controllers may shake: not in a match (netplay.cpp's mpu_rumble)
    return !mp_netplay::playing();
}
int mpu_online_port(int place) { // the match's port that plays the game's player
    std::lock_guard lock{ places_mutex };
    return place >= 0 && place < 4 ? from[place] : place;
}
// A duel board's number of turns, which it sets itself (us.toml): 20; tests: MPU_LAB_DUEL_TURNS.
extern "C" int mpu_lab_duel_turns(int turns) {
    static const char* const lab = std::getenv("MPU_LAB_DUEL_TURNS");
    return lab != nullptr ? std::atoi(lab) : turns;
}
// Whether START on the game's controller `pad` is a guest's: the board's own menu (its settings, controllers, save and quit)
// is the host's (us.toml). The same answer on every copy.
extern "C" int mpu_online_guest_pad(int pad) {
    netplay::Session* s = mpu_online() ? mp_netplay::session() : nullptr;
    return s != nullptr && s->port_seat(mpu_online_port(pad)) != 0;
}
int mpu_online_who(int place) {
    netplay::Session* s = mpu_online() ? mp_netplay::session() : nullptr;
    std::lock_guard lock{ places_mutex };
    if (s == nullptr || place < 0 || place > 3 || computer(place)) return 0;
    const int seat = s->port_seat(from[place]), pad = s->port_controller(from[place]);
    return seat < 0 || pad < 0 ? 0 : 1 + seat * 4 + pad;
}
bool mpu_online_computer(int place) {
    std::lock_guard lock{ places_mutex };
    return place >= 0 && place < 4 && computer(place);
}
// us.toml's hooks where a board's events read a controller (tools/gen_pad_hooks.py) and the interpreter's loads: `at` is where from.
void mpu_online_pads_at(uint32_t frame, uint32_t read) { frame_at = frame, read_at = read; }
void mpu_online_pad_read(uint8_t* rdram, int pad) {
    if (pad < 0 || pad > 3 || read_at == 0 || !mpu_online()) return;
    static const bool say = std::getenv("MPU_PAD_LOG") != nullptr; // tests: a controller read again after a while
    if (say) {
        const uint32_t now = (uint32_t)MEM_W(0, (gpr)(int32_t)frame_at), was = (uint32_t)MEM_W(pad * 4, (gpr)(int32_t)read_at);
        if (was == 0 || now + 1 - was > 45) fprintf(stderr, "[pads] frame %u: pad %d, on turn %d\n", now, pad, pad_on_turn(rdram));
    }
    MEM_W(pad * 4, (gpr)(int32_t)read_at) = MEM_W(0, (gpr)(int32_t)frame_at) + 1;
}
// Boo at somebody's coins, each frame of the victim's pressing (us.toml), and whether that is now: no pause meanwhile.
extern "C" void mpu_theft(uint8_t* rdram) {
    if (read_at != 0) MEM_W(16, (gpr)(int32_t)read_at) = MEM_W(0, (gpr)(int32_t)frame_at) + 6;
}
// His scene on MP3's boards begins (the victim) and ends (-1), as mpu_robbed_for.
extern "C" void mpu_robbed(uint8_t* rdram, int who) {
    if (read_at == 0) return;
    MEM_W(20, (gpr)(int32_t)read_at) = who < 0 ? 0 : MEM_W(0, (gpr)(int32_t)frame_at) + 900;
    if (who >= 0) MEM_W(24, (gpr)(int32_t)read_at) = MEM_BU((who & 3) * 0x38, (gpr)(int32_t)0x800D110A) & 3;
}
extern "C" int mpu_theft_now(uint8_t* rdram) {
    if (read_at == 0) return 0;
    const uint32_t till = (uint32_t)MEM_W(16, (gpr)(int32_t)read_at), now = (uint32_t)MEM_W(0, (gpr)(int32_t)frame_at);
    return till != 0 && till - now < 1200;
}
extern "C" void mpu_board_pad(uint8_t* rdram, gpr at) {
    for (const uint32_t list : { 0x800C9520u, 0x800D5558u, 0x800D1244u }) {
        if ((uint32_t)at - list < 8) return mpu_online_pad_read(rdram, int((uint32_t)at - list) / 2);
    }
}
// What of it is the game's state, for a frame put back (the engine's rollback).
void mpu_online_state(const std::function<void(void*, size_t)>& add) {
    mpu_whose_state(add);
    add(from, sizeof from);
    add(gone, sizeof gone);
    add(since, sizeof since);
}
bool mpu_online_places_changed() { return changed.exchange(false); }
void mpu_online_swap(int a, int b) { // the host's: two players change places from the next frame on
    if (!mpu_online_host() || a < 0 || b < 0 || a > 3 || b > 3) return;
    int want[4], one[4];
    {
        std::lock_guard lock{ places_mutex };
        for (int p = 0; p < 4; p++) want[p] = from[p];
    }
    std::swap(want[a], want[b]);
    for (int n = 0; n < 24; n++) {
        order_of(n, one);
        if (std::equal(one, one + 4, want)) asked = n;
    }
}
void mpu_online_take_out(int place) { // the host's: this guest is out of the match
    netplay::Session* s = mpu_online_host() ? mp_netplay::session() : nullptr;
    if (s == nullptr) return;
    const int seat = s->port_seat(mpu_online_port(place));
    if (seat > 0) take_out = seat;
}
bool mpu_online_host() { return mpu_online() && mp_netplay::session()->seat() == 0; }
const std::vector<int32_t>& mpu_online_given() { return given; }
const std::vector<uint8_t>& mpu_online_save() { return given_save; }
void mpu_online_playing() {
    played = true; // (MP1's and MP2's minigames play in this program: no helpers)
}
bool mpu_online_played() { return played; }
void mpu_online_leave(bool over) {
    if (!mpu_online()) return;
    fprintf(stderr, "[ultimate-online] leaving the match%s\n", over ? ": it is played out" : "");
    mpu_match_helpers_stop();
    mp_netplay::session()->leave();
    mpu_online_left(over);
}
void mpu_online_lost(const std::string& why) {
    if (!mpu_online()) return;
    {
        std::lock_guard lock{ why_mutex };
        if (ended_why.empty()) ended_why = why;
    }
    mpu_match_helpers_stop();
    mp_netplay::session()->leave();
    mpu_request_reset();
}
std::vector<uint32_t> mpu_online_taken_out() { return std::exchange(taken_out, {}); }
bool mpu_online_ended(std::string& why) {
    if (mpu_online()) return false;
    std::lock_guard lock{ why_mutex };
    why = ended_why;
    ended_why.clear();
    return true;
}
extern const std::string version_string;         // main.cpp
std::vector<uint8_t> mpu_patch_bytes(); // register_patches.cpp
std::vector<std::pair<std::string, std::array<uint8_t, 16>>> mpu_rom_pieces(); // ultimate_roms.cpp
void mpu_online_register() {
    mp_netplay::set_extra_save(take, use);
    mp_netplay::Hooks& h = mp_netplay::hooks();
    h.show_message = message;
    h.own_messages = true;
    h.build = [] { // the same for this version on Windows and Linux
        std::vector<uint8_t> all = mpu_patch_bytes();
        all.insert(all.end(), version_string.begin(), version_string.end());
        return all;
    };
    h.pieces = mpu_rom_pieces;
    h.go_on = true;
    h.before = before;
    h.after = after;
    h.turn = turn_of;
    h.rolling = rolling;
    h.starting_over = [] {
        mpu_match_helpers_stop();
        mpu_vm_forget();
        places_anew();
        std::lock_guard lock{ why_mutex };
        ended_why.clear();
    };
}

bool mpu_online_sane(const std::vector<int32_t>& words) { return words.size() >= size_t(kOnlineWords) && sane(words); }
