// Golden test for Fase 2a (docs/fase2): Board Changes' names, titles, choices (in their order) and texts come from
// mpu_option_catalog.cpp now; they must be the ones ultimate_ui.cpp and ultimate_changes_text.inl had.
//
// old_impl is a frozen copy: the 29 line(...) calls of Board Changes and change_about's table, word for word.
//
// Build and run, from src/:
//   g++ -std=c++20 -O2 -Iinclude -Isrc/game tools/tests/option_catalog_golden.cpp src/game/mpu_option_catalog.cpp src/game/mpu_options.cpp -o catalog_golden && ./catalog_golden

#include <atomic>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "mpu_option_catalog.h"

namespace old_impl {
using Choices = std::vector<std::pair<int, std::string>>;
std::atomic<int> party_wheel, party_duels, party_same, party_item_onep, party_mazes, party_boss, party_onep, party_pool, party_early_lamps, party_boo, party_chaos, party_hidden, party_reverse, party_bowser_kind, party_chance_from, party_mushrooms, party_banks, party_battles, party_bowsers, party_chances, party_guys, party_items, party_shops, party_guys2, party_new_mushrooms, party_new_minis, party_dark, party_new_mushrooms3, party_new_minis3;
struct Line { std::string name, title; const std::atomic<int>* value; Choices all; };
std::vector<Line> lines;
void line(const char* name, const char* title, std::atomic<int>& value, Choices all) { lines.push_back({ name, title, &value, std::move(all) }); }

// ---- frozen copy (ultimate_ui.cpp, Board Changes) ----
void board_changes() {
        const Choices count = { { 0, "Off" }, { 1, "1" }, { 2, "2" } };
        line("Minigames From", "MINIGAMES", party_wheel, { { 0, "All Games" }, { 1, "Mario Party" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" }, { 4, "Custom" } });
        line("Duels From", "DUELS", party_duels, { { 0, "All Games" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" }, { 4, "Custom" } });
        line("Same Space Duels", "SAME SPACE DUELS", party_same, { { 0, "Last 5 Turns" }, { 1, "Always" } });
        line("Item Wheel Includes MP1 1-Player Minigames", "ITEM WHEEL INCLUDES MP1 1-PLAYER MINIGAMES", party_item_onep, { { 0, "Off" }, { 1, "On" } });
        line("Include MP1 Bumper Ball Mazes", "INCLUDE MP1 BUMPER BALL MAZES", party_mazes, { { 0, "Off" }, { 1, "On" } });
        line("Include MP3 Boss", "INCLUDE MP3 BOSS", party_boss, { { 0, "Off" }, { 1, "On" } });
        line("MP1 Minigame Spaces", "MP1 MINIGAME SPACES", party_onep, { { 6, "MP1 1-Player" }, { 7, "Item Space" }, { 4, "Mario Party" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" }, { 1, "All Games" }, { 5, "Custom" } });
        line("Item Pool", "ITEM POOL", party_pool, { { 1, "MP2" }, { 2, "MP3" }, { 0, "MP2 + MP3" }, { 3, "Custom" } });
        line("Early Magic Lamps", "EARLY MAGIC LAMPS", party_early_lamps, { { 0, "Off" }, { 1, "On" } });
        line("Boo", "BOO", party_boo, { { 1, "Mario Party" }, { 0, "Mario Party 2 and 3" } });
        line("Chaos Mode", "CHAOS MODE", party_chaos, { { 0, "Off" }, { 1, "Random Spaces" }, { 2, "New Every Turn" } });
        line("Hidden Blocks", "HIDDEN BLOCKS", party_hidden, { { 1, "Mario Party" }, { 0, "Mario Party 3" }, { 2, "MP1 + MP3" }, { 3, "Off" } });
        line("Add Reverse Spaces", "ADD REVERSE SPACES", party_reverse, count);
        line("Bowser Spaces From", "BOWSER SPACES FROM", party_bowser_kind, { { 0, "MP2 + MP3" }, { 1, "Mario Party 2" }, { 2, "Mario Party 3" } });
        line("Chance Time From", "CHANCE TIME FROM", party_chance_from, { { 0, "MP1 + MP2 + MP3" }, { 1, "Mario Party" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" } });
        line("MP1 Mushroom Spaces", "MP1 MUSHROOM SPACES", party_mushrooms, { { 1, "Vanilla" }, { 4, "Mushroom Items" }, { 0, "Items" }, { 2, "Shops" }, { 3, "Minigames" } });
        line("Add Bank Spaces", "ADD BANK SPACES", party_banks, count);
        line("Add Battle Spaces", "ADD BATTLE SPACES", party_battles, count);
        line("Add Bowser Spaces", "ADD BOWSER SPACES", party_bowsers, count);
        line("Add Chance Time Spaces", "ADD CHANCE TIME SPACES", party_chances, count);
        line("Add Game Guy Spaces", "ADD GAME GUY SPACES", party_guys, count);
        line("Add Item Spaces", "ADD ITEM SPACES", party_items, count);
        line("Add Shops", "ADD SHOPS", party_shops, { { 0, "Off" }, { 1, "1" } });
        line("Add Game Guy Spaces", "ADD GAME GUY SPACES", party_guys2, count);
        line("Add MP1 Mushroom Spaces", "ADD MP1 MUSHROOM SPACES", party_new_mushrooms, count);
        line("Add MP1 Minigame Spaces", "ADD MP1 MINIGAME SPACES", party_new_minis, count);
        line("Add Black Star Space", "ADD BLACK STAR SPACE", party_dark, { { 0, "Off" }, { 1, "On" } });
        line("Add MP1 Mushroom Spaces", "ADD MP1 MUSHROOM SPACES", party_new_mushrooms3, count);
        line("Add MP1 Minigame Spaces", "ADD MP1 MINIGAME SPACES", party_new_minis3, count);
}
// ---- frozen copy (ultimate_changes_text.inl) ----
const char* change_about(const std::atomic<int>* v) {
    const std::pair<const std::atomic<int>*, const char*> all[] = {
        { &party_wheel, "Which games the minigames after each turn come from. Custom plays only those chosen in Custom Minigames." },
        { &party_duels, "Which games the duel minigames come from. Custom plays only those chosen in Custom Minigames." },
        { &party_same, "When a player lands on a space with another player on it, they duel for coins. This can happen in the last five turns only, or all game long." },
        { &party_item_onep, "Item Spaces can also give one of Mario Party 1's 1-player minigames, where you win coins instead of an item." },
        { &party_mazes, "Adds the Bumper Ball Mazes to Mario Party 1's 1-player minigames on the boards." },
        { &party_boss, "Item Spaces and Minigame Spaces can also give the battle against the Millennium Star. Beat it to win 10 coins." },
        { &party_onep, "What happens on Mario Party 1's Minigame Spaces: a 1-player minigame for whoever lands there, an Item Space, or a minigame from the games you choose." },
        { &party_pool, "Which games' items can be found and bought. Custom has only those chosen in Custom Items." },
        { &party_early_lamps, "On: shops can sell Magic Lamps from the first turns. Off: they come later in the game." },
        { &party_boo, "Which Boo steals coins and stars on the boards. The Boo Bell calls the same one." },
        { &party_chaos, "Makes the board's spaces random. Random Spaces does it once, at the start. New Every Turn does it again each turn. Stars can always be reached." },
        { &party_hidden, "Surprises hidden under the spaces. Mario Party: Boo, Koopa Troopa or Bowser. Mario Party 3: coins, an item or a star." },
        { &party_reverse, "Adds the Reverse Spaces of the duel boards. Land on one to roll again and walk backwards." },
        { &party_bowser_kind, "Which game's Bowser events can happen on Bowser Spaces." },
        { &party_chance_from, "Which game's Chance Time is played on Chance Time Spaces. With all three, any of them can come." },
        { &party_mushrooms, "What Mario Party 1's Mushroom Spaces do. Vanilla: a Mushroom rolls again, a Poison Mushroom loses a turn. Mushroom Items: you get one of the two to keep and use later." },
        { &party_banks, "Adds Koopa Bank Spaces. Pay 5 coins when you pass one. Land on it to take all the coins in the bank." },
        { &party_battles, "Adds Battle Spaces. Everyone pays in coins and plays a battle minigame for them." },
        { &party_bowsers, "Adds Bowser Spaces. Land on one and Bowser comes to cause trouble." },
        { &party_chances, "Adds Chance Time Spaces, where players can swap coins and stars. Yoshi's Tropical Island has room for one." },
        { &party_guys, "Adds Game Guy Spaces. Bet all your coins on one of Game Guy's minigames." },
        { &party_guys2, "Adds Game Guy Spaces. Bet all your coins on one of Game Guy's minigames." },
        { &party_items, "Adds Item Spaces, where you can win an item." },
        { &party_shops, "Adds an item shop. Pass it to buy items with your coins." },
        { &party_new_mushrooms, "Adds Mario Party 1's Mushroom Spaces. The Spaces tab has what they do." },
        { &party_new_mushrooms3, "Adds Mario Party 1's Mushroom Spaces. The Spaces tab has what they do." },
        { &party_new_minis, "Adds Mario Party 1's Minigame Spaces. The Minigames tab has what they play." },
        { &party_new_minis3, "Adds Mario Party 1's Minigame Spaces. The Minigames tab has what they play." },
        { &party_dark, "Baby Bowser waits at one of the star places and takes your coins without giving a star. This also adds the Bowser Bomb to the items." },
    };

    for (const auto& a : all) if (a.first == v) return a.second;
    return "";
}
// ---- end of the frozen copy ----

// Which option each old variable is.
const std::pair<const std::atomic<int>*, mpu_opts::Id> kIds[] = {
    { &party_wheel, mpu_opts::WHEEL },
    { &party_duels, mpu_opts::DUELS },
    { &party_same, mpu_opts::SAME },
    { &party_item_onep, mpu_opts::ITEM_ONEP },
    { &party_mazes, mpu_opts::MAZES },
    { &party_boss, mpu_opts::BOSS },
    { &party_onep, mpu_opts::ONEP },
    { &party_pool, mpu_opts::POOL },
    { &party_early_lamps, mpu_opts::EARLY_LAMPS },
    { &party_boo, mpu_opts::BOO },
    { &party_chaos, mpu_opts::CHAOS },
    { &party_hidden, mpu_opts::HIDDEN },
    { &party_reverse, mpu_opts::REVERSE },
    { &party_bowser_kind, mpu_opts::BOWSER_KIND },
    { &party_chance_from, mpu_opts::CHANCE_FROM },
    { &party_mushrooms, mpu_opts::MUSHROOMS },
    { &party_banks, mpu_opts::BANKS },
    { &party_battles, mpu_opts::BATTLES },
    { &party_bowsers, mpu_opts::BOWSERS },
    { &party_chances, mpu_opts::CHANCES },
    { &party_guys, mpu_opts::GUYS },
    { &party_items, mpu_opts::ITEMS },
    { &party_shops, mpu_opts::SHOPS },
    { &party_guys2, mpu_opts::GUYS2 },
    { &party_new_mushrooms, mpu_opts::NEW_MUSHROOMS },
    { &party_new_minis, mpu_opts::NEW_MINIS },
    { &party_dark, mpu_opts::DARK },
    { &party_new_mushrooms3, mpu_opts::NEW_MUSHROOMS3 },
    { &party_new_minis3, mpu_opts::NEW_MINIS3 },
};
} // namespace old_impl

int main() {
    old_impl::board_changes();
    long checks = 0, failures = 0;
    auto check = [&](bool ok, const std::string& what) { checks++; if (!ok) { failures++; std::printf("DIFFERENT %s\n", what.c_str()); } };
    check(old_impl::lines.size() == mpu_catalog::all().size(), "number of lines");
    for (size_t i = 0; i < old_impl::lines.size() && i < mpu_catalog::all().size(); i++) {
        const auto& was = old_impl::lines[i];
        const auto& now = mpu_catalog::all()[i];
        mpu_opts::Id id = mpu_opts::COUNT;
        for (const auto& [p, k] : old_impl::kIds) if (p == was.value) id = k;
        check(id == now.id, "option of line " + std::to_string(i) + " (" + was.name + ")");
        check(was.name == now.name, "name of " + was.name);
        check(was.title == now.title, "title of " + was.name);
        check(was.all == now.choices, "choices of " + was.name);
        check(std::string(old_impl::change_about(was.value)) == now.about, "text of " + was.name);
        check(mpu_catalog::find(now.id) == &now, "find(" + was.name + ")");
        for (const auto& [v, text] : was.all) {
            check(mpu_catalog::choice_text(now.id, v) == text, "choice_text of " + was.name);
            check(mpu_opts::allows(now.id, v), "value " + std::to_string(v) + " of " + was.name + " allowed by mpu_options.def");
        }
    }
    std::printf("%ld checks, %ld different\n", checks, failures);
    std::printf(failures ? "FAILED\n" : "PASSED: Board Changes' names and choices are the same as before\n");
    return failures ? 1 : 0;
}
