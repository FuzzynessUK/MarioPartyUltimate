// Mario Party Ultimate's Minigame Mode with a table of its own (part of ultimate_menu.c): a tournament, on one PC or
// online, Free Play online, and Play All Minigames. Everything here goes by the players' pads and the game's own dice, so in a match every
// copy comes to the same pick and the same points; src/game/ultimate_tour.inl draws what mpu_tour_view is given.
//
// A round: someone picks a minigame of the pool (each in turn, the last round's loser or winner, or the dice), it is
// played (a duel twice, so that all four play), and it gives points: "1st only" one to the winner or the winning side;
// "placings" 3, 2, 1, 0, a winning side or a duel's winner 2. Players who tie get none. No minigame is played twice before
// all of the pool have been; two players level at the end play a duel for the first place.

s32 mpu_tour_get(s32* out);        // the table's words (below); 1 if there is one
void mpu_tour_view(const s32* v);  // what the screen shows
s32 mpu_online_seats(s32* com);
void mpu_speedrun_send(void); // its time goes to the online leaderboard
s32 mpu_tour_click(void); // the mouse on the page of a minigame lost: 1 to 3 a button pressed, 4 to 6 pointed at
void mpu_speedrun_computers(s32* chr, const s32* cpu); // other computers, in other clothes
u8 rand8(void);
static s32 lab_pilot(void);
extern s32 mpu_alone_won; // (ultimate_vm.c)
s32 mpu_dizzy_done(s32 look); // Dizzy Dinghies' goal reached since it was last asked with 0

#define TOUR_POOL_WORDS 6
#define TOUR_COLS 3
#define TOUR_ROWS 7
enum { TOUR_OFF, TOUR_PICK, TOUR_PLAY, TOUR_RESULT, TOUR_FINAL, TOUR_SECOND, TOUR_LOST, TOUR_TIE };
static struct {
    s32 state, mode;          // mode 1 Free Play, 2 a tournament, 4 Play All Minigames, 5 its speedrun (3 is Duel Mode, played elsewhere)
    s32 rounds, who, points;  // who picks: 0 each in turn, 1 the loser, 2 the winner, 3 the dice; points: 1 placings
    s32 hosts;                // whose pads are the host's (a bit a player): B ends Free Play
    s32 pool[TOUR_POOL_WORDS];
    s32 left[TOUR_POOL_WORDS]; // Play All's and a tournament's: the ones not played yet
    s32 decider;              // a tournament's last duel is on: for the first place
    s32 round, picker, cursor, timer, held, half, index;
    s32 course, boat;         // Dizzy Dinghies', as the picker has them
    s32 star;                 // the speedrun's last is the battle against the Millennium Star: 1 to come, 2 begun
    s32 tries;                // the speedrun's: one more each time it is begun again
    s32 score[4], gain[4], place[4];
    s32 chr[4], cpu[4];       // the minigame select's own, for afterwards
} sTour;

static const s32* tour_pool(void) { return sTour.mode == 2 ? sTour.left : sTour.pool; } // what can be picked now
static s32 tour_in_pool(s32 i) { return (tour_pool()[i >> 5] >> (i & 31)) & 1; }
static s32 tour_size(void) {
    s32 i, n = 0;
    for (i = 0; i < MPU_MINIGAME_COUNT; i++) n += tour_in_pool(i);
    return n;
}
static s32 tour_nth(s32 k) {
    s32 i;
    for (i = 0; i < MPU_MINIGAME_COUNT; i++) if (tour_in_pool(i) && k-- == 0) return i;
    return 0;
}
static s32 tour_dice(s32 n) { return n > 0 ? (s32)((u32)((rand8() << 8) | rand8()) % (u32)n) : 0; }

static void tour_show(void) {
    s32 v[29 + TOUR_POOL_WORDS], i;
    v[0] = sTour.state;
    v[1] = sTour.mode;
    v[2] = sTour.round;
    v[3] = sTour.rounds;
    v[4] = sTour.mode == 5 ? sTour.tries : sTour.picker;
    v[5] = sTour.cursor;
    v[6] = sTour.who;
    v[7] = sTour.points | sTour.course << 8 | sTour.boat << 12;
    for (i = 0; i < 4; i++) {
        v[8 + i] = sChr[i];
        v[12 + i] = sCpu[i];
        v[16 + i] = sTour.score[i];
        v[20 + i] = sTour.gain[i];
        v[24 + i] = sTour.place[i];
    }
    v[28] = sTour.index;
    for (i = 0; i < TOUR_POOL_WORDS; i++) v[29 + i] = tour_pool()[i];
    mpu_tour_view(v);
}

// The players' sides for the next minigame, drawn anew each round (group_of).
static void tour_draw_sides(void) {
    s32 i;
    for (i = 0; i < 4; i++) sSide[i] = i;
    for (i = 3; i > 0; i--) {
        s32 k = tour_dice(i + 1), t = sSide[i];
        sSide[i] = sSide[k];
        sSide[k] = t;
    }
}
// Play All Minigames: the next of those left, in no order, each once.
static s32 tour_all(void) { return sTour.mode >= 4; }
static s32 tour_draw_left(void) {
    s32 i, n = 0, k;
    for (i = 0; i < MPU_MINIGAME_COUNT; i++) n += (sTour.left[i >> 5] >> (i & 31)) & 1;
    k = tour_dice(n);
    for (i = 0; i < MPU_MINIGAME_COUNT; i++) {
        if (((sTour.left[i >> 5] >> (i & 31)) & 1) && k-- == 0) break;
    }
    if (i == MPU_MINIGAME_COUNT) {
        if (sTour.star != 1) return -1;
        sTour.star = 2;
        return MPU_STAR_BATTLE;
    }
    sTour.left[i >> 5] &= ~(1u << (i & 31));
    return i;
}
// One person among computers has every duel, and in the speedrun is the one alone in every 1 vs 3.
static void tour_person_first(void) {
    s32 i, k, people = 0, who = 0;
    for (i = 0; i < 4; i++) if (!sCpu[i]) people++, who = i;
    if (people != 1 || (sSide[who] < 2 && sTour.mode != 5)) return;
    for (k = 0; k < 4; k++) if (sSide[k] == 0) break;
    sSide[k] = sSide[who];
    sSide[who] = 0;
}
// (But in MP3's Boulder Ball and MP2's Quicksand Cache: there the speedrun's person is one of the three, as the user wants it.)
static void tour_with_the_three(void) {
    const s32 which = sMpuMinigames[sTour.index].game * 1000 + sMpuMinigames[sTour.index].id;
    s32 i, k;
    if (sTour.mode != 5 || (which != 3004 && which != 2071)) return;
    for (i = 0; i < 4; i++) if (!sCpu[i]) break;
    if (i == 4 || sSide[i] != 0) return;
    for (k = 0; k < 4; k++) if (sSide[k] == 1) break;
    sSide[k] = 0;
    sSide[i] = 1;
}
// (In MP1's Deep Sea Divers the speedrun's person is of the left team; who of it dives: run_seat, ultimate_vm.c.)
static void tour_diver(void) {
    s32 i, k;
    if (sTour.mode != 5 || sMpuMinigames[sTour.index].game != 1 || sMpuMinigames[sTour.index].id != 50) return;
    for (i = 0; i < 4; i++) if (!sCpu[i]) break;
    if (i == 4) return;
    for (k = 0; k < 4; k++) if (sSide[k] == 0) break;
    sSide[k] = sSide[i];
    sSide[i] = 0;
}
static s32 tour_person_out(void) { // a duel has been, and somebody was not in it
    s32 i;
    for (i = 0; i < 4; i++) if (!sCpu[i] && group_of(4, i) >= 2) return 1;
    return 0;
}
static void tour_next_picker(void) {
    s32 i, n = 0, pick, of[4];
    sTour.timer = 0;
    sTour.held = 1;
    if (sTour.mode == 1 || tour_all() || sTour.who == 3) {
        sTour.picker = -1;
        return;
    }
    if (sTour.who == 0) {
        sTour.picker = sTour.round <= 1 ? 0 : (sTour.picker + 1) & 3;
        return;
    }
    if (sTour.round > 1) {
        // The last round's winners, or its losers: place 0, or the last place there was (place -1: tied, or no result).
        s32 want = 0;
        if (sTour.who == 1) for (i = 0; i < 4; i++) if (sTour.place[i] > want) want = sTour.place[i];
        for (i = 0; i < 4; i++) if (sTour.place[i] == want) of[n++] = i;
        if (sTour.who == 1 && want == 0) n = 0;
    }
    if (n == 0) for (i = 0; i < 4; i++) of[n++] = i;
    pick = tour_dice(n);
    sTour.picker = of[pick];
}
// A tournament's minigame has been: not again before all the others have.
static void tour_used(s32 index) {
    s32 i;
    sTour.left[index >> 5] &= ~(1u << (index & 31));
    if (tour_size() == 0) for (i = 0; i < TOUR_POOL_WORDS; i++) sTour.left[i] = sTour.pool[i];
}
// Two players level in the first place, at the end of a tournament.
static s32 tour_level(void) {
    s32 i, best = -1000, n = 0;
    for (i = 0; i < 4; i++) if (sTour.score[i] > best) best = sTour.score[i];
    for (i = 0; i < 4; i++) n += sTour.score[i] == best;
    return n == 2;
}
// They play a duel for it: one of the pool's not played yet, else any of the pool's, else one of MP3's.
static void tour_decider(void) {
    s32 i, k, n = 0, from, best = -1000, at = 0, rest = 2;
    for (from = 0; from < 3 && n == 0; from++) {
        for (i = 0; i < MPU_MINIGAME_COUNT; i++) {
            const s32* of = from == 0 ? sTour.left : sTour.pool;
            if (sMpuMinigames[i].type == 4 && (from == 2 ? sMpuMinigames[i].game == 3 : (of[i >> 5] >> (i & 31)) & 1)) n++;
        }
        if (n == 0) continue;
        k = tour_dice(n);
        for (i = 0; i < MPU_MINIGAME_COUNT; i++) {
            const s32* of = from == 0 ? sTour.left : sTour.pool;
            if (sMpuMinigames[i].type == 4 && (from == 2 ? sMpuMinigames[i].game == 3 : (of[i >> 5] >> (i & 31)) & 1) && k-- == 0) break;
        }
        sTour.index = i;
    }
    for (i = 0; i < 4; i++) if (sTour.score[i] > best) best = sTour.score[i];
    for (i = 0; i < 4; i++) sSide[i] = sTour.score[i] == best ? at++ : rest++;
    for (i = 0; i < 4; i++) sTour.gain[i] = 0;
    sTour.half = 0;
    sTour.decider = 1;
    sTour.timer = 0;
    sTour.state = TOUR_TIE;
    mpu_lab_log(2, 6400 + sTour.round, sTour.index);
}
static void tour_to_pick(void) {
    s32 i;
    sTour.state = TOUR_PICK;
    for (i = 0; i < 4; i++) sTour.gain[i] = 0;
    if (sTour.cursor >= tour_size()) sTour.cursor = 0;
    if (tour_all()) sTour.index = tour_draw_left();
    if (sTour.mode == 5) mpu_speedrun_computers(sChr, sCpu); // (new ones for each minigame; Try Again keeps them)
}

// Nothing a speedrun set for its next minigame is any other mode's: as one starts, as one is left, and before each minigame.
void mpu_vm_next_clear(void);
static void run_clear(void) {
    mpu_vm_next_clear();
    sGoalCoins = sDizzyCourse = sDizzyBoat = 0;
}
static void start_tour(void) {
    s32 p[35], w[5 + TOUR_POOL_WORDS], i;
    if (!mpu_tour_get(w)) return;
    run_clear();
    mpu_ui_party(p);
    for (i = 0; i < 4; i++) {
        sTour.chr[i] = sChr[i];
        sTour.cpu[i] = sCpu[i];
        sChr[i] = p[2 + i];
        sCpu[i] = p[6 + i];
        sLevel[i] = w[0] == 5 ? (w[3] >> 8) & 0xFF : p[10 + i]; // (a speedrun's computers are all as chosen)
        sTour.score[i] = 0;
        sTour.place[i] = -1;
    }
    sTour.mode = w[0];
    sTour.rounds = w[1];
    sTour.who = w[2];
    sTour.points = w[3] & 0xFF;
    sTour.hosts = w[4];
    for (i = 0; i < TOUR_POOL_WORDS; i++) sTour.pool[i] = sTour.left[i] = w[5 + i];
    sTour.star = sTour.mode == 5 && (w[3] >> 16) & 1;
    if (tour_size() == 0 && !sTour.star) return;
    if (tour_all()) sTour.rounds = tour_size() + sTour.star;
    mpu_board = 0;
    sTour.round = 1;
    sTour.tries = 0;
    sTour.course = sTour.boat = 0;
    sTour.picker = 0;
    sTour.cursor = 0;
    sTour.index = -1;
    sTour.half = 0;
    sTour.decider = 0;
    mpu_lab_log(2, 6000 + sTour.mode, sTour.rounds);
    tour_next_picker();
    tour_to_pick();
}
static void tour_forget(void) {
    s32 i;
    if (sTour.state == TOUR_OFF) return;
    sTour.state = TOUR_OFF;
    run_clear();
    sTour.half = 0;
    for (i = 0; i < 4; i++) {
        sChr[i] = sTour.chr[i];
        sCpu[i] = sTour.cpu[i];
        sLevel[i] = 2;
        sSide[i] = i;
    }
    tour_show();
}

// What the minigame gave: `coins` each player's change, `order` a battle's places (or NULL).
static void tour_points(const s32* coins, const s32* order) {
    s32 type = sMpuMinigames[sTour.index].type, i, k, was[4];
    for (i = 0; i < 4; i++) {
        was[i] = sTour.place[i];
        sTour.gain[i] = 0;
        sTour.place[i] = -1;
    }
    if (type == 4) {
        s32 winner = -1, other = -1, ties = 0;
        for (i = 0; i < 4; i++) {
            if (group_of(4, i) >= 2) continue;
            if (GwPlayer[i].bonusCoin == 10) {
                ties += winner >= 0;
                winner = i;
            } else {
                other = i;
            }
        }
        if (winner >= 0 && other >= 0 && !ties) {
            sTour.gain[winner] = sTour.points ? 2 : 1;
            sTour.place[winner] = 0;
            sTour.place[other] = 1;
        }
        if (sTour.half == 1) { // the first duel's two keep theirs
            for (i = 0; i < 4; i++) {
                if (group_of(4, i) >= 2 && was[i] >= 0) {
                    sTour.place[i] = was[i];
                    sTour.gain[i] = was[i] == 0 ? (sTour.points ? 2 : 1) : 0;
                }
            }
        }
        for (i = 0; i < 4; i++) if (group_of(4, i) < 2) sTour.score[i] += sTour.gain[i];
        return;
    }
    if (type == 1 || type == 2) {
        s32 best[2];
        best[0] = best[1] = -1000;
        for (i = 0; i < 4; i++) {
            s32 g = group_of(type, i);
            if (coins[i] > best[g]) best[g] = coins[i];
        }
        if (best[0] != best[1]) {
            for (i = 0; i < 4; i++) {
                s32 won = best[group_of(type, i)] == (best[0] > best[1] ? best[0] : best[1]);
                sTour.place[i] = won ? 0 : 1;
                if (won) sTour.gain[i] = sTour.points ? 2 : 1;
            }
        }
    } else {
        for (i = 0; i < 4; i++) {
            s32 before = 0, same = 0;
            for (k = 0; k < 4; k++) {
                if (k == i) continue;
                if (order != NULL ? order[k] < order[i] : coins[k] > coins[i]) before++;
                if (order != NULL ? order[k] == order[i] : coins[k] == coins[i]) same++;
            }
            if (same == 3) continue; // a draw of all four
            sTour.place[i] = before;
            if (!same) sTour.gain[i] = sTour.points ? 3 - before : before == 0;
        }
    }
    for (i = 0; i < 4; i++) sTour.score[i] += sTour.gain[i];
}
extern s32 mpu_goal_got[4]; // (ultimate_vm.c)
void mpu_vm_long_rules(s32 on);
// Its goal was reached (ultimate_goals.h): the place is nothing then, but in a rope the person must not be who fell.
static s32 tour_goal(const MpuGoal* goal, const s32* coins, s32 me) {
    switch (goal->kind) {
        case GOAL_COINS: return coins[me] >= goal->need;
        case GOAL_JUMPS: return mpu_goal_got[me] >= goal->need && coins[me] > 0;
        case GOAL_NO_MISTAKE: return mpu_goal_got[me] == 0;
        case GOAL_LEFT: return MPU_START_COINS + coins[me] >= goal->need;
        default: return mpu_goal_got[me] >= goal->need;
    }
}
// The speedrun: the person won it. Places are tour_points'; of four with the same (place -1) all have won or none has.
static s32 tour_won(const s32* coins) {
    s32 type = sMpuMinigames[sTour.index].type, i, me = 0;
    const MpuGoal* goal = mpu_goal(sMpuMinigames[sTour.index].game, sMpuMinigames[sTour.index].id);
    for (i = 0; i < 4; i++) if (!sCpu[i]) me = i;
    if (goal != NULL) return tour_goal(goal, coins, me);
    if (type == 6 || type == 8) { // alone: it was finished, whatever coins there were
        if (sMpuMinigames[sTour.index].game != 3) return mpu_alone_won;
        if (sTour.index == MPU_STAR_BATTLE) return GwPlayer[me].bonusCoin >= 0; // (3 to 0 by how soon the star was beaten)
        return mpu_dizzy_done(1); // (Dizzy Dinghies: the goal was reached; Game Guy's: won, mpu_game_guy; Puzzle Party Pro: its points, mpu_puzzle_tick)
    }
    if (type == 1 || type == 2 || type == 3 || type == 4) return sTour.place[me] == 0;
    return coins[me] > 0 && sTour.place[me] <= 0;
}
static void tour_played(const s32* coins, const s32* order) {
    mpu_lab_log(2, 6100 + sTour.round, sTour.index);
    if (sTour.mode == 5 && sMpuMinigames[sTour.index].game == 3) mpu_lab_log(4, GwPlayer[GwSystem.current_player_index].bonusCoin, GwPlayer[GwSystem.current_player_index].gameCoin);
    sTour.timer = 0;
    if (sTour.mode == 1) {
        tour_next_picker();
        tour_to_pick();
        return;
    }
    tour_points(coins, order);
    if (sTour.decider) { // (nobody won it: another)
        if (tour_level()) tour_decider();
        else sTour.state = TOUR_FINAL;
        return;
    }
    if (sMpuMinigames[sTour.index].type == 4 && sTour.half == 0 && (!tour_all() || tour_person_out())) {
        sTour.state = TOUR_SECOND;
        return;
    }
    sTour.half = 0;
    if (sTour.mode == 2) tour_used(sTour.index);
    if (sTour.mode == 5 && !tour_won(coins)) { // lost: it again, or all of it again
        mpu_lab_log(2, 6300 + sTour.round, sTour.index);
        if (!lab_pilot()) { // (a test goes on to the next one)
        sTour.state = TOUR_LOST;
        sTour.cursor = 0;
        sTour.held = 1;
        return;
        }
    }
    if (sTour.mode == 5) { // the speedrun goes straight on
        if (sTour.round >= sTour.rounds) {
            sTour.state = TOUR_FINAL;
        } else {
            sTour.round++;
            tour_to_pick();
        }
        return;
    }
    sTour.state = TOUR_RESULT;
}
static void play(s32 index);
// The minigames whose computers are Medium in a Hard speedrun, as the user wants it.
static s32 tour_softer(s32 index) {
    switch (sMpuMinigames[index].game * 1000 + sMpuMinigames[index].id) {
        case 2018: case 2041: case 3012: return 1; // Move to the Music, Mecha-Marathon, Baby Bowser Broadside
    }
    return 0;
}
void HuAudSeqFadeOut(s16 speed);
static void tour_play(s32 index) {
    s32 i, level[4];
    sTour.index = index;
    tour_with_the_three();
    tour_diver();
    sTour.state = TOUR_PLAY;
    mpu_alone_won = 0;
    mpu_dizzy_done(0);
    for (i = 0; i < 4; i++) GwPlayer[i].bonusCoin = 0;
    tour_show();
    mpu_vm_long_rules(0);
    sGoalCoins = 0;
    if (sTour.mode == 5) {
        const s32 level = sLevel[0] < 0 || sLevel[0] > 2 ? 2 : sLevel[0];
        if (sMpuMinigames[index].game == 2 && sMpuMinigames[index].id == 57) {
            mpu_vm_drivers_course(sMpuDrivers[level][0], sMpuDrivers[level][1] * 30);
        }
        sDizzyCourse = sMpuDinghies[level][0]; // (its time: mpu_dizzy_finish)
        sDizzyBoat = 2;
        mpu_vm_long_rules(lab_pilot() != 3 && mpu_ends_early(sMpuMinigames[index].game, sMpuMinigames[index].id) ? 7 : 5); // (4: the speedrun itself, no challenge)
        sGoalCoins = sMpuMinigames[index].game == 1 && sMpuMinigames[index].id == 17 ? 20 : 0;
    }
    HuAudSeqFadeOut(30); // (as Free Play's: with the rules skipped the menu's song went on into the minigame)
    for (i = 0; i < 4; i++) {
        level[i] = sLevel[i];
        if (sTour.mode == 5 && sLevel[i] == 2 && tour_softer(index)) sLevel[i] = 1;
    }
    play(index);
    for (i = 0; i < 4; i++) sLevel[i] = level[i];
    if (sTour.mode == 5) mpu_lab_log(2, 6500 + GwPlayer[3].cpu_difficulty * 10 + sLevel[3], index);
    if (sTour.state == TOUR_PLAY && sPlaying < 0) { // it couldn't start
        if (tour_all()) { // (the next one, then)
            sTour.half = 0;
            sTour.timer = 0;
            tour_to_pick();
            return;
        }
        if (sTour.decider) {
            sTour.state = TOUR_FINAL;
            return;
        }
        sTour.state = TOUR_PICK;
        sTour.half = 0;
        sTour.timer = 0;
    }
}

// Buttons just pressed (repeating, for the cursor) by the people who may use them.
static u16 tour_pads(s32 mask, s32 repeating) {
    u16 got = 0;
    s32 i;
    for (i = 0; i < 4; i++) {
        if (((mask >> i) & 1) && !sCpu[i]) got |= repeating ? (u16)D_800D1244_main[i] : D_800D5558_main[i];
    }
    return got;
}
static s32 tour_who(s32 mask, u16 buttons) { // who pressed that
    s32 i;
    for (i = 0; i < 4; i++) if (((mask >> i) & 1) && !sCpu[i] && (D_800D5558_main[i] & buttons)) return i;
    return -1;
}
static u16 tour_stick(s32 mask) { // the sticks as the control pad, repeating
    u16 way = 0;
    s32 i;
    for (i = 0; i < 4; i++) {
        if (!((mask >> i) & 1) || sCpu[i]) continue;
        if (D_800D056A_main[i] > 40) way |= R_JPAD;
        if (D_800D056A_main[i] < -40) way |= L_JPAD;
        if (D_800D1382_main[i] > 40) way |= U_JPAD;
        if (D_800D1382_main[i] < -40) way |= D_JPAD;
    }
    if (way == 0) {
        sTour.held = 0;
        return 0;
    }
    sTour.held++;
    return sTour.held == 1 || (sTour.held > 12 && sTour.held % 4 == 0) ? way : 0;
}
static void tour_frame(void) {
    s32 n = tour_size(), i, people = 0;
    for (i = 0; i < 4; i++) people += !sCpu[i];
    sTour.timer++;
    switch (sTour.state) {
        case TOUR_PICK: {
            if (tour_all()) { // the next one is drawn: its name for a moment, but in the speedrun
                s32 wait = sTour.mode == 5 ? 0 : 75;
                if (sTour.index < 0) {
                    sTour.state = TOUR_FINAL;
                    sTour.timer = 0;
                    break;
                }
                if (sTour.timer > wait || (sTour.timer > 20 && (tour_pads(0xF, 0) & (A_BUTTON | START_BUTTON)))) {
                    tour_draw_sides();
                    tour_person_first();
                    tour_play(sTour.index);
                    return;
                }
                break;
            }
            s32 mask = sTour.picker < 0 ? 0xF : 1 << sTour.picker;
            if (sTour.mode == 2 && (sTour.picker < 0 || sCpu[sTour.picker])) {
                // The dice, or the computer: the cursor goes about, slower and slower.
                s32 step = sTour.timer < 30 ? 3 : sTour.timer < 55 ? 6 : 10;
                if (sTour.timer < 75) {
                    if (sTour.timer % step == 0) sTour.cursor = tour_dice(n);
                } else if (sTour.timer > 100) {
                    tour_draw_sides();
                    tour_play(tour_nth(sTour.cursor));
                    return;
                }
            } else {
                s32 was = sTour.cursor;
                u16 way = tour_pads(mask, 1) | tour_stick(mask), now = tour_pads(mask, 0);
                if (way & L_JPAD) sTour.cursor--;
                if (way & R_JPAD) sTour.cursor++;
                if (way & U_JPAD) sTour.cursor -= TOUR_COLS;
                if (way & D_JPAD) sTour.cursor += TOUR_COLS;
                if (way & (L_TRIG | U_CBUTTONS)) sTour.cursor -= TOUR_COLS * TOUR_ROWS;
                if (way & (R_TRIG | D_CBUTTONS)) sTour.cursor += TOUR_COLS * TOUR_ROWS;
                if (sTour.cursor < 0) sTour.cursor = was == 0 || (way & L_JPAD) ? n - 1 : 0;
                if (sTour.cursor >= n) sTour.cursor = was == n - 1 ? 0 : n - 1;
                if (is_dizzy(tour_nth(sTour.cursor))) { // its course and its boat
                    if (now & Z_TRIG) sTour.course = (sTour.course + 1) % 3;
                    if (now & R_CBUTTONS) sTour.boat = (sTour.boat + 1) % 3;
                    if (now & L_CBUTTONS) sTour.boat = (sTour.boat + 2) % 3;
                }
                if (sTour.timer > 10 && (now & A_BUTTON)) {
                    sOneWho = tour_who(mask, A_BUTTON);
                    sDizzyCourse = sTour.course;
                    sDizzyBoat = sTour.boat;
                    tour_draw_sides();
                    tour_play(tour_nth(sTour.cursor));
                    return;
                }
                if (sTour.mode == 1 && sTour.timer > 10 && (tour_pads(sTour.hosts, 0) & B_BUTTON)) {
                    tour_forget();
                    sScreen = 0;
                    return;
                }
            }
            break;
        }
        case TOUR_LOST: { // the speedrun's: Try Again (the same sides), Start Over, or the main menu
            s32 mouse = mpu_tour_click();
            u16 way = tour_pads(0xF, 1) | tour_stick(0xF);
            if (way & (L_JPAD | U_JPAD)) sTour.cursor = (sTour.cursor + 2) % 3;
            else if (way & (R_JPAD | D_JPAD)) sTour.cursor = (sTour.cursor + 1) % 3;
            if (mouse > 0) sTour.cursor = (mouse - 1) % 3;
            if (!(mouse >= 1 && mouse <= 3) && (sTour.timer <= 20 || !(tour_pads(0xF, 0) & (A_BUTTON | START_BUTTON)))) break;
            sTour.timer = 0;
            if (sTour.cursor == 0) {
                tour_play(sTour.index);
                return;
            }
            if (sTour.cursor == 2) {
                tour_forget();
                sScreen = 0;
                return;
            }
            for (i = 0; i < TOUR_POOL_WORDS; i++) sTour.left[i] = sTour.pool[i];
            for (i = 0; i < 4; i++) sTour.score[i] = 0;
            sTour.star = sTour.star != 0;
            sTour.tries++;
            sTour.round = 1;
            sTour.cursor = 0;
            tour_to_pick();
            break;
        }
        case TOUR_SECOND: // the other two's duel
            if (sTour.timer > 60) {
                sTour.half = 1;
                tour_play(sTour.index);
                return;
            }
            break;
        case TOUR_TIE: // the duel for the first place
            if (sTour.timer > 150 || (sTour.timer > 30 && (tour_pads(0xF, 0) & (A_BUTTON | START_BUTTON)))) {
                tour_play(sTour.index);
                return;
            }
            break;
        case TOUR_RESULT:
        case TOUR_FINAL: {
            if (sTour.mode == 5 && sTour.state == TOUR_FINAL) { // the leaderboard, or the menu (what is chosen is followed there: tour::ending)
                s32 mouse = mpu_tour_click();
                u16 way = tour_pads(0xF, 1) | tour_stick(0xF);
                if (sTour.timer == 1) sTour.cursor = 0, mouse = 0;
                if (way & (L_JPAD | U_JPAD | R_JPAD | D_JPAD)) sTour.cursor ^= 1;
                if (mouse > 0) sTour.cursor = (mouse - 1) % 3 & 1;
                if (mouse >= 1 && mouse <= 2 && sTour.timer > 10) {
                    mpu_lab_log(2, 6200, sTour.round);
                    tour_show();
                    tour_forget();
                    sScreen = 0;
                    return;
                }
            }
            if (sTour.mode == 5 && sTour.state == TOUR_FINAL && sTour.timer > 30 && (tour_pads(0xF, 0) & B_BUTTON)) mpu_speedrun_send();
            s32 wait = tour_all() && sTour.state == TOUR_RESULT ? 90 : people ? (tour_all() ? 0x7FFFFFF : 900) : 90;
            if (sTour.timer > wait || (sTour.timer > 30 && (tour_pads(0xF, 0) & (A_BUTTON | START_BUTTON)))) {
                sTour.timer = 0;
                if (sTour.state == TOUR_FINAL) {
                    mpu_lab_log(2, 6200, sTour.round);
                    tour_forget();
                    sScreen = 0;
                    return;
                }
                if (sTour.round >= sTour.rounds) {
                    if (sTour.mode == 2 && tour_level()) tour_decider();
                    else sTour.state = TOUR_FINAL;
                } else {
                    sTour.round++;
                    tour_next_picker();
                    tour_to_pick();
                }
            }
            break;
        }
    }
    tour_show();
}
