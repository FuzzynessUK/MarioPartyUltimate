// Mario Party Ultimate's options, kept in one place (mpu_options.h, src/include/mpu_options.def).

#include "mpu_options.h"

#include <initializer_list>

namespace mpu_opts {

namespace {

const Info kInfo[COUNT] = {
#define MPU_OPT(id, var, def, mn, mx, grp, where) { #id, #var, def, mn, mx, Group::grp, Where::where },
#define MPU_VALUES MPU_SKIP_VALUES
#define MPU_LIST MPU_SKIP_LIST
#include "mpu_options.def"
#undef MPU_OPT
#undef MPU_VALUES
#undef MPU_LIST
};

// MPU_VALUES: the options that take only some values between their min and max.
struct Values { Id id; std::initializer_list<int> values; };
const Values kValues[] = {
#define MPU_OPT MPU_SKIP_OPT
#define MPU_VALUES(id, ...) { id, { __VA_ARGS__ } },
#define MPU_LIST MPU_SKIP_LIST
#include "mpu_options.def"
#undef MPU_OPT
#undef MPU_VALUES
#undef MPU_LIST
};

constexpr std::size_t kListMost[LIST_COUNT] = {
#define MPU_OPT MPU_SKIP_OPT
#define MPU_VALUES MPU_SKIP_VALUES
#define MPU_LIST(id, var, size, grp) size,
#include "mpu_options.def"
#undef MPU_OPT
#undef MPU_VALUES
#undef MPU_LIST
};
constexpr std::size_t kListRoom = 256; // the most any list has (checked below)
static_assert([] { for (std::size_t n : kListMost) if (n > kListRoom) return false; return true; }());

// The rows ultimate_ui.cpp reads as one (mpu_opts::row): a line moved in the def file would break them, so it can't.
static_assert(STARS_4 == STARS_1 + 3 && COSTUME_4 == COSTUME_1 + 3 && GAME_SAVE == GAME_MG_SCREEN + 4);
static_assert(CHR_4 == CHR_1 + 3 && COM_1 == CHR_1 + 4 && COM_4 == CHR_1 + 7 && LEVEL_1 == CHR_1 + 8 && LEVEL_4 == CHR_1 + 11);

// The kept values, made on first use, so that ultimate_ui.cpp's references to them can be made at any point of the
// program's start.
std::atomic<int>* values() {
    static std::atomic<int> kept[COUNT] = {
#define MPU_OPT(id, var, def, mn, mx, grp, where) { def },
#define MPU_VALUES MPU_SKIP_VALUES
#define MPU_LIST MPU_SKIP_LIST
#include "mpu_options.def"
#undef MPU_OPT
#undef MPU_VALUES
#undef MPU_LIST
    };
    return kept;
}

struct KeptList {
    std::atomic<bool> off[kListRoom] = {};
    std::size_t size = 0;
};
KeptList* lists() {
    static KeptList kept[LIST_COUNT];
    static const bool sized = [] { for (int i = 0; i < LIST_COUNT; i++) kept[i].size = kListMost[i]; return true; }();
    (void)sized;
    return kept;
}

// How a field's value is written into its bits. The odd ones are named here instead of being hidden in an expression.
enum class Enc {
    Plain,    // the value, shifted
    Bool,     // 1 when the value isn't 0
    ZeroAs3,  // 0 is written as 3 (in the word, 0 means a party saved before the option was there)
    Is,       // 1 when the value is k
    Not,      // 1 when the value is 0
    Mushroom, // party_mushrooms: 4 (a mushroom or a poison one as an item) is written as 1 | 1 << 30
    OneIs0,   // party_duels: written as it is, but 1 (all, in parties from before) reads back as 0
};

// Where a field's value comes from.
enum class Src {
    Option,    // a kept option; with three options, the one for the game of the board picked (MP1, MP2, MP3)
    ItemsOut,  // PackContext::items_out
    Seed16,    // PackContext::seed's low 16 bits
    SkipRules, // PackContext::skip_rules
};

// Whether a guest's screens read the option back from the host's words (change_value). A few are only sent.
enum class Back { Read, SentOnly };

struct Field {
    Word word;
    int shift;
    int width;        // its bits (32: the whole word)
    Src src;
    Id mp1, mp2, mp3; // the option for each game of the board picked (the same one three times, for most)
    Enc enc;
    int k;            // Enc::Is's value
    Back back;
};

constexpr Field one(Word w, int shift, int width, Id id, Enc enc = Enc::Plain, int k = 0, Back back = Back::Read) {
    return { w, shift, width, Src::Option, id, id, id, enc, k, back };
}
constexpr Field sent(Word w, int shift, int width, Id id) {
    return { w, shift, width, Src::Option, id, id, id, Enc::Plain, 0, Back::SentOnly };
}
constexpr Field by_game(Word w, int shift, int width, Id mp1, Id mp2, Id mp3, Enc enc = Enc::Plain) {
    return { w, shift, width, Src::Option, mp1, mp2, mp3, enc, 0, Back::Read };
}
constexpr Field context(Word w, int shift, int width, Src src) {
    return { w, shift, width, src, COUNT, COUNT, COUNT, Enc::Plain, 0, Back::SentOnly };
}

// The words' layout: the one place it is written down. It is the layout the game's patches, saved parties and other
// copies of the game read, so a line here is not moved: a new field takes bits no field has.
const Field kFields[] = {
    // Word 15: whose duels, as it is
    one(Word::Duels, 0, 32, DUELS, Enc::OneIs0),

    // Word 16: the wheel's
    one(Word::Wheel, 0, 8, WHEEL),
    one(Word::Wheel, 8, 2, HIDDEN),
    one(Word::Wheel, 10, 2, BANKS),
    one(Word::Wheel, 12, 1, SAME),
    one(Word::Wheel, 13, 2, CHAOS),
    one(Word::Wheel, 15, 2, REVERSE),
    one(Word::Wheel, 17, 1, EARLY_LAMPS),
    one(Word::Wheel, 18, 1, BOSS),

    // Word 17: MP1's spaces and the items
    one(Word::Mushrooms, 0, 2, MUSHROOMS, Enc::Mushroom), // (and bit 30)
    one(Word::Mushrooms, 2, 2, CHANCE_FROM),
    one(Word::Mushrooms, 4, 1, SHOPS, Enc::Not),
    one(Word::Mushrooms, 5, 2, ITEMS),
    context(Word::Mushrooms, 7, 20, Src::ItemsOut),
    one(Word::Mushrooms, 27, 1, DARK),
    one(Word::Mushrooms, 28, 2, CHANCES),
    one(Word::Mushrooms, 31, 1, BOO, Enc::Bool),

    // Word 18: MP1's 1P Mini-Game spaces, as it is
    one(Word::OneP, 0, 32, ONEP),

    // Word 59: the extras
    sent(Word::Extras, 0, 1, BONUS_OFF),
    by_game(Word::Extras, 1, 2, GUYS, GUYS2, GUYS2, Enc::ZeroAs3),
    one(Word::Extras, 3, 2, BOWSERS),
    one(Word::Extras, 5, 2, BOWSER_KIND),
    context(Word::Extras, 7, 16, Src::Seed16),
    by_game(Word::Extras, 23, 2, NEW_MUSHROOMS, NEW_MUSHROOMS, NEW_MUSHROOMS3),
    by_game(Word::Extras, 25, 2, NEW_MINIS, NEW_MINIS, NEW_MINIS3),
    one(Word::Extras, 27, 1, BATTLES, Enc::Is, 1),
    one(Word::Extras, 28, 1, ITEM_ONEP),
    one(Word::Extras, 29, 1, BATTLES, Enc::Is, 0),
    context(Word::Extras, 30, 1, Src::SkipRules),
    one(Word::Extras, 31, 1, MAZES, Enc::Bool),

    // Word 60: the board's speeds
    sent(Word::Speeds, 0, 1, WALK_FASTEST),
    sent(Word::Speeds, 1, 2, MAP_SPEED),
    sent(Word::Speeds, 3, 1, BONUS_HELPER),
    // MP1's dice blocks a roll may be, by the game of the board picked (Fase 2g)
    by_game(Word::Speeds, 4, 1, DICE_PLUS1, DICE_PLUS2, DICE_PLUS3),
    by_game(Word::Speeds, 5, 1, DICE_MINUS1, DICE_MINUS2, DICE_MINUS3),
    by_game(Word::Speeds, 6, 1, DICE_SPEED1, DICE_SPEED2, DICE_SPEED3),
    by_game(Word::Speeds, 7, 1, DICE_SLOW1, DICE_SLOW2, DICE_SLOW3),
    by_game(Word::Speeds, 8, 1, DICE_WARP1, DICE_WARP2, DICE_WARP3),
};

uint32_t encode(Enc enc, int value, int k) {
    switch (enc) {
        case Enc::Plain: return uint32_t(value);
        case Enc::Bool: return value != 0 ? 1u : 0u;
        case Enc::ZeroAs3: return value == 0 ? 3u : uint32_t(value);
        case Enc::Is: return value == k ? 1u : 0u;
        case Enc::Not: return value == 0 ? 1u : 0u;
        case Enc::Mushroom: return value == 4 ? (1u | 1u << 30) : uint32_t(value);
        case Enc::OneIs0: return uint32_t(value);
    }
    return 0;
}

uint32_t bits_of(const Field& f, uint32_t word) {
    return f.width >= 32 ? word >> f.shift : word >> f.shift & ((1u << f.width) - 1);
}

int decode(const Field& f, uint32_t word) {
    const uint32_t b = bits_of(f, word);
    switch (f.enc) {
        case Enc::Plain: return int(b);
        case Enc::Bool: return int(b);
        case Enc::ZeroAs3: return b == 3 ? 0 : int(b);
        case Enc::Not: return b != 0 ? 0 : 1;
        case Enc::Mushroom: return word >> 30 & 1 ? 4 : int(b);
        case Enc::OneIs0: return b == 1 ? 0 : int(b);
        case Enc::Is: return int(b); // (unpack reads these together)
    }
    return 0;
}

bool holds(const Field& f, Id id) { return f.src == Src::Option && (f.mp1 == id || f.mp2 == id || f.mp3 == id); }

} // namespace

const Info& info(Id id) { return kInfo[id]; }

std::atomic<int>& ref(Id id) { return values()[id]; }

bool allows(Id id, int value) {
    if (value < kInfo[id].min || value > kInfo[id].max) return false;
    for (const Values& v : kValues) {
        if (v.id != id) continue;
        for (int one : v.values) if (one == value) return true;
        return false;
    }
    return true;
}

std::optional<Id> id_of(const std::atomic<int>* p) {
    const std::atomic<int>* first = values();
    if (p < first || p >= first + COUNT) return std::nullopt;
    return Id(p - first);
}

std::span<std::atomic<bool>> list(ListId id, std::size_t size) {
    KeptList& l = lists()[id];
    l.size = size < kListMost[id] ? size : kListMost[id];
    return { l.off, l.size };
}

std::span<std::atomic<bool>> list(ListId id) { return { lists()[id].off, lists()[id].size }; }

void reset_to_defaults() {
    for (int i = 0; i < COUNT; i++) values()[i] = kInfo[i].def;
    for (int i = 0; i < LIST_COUNT; i++) for (auto& b : lists()[i].off) b = false;
}

int32_t pack_word(Word word, const PackContext& c) {
    uint32_t out = 0;
    for (const Field& f : kFields) {
        if (f.word != word) continue;
        uint32_t bits = 0;
        switch (f.src) {
            case Src::Option: {
                const Id id = c.game == 0 ? f.mp1 : c.game == 1 ? f.mp2 : f.mp3;
                bits = encode(f.enc, ref(id).load(), f.k);
                break;
            }
            case Src::ItemsOut: bits = uint32_t(c.items_out); break;
            case Src::Seed16: bits = c.seed & 0xFFFFu; break;
            case Src::SkipRules: bits = c.skip_rules ? 1u : 0u; break;
        }
        out |= bits << f.shift;
    }
    return int32_t(out);
}

std::optional<int> unpack(const int32_t* words, Id id) {
    // Enc::Is: the option is the k of the one bit set; with none set, the one value no bit stands for.
    bool any_is = false;
    int taken = 0;
    for (const Field& f : kFields) {
        if (!holds(f, id)) continue;
        if (f.back == Back::SentOnly) return std::nullopt;
        const uint32_t word = uint32_t(words[int(f.word)]);
        if (f.enc != Enc::Is) return decode(f, word);
        any_is = true;
        if (bits_of(f, word) != 0) return f.k;
        taken |= 1 << f.k;
    }
    if (!any_is) return std::nullopt;
    for (int v = kInfo[id].min; v <= kInfo[id].max; v++) if (!(taken >> v & 1)) return v;
    return std::nullopt;
}

} // namespace mpu_opts
