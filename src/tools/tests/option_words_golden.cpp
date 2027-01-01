// Golden test for Fase 1a (docs/fase0): the words packed by the option table (src/src/game/mpu_options.cpp) must be the
// same, bit for bit, as the ones the old hand-written functions of ultimate_ui.cpp made, for every party one can set up.
//
// old_impl below is a frozen copy of those functions as they were before the change (ultimate_ui.cpp, v1.0.7), word for
// word but for one thing: extras_word takes the random number as an argument, so both sides get the same one.
//
// Build and run (no game, no ROM needed), from src/:
//   g++ -std=c++20 -O2 -Iinclude -Isrc/game tools/tests/option_words_golden.cpp src/game/mpu_options.cpp -o golden && ./golden

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>

#include "mpu_options.h"

// The 31 options the old functions read (the def file had only these then; it has more now).
#define OLD_OPTS(X) \
    X(WHEEL, party_wheel, 0) X(SAME, party_same, 0) X(ITEM_ONEP, party_item_onep, 0) X(MAZES, party_mazes, 0) X(BOSS, party_boss, 0) \
    X(POOL, party_pool, 0) X(EARLY_LAMPS, party_early_lamps, 0) X(BOO, party_boo, 0) X(CHAOS, party_chaos, 0) X(HIDDEN, party_hidden, 0) \
    X(REVERSE, party_reverse, 0) X(BOWSER_KIND, party_bowser_kind, 0) X(CHANCE_FROM, party_chance_from, 0) X(MUSHROOMS, party_mushrooms, 0) \
    X(BANKS, party_banks, 0) X(BATTLES, party_battles, 2) X(BOWSERS, party_bowsers, 0) X(CHANCES, party_chances, 0) X(GUYS, party_guys, 1) \
    X(ITEMS, party_items, 0) X(SHOPS, party_shops, 1) X(GUYS2, party_guys2, 1) X(NEW_MUSHROOMS, party_new_mushrooms, 0) \
    X(NEW_MINIS, party_new_minis, 0) X(DARK, party_dark, 0) X(NEW_MUSHROOMS3, party_new_mushrooms3, 0) X(NEW_MINIS3, party_new_minis3, 0) \
    X(BONUS_OFF, party_bonus_off, 0) X(WALK_FASTEST, walk_fastest, 0) X(MAP_SPEED, map_speed, 0) X(BONUS_HELPER, bonus_helper, 0)

namespace old_impl {

#define X(id, var, def) std::atomic<int> var{ def };
OLD_OPTS(X)
#undef X

int g_game = 0;
int game_picked() { return g_game; }
std::atomic<bool> skip_rules{ false };

// ---- frozen copy (ultimate_ui.cpp, v1.0.7) ----
int wheel_word() { return party_wheel.load() | party_hidden.load() << 8 | party_banks.load() << 10 | party_same.load() << 12 | party_chaos.load() << 13 | party_reverse.load() << 15 | party_early_lamps.load() << 17 | party_boss.load() << 18; }
int speeds_word() {
    static const char* const test = std::getenv("MPU_LAB_SPEEDS"); // tests: the word itself (1 Fastest walking + 2 or 4 the map's)
    return test != nullptr ? std::atoi(test) : walk_fastest.load() | map_speed.load() << 1 | bonus_helper.load() << 3;
}
int extras_word(bool drawn, uint32_t n_given) { // kExtrasWord; drawn: with a new number for the places of the spaces a board gets
    const uint32_t n = !drawn ? 0 : n_given; // (the copy's one change: the number is given)
    const int game = game_picked(), guys = (game == 0 ? party_guys : party_guys2).load();
    const int mushrooms = (game == 2 ? party_new_mushrooms3 : party_new_mushrooms).load(), minis = (game == 2 ? party_new_minis3 : party_new_minis).load();
    return party_bonus_off.load() | (guys == 0 ? 3 : guys) << 1 | party_bowsers.load() << 3 | party_bowser_kind.load() << 5 | int(n & 0xFFFF) << 7 |
        mushrooms << 23 | minis << 25 | (party_battles.load() == 1 ? 1 << 27 : 0) | party_item_onep.load() << 28 | (party_battles.load() == 0 ? 1 << 29 : 0) | (skip_rules.load() ? 1 << 30 : 0) |
        (party_mazes.load() ? int(1u << 31) : 0);
}
constexpr int item_count = 20;
std::array<std::atomic<bool>, item_count> item_off{};
struct PoolItem { int bit; bool two, three; const char* name; };
const PoolItem kPoolItems[item_count] = {
    { 0, true, true, "Mushroom" }, { 10, true, true, "Golden Mushroom" }, { 1, true, true, "Skeleton Key" }, { 6, true, true, "Plunder Chest" },
    { 8, true, true, "Dueling Glove" }, { 5, true, true, "Warp Block" }, { 11, true, true, "Boo Bell" }, { 13, true, true, "Bowser Suit" },
    { 14, true, true, "Magic Lamp" }, { 19, true, false, "Bowser Bomb" }, { 2, false, true, "Poison Mushroom" }, { 3, false, true, "Reverse Mushroom" },
    { 4, false, true, "Cellular Shopper" }, { 7, false, true, "Bowser Phone" }, { 9, false, true, "Lucky Lamp" }, { 12, false, true, "Boo Repellant" },
    { 15, false, true, "Koopa Kard" }, { 16, false, true, "Barter Box" }, { 17, false, true, "Lucky Charm" }, { 18, false, true, "Wacky Watch" },
};
int items_word() {
    static const char* const test = std::getenv("MPU_LAB_ITEMS_OUT"); // tests: the bits themselves
    if (test != nullptr) return int(std::strtol(test, nullptr, 0)) & 0xFFFFF;
    int out = 0;
    for (const PoolItem& i : kPoolItems) {
        const int pool = party_pool.load();
        if (pool == 1 ? !i.two : pool == 2 ? !i.three : pool == 3 && item_off[i.bit]) out |= 1 << i.bit;
    }
    return out == 0xFFFFF ? 0 : out; // (none in: every item)
}
int mushrooms_word() { return (party_mushrooms.load() == 4 ? 1 | 1 << 30 : party_mushrooms.load()) | party_chance_from.load() << 2 | (party_shops.load() ? 0 : 16) | party_items.load() << 5 | items_word() << 7 | party_dark.load() << 27 | party_chances.load() << 28 | (party_boo.load() ? int(1u << 31) : 0); } // (what MP1's boards get goes with it, and the items)
// ---- end of the frozen copy ----

} // namespace old_impl

using mpu_opts::Id;
using mpu_opts::PackContext;
using mpu_opts::Word;

// The new side, as ultimate_ui.cpp now calls it.
int new_wheel() { return mpu_opts::pack_word(Word::Wheel, {}); }
int new_mushrooms() { PackContext c; c.items_out = old_impl::items_word(); return mpu_opts::pack_word(Word::Mushrooms, c); }
int new_extras(bool drawn, uint32_t n) {
    PackContext c;
    c.game = old_impl::game_picked();
    c.seed = drawn ? n : 0;
    c.skip_rules = old_impl::skip_rules.load();
    return mpu_opts::pack_word(Word::Extras, c);
}
int new_speeds() { return mpu_opts::pack_word(Word::Speeds, {}) & 0xF; } // (bits 4-8, MP1's dice blocks, are new in Fase 2g: the old code had none)

void set(Id id, int v) {
    mpu_opts::ref(id) = v;
    switch (id) {
#define X(id, var, def) case mpu_opts::id: old_impl::var = v; break;
OLD_OPTS(X)
#undef X
        default: break;
    }
}

long checks = 0, failures = 0;

void compare(const char* what) {
    static std::mt19937 seeds{ 7u };
    const uint32_t n = seeds();
    const struct { const char* name; int was, now; } words[] = {
        { "wheel (16)", old_impl::wheel_word(), new_wheel() },
        { "mushrooms (17)", old_impl::mushrooms_word(), new_mushrooms() },
        { "extras (59), drawn", old_impl::extras_word(true, n), new_extras(true, n) },
        { "extras (59), not drawn", old_impl::extras_word(false, n), new_extras(false, n) },
        { "speeds (60)", old_impl::speeds_word(), new_speeds() },
    };
    for (const auto& w : words) {
        checks++;
        if (w.was != w.now) {
            if (++failures <= 10) {
                std::printf("DIFFERENT %s in %s: old 0x%08X new 0x%08X | game %d\n", w.name, what, unsigned(w.was), unsigned(w.now), old_impl::g_game);
                for (int i = 0; i < mpu_opts::COUNT; i++) std::printf("   %s = %d\n", mpu_opts::info(Id(i)).variable, mpu_opts::ref(Id(i)).load());
            }
        }
    }
}

int main() {
    if (std::getenv("MPU_LAB_SPEEDS") || std::getenv("MPU_LAB_ITEMS_OUT")) {
        std::printf("Unset MPU_LAB_SPEEDS and MPU_LAB_ITEMS_OUT first: they replace the words being compared.\n");
        return 2;
    }
    std::mt19937 rng(20261231);
    auto pick = [&](int lo, int hi) { return lo + int(rng() % unsigned(hi - lo + 1)); };
    auto shuffle_rest = [&]() {
        old_impl::g_game = pick(0, 2);
        old_impl::skip_rules = pick(0, 1) != 0;
        for (auto& o : old_impl::item_off) o = pick(0, 1) != 0;
    };

    // 1. The defaults a new player has.
    mpu_opts::reset_to_defaults();
    for (int g = 0; g <= 2; g++) { old_impl::g_game = g; compare("the defaults"); }

    // 2. Every option at its lowest, then at its highest, on each game's boards, items all in and all out.
    for (int side = 0; side < 2; side++)
        for (int g = 0; g <= 2; g++)
            for (int items = 0; items < 2; items++) {
                for (int i = 0; i < mpu_opts::COUNT; i++) set(Id(i), side ? mpu_opts::info(Id(i)).max : mpu_opts::info(Id(i)).min);
                old_impl::g_game = g;
                for (auto& o : old_impl::item_off) o = items != 0;
                old_impl::skip_rules = side != 0;
                compare(side ? "all at their highest" : "all at their lowest");
            }

    // 3. Each value of each option, with all the others drawn at random.
    for (int i = 0; i < mpu_opts::COUNT; i++)
        for (int v = mpu_opts::info(Id(i)).min; v <= mpu_opts::info(Id(i)).max; v++)
            for (int round = 0; round < 2000; round++) {
                for (int j = 0; j < mpu_opts::COUNT; j++) set(Id(j), pick(mpu_opts::info(Id(j)).min, mpu_opts::info(Id(j)).max));
                set(Id(i), v);
                shuffle_rest();
                compare("one option swept");
            }

    // 4. Parties drawn at random.
    for (int round = 0; round < 1000000; round++) {
        for (int j = 0; j < mpu_opts::COUNT; j++) set(Id(j), pick(mpu_opts::info(Id(j)).min, mpu_opts::info(Id(j)).max));
        shuffle_rest();
        compare("a random party");
    }

    // 5. The defaults in the list are the ones ultimate_ui.cpp had (its initializers, copied here).
    const struct { Id id; int def; } had[] = {
        { mpu_opts::GUYS, 1 }, { mpu_opts::GUYS2, 1 }, { mpu_opts::BATTLES, 2 }, { mpu_opts::SHOPS, 1 },
        // (Fase 1b) party_onep{ 6 }, party_turns{ 20 }, game_opts = { 0, 1, 0, 0, 0 },
        // party_players = { 0, 1, 2, 3, 0, 1, 1, 1, 1, 1, 1, 1 }; the rest start at 0 (stats_line::turns_on: without MPU_LAB_TURNCOUNT)
        { mpu_opts::ONEP, 6 }, { mpu_opts::TURNS, 20 }, { mpu_opts::GAME_COM_MG, 1 },
        { mpu_opts::CHR_2, 1 }, { mpu_opts::CHR_3, 2 }, { mpu_opts::CHR_4, 3 }, { mpu_opts::COM_2, 1 }, { mpu_opts::COM_3, 1 }, { mpu_opts::COM_4, 1 },
        { mpu_opts::LEVEL_1, 1 }, { mpu_opts::LEVEL_2, 1 }, { mpu_opts::LEVEL_3, 1 }, { mpu_opts::LEVEL_4, 1 },
    };
    for (int i = 0; i < mpu_opts::COUNT; i++) {
        int want = 0;
        for (const auto& h : had) if (h.id == i) want = h.def;
        checks++;
        if (mpu_opts::info(Id(i)).def != want) { failures++; std::printf("DEFAULT of %s is %d, was %d\n", mpu_opts::info(Id(i)).variable, mpu_opts::info(Id(i)).def, want); }
    }

    std::printf("%ld checks, %ld different\n", checks, failures);
    std::printf(failures ? "FAILED\n" : "PASSED: the option table packs the same words as the old code\n");
    return failures ? 1 : 0;
}
