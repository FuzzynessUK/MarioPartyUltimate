#include "patches.h"
#include "game/gamework_data.h"
#include "pad.h"

// Mario Party Ultimate's minigame mode, first version: every minigame of Mario Party 3, 2 and 1 in one list
// (MP1's that MP2 remade only as MP2's),
// played with the four players set up here.
//
// It opens in place of the boot logos, as Mario Party Ultimate's first menu: MINIGAMES (this list) or MARIO PARTY 3,
// which goes on to the game's own logos, title and menus (party, story, duel). --ultimate-menu (mpu_menu_on) opens
// the list straight away, for tests. It draws with the game's debug
// text (printfunc.c's print8: 8x8 letters, ASCII 32-95, the queue the game clears every frame), so it is plain.
//
// An MP3 minigame plays as a board plays one: GwSystem.minigame_index and the players' groups set, then the inst
// overlay (its rules, then the minigame and its results), which returns here. An MP2 or MP1 one plays on that game's own
// engine through src/game/ultimate_handoff.cpp (mpu_foreign_minigame), Waluigi and Daisy played in MP2 with their MP3 models
// on Luigi's and Peach's skeletons, and as Luigi and Peach in MP1 for now.
//
// Controls: up/down choose (C-up/C-down a page), L/R the list (all, MP3, MP2, MP1), A play, Z the players: there up/down
// a player, left/right the character, A person or computer, Z or B back to the list.

#include "ultimate_minigames.h"
#include "ultimate_goals.h"
ROLLBACK_STATE_BEGIN // (what this file keeps is the game's state)

// What each player holds as a minigame starts (it is played as on a board, where a minigame can take coins): the
// result shown is the change. The helpers (engines/mp2, engines/mp1) start their players with the same.
#define MPU_START_COINS 10

s32 mpu_menu_on(void);
s32 mpu_foreign_minigame(s32 game, s32* request, s32* result);
extern s32 fontcolor;
extern u16 D_800D5558_main[];
void func_80105AAC_ovl_boot(void);
void func_80105ACC_ovl_boot(void);
extern OvlEntrypoint D_80105EE0_ovl_boot[];

#define OVL_INST 0x70
#define ROWS 15

static const char* sChrName[8] = { "MARIO", "LUIGI", "PEACH", "YOSHI", "WARIO", "DK", "WALUIGI", "DAISY" };
static const char* sTypeName[9] = { "4P", "1V3", "2V2", "BTL", "DUEL", "ITEM", "GG", "4P", "1P" };

static s32 sInit;
static s32 sScreen = -1;  // 0 the first menu, 1 the minigame list (-1: not chosen yet)
static s32 sMain;        // the first menu's choice
static s32 sOriginal;    // MARIO PARTY 3 chosen: the boot overlay plays its logos from here on
#define OVL_BOOT 0x58 // ovl_table.h counts from 0 (selmenu2)
static s32 sCursor;      // index into the filtered list
static s32 sTop;
static s32 sFilter;      // 0 all, 1 MP3, 2 MP2, 3 MP1
static s32 sFocus;       // 0 list, 1 players
static s32 sPlayer;
static s32 sChr[4] = { 0, 1, 2, 3 };
static s32 sCpu[4] = { 0, 1, 1, 1 };
static s32 sSide[4] = { 0, 1, 2, 3 }; // the players in the order their sides go by (a tournament draws it)
static s32 sLevel[4] = { 2, 2, 2, 2 };
static s32 sPlaying = -1; // the minigame (index into sMpuMinigames) being played
static char sLast[48];

static s32 filtered(s32* out) {
    s32 i, n = 0;
    for (i = 0; i < MPU_MINIGAME_COUNT; i++) {
        if (sFilter == 1 && sMpuMinigames[i].game != 3) continue;
        if (sFilter == 2 && sMpuMinigames[i].game != 2) continue;
        if (sFilter == 3 && sMpuMinigames[i].game != 1) continue;
        if (out != NULL) out[n] = i;
        n++;
    }
    return n;
}

static void put(s32 x, s32 y, s32 color, const char* s) {
    fontcolor = color;
    print8(x * 8, y * 8, (char*)s);
}

static void put_int(char* dst, s32 v) {
    char tmp[12];
    s32 n = 0, i = 0;
    if (v < 0) { *dst++ = '-'; v = -v; }
    do { tmp[n++] = '0' + v % 10; v /= 10; } while (v > 0);
    while (n > 0) dst[i++] = tmp[--n];
    dst[i] = 0;
}

static s32 str_len(const char* s) {
    s32 n = 0;
    while (s[n]) n++;
    return n;
}

static void str_cat(char* dst, const char* src) {
    while (*dst) dst++;
    while (*src) *dst++ = *src++;
    *dst = 0;
}

// The players' groups for a minigame of this type, as a board gives them: 1v3 the first alone, 2v2 two and two.
static s32 tour_on(void);
static s32 tour_half(void);
static s32 tour_alone(void); // the speedrun is on
static s32 group_of(s32 type, s32 player) {
    s32 at = sSide[player];
    switch (type) {
        case 1: return at == 0 ? 0 : 1;
        case 2: return at < 2 ? 0 : 1;
        case 4:
            if (!tour_on()) return player;
            at = (at + 2 * tour_half()) & 3; // a tournament's duel: these two, then the other two
            return at < 2 ? at : 2;
        default: return player;
    }
}

static void describe_result(const s32* coins) {
    s32 i, best = 0;
    char num[12];
    for (i = 1; i < 4; i++) {
        if (coins[i] > coins[best]) best = i;
    }
    sLast[0] = 0;
    if (coins[best] <= 0) {
        str_cat(sLast, "NO COINS WON");
        return;
    }
    str_cat(sLast, sChrName[sChr[best]]);
    str_cat(sLast, " WON ");
    put_int(num, coins[best]);
    str_cat(sLast, num);
    str_cat(sLast, " COINS");
}

// MP3's results screen for a minigame of another game: its type made MP3's (the list's 0 4P, 1 1v3, 2 2v2, 3 battle,
// 4 duel, 5 item, 6 Game Guy, 7 4P, 8 one player; MP3's table: 0 4P, 1 1v3, 2 2v2, 3 battle, ...), the
// minigame number an MP3 minigame of that type (mgresultboard lays its screen out by D_800A6D44_main[minigame - 1]'s
// type), and each player's coins the change the helper played (a minigame only gives or takes coins).
#define OVL_MGRESULTBOARD 0x71
#define OVL_MGRESULTBATTLE 0x74
static s32 sForeign;          // the minigame playing was another game's: 1 its coins are these, 2 a battle (coins from the pot)
static s32 sForeignCoins[4];
s32 mpu_lab_get(s32* out);
void mpu_lab_log(s32 what, s32 a, s32 b);

static s32 mp3_stand_in_minigame(s32 type) {
    switch (type) {
        case 1: return 1;    // Hand, Line and Sinker, 1v3
        case 2: return 11;   // Eatsa Pizza, 2v2
        case 3: return 26;   // Locked Out, battle
        case 4: return 49;   // Vine With Me, duel
        case 5: return 59;   // Winner's Wheel, item
        default: return 21;  // Treadmill Grill, 4P (one-player and Game Guy minigames too: every player's change shown)
    }
}

static s32 sShowGoes; // the results come in place of the scene that is on (a minigame on this engine, over)
static void show(s32 overlay, u16 stat) {
    if (sShowGoes) omOvlGotoEx(overlay, 0, stat);
    else omOvlCallEx(overlay, 0, stat);
    sShowGoes = 0;
}
static void show_mp3_results(s32 type, const s32* coins) {
    s32 i;
    for (i = 0; i < 4; i++) {
        GwPlayer[i].chr = sChr[i];
        GwPlayer[i].pad = i;
        GwPlayer[i].group = group_of(type, i);
        GwPlayer[i].stat = sCpu[i] ? (GwPlayer[i].stat | PLAYER_IS_CPU) : (GwPlayer[i].stat & ~PLAYER_IS_CPU);
        GwPlayer[i].coin = MPU_START_COINS;
        GwPlayer[i].gameCoin = coins[i];
        GwPlayer[i].bonusCoin = 0;
        sForeignCoins[i] = coins[i];
    }
    sForeign = 1;
    GwSystem.minigame_index = mp3_stand_in_minigame(type);
    GwSystem.current_player_index = 0;
    mpu_lab_log(2, type, GwSystem.minigame_index);
    show(type == 3 ? OVL_MGRESULTBATTLE : OVL_MGRESULTBOARD, 0x192);
}

// A battle of another game: MP3's battle screen splits the pot (checkCoin, what each put in, taken from coin before it)
// by the placings (bonusCoin: 0 first .. 3 last, every one 3 = a draw, all paid back) and lists the players by group.
#define MPU_BATTLE_STAKE 10
extern s16 D_800CC698_main;
static void show_mp3_battle_results(const s32* placing) {
    s32 i;
    for (i = 0; i < 4; i++) {
        GwPlayer[i].chr = sChr[i];
        GwPlayer[i].pad = i;
        GwPlayer[i].group = i;
        GwPlayer[i].stat = sCpu[i] ? (GwPlayer[i].stat | PLAYER_IS_CPU) : (GwPlayer[i].stat & ~PLAYER_IS_CPU);
        GwPlayer[i].coin = MPU_START_COINS - MPU_BATTLE_STAKE;
        GwPlayer[i].checkCoin = MPU_BATTLE_STAKE;
        GwPlayer[i].gameCoin = 0;
        GwPlayer[i].bonusCoin = placing[i];
    }
    D_800CC698_main = MPU_BATTLE_STAKE * 4; // the pot (the board's battle event sets it), split by the placings
    sForeign = 2;
    GwSystem.minigame_index = mp3_stand_in_minigame(3);
    GwSystem.current_player_index = 0;
    mpu_lab_log(2, 3, GwSystem.minigame_index);
    show(OVL_MGRESULTBATTLE, 0x12); // not 0x192: with 0x180 (minigame mode?) it returns at once
}

static void tour_played(const s32* coins, const s32* order);
static s32 sBattleOrder[4]; // an MP1 or MP2 battle's places
static s32 free_play(void); // a minigame of Free Play is on: the minigames' menu's, or a room's
// The menu's line of how the last one went: a battle, whose pot nobody split, says who came first.
static void describe_played(s32 index, const s32* coins) {
    s32 i, first = -1;
    if (sMpuMinigames[index].type != 3) {
        describe_result(coins);
        return;
    }
    for (i = 0; i < 4; i++) {
        if ((sMpuMinigames[index].game != 3 ? sBattleOrder[i] : GwPlayer[i].bonusCoin) != 0) continue;
        if (first >= 0) {
            sLast[0] = 0;
            return;
        }
        first = i;
    }
    sLast[0] = 0;
    if (first < 0) return;
    str_cat(sLast, sChrName[sChr[first]]);
    str_cat(sLast, " WON");
}
#include "ultimate_mp2_overlays.h"
#include "ultimate_mp1_overlays.h"
// MP1's and MP2's minigames on this engine (ultimate_vm.c).
void mpu_vm_lone(s32 on);
s32 mpu_vm_games(void);
void mpu_vm_minigame(s32 game, s32 overlay, s32 id, s32 rules);
void mpu_vm_drivers_course(s32 track, s32 in); // (Driver's Ed's course, for the next one, and the time to drive it in)
void mpu_vm_items(s32 out); // (the ones its item minigames leave out)
static s32 sMiniType;
static s32 sVmFor; // for whom it is played: 0 the minigames' menu, else a board: 1 a minigame, 2 an item minigame, 3 a duel
static s32 sVmCoins[4], sVmPlayer, sVmGroups[4];
static void vm_board_done(s32 how, const s32* coins, const s32* bonus);
void mpu_vm_mini_done(s32 how, const s32* coins, const s32* bonus) {
    s32 i, c[4];
    if (sVmFor != 0) {
        vm_board_done(how, coins, bonus);
        return;
    }
    for (i = 0; i < 4; i++) c[i] = GwPlayer[i].coin + coins[i] + (how || sMiniType == 4 ? 0 : bonus[i]) - MPU_START_COINS;
    if (free_play() || (sMiniType == 4 && tour_on())) { // (no results of MP3's for a duel: the tournament's own)
        omOvlHisData* h = &omovlhis[--omovlhisidx];
        for (i = 0; i < 4; i++) {
            if (sMiniType == 3) sBattleOrder[i] = bonus[i];
            sForeignCoins[i] = c[i];
            GwPlayer[i].bonusCoin = group_of(4, i) < 2 && bonus[i] == 0 ? 10 : 0;
        }
        sForeign = 1;
        omOvlGotoEx(h->overlayID, h->event, h->stat);
        return;
    }
    sShowGoes = 1;
    if (sMiniType == 3) {
        for (i = 0; i < 4; i++) sBattleOrder[i] = bonus[i];
        show_mp3_battle_results(bonus);
        return;
    }
    show_mp3_results(sMiniType, c);
}
// The battle against the Millennium Star (Story Mode's last): MPU_STAR_BATTLE. It is fought by the first player of group 0,
// whose bonusCoin it makes 3 to 0 by how soon the star was beaten, or -1. Won, it is ten coins, as any minigame.
#define OVL_STARDUST 0x41
#define OVL_MGRESULTGUY 0x72 // Game Guy's: the coins that come, or the hammer
extern s32 omovl;
static s32 sStarFor; // it is on: 1 from the menus, 2 from a board
static void star_begins(s32 from) {
    s32 i;
    for (i = 0; i < 4; i++) {
        GwPlayer[i].group = i != GwSystem.current_player_index;
        GwPlayer[i].gameCoin = GwPlayer[i].bonusCoin = 0;
    }
    GwPlayer[GwSystem.current_player_index].bonusCoin = -1;
    sStarFor = from;
}
static void star_over(void) {
    s32 i, won = GwPlayer[GwSystem.current_player_index].bonusCoin >= 0;
    if (sStarFor == 2) for (i = 0; i < 4; i++) GwPlayer[i].group = i;
    sStarFor = 0;
    mpu_lab_log(2, 6700, won);
    if (tour_on()) return; // (tour_won asks for itself)
    GwPlayer[GwSystem.current_player_index].bonusCoin = 0;
    GwPlayer[GwSystem.current_player_index].gameCoin = won ? 10 : 0;
}
// Free Play has no results screen (asked for): MP3's own instructions put it in the place a minigame returns to.
// Nor has the speedrun Game Guy's.
RECOMP_PATCH s32 omOvlReturnEx(s16 level) {
    if (sStarFor != 0 && omovl == OVL_STARDUST) star_over();
    omovlhisidx -= level;
    if (omovlhisidx > 0 && ((free_play() &&
        (omovlhis[omovlhisidx].overlayID == OVL_MGRESULTBOARD || omovlhis[omovlhisidx].overlayID == OVL_MGRESULTBATTLE)) ||
        (tour_alone() && omovlhis[omovlhisidx].overlayID == OVL_MGRESULTGUY))) {
        omovlhisidx--;
    }
    if (omovlhisidx < 0) {
        omovlhisidx = 0;
        omOvlGotoEx(omovlhis[0].overlayID, omovlhis[0].event, omovlhis[0].stat);
        return 0;
    }
    omOvlGotoEx(omovlhis[omovlhisidx].overlayID, omovlhis[omovlhisidx].event, omovlhis[omovlhisidx].stat);
    return 1;
}
s32 mpu_ui_skip_rules(void); // the minigames' pages: Skip Instructions (in a match, the host's)
static s32 lab_pilot(void) { // tests: a computer plays for the person too
    s32 lab[20];
    return mpu_lab_get(lab) ? lab[19] : 0; // (2: nobody plays for them, and what is lost doesn't stop the run; 3: nor does it end early)
}
// A minigame of one player is whose turn it is on a board; from the menus theirs who picked it, else the first person's.
static s32 sOneWho = -1, sDizzyCourse, sDizzyBoat; // (Dizzy Dinghies' three courses and three boats, from 0)
static s32 is_puzzle_pro(s32 index) { return sMpuMinigames[index].game == 3 && sMpuMinigames[index].id == 72; }
static s32 is_dizzy(s32 index) { return sMpuMinigames[index].game == 3 && sMpuMinigames[index].id == 71; }
static s32 one_player(const MpuMinigame* mg) {
    s32 i, who = sOneWho;
    sOneWho = -1;
    if (mg->type != 5 && mg->type != 6 && mg->type != 8) return 0;
    if (who >= 0 && !sCpu[who]) return who;
    for (i = 0; i < 4; i++) if (!sCpu[i]) return i;
    return 0;
}
static s32 sGoalCoins; // Bash 'n' Cash in the speedrun: twenty to begin with, as on Minigame Island
static void play(s32 index) {
    const MpuMinigame* mg = &sMpuMinigames[index];
    const s32 skip = mpu_ui_skip_rules();
    s32 i;

    if (mg->game != 3 && mpu_vm_games()) {
        for (i = 0; i < 4; i++) {
            GwPlayer[i].chr = sChr[i];
            GwPlayer[i].pad = i;
            GwPlayer[i].group = group_of(mg->type, i);
            GwPlayer[i].cpu_difficulty = sLevel[i];
            GwPlayer[i].stat = sCpu[i] || lab_pilot() == 1 ? (GwPlayer[i].stat | PLAYER_IS_CPU) : (GwPlayer[i].stat & ~PLAYER_IS_CPU);
            GwPlayer[i].gameCoin = GwPlayer[i].bonusCoin = GwPlayer[i].checkCoin = 0;
            GwPlayer[i].coin = sGoalCoins ? sGoalCoins : MPU_START_COINS;
        }
        sGoalCoins = 0;
        sPlaying = index;
        sMiniType = mg->type;
        GwSystem.current_player_index = one_player(mg);
        _ClearFlag(0xC);
        sVmFor = 0;
        mpu_vm_lone(0);
        D_800CC698_main = mg->type == 3 ? MPU_BATTLE_STAKE * 4 : 0; // (what its rules tell)
        mpu_vm_items(0);
        mpu_vm_minigame(mg->game, mg->game == 1 ? mp1_overlay(mg->id) : mp2_overlay(mg->id), mg->id, skip || mg->type == 9 ? -1 : 1); // (9: MP1 has no rules for them)
        omOvlCallEx(0x48, 5, 0x192);
        return;
    }
    if (mg->game != 3) {
        s32 req[26];
        s32 res[9];
        for (i = 0; i < 4; i++) {
            s32 c = sChr[i];
            // Both helpers play Waluigi and Daisy themselves (on Luigi's and Peach's skeletons, whose motions their
            // models share).
            req[1 + i] = c;
            req[5 + i] = sCpu[i];
            req[9 + i] = sLevel[i];
            req[13 + i] = group_of(mg->type, i);
        }
        req[0] = mg->id;
        for (i = 0; i < 4; i++) {
            req[17 + i] = MPU_START_COINS;
            req[21 + i] = 0;
        }
        req[25] = 0;
        if (mpu_foreign_minigame(mg->game, req, res)) {
            mpu_lab_log(3, res[0], res[1]);
            sPlaying = index;
            if (free_play() && !tour_on()) {
                if (mg->type == 3) for (i = 0; i < 4; i++) sBattleOrder[i] = res[5 + i];
                describe_played(index, &res[1]);
                sPlaying = -1;
                return;
            }
            if (tour_on() && (mg->type == 4 || free_play())) { // (no results of MP3's for a duel: the tournament's own)
                sPlaying = -1;
                for (i = 0; i < 4; i++) GwPlayer[i].bonusCoin = group_of(4, i) < 2 && res[5 + i] == 0 ? 10 : 0;
                tour_played(&res[1], NULL);
                return;
            }
            if (mg->type == 3) {
                for (i = 0; i < 4; i++) sBattleOrder[i] = res[5 + i];
                show_mp3_battle_results(&res[5]);
                return;
            }
            show_mp3_results(mg->type, &res[1]);
        } else {
            sLast[0] = 0;
            str_cat(sLast, mg->game == 2 ? "MARIO PARTY 2 COULDN'T START" : "MARIO PARTY 1 COULDN'T START");
        }
        return;
    }

    for (i = 0; i < 4; i++) {
        GwPlayer[i].chr = sChr[i];
        GwPlayer[i].pad = i;
        GwPlayer[i].group = group_of(mg->type, i);
        GwPlayer[i].cpu_difficulty = sLevel[i];
        GwPlayer[i].stat = sCpu[i] || lab_pilot() == 1 ? (GwPlayer[i].stat | PLAYER_IS_CPU) : (GwPlayer[i].stat & ~PLAYER_IS_CPU);
        GwPlayer[i].gameCoin = GwPlayer[i].bonusCoin = 0;
        GwPlayer[i].coin = MPU_START_COINS; // coins to lose or bet (Bash 'n' Cash, battles); the result is the change
        GwPlayer[i].checkCoin = 0;
        if (mg->type == 3) {
            // A battle: each puts its stake into the pot, as the board's battle event does; the battle screen splits it.
            GwPlayer[i].coin -= MPU_BATTLE_STAKE;
            GwPlayer[i].checkCoin = MPU_BATTLE_STAKE;
        }
    }
    if (mg->type == 3) {
        D_800CC698_main = MPU_BATTLE_STAKE * 4;
        sForeign = 2; // coins from coin alone afterwards (the battle screen adds its share into coin)
    }
    sPlaying = index;
    GwSystem.minigame_index = mg->id;
    GwSystem.current_player_index = one_player(mg);
    if (tour_alone() && mg->type == 6 && !is_dizzy(index)) GwPlayer[GwSystem.current_player_index].gameCoin = 1; // (Game Guy's: a coin to play for)
    if (index == MPU_STAR_BATTLE) star_begins(1);
    {
        s32 lab[20];
        const s32 test = mpu_lab_get(lab) ? (u32)lab[17] >> 30 : 0;
        *(u8*)0x800CE20A = is_puzzle_pro(index) ? 2 : !is_dizzy(index) ? 0 : test ? test : sDizzyCourse; // (its rules' page is the course's too)
        *(s16*)0x800CB894 = !is_dizzy(index) ? 0 : test ? test : sDizzyBoat;
        sDizzyCourse = sDizzyBoat = 0;
    }
    _ClearFlag(0xC);
    GwSystem.show_minigame_explanations = skip;
    if (index == MPU_STAR_BATTLE) omOvlCallEx(OVL_STARDUST, 0, 0x14); // (it has no rules' page: that one would call itself for ever)
    else omOvlCallEx(OVL_INST, 0, 0x192);
}

extern s32 mpu_board;                 // ultimate_boards.c: 1..6 plays that MP2 board in Chilly Waters' place, 7..14 MP1's
const char* mpu_board_name(s32 board);
s32 mpu_mp1_bg_present(void);
void mpu_ui_open(s32 screen);
s32 mpu_ui_poll(void);
void mpu_ui_players(s32* io, s32 set);
void mpu_ui_status(const char* text);
static s32 sUiOpen;           // Ultimate's board select (ultimate_ui.cpp) is up: its answer awaited
static s32 sBoardChosen;      // its last choice: 1..14 MP2/MP1, 100 + n MP3's board n, 0 none yet

void mpu_ui_party(s32* out);

// The title screen's party: the game set up as MP3's own setup leaves it when a board starts (recorded with
// MPU_DUMP_GW: GwSystem playMode 1, the board, the turns; each player's group 0, COM level, pad, character, COM flag,
// the rest 0; the board gives the coins), then the boards' scene (0x47 event 0, stat 0x92), called from here so the
// game's end comes back to the title.
// The title's Debug Tests (p[14] 1 player 1 wins, 2 players 1 and 2 draw): the same game straight into its ending
// (boardresult, called as the boards' turn loop calls it after the last turn: event 0 stat 0x4190), stars, coins and
// the bonus-star stats set for that result.
#define OVL_BOARDRESULT 0x4F
static void debug_finish(s32 kind) {
    static const s8 stars[2][4] = { { 3, 2, 1, 0 }, { 3, 3, 1, 0 } };
    static const s16 coins[2][4] = { { 50, 30, 20, 10 }, { 40, 40, 20, 10 } };
    s32 i;
    GwSystem.current_turn = GwSystem.total_turns;
    for (i = 0; i < 4; i++) {
        GwPlayer[i].star = stars[kind - 1][i];
        GwPlayer[i].coin = coins[kind - 1][i];
        GwPlayer[i].gamePrize = coins[kind - 1][i];
        GwPlayer[i].coinPrize = coins[kind - 1][i];
        GwPlayer[i].turn = i;
        GwPlayer[i].color = 1;
    }
    mpu_lab_log(2, 7000 + kind, GwSystem.current_board_index);
    omOvlCallEx(OVL_BOARDRESULT, 0, 0x4190);
}

// Debug Tests' intro only: set when the party starts, the board's first turn (its overlay at event 2, after the
// opening and the star's showing) goes back to the title instead.
static s32 sDebugIntro;
static s32 sDebugLast5; // the last five turns' scene in the opening's place, and those turns after it
void omOvlKill(void);
void mpu_reset_now(void);
extern u8 D_800A176C_main;
extern s32 omovl;
void mpu_reset_to_title(void);
extern s16 gTotalSpaces;
SpaceData* MBMasuGet(s16);
void MBMasuTypeSet(s16, u8);
// Debug Tests' "Blue spaces" on one of MP3's own boards (the others' are laid with their spaces).
void func_800EBDAC_shared_board(void);
extern u8 (*D_801012C4_shared_board)[];
void mpu_debug_mp1_space(s32 space, s32 kind);
extern s16 D_800D4080_main; // MP3's own test words: a hidden star, coin or item block at every space
extern u16 D_800D2130_main, D_800D1708_main;
static void debug_hidden(void) {
    s32 lab[20];
    const s32 what = mpu_lab_get(lab) ? lab[17] >> 25 & 7 : 0;
    if (what == 0) return;
    D_800D4080_main = what == 1;
    D_800D2130_main = what == 2;
    D_800D1708_main = what == 3 || what == 4;
}
static void debug_spaces(void) {
    s32 lab[20];
    s32 i, new = 0;
    if (mpu_board != 0 || omovl < 0x48 || omovl > 0x4D || omovlevtno != 2 || !mpu_lab_get(lab)) return;
    if (lab[16] != 3 && lab[16] != 8 && lab[16] != 10 && lab[16] != 5 && lab[16] != 6 && lab[16] != 7 && lab[16] != 9 && lab[16] != 12 && lab[16] != 15) return;
    for (i = 0; i < gTotalSpaces; i++) {
        if (MBMasuGet(i)->space_type != 1) continue;
        if (lab[16] == 8 || lab[16] == 10 || lab[16] == 3) mpu_debug_mp1_space(i, lab[16]);
        else MBMasuTypeSet(i, lab[16]);
        new = 1;
    }
    if (new && D_801012C4_shared_board != NULL) func_800EBDAC_shared_board(); // (and drawn so)
}
s32 mpu_online_places(s32* com); // ultimate_ui.cpp: a player of the match went, or the places changed
static void online_places(void) {
    s32 com[4], i;
    if (!mpu_online_places(com)) return;
    for (i = 0; i < 4; i++) {
        // (com is by controller; the game's players stand in their turn order)
        GwPlayer[i].stat = com[GwPlayer[i].pad & 3] ? GwPlayer[i].stat | PLAYER_IS_CPU : GwPlayer[i].stat & ~PLAYER_IS_CPU;
        sCpu[i] = com[i]; // (a tournament's list; the minigame select's own comes back after it)
    }
    mpu_lab_log(4, 7000, com[0] * 1000 + com[1] * 100 + com[2] * 10 + com[3]);
}
void mpu_vm_panels(void);
void mpu_debug_frame(void) {
    online_places();
    mpu_vm_panels();
    debug_spaces();
    debug_hidden();
    if (sDebugIntro && omovl >= 0x48 && omovl <= 0x4D && omovlevtno == 2 && D_800A176C_main == 0) {
        sDebugIntro = 0;
        mpu_lab_log(2, 7003, GwSystem.current_board_index);
        mpu_reset_now();
    }
}

static s32 sDuels;           // the Party page's option: whose duels every board's duel wheel has, 2 MP2's, 3 MP3's, else both
static s32 sOnePGames;       // and whose minigames the 1P spaces of MP1's boards: 0 item spaces, 1 all, 2 MP2's, 3 MP3's

extern s32 mpu_hidden_from, mpu_banks, mpu_duel_always, mpu_chaos, mpu_reverse, mpu_early_lamps, mpu_boss; // (ultimate_boards.c; in the word above the wheel's)
static s32 sWheelGame;       // the Party page's option: whose minigames the wheel (and battles) has, 0 every game's, 1..3, 4 the Custom list's
static s32 sCustom[6];       // the Custom list, a bit a minigame of ultimate_minigames.h
static void recents_forget(void);

void mpu_mushrooms_set(s32 on); // ultimate_boards.c
#define ONEP_CUSTOM 5  // sOnePGames: the Custom list's
#define ONEP_SINGLE 6  // MP1's 1-player ones
#define ONEP_ITEM 7    // no minigame spaces: item spaces (a mushroom space made one has the 1-player ones)
void mpu_minigame_spaces_set(s32 on);
void mpu_extras_set(s32 word); // ultimate_boards.c: 1 no bonus stars, 2 | 4 Game Guy spaces, from 8 on where they are
extern s32 mpu_extras;
s32 mpu_fake_word(void); // (Multiplying Toads on MP3's boards)
void mpu_fake_set(s32 word);

// --- a party saved ("Save every turn") and loaded (the title's Load Game) ---
#include "ultimate_save.h"
extern s32 mpu_mushrooms, mpu_mushrooms_word;
s32 mpu_save(s32 op, void* data, s32 size); // ultimate_ui.cpp: 0 writes the party's file, 1 reads the chosen one (1: done)
static MpuSave sSave;
static s32 sLoading;         // a saved party is starting
static s32 sHadSave;         // MP3's own flag, that it has a party saved, as it was
extern s32 _CheckFlag(s32);
extern void _SetFlag(s32);
void bytes_copy(void* to, const void* from, s32 n) {
    s32 i;
    for (i = 0; i < n; i++) ((u8*)to)[i] = ((const u8*)from)[i];
}
static void game_options(s32 minigame_screen, s32 com, s32 walk, s32 text, s32 save) { // where a board takes them from
    GwCommon.unk9E = save;
    GwCommon.unk9F = minigame_screen;
    GwCommon.unkA0 = text;
    GwCommon.unkA1 = walk;
    GwCommon.unkA2 = com;
}
s32 mpu_online_seats(s32* com); // ultimate_ui.cpp: 1 in a match online, and whose places are the computer's
// In a match the pads come by the place at the table: each player's own, whoever sits there now.
static void load_seats(void) {
    s32 com[4], i;
    if (!mpu_online_seats(com)) return;
    for (i = 0; i < 4; i++) {
        GW_PLAYER* p = (GW_PLAYER*)sSave.players[i];
        p->stat = com[i] ? p->stat | PLAYER_IS_CPU : p->stat & ~PLAYER_IS_CPU;
        p->pad = i;
    }
}
static void load_party(void) {
    s32 i;
    if (!mpu_save(1, &sSave, sizeof(sSave))) return;
    load_seats();
    mpu_board = sSave.board < 100 ? sSave.board : 0;
    sBoardChosen = sSave.board;
    sDuels = sSave.duels;
    sWheelGame = sSave.wheel & 0xFF;
    mpu_hidden_from = sSave.wheel >> 8 & 3;
    mpu_banks = sSave.wheel >> 10 & 3;
    mpu_duel_always = sSave.wheel >> 12 & 1;
    mpu_chaos = sSave.wheel >> 13 & 3;
    mpu_reverse = sSave.wheel >> 15 & 3;
    mpu_early_lamps = sSave.wheel >> 17 & 1;
    mpu_boss = sSave.wheel >> 18 & 1;
    for (i = 0; i < 6; i++) sCustom[i] = sSave.custom[i];
    recents_forget();
    mpu_mushrooms_set(sSave.mushrooms);
    sOnePGames = sSave.one_p;
    mpu_minigame_spaces_set(sSave.one_p == ONEP_ITEM ? -1 : sSave.one_p != 0);
    mpu_extras_set(sSave.extras);
    mpu_fake_set(sSave.spare);
    bytes_copy(&GwSystem, sSave.system, sizeof(sSave.system));
    for (i = 0; i < 4; i++) {
        bytes_copy(&GwPlayer[i], sSave.players[i], 0x38);
        GwPlayer[i].unk_20 = NULL;
        GwPlayer[i].player_obj = NULL;
    }
    game_options(GwSystem.show_minigame_explanations, GwSystem.show_com_minigames, GwSystem.walk_speed, GwSystem.message_speed, GwSystem.save_mode);
    sDebugIntro = sDebugLast5 = 0;
    sLoading = 1;
    sHadSave = _CheckFlag(0x16);
    mpu_lab_log(2, 5000 + sSave.board, GwSystem.current_turn);
    _SetFlag(0); // MP3's: a saved party goes on (no opening, nothing starts anew)
    omOvlCallEx(0x47, 0, 0x92);
}
void mpu_places_mend(void); // ultimate_boards.c
void mpu_load_board(void) {
    if (sLoading) mpu_board_keep(&sSave.kept, 1);
}
void mpu_load_board_made(void) {
    s32 i;
    if (!sLoading) return;
    sLoading = 0;
    mpu_vm_keep(&sSave.vm, 1);
    bytes_copy(&GwSystem, sSave.system, sizeof(sSave.system));
    GWBoardFlagSet(1); // (the board's own start of a saved party, not over yet)
    for (i = 0; i < 4; i++) {
        bytes_copy(&GwPlayer[i], sSave.players[i], 0x20);
        bytes_copy((u8*)&GwPlayer[i] + 0x28, sSave.players[i] + 0x28, 0x10);
    }
    mpu_places_mend();
}
// MP3's save of a party (saveload.c, asm): an Ultimate party goes to a file of its own; MP3 Classic's as ever.
u16 func_80050064_main(s32);
u16 func_8004F504_main(void*);
u16 SavePlayerStruct(void*);
s32 func_8000C6C0_main(s8, u16, void*, u16);
s32 WriteEepromBox(s8);
void func_80050D38_main(void);
RECOMP_PATCH void func_800500E0_main(s32 all) {
    u16 at;
    s32 i;
    if (sBoardChosen != 0) {
        if (!sHadSave) _ClearFlag(0x16);
        // (the last turn is over: the party goes to its results, and a turn past the last would be there to load)
        if (GwSystem.total_turns > 0 && GwSystem.current_turn > GwSystem.total_turns) return;
        sSave.version = 1;
        sSave.board = sBoardChosen;
        sSave.duels = sDuels;
        sSave.wheel = sWheelGame | mpu_hidden_from << 8 | mpu_banks << 10 | mpu_duel_always << 12 | mpu_chaos << 13 | mpu_reverse << 15 | mpu_early_lamps << 17 | mpu_boss << 18;
        for (i = 0; i < 6; i++) sSave.custom[i] = sCustom[i];
        sSave.mushrooms = mpu_mushrooms_word;
        sSave.one_p = sOnePGames;
        sSave.extras = mpu_extras;
        sSave.spare = mpu_fake_word();
        bytes_copy(sSave.system, &GwSystem, sizeof(sSave.system));
        for (i = 0; i < 4; i++) bytes_copy(sSave.players[i], &GwPlayer[i], 0x38);
        mpu_board_keep(&sSave.kept, 0);
        mpu_vm_keep(&sSave.vm, 0);
        mpu_lab_log(2, 5200, mpu_save(0, &sSave, sizeof(sSave)));
        return;
    }
    if (*(u8*)0x800BBAB0 == 0) return;
    func_80050064_main(0);
    func_8000C6C0_main(*(s8*)0x800A1E81, *(u16*)0x800D04B0, (void*)0x800CD0C0, func_8004F504_main(&GwSystem));
    at = *(u16*)0x800CBB64 + *(u16*)0x800D04B0;
    for (i = 0; i < 4; i++) {
        func_8000C6C0_main(*(s8*)0x800A1E81, at, (void*)0x800CD0C0, SavePlayerStruct(&GwPlayer[i]));
        at += *(u16*)0x800CCF54;
    }
    if (all == 0) return;
    func_80050D38_main();
    WriteEepromBox(*(s8*)0x800A1E81);
}

// MP3's Duel Mode, for a room: what its own setup sets (msetup), on duel board `map` for players 1 and 2; its scenes
// then play it as they are, and come back to the title.
s32 mpu_tour_get(s32* out);
static void start_duel_mode(s32 map, const s32* p) {
    s32 i;
    mpu_board = 0;
    sBoardChosen = 0;
    sDuels = 3; // (its minigames are its own)
    sWheelGame = 3;
    mpu_hidden_from = mpu_banks = mpu_duel_always = mpu_chaos = mpu_reverse = mpu_early_lamps = mpu_boss = 0;
    recents_forget();
    mpu_mushrooms_set(0);
    sOnePGames = 0;
    mpu_minigame_spaces_set(0);
    mpu_extras_set(0);
    mpu_fake_set(0);
    GwSystem.playMode = 2;
    GwSystem.current_board_index = map;
    GwSystem.total_turns = p[1] < 5 ? p[1] : 20; // (fewer: tests)
    GwSystem.current_turn = 0;
    GwSystem.current_game_length = 0;
    for (i = 0; i < 4; i++) {
        u8* raw = (u8*)&GwPlayer[i];
        s32 k;
        for (k = 0; k < 0x24; k++) raw[k] = 0;
        GwPlayer[i].cpu_difficulty = p[10 + i];
        GwPlayer[i].chr = p[2 + i];
        GwPlayer[i].star = 5; // the hearts
        GwPlayer[i].stat = p[6 + i] || i > 1 ? PLAYER_IS_CPU : 0;
        GwPlayer[i].pad = i;
    }
    mpu_lab_log(2, 4200 + map, 20);
    game_options(p[23], p[24], p[25], p[26], 2);
    sLoading = 0;
    _ClearFlag(0);
    omOvlCallEx(0x5A, 0, 0x4190);
}

// Fase 2c (docs/fase2): the title's Party (in game) opens Mario Party 3's own party setup (msetup, event 0 and stat 0x91
// with GwSystem.playMode 1, as its mode select calls it for a party; 5 and 6 are its Mini-Game Room's, tried on
// 01/01/2027); its B at the first step comes back here to the title. When it goes to the boards,
// src/game/survey.cpp's goto hook puts its choices in the options' store and sends the game back here instead, which
// starts the party from them (3005 above) the one way a party is started.
#define OVL_MSETUP 0x78
__attribute__((unused)) static void start_setup_in_game(void) { // (the mode select's blue lift opens the setup now)
    mpu_board = 0;
    sBoardChosen = 0;
    GwSystem.playMode = 1; // a party (2 Duel Mode), as MP3's mode select sets it before its setup
    omOvlCallEx(OVL_MSETUP, 0, 0x91);
}

// Fase 3 (docs/fase3, 2b): Party (in game) opens Mario Party 3's mode select, the Star Lifts, as its file select opens
// it (event 0, stat 0x81), in Party Mode. Its blue lift goes on to the setup above (start_setup_in_game's msetup), its
// green one (online_lift.c) to Ultimate's own options. Its B comes back here to the title.
#define OVL_MODESEL 0x77
static void start_mode_select(void) {
    mpu_board = 0;
    sBoardChosen = 0;
    GwSystem.playMode = 1;
    omOvlCallEx(OVL_MODESEL, 0, 0x81);
}

// The green lift's Load Game (online_lift.c): the party picked on Ultimate's Load Game page goes on, as the title's 5000
// does, with the title under it to come back to when it ends (3005's history).
void mpu_menu_load_from_lift(void) {
    omovlhisidx = 0;
    omovlhis[0].overlayID = OVL_BOOT;
    omovlhis[0].event = 0;
    omovlhis[0].stat = 0x84;
    load_party();
}

static void start_party(void) {
    s32 p[35];
    s32 i, pad = 0, coms = 0, people = 0, turns, board;
    mpu_ui_party(p);
    {
        s32 w[16];
        if (mpu_tour_get(w) && w[0] == 3) {
            start_duel_mode(w[1], p);
            return;
        }
    }
    board = p[0];
    turns = p[1];
    mpu_board = board < 100 ? board : 0;
    sBoardChosen = board;
    sDuels = p[15];
    sWheelGame = p[16] & 0xFF;
    mpu_hidden_from = p[16] >> 8 & 3;
    mpu_banks = p[16] >> 10 & 3;
    mpu_duel_always = p[16] >> 12 & 1;
    mpu_chaos = p[16] >> 13 & 3;
    mpu_reverse = p[16] >> 15 & 3;
    mpu_early_lamps = p[16] >> 17 & 1;
    mpu_boss = p[16] >> 18 & 1;
    for (i = 0; i < 6; i++) sCustom[i] = p[29 + i];
    recents_forget();
    mpu_mushrooms_set(p[17]);
    sOnePGames = p[18];
    mpu_minigame_spaces_set(p[18] == ONEP_ITEM ? -1 : p[18] != 0);
    mpu_extras_set(p[28]);
    mpu_fake_set(0);
    GwSystem.playMode = 1;
    GwSystem.current_board_index = board >= 100 ? board - 100 : 0;
    GwSystem.total_turns = turns;
    GwSystem.current_turn = 0;
    GwSystem.current_game_length = turns == 20 ? 0 : turns == 35 ? 1 : turns == 50 ? 2 : 3;
    for (i = 0; i < 4; i++) people += p[6 + i] ? 0 : 1;
    for (i = 0; i < 4; i++) {
        u8* raw = (u8*)&GwPlayer[i];
        s32 k;
        for (k = 0; k < 0x24; k++) raw[k] = 0; // up to player_obj, which the board makes
        GwPlayer[i].group = 0;
        GwPlayer[i].cpu_difficulty = p[10 + i];
        GwPlayer[i].chr = p[2 + i];
        GwPlayer[i].star = p[19 + i]; // the handicap
        GwPlayer[i].stat = p[6 + i] ? PLAYER_IS_CPU : 0;
        // A controller each: people the first ones, computers the rest (the boards press A for a computer on its own
        // controller: with one shared, the next player cleared it and a message waited forever, Chilly Waters' bank).
        GwPlayer[i].pad = p[6 + i] ? people + coms++ : pad++;
    }
    {
        s32 com[4];
        if (mpu_online_seats(com)) for (i = 0; i < 4; i++) GwPlayer[i].pad = i;
    }
    mpu_lab_log(2, 4000 + board, turns);
    if (p[14] == 1 || p[14] == 2) {
        debug_finish(p[14]);
        return;
    }
    sDebugIntro = p[14] == 3;
    sDebugLast5 = p[14] == 5;
    game_options(p[23], p[24], p[25], p[26], p[27]);
    sLoading = 0;
    sHadSave = _CheckFlag(0x16);
    _ClearFlag(0); // (a new party, whatever was saved or loaded before)
    _SetFlag(0x1B); // (MP3's "Bonus", which its own menu sets before a party: without it no hidden blocks. Left as each one's save has it otherwise)
    { // (Debug Tests' "Blue spaces" leave none to hide a block under, and MP3 looks for one until it finds it)
        s32 lab[20];
        if (mpu_lab_get(lab) && lab[16] != 0) _ClearFlag(0x1B);
    }
    omOvlCallEx(0x47, 0, 0x92);
}

#include "ultimate_tour.h"
static s32 tour_on(void) { return sTour.state != TOUR_OFF; }
static s32 tour_half(void) { return sTour.half; }
static s32 tour_alone(void) { return tour_on() && sTour.mode == 5; }
static s32 free_play(void) { return sPlaying >= 0; } // (a tournament and Play All too: no results of MP3's)

void mpu_menu_music(void);
void HuAudSeqFadeOut(s16 speed);
void mpu_vm_challenge(s32 which);
void mpu_vm_next_clear(void);
void mpu_vm_long_rules(s32 on);
// Challenges: Mario's Puzzle Party Pro (`which` 0), Driver's Ed's five courses (1 to 5) or MP2's Hot Rope Jump (6) for the party's first player; Free Play's players are as they were afterwards.
void mpu_speedrun_computers(s32* chr, const s32* cpu);
static s32 sWereChr[4], sWereCpu[4], sWereLevel[4], sWere;
static void start_challenge(s32 which) {
    s32 p[35], i, index = -1;
    for (i = 0; i < MPU_MINIGAME_COUNT; i++) {
        const MpuMinigame* m = &sMpuMinigames[i];
        if (which == 0 ? is_puzzle_pro(i) : which == 6 ? m->game == 2 && m->id == 38 : m->game == 2 && m->id == 57) index = i;
    }
    if (index < 0) return;
    run_clear();
    mpu_ui_party(p);
    for (i = 0; i < 4; i++) {
        sWereChr[i] = sChr[i];
        sWereCpu[i] = sCpu[i];
        sWereLevel[i] = sLevel[i];
        sCpu[i] = i > 0;
        sLevel[i] = 1; // (Normal, and nothing of it is shown)
    }
    sWere = 1;
    sChr[0] = p[2];
    mpu_speedrun_computers(sChr, sCpu);
    mpu_board = 0;
    if (which >= 1 && which <= 5) mpu_vm_drivers_course(which - 1, 0);
    if (which == 6) mpu_vm_long_rules(1);
    mpu_vm_challenge(which == 0 ? 0 : which == 6 ? 2 : 1);
    play(index);
}
static void main_frame(void) {
    if (sWere) {
        s32 i;
        for (i = 0; i < 4; i++) {
            sChr[i] = sWereChr[i];
            sCpu[i] = sWereCpu[i];
            sLevel[i] = sWereLevel[i];
        }
        sWere = 0;
    }
    if (!sUiOpen) {
        // What a speedrun, a challenge or Free Play left for a next minigame that didn't come (MP3's take none of it) is no board's.
        mpu_vm_next_clear();
        sGoalCoins = sDizzyCourse = sDizzyBoat = 0;
        mpu_ui_open(3); // the title screen
        sUiOpen = 1;
        return;
    }
    {
        s32 a = mpu_ui_poll();
        mpu_menu_music();
        if (a == -1) return;
        sUiOpen = 0;
        if (a != 3001) HuAudSeqFadeOut(30); // (the minigame select keeps it)
        if (a == 3001) {
            sScreen = 1; // the minigame select (menu_frame)
        } else if (a == 3002) {
            mpu_board = 0;
            mpu_ui_open(0); // MP3's own boards as MP3 chooses them
            sOriginal = 1;
            omOvlGotoEx(OVL_BOOT, 0, 0x84);
        } else if (a == 4000) {
            start_party();
        } else if (a == 3003) {
            start_mode_select(); // Fase 3 (docs/fase3, 2b): MP3's mode select, the Star Lifts, first
        } else if (a == 3005) {
            // MP3's setup ended (Fase 2c): its choices are in the options' store (src/game/ultimate_ui.cpp's
            // mpu_setup_end), and the game is back here as the title has it after mpu_reset_to_title.
            omovlhisidx = 0;
            omovlhis[0].overlayID = OVL_BOOT;
            omovlhis[0].event = 0;
            omovlhis[0].stat = 0x84;
            start_party();
        } else if (a == 5000) {
            load_party();
        } else if (a == 6000) {
            start_tour();
        } else if (a >= 7000 && a <= 7006) {
            start_challenge(a - 7000);
        }
        // else (closed): the title again next frame
    }
}

static s32 sMgUi; // 1 while the minigame select (ultimate_ui.cpp) is up
static void menu_frame(omObjData* obj) {
    static s32 list[MPU_MINIGAME_COUNT];
    s32 n;
    u16 btn = D_800D5558_main[0];
    s32 i;
    char line[48];

    {
        // The test lab (--ultimate-lab-*, ultimate_roms.cpp): once, a minigame played or MP3's results screen shown.
        static s32 sLabDone;
        s32 lab[20];
        if (!sLabDone && mpu_lab_get(lab) && (lab[0] != 0 || lab[10] >= 0)) {
            sLabDone = 1;
            sScreen = 1;
            for (i = 0; i < 4; i++) {
                sChr[i] = lab[2 + i];
                sCpu[i] = lab[6 + i];
            }
            if (lab[10] >= 0) {
                sPlaying = 0;
                if (lab[10] == 3) {
                    show_mp3_battle_results(&lab[11]); // --ultimate-lab-coins are then the placings
                } else {
                    show_mp3_results(lab[10], &lab[11]);
                }
                return;
            }
            for (i = 0; i <= MPU_STAR_BATTLE; i++) {
                if (sMpuMinigames[i].game == lab[0] && sMpuMinigames[i].id == lab[1]) break;
            }
            if (i <= MPU_STAR_BATTLE) {
                mpu_lab_log(0, lab[0], lab[1]);
                play(i);
                return;
            }
            mpu_lab_log(1, lab[0], lab[1]);
        }
    }
    if (tour_on()) {
        // (the speedrun goes on to its next minigame this very frame: the menu's song would only begin and fade again)
        if (!(sTour.mode == 5 && sTour.state == TOUR_PICK)) mpu_menu_music();
        tour_frame();
        return;
    }
    if (sScreen != 1) {
        main_frame();
        return;
    }
    {
        // Ultimate's own minigame select (ultimate_ui.cpp, recompui over the game): the players and the last result go
        // to it, the minigame chosen and the players comes back. (The text list below is the old one, kept unused.)
        s32 io[8];
        s32 a;
        if (!sMgUi) {
            for (i = 0; i < 4; i++) {
                io[i] = sChr[i];
                io[4 + i] = sCpu[i];
            }
            mpu_ui_players(io, 1);
            mpu_ui_status(sLast);
            mpu_ui_open(2);
            sMgUi = 1;
            return;
        }
        a = mpu_ui_poll();
        mpu_menu_music();
        if (a == -1) return;
        sMgUi = 0;
        if (a >= 1000) HuAudSeqFadeOut(30);
        mpu_ui_players(io, 0);
        for (i = 0; i < 4; i++) {
            sChr[i] = io[i];
            sCpu[i] = io[4 + i] & 1;
            sLevel[i] = io[4 + i] >> 4;
        }
        if (a >= 1000) { // (Dizzy Dinghies' course and boat with it)
            sDizzyCourse = (a >> 12) & 3;
            sDizzyBoat = (a >> 14) & 3;
            mpu_vm_drivers_course((a >> 12) & 7, 0); // (or Driver's Ed's course)
            a &= 0xFFF;
        }
        if (a >= 1000 && a - 1000 <= MPU_STAR_BATTLE) {
            play(a - 1000);
        } else {
            sScreen = 0;
        }
        return;
    }
    n = filtered(list);

    if (sFocus == 0) {
        if (btn & U_JPAD) sCursor--;
        if (btn & D_JPAD) sCursor++;
        if (btn & U_CBUTTONS) sCursor -= ROWS;
        if (btn & D_CBUTTONS) sCursor += ROWS;
        if (btn & L_TRIG) { sFilter = (sFilter + 3) % 4; sCursor = 0; n = filtered(list); }
        if (btn & R_TRIG) { sFilter = (sFilter + 1) % 4; sCursor = 0; n = filtered(list); }
        if (sCursor < 0) sCursor = n - 1;
        if (sCursor >= n) sCursor = 0;
        if (btn & Z_TRIG) sFocus = 1;
        if (btn & B_BUTTON) { sScreen = 0; return; }
        if ((btn & A_BUTTON) && n > 0) {
            play(list[sCursor]);
            return;
        }
    } else {
        if (btn & U_JPAD) sPlayer = (sPlayer + 3) % 4;
        if (btn & D_JPAD) sPlayer = (sPlayer + 1) % 4;
        if (btn & L_JPAD) sChr[sPlayer] = (sChr[sPlayer] + 7) % 8;
        if (btn & R_JPAD) sChr[sPlayer] = (sChr[sPlayer] + 1) % 8;
        if (btn & A_BUTTON) sCpu[sPlayer] ^= 1;
        if (btn & (Z_TRIG | B_BUTTON)) sFocus = 0;
    }
    if (sCursor < sTop) sTop = sCursor;
    if (sCursor >= sTop + ROWS) sTop = sCursor - ROWS + 1;

    put(2, 2, 15, "MARIO PARTY ULTIMATE  MINIGAMES");
    // The list shown in brackets: print8's colours all came out white.
    put(2, 3, 15, sFilter == 0 ? "[ALL]" : " ALL ");
    put(8, 3, 15, sFilter == 1 ? "[MARIO PARTY 3]" : " MARIO PARTY 3 ");
    put(24, 3, 15, sFilter == 2 ? "[MP2]" : " MP2 ");
    put(30, 3, 15, sFilter == 3 ? "[MP1]" : " MP1 ");
    for (i = 0; i < ROWS && sTop + i < n; i++) {
        const MpuMinigame* mg = &sMpuMinigames[list[sTop + i]];
        s32 sel = (sTop + i) == sCursor && sFocus == 0;
        line[0] = sel ? '>' : ' ';
        line[1] = 0;
        str_cat(line, mg->game == 3 ? "MP3 " : mg->game == 2 ? "MP2 " : "MP1 ");
        str_cat(line, mg->type < 9 ? sTypeName[mg->type] : "  ");
        while (str_len(line) < 10) { str_cat(line, " "); }
        str_cat(line, mg->name);
        put(2, 5 + i, sel ? 15 : 12, line);
    }
    for (i = 0; i < 4; i++) {
        s32 sel = sFocus == 1 && sPlayer == i;
        line[0] = sel ? '>' : ' ';
        line[1] = 'P';
        line[2] = '1' + i;
        line[3] = ' ';
        line[4] = 0;
        str_cat(line, sChrName[sChr[i]]);
        str_cat(line, sCpu[i] ? " COM" : " YOU");
        put(2 + (i % 2) * 18, 21 + i / 2, sel ? 15 : 10, line);
    }
    if (sLast[0]) put(2, 24, 14, sLast);
    put(2, 26, 7, sFocus ? "LR CHAR  A COM/YOU  Z BACK" : "A PLAY  L/R LIST  Z PLAYERS  B BACK");
}

// The escape menu's Main Menu: the overlay history begun anew with the boot overlay, as at power on (gameman.c), whose
// first screen is the title (main_frame). The next screen change stops the current one.
void HuAudSeqFadeOut(s16 speed);
extern s16 omovlhisidx;
void func_8005F524_main(void);
void mpu_vm_reset(void);
void mpu_boards_reset(void);
// ... from outside the scene (the frame's start): what the scene itself puts away before it leaves is put away here. The
// text windows are the main program's: still marked open, the next board would close them in memory long gone.
void mpu_reset_now(void) {
    // Mario's Puzzle Party: a player's process that ends has him out of it (func_8010A958_marios_puzzle_party), which needs the
    // scene that is going; not with its own mark that the minigame is being left.
    if (omovl == 0x1F) *(s32*)0x801160E8 = 1;
    mpu_vm_reset();
    mpu_boards_reset();
    mpu_reset_to_title();
    func_8005F524_main();
    omOvlKill();
}
void func_800035E8_main(s16 h);
void HuAudFXStop(s32);
void mpu_reset_to_title(void) {
    tour_forget();
    sOriginal = 0;
    sScreen = 0;
    sUiOpen = 0;
    sMgUi = 0;
    sPlaying = -1;
    sForeign = 0;
    sShowGoes = 0;
    sVmFor = 0;
    sGoalCoins = 0;
    sBoardChosen = 0;
    mpu_board = 0;
    mpu_lab_log(2, 5000, 0);
    HuAudSeqFadeOut(30);
    { // (a tune over the board's, a battle's, is another player's of songs: the menu's own song would leave it playing)
        s16 k;
        for (k = 0; k < 2; k++) if (k != *(s16*)0x800CDBC8) func_800035E8_main(k);
    }
    HuAudFXStop(-1);
    omovlhisidx = -1;
    omOvlCallEx(OVL_BOOT, 0, 0x84);
}

RECOMP_PATCH void func_801059A0_ovl_boot(void) {
    if (sOriginal) {
        ovlEventCall(D_80105EE0_ovl_boot, omovlevtno);
        return;
    }
    if (sScreen < 0) {
        sScreen = mpu_menu_on() == 1 ? 1 : 0;
        if (mpu_menu_on() == 2) {
            // --ultimate-skip-menu (tests): straight to the game's own boot, as Mario Party 3 starts.
            sOriginal = 1;
            ovlEventCall(D_80105EE0_ovl_boot, omovlevtno);
            return;
        }
    }
    Hu3DCamInit(1);
    omInitObjMan(0x10, 4);
    if (sPlaying >= 0) {
        s32 coins[4];
        s32 i;
        for (i = 0; i < 4; i++) {
            // A battle's screen (sForeign 2) has already added its share (gameCoin) into coin.
            coins[i] = sForeign == 1 ? sForeignCoins[i]
                     : sForeign == 2 ? GwPlayer[i].coin - MPU_START_COINS
                     : GwPlayer[i].gameCoin + GwPlayer[i].coin - MPU_START_COINS + (sMpuMinigames[sPlaying].type != 3 ? GwPlayer[i].bonusCoin : 0); // (what is won, which MP3's results screen would have added)
        }
        if (tour_on()) {
            // A battle's places: another game's as its program said, MP3's as its battle screen found them.
            s32 order[4], battle = sMpuMinigames[sPlaying].type == 3, foreign = sMpuMinigames[sPlaying].game != 3;
            for (i = 0; i < 4; i++) order[i] = foreign ? sBattleOrder[i] : GwPlayer[i].bonusCoin;
            mpu_lab_log(4, coins[0] * 1000 + coins[1], coins[2] * 1000 + coins[3]);
            if (battle) mpu_lab_log(4, order[0] * 1000 + order[1], order[2] * 1000 + order[3]);
            sPlaying = -1;
            sForeign = 0;
            tour_played(coins, battle ? order : NULL);
        } else {
        describe_played(sPlaying, coins);
        sPlaying = -1;
        sForeign = 0;
        }
    }
    sInit = 1;
    omAddObj(1000, 0, 0, -1, menu_frame);
}

// Minigames on the boards from all three games: when a board (MP3's six board overlays, which MP1's and MP2's boards
// run on too) calls the instructions scene for the minigame it chose, one of every game's minigames of the same type
// is drawn; an MP1/MP2 one is played through its helper and MP3's own results screen then shown, which returns to the
// board as after an MP3 minigame. MP3's table types: 0 4P, 1 2v2, 2 1v3, 3 battle (4 and 5 item and duel, which stay MP3's).
// Battles draw from MP3's and MP2's: the board's battle event has already taken the stakes (checkCoin) and set the pot
// (D_800CC698_main); MP3's battle screen splits it by the placings the helper sends back.
extern s32 omovl;
extern s16 omovlhisidx;
extern omOvlHisData omovlhis[12];
extern MinigameTable D_800A6D44_main[];
u8 rand8(void);

#define OVL_BOARDCALL 0x47 // the boards' turn loop, which calls the minigames
#define OVL_BOARD_FIRST 0x48 // ChillyWaters; w02..w06 follow
#define OVL_BOARD_LAST 0x4D

static s32 list_type_of_mp3(s32 mp3_type) {
    switch (mp3_type) {
        case 0: return 0;
        case 1: return 2; // its table has 2v2 (11..20) as 1 and 1v3 (1..10) as 2, the wheels' categories the reverse
        case 2: return 1;
        case 3: return 3; // battle (seen: Eye Sore, 48, is 3)
        default: return -1;
    }
}

static s32 type_matches(s32 list_type, s32 want) {
    if (want == 0) return list_type == 0 || list_type == 7;
    return list_type == want;
}

// The helpers' groups: 1v3 the one alone 0, the three 1; 2v2 the teams 0 and 1; otherwise the player's index.
static s32 helper_group(s32 type, s32 player) {
    s32 i, same = 0;
    u8 g = GwPlayer[player].group;
    if (type == 1) {
        for (i = 0; i < 4; i++) {
            if (GwPlayer[i].group == g) same++;
        }
        return same == 1 ? 0 : 1;
    }
    if (type == 2) {
        return g == GwPlayer[0].group ? 0 : 1;
    }
    if (type == 8) return player == GwSystem.current_player_index ? 0 : 1; // MP1's 1-player ones: who landed there plays
    return player;
}

// 1 when a minigame of another game was played in place of the board's: *ovl/*stat then MP3's results screen.
// The minigames a wheel may show, and the draw of its slots. Everything drawn goes through here: no minigame is twice on
// a wheel, and those the kind of wheel chose last are left out while it has others (MP3 does so with its own).
// Whose they are is Board Changes' (sWheelGame, sDuels, sOnePGames): every game's, one game's, or the Custom list's
// (sCustom). A kind none is left of (Mario Party's battles; a Custom list with all of a kind taken out) is every game's.
#define SOURCE_CUSTOM 4
#define WHEEL_ALL 6 // a Mini-Game space's wheel, after MP3's categories (0 4P, 1 1v3, 2 2v2, 3 item, 4 battle, 5 duel)
static s32 sSlotPick[5] = { -1, -1, -1, -1, -1 };
static u8 sDrawn[MPU_MINIGAME_COUNT + 1];
s32 mpu_boss; // Board Changes: the battle against the Millennium Star on item and Mini-Game spaces' wheels (in the wheel's word)
static s32 sDrawnCount;
static u8 sRecent[WHEEL_ALL + 1][8]; // list indices + 1, the newest first

static s32 custom_on(s32 i) { return (sCustom[i >> 5] >> (i & 31)) & 1; }
static s32 rand_below(s32 n) { return (s32)((u32)((rand8() << 8) | rand8()) % (u32)n); }
static void recents_forget(void) {
    s32 i, k;
    for (i = 0; i <= WHEEL_ALL; i++) for (k = 0; k < 8; k++) sRecent[i][k] = 0;
}
static void recent_add(s32 kind, s32 i) {
    s32 k;
    if (kind < 0 || kind > WHEEL_ALL || i < 0) return;
    for (k = 7; k > 0; k--) sRecent[kind][k] = sRecent[kind][k - 1];
    sRecent[kind][0] = i + 1;
}

// Does a source of one or two games (1..3; 5 MP1+MP2, 6 MP1+MP3, 7 MP2+MP3: Minigames From, Fase 2h D11) have game's?
static s32 source_has(s32 source, s32 game) {
    switch (source) {
        case 5: return game == 1 || game == 2;
        case 6: return game == 1 || game == 3;
        case 7: return game == 2 || game == 3;
        default: return game == source;
    }
}
// Is minigame i one of this kind of wheel's, from this source (0 every game, 1..3, SOURCE_CUSTOM, 5..7 two games)?
static s32 in_kind(s32 i, s32 kind, s32 source) {
    const MpuMinigame* m = &sMpuMinigames[i];
    s32 t = m->type;
    if (i == MPU_STAR_BATTLE) return mpu_boss && (kind == 3 || (kind == WHEEL_ALL && (source == 0 || source == SOURCE_CUSTOM))); // (with the other 1-player ones)
    if (is_puzzle_pro(i)) return 0; // (on no board)
    // MP1's Bumper Ball Mazes, which its own boards never play: with Board Changes' switch, or as a Custom list has them.
    if (t == 8 && m->game == 1 && (m->id == 28 || m->id == 37 || m->id == 54) && source != SOURCE_CUSTOM && !((u32)mpu_extras >> 31)) return 0;
    switch (kind) {
        case 3: // the item minigames: MP2's on its own and MP1's boards only
            if (t == 8 && m->game == 1 && (mpu_extras >> 28 & 1)) break; // (Board Changes: MP1's 1-player ones too)
            if (t != 5 || (m->game == 2 && mpu_board < 1)) return 0;
            break;
        case 4: if (t != 3) return 0; break;
        case 5: if (t != 4) return 0; break;
        case WHEEL_ALL:
            // Board Changes' Custom has the 1-player ones too; an added space's Default MP1's 1-player ones.
            if (source == 0 && ((mpu_board < 7 && sOnePGames == 0) || sOnePGames >= ONEP_SINGLE)) return t == 8 && m->game == 1;
            if (!(t == 0 || t == 1 || t == 2 || t == 7 || (t == 8 && source == SOURCE_CUSTOM))) return 0;
            break;
        default:
            if (kind == 0 ? t != 0 && t != 7 : t != kind) return 0;
    }
    return source == 0 || (source == SOURCE_CUSTOM ? custom_on(i) : source_has(source, m->game));
}
static s32 source_of(s32 kind) {
    if (kind == 5) return sDuels == 1 ? 0 : sDuels;
    if (kind == WHEEL_ALL) return sOnePGames == ONEP_CUSTOM ? SOURCE_CUSTOM : sOnePGames >= ONEP_SINGLE ? 0 : sOnePGames == 4 ? 1 : sOnePGames >= 2 ? sOnePGames : 0;
    if (kind == 3) return sWheelGame == SOURCE_CUSTOM ? SOURCE_CUSTOM : 0;
    return sWheelGame;
}

// Fills sDrawn. mp3: MP3's own list of this wheel's minigames (none: any of the list's), hard: these MP3 ones not yet.
static void drawn_from(s32 kind, s32 source, const u8* mp3, s32 mp3_count) {
    s32 i, k, lab[20], test = 0;
    if (mpu_lab_get(lab)) test = lab[15]; // --ultimate-lab-board-game g: game g's alone, or the lab's own minigame
    sDrawnCount = 0;
    for (i = 0; i <= MPU_STAR_BATTLE; i++) {
        if (!in_kind(i, kind, source)) continue;
        if (test != 0 && test <= 3 && sMpuMinigames[i].game != test) continue; if (test == 5 && i != MPU_STAR_BATTLE && (kind == 3 || kind == WHEEL_ALL)) continue;
        if (sMpuMinigames[i].game == 3 && mp3 != NULL && kind != WHEEL_ALL && i != MPU_STAR_BATTLE) {
            for (k = 0; k < mp3_count && mp3[k] != sMpuMinigames[i].id; k++) {}
            if (k == mp3_count) continue;
        }
        if (test != 0 && lab[0] == test && sMpuMinigames[i].id == lab[1]) {
            sDrawn[0] = i;
            sDrawnCount = 1;
            return;
        }
        sDrawn[sDrawnCount++] = i;
    }
}
// `want` different ones into picks; how many there were. Not the last chosen ones while there are others.
static s32 draw_kind(s32 kind, s32 want, const u8* mp3, s32 mp3_count, s32* picks) {
    s32 i, k, n, back, got = 0;
    drawn_from(kind, source_of(kind), mp3, mp3_count);
    if (sDrawnCount == 0) drawn_from(kind, 0, mp3, mp3_count);
    if (sDrawnCount == 0) return 0;
    for (back = 8; back > 0; back--) {
        for (i = n = 0; i < sDrawnCount; i++) {
            for (k = 0; k < back && sRecent[kind][k] != sDrawn[i] + 1; k++) {}
            n += k == back;
        }
        if (n >= want) break;
    }
    for (i = n = 0; i < sDrawnCount; i++) {
        for (k = 0; k < back && sRecent[kind][k] != sDrawn[i] + 1; k++) {}
        if (k == back) sDrawn[n++] = sDrawn[i];
    }
    sDrawnCount = n;
    // An item wheel of every game's: each game's as likely in each slot.
    while (got < want && sDrawnCount > 0) {
        if (kind == 3 && source_of(kind) == 0) {
            s32 of[4] = { 0, 0, 0, 0 }, game, nth;
            for (i = 0; i < sDrawnCount; i++) of[sMpuMinigames[sDrawn[i]].game]++;
            nth = rand_below((of[1] != 0) + (of[2] != 0) + (of[3] != 0));
            for (game = 1; game < 3; game++) if (of[game] != 0 && nth-- == 0) break;
            nth = rand_below(of[game]);
            for (k = 0; k < sDrawnCount; k++) if (sMpuMinigames[sDrawn[k]].game == game && nth-- == 0) break;
        } else {
            k = rand_below(sDrawnCount);
        }
        picks[got++] = sDrawn[k];
        for (sDrawnCount--; k < sDrawnCount; k++) sDrawn[k] = sDrawn[k + 1];
    }
    return got;
}
static s32 draw_of_type(s32 type) { // a minigame no wheel chose (type: the list's)
    s32 kind = type == 3 ? 4 : type == 7 ? 0 : type, pick;
    if (kind > 4 || draw_kind(kind, 1, NULL, 0, &pick) == 0) return -1;
    recent_add(kind, pick);
    return pick;
}

// The roulette's slots (ultimate_roulette.c): each slot's MP3 minigame and Ultimate's draw for it (-1: the MP3 one).
static s32 sSlotMp3[5] = { -1, -1, -1, -1, -1 };

void mpu_roulette_set(s32 slot, s32 mp3_minigame, s32 pick) {
    if (slot >= 0 && slot < 5) {
        sSlotMp3[slot] = mp3_minigame;
        sSlotPick[slot] = pick;
    }
}

// A minigame's title as MP3's text codes have it: 0x27 is the Z Button's picture, 0x5C an apostrophe, 0x82 a comma,
// 0x3D a hyphen, 0x85 a full stop, 0xC2 and 0xC3 its marks.
static void wheel_name(const char* src, char* name, s32 size) {
    s32 k = 0;
    for (; *src && k < size - 1; src++) {
        char c = *src;
        name[k++] = c == '\'' ? '\x5C' : c == ',' ? '\x82' : c == '-' ? '\x3D' : c == '.' ? '\x85' : c == '!' ? '\xC2' : c == '?' ? '\xC3' : c;
    }
    name[k] = 0;
}

// A wheel's slots (ultimate_roulette.c): category MP3's, mp3 its own list for it. picks gets the list's indices; how
// many there are (never more than `want`; fewer if a Custom list has fewer).
extern s32 mpu_wheel_all;
static s32 sNoPrize; // an item space's wheel stopped on a 1-player minigame of MP1's, which pays coins and has no item
s32 mpu_roulette_fill(s32 category, s32 want, const u8* mp3, s32 mp3_count, s32* picks) {
    s32 lab[20], i;
    if (category == 3 && mpu_boss && mpu_lab_get(lab) && lab[15] == 5) { // tests: the boss on every row
        for (i = 0; i < want; i++) picks[i] = MPU_STAR_BATTLE;
        return want;
    }
    return draw_kind(mpu_wheel_all && category == 3 ? WHEEL_ALL : category, want, mp3, mp3_count, picks);
}
// A pick's own number if it is MP3's, else 0, and its name. The spaces after it move the name, which stands in the row's
// middle, to the left of the logo at the row's end (ultimate_roulette.c).
s32 mpu_roulette_mp3(s32 pick, char* name, s32 size) {
    s32 k;
    wheel_name(sMpuMinigames[pick].title, name, size - 6);
    for (k = 0; name[k]; k++) {}
    for (size = k + 6; k < size - 1; k++) name[k] = ' ';
    name[k] = 0;
    return sMpuMinigames[pick].game == 3 && !mpu_wheel_all && pick != MPU_STAR_BATTLE ? sMpuMinigames[pick].id : 0;
}
s32 mpu_roulette_game(s32 pick) { return sMpuMinigames[pick].game; } // the game a pick is from
void mpu_roulette_chosen(s32 category, s32 slot) { // the wheel has stopped
    if (slot < 0 || slot >= 5) return;
    sNoPrize = category == 3 && !mpu_wheel_all && sSlotPick[slot] >= 0 && sMpuMinigames[sSlotPick[slot]].type == 8;
    recent_add(mpu_wheel_all && category == 3 ? WHEEL_ALL : category, sSlotPick[slot]);
}
// MBItemFindEmpty as it was (the first free place of a player's three items, -1 none). The board asks for it as it gives
// what an item minigame won (10C230.c, mbGameMode 17): nothing after a 1-player minigame of MP1's.
extern s32 mbGameMode;
s32 MBItemFind(s32 player, s32 item);
RECOMP_PATCH s32 MBItemFindEmpty(s32 player) {
    if (player == -1) player = GwSystem.current_player_index;
    if (sNoPrize && mbGameMode == 0x11 && player == GwSystem.current_player_index) {
        sNoPrize = 0;
        GwPlayer[player].bonusCoin = -1;
    }
    return MBItemFind(player, -1);
}
#define MPU_LIST_DUEL 4
#define MPU_LIST_ITEM 5

// MP2's item (0 Mushroom, 1 Skeleton Key, 2 Plunder Chest, 3 Bowser Bomb, 4 Dueling Glove, 5 Warp Block, 6 Golden
// Mushroom, 7 Boo Bell, 8 Bowser Suit, 9 Magic Lamp) as MP3's. The Bowser Bomb is Ultimate's own
// item 21 (ultimate_items.c).
s32 mpu_items_out_mp2(void); // ultimate_items.c
s32 mp2_item_to_mp3(s32 item) {
    static const s8 map[10] = { 0, 1, 6, 21, 8, 5, 10, 11, 13, 14 };
    return (item >= 0 && item < 10) ? map[item] : -1;
}

// An MP2 minigame a board calls for, on this engine (ultimate_vm.c): a scene like the board's own ones. 0 if it isn't there.
static s32 vm_board_start(const MpuMinigame* mg, s32 what, s32 type, const s32* groups) {
    s32 k;
    if (mg->game == 3 || !mpu_vm_games()) return 0;
    sVmFor = what;
    mpu_vm_lone(what == 2 || type == 8);
    sMiniType = type;
    sVmPlayer = GwSystem.current_player_index;
    for (k = 0; k < 4; k++) {
        sVmCoins[k] = GwPlayer[k].coin;
        sVmGroups[k] = GwPlayer[k].group;
        GwPlayer[k].group = groups[k];
        GwPlayer[k].gameCoin = GwPlayer[k].bonusCoin = 0;
    }
    _ClearFlag(0xC);
    mpu_vm_items(what == 2 ? mpu_items_out_mp2() : 0);
    mpu_vm_minigame(mg->game, mg->game == 1 ? mp1_overlay(mg->id) : mp2_overlay(mg->id), mg->id, !GwSystem.show_minigame_explanations); // (MP3's: 1 hides them)
    return 1;
}
s32 mp2_item_to_mp3(s32 item);
static void vm_board_done(s32 how, const s32* coins, const s32* bonus) {
    s32 k, won[4];
    const s32 what = sVmFor;
    omOvlHisData* h;
    sVmFor = 0;
    mpu_lab_log(3, what, how);
    GwSystem.current_player_index = sVmPlayer;
    for (k = 0; k < 4; k++) {
        // What it gave and took, a prize's number not among it: the rest is as before it.
        won[k] = GwPlayer[k].coin - sVmCoins[k] + coins[k] + (how || what != 1 ? 0 : bonus[k]);
        if (sVmCoins[k] + won[k] < 0) won[k] = -sVmCoins[k];
        GwPlayer[k].coin = sVmCoins[k];
        GwPlayer[k].group = sVmGroups[k];
        GwPlayer[k].gameCoin = GwPlayer[k].bonusCoin = 0;
    }
    h = &omovlhis[omovlhisidx];
    if (what == 1) { // MP3's results, then the board
        for (k = 0; k < 4; k++) {
            if (sMiniType == 3) GwPlayer[k].bonusCoin = bonus[k];
            else GwPlayer[k].gameCoin = won[k];
        }
        h->overlayID = sMiniType == 3 ? OVL_MGRESULTBATTLE : OVL_MGRESULTBOARD;
        h->event = 0;
        h->stat = 0x12;
    } else {
        for (k = 0; k < 4; k++) {
            if (what == 2) GwPlayer[k].coin = sVmCoins[k] + won[k] > 999 ? 999 : sVmCoins[k] + won[k];
            else GwPlayer[k].bonusCoin = bonus[k] == 0 ? 10 : 0; // a duel's winner
        }
        if (what == 2) {
            GwPlayer[sVmPlayer].bonusCoin = mp2_item_to_mp3(bonus[sVmPlayer]);
            mpu_lab_log(2, 300 + bonus[sVmPlayer], GwPlayer[sVmPlayer].bonusCoin);
        }
        h = &omovlhis[--omovlhisidx];
    }
    omOvlGotoEx(h->overlayID, h->event, h->stat);
}

// An MP2 item minigame from the item roulette: the player whose turn it is plays it (the helper; the others watch),
// coins it moved are theirs, and its prize is put where MP3's item minigames leave theirs (bonusCoin), which the board
// gives the player as it comes back (mbGameMode 17). 1 if played (the board is then gone back to), 0 if not (no helper:
// the slot's MP3 item minigame plays).
static s32 board_foreign_item(s32 i) {
    const MpuMinigame* mg = &sMpuMinigames[i];
    s32 req[26];
    s32 res[9];
    s32 k, cur = GwSystem.current_player_index;
    mpu_lab_log(0, mg->game, mg->id);
    req[0] = mg->id;
    for (k = 0; k < 4; k++) {
        req[1 + k] = GwPlayer[k].chr;
        req[5 + k] = (GwPlayer[k].stat & PLAYER_IS_CPU) ? 1 : 0;
        req[9 + k] = GwPlayer[k].cpu_difficulty;
        req[13 + k] = k == cur ? 0 : 1;
        req[17 + k] = GwPlayer[k].coin;
        req[21 + k] = GwPlayer[k].star;
    }
    req[25] = cur;
    if (vm_board_start(mg, 2, MPU_LIST_ITEM, req + 13)) return 3;
    if (!mpu_foreign_minigame(mg->game, req, res)) {
        return 0;
    }
    mpu_lab_log(3, res[0], res[1]);
    for (k = 0; k < 4; k++) {
        s32 c = GwPlayer[k].coin + res[1 + k];
        GwPlayer[k].coin = c < 0 ? 0 : c > 999 ? 999 : c;
    }
    GwPlayer[cur].bonusCoin = mp2_item_to_mp3(res[5 + cur]);
    mpu_lab_log(2, 300 + res[5 + cur], GwPlayer[cur].bonusCoin);
    return 1;
}

// An MP2 duel from the duel wheel: the players as the board grouped them (0 the challenger, 1 the challenged, 2 the
// others), its winner marked the way MP3's duels leave it (bonusCoin 10, none a draw), which the board pays the stakes
// by when gone back to (MBKettouResultExec). 0 if it couldn't be played (the slot's MP3 duel plays).
static s32 board_foreign_duel(s32 i) {
    const MpuMinigame* mg = &sMpuMinigames[i];
    s32 req[26];
    s32 res[9];
    s32 k;
    mpu_lab_log(0, mg->game, mg->id);
    req[0] = mg->id;
    for (k = 0; k < 4; k++) {
        req[1 + k] = GwPlayer[k].chr;
        req[5 + k] = (GwPlayer[k].stat & PLAYER_IS_CPU) ? 1 : 0;
        req[9 + k] = GwPlayer[k].cpu_difficulty;
        req[13 + k] = GwPlayer[k].group;
        req[17 + k] = GwPlayer[k].coin;
        req[21 + k] = GwPlayer[k].star;
    }
    req[25] = GwSystem.current_player_index;
    if (vm_board_start(mg, 3, MPU_LIST_DUEL, req + 13)) return 3;
    if (!mpu_foreign_minigame(mg->game, req, res)) {
        return 0;
    }
    mpu_lab_log(3, res[0], res[1]);
    for (k = 0; k < 4; k++) {
        GwPlayer[k].gameCoin = 0;
        GwPlayer[k].bonusCoin = res[5 + k] == 0 ? 10 : 0;
    }
    return 1;
}

s32 mpu_wheel_all; // a Mini-Game space's wheel (ultimate_boards.c minigame_event): minigames of several kinds
static s32 slot_picked(void) {
    s32 slot;
    for (slot = 0; slot < 5; slot++) {
        if (sSlotMp3[slot] == GwSystem.minigame_index) return sSlotPick[slot];
    }
    return -1;
}

s32 mpu_wheel_alone(void) { // one of MP1's 1-player ones: who landed there alone
    s32 i = slot_picked();
    return i >= 0 && sMpuMinigames[i].type == 8;
}

// Has a Mini-Game space's wheel nothing but 1-player ones?
s32 mpu_wheel_only_alone(void) {
    s32 i;
    drawn_from(WHEEL_ALL, source_of(WHEEL_ALL), NULL, 0);
    for (i = 0; i < sDrawnCount; i++) if (sMpuMinigames[sDrawn[i]].type != 8) return 0;
    return sDrawnCount > 0;
}

// The teams for the wheel's pick: the player who landed there is the one alone, or has a partner drawn.
void mpu_wheel_all_groups(s32 cur) {
    s32 i = slot_picked(), k, type, mate = (cur + 1 + rand8() % 3) & 3;
    if (i < 0) return;
    type = sMpuMinigames[i].type;
    for (k = 0; k < 4; k++) {
        GwPlayer[k].group = type == 1 ? k != cur : type == 2 ? k != cur && k != mate : k;
    }
}

static s32 board_foreign_minigame(s32* ovl, u16* stat) {
    s32 type, i;
    const MpuMinigame* mg;
    s32 req[26];
    s32 res[9];
    s32 slot, from_slot;

    if (GwSystem.minigame_index < 1) return 0;
    mpu_lab_log(2, 1000 + GwSystem.minigame_index, D_800A6D44_main[GwSystem.minigame_index - 1].minigameType);
    // The roulette's slot it stopped on (its draw shown there), else a draw now (battles, other callers).
    for (slot = 0; slot < 5; slot++) {
        if (sSlotMp3[slot] == GwSystem.minigame_index) break;
    }
    i = slot < 5 ? sSlotPick[slot] : -1;
    from_slot = slot < 5;
    if (from_slot) {
        for (slot = 0; slot < 5; slot++) mpu_roulette_set(slot, -1, -1);
        if (i >= 0 && sMpuMinigames[i].game != 3 && sMpuMinigames[i].type == MPU_LIST_ITEM) {
            s32 r = board_foreign_item(i);
            return r == 1 ? 2 : r;
        }
        if (i >= 0 && sMpuMinigames[i].game != 3 && sMpuMinigames[i].type == MPU_LIST_DUEL) {
            s32 r = board_foreign_duel(i);
            return r == 1 ? 2 : r;
        }
    }
    type = list_type_of_mp3(D_800A6D44_main[GwSystem.minigame_index - 1].minigameType);
    if (type < 0 && from_slot && i >= 0) type = sMpuMinigames[i].type == 7 ? 0 : sMpuMinigames[i].type; // (a Mini-Game space's)
    if (type < 0) return 0;
    if (from_slot) {
        if (i < 0 || (sMpuMinigames[i].game == 3 && sMpuMinigames[i].id == GwSystem.minigame_index)) return 0; // the slot's MP3 minigame
    } else {
        i = draw_of_type(type);
        if (i < 0) return 0;
    }
    if (from_slot && sNoPrize) { // as a Mini-Game space's (ultimate_boards.c minigame_event)
        for (slot = 0; slot < 4; slot++) GwPlayer[slot].group = slot;
        D_800D1360.unk_20 = 0xA;
    }
    mg = &sMpuMinigames[i];
    if (i == MPU_STAR_BATTLE) {
        mpu_lab_log(0, 3, mg->id);
        star_begins(2);
        return 4;
    }
    if (mg->game == 3) {
        // MP3's own drawn: that one, through the instructions as usual (MP3's board picks avoid repeats; this doesn't).
        GwSystem.minigame_index = mg->id;
        mpu_lab_log(0, 3, mg->id);
        return 0;
    }
    mpu_lab_log(0, mg->game, mg->id);
    req[0] = mg->id;
    for (i = 0; i < 4; i++) {
        req[1 + i] = GwPlayer[i].chr;
        req[5 + i] = (GwPlayer[i].stat & PLAYER_IS_CPU) ? 1 : 0;
        req[9 + i] = GwPlayer[i].cpu_difficulty;
        req[13 + i] = helper_group(type, i);
        req[17 + i] = GwPlayer[i].coin;
        req[21 + i] = GwPlayer[i].star;
    }
    req[25] = GwSystem.current_player_index;
    if (vm_board_start(mg, 1, type, req + 13)) return 3;
    if (!mpu_foreign_minigame(mg->game, req, res)) {
        return 0; // no helper or ROM: MP3's own minigame
    }
    mpu_lab_log(3, res[0], res[1]);
    for (i = 0; i < 4; i++) {
        if (type == 3) {
            GwPlayer[i].gameCoin = 0;
            GwPlayer[i].bonusCoin = res[5 + i];
        } else {
            s32 c = res[1 + i];
            if (GwPlayer[i].coin + c < 0) c = -GwPlayer[i].coin;
            GwPlayer[i].gameCoin = c;
            GwPlayer[i].bonusCoin = 0;
        }
    }
    *ovl = type == 3 ? OVL_MGRESULTBATTLE : OVL_MGRESULTBOARD;
    *stat = 0x12;
    return 1;
}

// Chance Time from any of the games: when a board calls MP3's (chancetime 0x6A), one of the three games' is drawn (or the party's choice). MP1's
// is a scene of the board's (2: ultimate_vm.c). MP2's plays through its helper with the board's coins, stars and the player who hit it, the coins'
// change and the stars after it come back, and the board goes on as when MP3's returns. 1 if MP2's was played.
#define OVL_CHANCETIME 0x6A
#define MP2_CHANCE_TIME 58
void mpu_vm_guest(s32 game);
static s32 board_foreign_chance_time(void) {
    s32 lab[20];
    s32 game = 1 + rand8() % 3;
    if (mpu_mushrooms_word >> 2 & 3) game = mpu_mushrooms_word >> 2 & 3; // (Board Changes: Chance Time From)
    if (mpu_lab_get(lab) && lab[15] != 0) game = lab[15];
    if (game == 3) return 0;
    mpu_vm_guest(game);
    return 2;
}

// An MP2 board's own opening (user: MP1/MP2 boards keep their intros): where the board calls MP3's (opboard, 0x53),
// the MP2 helper plays MP2's (request 1000 + MP2's board: the story, the turn order roll, 10 coins each) and stops
// where the board would show the first star; its result: coins, and bonus[k] the player going k-th. The players'
// slots are then put in that order, as MP3's opening does (slot 0 plays first), with its 10 coins and its stat bit 4.
#define OVL_OPENING 0x53
s32 mpu_vm_opening(void);
s32 mpu_vm_ending(void);
static s32 board_foreign_opening(void) {
    s32 req[26];
    s32 res[9];
    s32 k;
    u8 old[4][0x38];
    s32 mp1 = mpu_board > 6;
    if (mpu_board < 0 || mpu_board > 14) return 0;
    if (mpu_lab_get(req) && (req[17] & 192)) { // tests: straight to the first turn, in the order they are
        for (k = 0; k < 4; k++) {
            GwPlayer[k].coin = 50;
            GwPlayer[k].stat |= 4;
        }
        return 1;
    }
    if (mpu_board == 0) return 0;
    req[0] = 1000 + (mp1 ? mpu_board - 7 : mpu_board - 1);
    for (k = 0; k < 4; k++) {
        req[1 + k] = GwPlayer[k].chr;
        req[5 + k] = (GwPlayer[k].stat & PLAYER_IS_CPU) ? 1 : 0;
        req[9 + k] = GwPlayer[k].cpu_difficulty;
        req[13 + k] = 0;
        req[17 + k] = 0;
        req[21 + k] = 0;
    }
    req[25] = 0;
    if (!mpu_foreign_minigame(mp1 ? 1 : 2, req, res)) return 0;
    for (k = 0; k < 4; k++) {
        if (res[5 + k] < 0 || res[5 + k] > 3) return 0;
    }
    for (k = 0; k < 4; k++) {
        u8* src = (u8*)&GwPlayer[k];
        s32 b;
        for (b = 0; b < 0x38; b++) old[k][b] = src[b];
    }
    for (k = 0; k < 4; k++) {
        u8* dst = (u8*)&GwPlayer[k];
        s32 b;
        for (b = 0; b < 0x38; b++) dst[b] = old[res[5 + k]][b];
        GwPlayer[k].coin = res[1 + res[5 + k]];
        GwPlayer[k].stat |= 4;
    }
    mpu_lab_log(2, 6000 + res[5 + 0] * 1000 + res[5 + 1] * 100 + res[5 + 2] * 10 + res[5 + 3], GwPlayer[0].coin);
    return 1;
}

// An MP2 board's ending: the MP2 helper plays MP2's own (the stars' count, the bonus stars, the winner and the board's
// story) with the players' coins and stars, in place of MP3's (boardresult); then the title.
static s32 board_foreign_ending(void) {
    s32 req[50];
    s32 res[9];
    s32 k;
    s32 mp1 = mpu_board > 6;
    if (mpu_board < 1 || mpu_board > 14) return 0;
    req[0] = 1200 + (mp1 ? mpu_board - 7 : mpu_board - 1);
    for (k = 26; k < 50; k++) req[k] = 0;
    for (k = 0; k < 4; k++) {
        // What the bonus stars go by: coins won in minigames, the most held, happening spaces landed on.
        req[33 + k] = GwPlayer[k].gamePrize;
        req[37 + k] = GwPlayer[k].coinPrize;
        req[41 + k] = GwPlayer[k].stats.prize.hatenaPrize;
    }
    for (k = 0; k < 4; k++) {
        req[1 + k] = GwPlayer[k].chr;
        req[5 + k] = (GwPlayer[k].stat & PLAYER_IS_CPU) ? 1 : 0;
        req[9 + k] = GwPlayer[k].cpu_difficulty;
        req[13 + k] = 0;
        req[17 + k] = GwPlayer[k].coin;
        req[21 + k] = GwPlayer[k].star;
    }
    req[25] = 0;
    if (!mpu_foreign_minigame(mp1 ? 1 : 2, req, res)) return 0;
    for (k = 0; k < 4; k++) {
        GwPlayer[k].coin = res[1 + k];
        GwPlayer[k].star = res[5 + k];
    }
    mpu_lab_log(2, 8000 + mpu_board, GwPlayer[0].star);
    return 1;
}

// The Bowser space: MP2's (a scene of the board's, ultimate_vm.c) or MP3's, as the party's option says; both: either.
#define OVL_KOOPA 0x50
void mpu_items_game(s32 minigame); // ultimate_items.c
#define OVL_LAST5 0x51
s32 mpu_vm_last5(void);
void mpu_vm_guest_bowser(void);
s32 mpu_bomb_fs(void);
static s32 board_foreign_bowser(void) {
    s32 lab[20], kind = mpu_extras >> 5 & 3;
    if (kind == 0) kind = 1 + (rand8() >> 4 & 1);
    if (mpu_lab_get(lab) && lab[15] >= 2) kind = lab[15] - 1;
    if (kind != 1 || mpu_bomb_fs() == 0) return 0;
    mpu_vm_guest_bowser();
    return 1;
}

RECOMP_PATCH s32 omOvlCallEx(s32 ovlID, s16 event, u16 stat) {
    s32 lab[26];
    omOvlHisData* history;

    if (omovlhisidx >= ARRAY_COUNT(omovlhis)) {
        return FALSE;
    }
    if (ovlID == OVL_BOARDRESULT && sBoardChosen != 0) { // MP3's own "Bonus" of the board (hidden blocks go by it too, so not before)
        if (mpu_extras & 1) GWBoardFlagClear(0xF);
        else GWBoardFlagSet(0xF);
    }
    if (ovlID == OVL_BOARDRESULT && mpu_vm_ending()) {
        ovlID = OVL_BOARD_FIRST;
        event = 5;
        stat = 0x192; // with the boards' shared code
    } else if (ovlID == OVL_BOARDRESULT && board_foreign_ending()) {
        mpu_reset_to_title();
        return TRUE;
    }
    if (ovlID == OVL_OPENING && sDebugLast5) {
        sDebugLast5 = 0;
        GwSystem.current_turn = GwSystem.total_turns - 4;
        ovlID = OVL_LAST5;
    }
    if (ovlID == OVL_OPENING && !(mpu_lab_get(lab) && (lab[17] & 192)) && mpu_vm_opening()) {
        ovlID = OVL_BOARD_FIRST; // MP1's, in its own words, run by the board's overlay (ultimate_vm.c)
        event = 5;
    } else if (ovlID == OVL_OPENING && board_foreign_opening()) {
        // As if the opening had returned: back into the board (omOvlReturnEx(1)'s way).
        omOvlGotoEx(omovlhis[omovlhisidx].overlayID, omovlhis[omovlhisidx].event, omovlhis[omovlhisidx].stat);
        return TRUE;
    }
    if (ovlID == OVL_LAST5 && mpu_vm_last5()) {
        ovlID = OVL_BOARD_FIRST;
        event = 5;
        stat = 0x192;
    }
    if (ovlID == OVL_KOOPA && (omovl == OVL_BOARDCALL || (omovl >= OVL_BOARD_FIRST && omovl <= OVL_BOARD_LAST)) && board_foreign_bowser()) {
        ovlID = OVL_BOARD_FIRST;
        event = 5;
        stat = 0x192;
    }
    if (ovlID == OVL_CHANCETIME) {
        mpu_lab_log(2, 200 + omovl, stat);
        s32 played = 0;
        if (omovl == OVL_BOARDCALL || (omovl >= OVL_BOARD_FIRST && omovl <= OVL_BOARD_LAST)) played = board_foreign_chance_time();
        if (played == 2) { // in its own words, as a scene of the board's overlay (ultimate_vm.c)
            ovlID = OVL_BOARD_FIRST;
            event = 5;
            stat = 0x192;
        } else if (played) {
            // As if Chance Time had returned at once: back into the caller the way omOvlReturnEx(1) would.
            omOvlGotoEx(omovlhis[omovlhisidx].overlayID, omovlhis[omovlhisidx].event, omovlhis[omovlhisidx].stat);
            return TRUE;
        }
    }
    if (ovlID == OVL_INST && (omovl == OVL_BOARDCALL || (omovl >= OVL_BOARD_FIRST && omovl <= OVL_BOARD_LAST))) {
        mpu_lab_log(2, 100 + omovl, stat);
        const s32 played = board_foreign_minigame(&ovlID, &stat);
        if (played == 3) { // on this engine: a scene of the board's overlay
            ovlID = OVL_BOARD_FIRST;
            event = 5;
            stat = 0x192;
        } else if (played == 4) { // the Millennium Star: no page of rules; MP3's results after it, as its instructions would leave them
            history = &omovlhis[++omovlhisidx];
            history->overlayID = OVL_MGRESULTBOARD;
            history->event = 0;
            history->stat = 0x12;
            ovlID = OVL_STARDUST;
            event = 0;
            stat = 0x14;
        } else if (played == 2) {
            // An MP2 item minigame or duel played: back into the board as after MP3's (it gives the prize or the stakes).
            omOvlGotoEx(omovlhis[omovlhisidx].overlayID, omovlhis[omovlhisidx].event, omovlhis[omovlhisidx].stat);
            return TRUE;
        }
    }
    if (ovlID == OVL_INST) mpu_items_game(omovl == OVL_BOARDCALL || (omovl >= OVL_BOARD_FIRST && omovl <= OVL_BOARD_LAST) ? GwSystem.minigame_index : 0);
    history = &omovlhis[++omovlhisidx];
    history->overlayID = ovlID;
    history->event = event;
    history->stat = stat;
    omOvlGotoEx(ovlID, event, stat);
    return TRUE;
}
