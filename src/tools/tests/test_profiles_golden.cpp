// Golden test for Fase 1c (docs/fase1): the MPU_LAB_* variables set the same options, to the same values, through
// mpu_test_profiles.cpp's table as through the old ifs of ultimate_ui.cpp (lab_party, mpu_online_party, speeds_word,
// items_word), for environments drawn at random.
//
// Build and run, from src/:
//   g++ -std=c++20 -O2 -Iinclude -Isrc/game tools/tests/test_profiles_golden.cpp src/game/mpu_test_profiles.cpp src/game/mpu_options.cpp -o profiles_golden && ./profiles_golden

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "mpu_options.h"
#include "mpu_test_profiles.h"

using namespace mpu_opts;

constexpr int custom_count = 150;
std::map<std::string, std::string> g_env;
const char* fake_getenv(const char* name) { auto it = g_env.find(name); return it == g_env.end() ? nullptr : it->second.c_str(); }

namespace old_impl {
std::atomic<int> v[COUNT];
std::atomic<bool> custom_off[custom_count];
// the old names, as references into this copy
std::atomic<int>& party_turns = v[TURNS]; std::atomic<int>& party_wheel = v[WHEEL]; std::atomic<int>& party_mushrooms = v[MUSHROOMS];
std::atomic<int>& party_shops = v[SHOPS]; std::atomic<int>& party_items = v[ITEMS]; std::atomic<int>& party_chances = v[CHANCES]; std::atomic<int>& party_dark = v[DARK];
std::atomic<int>& party_same = v[SAME]; std::atomic<int>& party_chaos = v[CHAOS]; std::atomic<int>& bonus_helper = v[BONUS_HELPER]; std::atomic<int>& party_boss = v[BOSS];
std::atomic<int>& party_early_lamps = v[EARLY_LAMPS]; std::atomic<int>& party_reverse = v[REVERSE]; std::atomic<int>& party_banks = v[BANKS];
std::atomic<int>& party_hidden = v[HIDDEN]; std::atomic<int>& party_boo = v[BOO]; std::atomic<int>& party_chance_from = v[CHANCE_FROM]; std::atomic<int>& party_onep = v[ONEP];
std::atomic<int>& party_duels = v[DUELS]; std::atomic<int>& party_stars_open = v[HANDICAP_ON];
std::atomic<int>* party_stars = &v[STARS_1]; std::atomic<int>* party_costumes = &v[COSTUME_1]; std::atomic<int>* party_players = &v[CHR_1];
std::atomic<int>& party_bonus_off = v[BONUS_OFF]; std::atomic<int>& party_guys = v[GUYS]; std::atomic<int>& party_bowsers = v[BOWSERS]; std::atomic<int>& party_bowser_kind = v[BOWSER_KIND];
std::atomic<int>& party_new_mushrooms = v[NEW_MUSHROOMS]; std::atomic<int>& party_new_minis = v[NEW_MINIS]; std::atomic<int>& party_battles = v[BATTLES];
std::atomic<int>& party_item_onep = v[ITEM_ONEP]; std::atomic<int>& party_mazes = v[MAZES]; std::atomic<int>& party_guys2 = v[GUYS2];
std::atomic<int>& party_new_mushrooms3 = v[NEW_MUSHROOMS3]; std::atomic<int>& party_new_minis3 = v[NEW_MINIS3];
// The frozen copy says std::getenv: inside old_impl, "std" is this one, which gives it the fake environment.
namespace std {
using ::std::atoi; using ::std::strtol; using ::std::min; using ::std::max; using ::std::clamp; using ::std::istringstream;
inline const char* getenv(const char* name) { return ::fake_getenv(name); }
}

// ---- frozen copy (ultimate_ui.cpp, v1.0.7): lab_party's option hooks, in their order ----
void lab_party() {
    using std::atoi;
    if (const char* e = std::getenv("MPU_LAB_TURNS")) party_turns = atoi(e);
    if (const char* e = std::getenv("MPU_LAB_CUSTOM")) {
        for (auto& o : custom_off) o = true;
        std::istringstream in(e);
        for (int i; in >> i; ) if (i >= 0 && i < custom_count) custom_off[i] = false;
    }
    if (const char* e = std::getenv("MPU_LAB_WHEEL")) party_wheel = atoi(e) % 5;
    if (const char* e = std::getenv("MPU_LAB_MUSHROOMS")) party_mushrooms = atoi(e) % 5;
    if (const char* e = std::getenv("MPU_LAB_MP1ADDS")) { party_shops = atoi(e) & 1; party_items = std::min(atoi(e) >> 1 & 3, 2); party_chances = std::min(atoi(e) >> 3 & 3, 2); party_dark = atoi(e) >> 5 & 1; }
    if (const char* e = std::getenv("MPU_LAB_SAME")) party_same = atoi(e) & 1;
    if (const char* e = std::getenv("MPU_LAB_CHAOS")) party_chaos = std::clamp(atoi(e), 0, 2);
    if (const char* e = std::getenv("MPU_LAB_BONUS")) bonus_helper = atoi(e) & 1;
    if (const char* e = std::getenv("MPU_LAB_BOSS")) party_boss = atoi(e) & 1;
    if (const char* e = std::getenv("MPU_LAB_LAMPS")) party_early_lamps = atoi(e) & 1;
    if (const char* e = std::getenv("MPU_LAB_REVERSE")) party_reverse = std::min(atoi(e) & 3, 2);
    if (const char* e = std::getenv("MPU_LAB_BANKS")) party_banks = std::min(atoi(e) & 3, 2);
    if (const char* e = std::getenv("MPU_LAB_HIDDEN")) party_hidden = atoi(e) % 4;
    if (const char* e = std::getenv("MPU_LAB_BOO")) party_boo = atoi(e) & 1;
    if (const char* e = std::getenv("MPU_LAB_CHANCE")) party_chance_from = atoi(e) & 3;
    if (const char* e = std::getenv("MPU_LAB_ONEP")) party_onep = atoi(e) % 8;
    if (const char* e = std::getenv("MPU_LAB_HANDICAP")) {
        int c[4];
        if (sscanf(e, "%d,%d,%d,%d", &c[0], &c[1], &c[2], &c[3]) == 4) for (int i = 0; i < 4; i++) party_stars[i] = c[i];
        party_stars_open = true;
    }
    if (const char* e = std::getenv("MPU_LAB_DUELS")) party_duels = atoi(e) % 5;
    if (const char* e = std::getenv("MPU_LAB_COSTUMES")) {
        int c[4];
        if (sscanf(e, "%d,%d,%d,%d", &c[0], &c[1], &c[2], &c[3]) == 4) for (int i = 0; i < 4; i++) party_costumes[i] = c[i];
    }
    if (const char* e = std::getenv("MPU_LAB_PARTY")) {
        int c[4];
        if (sscanf(e, "%d,%d,%d,%d", &c[0], &c[1], &c[2], &c[3]) == 4) {
            const bool human = std::getenv("MPU_LAB_HUMAN") != nullptr;
            for (int i = 0; i < 4; i++) { party_players[i] = c[i] & 7; party_players[4 + i] = i == 0 && human ? 0 : 1; }
        }
    }
    if (const char* e = std::getenv("MPU_LAB_HUMANS")) for (int i = 0; i < 4; i++) party_players[4 + i] = i >= atoi(e);
}
// ---- mpu_online_party's ----
void extras() {
    if (const char* e = std::getenv("MPU_LAB_EXTRAS")) { party_bonus_off = std::atoi(e) & 1; party_guys = (std::atoi(e) >> 1 & 3) == 3 ? 0 : std::max(std::atoi(e) >> 1 & 3, 1); party_bowsers = std::min(std::atoi(e) >> 3 & 3, 2); party_bowser_kind = std::min(std::atoi(e) >> 5 & 3, 2);
        party_new_mushrooms = std::min(std::atoi(e) >> 7 & 3, 2); party_new_minis = std::min(std::atoi(e) >> 9 & 3, 2); party_battles = std::atoi(e) >> 13 & 1 ? 0 : std::atoi(e) >> 11 & 1 ? 1 : 2; party_item_onep = std::atoi(e) >> 12 & 1; party_mazes = std::atoi(e) >> 14 & 1; }
    if (std::getenv("MPU_LAB_EXTRAS")) { party_guys2 = party_guys.load(); party_new_mushrooms3 = party_new_mushrooms.load(); party_new_minis3 = party_new_minis.load(); }
}
// ---- speeds_word's and items_word's (without their static: the environment changes between rounds here) ----
bool speeds(int& out) { const char* test = std::getenv("MPU_LAB_SPEEDS"); if (test == nullptr) return false; out = std::atoi(test); return true; }
bool items(int& out) { const char* test = std::getenv("MPU_LAB_ITEMS_OUT"); if (test == nullptr) return false; out = int(std::strtol(test, nullptr, 0)) & 0xFFFFF; return true; }
// ---- end of the frozen copy ----
} // namespace old_impl

std::mt19937 rng(777);
int pick(int lo, int hi) { return lo + int(rng() % unsigned(hi - lo + 1)); }

std::string number() {
    switch (pick(0, 6)) {
        case 0: return std::to_string(pick(-40, 40));
        case 1: return std::to_string(int(rng()));
        case 2: return std::to_string(pick(0, 1 << 15));
        case 3: return "0x" + std::to_string(pick(0, 999));
        case 4: return std::to_string(pick(0, 9)) + "abc";
        case 5: return "";
        default: return std::to_string(pick(0, 9));
    }
}
std::string list_of(int n, int lo, int hi) { std::string s; for (int i = 0; i < n; i++) s += (i ? "," : "") + std::to_string(pick(lo, hi)); return s; }

int main() {
    list(CUSTOM_OUT, custom_count);
    const char* simple[] = { "MPU_LAB_TURNS", "MPU_LAB_WHEEL", "MPU_LAB_MUSHROOMS", "MPU_LAB_MP1ADDS", "MPU_LAB_SAME", "MPU_LAB_CHAOS", "MPU_LAB_BONUS",
                             "MPU_LAB_BOSS", "MPU_LAB_LAMPS", "MPU_LAB_REVERSE", "MPU_LAB_BANKS", "MPU_LAB_HIDDEN", "MPU_LAB_BOO", "MPU_LAB_CHANCE",
                             "MPU_LAB_ONEP", "MPU_LAB_DUELS", "MPU_LAB_HUMANS", "MPU_LAB_EXTRAS", "MPU_LAB_SPEEDS", "MPU_LAB_ITEMS_OUT" };
    long checks = 0, failures = 0;
    for (int round = 0; round < 300000; round++) {
        g_env.clear();
        for (const char* k : simple) if (pick(0, 2) == 0) g_env[k] = number();
        if (pick(0, 3) == 0) { std::string s; for (int i = pick(0, 6); i > 0; i--) s += std::to_string(pick(-2, custom_count + 2)) + " "; g_env["MPU_LAB_CUSTOM"] = s; }
        if (pick(0, 3) == 0) g_env["MPU_LAB_HANDICAP"] = pick(0, 4) ? list_of(4, 0, 9) : list_of(pick(0, 3), 0, 9);
        if (pick(0, 3) == 0) g_env["MPU_LAB_COSTUMES"] = pick(0, 4) ? list_of(4, 0, 5) : "x";
        if (pick(0, 3) == 0) g_env["MPU_LAB_PARTY"] = pick(0, 4) ? list_of(4, -3, 12) : list_of(3, 0, 7);
        if (pick(0, 3) == 0) g_env["MPU_LAB_HUMAN"] = "1";
        // both start from the same state
        for (int i = 0; i < COUNT; i++) { const int x = pick(info(Id(i)).min, info(Id(i)).max); ref(Id(i)) = x; old_impl::v[i] = x; }
        for (int i = 0; i < custom_count; i++) { const bool b = pick(0, 1); list(CUSTOM_OUT)[i] = b; old_impl::custom_off[i] = b; }
        const bool with_extras = pick(0, 1);
        old_impl::lab_party(); mpu_test::apply_party_env(fake_getenv);
        if (with_extras) { old_impl::extras(); mpu_test::apply_extras_env(fake_getenv); }
        for (int i = 0; i < COUNT; i++) {
            checks++;
            if (old_impl::v[i] != ref(Id(i)).load() && ++failures <= 10) {
                std::printf("DIFFERENT %s: old %d new %d |", info(Id(i)).id, old_impl::v[i].load(), ref(Id(i)).load());
                for (auto& [k, x] : g_env) std::printf(" %s=%s", k.c_str(), x.c_str());
                std::printf("\n");
            }
        }
        for (int i = 0; i < custom_count; i++) { checks++; if (old_impl::custom_off[i] != list(CUSTOM_OUT)[i] && ++failures <= 10) std::printf("DIFFERENT customout %d\n", i); }
        int was = 0;
        for (auto which : { mpu_test::Override::Speeds, mpu_test::Override::ItemsOut }) {
            const bool had = which == mpu_test::Override::Speeds ? old_impl::speeds(was) : old_impl::items(was);
            const auto now = mpu_test::word_override(which, fake_getenv);
            checks++;
            if (had != now.has_value() || (had && was != *now)) { if (++failures <= 10) std::printf("DIFFERENT word override %d\n", int(which)); }
        }
    }
    std::printf("%ld checks, %ld different\n", checks, failures);
    std::printf(failures ? "FAILED\n" : "PASSED: the tests' variables set the same party as with the old code\n");
    return failures ? 1 : 0;
}
