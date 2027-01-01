// The tests' parties (mpu_test_profiles.h).

#include "mpu_test_profiles.h"

#include <algorithm>
#include <cstdio>
#include <sstream>

#include "mpu_options.h"

namespace mpu_test {

using namespace mpu_opts;

namespace {

// How a variable's number becomes an option's value: first (n >> shift) & mask (mask -1: all of it), then the rule.
enum class Rule {
    AsIs,        // that
    Mod,         // % k (as C++ does it: a negative number stays negative, as in the old code)
    AtMost,      // std::min(that, k)
    Clamp,       // std::clamp(that, 0, k)
    GuysRule,    // MPU_LAB_EXTRAS' Game Guys: 3 is none (0), else at least 1
    BattlesRule, // MPU_LAB_EXTRAS' battle spaces: bit 13 none (0), else bit 11 one (1), else two (2); shift/mask unused
};

struct Bits { Id id; int shift, mask; Rule rule; int k; };

struct Hook {
    const char* env;
    std::vector<Bits> bits;
};

int apply(const Bits& b, int n) {
    if (b.rule == Rule::BattlesRule) return n >> 13 & 1 ? 0 : n >> 11 & 1 ? 1 : 2;
    const int x = b.mask == -1 ? n >> b.shift : n >> b.shift & b.mask;
    switch (b.rule) {
        case Rule::AsIs: return x;
        case Rule::Mod: return x % b.k;
        case Rule::AtMost: return std::min(x, b.k);
        case Rule::Clamp: return std::clamp(x, 0, b.k);
        case Rule::GuysRule: return x == 3 ? 0 : std::max(x, 1);
        case Rule::BattlesRule: break;
    }
    return x;
}

// The plain hooks: one number, one or more options. (Their order doesn't matter: each sets its own options.)
const std::vector<Hook>& party_hooks() {
    static const std::vector<Hook> all = {
        { "MPU_LAB_TURNS", { { TURNS, 0, -1, Rule::AsIs, 0 } } },          // a game of n turns (1 reaches the ending at once)
        { "MPU_LAB_WHEEL", { { WHEEL, 0, -1, Rule::Mod, 5 } } },
        { "MPU_LAB_MUSHROOMS", { { MUSHROOMS, 0, -1, Rule::Mod, 5 } } },
        { "MPU_LAB_MP1ADDS", { { SHOPS, 0, 1, Rule::AsIs, 0 }, { ITEMS, 1, 3, Rule::AtMost, 2 }, { CHANCES, 3, 3, Rule::AtMost, 2 }, { DARK, 5, 1, Rule::AsIs, 0 } } },
        { "MPU_LAB_SAME", { { SAME, 0, 1, Rule::AsIs, 0 } } },
        { "MPU_LAB_CHAOS", { { CHAOS, 0, -1, Rule::Clamp, 2 } } },
        { "MPU_LAB_BONUS", { { BONUS_HELPER, 0, 1, Rule::AsIs, 0 } } },
        { "MPU_LAB_BOSS", { { BOSS, 0, 1, Rule::AsIs, 0 } } },
        { "MPU_LAB_LAMPS", { { EARLY_LAMPS, 0, 1, Rule::AsIs, 0 } } },
        { "MPU_LAB_REVERSE", { { REVERSE, 0, 3, Rule::AtMost, 2 } } },
        { "MPU_LAB_BANKS", { { BANKS, 0, 3, Rule::AtMost, 2 } } },
        { "MPU_LAB_HIDDEN", { { HIDDEN, 0, -1, Rule::Mod, 4 } } },
        { "MPU_LAB_BOO", { { BOO, 0, 1, Rule::AsIs, 0 } } },
        { "MPU_LAB_CHANCE", { { CHANCE_FROM, 0, 3, Rule::AsIs, 0 } } },
        { "MPU_LAB_ONEP", { { ONEP, 0, -1, Rule::Mod, 8 } } },
        { "MPU_LAB_DUELS", { { DUELS, 0, -1, Rule::Mod, 5 } } },
    };
    return all;
}

// MPU_LAB_EXTRAS: from bit 7 on, not the word's own places.
const Hook& extras_hook() {
    static const Hook h = { "MPU_LAB_EXTRAS", {
        { BONUS_OFF, 0, 1, Rule::AsIs, 0 }, { GUYS, 1, 3, Rule::GuysRule, 0 }, { BOWSERS, 3, 3, Rule::AtMost, 2 }, { BOWSER_KIND, 5, 3, Rule::AtMost, 2 },
        { NEW_MUSHROOMS, 7, 3, Rule::AtMost, 2 }, { NEW_MINIS, 9, 3, Rule::AtMost, 2 }, { BATTLES, 0, 0, Rule::BattlesRule, 0 },
        { ITEM_ONEP, 12, 1, Rule::AsIs, 0 }, { MAZES, 14, 1, Rule::AsIs, 0 },
    } };
    return h;
}

void run(const Hook& h, const Env& env) {
    const char* e = env(h.env);
    if (e == nullptr) return;
    const int n = std::atoi(e);
    for (const Bits& b : h.bits) ref(b.id) = apply(b, n);
}

bool four(const char* e, int (&c)[4]) { return e != nullptr && std::sscanf(e, "%d,%d,%d,%d", &c[0], &c[1], &c[2], &c[3]) == 4; }

} // namespace

void apply_party_env(const Env& env) {
    for (const Hook& h : party_hooks()) run(h, env);
    if (const char* e = env("MPU_LAB_CUSTOM")) { // only these of the Custom list, by its numbers
        const auto off = list(CUSTOM_OUT);
        for (auto& o : off) o = true;
        std::istringstream in(e);
        for (int i; in >> i; ) if (i >= 0 && size_t(i) < off.size()) off[i] = false;
    }
    if (const char* e = env("MPU_LAB_HANDICAP")) { // the stars to start with, and the handicap on (even when they don't read)
        int c[4];
        if (four(e, c)) for (int i = 0; i < 4; i++) ref(Id(STARS_1 + i)) = c[i];
        ref(HANDICAP_ON) = 1;
    }
    int c[4];
    if (four(env("MPU_LAB_COSTUMES"), c)) for (int i = 0; i < 4; i++) ref(Id(COSTUME_1 + i)) = c[i]; // 0..5
    if (four(env("MPU_LAB_PARTY"), c)) { // those characters (MP3's numbers), all COM but the first with MPU_LAB_HUMAN
        const bool human = env("MPU_LAB_HUMAN") != nullptr;
        for (int i = 0; i < 4; i++) { ref(Id(CHR_1 + i)) = c[i] & 7; ref(Id(COM_1 + i)) = i == 0 && human ? 0 : 1; }
    }
    if (const char* e = env("MPU_LAB_HUMANS")) for (int i = 0; i < 4; i++) ref(Id(COM_1 + i)) = i >= std::atoi(e); // the first n are people
}

void apply_extras_env(const Env& env) {
    if (env(extras_hook().env) == nullptr) return;
    run(extras_hook(), env);
    ref(GUYS2) = ref(GUYS).load(); ref(NEW_MUSHROOMS3) = ref(NEW_MUSHROOMS).load(); ref(NEW_MINIS3) = ref(NEW_MINIS).load(); // (the same on every game's boards)
}

std::optional<int32_t> word_override(Override which, const Env& env) {
    const char* e = env(which == Override::Speeds ? "MPU_LAB_SPEEDS" : "MPU_LAB_ITEMS_OUT");
    if (e == nullptr) return std::nullopt;
    if (which == Override::Speeds) return std::atoi(e);
    return int32_t(std::strtol(e, nullptr, 0)) & 0xFFFFF;
}

std::vector<HookInfo> hooks() {
    std::vector<HookInfo> out;
    auto names = [](const Hook& h) { std::string s; for (const Bits& b : h.bits) s += (s.empty() ? "" : ", ") + std::string(info(b.id).id); return s; };
    for (const Hook& h : party_hooks()) out.push_back({ h.env, names(h) });
    out.push_back({ extras_hook().env, names(extras_hook()) + " (and GUYS2, NEW_MUSHROOMS3, NEW_MINIS3 the same)" });
    out.push_back({ "MPU_LAB_CUSTOM", "CUSTOM_OUT: all out but these" });
    out.push_back({ "MPU_LAB_HANDICAP", "STARS_1..4, HANDICAP_ON" });
    out.push_back({ "MPU_LAB_COSTUMES", "COSTUME_1..4" });
    out.push_back({ "MPU_LAB_PARTY (+ MPU_LAB_HUMAN)", "CHR_1..4, COM_1..4" });
    out.push_back({ "MPU_LAB_HUMANS", "COM_1..4" });
    out.push_back({ "MPU_LAB_SPEEDS", "word 60 itself" });
    out.push_back({ "MPU_LAB_ITEMS_OUT", "the items' 20 bits themselves" });
    return out;
}

} // namespace mpu_test
