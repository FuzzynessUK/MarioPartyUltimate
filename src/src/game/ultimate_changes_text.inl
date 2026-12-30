// What each of Board Changes' options does (part of ultimate_ui.cpp), shown over its choices.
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
