// The names of Board Changes' options (mpu_option_catalog.h). The texts are the ones ultimate_ui.cpp's Board Changes
// and ultimate_changes_text.inl had, word for word; src/tools/tests/option_catalog_golden.cpp checks them against a copy.

#include "mpu_option_catalog.h"

namespace mpu_catalog {

using namespace mpu_opts;

const std::vector<Entry>& all() {
    static const Choices count = { { 0, "Off" }, { 1, "1" }, { 2, "2" } };
    static const std::vector<Entry> entries = {
        { WHEEL, "Minigames From", "MINIGAMES", { { 0, "All Games" }, { 1, "Mario Party" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" }, { 4, "Custom" },
                                                                    { 5, "MP1 + MP2" }, { 6, "MP1 + MP3" }, { 7, "MP2 + MP3" } }, // (Fase 2h, D11: two games)
          "Which games the minigames after each turn come from. Custom plays only those chosen in Custom Minigames." },
        { DUELS, "Duels From", "DUELS", { { 0, "All Games" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" }, { 4, "Custom" } },
          "Which games the duel minigames come from. Custom plays only those chosen in Custom Minigames." },
        { SAME, "Same Space Duels", "SAME SPACE DUELS", { { 0, "Last 5 Turns" }, { 1, "Always" } },
          "When a player lands on a space with another player on it, they duel for coins. This can happen in the last five turns only, or all game long." },
        { ITEM_ONEP, "Item Wheel Includes MP1 1-Player Minigames", "ITEM WHEEL INCLUDES MP1 1-PLAYER MINIGAMES", { { 0, "Off" }, { 1, "On" } },
          "Item Spaces can also give one of Mario Party 1's 1-player minigames, where you win coins instead of an item." },
        { MAZES, "Include MP1 Bumper Ball Mazes", "INCLUDE MP1 BUMPER BALL MAZES", { { 0, "Off" }, { 1, "On" } },
          "Adds the Bumper Ball Mazes to Mario Party 1's 1-player minigames on the boards." },
        { BOSS, "Include MP3 Boss", "INCLUDE MP3 BOSS", { { 0, "Off" }, { 1, "On" } },
          "Item Spaces and Minigame Spaces can also give the battle against the Millennium Star. Beat it to win 10 coins." },
        { ONEP, "MP1 Minigame Spaces", "MP1 MINIGAME SPACES", { { 6, "MP1 1-Player" }, { 7, "Item Space" }, { 4, "Mario Party" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" }, { 1, "All Games" }, { 5, "Custom" } },
          "What happens on Mario Party 1's Minigame Spaces: a 1-player minigame for whoever lands there, an Item Space, or a minigame from the games you choose." },
        { POOL, "Item Pool", "ITEM POOL", { { 1, "MP2" }, { 2, "MP3" }, { 0, "MP2 + MP3" }, { 3, "Custom" } },
          "Which games' items can be found and bought. Custom has only those chosen in Custom Items." },
        { EARLY_LAMPS, "Early Magic Lamps", "EARLY MAGIC LAMPS", { { 0, "Off" }, { 1, "On" } },
          "On: shops can sell Magic Lamps from the first turns. Off: they come later in the game." },
        { BOO, "Boo", "BOO", { { 1, "Mario Party" }, { 0, "Mario Party 2 and 3" } },
          "Which Boo steals coins and stars on the boards. The Boo Bell calls the same one." },
        { CHAOS, "Chaos Mode", "CHAOS MODE", { { 0, "Off" }, { 1, "Random Spaces" }, { 2, "New Every Turn" } },
          "Makes the board's spaces random. Random Spaces does it once, at the start. New Every Turn does it again each turn. Stars can always be reached." },
        { HIDDEN, "Hidden Blocks", "HIDDEN BLOCKS", { { 1, "Mario Party" }, { 0, "Mario Party 3" }, { 2, "MP1 + MP3" }, { 3, "Off" } },
          "Surprises hidden under the spaces. Mario Party: Boo, Koopa Troopa or Bowser. Mario Party 3: coins, an item or a star." },
        { REVERSE, "Add Reverse Spaces", "ADD REVERSE SPACES", count,
          "Adds the Reverse Spaces of the duel boards. Land on one to roll again and walk backwards." },
        { BOWSER_KIND, "Bowser Spaces From", "BOWSER SPACES FROM", { { 0, "MP2 + MP3" }, { 1, "Mario Party 2" }, { 2, "Mario Party 3" } },
          "Which game's Bowser events can happen on Bowser Spaces." },
        { CHANCE_FROM, "Chance Time From", "CHANCE TIME FROM", { { 0, "MP1 + MP2 + MP3" }, { 1, "Mario Party" }, { 2, "Mario Party 2" }, { 3, "Mario Party 3" } },
          "Which game's Chance Time is played on Chance Time Spaces. With all three, any of them can come." },
        { MUSHROOMS, "MP1 Mushroom Spaces", "MP1 MUSHROOM SPACES", { { 1, "Vanilla" }, { 4, "Mushroom Items" }, { 0, "Items" }, { 2, "Shops" }, { 3, "Minigames" } },
          "What Mario Party 1's Mushroom Spaces do. Vanilla: a Mushroom rolls again, a Poison Mushroom loses a turn. Mushroom Items: you get one of the two to keep and use later." },
        { BANKS, "Add Bank Spaces", "ADD BANK SPACES", count,
          "Adds Koopa Bank Spaces. Pay 5 coins when you pass one. Land on it to take all the coins in the bank." },
        { BATTLES, "Add Battle Spaces", "ADD BATTLE SPACES", count,
          "Adds Battle Spaces. Everyone pays in coins and plays a battle minigame for them." },
        { BOWSERS, "Add Bowser Spaces", "ADD BOWSER SPACES", count,
          "Adds Bowser Spaces. Land on one and Bowser comes to cause trouble." },
        { CHANCES, "Add Chance Time Spaces", "ADD CHANCE TIME SPACES", count,
          "Adds Chance Time Spaces, where players can swap coins and stars. Yoshi's Tropical Island has room for one." },
        { GUYS, "Add Game Guy Spaces", "ADD GAME GUY SPACES", count,
          "Adds Game Guy Spaces. Bet all your coins on one of Game Guy's minigames." },
        { ITEMS, "Add Item Spaces", "ADD ITEM SPACES", count,
          "Adds Item Spaces, where you can win an item." },
        { SHOPS, "Add Shops", "ADD SHOPS", { { 0, "Off" }, { 1, "1" } },
          "Adds an item shop. Pass it to buy items with your coins." },
        { DICE_PLUS1, "MP1 Plus Block", "MP1 PLUS BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Plus Block: you get as many coins as you roll." },
        { DICE_MINUS1, "MP1 Minus Block", "MP1 MINUS BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Minus Block: you lose as many coins as you roll." },
        { DICE_SPEED1, "MP1 Speed Block", "MP1 SPEED BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Speed Block: it rolls 8, 9 or 10." },
        { DICE_SLOW1, "MP1 Slow Block", "MP1 SLOW BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Slow Block: it rolls 1, 2 or 3." },
        { DICE_WARP1, "MP1 Warp Block", "MP1 WARP BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Warp Block: you swap places with another player and don't move." },
        { GUYS2, "Add Game Guy Spaces", "ADD GAME GUY SPACES", count,
          "Adds Game Guy Spaces. Bet all your coins on one of Game Guy's minigames." },
        { NEW_MUSHROOMS, "Add MP1 Mushroom Spaces", "ADD MP1 MUSHROOM SPACES", count,
          "Adds Mario Party 1's Mushroom Spaces. The Spaces tab has what they do." },
        { NEW_MINIS, "Add MP1 Minigame Spaces", "ADD MP1 MINIGAME SPACES", count,
          "Adds Mario Party 1's Minigame Spaces. The Minigames tab has what they play." },
        { DICE_PLUS2, "MP1 Plus Block", "MP1 PLUS BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Plus Block: you get as many coins as you roll." },
        { DICE_MINUS2, "MP1 Minus Block", "MP1 MINUS BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Minus Block: you lose as many coins as you roll." },
        { DICE_SPEED2, "MP1 Speed Block", "MP1 SPEED BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Speed Block: it rolls 8, 9 or 10." },
        { DICE_SLOW2, "MP1 Slow Block", "MP1 SLOW BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Slow Block: it rolls 1, 2 or 3." },
        { DICE_WARP2, "MP1 Warp Block", "MP1 WARP BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Warp Block: you swap places with another player and don't move." },
        { DARK, "Add Black Star Space", "ADD BLACK STAR SPACE", { { 0, "Off" }, { 1, "On" } },
          "Baby Bowser waits at one of the star places and takes your coins without giving a star. This also adds the Bowser Bomb to the items." },
        { NEW_MUSHROOMS3, "Add MP1 Mushroom Spaces", "ADD MP1 MUSHROOM SPACES", count,
          "Adds Mario Party 1's Mushroom Spaces. The Spaces tab has what they do." },
        { NEW_MINIS3, "Add MP1 Minigame Spaces", "ADD MP1 MINIGAME SPACES", count,
          "Adds Mario Party 1's Minigame Spaces. The Minigames tab has what they play." },
        { DICE_PLUS3, "MP1 Plus Block", "MP1 PLUS BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Plus Block: you get as many coins as you roll." },
        { DICE_MINUS3, "MP1 Minus Block", "MP1 MINUS BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Minus Block: you lose as many coins as you roll." },
        { DICE_SPEED3, "MP1 Speed Block", "MP1 SPEED BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Speed Block: it rolls 8, 9 or 10." },
        { DICE_SLOW3, "MP1 Slow Block", "MP1 SLOW BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Slow Block: it rolls 1, 2 or 3." },
        { DICE_WARP3, "MP1 Warp Block", "MP1 WARP BLOCK", { { 0, "Off" }, { 1, "On" } },
          "Sometimes a roll is Mario Party 1's Warp Block: you swap places with another player and don't move." },
    };
    return entries;
}

const Entry* find(Id id) {
    for (const Entry& e : all()) if (e.id == id) return &e;
    return nullptr;
}

std::string choice_text(Id id, int value) {
    if (const Entry* e = find(id)) for (const auto& [v, text] : e->choices) if (v == value) return text;
    return "";
}

} // namespace mpu_catalog
