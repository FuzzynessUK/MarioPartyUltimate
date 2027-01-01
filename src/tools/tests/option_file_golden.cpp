// Golden test for Fase 1b (docs/fase1): the party's lines of ultimate_menu.txt, and what a guest reads back from the
// host's words, must be the same through the new tables (mpu_option_file.cpp, mpu_options.cpp's unpack) as through the
// old hand-written code of ultimate_ui.cpp.
//
// old_impl below is a frozen copy of that code as it was before the change (menu_text's and menu_read's party lines,
// change_value's decoding), word for word but for the names of the variables, which are its own copies.
//
// Build and run (no game, no ROM needed), from src/:
//   g++ -std=c++20 -O2 -Iinclude -Isrc/game tools/tests/option_file_golden.cpp src/game/mpu_option_file.cpp src/game/mpu_options.cpp -o file_golden && ./file_golden

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "mpu_option_file.h"
#include "mpu_options.h"

using namespace mpu_opts;

constexpr int custom_count = 150; // (the real one is the minigame table's; any number tests the same code)
constexpr int item_count = 20;
constexpr int drivers_ed = 57;

// Every option as the old code had it: one variable each, the rows as arrays.
namespace old_impl {
std::atomic<int> party_wheel, party_same, party_item_onep, party_mazes, party_boss, party_pool, party_early_lamps, party_boo, party_chaos,
    party_hidden, party_reverse, party_bowser_kind, party_chance_from, party_mushrooms, party_banks, party_battles, party_bowsers, party_chances,
    party_guys, party_items, party_shops, party_guys2, party_new_mushrooms, party_new_minis, party_dark, party_new_mushrooms3, party_new_minis3,
    party_bonus_off, walk_fastest, map_speed, bonus_helper, party_duels, party_onep, party_turns, turns_on;
std::atomic<int> game_opts[5], party_stars[4], party_players[12], party_costumes[4];
std::atomic<bool> party_stars_open;
std::array<std::atomic<bool>, item_count> item_off{};
std::array<std::atomic<bool>, custom_count> custom_off{};
const int kTurns[] = { 10, 15, 20, 25, 30, 35, 40, 45, 50 };

// ---- frozen copy (ultimate_ui.cpp, v1.0.7): menu_text's party lines, in their order ----
std::string text() {
    std::ostringstream o;
    o << "\nturns " << party_turns.load()
      << "\noptions " << party_wheel.load() << ' ' << party_duels.load() << ' ' << party_mushrooms.load() << ' ' << party_onep.load() << "\ngame";
    for (auto& v : game_opts) o << ' ' << v.load();
    o << "\nspeeds " << walk_fastest.load() << ' ' << map_speed.load() << "\nbonushelper " << bonus_helper.load();
    o << "\nextras " << party_bonus_off.load() << ' ' << party_guys.load() << ' ' << party_bowsers.load() << ' ' << party_bowser_kind.load()
      << ' ' << party_battles.load() << ' ' << party_new_mushrooms.load() << ' ' << party_new_minis.load() << ' ' << party_item_onep.load();
    o << "\neachgame " << party_guys2.load() << ' ' << party_new_mushrooms3.load() << ' ' << party_new_minis3.load();
    o << "\nmazes " << party_mazes.load();
    o << "\ncustomout";
    for (int i = 0; i < custom_count; i++) if (custom_off[i]) o << ' ' << i;
    o << "\n|"; // (driversed, written by ultimate_ui.cpp between the two)
    o << "\nitempool " << party_pool.load() << "\nitemsout";
    for (int i = 0; i < item_count; i++) if (item_off[i]) o << ' ' << i;
    o << "\nmp1adds " << party_shops.load() << ' ' << party_items.load();
    o << "\nmp1chance " << party_chances.load() << "\nchancefrom " << party_chance_from.load() << "\nblackstar " << party_dark.load() << "\nboo " << party_boo.load() << "\nhidden " << party_hidden.load() << "\nsamespace " << party_same.load() << "\nchaos " << party_chaos.load() << "\nbanks " << party_banks.load() << "\nreverse " << party_reverse.load() << "\nearlylamps " << party_early_lamps.load() << "\nmp3boss " << party_boss.load();
    o << "\n|"; // (debug, newcostumes)
    o << "\nhandicap";
    for (auto& v : party_stars) o << ' ' << v.load();
    o << ' ' << party_stars_open.load();
    o << "\nparty";
    for (auto& v : party_players) o << ' ' << v.load();
    for (auto& v : party_costumes) o << ' ' << v.load();
    o << "\n|"; // (minigames ... showfps)
    o << "\nshowturns " << turns_on.load();
    return o.str();
}

// ---- frozen copy: menu_read's party lines ----
void read(const std::string& key, std::vector<int> v) {
    auto in_range = [&](size_t i, int most) { return v[i] >= 0 && v[i] <= most; };
    if (key == "turns" && v.size() == 1) for (int t : kTurns) if (t == v[0]) party_turns = t;
    if (key == "options" && v.size() == 4 && in_range(0, 4) && in_range(1, 4) && in_range(2, 4) && in_range(3, 7)) {
        party_wheel = v[0]; party_duels = v[1]; party_mushrooms = v[2]; party_onep = v[3] == 0 ? 6 : v[3];
    }
    if (key == "game" && v.size() == 5 && in_range(0, 1) && in_range(1, 1) && in_range(2, 2) && in_range(3, 2) && (v[4] == 0 || v[4] == 2)) {
        for (int i = 0; i < 5; i++) game_opts[i] = v[i];
    }
    if (key == "customout") for (int i : v) if (i >= 0 && i < custom_count) custom_off[i] = true;
    if (key == "earlylamps" && v.size() == 1 && in_range(0, 1)) party_early_lamps = v[0];
    if (key == "mp3boss" && v.size() == 1 && in_range(0, 1)) party_boss = v[0];
    if (key == "reverse" && v.size() == 1 && in_range(0, 2)) party_reverse = v[0];
    if (key == "banks" && v.size() == 1 && in_range(0, 2)) party_banks = v[0];
    if (key == "samespace" && v.size() == 1 && in_range(0, 1)) party_same = v[0];
    if (key == "chaos" && v.size() == 1 && in_range(0, 2)) party_chaos = v[0];
    if (key == "hidden" && v.size() == 1 && in_range(0, 3)) party_hidden = v[0];
    if (key == "boo" && v.size() == 1 && in_range(0, 1)) party_boo = v[0];
    if (key == "blackstar" && v.size() == 1 && in_range(0, 1)) party_dark = v[0];
    if (key == "chancefrom" && v.size() == 1 && in_range(0, 3)) party_chance_from = v[0];
    if (key == "mp1chance" && v.size() == 1 && in_range(0, 2)) party_chances = v[0];
    if (key == "mp1adds" && v.size() == 2 && in_range(0, 1) && in_range(1, 2)) { party_shops = v[0]; party_items = v[1]; }
    if (key == "itempool" && v.size() == 1 && in_range(0, 3)) party_pool = v[0];
    if (key == "itemsout") for (int i : v) if (i >= 0 && i < item_count) item_off[i] = true;
    if (key == "eachgame" && v.size() == 3 && in_range(0, 2) && in_range(1, 2) && in_range(2, 2)) { party_guys2 = v[0]; party_new_mushrooms3 = v[1]; party_new_minis3 = v[2]; }
    if (key == "mazes" && v.size() == 1) party_mazes = v[0] != 0;
    if (key == "showturns" && v.size() == 1) turns_on = v[0] != 0;
    if (key == "extras" && v.size() == 8 && in_range(7, 1)) { party_item_onep = v[7]; v.resize(7); }
    if (key == "extras" && v.size() == 7 && in_range(4, 2) && in_range(5, 2) && in_range(6, 2)) {
        party_battles = v[4]; party_new_mushrooms = party_new_mushrooms3 = v[5]; party_new_minis = party_new_minis3 = v[6];
        v.resize(4);
    }
    if (key == "extras" && v.size() == 4 && in_range(0, 1) && in_range(1, 2) && in_range(2, 2) && in_range(3, 2)) { party_bonus_off = v[0]; party_guys = party_guys2 = v[1]; party_bowsers = v[2]; party_bowser_kind = v[3]; }
    if (key == "bonushelper" && v.size() == 1 && in_range(0, 1)) bonus_helper = v[0];
    if (key == "speeds" && v.size() == 2 && in_range(0, 1) && in_range(1, 2)) { walk_fastest = v[0]; map_speed = v[1]; }
    if (key == "handicap" && (v.size() == 4 || v.size() == 5) && in_range(0, 9) && in_range(1, 9) && in_range(2, 9) && in_range(3, 9)) {
        for (int i = 0; i < 4; i++) party_stars[i] = v[i];
        party_stars_open = v.size() == 5 ? v[4] != 0 : v[0] + v[1] + v[2] + v[3] > 0;
    }
    if (key == "party" && v.size() == 16) {
        const bool party = true;
        bool ok = true;
        for (size_t i = 0; i < v.size(); i++) ok = ok && in_range(i, i < 4 ? 7 : i < 8 ? 1 : party && i < 12 ? 2 : 5);
        for (int i = 0; party && i < 4; i++) for (int j = 0; j < i; j++) ok = ok && (v[i] != v[j] || v[12 + i] != v[12 + j]);
        if (!ok) return;
        for (size_t i = 0; i < v.size(); i++) (i < 12 ? party_players[i] : party_costumes[i - 12]) = v[i];
    }
}

// ---- frozen copy: change_value's decoding of the host's words (looked) ----
std::vector<std::pair<Id, int>> decoded(const std::vector<int32_t>& looked) {
    const int m = looked[17];
    const uint32_t e = uint32_t(looked[59]);
    return {
        { DUELS, looked[15] == 1 ? 0 : looked[15] }, { WHEEL, looked[16] & 0xFF }, { HIDDEN, looked[16] >> 8 & 3 }, { BANKS, looked[16] >> 10 & 3 }, { SAME, looked[16] >> 12 & 1 }, { CHAOS, looked[16] >> 13 & 3 }, { REVERSE, looked[16] >> 15 & 3 }, { EARLY_LAMPS, looked[16] >> 17 & 1 }, { BOSS, looked[16] >> 18 & 1 }, { ONEP, looked[18] },
        { MUSHROOMS, m >> 30 & 1 ? 4 : int(m & 3) }, { CHANCE_FROM, m >> 2 & 3 }, { SHOPS, m & 16 ? 0 : 1 }, { ITEMS, m >> 5 & 3 },
        { BOO, m >> 31 & 1 }, { DARK, m >> 27 & 1 }, { CHANCES, m >> 28 & 3 }, { GUYS, (e >> 1 & 3) == 3 ? 0 : int(e >> 1 & 3) },
        { GUYS2, (e >> 1 & 3) == 3 ? 0 : int(e >> 1 & 3) }, { NEW_MUSHROOMS3, int(e >> 23 & 3) }, { NEW_MINIS3, int(e >> 25 & 3) },
        { BOWSERS, int(e >> 3 & 3) }, { BOWSER_KIND, int(e >> 5 & 3) }, { NEW_MUSHROOMS, int(e >> 23 & 3) },
        { NEW_MINIS, int(e >> 25 & 3) }, { BATTLES, e >> 27 & 1 ? 1 : e >> 29 & 1 ? 0 : 2 },
        { ITEM_ONEP, int(e >> 28 & 1) }, { MAZES, int(e >> 31) },
    };
}
// ---- end of the frozen copy ----

// Which old variable each option is.
std::atomic<int>* var(Id id) {
    switch (id) {
        case WHEEL: return &party_wheel; case SAME: return &party_same; case ITEM_ONEP: return &party_item_onep; case MAZES: return &party_mazes;
        case BOSS: return &party_boss; case POOL: return &party_pool; case EARLY_LAMPS: return &party_early_lamps; case BOO: return &party_boo;
        case CHAOS: return &party_chaos; case HIDDEN: return &party_hidden; case REVERSE: return &party_reverse; case BOWSER_KIND: return &party_bowser_kind;
        case CHANCE_FROM: return &party_chance_from; case MUSHROOMS: return &party_mushrooms; case BANKS: return &party_banks; case BATTLES: return &party_battles;
        case BOWSERS: return &party_bowsers; case CHANCES: return &party_chances; case GUYS: return &party_guys; case ITEMS: return &party_items;
        case SHOPS: return &party_shops; case GUYS2: return &party_guys2; case NEW_MUSHROOMS: return &party_new_mushrooms; case NEW_MINIS: return &party_new_minis;
        case DARK: return &party_dark; case NEW_MUSHROOMS3: return &party_new_mushrooms3; case NEW_MINIS3: return &party_new_minis3;
        case BONUS_OFF: return &party_bonus_off; case WALK_FASTEST: return &walk_fastest; case MAP_SPEED: return &map_speed; case BONUS_HELPER: return &bonus_helper;
        case DUELS: return &party_duels; case ONEP: return &party_onep; case TURNS: return &party_turns; case TURN_COUNTER: return &turns_on;
        default: break;
    }
    if (id >= STARS_1 && id <= STARS_4) return &party_stars[id - STARS_1];
    if (id >= CHR_1 && id <= LEVEL_4) return &party_players[id - CHR_1];
    if (id >= COSTUME_1 && id <= COSTUME_4) return &party_costumes[id - COSTUME_1];
    if (id >= GAME_MG_SCREEN && id <= GAME_SAVE) return &game_opts[id - GAME_MG_SCREEN];
    return nullptr; // HANDICAP_ON: party_stars_open, a bool
}
} // namespace old_impl

std::mt19937 rng(20270101);
int pick(int lo, int hi) { return lo + int(rng() % unsigned(hi - lo + 1)); }
long checks = 0, failures = 0;

// The new side, in menu_text's order, with the same stand-ins for the lines ultimate_ui.cpp writes between them.
std::string new_text() {
    using mpu_file::Line;
    std::ostringstream o;
    for (Line l : { Line::TURNS, Line::OPTIONS, Line::GAME, Line::SPEEDS, Line::BONUSHELPER, Line::EXTRAS, Line::EACHGAME, Line::MAZES, Line::CUSTOMOUT }) mpu_file::write_line(o, l);
    o << "\n|";
    for (Line l : { Line::ITEMPOOL, Line::ITEMSOUT, Line::MP1ADDS, Line::MP1CHANCE, Line::CHANCEFROM, Line::BLACKSTAR, Line::BOO, Line::HIDDEN,
                    Line::SAMESPACE, Line::CHAOS, Line::BANKS, Line::REVERSE, Line::EARLYLAMPS, Line::MP3BOSS }) mpu_file::write_line(o, l);
    o << "\n|";
    for (Line l : { Line::HANDICAP, Line::PARTY }) mpu_file::write_line(o, l);
    o << "\n|";
    mpu_file::write_line(o, Line::SHOWTURNS);
    return o.str();
}

// Both sides set to the same values: each drawn from [lo(id), hi(id)].
template <class Lo, class Hi> void draw_state(Lo lo, Hi hi) {
    for (int i = 0; i < COUNT; i++) {
        const int v = pick(lo(Id(i)), hi(Id(i)));
        ref(Id(i)) = v;
        if (auto* o = old_impl::var(Id(i))) *o = v;
    }
    old_impl::party_stars_open = ref(HANDICAP_ON) != 0;
    const bool sparse = pick(0, 1);
    for (int i = 0; i < custom_count; i++) { const bool b = pick(0, sparse ? 9 : 1) == 0; list(CUSTOM_OUT)[i] = b; old_impl::custom_off[i] = b; }
    for (int i = 0; i < item_count; i++) { const bool b = pick(0, 1) == 1; list(ITEMS_OUT)[i] = b; old_impl::item_off[i] = b; }
}
void draw_valid() {
    draw_state([](Id id) { return info(id).min; }, [](Id id) { return info(id).max; });
    // (kept values are allowed ones: the turns from their list, saving 0 or 2)
    static const int turns[] = { 10, 15, 20, 25, 30, 35, 40, 45, 50 };
    const int t = turns[pick(0, 8)]; ref(TURNS) = t; old_impl::party_turns = t;
    const int s = pick(0, 1) * 2; ref(GAME_SAVE) = s; old_impl::game_opts[4] = s;
    // (and the players as the screens keep them: no two the same character in the same outfit)
    for (;;) {
        std::vector<int> p;
        for (int i = CHR_1; i <= COSTUME_4; i++) if (i <= LEVEL_4 || i >= COSTUME_1) p.push_back(ref(Id(i)).load());
        if (mpu_file::players_valid(p)) break;
        const int who = pick(0, 3), c = pick(0, 7);
        ref(Id(CHR_1 + who)) = c; old_impl::party_players[who] = c;
    }
}

bool same_state(const char* what, const std::string& detail) {
    bool same = true;
    for (int i = 0; i < COUNT; i++) {
        const int was = Id(i) == HANDICAP_ON ? int(old_impl::party_stars_open.load()) : old_impl::var(Id(i))->load();
        if (was != ref(Id(i)).load()) {
            same = false;
            if (failures < 10) std::printf("DIFFERENT %s: %s old %d new %d | %s\n", what, info(Id(i)).id, was, ref(Id(i)).load(), detail.c_str());
        }
    }
    for (int i = 0; i < custom_count; i++) if (old_impl::custom_off[i] != list(CUSTOM_OUT)[i]) { same = false; if (failures < 10) std::printf("DIFFERENT %s: customout %d | %s\n", what, i, detail.c_str()); }
    for (int i = 0; i < item_count; i++) if (old_impl::item_off[i] != list(ITEMS_OUT)[i]) { same = false; if (failures < 10) std::printf("DIFFERENT %s: itemsout %d | %s\n", what, i, detail.c_str()); }
    checks++;
    if (!same) failures++;
    return same;
}

const char* kKeys[] = { "turns", "options", "game", "speeds", "bonushelper", "extras", "eachgame", "mazes", "customout", "itempool", "itemsout",
                        "mp1adds", "mp1chance", "chancefrom", "blackstar", "boo", "hidden", "samespace", "chaos", "banks", "reverse",
                        "earlylamps", "mp3boss", "handicap", "party", "showturns" };
const int kSizes[] = { 1, 4, 5, 2, 1, 8, 3, 1, -1, 1, -1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 5, 16, 1 };

int main() {
    list(CUSTOM_OUT, custom_count);
    list(ITEMS_OUT, item_count);

    // 1. Writing: the same text for the defaults, then for parties drawn at random.
    reset_to_defaults();
    for (int i = 0; i < COUNT; i++) if (auto* o = old_impl::var(Id(i))) *o = info(Id(i)).def;
    old_impl::party_stars_open = false;
    checks++; if (old_impl::text() != new_text()) { failures++; std::printf("DIFFERENT text of the defaults\n"); }
    for (int round = 0; round < 200000; round++) {
        draw_valid();
        checks++;
        if (old_impl::text() != new_text() && ++failures <= 10) std::printf("DIFFERENT text:\n%s\n---\n%s\n", old_impl::text().c_str(), new_text().c_str());
    }

    // 2. Reading: each key with numbers drawn around its range and around its size (old files' sizes included), from the same state.
    const std::string not_party[] = { "music", "board", "shuffle", "minigames", "debug", "" };
    for (const std::string& k : not_party) { checks++; if (mpu_file::read_line(k, { 1 })) { failures++; std::printf("read_line took \"%s\"\n", k.c_str()); } }
    for (int round = 0; round < 600000; round++) {
        draw_valid();
        const int k = pick(0, int(std::size(kKeys)) - 1);
        int n = kSizes[k] < 0 ? pick(0, 12) : kSizes[k] + pick(-1, 1);
        if (std::string(kKeys[k]) == "extras") n = std::array<int, 6>{ 3, 4, 5, 7, 8, 9 }[pick(0, 5)];
        if (std::string(kKeys[k]) == "handicap") n = pick(3, 6);
        std::vector<int> v;
        const bool tight = pick(0, 3) != 0; // (mostly in range, so that lines are read, not only refused)
        for (int i = 0; i < n; i++) v.push_back(tight ? pick(0, std::string(kKeys[k]) == "turns" ? 50 : k == 8 ? custom_count + 2 : 9) : pick(-3, 60));
        if (std::string(kKeys[k]) == "party" && tight) for (int i = 0; i < n; i++) v[i] = pick(0, i < 4 ? 7 : i < 8 ? 1 : i < 12 ? 2 : 5);
        if (std::string(kKeys[k]) == "turns" && tight && !v.empty() && pick(0, 1)) v[0] = pick(2, 10) * 5;
        old_impl::read(kKeys[k], v);
        const bool took = mpu_file::read_line(kKeys[k], v);
        checks++; if (!took) { failures++; std::printf("read_line refused the key %s\n", kKeys[k]); }
        std::string d = kKeys[k]; for (int x : v) d += ' ' + std::to_string(x);
        same_state("after reading", d);
    }

    // 2b. Lines of files from before, and the edges, each read from many states.
    const std::vector<std::pair<std::string, std::vector<int>>> edges = {
        { "handicap", { 0, 0, 0, 0 } }, { "handicap", { 0, 0, 1, 0 } }, { "handicap", { 0, 0, 0, 0, 1 } }, { "handicap", { 3, 0, 0, 0, 0 } },
        { "handicap", { 9, 9, 9, 10 } }, { "handicap", { 0, 0, 0, 0, 7 } }, { "handicap", { 1, 2, 3 } },
        { "extras", { 1, 2, 0, 1 } }, { "extras", { 0, 0, 2, 2 } }, { "extras", { 1, 1, 1, 1, 0, 2, 1 } }, { "extras", { 1, 1, 1, 1, 0, 2, 3 } },
        { "extras", { 1, 1, 1, 1, 0, 2, 1, 1 } }, { "extras", { 1, 1, 1, 1, 0, 2, 1, 2 } }, { "extras", { 2, 1, 1, 1, 0, 2, 1, 1 } },
        { "options", { 1, 2, 3, 0 } }, { "options", { 4, 4, 4, 7 } }, { "options", { 1, 1, 1, 8 } }, { "options", { 0, 1, 0, 6 } },
        { "game", { 0, 0, 0, 0, 1 } }, { "game", { 1, 1, 2, 2, 2 } }, { "game", { 0, 1, 0, 0, 0 } }, { "game", { 2, 0, 0, 0, 0 } },
        { "turns", { 12 } }, { "turns", { 5 } }, { "turns", { 55 } }, { "turns", { 50 } }, { "turns", { 10 } }, { "turns", { 35 } },
        { "mazes", { 5 } }, { "mazes", { -1 } }, { "mazes", { 0 } }, { "showturns", { 9 } }, { "showturns", { 0 } }, { "showturns", { 1, 1 } },
        { "customout", { -1, 0, custom_count - 1, custom_count, 1000 } }, { "itemsout", { -1, 0, 19, 20 } }, { "customout", {} },
        { "party", { 0, 1, 2, 3, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0 } }, { "party", { 0, 0, 2, 3, 0, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 0 } },
        { "party", { 0, 0, 2, 3, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2, 0, 0 } }, { "party", { 7, 6, 5, 4, 1, 1, 1, 1, 2, 2, 2, 2, 5, 5, 5, 5 } },
        { "party", { 8, 6, 5, 4, 1, 1, 1, 1, 2, 2, 2, 2, 5, 5, 5, 5 } }, { "party", { 7, 6, 5, 4, 1, 1, 1, 1, 2, 2, 2, 3, 5, 5, 5, 5 } },
        { "mp1adds", { 1, 2 } }, { "mp1adds", { 2, 0 } }, { "speeds", { 1, 2 } }, { "speeds", { 1, 3 } }, { "eachgame", { 2, 2, 2 } },
    };
    for (const auto& [key, v] : edges)
        for (int round = 0; round < 300; round++) {
            draw_valid();
            old_impl::read(key, v);
            mpu_file::read_line(key, v);
            std::string d = key; for (int x : v) d += ' ' + std::to_string(x);
            same_state("reading an edge", d);
        }

    // 2c. Nothing was marked past a list's real size (the store has room for more).
    {
        const auto whole = list(CUSTOM_OUT, 256);
        for (size_t i = custom_count; i < whole.size(); i++) { checks++; if (whole[i]) { failures++; std::printf("customout %zu was marked, past the list\n", i); } }
        const auto items = list(ITEMS_OUT, 256);
        checks++; if (items.size() != size_t(item_count)) { failures++; std::printf("the item list grew past its %d\n", item_count); }
        list(CUSTOM_OUT, custom_count);
    }

    // 3. Round trip: what is written is read back the same, into a state drawn anew.
    for (int round = 0; round < 50000; round++) {
        draw_valid();
        std::vector<int> want(COUNT);
        for (int i = 0; i < COUNT; i++) want[i] = ref(Id(i)).load();
        std::vector<bool> want_custom, want_items;
        for (auto& b : list(CUSTOM_OUT)) want_custom.push_back(b);
        for (auto& b : list(ITEMS_OUT)) want_items.push_back(b);
        const std::string text = new_text();
        draw_valid();
        for (auto& b : list(CUSTOM_OUT)) b = false; // (a list's line only adds to what is out: menu_read starts from nothing out)
        for (auto& b : list(ITEMS_OUT)) b = false;
        std::istringstream lines(text);
        for (std::string line; std::getline(lines, line); ) {
            std::istringstream in(line);
            std::string key; in >> key;
            std::vector<int> v; for (int x; in >> x; ) v.push_back(x);
            mpu_file::read_line(key, v);
        }
        bool same = true;
        for (int i = 0; i < COUNT; i++) if (ref(Id(i)).load() != want[i]) { same = false; if (failures < 10) std::printf("ROUND TRIP lost %s: %d became %d\n", info(Id(i)).id, want[i], ref(Id(i)).load()); }
        for (int i = 0; i < custom_count; i++) if (list(CUSTOM_OUT)[i] != want_custom[i]) same = false;
        for (int i = 0; i < item_count; i++) if (list(ITEMS_OUT)[i] != want_items[i]) same = false;
        checks++; if (!same) failures++;
    }

    // 4. A guest's screens: unpack says what change_value said, for words drawn at random (and from real parties).
    std::vector<int32_t> w(61);
    for (int round = 0; round < 400000; round++) {
        if (round % 2) { for (auto& x : w) x = int32_t(rng()); if (round % 4 == 1) { w[15] = pick(-1, 5); w[18] = pick(-1, 8); } }
        else {
            draw_valid();
            PackContext c; c.game = pick(0, 2); c.seed = rng(); c.items_out = int32_t(rng() & 0xFFFFF); c.skip_rules = pick(0, 1);
            for (Word x : { Word::Duels, Word::Wheel, Word::Mushrooms, Word::OneP, Word::Extras, Word::Speeds }) w[int(x)] = pack_word(x, c);
        }
        std::vector<bool> read_back(COUNT, false);
        for (const auto& [id, was] : old_impl::decoded(w)) {
            read_back[id] = true;
            const auto now = unpack(w.data(), id);
            checks++;
            if (!now || *now != was) { if (++failures <= 10) std::printf("DIFFERENT unpack of %s: old %d new %d\n", info(id).id, was, now ? *now : -999); }
        }
        for (int i = 0; i < COUNT; i++) { // (the rest: change_value showed the guest's own value, so unpack must say nothing)
            if (read_back[i]) continue;
            checks++;
            if (unpack(w.data(), Id(i))) { if (++failures <= 10) std::printf("unpack read %s, which change_value didn't\n", info(Id(i)).id); }
        }
    }

    // 5. Packed and unpacked: every option a guest reads comes back as the host had it (duels: 1 was "all", as 0).
    for (int round = 0; round < 200000; round++) {
        draw_valid();
        PackContext c; c.game = pick(0, 2);
        for (Word x : { Word::Duels, Word::Wheel, Word::Mushrooms, Word::OneP, Word::Extras, Word::Speeds }) w[int(x)] = pack_word(x, c);
        const Id other_game[] = { c.game == 0 ? GUYS2 : GUYS, c.game == 2 ? NEW_MUSHROOMS : NEW_MUSHROOMS3, c.game == 2 ? NEW_MINIS : NEW_MINIS3 };
        for (int i = 0; i < COUNT; i++) {
            const auto now = unpack(w.data(), Id(i));
            if (!now) continue;
            bool skip = false;
            for (Id o : other_game) skip = skip || o == Id(i); // (only the picked game's one is sent)
            if (skip) continue;
            const int want = Id(i) == DUELS && ref(DUELS) == 1 ? 0 : ref(Id(i)).load();
            checks++;
            if (*now != want && ++failures <= 10) std::printf("ROUND TRIP of %s in the words: %d came back %d (game %d)\n", info(Id(i)).id, want, *now, c.game);
        }
    }

    std::printf("%ld checks, %ld different\n", checks, failures);
    std::printf(failures ? "FAILED\n" : "PASSED: the file's lines and the guest's screens are the same as with the old code\n");
    return failures ? 1 : 0;
}
