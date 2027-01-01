// The party options' lines of ultimate_menu.txt (mpu_option_file.h).

#include "mpu_option_file.h"

#include "mpu_options.h"

namespace mpu_file {

using namespace mpu_opts;

namespace {

enum class Kind {
    Values,  // its options in order; read when there are that many and each is allowed
    AnyBool, // one option, read as "not 0" whatever the number (as the old code did)
    List,    // the numbers of what is taken out of a list
    Special, // read by its own function below (a migration, or a rule across values)
};

struct LineDef {
    Line line;
    const char* key;
    Kind kind;
    std::vector<Id> ids;
    ListId list = LIST_COUNT;
};

// The lines, by their keys in the file. Their order in the file is menu_text's, not this table's.
const std::vector<LineDef>& lines() {
    static const std::vector<LineDef> all = {
        { Line::TURNS, "turns", Kind::Values, { TURNS } },
        { Line::OPTIONS, "options", Kind::Special, { WHEEL, DUELS, MUSHROOMS, ONEP } },
        { Line::GAME, "game", Kind::Values, { GAME_MG_SCREEN, GAME_COM_MG, GAME_MOVE, GAME_MSG, GAME_SAVE } },
        { Line::SPEEDS, "speeds", Kind::Values, { WALK_FASTEST, MAP_SPEED } },
        { Line::BONUSHELPER, "bonushelper", Kind::Values, { BONUS_HELPER } },
        { Line::EXTRAS, "extras", Kind::Special, { BONUS_OFF, GUYS, BOWSERS, BOWSER_KIND, BATTLES, NEW_MUSHROOMS, NEW_MINIS, ITEM_ONEP } },
        { Line::EACHGAME, "eachgame", Kind::Values, { GUYS2, NEW_MUSHROOMS3, NEW_MINIS3 } },
        { Line::MAZES, "mazes", Kind::AnyBool, { MAZES } },
        { Line::CUSTOMOUT, "customout", Kind::List, {}, CUSTOM_OUT },
        { Line::ITEMPOOL, "itempool", Kind::Values, { POOL } },
        { Line::ITEMSOUT, "itemsout", Kind::List, {}, ITEMS_OUT },
        { Line::MP1ADDS, "mp1adds", Kind::Values, { SHOPS, ITEMS } },
        { Line::MP1CHANCE, "mp1chance", Kind::Values, { CHANCES } },
        { Line::CHANCEFROM, "chancefrom", Kind::Values, { CHANCE_FROM } },
        { Line::BLACKSTAR, "blackstar", Kind::Values, { DARK } },
        { Line::BOO, "boo", Kind::Values, { BOO } },
        { Line::HIDDEN, "hidden", Kind::Values, { HIDDEN } },
        { Line::SAMESPACE, "samespace", Kind::Values, { SAME } },
        { Line::CHAOS, "chaos", Kind::Values, { CHAOS } },
        { Line::BANKS, "banks", Kind::Values, { BANKS } },
        { Line::REVERSE, "reverse", Kind::Values, { REVERSE } },
        { Line::EARLYLAMPS, "earlylamps", Kind::Values, { EARLY_LAMPS } },
        { Line::MP3BOSS, "mp3boss", Kind::Values, { BOSS } },
        { Line::HANDICAP, "handicap", Kind::Special, { STARS_1, STARS_2, STARS_3, STARS_4, HANDICAP_ON } },
        { Line::PARTY, "party", Kind::Special,
          { CHR_1, CHR_2, CHR_3, CHR_4, COM_1, COM_2, COM_3, COM_4, LEVEL_1, LEVEL_2, LEVEL_3, LEVEL_4, COSTUME_1, COSTUME_2, COSTUME_3, COSTUME_4 } },
        { Line::SHOWTURNS, "showturns", Kind::AnyBool, { TURN_COUNTER } },
        { Line::DICE, "dice", Kind::Values, // MP1's dice blocks, by the board's game (Fase 2g)
          { DICE_PLUS1, DICE_MINUS1, DICE_SPEED1, DICE_SLOW1, DICE_WARP1, DICE_PLUS2, DICE_MINUS2, DICE_SPEED2, DICE_SLOW2, DICE_WARP2,
            DICE_PLUS3, DICE_MINUS3, DICE_SPEED3, DICE_SLOW3, DICE_WARP3 } },
    };
    return all;
}

const LineDef& def_of(Line line) {
    for (const LineDef& d : lines()) if (d.line == line) return d;
    return lines().front();
}

// Each value allowed for the option in its place: then all of them are kept, else none.
bool read_values(const std::vector<Id>& ids, const std::vector<int>& v) {
    if (v.size() != ids.size()) return false;
    for (size_t i = 0; i < ids.size(); i++) if (!allows(ids[i], v[i])) return false;
    for (size_t i = 0; i < ids.size(); i++) ref(ids[i]) = v[i];
    return true;
}

// options: MP1's 1P Mini-Game spaces were 0 in files from before there were item spaces' and MP1's own (now 6).
void read_options(const LineDef& d, std::vector<int> v) {
    if (v.size() == 4 && v[3] == 0) v[3] = 6;
    read_values(d.ids, v);
}

// extras: 4 numbers at first, then 7, then 8. An old file's number stands for both the MP1 and the MP2/MP3 option that
// it became (Game Guys; the new mushroom and Mini-Game spaces): eachgame, written after it, then splits them.
void read_extras(std::vector<int> v) {
    auto in = [&](size_t i, int most) { return v[i] >= 0 && v[i] <= most; };
    if (v.size() == 8 && in(7, 1)) { ref(ITEM_ONEP) = v[7]; v.resize(7); }
    if (v.size() == 7 && in(4, 2) && in(5, 2) && in(6, 2)) {
        ref(BATTLES) = v[4];
        ref(NEW_MUSHROOMS) = v[5]; ref(NEW_MUSHROOMS3) = v[5];
        ref(NEW_MINIS) = v[6]; ref(NEW_MINIS3) = v[6];
        v.resize(4);
    }
    if (v.size() == 4 && in(0, 1) && in(1, 2) && in(2, 2) && in(3, 2)) {
        ref(BONUS_OFF) = v[0];
        ref(GUYS) = v[1]; ref(GUYS2) = v[1];
        ref(BOWSERS) = v[2];
        ref(BOWSER_KIND) = v[3];
    }
}

// handicap: four stars, and whether it is on. Files from before the switch have only the stars: on when any is given.
void read_handicap(const std::vector<int>& v) {
    if (v.size() != 4 && v.size() != 5) return;
    for (int i = 0; i < 4; i++) if (!allows(Id(STARS_1 + i), v[i])) return;
    for (int i = 0; i < 4; i++) ref(Id(STARS_1 + i)) = v[i];
    ref(HANDICAP_ON) = v.size() == 5 ? v[4] != 0 : v[0] + v[1] + v[2] + v[3] > 0;
}

void read_party(const LineDef& d, const std::vector<int>& v) {
    if (v.size() != d.ids.size() || !players_valid(v)) return;
    read_values(d.ids, v);
}

} // namespace

bool players_valid(const std::vector<int>& v) {
    if (v.size() != 16) return false;
    for (int i = 0; i < 4; i++) for (int j = 0; j < i; j++) if (v[i] == v[j] && v[12 + i] == v[12 + j]) return false; // (the same character, in another outfit)
    return true;
}

void write_line(std::ostream& out, Line line) {
    const LineDef& d = def_of(line);
    out << '\n' << d.key;
    if (d.kind == Kind::List) {
        const auto off = list(d.list);
        for (size_t i = 0; i < off.size(); i++) if (off[i]) out << ' ' << i;
        return;
    }
    for (Id id : d.ids) out << ' ' << ref(id).load();
}

bool read_line(const std::string& key, std::vector<int> v) {
    for (const LineDef& d : lines()) {
        if (key != d.key) continue;
        switch (d.kind) {
            case Kind::Values: read_values(d.ids, v); break;
            case Kind::AnyBool: if (v.size() == 1) ref(d.ids[0]) = v[0] != 0; break;
            case Kind::List: {
                const auto off = list(d.list);
                for (int i : v) if (i >= 0 && size_t(i) < off.size()) off[i] = true;
                break;
            }
            case Kind::Special:
                if (d.line == Line::OPTIONS) read_options(d, v);
                if (d.line == Line::EXTRAS) read_extras(v);
                if (d.line == Line::HANDICAP) read_handicap(v);
                if (d.line == Line::PARTY) read_party(d, v);
                break;
        }
        return true;
    }
    return false;
}

} // namespace mpu_file
