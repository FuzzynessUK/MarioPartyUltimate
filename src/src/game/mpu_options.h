#pragma once
// Mario Party Ultimate's options, kept in one place (docs/fase0, docs/fase1). The list itself is src/include/mpu_options.def;
// this is what C++ makes of it: the kept values (the OptionStore), what each may be, and the words a party is sent in,
// laid out by a table instead of by hand-written shifts.
//
// ultimate_ui.cpp keeps its old names for them (party_chaos and the rest) as references into this store, so the screens
// read and write the same values as before; the store, not a screen, now owns them.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// The def file's three kinds of line, for whoever reads only some of them.
#define MPU_SKIP_OPT(id, var, def, mn, mx, grp, where)
#define MPU_SKIP_VALUES(id, ...)
#define MPU_SKIP_LIST(id, var, size, grp)

namespace mpu_opts {

enum class Group { MINIGAMES, ITEMS, SPACES, MP1_BOARDS, MP2_BOARDS, MP3_BOARDS, GAME_OPTIONS, PLAYERS };
enum class Where { IN_GAME, MOUSE };

enum Id : int {
#define MPU_OPT(id, var, def, mn, mx, grp, where) id,
#define MPU_VALUES MPU_SKIP_VALUES
#define MPU_LIST MPU_SKIP_LIST
#include "mpu_options.def"
#undef MPU_OPT
#undef MPU_VALUES
#undef MPU_LIST
    COUNT
};

enum ListId : int {
#define MPU_OPT MPU_SKIP_OPT
#define MPU_VALUES MPU_SKIP_VALUES
#define MPU_LIST(id, var, size, grp) id,
#include "mpu_options.def"
#undef MPU_OPT
#undef MPU_VALUES
#undef MPU_LIST
    LIST_COUNT
};

struct Info {
    const char* id;
    const char* variable;
    int def, min, max;
    Group group;
    Where where;
};

const Info& info(Id id);
std::atomic<int>& ref(Id id);
bool allows(Id id, int value);          // between min and max, and among the MPU_VALUES when it has them
std::optional<Id> id_of(const std::atomic<int>* p); // which option a reference is (change_value's screens hold pointers)
void reset_to_defaults();                // every option and list as a new player has them

// Options the def file keeps one after the other, read as one row (party_players: 12 from CHR_1).
template <std::size_t N>
std::span<std::atomic<int>, N> row(Id first) { return std::span<std::atomic<int>, N>(&ref(first), N); }

// A list of things taken out: `size` is how many the list really has (at most the def file's), said once by the screen
// that owns it; list(id) then gives that many.
std::span<std::atomic<bool>> list(ListId id, std::size_t size);
std::span<std::atomic<bool>> list(ListId id);

// The words of mpu_online_party's 61 that hold options, by their place there (ultimate_online.h).
enum class Word : int { Duels = 15, Wheel = 16, Mushrooms = 17, OneP = 18, Extras = 59, Speeds = 60 };

// What goes into a word without being a kept option.
struct PackContext {
    int game = 0;           // the game of the board picked: 0 MP1, 1 MP2, 2 MP3 (ultimate_ui.cpp's game_picked)
    uint32_t seed = 0;      // the number the places of a board's added spaces are drawn by (Extras, its low 16 bits)
    int32_t items_out = 0;  // a bit for each item taken out (Mushrooms; ultimate_ui.cpp's items_word)
    bool skip_rules = false; // Skip Instructions (Extras)
};

int32_t pack_word(Word word, const PackContext& context);

// The other way: what the host's words say an option is, for a guest's screens (ultimate_ui.cpp's change_value).
// Empty for an option the words don't carry back (Bonus Stars Off, the speeds, everything not in a word).
std::optional<int> unpack(const int32_t* words, Id id);

} // namespace mpu_opts
