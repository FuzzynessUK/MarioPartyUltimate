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
    { 1, 29, GOAL_COINS, 15, "Get 15 coins" },                // Grab Bag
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
static const MpuGoal* mpu_goal(int game, int id) {
    unsigned k;
    for (k = 0; k < sizeof(sMpuGoals) / sizeof(sMpuGoals[0]); k++) if (sMpuGoals[k].game == game && sMpuGoals[k].id == id) return &sMpuGoals[k];
    return 0;
}
