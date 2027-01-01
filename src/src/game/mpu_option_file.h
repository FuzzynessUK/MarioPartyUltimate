#pragma once
// The party options' lines of ultimate_menu.txt (docs/fase1, "OptionFile"): the one place that says which line holds
// which options, how a line is written, and how one is read back, old files' lines included (the migrations).
//
// ultimate_ui.cpp's menu_text and menu_read still write and read the rest of the file (music, shuffle, tournaments,
// the minigame page's players...): they call these for the party's lines, in the same order as before.

#include <ostream>
#include <string>
#include <vector>

namespace mpu_file {

enum class Line {
    TURNS, OPTIONS, GAME, SPEEDS, BONUSHELPER, EXTRAS, EACHGAME, MAZES, CUSTOMOUT, ITEMPOOL, ITEMSOUT, MP1ADDS,
    MP1CHANCE, CHANCEFROM, BLACKSTAR, BOO, HIDDEN, SAMESPACE, CHAOS, BANKS, REVERSE, EARLYLAMPS, MP3BOSS,
    HANDICAP, PARTY, SHOWTURNS, DICE,
};

// "\n<key> <value> <value>...", as menu_text has always written it.
void write_line(std::ostream& out, Line line);

// A line of the file, its key and its numbers. True when the key is one of the party's (whether or not its values
// were good enough to keep: a bad line changes nothing, as before).
bool read_line(const std::string& key, std::vector<int> values);

// The party line's rule: no two players are the same character in the same outfit (16 numbers: 4 characters, 4 COM,
// 4 levels, 4 outfits).
bool players_valid(const std::vector<int>& party);

} // namespace mpu_file
