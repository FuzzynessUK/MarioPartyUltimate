#include "patches.h"
#include "common.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/EE660.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/101840.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/105D50.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/1006F0.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/FA250.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/10C230.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/113520.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/FFB10.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/F5070.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/F5E80.h"
ROLLBACK_STATE_BEGIN // (what this file keeps is the game's state)

// Mario Party 1's dice blocks on every board (Fase 2g, D14-D16, docs/fase2): Plus, Minus, Speed, Slow and Warp, each
// turned on or off by Board Changes for the board's game (MP1's boards all on, MP2's and MP3's all off at first). From
// Mario Party Trinity's mp3-patches/boards.c (GPL-3.0, github.com/n64hub/mario-party-trinity-recomp), by its authors,
// word for word where it could be: a roll is one of them a 1 in 32 chance each, chosen as the block is made so the
// player sees its kind before hitting it; MP1's block models and number pictures; what each does after the roll, before
// the walk. What changed for Ultimate: the options are src/game/ultimate_ui.cpp's (mpu_dice_blocks, the host's in a
// match); MP1's files are read as patches/ultimate_boards.c reads them (BLOCK_FILE), and none of this comes without MP1's
// ROM; a plain die stays MP3's on every board, as Ultimate has it; a turn's roll is marked at the turn's start and its
// block done at the walk's start by ultimate_boards.c's MBMasuEventCall (mpu_dice_turn_start, mpu_dice_after); MP1's
// Warp onto a shop space of an MP1 board (Trinity's mp1_warp_shop) and the tests' forced blocks are left out.

#define BLOCK_FILE(id) ((id) + 0x02000000) // (MP1_FILES, ultimate_vm.c; as ultimate_boards.c)
s32 mpu_dice_blocks(void);      // ultimate_ui.cpp: a bit each, 1 Plus, 2 Minus, 4 Speed, 8 Slow, 16 Warp
s32 mpu_mg_game_here(s32 game); // ultimate_ui.cpp: 1 with the game's ROM there
extern s32 mbWalkNum;
extern u8 D_80105700_shared_board;  // (EE660.c's own, not in its header)
extern f32 D_80105708_shared_board;
extern u8 D_8010570E_shared_board;
extern u8 D_8010570F_shared_board;
void func_800DAAAC_shared_board_000EE6CC(omObjData* arg0);
void MBCoinTakeCreate(s32 player, s32 coins);
#define MP1_PLUS_BLOCK 0x01
#define MP1_MINUS_BLOCK 0x02
#define MP1_SPEED_BLOCK 0x04
#define MP1_SLOW_BLOCK 0x08
#define MP1_WARP_BLOCK 0x10
#define MP1_DICE_BLOCKS 0x1F
static s32 dice_options(void) { return mpu_dice_blocks() & MP1_DICE_BLOCKS; }

static void mp1_coins(s32 p, s32 n) {
    MBCoinChangeCreate(p, n);
    MBCoinTakeCreate(p, n);
    HuPrcSleep(30);
}


// MP1's motions, every track of them played: MP3 (8002DFF8, as MP2) passes over a track whose half-word at 4, the file's
// own, is negative, and MP1 (its 800350AC) never looks at it. Two of MP1's models have it so, in all their tracks: Peach's
// Piranha Plant (0xA00A6), which stood frozen, and the Warp Block (0xA0001), which kept one size, their motions running
// all the while (#496).
typedef struct MotionTrack {
    /* 0x00 */ char unk00[4];
    /* 0x04 */ s16 off;
} MotionTrack;

typedef struct Motion {
    /* 0x00 */ u8 trackCount;
    /* 0x01 */ char unk01[7];
    /* 0x08 */ MotionTrack** tracks;
    /* 0x0C */ char unk0C[0xC];
} Motion; // MP3's D_800CCF58_main_Struct, 0x18
extern D_800CCF58_main_Struct* D_800CCF58_main;

static void mp1_motion_whole(s16 model) {
    u8 motion = HmfModelData[model].unk02;
    Motion* m;
    s32 i;

    if (motion == 0xFF) { // the model has none
        return;
    }
    m = &((Motion*)D_800CCF58_main)[motion];
    for (i = 0; i < m->trackCount; i++) {
        if (m->tracks[i]->off < 0) {
            m->tracks[i]->off = 0;
        }
    }
}



// ---- MP1's dice blocks, when the party has them: a roll is one of them, a 1 in 32 chance each (of those the party has,
// none if they are off), as MP1's own roll (decision 37; MP1's code, where they are blocks that come at random, not
// dice a player picks). Speed rolls 8 to 10, Slow 1 to 3; Plus gives the player as many coins as the roll, and Minus
// takes as many (all where fewer); Warp swaps the player with another at random on another space (MP3's Warp Block's
// swap, until MP1's own), and the player doesn't move after it. MP1's Warp refuses where there is nobody on another
// space, and is a die's roll then. The roll is the die's (EE660.c's func_800DBC2C_shared_board, patched below), and
// what it does after is done after the roll, before the walk (MBMain's MBMasuEventCall(space, 9), mp1_block_after).
enum { MP1_PLUS, MP1_MINUS, MP1_SPEED, MP1_SLOW, MP1_WARP };
static const u8 mp1_block_bits[] = { MP1_PLUS_BLOCK, MP1_MINUS_BLOCK, MP1_SPEED_BLOCK, MP1_SLOW_BLOCK, MP1_WARP_BLOCK };
static s32 mp1_block = -1; // this turn's roll's block, -1 a die's
static s32 mp1_turn;       // in a player's turn before the walk, whose plain roll can be one: not a board's own dice,
                           // rolled in its events (Waluigi's Island's) or for the turn order
static s32 mp1_warp_to = -1; // the Warp's: who the player swaps with

static s16 mp1_player_space(s32 p) {
    return MBMasuLinkMasuIdGet(GwPlayer[p].clink, GwPlayer[p].cidx);
}

// Who a Warp swaps the player with: one of the others at random, on another space; -1 none (MP1's Warp is a die's
// roll then).
static s32 mp1_warp_target(s32 p) {
    s32 start = rand8() & 3;
    s32 i;
    s32 o;

    for (i = 0; i < 4; i++) {
        o = (start + i) & 3;
        if (o != p && mp1_player_space(o) != mp1_player_space(p)) {
            return o;
        }
    }
    return -1;
}

// Which block player p's roll is, chosen as the block is made, as MP1 chooses it (its func_80040780): the player sees
// its kind before hitting it. Made again in the same turn (after the map), it is the same block, as MP1's.
static s32 mp1_block_shown = -1; // the block over the player: its kind, -1 a die
static s32 mp1_block_turn = -1;  // the turn and player it was chosen for (turn << 2 | player), -1 none

static s32 mp1_block_choose(s32 p) {
    s32 key = GwSystem.current_turn << 2 | p;
    s32 options = dice_options();
    s32 kind;

    // None of them, nothing drawn: a party without them rolls as its board's own game does.
    if (!mp1_turn || p >= 4 || p != GwSystem.current_player_index || !(options & MP1_DICE_BLOCKS)) {
        return -1;
    }
    if (mp1_block_turn == key) {
        return mp1_block_shown;
    }
    mp1_block_turn = key;
    mp1_block_shown = -1;
    kind = rand8() & 0x1F;
    if (kind > MP1_WARP || !(options & mp1_block_bits[kind])) {
        return -1;
    }
    if (kind == MP1_WARP && (mp1_warp_to = mp1_warp_target(p)) < 0) {
        return -1;
    }
    return mp1_block_shown = kind;
}

static void mp1_block_roll(s32 p, UnkDiceRelated* entry) {
    s8* roll = &entry->rollValue[entry->rollValueIdx];
    s32 kind = mp1_block_choose(p);

    mp1_block_turn = -1; // hit: the next block is chosen anew
    mp1_block = kind;
    if (kind < 0) {
        return;
    }
    if (kind == MP1_SPEED) {
        *roll = rand8() % 3 + 8;
    } else if (kind == MP1_SLOW) {
        *roll = rand8() % 3 + 1;
    } else if (kind == MP1_WARP) {
        *roll = 0;
    }
}

// MP1's block, its own model (its files 0xA0000, the Warp's 0xA0001) with its kind's numbers (a tile animation each,
// 0xA0004 the plain one's, then Plus's, Minus's, Speed's and Slow's), as MP1's func_80040780 makes it: MP3's maker's
// work (EE660.c's func_800DC128_shared_board, below) on MP1's files, its motions the same. A plain die is MP1's on an
// MP1 board alone, and MP3's on the others. 0 if it was not made.
static s32 mp1_block_model(s32 p, UnkDiceRelated* entry) {
    s32 kind;
    s32 tile;
    s32 rot;
    s32 i;
    void* data;

    if (p >= 4 || entry->unk_0A != 0) {
        return 0;
    }
    kind = mp1_block_choose(p) + 1; // MP1's: 0 a die, 1 Plus, 2 Minus, 3 Speed, 4 Slow, 5 Warp
    if (kind == 0 || !mpu_mg_game_here(1)) { // a plain die is MP3's, as Ultimate has it on every board; MP1's files need its ROM
        return 0;
    }
    if ((data = DataRead(BLOCK_FILE(kind == 5 ? 0xA0001 : 0xA0000))) == NULL) {
        return 0;
    }
    entry->unk_16 = Hu3DModelCreate(data, 0x6A9);
    mp1_motion_whole(entry->unk_16);
    func_8001C8A8_main(entry->unk_16, 1);
    Hu3DModelScaleSet(entry->unk_16, 0.0f, 0.0f, 0.0f);
    func_8001C2FC_main(entry->unk_16, 0x20000, 0x20000);
    entry->unk_2C = kind != 5 ? DataRead(BLOCK_FILE(0xA0004 + kind)) : NULL;
    if (entry->unk_2C != NULL) {
        entry->unk_1A[0] = HmfAnimCreate(HmfModelData[entry->unk_16].hmf, entry->unk_2C, 0, "tile01_DEF");
        entry->unk_1A[1] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile02_DEF");
        entry->unk_1A[2] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile03_DEF");
        entry->unk_1A[3] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile04_DEF");
        entry->unk_1A[4] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile06_DEF");
        entry->unk_1A[5] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile10_DEF");
        tile = rand8() % 10;
        rot = rand8() & 3;
        for (i = 0; i < 6; i++) {
            if (kind < 3) {
                func_80032FF8_main(entry->unk_1A[i], rot);
            }
            func_8003302C_main(entry->unk_1A[i], tile);
        }
    } else {
        for (i = 0; i < 6; i++) {
            entry->unk_1A[i] = -1;
        }
        func_8001C814_main(entry->unk_16, 0, 2);
    }
    return 1;
}

extern u8 D_800CC0C0_main;
extern u8 D_8010570E_shared_board;
extern s32 D_80100D60_shared_board[6]; // the block models, by MP3's kind
extern s32 D_80100D78_shared_board[6]; // their tile animations
extern s32 D_80100D90_shared_board;    // a block made before: its sound plays

RECOMP_PATCH s16 func_800DC128_shared_board(s32 arg0) {
    UnkDiceRelated* entry;
    omObjData* dice;
    f32 chance;
    s8 val;
    s32 rot;
    s32 tile;
    s32 i;
    s16 ret;

    D_80105700_shared_board = 0;
    entry = &D_800CDBD0_main[arg0];

    if (entry->unk_16 != -1) {
        return -1;
    }

    if (entry->rollValueIdx == 0) {
        func_800DBEC0_shared_board(arg0);
    }

    if (entry->unk_09 != -1) {
        entry->unk_0A = entry->unk_09;
        entry->unk_09 = -1;
    } else {
        entry->unk_0A = 0;
        if (GWBoardFlagCheck(0x10) != 0) {
            entry->unk_0A = 3;
            GWBoardFlagClear(0x10);
        }
        if (D_8010570E_shared_board == 2) {
            entry->unk_0A = 2;
        } else if (D_8010570E_shared_board == 3) {
            entry->unk_0A = 4;
            if (entry->rollValueIdx == 0) {
                if (D_800CC0C0_main != 0) {
                    chance = 6.0f;
                } else {
                    chance = 10.0f;
                }
                if (MBRand(chance) == 0) {
                    val = (rand8() % 10) + 1;
                    entry->predecidedRollValue[1] = val;
                    entry->predecidedRollValue[0] = val;
                    D_80105700_shared_board = 1;
                }
            }
        }
        if (GWBoardFlagCheck(0x11) != 0) {
            entry->unk_0A = 5;
        }
    }

    if (!mp1_block_model(arg0, entry)) {
        entry->unk_16 = Hu3DModelCreate(DataRead(D_80100D60_shared_board[entry->unk_0A]), 0x6A9);
        func_8001C8A8_main(entry->unk_16, 1);
        Hu3DModelScaleSet(entry->unk_16, 0.0f, 0.0f, 0.0f);
        func_8001C2FC_main(entry->unk_16, 0x20000, 0x20000);

        if (entry->unk_0A != 5) {
            entry->unk_2C = DataRead(D_80100D78_shared_board[entry->unk_0A]);
            entry->unk_1A[0] = HmfAnimCreate(HmfModelData[entry->unk_16].hmf, entry->unk_2C, 0, "tile01_DEF");
            entry->unk_1A[1] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile02_DEF");
            entry->unk_1A[2] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile03_DEF");
            entry->unk_1A[3] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile04_DEF");
            entry->unk_1A[4] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile06_DEF");
            entry->unk_1A[5] = func_80032694_main(HmfModelData[entry->unk_16].hmf, entry->unk_1A[0], 0, "tile10_DEF");

            tile = rand8() % 10;
            rot = rand8() & 3;
            for (i = 0; i < 6; i++) {
                if (entry->unk_0A < 3 && entry->unk_0A >= 0) {
                    func_80032FF8_main(entry->unk_1A[i], rot);
                }
                func_8003302C_main(entry->unk_1A[i], tile);
            }
        } else {
            entry->unk_2C = NULL;
            for (i = 0; i < 6; i++) {
                entry->unk_1A[i] = -1;
            }
            func_8001C814_main(entry->unk_16, 0, 2);
        }
    }

    func_8001C448_main(entry->unk_16);
    func_8001C954_main(entry->unk_16);

    dice = omAddObj(-0x8000, 1, 1, -1, func_800DAAAC_shared_board_000EE6CC);
    entry->dice = dice;
    *dice->model = entry->unk_16;
    omSetStatBit(dice, 0xA0);

    dice->trans.x = GwPlayer[arg0].player_obj->coords.x;
    dice->trans.y = GwPlayer[arg0].player_obj->coords.y + D_80105708_shared_board;
    dice->trans.z = GwPlayer[arg0].player_obj->coords.z;

    if (D_80105700_shared_board == 0) {
        dice->rot.y = -90.0f;
    } else {
        dice->rot.y = 90.0f;
    }
    dice->scale.z = dice->scale.y = dice->scale.x = dice->rot.x = dice->rot.z = 0.0f;
    dice->work[0] = 0;
    dice->work[1] = 0x87;
    dice->work[2] = 0;
    dice->work[3] = arg0;

    entry->unk48 = 1.0f;
    entry->unk40 = 0.0f;
    entry->unk44 = 1.0f;

    D_8010570F_shared_board = 0;
    ret = -1;
    if (D_80100D90_shared_board != 0) {
        switch (entry->unk_0A) {
            case 0:
                ret = HuAudFXPlay(0x102); // (D_8010570F_shared_board is 0 here: MP3's other sound is never played)
                break;
            case 1:
            case 3:
                HuAudFXPlay(0x102);
                break;
            case 2:
                HuAudFXPlay(0x111);
                break;
            case 4:
                HuAudFXPlay(0x110);
                break;
            case 5:
                HuAudFXPlay(0x10F);
                break;
            default:
                HuAudFXPlay(0x10E);
                break;
        }
    }

    D_80100D90_shared_board = 1;
    return ret;
}

RECOMP_PATCH void func_800DBC2C_shared_board_000EF84C(s32 arg0) {
    UnkDiceRelated* entry = &D_800CDBD0_main[arg0];
    s8 forcedRoll;
    s32 i;

    if (entry->unk_0B == 0 && entry->rollValueIdx == 0) {
        func_800DBEC0_shared_board(arg0);
    }
    entry->unk_0B = 0;
    if (D_8010570F_shared_board == 1) {
        do {
            if (entry->predecidedRollValue[entry->rollValueIdx] != 0) {
                entry->rollValue[entry->rollValueIdx] = entry->predecidedRollValue[entry->rollValueIdx];
                entry->predecidedRollValue[entry->rollValueIdx] = 0;
            } else {
                entry->rollValue[entry->rollValueIdx] = (rand8() % 10) + 1;
            }
            for (i = 0; i < 5; i++) {
                if (i == arg0) {
                    continue;
                }
                if (D_800CDBD0_main[i].rollValue[D_800CDBD0_main[i].rollValueIdx] ==
                    entry->rollValue[entry->rollValueIdx]) {
                    break;
                }
            }
        } while (i != 5);
    } else {
        switch (entry->unk_0A) {
            case 0:
            case 1:
            case 2:
            case 4:
                forcedRoll = entry->predecidedRollValue[entry->rollValueIdx];
                if (forcedRoll != 0) {
                    entry->rollValue[entry->rollValueIdx] = forcedRoll;
                    entry->predecidedRollValue[entry->rollValueIdx] = 0;
                } else {
                    entry->rollValue[entry->rollValueIdx] = (rand8() % 10) + 1;
                    if (entry->unk_0A == 0) {
                        mp1_block_roll(arg0, entry); // a plain die's roll, not a Mushroom's, a Slow's or a forced one
                    }
                }
                // Three alike pay the roller coins, and the Bowser Bomb's Bowser has none to be paid: never his roll.
                while (arg0 == 4 && entry->rollValueIdx == 2 && entry->rollValue[0] == entry->rollValue[1] &&
                       entry->rollValue[0] == entry->rollValue[2]) {
                    entry->rollValue[2] = (rand8() % 10) + 1;
                }
                break;
            case 3:
                entry->rollValue[entry->rollValueIdx] = (rand8() % 3) + 1;
                break;
            case 5:
                entry->rollValue[entry->rollValueIdx] = 0;
                break;
        }
    }
    func_800DB884_shared_board(arg0);
}

// Returns the space a Warp put the player on, -1 none.
s16 mpu_dice_after(void) {
    s32 cur = GwSystem.current_player_index;
    s32 kind = mp1_block;
    s16 space;

    mp1_turn = 0;
    mp1_block = -1;
    if (kind < 0 || cur >= 4) {
        return -1;
    }
    if (kind == MP1_PLUS) {
        mp1_coins(cur, mbWalkNum);
    } else if (kind == MP1_MINUS && GwPlayer[cur].coin > 0) {
        mp1_coins(cur, -(mbWalkNum < GwPlayer[cur].coin ? mbWalkNum : GwPlayer[cur].coin));
    } else if (kind == MP1_WARP && mp1_warp_to >= 0) {
        mbWalkNum = 0; // MP1's: the player doesn't move after the Warp
        MBItemWarpBlockSwapInit(); // MP3's Warp Block's swap (F5E80.c), as its item's (MB1Ev_ItemWarpBlock)
        MBItemWarpBlockSwapPlayerSet(mp1_warp_to);
        MBItemWarpBlockSwapCreate();
        mp1_warp_to = -1;
        space = mp1_player_space(cur);
        return space;
    }
    return -1;
}

// A player's turn begins (MBMasuEventCall(-5, 7)): this turn's roll can be one of the blocks.
void mpu_dice_turn_start(void) {
    mp1_turn = 1;
}
