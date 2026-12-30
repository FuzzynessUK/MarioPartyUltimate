#include "patches.h"
#include "game/board.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/ovl_80.h"
ROLLBACK_STATE_BEGIN // (what this file keeps is the game's state)

// Mario Party Ultimate: the Bowser Bomb, Mario Party 2's item Mario Party 3 hasn't, as item 21 (19 and 20 are the shops'
// Item Bags in MP3's picture table). It can't be used by hand: what it does is patches/ultimate_boards.c's bomb_round.
// Here: its small picture among the panels', its description, its place in Baby Bowser's shop (Chilly Waters' tables, on
// MP2's boards only) and among the items Baby Bowser's item space gives there. MP3's own boards never have it.
// us.toml's hooks do its price, its big picture and choosing it (tables in the overlays that end before it); its
// pictures are MP2's, made MP3's sizes by src/game/ultimate_roms.cpp.

#define ITEM_BOWSER_BOMB 21
#define BOMB_SMALL_PICTURE 0x03000001

extern s32 mpu_board;
s32 mpu_bomb_fs(void);
void mpu_bomb_set(s32 sprite, s32 (*use)(void));

void* DataRead(s32 file);
s16 func_80055810_main(void* data);
void HuSprKill(s16 sprite);
s32 MBRand(f32 max);
void MBDlgWinExec(s16 who, s32 mes);
void func_8005FBF8_main(s16 win, s32 a, s32 b, s32 c);
void func_8005B43C_main(s16 win, s32 mes, s32 a, s32 b);
void func_80061388_main(s16 win);
void func_8005F364_main(s16 win);
void func_8005D294_main(s16 win);
void func_80061934_main(s16 win, s16 who);
void* func_800E210C_shared_board(s32 button, s16 x, s16 y);
void MBHelpWinKill(void* win);

s32 mpu_dark_on(void);
s32 mpu_items_bomb(void) {
    return (mpu_board >= 1 && mpu_board <= 6 && mpu_bomb_fs() != 0) || mpu_dark_on(); // (MP3's boards: with Baby Bowser's black star there)
}

extern s16 D_800CC4A0_main; // a computer player's turn may still use an item
extern s32 (*D_80102BC4_shared_board)(void);

// Would the player's use of an item only be the bomb's?
static s32 only_bombs(void) {
    s32 i, held = 0;
    for (i = 0; i < 3; i++) {
        s32 item = GwPlayer[GwSystem.current_player_index].itemNo[i];
        if (item >= 0 && item != ITEM_BOWSER_BOMB) return 0;
        if (item == ITEM_BOWSER_BOMB) held = 1;
    }
    return held;
}

// Computer players: with nothing but the bomb, no item (they would choose it again and again).
// Nor where the board's own choice falls on the bomb beside another item: it can't be used, and the same slot is tried for ever.
RECOMP_PATCH s32 MBComItemDecide(void) {
    s32 slot, i, bombs = 0;
    if (only_bombs()) return -1;
    for (i = 0; i < 3; i++) { // (its place looks empty while the board's own code chooses among the others)
        if (GwPlayer[GwSystem.current_player_index].itemNo[i] != ITEM_BOWSER_BOMB) continue;
        GwPlayer[GwSystem.current_player_index].itemNo[i] = -1;
        bombs |= 1 << i;
    }
    slot = D_80102BC4_shared_board();
    for (i = 0; i < 3; i++) if (bombs >> i & 1) GwPlayer[GwSystem.current_player_index].itemNo[i] = ITEM_BOWSER_BOMB;
    if (slot >= 0 && slot < 3 && GwPlayer[GwSystem.current_player_index].itemNo[slot] == ITEM_BOWSER_BOMB) return -1;
    return slot;
}

static s32 bomb_use(void) {
    if (GwPlayer[GwSystem.current_player_index].stat & 1) { // a computer player: that was its item for the turn
        D_800CC4A0_main = 0;
        return 0;
    }
    MBDlgWinExec(-1, (s32)"\x0b" "You can\\t use a \x03\x0f" "Bowser Bomb\x16\x19 here\x85\n"
                          "It goes off by itself at the\nend of the turn\x85\x19\xff");
    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// The panels' small pictures (MBStatusAnimCreate and MBStatusAnimKill as they are, with one more).
extern s16 D_80105588_shared_board[];
extern s32 D_801019D0_shared_board[];
extern s32 D_80101944_shared_board[];
static s16 sBombSprite = -1;

// The players' names by their panels, in a match (src/game/ultimate_names.inl draws them): a fifteenth member of each
// panel's group, which comes, goes and moves with the panel's back: above the upper two, under the lower two.
void* HuMemAlloc(s32 size);
void HuMemFree(void* data);
s32 mpu_name_key(s32 pad);
s32 mpu_name_picture(s32 pad, u8* out);
#define NAME 14
#define ROW 15
#define NAME_SCALE (1.0f / 4.0f)
#define NAME_Y 24
static s16 sNamePicture[4] = { -1, -1, -1, -1 };
static s32 sNameKey[4] = { -1, -1, -1, -1 };
static Process* sNames;

// The Bonus Star helper (Game Options; in a match the host's word): a row by each panel with what the three bonus stars go by,
// the "?" spaces landed on, the most coins held and the coins won in minigames, the leaders' in gold. One member more, drawn by
// src/game/ultimate_names.inl too: above the upper two panels, under the lower two, its right edge the panel's. With names in
// the match it is a slim one at the picture's edge, and the names stand between.
void mpu_bonus_art(s32 which, void* file);
s32 mpu_bonus_picture(s32 key, u8* out); // the size; key: slim 1 | gold 3 | "?" 7 | most coins 10 | won 10 bits
s32 mpu_bonus_on(void);
extern s32 mpu_extras; // (1: a party without bonus stars has no such row)
#define ROW_SCALE (1.0f / 3.0f)
static s16 sRowPicture[4] = { -1, -1, -1, -1 };
static s32 sRowKey[4] = { -1, -1, -1, -1 };
static s32 sRowSlim;

// (MBStatusBackSprCreate as it is, with one member more)
RECOMP_PATCH void MBStatusBackSprCreate_00107990(s32 player) {
    s16 group = HuSprGrpCreate(16, 2);
    mbStatusData[player].playerIndex = group;
    func_80055024_main(group, 0, D_80105588_shared_board[0], 0);
    HuSprPriSet(group, 0, player * 5 + 0x4790);
    HuSprAttrSet(group, 0, 0x1000);
    func_80054904_main(group, 0, 0, 0);
    HuSprAttrSet(group, NAME, 0x8000);
    HuSprAttrSet(group, ROW, 0x8000);
}

static void name_set_in(s16 group, s32 member, s32 i, s32 key) {
    s32 pad = GwPlayer[i].pad, size;
    u8* data;
    sNameKey[i] = key;
    HuSprAttrSet(group, member, 0x8000);
    HuSprGrpData[group]->members[member]->unk_84 = NULL;
    if (sNamePicture[i] != -1) HuSprKill(sNamePicture[i]);
    sNamePicture[i] = -1;
    if (key < 0) return;
    size = mpu_name_picture(pad, NULL);
    data = size > 0 ? HuMemAlloc(size) : NULL;
    if (data == NULL) return;
    mpu_name_picture(pad, data);
    sNamePicture[i] = func_80055810_main(data);
    HuMemFree(data);
    func_80055024_main(group, member, sNamePicture[i], 0);
    HuSprPriSet(group, member, i * 5 + 0x478E);
    HuSprAttrSet(group, member, 0x9000);
}
static void name_set(s32 i, s32 key) {
    name_set_in(mbStatusData[i].playerIndex, NAME, i, key);
}
// The panels one under the other (the last five turns' standings): each name above its own panel, or the second of the upper
// two and the first of the lower two stood on each other between them.
static s32 names_in_column(void) {
    s32 i;
    for (i = 1; i < 4; i++) if (mbStatusData[i].xPos != mbStatusData[0].xPos) return 0;
    return 1;
}
static s32 panel_away(s32 i, HuSprGrp* panel) { // hidden, whole or but for its back
    return mbStatusData[i].uiVisible & 1 || (panel->members[0]->unk_5C | panel->members[1]->unk_5C) & 0x8000;
}
static void name_place(s32 i) {
    s16 group = mbStatusData[i].playerIndex;
    s32 above = i < 2 || names_in_column();
    HuSprGrp* panel = HuSprGrpData[group];
    HuSprite* back;
    s32 x = 0, y = (above ? -NAME_Y : NAME_Y) * 4; // (a member's place in its group is by its own scale)
    if (panel == NULL || panel->unk_0A <= NAME || sNamePicture[i] == -1) return;
    back = panel->members[0];
    if (panel_away(i, panel)) {
        HuSprAttrSet(group, NAME, 0x8000);
        return;
    }
    if (sRowPicture[i] != -1 && !names_in_column()) { // (in the middle of the row, close to the panel)
        x = 36;
        y = i < 2 ? -87 : 85;
    }
    if (panel->unk_08 == 0) { // (its items chosen from: every member at a place of the screen's)
        x = x / 4 + (s32)back->unk_48;
        y = y / 4 + (s32)back->unk_4C;
    }
    func_80054904_main(group, NAME, x, y);
    HuSprScaleSet(group, NAME, back->unk_50 * NAME_SCALE, back->unk_54 * NAME_SCALE);
    HuSprAttrReset(group, NAME, 0x8000);
}
static void row_set(s32 i, s32 key) {
    s16 group = mbStatusData[i].playerIndex;
    s32 size;
    u8* data;
    sRowKey[i] = key;
    HuSprAttrSet(group, ROW, 0x8000);
    HuSprGrpData[group]->members[ROW]->unk_84 = NULL;
    if (sRowPicture[i] != -1) HuSprKill(sRowPicture[i]);
    sRowPicture[i] = -1;
    if (key < 0) return;
    size = mpu_bonus_picture(key, NULL);
    data = size > 0 ? HuMemAlloc(size) : NULL;
    if (data == NULL) return;
    mpu_bonus_picture(key, data);
    sRowPicture[i] = func_80055810_main(data);
    HuMemFree(data);
    func_80055024_main(group, ROW, sRowPicture[i], 0);
    HuSprPriSet(group, ROW, i * 5 + 0x478F);
    HuSprAttrSet(group, ROW, 0x9000);
}
static void row_place(s32 i) {
    s16 group = mbStatusData[i].playerIndex;
    HuSprGrp* panel = HuSprGrpData[group];
    HuSprite* back;
    s32 x, y;
    if (panel == NULL || panel->unk_0A <= ROW || sRowPicture[i] == -1) return;
    back = panel->members[0];
    if (panel_away(i, panel) || names_in_column()) {
        HuSprAttrSet(group, ROW, 0x8000);
        return;
    }
    x = sRowSlim ? 27 : 3; // (thirds of the game's dots: its right edge the panel's)
    y = sRowSlim ? (i < 2 ? -88 : 87) : (i < 2 ? -77 : 77);
    if (panel->unk_08 == 0) {
        x = x / 3 + (s32)back->unk_48;
        y = y / 3 + (s32)back->unk_4C;
    }
    func_80054904_main(group, ROW, x, y);
    HuSprScaleSet(group, ROW, back->unk_50 * ROW_SCALE, back->unk_54 * ROW_SCALE);
    HuSprAttrReset(group, ROW, 0x8000);
}
static s32 most(s32 v, s32 top) { return v < 0 ? 0 : v > top ? top : v; }
static void rows_look(void) {
    s32 v[4][3], best[3] = { 1, 1, 1 }; // (nobody leads with none)
    s32 on = mpu_bonus_on() && !(mpu_extras & 1), i, k;
    for (i = 0; i < 4; i++) {
        v[i][0] = most(GwPlayer[i].stats.prize.hatenaPrize, 99);
        v[i][1] = most(GwPlayer[i].coinPrize, 999);
        v[i][2] = most(GwPlayer[i].gamePrize, 999);
        for (k = 0; k < 3; k++) if (v[i][k] > best[k]) best[k] = v[i][k];
    }
    sRowSlim = 0;
    for (i = 0; i < 4; i++) if (mpu_name_key(GwPlayer[i].pad) >= 0) sRowSlim = 1;
    for (i = 0; i < 4; i++) {
        HuSprGrp* panel = HuSprGrpData[mbStatusData[i].playerIndex];
        s32 key = -1;
        if (panel == NULL || panel->unk_0A <= ROW) continue;
        if (on) {
            key = sRowSlim << 30 | v[i][0] << 20 | v[i][1] << 10 | v[i][2];
            for (k = 0; k < 3; k++) if (v[i][k] == best[k]) key |= 1 << (27 + k);
        }
        if (key != sRowKey[i]) row_set(i, key);
        row_place(i);
    }
}
static void names_follow(void) {
    s32 i;
    while (1) {
        rows_look();
        for (i = 0; i < 4; i++) {
            s32 key = mpu_name_key(GwPlayer[i].pad);
            HuSprGrp* panel = HuSprGrpData[mbStatusData[i].playerIndex];
            if (panel == NULL || panel->unk_0A <= NAME) continue;
            if (key != sNameKey[i]) name_set(i, key);
            name_place(i);
        }
        HuPrcVSleep();
    }
}
// (as it is: how a panel's members are placed, 0 each by the screen, 2 by its back. The items' menu changes it as it opens and
// closes, after the names went their way: for a frame they stood by the other way, over the board.)
RECOMP_PATCH void func_800F6A88_shared_board(s16 group, u16 how) {
    s32 i;
    HuSprGrpData[group]->unk_08 = how;
    for (i = 0; sNames != NULL && i < 4; i++) if (mbStatusData[i].playerIndex == group) {
        name_place(i);
        row_place(i);
    }
}

// A duel board's two panels: the same, a thirtieth member of each one's group. A partner's card stands over or under its
// player's panel, or both, and the name then goes past it.
typedef struct {
    s8 unk_00[4];
    s16 group;
    s8 unk_06[0x66];
} DuelStatus; // 0x6C bytes
extern DuelStatus D_80105630_name_81[2];
extern Process* D_80105410_name_81;
extern s16 D_80105414_name_81[];
void func_800F6408_name_81(s32 player);
void func_800F6220_name_81(void);
void func_800F6F84_name_81(void);
#define DUEL_NAME 29
#define DUEL_CARD 25
static void duel_name_place(s32 i, HuSprGrp* panel) {
    s16 group = D_80105630_name_81[i].group;
    HuSprite* back = panel->members[0];
    s32 k, y = NAME_Y;
    if (sNamePicture[i] == -1) return;
    if (back->unk_5C & 0x8000) {
        HuSprAttrSet(group, DUEL_NAME, 0x8000);
        return;
    }
    for (k = 7; k < DUEL_NAME; k++) { // (the two cards' own)
        HuSprite* card = panel->members[k];
        if (card == NULL || card->unk_84 == NULL || (card->unk_5C & 0x8000)) continue;
        if (i == 0 ? card->unk_4C < -12.0f : card->unk_4C > 12.0f) {
            y += DUEL_CARD;
            break;
        }
    }
    func_80054904_main(group, DUEL_NAME, 0, (i == 0 ? -y : y) * 4);
    HuSprScaleSet(group, DUEL_NAME, back->unk_50 * NAME_SCALE, back->unk_54 * NAME_SCALE);
    HuSprAttrReset(group, DUEL_NAME, 0x8000);
}
static void duel_names_follow(void) {
    s32 i;
    while (1) {
        for (i = 0; i < 2; i++) {
            s32 key = mpu_name_key(GwPlayer[i].pad);
            HuSprGrp* panel = HuSprGrpData[D_80105630_name_81[i].group];
            if (panel == NULL || panel->unk_0A <= DUEL_NAME) continue;
            if (key != sNameKey[i]) name_set_in(D_80105630_name_81[i].group, DUEL_NAME, i, key);
            duel_name_place(i, panel);
        }
        HuPrcVSleep();
    }
}
// (as it is, with one member more)
RECOMP_PATCH void func_800F55FC_name_81(s32 player) {
    s16 group = HuSprGrpCreate(30, 2);
    D_80105630_name_81[player].group = group;
    func_80055024_main(group, 0, D_80105414_name_81[0], 0);
    HuSprPriSet(group, 0, player * 5 + 0x4790);
    HuSprAttrSet(group, 0, 0);
    func_80054904_main(group, 0, 0, 0);
    HuSprAttrSet(group, DUEL_NAME, 0x8000);
    sNamePicture[player] = -1;
    sNameKey[player] = -1;
    if (player == 1) {
        sNames = omAddPrcObj(duel_names_follow, 0, 0x2000, 0);
        omPrcSetStatBit(sNames, 0x80);
    }
}
// (as it is, and the names away)
RECOMP_PATCH void func_800F64FC_name_81(void) {
    s32 i;
    if (sNames != NULL) HuPrcKill(sNames);
    sNames = NULL;
    for (i = 0; i < 2; i++) {
        func_800F6408_name_81(i);
        if (sNamePicture[i] != -1) HuSprKill(sNamePicture[i]);
        sNamePicture[i] = -1;
    }
    func_800F6220_name_81();
    HuPrcKill(D_80105410_name_81);
    func_800F6F84_name_81();
}

void mpu_items_game_over(void);
void mpu_items_board(void);
RECOMP_PATCH void MBStatusAnimCreate_00107DB0(void) {
    s16* spr = D_80105588_shared_board;
    s32 files[29];
    s32 i;
    mpu_items_game_over();
    mpu_items_board();
    files[0] = 0x13010F;
    for (i = 0; i < 4; i++) files[1 + i] = D_80101944_shared_board[GwPlayer[i].chr];
    files[5] = 0x130112;
    files[6] = 0x130111;
    files[8] = 0x130110;
    files[9] = 0x1300D1;
    for (i = 0; i < 19; i++) files[10 + i] = D_801019D0_shared_board[i];
    for (i = 0; i < 29; i++) {
        void* data;
        if (i == 7) continue;
        data = DataRead(files[i]);
        spr[i] = func_80055810_main(data);
        DataClose(data);
    }
    sBombSprite = -1; // (a party left by Main Menu never put its own away)
    if (mpu_items_bomb()) {
        void* data = DataRead(BOMB_SMALL_PICTURE);
        sBombSprite = func_80055810_main(data);
        DataClose(data);
        mpu_bomb_set(sBombSprite, bomb_use);
    }
    for (i = 0; i < 4; i++) {
        static const s32 art[4] = { 0x13000C, 0x130112, 0x130115, 0x130211 }; // "?", a panel's coin, VS, small numbers
        void* data = DataRead(art[i]);
        mpu_bonus_art(i, data);
        DataClose(data);
        sNamePicture[i] = sRowPicture[i] = -1;
        sNameKey[i] = sRowKey[i] = -1;
    }
    sNames = omAddPrcObj(names_follow, 0, 0x2000, 0);
    omPrcSetStatBit(sNames, 0x80);
}

RECOMP_PATCH void MBStatusAnimKill_00107F68(void) {
    s32 i;
    if (sNames != NULL) HuPrcKill(sNames);
    sNames = NULL;
    for (i = 0; i < 4; i++) {
        if (sNamePicture[i] != -1) HuSprKill(sNamePicture[i]); // (the panels are gone)
        if (sRowPicture[i] != -1) HuSprKill(sRowPicture[i]);
        sNamePicture[i] = sRowPicture[i] = -1;
    }
    for (i = 0; i < 29; i++) {
        if (i != 7) HuSprKill(D_80105588_shared_board[i]);
    }
    if (sBombSprite >= 0) {
        HuSprKill(sBombSprite);
        sBombSprite = -1;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The items' descriptions (MBItemDesc as it is, with one more after the Item Bag).
extern s32 D_801010F8_shared_board[];
extern s16 D_80101148_shared_board[];
extern s32 D_80100F90_shared_board;
extern u16 D_800C9520_main[];
static const char sBombText[] = "\x0b\x1a\x1a\x1a\x1a\x05\x0f" "Bowser Bomb\x16\x19\n"
    "\x1a\x1a\x1a\x1aIt goes off at the end\n\x1a\x1a\x1a\x1aof the turn\xc2 \x03\x0f" "Bowser\x16\x19 comes\n"
    "down the path and takes all the\ncoins of everyone he meets\xc2";

static s32 desc_mes(s32 at) { return at == 20 ? (s32)sBombText : D_801010F8_shared_board[at]; }
static s16 desc_who(s32 at) { return at == 20 ? 11 : D_80101148_shared_board[at]; }

RECOMP_PATCH void MBItemDesc_000F7E1C(void) {
    s32 player = (s32)HuPrcCurrentGet()->user_data;
    s32 pad = GwPlayer[player].pad;
    s32 count = mpu_items_bomb() ? 21 : 20;
    s32 at = 0;
    s16 size[2];
    s16 win;
    void* help[3];

    if (D_80100F90_shared_board != -1) {
        s8 item = GwPlayer[player].itemNo[D_80100F90_shared_board];
        if (item != -1) at = item == ITEM_BOWSER_BOMB ? 20 : item;
    }
    if (at >= count) at = 0;
    func_800604A8_main(size, 0x3E00, 0x3E0A);
    win = func_80061188_main(desc_who(at), 0xA0 - size[0] / 2, 0x3C, size[0], size[1], 0);
    func_8005FBF8_main(win, 1, 0xBC, 0xE7);
    func_8005B43C_main(win, desc_mes(at), -1, -1);
    func_80061388_main(win);
    help[0] = func_800E210C_shared_board(0x10, 0xA0, 0);
    help[1] = func_800E210C_shared_board(0x11, 0xAE, 0);
    help[2] = func_800E210C_shared_board(4, 0xBC, 0);
    while (!(D_800C9520_main[pad] & 0x4000)) {
        s32 was = at;
        if (D_800D0590_main[pad] & 1) at = (at + 1) % count;
        if (D_800D0590_main[pad] & 2) at = (at + count - 1) % count;
        if (at != was) {
            func_8005D294_main(win);
            func_8005B43C_main(win, desc_mes(at), -1, -1);
            func_80061934_main(win, desc_who(at));
        }
        HuPrcVSleep();
    }
    MBHelpWinKill(help[0]);
    MBHelpWinKill(help[1]);
    MBHelpWinKill(help[2]);
    func_80061A5C_main(win, 0);
    func_8005F364_main(win);
    omDelPrcObj(NULL);
}

// ---------------------------------------------------------------------------------------------------------------------
// The Item Pool (Board Changes): the items a party's host took out, a bit each from bit 7 of the mushroom spaces' word
// (0 to 18 as MP3 numbers them, then the bomb's); 0: every item, and everything here is as the games have it.
extern s32 mpu_mushrooms_word;
void mpu_items_out(s32 out);
#define ITEMS_RARE 15
extern s32 mpu_board, mpu_banks;
// What no board of Mario Party's has, by any way: the Skeleton Key (there is no locked gate), the Lucky Lamp
// (the user's rule; so is the Bowser Bomb's, mpu_items_bomb), the Koopa Kard without a bank.
static s32 items_useless(void) {
    if (mpu_board < 7 || mpu_board > 14) return 0;
    return 1 << 1 | 1 << 9 | (mpu_banks == 0 ? 1 << 15 : 0);
}
static s32 items_out(void) {
    s32 out = mpu_mushrooms_word >> 7 & 0xFFFFF;
    if ((~(out | items_useless()) & 0x7FFF) != 0) out |= items_useless(); // (a pool of nothing else keeps them)
    return out != 0 && !mpu_items_bomb() ? out | 1 << 19 : out;
}
static s32 item_in(s32 out, s32 item) {
    return !(out >> (item == ITEM_BOWSER_BOMB ? 19 : item) & 1);
}
// The same for MP2's item minigames, by MP2's numbers (ultimate_menu.c mp2_item_to_mp3); the bomb only where it can go off.
// With nothing of MP2's in the pool, all but the bomb.
s32 mpu_items_out_mp2(void) {
    static const s8 map[10] = { 0, 1, 6, ITEM_BOWSER_BOMB, 8, 5, 10, 11, 13, 14 };
    const s32 out = items_out(), bomb = mpu_items_bomb() ? 0 : 1 << 3;
    s32 i, two = bomb;
    for (i = 0; i < 10; i++) if (!item_in(out, map[i])) two |= 1 << i;
    return two == 0x3FF ? bomb : two;
}
// Any item of the pool a shop sells or a player can win, but `not`; -1: there is none.
static s32 item_any(s32 out, s32 not) {
    s32 i, n = 0, pick;
    for (i = 0; i <= ITEMS_RARE; i++) n += item_in(out, i < ITEMS_RARE ? i : ITEM_BOWSER_BOMB) && i != not;
    if (n == 0) return -1;
    pick = rand8() % n;
    for (i = 0; ; i++) if (item_in(out, i < ITEMS_RARE ? i : ITEM_BOWSER_BOMB) && i != not && pick-- == 0) return i < ITEMS_RARE ? i : ITEM_BOWSER_BOMB;
}

// The shops' stock and menus, in each of MP3's boards (MP1's and MP2's have Chilly Waters'): two shops (Toad's, Baby
// Bowser's) of seven items for each of five stages of the game and player's place, dear ones after the 5 coin ones, the
// menu for each, and what an Item Bag may hold.
typedef struct { s8 stock[2][5][7]; u8 mid[0xC4 - 70]; u8 bag[2][10]; s32 menu[5][2]; } ShopTables;
static const u32 kShops[6] = { 0x8011E0A0, 0x8011D45C, 0x8011CF98, 0x8011C550, 0x8011EA00, 0x8011C790 };
static const s8 sStock[3][5][7] = {
    { { 0, 1, 4, 5, 10, 14, 19 }, { 0, 1, 4, 5, 10, 12, 19 }, { 0, 1, 4, 5, 10, 19, -1 }, { 0, 1, 4, 8, 10, 12, 19 }, { 0, 1, 8, 10, 12, 14, 19 } },
    { { 1, 2, 3, 6, 13, 11, 19 }, { 1, 2, 3, 6, 9, 13, 19 }, { 1, 2, 3, 7, 13, 19, -1 }, { 1, 3, 6, 7, 9, 13, 19 }, { 1, 3, 6, 7, 9, 11, 19 } },
    // Baby Bowser's on MP2's boards
    { { 1, 3, 6, ITEM_BOWSER_BOMB, 13, 11, 19 }, { 1, 3, 6, 9, ITEM_BOWSER_BOMB, 13, 19 }, { 1, 2, 3, 7, ITEM_BOWSER_BOMB, 13, 19 },
      { 1, 3, 6, 7, ITEM_BOWSER_BOMB, 13, 19 }, { 1, 3, 7, 9, ITEM_BOWSER_BOMB, 11, 19 } },
};
static const u8 sBag[2][10] = { { 0, 1, 4, 5, 8, 10, 12, 14, 15, 16 }, { 1, 2, 3, 6, 7, 9, 13, 11, 1, 1 } };
static char sMenu[2][5][400];

static char* put(char* to, const char* s) {
    while (*s) *to++ = *s++;
    return to;
}

static void shop_line(char** to, s32 item, s32 dear) {
    static const struct { s8 item, gap; const char* name; const char* price; } kLines[] = {
        { 0, 5, "Mushroom", " 5" }, { 1, 4, "Skeleton Key", " 5" }, { 2, 3, "Poison Mushroom", " 5" }, { 3, 1, "Reverse Mushroom", " 5" },
        { 4, 3, "Cellular Shopper", " 5" }, { 5, 5, "Warp Block", " 5" }, { 6, 4, "Plunder Chest", "10" }, { 7, 3, "Bowser Phone", "10" },
        { 8, 4, "Dueling Glove", "10" }, { 9, 4, "Lucky Lamp", "10" }, { 10, 2, "Golden Mushroom", "10" }, { 11, 6, "Boo Bell", "15" },
        { 12, 4, "Boo Repellant", "10" }, { 13, 4, "Bowser Suit", "10" }, { 14, 5, "Magic Lamp", "20" }, { 19, 6, "Item Bag", "30" },
        { ITEM_BOWSER_BOMB, 4, "Bowser Bomb", "30" },
    };
    char* p = *to;
    s32 i, k;
    for (i = 0; kLines[i].item != item; i++) {}
    p = put(p, "\x1a\x1a\x1a\x1a\x1a\x1a\x0c\x02");
    if (dear >= 0) {
        *p++ = 0x11 + dear;
        p = put(p, "\x19\x02");
    }
    *p++ = 0x0F;
    p = put(p, kLines[i].name);
    *p++ = 0x16;
    for (k = 0; k < kLines[i].gap; k++) *p++ = 0x0E;
    p = put(p, "\x19)x");
    p = put(p, kLines[i].price);
    p = put(p, "\r\n");
    *to = p;
}

// One stage's stock of what is in the pool: its own, with others of the pool put to it up to three; the Item Bag is last.
// The game reads the 5 coin ones first and has room for five dear ones.
static void stock_of(s8* to, const s8* own, s32 out) {
    s8 pick[7];
    s32 i, k, n = 0, at = 0;
    for (i = 0; i < 7; i++) if (own[i] >= 0 && own[i] != 19 && item_in(out, own[i])) pick[n++] = own[i];
    for (i = 0; i <= ITEMS_RARE && n < 3; i++) {
        const s32 item = i < ITEMS_RARE ? i : ITEM_BOWSER_BOMB;
        if (!item_in(out, item)) continue;
        for (k = 0; k < n && pick[k] != item; k++) {}
        if (k == n) pick[n++] = item;
    }
    for (i = 0; i < n; i++) if (pick[i] < 6) to[at++] = pick[i];
    for (i = 0; i < n; i++) if (pick[i] >= 6 && pick[i] != ITEM_BOWSER_BOMB) to[at++] = pick[i];
    for (i = 0; i < n; i++) if (pick[i] == ITEM_BOWSER_BOMB) to[at++] = pick[i]; // (as dear as the bag)
    to[at++] = 19;
    while (at < 7) to[at++] = -1;
}

extern u8 D_80101E70_shared_board[7][2]; // what a hidden item block has: the item, and its chance added to the ones before (the 7th is spare in MP3)
extern u16 D_80101C2C_shared_board[2][8]; // what a computer player buys on its way: the item,
extern s32 D_80101C4C_shared_board[2][8]; // ... and what is said of it
static const u8 sHidden[6] = { 1, 14, 15, 18, 17, 16 };
static const u8 sBuys[2][8] = { { 0, 1, 4, 5, 8, 10, 12, 14 }, { 1, 2, 3, 6, 7, 9, 13, 11 } };
static const s32 sSaid[2][8] = { { 0x3C23, 0x3C24, 0x3C27, 0x3C28, 0x3C2B, 0x3C2D, 0x3C2F, 0x3C31 }, { 0x3C24, 0x3C25, 0x3C26, 0x3C29, 0x3C2A, 0x3C2C, 0x3C2E, 0x3C30 } };

// The words for a hidden item block's items: MP3 has them by their place in its list, so an item that stands there now
// says its own name (us.toml's hooks); 0 as it is. The last is the bomb's picture.
s32 mpu_lab_get(s32* out);
void mpu_hidden_words(const u32* words);
static u32 sHiddenWords[8];
static const char* const sNamesOf[ITEMS_RARE + 4] = {
    "a Mushroom", "a Skeleton Key", "a Poison Mushroom", "a Reverse Mushroom", "a Cellular Shopper", "a Warp Block", "a Plunder Chest", "a Bowser Phone",
    "a Dueling Glove", "a Lucky Lamp", "a Golden Mushroom", "a Boo Bell", "a Boo Repellant", "a Bowser Suit", "a Magic Lamp", "a Koopa Kard", "a Barter Box",
    "a Lucky Charm", "a Wacky Watch" };
static void hidden_block(s32 out) {
    static const u8 chance[7] = { 67, 75, 80, 85, 90, 95, 100 }; // with the bomb: 5 of the key's 72
    s32 lab[20], i;
    const s32 bomb = mpu_items_bomb() && item_in(out, ITEM_BOWSER_BOMB);
    for (i = 0; i < 6; i++) {
        s32 item = sHidden[i];
        if (!item_in(out, item) && item_any(out, -1) >= 0) item = item_any(out, -1);
        D_80101E70_shared_board[i][0] = item;
        sHiddenWords[i] = item == sHidden[i] ? 0 : (u32)(item == ITEM_BOWSER_BOMB ? "a Bowser Bomb" : sNamesOf[item]);
        if (bomb) D_80101E70_shared_board[i][1] = chance[i];
    }
    if (bomb) {
        D_80101E70_shared_board[6][0] = ITEM_BOWSER_BOMB;
        D_80101E70_shared_board[6][1] = 100;
        if (mpu_lab_get(lab) && (lab[17] >> 25 & 7) == 4) for (i = 0; i < 6; i++) D_80101E70_shared_board[i][1] = 0; // (Debug Tests: the bomb)
    }
    sHiddenWords[6] = (u32)"a Bowser Bomb";
    sHiddenWords[7] = 0x03000000;
    mpu_hidden_words(sHiddenWords);
}

// Who is offered which of the five: a table before them, for each shop [early, middle, late][place]. MP3 sells the Magic Lamp
// to anyone early on and to all but the first in the middle. Board Changes' Early Magic Lamps off: nobody early on, and the
// third and fourth in the middle; the others get what MP3 has for the first (a Boo Repellant in its place).
s32 mpu_early_lamps;
static void lamps_later(const ShopTables* shop) {
    u8* who = (u8*)shop - 0x18; // (Toad's: Baby Bowser has no lamp)
    s32 i;
    if (mpu_early_lamps || who[4] != 1 || who[8] != 2 || who[9] != 3 || who[10] != 4 || who[11] != 4) return; // (no shop's here)
    for (i = 0; i < 6; i++) who[i] = 1;
}

void mpu_items_board(void) { // a board is there (again), with its tables as they are in the ROM
    const s32 out = items_out();
    ShopTables* to;
    s32 s, t, i, k;
    mpu_items_out(out);
    hidden_block(out);
    to = (ShopTables*)kShops[mpu_board == 0 && GwSystem.current_board_index < 6 ? GwSystem.current_board_index : 0];
    lamps_later(to);
    if (!out && !mpu_items_bomb()) return;
    for (s = out ? 0 : 1; s < 2; s++) for (t = 0; t < 5; t++) {
        char* p = put(sMenu[s][t], s == 0 ? "\x0b\x1a\x1a\x1a\x1aWhat \x0fitem\x16 can I get for you today\xc3\n" : "\x0b\x1a\x1a\x1a\x1aWhat\\ll it be\xc3\n");
        s32 dear = 0;
        stock_of(to->stock[s][t], sStock[s == 1 && mpu_items_bomb() ? 2 : s][t], out);
        for (i = 0; i < 7; i++) {
            const s32 item = to->stock[s][t][i];
            if (item >= 0) shop_line(&p, item, item < 6 ? -1 : dear++);
        }
        p = put(p, "\x1a\x1a\x1a\x1a\x1a\x1a\x0cItem Descriptions\r\n\x1a\x1a\x1a\x1a\x1a\x1a\x0c" "Back\r");
        *p = 0;
        to->menu[t][s] = (s32)sMenu[s][t];
    }
    if (!out) return;
    for (s = 0; s < 2; s++) for (i = 0, k = 0; i < 10; i++) {
        s32 n;
        to->bag[s][i] = sBag[s][i];
        if (item_in(out, sBag[s][i])) continue;
        for (n = 0; n < 10 && !item_in(out, sBag[s][k]); n++) k = (k + 1) % 10;
        if (n < 10) {
            to->bag[s][i] = sBag[s][k];
            k = (k + 1) % 10;
        } else if ((n = item_any(out, -1)) >= 0) to->bag[s][i] = n;
    }
    for (s = 0; s < 2; s++) for (i = 0; i < 8; i++) {
        s32 n, s2 = s;
        k = i;
        for (n = 0; n < 16 && !item_in(out, sBuys[s2][k]); n++) {
            k = (k + 1) % 8;
            if (n == 7) s2 ^= 1;
        }
        if (n == 16) s2 = s, k = i;
        D_80101C2C_shared_board[s][i] = sBuys[s2][k];
        D_80101C4C_shared_board[s][i] = sSaid[s2][k];
    }
}

// Baby Bowser's three items on an item space (func_800F7610 as it is, with one more to choose from).
extern s32 D_80101A50_shared_board[9];
extern s32 D_80105630_shared_board[];
RECOMP_PATCH void func_800F7610_shared_board(void) {
    s32 prev = -1;
    s32 i;
    for (i = 0; i < 3; i++) {
        s32 item;
        do {
            s32 n = MBRand(mpu_items_bomb() ? 10.0f : 9.0f);
            item = n < 9 ? D_80101A50_shared_board[n] : ITEM_BOWSER_BOMB;
        } while (item == prev);
        D_80105630_shared_board[i] = prev = item;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The item minigames (59 to 64), on MP2's boards: the bomb is one of the five items in two games of five. It stands in
// the place of an item that is not one of them, whose pictures are the bomb's for as long (game/ultimate_roms.cpp).
s32 mpu_bomb_slot(s32 slot);
s32 mpu_lab_get(s32* out);
void mpu_lab_log(s32 what, s32 a, s32 b);
void mpu_items_game(s32 minigame) { // about to go to its rules
    s32 lab[20], slot = -1;
    if (mpu_items_bomb() && minigame >= 59 && minigame <= 64) {
        slot = rand8() % 5;
        if (mpu_mushrooms_word >> 26 & 1) slot = -1; // (not in the Item Pool)
        else if (rand8() % 5 >= 2 && !(mpu_lab_get(lab) && lab[18] == 994)) slot = -1; // (Debug Tests: always)
        mpu_lab_log(2, 5900 + minigame, slot);
    }
    mpu_items_out(items_out());
    mpu_bomb_slot(slot);
}
void mpu_items_game_over(void) { // the board is back
    GW_PLAYER* p = &GwPlayer[GwSystem.current_player_index & 3];
    s32 stand = mpu_bomb_slot(-1);
    if (stand != 0 && p->bonusCoin == stand) {
        p->bonusCoin = ITEM_BOWSER_BOMB;
        mpu_lab_log(2, 5999, stand);
    }
}
