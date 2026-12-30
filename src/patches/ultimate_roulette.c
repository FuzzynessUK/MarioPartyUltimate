#include "patches.h"
#include "game/board.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/F2910.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/10C230.h"
ROLLBACK_STATE_BEGIN // (what this file keeps is the game's state)

// Mario Party Ultimate: the boards' minigame roulette shows the minigames of all three games.
//
// MBMgCallListCreate (ovl_80_shared_board F2910.c, decompiled) as it was, but once each slot has its MP3 minigame,
// Ultimate draws the slot's minigame from every game's of that minigame's type (ultimate_menu.c,
// mpu_roulette_draw): an MP3 one takes the slot (its name from MP3's messages, as ever), an MP1/MP2 one keeps the MP3
// minigame in the slot (the board's roulette, results screen and records go on with it) and its window shows the
// other game's name (func_8005B43C_main takes a text's address in place of a message number: 0x80000000 and up).
// When the roulette stops, the board calls the instructions with the slot's MP3 minigame, and Ultimate's omOvlCallEx
// patch plays the slot's pick instead (mpu_roulette_take).

typedef struct ItemRect {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} ItemRect;

typedef struct DefinitelyNotItemRect {
    s8 x[100500];
} DefinitelyNotItemRect;

typedef struct ItemRectTable {
    ItemRect* rects[6];
} ItemRectTable;

typedef struct DefinitelyNotItemRectTable {
    DefinitelyNotItemRect* notRects[6];
} DefinitelyNotItemRectTable;

typedef struct Sp18Struct {
    ItemRectTable rectTable;
    DefinitelyNotItemRectTable notRectTable1;
    DefinitelyNotItemRectTable notRectTable2;
} Sp18Struct;

typedef struct ItemSlotEntry {
    s16 obj;
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} ItemSlotEntry;

#define PREV_MINIGAME_LIST_LENGTH 10
typedef struct UnkData_CD0A0 {
    s16 unk_00;
    char unk_02[6];
    s8 recentMinigames[MINIGAME_TYPE_END][PREV_MINIGAME_LIST_LENGTH];
} UnkData_CD0A0;

extern ItemRectTable const D_801020B0_shared_board;
extern DefinitelyNotItemRectTable const D_801020C8_shared_board;
extern DefinitelyNotItemRectTable const D_801020E0_shared_board;
extern ItemSlotEntry D_80102BD0_shared_board[5];
extern s8 D_80102C08_shared_board[5];
extern s8 D_80102C0D_shared_board;
extern u8 D_80100E18_shared_board[];
extern u8 D_80100EEC_shared_board[];
extern u8 D_80100EF4_shared_board[];
extern u8 D_80100E20_shared_board[];
extern u8 D_80100E28_shared_board[];
extern u8 D_80100E9B_shared_board[];
extern u8 D_80100E30_shared_board[][3];
extern UnkData_CD0A0 D_800CC4A0_main;
extern omObjData* D_80102C04_shared_board;
extern s16 D_80102C0E_shared_board;

s32 func_800F52C4_shared_board(void);
s16 func_8005A968_main(s16, s16, s16, s16, s32, s16);
void func_8005B43C_main(s16, s32, s32, s32);
void func_8005BE30_main(s16, s32);
void func_80060144_main(s16 obj);
void func_8005BCA4_main(s16, s16, s16);
void func_8005BEE0_main(s16, s16);
void func_8005D2D4_main(s16);
void func_8005C02C_main(s16, s32);
void func_8005BDFC_main(s16, s32);
s32 MBRand(f32 arg0);
s16 GWMgUnlockCheck(s16 arg0);
s32 _CheckFlag(s32);
void MBMgCallListBgSprCreate_000F360C(void);

// ultimate_menu.c: the draw of a wheel's slots, and one's own number if it is MP3's (else 0, and its name).
s32 mpu_roulette_fill(s32 category, s32 want, const u8* mp3, s32 mp3_count, s32* picks);
s32 mpu_roulette_mp3(s32 pick, char* name, s32 size);
void mpu_roulette_set(s32 slot, s32 mp3_minigame, s32 pick);
void mpu_roulette_chosen(s32 category, s32 slot);
extern s32 mpu_wheel_all; // 1: a Mini-Game space's wheel, any kind of minigame
static const u8 sSlots[6] = { 5, 3, 3, 3, 3, 5 }; // MP3's own number of slots by category (D_80100E18)
void mpu_lab_log(s32 what, s32 a, s32 b);

typedef struct Unk800CC3DC {
    char unk_00[4];
    s8 unk_04[8];
} Unk800CC3DC;
extern Unk800CC3DC D_800CC3DC_main;
extern s16 D_80102C10_shared_board;
extern s16 D_80102C14_shared_board;
extern u8 D_800CC3E0_main[];
extern u8 D_80100E84_shared_board[];
extern u8 D_80100E8C_shared_board[];
extern s8 D_80100E94_shared_board[][2];
extern u16 D_80102BD4_shared_board;
extern s16 D_80102C12_shared_board;
void MBMgCallCursorSprCreate_000F36F4(void);
void MBMgCallCursorFXPlay_000F2910(void);
void MBTelopMgTypeKill(void);
void recomp_hud_cursor_at(void* key, s32 row);

static char sNames[5][48];

// The logo of the game each slot's minigame is from, at the right end of its row (ultimate_roms.cpp makes the three
// pictures from the ROMs' title screens: files 40, 41 and 42 of its own mainfs, 216x60). They open with the rows.
#define LOGO_FILE(game) (0x03000027 + (game))
#define LOGO_X 73 // from the row's middle
#define LOGO_SCALE (2.0f / 9.0f) // 48 by 13
static s16 sLogoGroup[5] = { -1, -1, -1, -1, -1 }, sLogoPicture[3] = { -1, -1, -1 }; // (a group's first member moves its others: one each)
s32 mpu_roulette_game(s32 pick);
u32 mpu_bomb_fs(void);

static void logos_close(void) {
    s32 k;
    for (k = 0; k < 5; k++) {
        if (sLogoGroup[k] != -1) HuSprGrpKill(sLogoGroup[k]);
        sLogoGroup[k] = -1;
    }
    for (k = 0; k < 3; k++) {
        if (sLogoPicture[k] != -1) HuSprKill(sLogoPicture[k]);
        sLogoPicture[k] = -1;
    }
}
static void logos_place(f32 open) {
    s32 i;
    for (i = 0; i < D_80100E18_shared_board[D_80102C0D_shared_board]; i++) {
        ItemSlotEntry* row = &D_80102BD0_shared_board[i];
        if (sLogoGroup[i] == -1) continue;
        func_80054904_main(sLogoGroup[i], 0, row->x + row->w / 2 + (s32)(LOGO_X * open), row->y + row->h / 2 - 0xE0);
        HuSprScaleSet(sLogoGroup[i], 0, LOGO_SCALE * open, LOGO_SCALE);
    }
}
static void logos_create(const s32* picks, s32 count) {
    s32 i;
    for (i = 0; i < 5; i++) sLogoGroup[i] = -1;
    sLogoPicture[0] = sLogoPicture[1] = sLogoPicture[2] = -1; // (a party left by Main Menu never put its own away)
    if (mpu_bomb_fs() == 0) return;
    for (i = 0; i < count; i++) {
        s32 k = mpu_roulette_game(picks[i]) - 1;
        if (sLogoPicture[k] == -1) {
            void* data = DataRead(LOGO_FILE(k + 1));
            sLogoPicture[k] = func_80055810_main(data);
            DataClose(data);
        }
        sLogoGroup[i] = HuSprGrpCreate(1, 5);
        func_80055024_main(sLogoGroup[i], 0, sLogoPicture[k], 0);
        HuSprPriSet(sLogoGroup[i], 0, 0x1000);
        HuSprAttrSet(sLogoGroup[i], 0, 0x1000);
    }
    logos_place(0.0f);
}

// The roulette's own as a board is made (F2910.c) as it was, and the logos: a party left while its roulette stood has not
// put them away, and the next board, closing before a roulette of its own, would put away whatever has their places now.
RECOMP_PATCH void func_800DF854_shared_board(void) {
    s32 i;
    for (i = 0; i < 5; i++) {
        D_80102BD0_shared_board[i].obj = -1;
        sLogoGroup[i] = -1;
    }
    for (i = 0; i < 3; i++) sLogoPicture[i] = -1;
    D_80102C04_shared_board = NULL;
    D_80102C10_shared_board = -1;
    D_80102C0E_shared_board = -1;
    D_80102C14_shared_board = -1;
    D_80102C12_shared_board = -1;
}

// MBMgCallClose (F2910.c) as it was, and the logos.
RECOMP_PATCH void MBMgCallClose(void) {
    s32 i;

    for (i = 0; i < 5; i++) {
        ItemSlotEntry* entry = &D_80102BD0_shared_board[i];
        if (entry->obj != -1) {
            func_8005F364_main(entry->obj);
            entry->obj = -1;
        }
    }
    if (D_80102C04_shared_board != NULL) {
        omDelObj(D_80102C04_shared_board);
        D_80102C04_shared_board = NULL;
    }
    if (D_80102C0E_shared_board != -1) {
        HuSprGrpKill(D_80102C0E_shared_board);
        D_80102C0E_shared_board = -1;
    }
    if (D_80102C10_shared_board != -1) {
        HuSprKill(D_80102C10_shared_board);
        D_80102C10_shared_board = -1;
    }
    if (D_80102C12_shared_board != -1) {
        HuSprGrpKill(D_80102C12_shared_board);
        D_80102C12_shared_board = -1;
    }
    if (D_80102C14_shared_board != -1) {
        HuSprKill(D_80102C14_shared_board);
        D_80102C14_shared_board = -1;
    }
    logos_close();
}

// MBMgCallListExec_000F295C (F2910.c) as it was, but the slot the roulette stops on keeps Ultimate's name for it.
RECOMP_PATCH void MBMgCallListExec_000F295C(omObjData *arg0) {
    ItemSlotEntry *entry = NULL;
    s32 i;
    s16 new_var;

    switch (arg0->work[0]) {
        case 3:
            break;
        case 0:
            if (arg0->work[1] == 0) {
                arg0->scale.y += 0.1f;
                if (arg0->scale.y > 1.0f) {
                    arg0->scale.y = 1.0f;
                }
                for (i = 0; i < D_80100E18_shared_board[D_80102C0D_shared_board]; i++) {
                    new_var = 0xE0;
                    entry = &D_80102BD0_shared_board[i];
                    func_8005BA90_main(entry->obj, (entry->x + (entry->w / 2)), (entry->y + ((entry->h / 2) - new_var)));
                    func_8005BB18_main(entry->obj, 0.0f, arg0->scale.y);
                }

                new_var = 0xE0;
                func_80054904_main(D_80102C0E_shared_board, 0, 0xA0, (D_80102BD4_shared_board + (D_80100E84_shared_board[D_80102C0D_shared_board] - new_var)));

                HuSprScaleSet(D_80102C0E_shared_board, 0, sindf(arg0->scale.x), arg0->scale.y);
                if (arg0->scale.y >= 1.0f) {
                    arg0->work[0] = 4;
                    arg0->work[1] = 5;
                }
            } else {
                arg0->work[1] -= 1;
            }
            break;
        case 4:
            if (arg0->work[1] != 0) {
                arg0->work[1] -= 1;
                break;
            }

            arg0->scale.x += 10.0f;
            if (arg0->scale.x > 90.0f) {
                arg0->scale.x = 90.0f;
            }

            for (i = 0; i < D_80100E18_shared_board[D_80102C0D_shared_board]; i++) {
                new_var = 0xE0;
                entry = &D_80102BD0_shared_board[i];
                func_8005BA90_main(entry->obj, (entry->x + (entry->w / 2)), (entry->y + ((entry->h / 2) - new_var)));
                func_8005BB18_main(entry->obj, sindf(arg0->scale.x), arg0->scale.y);
            }

            new_var = 0xE0;
            func_80054904_main(D_80102C0E_shared_board, 0, 0xA0,
                                (D_80102BD4_shared_board + (D_80100E84_shared_board[D_80102C0D_shared_board] - new_var)));

            HuSprScaleSet(D_80102C0E_shared_board, 0, sindf(arg0->scale.x), arg0->scale.y);
            logos_place(sindf(arg0->scale.x));

            if (arg0->scale.x >= 90.0f) {
                MBMgCallCursorFXPlay_000F2910();
                arg0->work[0] = 1;
                arg0->scale.x = 1.0f;
                arg0->scale.z = -1.0f;
                arg0->scale.y = 0.0f;
                arg0->work[1] = 0;
                arg0->work[2] = MBRand((f32)D_80100E18_shared_board[D_80102C0D_shared_board]);
                arg0->work[3] = 0;
                MBMgCallCursorSprCreate_000F36F4();
            }
            break;
        case 1:
            arg0->scale.z += arg0->scale.x;

            if (arg0->scale.z >= 1.0f) {
                if ((arg0->work[3] != 0) && (arg0->scale.x <= 0.08f)) {
                    arg0->work[3]--;
                }
                arg0->scale.z -= 1.0f;
                if (arg0->scale.y == 0.0f) {
                    arg0->work[1]++;
                    arg0->work[1] = arg0->work[1] % D_80100E18_shared_board[D_80102C0D_shared_board];
                } else {
                    arg0->work[1]--;
                    if (arg0->work[1] >= 0x80U) {
                        arg0->work[1] = D_80100E18_shared_board[D_80102C0D_shared_board] - 1;
                    }
                }
                MBMgCallCursorFXPlay_000F2910();
            }

            for (i = 0; i < D_80100E18_shared_board[D_80102C0D_shared_board]; i++) {
                entry = &D_80102BD0_shared_board[i];
                if (i == arg0->work[1]) {
                    func_8005FBF8_main(entry->obj, 0, 0xC8, 0);
                    func_8005BEE0_main(entry->obj, 0x100);
                    func_8005BE30_main(entry->obj, 0x2328);
                } else {
                    func_8005FBF8_main(entry->obj, 0x40, 0x40, 0x80);
                    func_8005BEE0_main(entry->obj, 0);
                    func_8005BE30_main(entry->obj, 0x2710);
                }
            }

            if ((arg0->work[1] == arg0->work[2]) || (arg0->scale.x < 1.0f)) {
                arg0->scale.x -= 0.02;
            }

            if (arg0->scale.x <= 0.08f) {
                arg0->scale.x = 0.08f;
                if ((arg0->work[1] == arg0->work[2]) && (arg0->work[3] == 0) && ((arg0->scale.z + 0.08f) >= 1.0f)) {
                    if ((rand8() & 0xF) || (arg0->scale.y == 1.0f) || (arg0->work[1] == 0)) {
                        if ((GwSystem.show_minigame_explanations == FALSE) || (GwSystem.current_board_index == 6)) {
                            HuAudFXPlay(0x105);
                        } else {
                            HuAudFXPlay(0x112);
                        }

                        arg0->work[0] = 2;
                        arg0->work[3] = 0x3C;
                        func_8005D2D4_main(entry->obj);
                        func_8005D294_main(D_80102BD0_shared_board[arg0->work[1]].obj);
                        // Ultimate: the slot's own name (another game's minigame's, if it drew one).
                        if (sNames[arg0->work[1]][0] != 0) {
                            func_8005B43C_main(D_80102BD0_shared_board[arg0->work[1]].obj, (s32)(u32)sNames[arg0->work[1]], -2, 4);
                        } else {
                            func_8005B43C_main(D_80102BD0_shared_board[arg0->work[1]].obj,
                                                D_80102C08_shared_board[arg0->work[1]] + FILE_FROM_OVL_ID(boardcall) - 1, -2, 4);
                        }
                        func_8005C02C_main(D_80102BD0_shared_board[arg0->work[1]].obj, 1);
                        func_8005C154_main(D_80102BD0_shared_board[arg0->work[1]].obj, 0xA0, 0xA0, 0xA0);
                        func_8005FBF8_main(D_80102BD0_shared_board[arg0->work[1]].obj, 0xFE, 0xFF, 0xD0);
                        func_8005BDFC_main(D_80102BD0_shared_board[arg0->work[1]].obj, 0);
                    } else {
                        arg0->scale.y = 1.0f;
                        arg0->work[2]--;
                        if (arg0->work[2] >= 128) {
                            arg0->work[2] = D_80100E18_shared_board[D_80102C0D_shared_board] - 1;
                        }
                    }
                }
            }
            break;
        case 2:
            if (arg0->work[3] != 0) {
                arg0->work[3]--;
            } else {
                D_800CC4A0_main.recentMinigames[D_80102C0D_shared_board][D_800CC3DC_main.unk_04[D_80102C0D_shared_board]] = D_80102C08_shared_board[arg0->work[2]];
                D_800CC3DC_main.unk_04[D_80102C0D_shared_board]++;

                if (_CheckFlag(0x20) != 0) {
                    D_800CC3DC_main.unk_04[D_80102C0D_shared_board] = (D_800CC3DC_main.unk_04[D_80102C0D_shared_board] % (s32)D_80100E28_shared_board[D_80102C0D_shared_board]);
                } else {
                    D_800CC3DC_main.unk_04[D_80102C0D_shared_board] = (D_800CC3DC_main.unk_04[D_80102C0D_shared_board] % (s32)D_80100E20_shared_board[D_80102C0D_shared_board]);
                }
                mpu_roulette_chosen(D_80102C0D_shared_board, arg0->work[2]);
                GWMgNoSet(D_80102C08_shared_board[arg0->work[2]]);
                if (GwSystem.current_board_index != 6) {
                    MBTelopMgTypeKill();
                    MBMgCallClose();
                }
            }
            arg0->rot.z += 1.0f;
            if (arg0->rot.z >= 13.0f) {
                arg0->rot.z -= 13.0f;
            }
            break;
    }
    if (D_80102C12_shared_board != -1) {

        for (i = 0; !(arg0->rot.z < (f32)*D_80100E94_shared_board[i]); i++) {}

        func_80054904_main(D_80102C12_shared_board, 0,
                            (D_80100E94_shared_board[i][1] + 50),
                            (D_80100E8C_shared_board[D_80102C0D_shared_board] + (arg0->work[1] * 20)));
    }
    // us.toml's hook here before (it can't hook a patched function): the cursor's row to the HUD's in-between frames.
    if (arg0->work[0] == 1) {
        recomp_hud_cursor_at(arg0, arg0->work[1]);
    }
}

RECOMP_PATCH void MBMgCallListCreate(s32 arg0) {
    Sp18Struct sp18;
    ItemSlotEntry* entry;
    omObjData* obj;
    s32 category;
    s32 i;
    s32 j;
    s32 k;
    s32 count;
    s32 mp3Count;
    const u8* mp3;
    s32 picks[5];

    sp18.rectTable = D_801020B0_shared_board;
    sp18.notRectTable1 = D_801020C8_shared_board;
    sp18.notRectTable2 = D_801020E0_shared_board;

    switch (arg0) {
        case -1:
            category = func_800F52C4_shared_board();
            if (category == -1) {
                category = 3;
            }
            break;
        case 0:
        default:
            category = 3;
            break;
        case 1:
            category = 4;
            break;
        case 2:
            category = 5;
            break;
    }

    D_80102C0D_shared_board = category;
    for (i = 0; i < 5; i++) {
        mpu_roulette_set(i, -1, -1);
        sNames[i][0] = 0;
    }
    // Ultimate: the slots' minigames from all three games; an MP3 one takes the slot, another game's keeps an MP3 one of
    // the category there that no slot shows. A Custom list may have fewer of a kind than the wheel has slots.
    mp3 = (const u8*)(_CheckFlag(0x20) ? sp18.notRectTable2 : sp18.notRectTable1).notRects[category]->x;
    mp3Count = _CheckFlag(0x20) ? D_80100EF4_shared_board[category] : D_80100EEC_shared_board[category];
    count = mpu_roulette_fill(category, sSlots[category], mp3, mp3Count, picks);
    D_80100E18_shared_board[category] = count;
    for (i = 0; i < count; i++) D_80102C08_shared_board[i] = mpu_roulette_mp3(picks[i], sNames[i], sizeof(sNames[i]));
    for (i = 0; i < count; i++) {
        if (D_80102C08_shared_board[i] != 0) continue;
        for (k = rand8() % mp3Count;; k = (k + 1) % mp3Count) {
            for (j = 0; j < count && D_80102C08_shared_board[j] != mp3[k]; j++) {}
            if (j == count) break;
        }
        D_80102C08_shared_board[i] = mp3[k];
    }

    for (i = 0; i < count; i++) {
        entry = &D_80102BD0_shared_board[i];

        entry->x = sp18.rectTable.rects[category][i].x;
        entry->y = sp18.rectTable.rects[category][i].y;
        entry->w = sp18.rectTable.rects[category][i].w;
        entry->h = sp18.rectTable.rects[category][i].h;

        entry->obj = func_8005A968_main((entry->x + (entry->w / 2)), (entry->y + (entry->h / 2)), entry->w, entry->h, 0, 4);
        func_8005BE30_main(entry->obj, 0x2328);
        func_80060144_main(entry->obj);
        func_8005BCA4_main(entry->obj, entry->w / 2, entry->h / 2);
        func_8005BEE0_main(entry->obj, 0);

        func_8005D2D4_main(entry->obj);

        mpu_roulette_set(i, D_80102C08_shared_board[i], picks[i]);
        mpu_lab_log(2, 500 + category * 10 + i, picks[i]);
        if (sNames[i][0] != 0 && (mpu_roulette_game(picks[i]) != 3 || GWMgUnlockCheck(D_80102C08_shared_board[i] - 1) != FALSE)) {
            func_8005B43C_main(entry->obj, (s32)(u32)sNames[i], -2, 4);
        } else if (GWMgUnlockCheck(D_80102C08_shared_board[i] - 1) != FALSE) {
            func_8005B43C_main(entry->obj, D_80102C08_shared_board[i] + FILE_FROM_OVL_ID(boardcall) - 1, -2, 4);
        } else {
            func_8005B43C_main(entry->obj, 0x4748, -2, 4);
        }

        func_8005C02C_main(entry->obj, D_80100E9B_shared_board[D_80102C08_shared_board[i]]);
        func_8005BDFC_main(entry->obj, 0);
    }

    obj = omAddObj(-0x8000, 0, 0, -1, MBMgCallListExec_000F295C);
    D_80102C04_shared_board = obj;
    obj->work[0] = 3;
    obj->work[1] = 5;
    obj->trans.y = 0.0f;
    obj->scale.x = 10.0f;
    obj->scale.y = 0.0f;
    obj->rot.z = 0.0f;
    MBMgCallListBgSprCreate_000F360C();
    logos_create(picks, count);

    func_80055420_main(D_80102C0E_shared_board, 0, D_80100E30_shared_board[D_80102C0D_shared_board][0],
                       D_80100E30_shared_board[D_80102C0D_shared_board][1],
                       D_80100E30_shared_board[D_80102C0D_shared_board][2]);
}

// MBKettouPlayerBitGet (10C230.c) as it was: who the player landing duels with, those on its space in the last five
// turns. Tests (MPU_LAB_DUEL, with the lab on): the next player, in any turn, so a duel can be had when wanted.
s32 mpu_lab_get(s32* out);
s32 MBMasuLinkMasuIdGet(u16, u16);
GW_PLAYER* MBPlayerGet(s32);
void MBPlayerVibrate(s16, s16);
s32 mpu_no_duel(void); // ultimate_boards.c
extern s32 mpu_duel_always; // (Board Changes: Same Space Duels)
RECOMP_PATCH s32 MBKettouPlayerBitGet(s32 arg0) {
    s16 space, players = 0;
    s32 i, lab[20];
    s32 all = mpu_lab_get(lab) && (lab[17] & 1);
    if (mpu_no_duel()) return 0;
    if (!all && !mpu_duel_always && (GwSystem.total_turns - GwSystem.current_turn) >= 5) {
        return 0;
    }
    space = MBMasuLinkMasuIdGet(MBPlayerGet(CUR_PLAYER)->clink, MBPlayerGet(CUR_PLAYER)->cidx);
    for (i = 0; i < MB_MAX_PLAYERS; i++) {
        if (i != MBPlayerGet(CUR_PLAYER)->turn) {
            if (all ? i == ((MBPlayerGet(CUR_PLAYER)->turn + 1) & 3) : space == MBMasuLinkMasuIdGet(MBPlayerGet(i)->clink, MBPlayerGet(i)->cidx)) {
                players |= 1 << i;
                if (arg0 != 0) {
                    MBPlayerVibrate(i, 3);
                }
            }
        }
    }
    return players;
}
