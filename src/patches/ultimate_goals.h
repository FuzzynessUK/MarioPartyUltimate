// The speedrun's goals (the user's list): what a minigame asks of the person besides, or instead of, winning it. Read by
// the game (ultimate_tour.h, which judges it) and by the window (src/game/ultimate_run.inl, which tells it).
enum { GOAL_COINS, GOAL_POINTS, GOAL_JUMPS, GOAL_ALL_DOWN, GOAL_NO_MISTAKE, GOAL_LEFT };
typedef struct { unsigned char game, id, kind; short need; const char* text; } MpuGoal;
static const MpuGoal sMpuGoals[] = {
    { 1, 7, GOAL_ALL_DOWN, 1, "Get the chest" },              // Same Game
    { 1, 14, GOAL_POINTS, 80, "Score 80 points" },            // Crazy Cutter
    { 1, 15, GOAL_POINTS, 90, "Score 90 points" },            // Face Lift
    { 1, 16, GOAL_COINS, 25, "Get 25 coins" },                // Whack-a-Plant
    { 1, 17, GOAL_LEFT, 1, "Keep at least 1 coin" },          // Bash 'n' Cash
    { 1, 18, GOAL_ALL_DOWN, 1, "Hit all 3 players" },         // Bowl Over
    { 1, 21, GOAL_COINS, 10, "Get 10 coins" },                // Coin Block Blitz
    { 1, 22, GOAL_COINS, 10, "Get 10 coins" },                // Coin Block Bash
    { 1, 24, GOAL_COINS, 10, "Get 10 coins" },                // Box Mountain Mayhem
    { 1, 29, GOAL_LEFT, 15, "Have 15 coins" },                // Grab Bag (as its own counter has it, which starts at ten)
    { 1, 39, GOAL_NO_MISTAKE, 0, "Make no mistakes" },        // Mario Bandstand
    { 1, 44, GOAL_COINS, 30, "Get 30 coins" },                // Cast Aways
    { 1, 47, GOAL_JUMPS, 40, "Make 40 jumps" },               // Hot Rope Jump
    { 1, 50, GOAL_COINS, 15, "Get 15 coins" },                // Deep Sea Divers
    { 1, 55, GOAL_COINS, 20, "Get 20 coins" },                // Coin Shower Flower
    { 1, 56, GOAL_COINS, 10, "Get 10 coins" },                // Hammer Drop
    { 2, 36, GOAL_COINS, 10, "Get 10 coins" },                // Magnet Carta
    { 2, 38, GOAL_JUMPS, 50, "Make 50 jumps" },               // Hot Rope Jump
    { 2, 71, GOAL_COINS, 15, "Get 15 coins" },                // Quicksand Cache
    { 2, 72, GOAL_COINS, 15, "Get 15 coins" },                // Deep Sea Salvage
};
// Driver's Ed in the speedrun, by the computers' level (Easy, Normal, Hard): which of its tracks, from 0, and the seconds it must be done in.
static const unsigned char sMpuDrivers[3][2] = { { 0, 30 }, { 2, 45 }, { 4, 50 } };
// Dizzy Dinghies likewise, each with the Speed boat: which of its three courses, and the seconds it must be done in.
static const unsigned char sMpuDinghies[3][2] = { { 0, 25 }, { 1, 35 }, { 2, 35 } };
static const MpuGoal* mpu_goal(int game, int id) {
    unsigned k;
    for (k = 0; k < sizeof(sMpuGoals) / sizeof(sMpuGoals[0]); k++) if (sMpuGoals[k].game == game && sMpuGoals[k].id == id) return &sMpuGoals[k];
    return 0;
}
// The minigames that are over in the speedrun as soon as the person is out, as on Minigame Island and on the Coaster.
static int mpu_ends_early(int game, int id) {
    switch (game * 100 + id) {
        case 123: case 125: case 127: case 131: case 135: case 141: // Skateboard Scamper, Platform Peril, Mushroom Mix-Up, Bumper Balls, Bombs Away, Shy Guy Says
        case 138: case 146: case 156: // Slot Car Derby, Running of the Bulb, Hammer Drop
        case 237: case 243: case 244: case 246: case 248: // Lava Tile Isle, Abandon Ship, Platform Peril, Bumper Balls, Bombs Away
        case 214: // Hot Bob-omb (its next rounds: bomb_watch)
        case 251: case 252: case 254: // Hexagon Heat, Skateboard Scamper, Shy Guy Says
        case 253: case 255: case 271: // Slot Car Derby, Sneak 'n' Snore, Quicksand Cache
        // Coin Block Blitz, whose coins count half elsewhere, and Box Mountain Mayhem, which has half the boxes with coins (nobody is
        // out in them): their goals are Minigame Island's, and so is what they give.
        case 121: case 124:
            return 1;
    }
    return 0;
}
