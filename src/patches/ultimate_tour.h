// Mario Party Ultimate's Minigame Mode with a table of its own (part of ultimate_menu.c): a tournament, on one PC or
// online, and Free Play online. Everything here goes by the players' pads and the game's own dice, so in a match every
// copy comes to the same pick and the same points; src/game/ultimate_tour.inl draws what mpu_tour_view is given.
//
// A round: someone picks a minigame of the pool (each in turn, the last round's loser or winner, or the dice), it is
// played (a duel twice, so that all four play), and it gives points: "1st only" one to the winner or the winning side;
// "placings" 3, 2, 1, 0, a winning side or a duel's winner 2. Players who tie get none.

s32 mpu_tour_get(s32* out);        // the table's words (below); 1 if there is one
void mpu_tour_view(const s32* v);  // what the screen shows
s32 mpu_online_seats(s32* com);
u8 rand8(void);

#define TOUR_POOL_WORDS 6
#define TOUR_COLS 3
#define TOUR_ROWS 7
enum { TOUR_OFF, TOUR_PICK, TOUR_PLAY, TOUR_RESULT, TOUR_FINAL, TOUR_SECOND };
static struct {
    s32 state, mode;          // mode 1 Free Play, 2 a tournament
    s32 rounds, who, points;  // who picks: 0 each in turn, 1 the loser, 2 the winner, 3 the dice; points: 1 placings
    s32 hosts;                // whose pads are the host's (a bit a player): B ends Free Play
    s32 pool[TOUR_POOL_WORDS];
    s32 round, picker, cursor, timer, held, half, index;
    s32 score[4], gain[4], place[4];
    s32 chr[4], cpu[4];       // the minigame select's own, for afterwards
} sTour;

static s32 tour_in_pool(s32 i) { return (sTour.pool[i >> 5] >> (i & 31)) & 1; }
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
    s32 v[29], i;
    v[0] = sTour.state;
    v[1] = sTour.mode;
    v[2] = sTour.round;
    v[3] = sTour.rounds;
    v[4] = sTour.picker;
    v[5] = sTour.cursor;
    v[6] = sTour.who;
    v[7] = sTour.points;
    for (i = 0; i < 4; i++) {
        v[8 + i] = sChr[i];
        v[12 + i] = sCpu[i];
        v[16 + i] = sTour.score[i];
        v[20 + i] = sTour.gain[i];
        v[24 + i] = sTour.place[i];
    }
    v[28] = sTour.index;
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
static void tour_next_picker(void) {
    s32 i, n = 0, pick, of[4];
    sTour.timer = 0;
    sTour.held = 1;
    if (sTour.mode == 1 || sTour.who == 3) {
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
static void tour_to_pick(void) {
    s32 i;
    sTour.state = TOUR_PICK;
    for (i = 0; i < 4; i++) sTour.gain[i] = 0;
    if (sTour.cursor >= tour_size()) sTour.cursor = 0;
}

static void start_tour(void) {
    s32 p[35], w[5 + TOUR_POOL_WORDS], i;
    if (!mpu_tour_get(w)) return;
    mpu_ui_party(p);
    for (i = 0; i < 4; i++) {
        sTour.chr[i] = sChr[i];
        sTour.cpu[i] = sCpu[i];
        sChr[i] = p[2 + i];
        sCpu[i] = p[6 + i];
        sLevel[i] = p[10 + i];
        sTour.score[i] = 0;
        sTour.place[i] = -1;
    }
    sTour.mode = w[0];
    sTour.rounds = w[1];
    sTour.who = w[2];
    sTour.points = w[3];
    sTour.hosts = w[4];
    for (i = 0; i < TOUR_POOL_WORDS; i++) sTour.pool[i] = w[5 + i];
    if (tour_size() == 0) return;
    mpu_board = 0;
    sTour.round = 1;
    sTour.picker = 0;
    sTour.cursor = 0;
    sTour.index = -1;
    sTour.half = 0;
    mpu_lab_log(2, 6000 + sTour.mode, sTour.rounds);
    tour_next_picker();
    tour_to_pick();
}
static void tour_forget(void) {
    s32 i;
    if (sTour.state == TOUR_OFF) return;
    sTour.state = TOUR_OFF;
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
static void tour_played(const s32* coins, const s32* order) {
    mpu_lab_log(2, 6100 + sTour.round, sTour.index);
    sTour.timer = 0;
    if (sTour.mode == 1) {
        tour_next_picker();
        tour_to_pick();
        return;
    }
    tour_points(coins, order);
    if (sMpuMinigames[sTour.index].type == 4 && sTour.half == 0) {
        sTour.state = TOUR_SECOND;
        return;
    }
    sTour.half = 0;
    sTour.state = TOUR_RESULT;
}
static void play(s32 index);
static void tour_play(s32 index) {
    s32 i;
    sTour.index = index;
    sTour.state = TOUR_PLAY;
    for (i = 0; i < 4; i++) GwPlayer[i].bonusCoin = 0;
    tour_show();
    play(index);
    if (sTour.state == TOUR_PLAY && sPlaying < 0) { // it couldn't start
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
                if (sTour.timer > 10 && (now & A_BUTTON)) {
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
        case TOUR_SECOND: // the other two's duel
            if (sTour.timer > 60) {
                sTour.half = 1;
                tour_play(sTour.index);
                return;
            }
            break;
        case TOUR_RESULT:
        case TOUR_FINAL: {
            s32 wait = people ? 900 : 90;
            if (sTour.timer > wait || (sTour.timer > 30 && (tour_pads(0xF, 0) & (A_BUTTON | START_BUTTON)))) {
                sTour.timer = 0;
                if (sTour.state == TOUR_FINAL) {
                    mpu_lab_log(2, 6200, sTour.round);
                    tour_forget();
                    sScreen = 0;
                    return;
                }
                if (sTour.round >= sTour.rounds) {
                    sTour.state = TOUR_FINAL;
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
