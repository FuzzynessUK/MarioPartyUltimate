#include "patches.h"
#include "game/board.h"
ROLLBACK_STATE_BEGIN // (what this file keeps is the game's state)

// Mario Party Ultimate: Mario Party 2's boards played on Mario Party 3's board engine (first prototype).
//
// An MP2 board is MP3's Chilly Waters (overlay 0x48, ovl_48_ChillyWaters, almost all C) with MP2's picture and spaces:
// MP2 keeps its boards as MP3 does, a background in an HVQ store (MP3's at ROM 0x128CC60, hvq_data_ROM_START; MP2's at
// 0x1164160 of its ROM, 68 pictures in the same format) and a space file (MP3's directory 0x13, 0x23A to 0x23F; MP2's
// directory 10, 0x40 to 0x45, the same layout: counts, 16-byte spaces, chains). MP2's board overlays name both in their
// setup, func_80062e10(background, spaces, 8, 0), MP2's MBObjectSetup: Western Land (overlay 0x3E) 2 and 0x40, Pirate
// Land (0x41) 0xA and 0x41, Horror Land (0x43) 0x10 and 0x42, Space Land (0x45) 0x18 and 0x43, Mystery Land (0x47)
// 0x1E and 0x44, Bowser Land (0x49) 0x25 and 0x45. With MP2's ROM at 0x2000000 (ultimate_roms.cpp) and its directories
// as 0x100 + d (ultimate_data.c), MBObjectSetup's background store, background and space file are MP2's here.
//
// Chilly Waters' own code goes on, with its tables made MP2's: its eight star places (mb1ev_StarMasu, a blue space that
// becomes the star space) and Toad's places beside them (mb1ev_StarGuideMasu) from MP2's type-10 spaces (MP2's Toad
// spots, off the paths: the star is the blue space nearest each), the hidden blocks kept off them, and the star spaces'
// events (the table's entries all point at Chilly Waters' star event list, D_8011E048). Its own places (Boo, the bank,
// the shops, the snowmen, the happening event) are left out for now. MP2's space types become MP3's: most are the same
// numbers (1 blue, 2 red, 4 happening, 5 Chance Time, 6 item, 9 battle, 12 Bowser); 0, 3, 10, 11 and 13 are path
// points and spots off it (MP3's 3), 7 (bank) and 8 blue until their events are made.
//
// Which board: mpu_board (Ultimate's menu, or --ultimate-board <1..6> for tests). 0 plays Chilly Waters as ever.

s32 mpu_board_test(void);
s32 mpu_lab_get(s32* out);
s32 mpu_board_start_test(void);
void MBMoveMasuSet(s16 playerNo, s16 link, s16 idx);
void MBMasuDraw_000FE314(void);
void MBBackCreate(s32 arg0, s32 arg1);
#include "../lib/marioparty3/src/overlays/ovl_48_ChillyWaters/ChillyWaters.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/FA250.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/ECA50.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/1006F0.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/F5E80.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/10C230.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/EC3B0.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/EDDB0.h"
#include "malloc.h"
u16* func_800EAE00_shared_board(u16* base, s32 offset);
#include "rom.h"

extern s16 mb1ev_StarGuideMasu[];
extern event_list_entry D_8011E048_ChillyWaters[];
extern u16* D_801012C0_shared_board;
extern s16 gTotalSpaces;
extern s16 D_80105212_shared_board;
extern SpaceData* D_80105214_shared_board;
extern LinkData* D_80105218_shared_board;
extern s32 D_80105278_shared_board, D_8010527C_shared_board, D_80105280_shared_board, D_80105284_shared_board;
extern s16 D_80105262_shared_board;
extern s16 D_801054B6_shared_board;
extern s16 D_801054F8_shared_board;
extern u32 D_80102DB0_shared_board;
extern s32 D_80102DB4_shared_board;
extern s32* D_80101240_shared_board;
extern void* D_80102DCC_shared_board;
extern void* D_80101248_shared_board;

typedef struct {
    s32 background;  // in MP2's HVQ store
    s32 spaces;      // file in MP2's directory 10
    const char* name;
} Mp2Board;

static const Mp2Board sMp2Boards[] = {
    { 0x02, 0x40, "WESTERN LAND" },
    { 0x0A, 0x41, "PIRATE LAND" },
    { 0x10, 0x42, "HORROR LAND" },
    { 0x18, 0x43, "SPACE LAND" },
    { 0x1E, 0x44, "MYSTERY LAND" },
    { 0x25, 0x45, "BOWSER LAND" },
};

#define MP2_ROM 0x2000000
#define MP2_HVQ (MP2_ROM + 0x1164160)
#define MP2_DIR_SPACES 0x10A

// Mario Party's eight boards (7..14) the same way: their backgrounds (MP1's store, HVQ 2.0, which MP3 can't decode)
// made into an MP3 store at ROM 0x6000000 by ultimate_roms.cpp, their space files MP1's directory 10, 69..76 (MP1's
// header has one more word: spaces at the offset in its bytes 6-7, chains at 10-11, their count in word 2).
static const Mp2Board sMp1Boards[] = {
    { 0, 69, "DK'S JUNGLE ADVENTURE" },
    { 1, 70, "PEACH'S BIRTHDAY CAKE" },
    { 2, 71, "YOSHI'S TROPICAL ISLAND" },
    { 3, 72, "WARIO'S BATTLE CANYON" },
    { 4, 73, "LUIGI'S ENGINE ROOM" },
    { 5, 74, "MARIO'S RAINBOW CASTLE" },
    { 6, 75, "BOWSER'S MAGMA MOUNTAIN" },
    { 7, 76, "ETERNAL STAR" },
};
#define MP1_BG_STORE 0x6000000
#define MP1_DIR_SPACES 0x20A
#define MPU_BOARDS 14

s32 mpu_board = -1; // -1: not read yet; 0 Chilly Waters; 1..6 MP2's boards; 7..14 MP1's
s32 mpu_mp1_bg_present(void);

const char* mpu_board_name(s32 b) {
    if (b >= 1 && b <= 6) return sMp2Boards[b - 1].name;
    if (b >= 7 && b <= MPU_BOARDS) return sMp1Boards[b - 7].name;
    return "CHILLY WATERS";
}

s32 mpu_vm_board(s32 event);
s32 mpu_vm_event(s16 space, s16 act, s32 run);
s32 mpu_vm_on(void);
s32 mpu_vm_space(s16 space);
void mpu_vm_scene(void);
void mpu_vm_new_game(void);
void mpu_vm_fresh2(void);
s32 mpu_vm_word2(s32 n);
void mpu_vm_word2_set(s32 n, s32 v);
void mpu_vm_word1_set(s32 n, s32 v);
s32 mpu_vm_word1(s32 n);

static s32 board(void) {
    if (mpu_board < 0) {
        mpu_board = mpu_board_test();
    }
    return mpu_board;
}

static s32 is_mp1(void) {
    return board() >= 7;
}

static const Mp2Board* foreign_board(void) {
    return is_mp1() ? &sMp1Boards[board() - 7] : &sMp2Boards[board() - 1];
}

// The spaces' pictures on an MP1 board: MP1's own round ones, half the size of MP3's in the same world (MP1's corners
// are 50 from the middle, MP3's 100), as its paths are laid out for; its small ones on the whole map. MP3's tables
// (FA250.c: a file per space type; how each big picture is folded, 0 a whole 32x32) are kept to put back.
s32 mpu_vm_baby_star(void);
extern s32 D_801012C8_shared_board[16];
extern u8 D_80101308_shared_board[16];
extern s32 D_80101318_shared_board[16];
// after it, 0x80101358: Vtx[4], the board's and the whole map's corners
#define sCorners ((s16(*)[4][8])(D_80101318_shared_board + 16))
s32 mpu_bomb_fs(void);
static s32 mp1_spaces_on(void);
static s32 reverse_on(void);
s32 mpu_dark_on(void);
static void space_pictures(void) {
    //                                          blue        red               ?           !           item                    Bowser          star
    static const s16 big[16] = { 0, 0x3D, 0x3E, 0, 0x40, 0x41, 0x43, 0, 0, 0, 0x3F, 0, 0x44, 0, 0x42, 0 }; // 10: Mini-Game
    static const s16 small[16] = { 0, 0x54, 0x55, 0, 0x57, 0x58, 0x5A, 0, 0, 0, 0x56, 0, 0x5B, 0, 0x59, 0 };
    static s32 saved, sBig[16], sSmall[16];
    static u8 sFold[16];
    s32 i, j, half = is_mp1() ? 50 : 100;
    if (!saved) {
        for (i = 0; i < 16; i++) {
            sBig[i] = D_801012C8_shared_board[i];
            sSmall[i] = D_80101318_shared_board[i];
            sFold[i] = D_80101308_shared_board[i];
        }
        saved = 1;
    }
    for (i = 0; i < 16; i++) {
        s32 own = is_mp1() && big[i] != 0;
        D_801012C8_shared_board[i] = own ? (0x20A << 16) | big[i] : sBig[i];
        D_80101318_shared_board[i] = own ? (0x20A << 16) | small[i] : sSmall[i];
        D_80101308_shared_board[i] = own ? 0 : sFold[i];
    }
    if (is_mp1() && mpu_bomb_fs() != 0) D_801012C8_shared_board[6] = 0x300002B; // (the mushroom, whole to its right edge)
    if (is_mp1()) { // the shop space: MP3's Toad in black and white (without Ultimate's own files as he is)
        s32 own = mpu_bomb_fs() != 0;
        D_801012C8_shared_board[8] = own ? 0x3000002 : sBig[6];
        D_80101318_shared_board[8] = own ? 0x3000003 : sSmall[6];
        D_80101308_shared_board[8] = own ? 0 : sFold[6];
    }
    if (!is_mp1() && mp1_spaces_on()) { // MP1's mushroom and Mini-Game spaces, as they are there
        D_801012C8_shared_board[8] = mpu_bomb_fs() != 0 ? 0x300002B : (0x20A << 16) | 0x43;
        D_80101318_shared_board[8] = (0x20A << 16) | 0x5A;
        D_801012C8_shared_board[11] = (0x20A << 16) | 0x3F;
        D_80101318_shared_board[11] = (0x20A << 16) | 0x56;
        D_80101308_shared_board[8] = D_80101308_shared_board[11] = 0;
    }
    if (reverse_on()) { // the duel boards' reverse space, in the number of the path points, which have no picture (without Ultimate's own files a "?")
        s32 own = mpu_bomb_fs() != 0;
        D_801012C8_shared_board[3] = own ? 0x300002C : sBig[4 + 1];
        D_80101318_shared_board[3] = own ? 0x300002D : sSmall[4 + 1];
        D_80101308_shared_board[3] = own ? 0 : sFold[4 + 1];
    }
    if (((board() > 0 && !is_mp1()) || mpu_dark_on()) && mpu_bomb_fs() != 0) { // the star place where Baby Bowser is: MP2's black star
        D_801012C8_shared_board[10] = 0x3000004;
        D_80101318_shared_board[10] = 0x3000005;
        D_80101308_shared_board[10] = 0;
    }
    for (j = 0; j < 2; j++) {
        for (i = 0; i < 4; i++) {
            sCorners[j][i][0] = sCorners[j][i][0] < 0 ? -half : half;
            sCorners[j][i][2] = sCorners[j][i][2] < 0 ? -half : half;
        }
    }
}

// The faces and signs on the whole map (EB2F0.c: a file each; 11 is where the star is, and glows): MP2's boards have MP2's,
// in the order ultimate_vm.c's map_mark gives them; an MP1 board's star is Toad's, not the Millennium Star.
extern s32 D_801007A0_shared_board[13];
static void map_marks(void) {
    static const u8 mp2[13] = { 0xCF, 0xD0, 0, 0, 0, 0, 0xAD, 0xAC, 0xAF, 0xB0, 0xB1, 0xB2, 0xCE };
    static s32 saved, own[13];
    s32 i;
    if (!saved) {
        for (i = 0; i < 13; i++) own[i] = D_801007A0_shared_board[i];
        saved = 1;
    }
    for (i = 0; i < 13; i++) {
        D_801007A0_shared_board[i] = board() > 0 && !is_mp1() && mp2[i] != 0 ? 0x010A0000 + mp2[i]
                                   : is_mp1() && i == 11 ? own[9] : own[i];
    }
}

// The background store MBObjectSetup opens: MP2's for an MP2 board (FA250.c's body otherwise).
RECOMP_PATCH void func_800E6630_shared_board(u32 arg0) {
    HuArchive* temp_v0;
    s32* temp_v0_2;
    u32 temp_s0;

    if (board() > 0) {
        arg0 = is_mp1() ? MP1_BG_STORE : MP2_HVQ;
    }
    space_pictures();
    map_marks();
    D_80102DB0_shared_board = arg0;
    temp_v0 = HuMemMemoryAllocTemp(sizeof(HuArchive));
    dmaRead(arg0, (u8*)temp_v0, sizeof(HuArchive));
    D_80102DB4_shared_board = temp_v0->count;
    HuMemMemoryFreeTemp(temp_v0);
    temp_s0 = D_80102DB4_shared_board * 4;
    temp_v0_2 = HuMemMemoryAllocTemp(temp_s0);
    D_80101240_shared_board = temp_v0_2;
    dmaRead(arg0 + 4, (u8*)temp_v0_2, temp_s0);
    D_80102DCC_shared_board = HuMemMemoryAllocTemp(0x300);
    D_80101248_shared_board = NULL;
}

static s32 night(void);
extern s16 omovlhisidx;
extern omOvlHisData omovlhis[12];
void func_800E9344_shared_board(f32 near, f32 far);
extern s32 D_80105990_shared_board;
static const u8 sWholeMaps[6] = { 8, 15, 22, 29, 35, 42 }; // MP2's boards'
void board_picture_loaded(void); // background.c
#define WHOLE_MAP 5 // Chilly Waters' small picture of the whole board (MBObjectSetup's third number)
RECOMP_PATCH void MBBackLoad(s32 arg0) {
    s32 asked = arg0;
    if (board() > 0) {
        // MP3's opening (opboard) shows the board (3, 6, 9 ...) and then its scene (4, 7 ...): for an MP1 board the
        // scene is the board's picture under Chilly Waters' scene's camera (ultimate_roms.cpp).
        s32 scene = is_mp1() && omovlhis[omovlhisidx].overlayID == 0x53 && arg0 % 3 == 1;
        if (arg0 == WHOLE_MAP && omovlhis[omovlhisidx].overlayID != 0x53) {
            // EB2F0.c MBMapFullMain: MP2's boards have theirs; MP1's are made by ultimate_roms.cpp.
            arg0 = is_mp1() ? foreign_board()->background + 16 : night() ? 23 : sWholeMaps[board() - 1];
        } else {
            arg0 = foreign_board()->background + (scene ? 8 : 0);
            if (night()) arg0 = 0x15;
        }
    }
    MBBackCreate(arg0, 1);
    board_picture_loaded();
    D_80105990_shared_board = asked; // what the whole map asks for again as it closes
    if (board() > 0 && !is_mp1()) {
        // MP2's boards are seen from 11,133 away (an angle of 3 degrees). MP3 draws from 1000 before to 1000 behind
        // that (FA250.c func_800E9358), whose projection has 2 * near * far / (far - near) = 123,000 in it: more than
        // the N64's fixed point holds (32,767), and no space or player was drawn. This range has 22,300.
        func_800E9344_shared_board(6000.0f, 13000.0f);
    }
}

// The results after a minigame and after a battle, over a picture of the board: MP3's boards have theirs (4, 7, 10 ...;
// 0x17 off a board); on an MP1 or MP2 board its whole map.
extern u8 hvq_data_ROM_START[];
void func_80107024_mgresultboard(void);
void func_80105F50_mgresultbattle(void);
static void results_back(void) {
    s32 kept = mpu_board;
    if (GwSystem.playMode & 2) mpu_board = 0; // not on a board
    func_800E6630_shared_board((u32)hvq_data_ROM_START);
    if (GwSystem.playMode & 2) MBBackCreate(0x17, 0);
    else if (board() <= 0) MBBackCreate(4 + 3 * GwSystem.current_board_index, 0);
    else if (is_mp1()) MBBackCreate(foreign_board()->background + 16, 0);
    else MBBackCreate(night() ? 23 : sWholeMaps[board() - 1], 0);
    mpu_board = kept;
}
RECOMP_PATCH void func_80106FC8_mgresultboard(void) {
    results_back();
    func_80107024_mgresultboard();
}
RECOMP_PATCH void func_80105EF4_mgresultbattle(void) {
    results_back();
    func_80105F50_mgresultbattle();
}

// MP3's Bowser space: its room and Bowser are the game's own, not a piece of the board's map.
void Hu3DCamInit(u32);
void MBBackLoad(s32);
void func_800E9344_shared_board(f32, f32);
RECOMP_PATCH void func_801092D4_koopa(void) {
    s32 kept = mpu_board;
    mpu_board = 0;
    Hu3DCamInit(1);
    func_800E6630_shared_board((u32)hvq_data_ROM_START);
    MBBackLoad(2);
    func_800E9344_shared_board(100.0f, 10000.0f);
    mpu_board = kept;
}

// The opening's welcome names the board: MP3's message for Chilly Waters (0x180C, then a page about its snow) with an
// MP1 board's name. In MP3's text \x5C is an apostrophe, \x82 a comma, \x85 a full stop, \xC2 an exclamation mark.
#define MES_OPENING_WELCOME 0x180C
extern s16 D_80101482_shared_board;
void MBDlgWinInsertCreateY(s16 arg0, s32 arg1, u32 arg2, u32 arg3, u32 arg4, u32 arg5, u32 arg6, s16 arg7);
static char sWelcome[0xC0];

static char* text_add(char* to, const char* from) {
    while (*from) *to++ = *from++;
    return to;
}

static s32 opening_welcome(void) {
    const char* name = foreign_board()->name;
    char* to = text_add(sWelcome, "\x0B" "You\x5C" "re all here\xC2\nWelcome to the legendary\n\x05");
    char before = 0;
    s32 i;
    for (i = 0; name[i] != 0; i++) {
        char c = name[i];
        s32 inside = before != 0 && before != ' ' && !(i == 1 && name[0] == 'D' && c == 'K');
        before = c;
        if (c == '\'') c = 0x5C;
        else if (inside && c >= 'A' && c <= 'Z') c += 'a' - 'A';
        *to++ = c;
    }
    to = text_add(to, "\x19\xC2\x19\xFF\x0BNow\x82 before we begin\x82 we need\nto determine the turn order\x85\x19\xFF");
    *to = 0;
    return (s32)(u32)sWelcome;
}

RECOMP_PATCH void func_800EC92C_shared_board(s16 arg0, s32 arg1, u32 arg2, u32 arg3, u32 arg4, u32 arg5, u32 arg6) {
    if (arg1 == MES_OPENING_WELCOME && is_mp1()) {
        arg1 = opening_welcome();
    }
    D_80101482_shared_board = 1;
    MBDlgWinInsertCreateY(arg0, arg1, arg2, arg3, arg4, arg5, arg6, -1);
    D_80101482_shared_board = 0;
}

// MP2's space file for an MP2 board (FA250.c's body otherwise).
// Mario Party's mushroom spaces: MP3's item spaces, or (the Party page's option, p[17] in ultimate_menu.c) its own: the
// block has a mushroom, another roll at once, or a poisonous one, the next turn lost.
s32 mpu_mushrooms;               // 0: item spaces, 1: MP1's own, 2: item shops, 3: minigame spaces, for who lands there, 4: a mushroom, good or bad, as an item
void MBDlgResultWinExec(u32);
s32 mpu_wheel_alone(void);        // ultimate_menu.c
s32 mpu_wheel_only_alone(void);
s32 MBStatusDispMoveSet(s32 way);
s32 mpu_mushrooms_word;          // ... with whose Chance Time comes (4 | 8: 0 any game's), what MP1's boards get besides: 16 no added shop, 32 | 64 how many added item spaces
static u8 sMushroomSpaces[32];   // bit per space
static u8 sPoisoned;             // bit per player: loses the next turn
static u8 sTurnLost;             // ... which is this one
static u8 sHappened;             // the last landing was on a happening space (its event may have taken the player elsewhere)
static u8 sDuelHad;              // the landing whose event is over has been asked for a duel already
s32 mpu_boo_own; // every board has MP1's Boo, as MP1 plays him (Board Changes: Boo)
void mpu_mushrooms_set(s32 on) {
    mpu_boo_own = on >> 31 & 1;
    mpu_mushrooms = on >> 30 & 1 ? 4 : on & 3;
    mpu_mushrooms_word = on;
    sPoisoned = 0;
    sTurnLost = 0;
}
static void mushroom_space(s32 space, s32 is) {
    u8 bit = 1 << (space & 7);
    if (space >= 256) return;
    if (is) sMushroomSpaces[space >> 3] |= bit;
    else sMushroomSpaces[space >> 3] &= ~bit;
}

// Its Mini-Game spaces: item spaces too, or (the option p[18]) a minigame of any kind and game for everyone.
static s32 sOnePlayerAll; // 1 on any board, 0 (a game saved before there was a choice) not on MP1's, -1 item spaces on any
static u8 sMiniSpaces[32];
void mpu_minigame_spaces_set(s32 on) { sOnePlayerAll = on; }
static void mini_space(s32 space, s32 is) {
    u8 bit = 1 << (space & 7);
    if (space >= 256) return;
    if (is) sMiniSpaces[space >> 3] |= bit;
    else sMiniSpaces[space >> 3] &= ~bit;
}
static s32 is_mini_space(s32 space) {
    return space >= 0 && space < 256 && (sMiniSpaces[space >> 3] >> (space & 7) & 1);
}
static s32 is_mushroom_space(s32 space) {
    return space >= 0 && space < 256 && (sMushroomSpaces[space >> 3] >> (space & 7) & 1);
}

// The reverse spaces of MP3's duel boards: another roll at once, walked backwards as under a Reverse Mushroom. Item spaces to
// everything else, as the mushroom's.
static u8 sReverseSpaces[32];
static void reverse_space(s32 space, s32 is) {
    u8 bit = 1 << (space & 7);
    if (space >= 256) return;
    if (is) sReverseSpaces[space >> 3] |= bit;
    else sReverseSpaces[space >> 3] &= ~bit;
}
static s32 is_reverse_space(s32 space) {
    return space >= 0 && space < 256 && (sReverseSpaces[space >> 3] >> (space & 7) & 1);
}

// Spaces a party adds to MP1's boards (two battles, a shop, Game Guys) and MP2's (Game Guys), on blue and red ones: new_spaces.
s32 mpu_extras; // the party's: 1 no bonus stars, 2 | 4 how many Game Guys (3 none, 0: a party from before), 8 | 16 Bowser
                // spaces added to MP1's boards, 32 | 64 whose Bowser (0 both, 1 MP2's, 2 MP3's), from 128 on what the places are drawn by
                // (16 bits); then 2 bits each: MP1's mushroom and Mini-Game spaces added to MP2's and MP3's boards; 1 << 27
                // one battle space added to MP1's boards, not two, 1 << 29 none, 1 << 31 MP1's Bumper Ball Mazes on the wheels
static s16 sShopSpace = -1;
s32 mpu_duel_always; // players on one space duel in any turn, not only the last five (in the same word)
s32 mpu_chaos; // Chaos Mode: 1 the spaces are drawn by lot, 2 anew every turn (in the same word)
s32 mpu_reverse; // reverse spaces added to any board, two at most (in the same word)
s32 mpu_banks; // bank spaces added to MP1's boards (in the word above the wheel's, ultimate_menu.c)
static s16 sBankSpace[2] = { -1, -1 };
static s32 sFresh; // the spaces were just made
static s32 sBowserWaits; // MP2's Bowser is to come at the end of the round
static s16 sBabySpace = -1; // MP2 boards: where Baby Bowser is, a path point drawn as the black star
void mpu_extras_set(s32 word) {
    mpu_extras = word;
    sShopSpace = -1;
}

// The spaces to draw, by type (FA250.c's body): with either option on, the Mini-Game spaces are drawn as type 10, one
// MP3 doesn't use, which has MP1's own picture (space_pictures); they stay item spaces to everything else.
extern u8 (*D_801012C4_shared_board)[SPACES_MAX];
extern u8 D_80105268_shared_board[];
// Bowser's Multiplying Toads on one of MP3's own boards: the star has gone on, and where it was somebody still sells one:
// Baby Bowser, who keeps the coins. (MP2's boards have it in their own code.)
void mpu_board_log(s32 what, s32 a, s32 b);
extern s16 D_80105540_shared_board[]; // the sellers' places, a star place each
static s16 sFakeSpace = -1, sFakeGuide = -1; // the false star's place and its seller's
static s16 sStarSpace = -1, sStarGuide = -1; // the star's, as the board was last made
static Object* sFakeObj;
static s32 sFakeType; // he has been found out
#define SPEAKER_BABY 5
// The black star space on MP3's own boards (Board Changes): Baby Bowser at one of the star's places, as MP2 has him on its
// boards: from the start at one where the star is not, then always where the star has just been.
static s8 sDarkAt = -1;       // which of the star's places
static s8 sDarkWaits;         // ... once the star, just bought, has gone from it
static s16 sDarkTaken;        // the coins he has taken
static s16 sDarkSpace = -1;   // its space, on the board as it stands
static Object* sDarkObj;
s32 mpu_dark_on(void) {
    return board() == 0 && (mpu_mushrooms_word >> 27 & 1) && GwSystem.current_board_index < 6 && mpu_bomb_fs() != 0;
}
s32 mpu_fake_word(void) { // for a saved party: the false star, and the black star's
    return (sFakeSpace < 0 ? 0 : 0x10000 | sFakeSpace << 8 | sFakeGuide) | (sDarkAt < 0 ? 0 : 0x100000 | (sDarkAt & 7) << 17 | (sDarkTaken > 999 ? 999 : sDarkTaken) << 21);
}
void mpu_fake_set(s32 word) {
    sFakeSpace = word & 0x10000 ? word >> 8 & 0xFF : -1;
    sFakeGuide = word & 0x10000 ? word & 0xFF : -1;
    sDarkAt = word & 0x100000 ? word >> 17 & 7 : -1;
    sDarkTaken = word & 0x100000 ? word >> 21 & 0x3FF : 0;
    sDarkWaits = 0;
}
void mpu_fake_star(void) { // the star's place becomes the false one
    sFakeSpace = sStarSpace;
    sFakeGuide = sStarGuide;
    mpu_board_log(42, sFakeSpace, sFakeGuide);
}
#define MODEL_STAR_GUIDE 0x3A
void func_800461B4_main(s16);
Process* func_800EDB98_shared_board(Object*, f32, f32);
static void fake_star_made(void) {
    s32 j;
    if (board() != 0) return;
    for (j = 0; j < gTotalSpaces; j++) {
        if (MBMasuGet(j)->space_type != 0xE) continue;
        sStarSpace = j;
        sStarGuide = D_80105540_shared_board[GwSystem.star_spawn_indices[GwSystem.current_star_spawn]];
    }
    if (sFakeSpace == sStarSpace) sFakeSpace = -1;
    if (sFakeSpace < 0) return;
    MBMasuGet(sFakeSpace)->space_type = 3;
    if (sFakeObj != NULL) return;
    sFakeObj = MBModelCreate(MODEL_STAR_GUIDE, NULL);
    func_800461B4_main(sFakeObj->omObj1->model[0]);
    sFakeObj->flags |= 2;
    sFakeObj->scale.x = sFakeObj->scale.y = sFakeObj->scale.z = 0.6f;
    sFakeObj->velocity.x = 10.0f;
    func_800EDB98_shared_board(sFakeObj, 6.0f, 2.0f);
    sFakeObj->coords = MBMasuGet(sFakeGuide)->coords;
}
static void dark_made(void);
RECOMP_PATCH void func_800EBDAC_shared_board(void) {
    s32 i, j, n;
    fake_star_made();
    dark_made();
    if (D_801012C4_shared_board != NULL) HuMemMemoryFreeTemp(D_801012C4_shared_board);
    D_801012C4_shared_board = HuMemMemoryAllocTemp(SPACE_TYPES_TOTAL * SPACES_MAX);
    for (i = 0; i < SPACE_TYPES_TOTAL; i++) {
        for (n = 0, j = 0; j < gTotalSpaces; j++) {
            s32 type = MBMasuGet(j)->space_type;
            if (is_mp1()) {
                if (type == 6 && (sOnePlayerAll > 0 || mpu_mushrooms == 1 || mpu_mushrooms == 2 || mpu_mushrooms == 4) && is_mini_space(j)) type = 10;
                else if (type == 6 && mpu_mushrooms == 3 && is_mushroom_space(j)) type = 10;
            } else if (type == 8 || type == 11) {
                type = 3; // (never drawn there: the numbers are MP1's added spaces')
            } else if (type == 6 && is_mini_space(j)) {
                type = 11;
            } else if (type == 6 && is_mushroom_space(j)) {
                type = mpu_mushrooms == 1 || mpu_mushrooms == 4 ? 8 : mpu_mushrooms == 3 ? 11 : 6; // (as they are used: the party's option)
            }
            if (j == sShopSpace) type = 8; // (another it doesn't use)
            if (j == sFakeSpace && board() == 0) type = 14;
            if (j == sDarkSpace && board() == 0) type = 10;
            if (j == sBabySpace && !is_mp1() && type == 3) type = mpu_vm_baby_star() ? 14 : 10;
            if (type == 3) type = -1;
            else if (type == 6 && is_reverse_space(j)) type = 3; // (space_pictures)
            if (type == i) D_801012C4_shared_board[i][n++] = j;
        }
        D_801012C4_shared_board[i][n] = 0xFF;
        D_80105268_shared_board[i] = n;
    }
}

enum { MP1_DK = 7, MP1_PEACH, MP1_YOSHI, MP1_WARIO, MP1_LUIGI, MP1_MARIO, MP1_MAGMA, MP1_ETERNAL };
// The top of Mario's Rainbow Castle's tower, where its Toad or Bowser is met: MP1 has no space to be seen there. It is MP3's
// star place all the same (its items' star), but as a path point: nothing is drawn, and no star's sound played on it.
#define TOWER_TOP 60
RECOMP_PATCH void MBMasuTypeSet(s16 space, s32 type) {
    if (type == 0xE && space == TOWER_TOP && board() == MP1_MARIO) type = 3;
    if (space == sBabySpace) sBabySpace = -1;
    MBMasuGet(space)->space_type = type;
}
// MP2's type 15 is the star place with Baby Bowser (MP3's is Game Guy's).
void mpu_baby_space(s16 space) {
    MBMasuTypeSet(space, 3);
    sBabySpace = space;
}
s32 mpu_vm_baby(void);

// What MP1's own code finds at a space of its board: its own type of it, but for what a game changes (blue and red, and
// where the star is). MP3's numbers mean other things there: its path points (3) are MP1's minigame spaces.
static u8 sMp1Own[256];
s32 mpu_mp1_type(s32 i) {
    s32 now = MBMasuGet(i)->space_type, own = sMp1Own[i & 0xFF];
    if (now == 0xE || (board() == MP1_MARIO && i == TOWER_TOP)) return 5;
    if ((own == 1 || own == 2 || own == 5) && (now == 1 || now == 2)) return now;
    return own == 5 ? 1 : own;
}

RECOMP_PATCH s32 MBMasuCreate(s32 arg0, s32 arg1) {
    LinkData* var_s1_2;
    SpaceData* var_s1;
    s16* temp_v0_3;
    u16* var_s0_2;
    s32 var_s2;
    s32 var_v1;
    u16* temp_s3;

    sFakeObj = sDarkObj = NULL; // (the board is made anew)
    sDarkSpace = -1;
    sFresh = 1;
    for (var_s2 = 0; var_s2 < 32; var_s2++) sReverseSpaces[var_s2] = 0;
    if (!is_mp1()) for (var_s2 = 0; var_s2 < 32; var_s2++) sMushroomSpaces[var_s2] = sMiniSpaces[var_s2] = 0;
    if (board() > 0) {
        arg0 = is_mp1() ? MP1_DIR_SPACES : MP2_DIR_SPACES;
        arg1 = foreign_board()->spaces;
    }
    D_801012C0_shared_board = DataRead((arg0 << 0x10) | (arg1 << 0x10 >> 0x10));
    if (D_801012C0_shared_board != NULL) {
        D_80105278_shared_board = 0;
        D_8010527C_shared_board = 0;
        D_80105280_shared_board = 0;
        D_80105284_shared_board = 0;
        var_s0_2 = D_801012C0_shared_board;
        gTotalSpaces = var_s0_2[0];
        D_80105212_shared_board = is_mp1() ? var_s0_2[2] : var_s0_2[1];
        {
            // MP2 boards: at least 128 slots, the ones past the board's spaces blank (Chilly's shop and bank events
            // name spaces up to 0x77, which Mystery Land's 113 spaces don't reach: see mp2_shop)
            s32 slots = (board() > 0 && gTotalSpaces < 128) ? 128 : gTotalSpaces;
            s32 z;
            D_80105214_shared_board = HuMemMemoryAllocTemp(slots * 0x24);
            for (z = gTotalSpaces; z < slots; z++) {
                SpaceData* e = &D_80105214_shared_board[z];
                e->unk_00 = 0;
                e->unk_02 = 0;
                e->space_type = 3;
                e->coords.x = e->coords.y = e->coords.z = 0.0f;
                e->rot.x = e->rot.y = e->rot.z = 1.0f;
                e->event_list = NULL;
            }
        }
        var_s0_2 = func_800EAE00_shared_board(D_801012C0_shared_board, is_mp1() ? 6 : 4);
        var_s1 = D_80105214_shared_board;
        for (var_s2 = 0; var_s2 < gTotalSpaces; var_s2++) {
            var_s1->unk_00 = 1;
            var_s1->unk_02 = *var_s0_2++;
            var_s1->space_type = *var_s0_2++;
            if (is_mp1()) {
                if (var_s2 < 256) sMp1Own[var_s2] = var_s1->space_type;
                // MP1's types as MP3's: 7 the start (MP3's start is the first type 0), 0 path points; its minigame
                // space and mushroom space play MP3's item space; 5 (star) blue: the star places make it the star
                static const u8 sMp1Types[10] = { 3, 1, 2, 6, 4, 1, 5, 0, 6, 12 };
                mushroom_space(var_s2, var_s1->space_type == 8);
                mini_space(var_s2, var_s1->space_type == 3);
                var_s1->space_type = (var_s1->space_type < 10) ? sMp1Types[var_s1->space_type] : 3;
            }
            var_s1->coords.x = (((f32*)var_s0_2))[0] * 5.0f * MBBackMdlScaleGet();
            var_s1->coords.y = (((f32*)var_s0_2))[1] * 5.0f * MBBackMdlScaleGet();
            var_s1->coords.z = (((f32*)var_s0_2))[2] * 5.0f * MBBackMdlScaleGet();
            var_s0_2 += 6;
            var_s1->rot.x = MBBackMdlScaleGet();
            var_s1->rot.y = MBBackMdlScaleGet();
            var_s1->rot.z = MBBackMdlScaleGet();
            var_s1->event_list = NULL;
            var_s1 += 1;
        }
        D_80105218_shared_board = HuMemMemoryAllocTemp(D_80105212_shared_board * 8);
        temp_s3 = func_800EAE00_shared_board(D_801012C0_shared_board, is_mp1() ? 10 : 6);
        var_s1_2 = D_80105218_shared_board;
        for (var_s2 = 0; var_s2 < D_80105212_shared_board; var_s2++) {
            var_s0_2 = func_800EAE00_shared_board(temp_s3, var_s2 * 2);
            var_s1_2->chainIndicies = *var_s0_2++;
            var_s1_2->spaces = HuMemMemoryAllocTemp(((var_s1_2->chainIndicies << 1)));
            temp_v0_3 = var_s1_2->spaces;
            for (var_v1 = 0; var_v1 < var_s1_2->chainIndicies; var_v1++) {
                *temp_v0_3++ = *var_s0_2++;
            }
            var_s1_2 += 1;
        }
        DataClose(D_801012C0_shared_board);
        func_8001F95C_main(1, &MBMasuDraw_000FE314);
        D_80105262_shared_board = 1;
    }
    D_801054B6_shared_board = 0;
    D_801054F8_shared_board = 0;

    return 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Chilly Waters made an MP2 board.

typedef struct {
    s16 space;       // the type-8 spot at a chain's end
    s16 n;           // 2 or 3 ways
    s16 arrows[3];   // the spaces the arrows point at
    s16 chain[3];    // and where each goes on: chain, index
    s16 idx[3];
} Mp2Junction;

typedef struct {
    const s16 (*stars)[2];      // star space, Toad's spot
    const s16 (*ends)[4];       // chain end space, next chain, index, only for a player on this chain (-1 any)
    const Mp2Junction* juncs;
    const s16 (*banks)[2];      // bank space (type 7), the spot beside it where the bank appears
    const s16 (*shops)[2];      // item shop space (type 13 on a path), the spot the player walks to
    const s16 (*events)[2];     // the board's own events: space, activation (1 passing, 3 landing)
} Mp2BoardPaths;

void mpu_places_mend(void);
#include "ultimate_mp2_boards.h"  // tools/gen_mp2_boards.py, from MP2's ROM
#include "ultimate_mp1_boards.h"  // tools/gen_mp1_boards.py, from MP1's ROM
#include "ultimate_mp3_paths.h"   // tools/gen_mp3_paths.py, from MP3's: for Bowser's walk on its own boards

static const Mp2BoardPaths* paths(void) {
    if (board() <= 0) return &sMp3Paths[GwSystem.current_board_index < 6 ? GwSystem.current_board_index : 0];
    return is_mp1() ? &sMp1Paths[board() - 7] : &sMp2Paths[board() - 1];
}

void MB1_BranchHelpStart(void);
void MB1_BranchHelpEnd(void);
UnkEA790Struct* func_800D76A0_shared_board(s16 arg0, s16* arg1);
s32 func_800D742C_shared_board(UnkEA790Struct* arg0, s16 playerNo, s32 arg2);
s32 func_800D7250_shared_board(UnkEA790Struct* arg0, s32 arg1);
s32 func_800D7518_shared_board(UnkEA790Struct* arg0);
void func_800D6CA0_shared_board(UnkEA790Struct* arg0);
s32 MBPlayerComCheck(s16 playerNo);
void MBPlayerMotionSet(s32 playerNo, s16 arg1, u16 arg2);
GW_PLAYER* MBPlayerGet(s32 playerNo);
u8 rand8(void);
void mpu_board_log(s32 what, s32 a, s32 b);

static s16 sStars[STAR_POSITIONS_TOTAL];
static s16 sGuides[STAR_POSITIONS_TOTAL];
static s16 sBlockTbl[STAR_POSITIONS_TOTAL + 1];
static s16 sBlockExt[1] = { -1 };
#define MAX_EVENTS 96
static event_table_entry sEvents[MAX_EVENTS + 1];
#define MAX_MERGED 24
static event_list_entry sMerged[MAX_MERGED][7];

// A space holds one list of events (MBMasuEventTblAdd keeps the last): a space with several entries (a path's end that
// is a happening space too) gets one list of them all.
static s32 merge_events(s32 count) {
    s32 i, j, n, m = 0, out = 0;
    for (i = 0; i < count; i++) {
        event_list_entry* list = NULL;
        event_list_entry* e;
        s32 at = sEvents[i].space_index;
        for (j = 0; j < out && sEvents[j].space_index != at; j++) {}
        if (j < out) continue; // merged into its first entry already
        for (j = i + 1; j < count && list == NULL; j++) {
            if (sEvents[j].space_index == at && sEvents[j].event_list != sEvents[i].event_list && m < MAX_MERGED) list = sMerged[m++];
        }
        if (list != NULL) {
            n = 0;
            for (j = i; j < count; j++) {
                s32 same = 0, h;
                if (sEvents[j].space_index != at) continue;
                for (h = i; h < j; h++) {
                    if (sEvents[h].space_index == at && sEvents[h].event_list == sEvents[j].event_list) same = 1;
                }
                for (e = sEvents[j].event_list; !same && e->activation_type != 0 && n < 6; e++) list[n++] = *e;
            }
            list[n].activation_type = 0;
            list[n].execution_type = 0;
            list[n].event_fn = NULL;
        }
        sEvents[out].space_index = at;
        sEvents[out].event_list = list != NULL ? list : sEvents[i].event_list;
        out++;
    }
    return out;
}

// Tests ("Start by"): the players start just before a space, with coins.
static void start_by(s16 space) {
    s32 link, idx, i, links = D_80105212_shared_board;
    for (link = 0; link < links && space >= 0; link++) {
        for (idx = 1; idx < MBMasuLinkNumGet(link); idx++) {
            if (MBMasuLinkMasuIdGet(link, idx) != space) continue;
            for (i = 0; i < 4; i++) {
                GwPlayer[i].coin = 50;
                GwPlayer[i].clink = GwPlayer[i].nlink = link;
                GwPlayer[i].cidx = idx - 1;
                GwPlayer[i].nidx = idx;
            }
            return;
        }
    }
}

// A star place that is no place for him: the star's, a false one's, and on Spiny Desert its own mirage's (the board's word).
static s32 dark_not(s32 k, s32 now) {
    return k == now || paths()->stars[k][0] == sFakeSpace || (board() == 0 && GwSystem.current_board_index == 2 && k == GwSystem.boardData.halfWordBytes[0]);
}
static void dark_made(void) {
    const s16 (*stars)[2] = paths()->stars;
    s32 now = GwSystem.star_spawn_indices[GwSystem.current_star_spawn], k, was = sDarkSpace;
    if (!mpu_dark_on()) {
        sDarkSpace = -1;
        return;
    }
    if (sDarkAt >= 0 && sDarkAt != now) sDarkWaits = 0;
    if (sDarkWaits) return; // (the star has not gone yet)
    if (sDarkAt < 0 || dark_not(sDarkAt, now)) {
        k = rand8() & 7;
        while (dark_not(k, now)) k = (k + 1) & 7;
        sDarkAt = k;
    }
    sDarkSpace = stars[sDarkAt][0];
    if (was >= 0 && was != sDarkSpace && MBMasuGet(was)->space_type == 3) MBMasuGet(was)->space_type = 1;
    MBMasuGet(sDarkSpace)->space_type = 3; // (nobody stops there, and it takes no step of the dice)
    if (sDarkObj == NULL) {
        sDarkObj = MBModelCreate(0x39, NULL);
        mpu_board_log(47, sDarkSpace, stars[sDarkAt][1]);
        {
            s32 lab[20];
            if (board() == 0 && mpu_lab_get(lab) && (lab[17] & 8) && GwSystem.current_turn <= 1) start_by(sDarkSpace); // (tests: by Baby Bowser)
        }
    }
    sDarkObj->coords = MBMasuGet(stars[sDarkAt][1])->coords;
}

static s16 here(void) {
    GW_PLAYER* p = MBPlayerGet(GwSystem.current_player_index);
    return MBMasuLinkMasuIdGet(p->clink, p->cidx);
}

// The end of a chain: the path goes on in another (MP2's func_8005734C(-1, chain, index)).
static void mp2_chain_end(void) {
    const s16 (*e)[4] = paths()->ends;
    GW_PLAYER* p = MBPlayerGet(GwSystem.current_player_index);
    s16 at = here();
    for (; (*e)[0] >= 0; e++) {
        if ((*e)[0] == at) {
            if ((*e)[3] >= 0 && (*e)[3] != p->clink) {
                mpu_board_log(5, at, p->clink);
                return;  // a space this chain shares with another, passed in the middle of the other
            }
            mpu_board_log(1, at, (*e)[1]);
            MBMoveNextMasuSet(-1, (*e)[1], (*e)[2]);
            return;
        }
    }
    mpu_board_log(3, at, 0);
}

// Luigi's Engine Room: the red gates are up (MP1's word is 1 as a game begins, and goes up by one as they change over).
#define LUIGI_CROSSROAD 103 // (its red gates to the left and the right, a blue one ahead: MP1's func_800F7F78)
static s16 sWords[4]; // (the board events' words, below)
static s32 luigi_red(void) {
    return (mpu_vm_on() ? mpu_vm_word1(2) : sWords[0]) & 1;
}
// Where a gate of Luigi's sends who comes to it now: the path, -1 on along his own, -2 there is no gate there.
static s16 luigi_way(s16 space) {
    s32 red;
    if (board() != MP1_LUIGI) return -2;
    red = luigi_red();
    switch (space) {
        case 107: return red ? -1 : 1;
        case 104: return red ? 6 : 2;
        case 106: return red ? -1 : 3;
        case 111: return red ? 15 : 14;
        case LUIGI_CROSSROAD: return red ? 7 : -1;
    }
    return -2;
}

// A junction: the arrows MP2 shows there, then on along the chain chosen (a computer player picks at random).
static void mp2_junction(void) {
    const Mp2Junction* j = paths()->juncs;
    s16 at = here();
    s16 arrows[4];
    UnkEA790Struct* win;
    s32 sel, i, n;

    for (; j->space >= 0 && j->space != at; j++) {}
    if (j->space < 0) {
        mpu_board_log(4, at, 0);
        omDelPrcObj(NULL);
        return;
    }
    if (luigi_way(at) >= 0) { // (both gates shut: straight on, and nobody is asked)
        mpu_board_log(2, at, luigi_way(at));
        MBMoveNextMasuSet(-1, luigi_way(at), 0);
        omDelPrcObj(NULL);
        return;
    }
    for (i = 0; i < j->n; i++) arrows[i] = j->arrows[i];
    arrows[j->n] = -1;
    MBPlayerMotionSet(-1, -1, 2);
    HuPrcVSleep();
    MB1_BranchHelpStart();
    win = func_800D76A0_shared_board(GwSystem.current_player_index, arrows);
    func_800D742C_shared_board(win, GwSystem.current_player_index, 0);
    if (MBPlayerComCheck(-1)) {
        n = rand8() % j->n;
        for (i = 0; i < n; i++) {
            func_800D7250_shared_board(win, -2);
        }
        func_800D7250_shared_board(win, -4);
    }
    sel = func_800D7518_shared_board(win);
    func_800D6CA0_shared_board(win);
    MB1_BranchHelpEnd();
    if (sel < 0 || sel >= j->n) sel = 0;
    mpu_board_log(2, at, j->chain[sel]);
    MBMoveNextMasuSet(-1, j->chain[sel], j->idx[sel]);
    omDelPrcObj(NULL);
}

// A bank: Chilly Waters' own (MB1Ev_BankMasu) without its pop-up bank and coin plate and their noises: MP2's bank is
// painted on the board, and there only the window opens. The same rules (MP2's too): 5 coins in passing, all of them
// out for who lands; and MP3's Koopa Card.
extern s16 D_8011D3A0_ChillyWaters[];  // the bank coin piles' spaces (Chilly: 114, 112)
s32 func_800DCD9C_shared_board(s32);
s32 func_800DBEC0_shared_board(s32);
void func_800DB884_shared_board(s32);
void func_800EC6A8_shared_board(void);
void func_800EC9DC_shared_board(void);
void func_80112FA8_ChillyWaters(void);
void func_8004ACE0_main(s32, s16);
void MBDlgWinInsertCreate(s16 who, s32 mes, s32 a, s32 b, s32 c, s32 d, s32 e);
void MBDlgWinClose(void);
void MBDlgWinKill(void);
void MBDlgWinExec(s32, s32);
void MBCoinTakeCreate(s32 player, s32 coins);
void MBCoinChangeCreate(s32 player, s32 coins);
void MBStatusItemIconSprReinit(s32 player);
void MBItemRemoveEmpty(s32);
s32 MBItemFind(s32, s32);
void MBPlayerVibrate(s16, s16);
void MB1_MapScroll(void);
void MB1_BankCoinHide(void);
extern s16 mbItemBtnF;
#define D_8011E058 ((void*)0x8011E058) // the Yes / No / View Map choice of MB1Ev_BankMasu
#define ITEM_KOOPA_CARD 15

static void bank_number(char* out, s32 n) {
    char t[8];
    s32 k = 0;
    do {
        t[k++] = '0' + n % 10;
        n /= 10;
    } while (n > 0 && k < 7);
    while (k > 0) *out++ = t[--k];
    *out = 0;
}

static void bank_said(void) {
    func_800EC9DC_shared_board();
    MBDlgWinClose();
    MBDlgWinKill();
}

static void bank_visit(s16 at) {
    s32 cur = GwSystem.current_player_index;
    s32 passing = func_800DCD9C_shared_board(cur) > 0;
    s32 card = 0;
    char one[16], two[16];

    mpu_board_log(10, at, GwSystem.bank_coins);
    if (!passing) MBPlayerVibrate(-1, 3);
    MBPlayerMotionSet(-1, -1, 2);
    if (passing) func_800DBEC0_shared_board(cur);
    HuPrcSleep(8);

    while (MBItemFind(-1, ITEM_KOOPA_CARD) != -1) {
        s32 ret;
        MBDlgWinInsertCreate(-1, 0x3A1D, 0, 0, 0, 0, 0);
        ret = MB1Ev_YesNoChoiceGet(D_8011E058, 0);
        MBDlgWinClose();
        MBDlgWinKill();
        if (ret == 2) {
            MB1_MapScroll();
            continue;
        }
        card = ret == 0;
        break;
    }

    if (card) {
        bank_number(one, GwSystem.bank_coins);
        MBDlgWinInsertCreate(2, GwSystem.bank_coins != 0 ? 0x3A1E : 0x3A1F, GwSystem.bank_coins != 0 ? (s32)one : 0, 0, 0, 0, 0);
        bank_said();
        if (GwSystem.bank_coins != 0) {
            mbItemBtnF = 0;
            func_80112FA8_ChillyWaters();
            mbItemBtnF = 1;
        } else {
            MBDlgWinInsertCreate(2, 0x3A21, 0, 0, 0, 0, 0);
            bank_said();
            GwPlayer[cur].itemNo[MBItemFind(-1, ITEM_KOOPA_CARD)] = -1;
            MBItemRemoveEmpty(cur);
            MBStatusItemIconSprReinit(cur);
        }
    } else if (passing) {
        s32 pay = GwPlayer[cur].coin < 5 ? GwPlayer[cur].coin : 5;
        bank_number(one, pay == 0 ? GwSystem.bank_coins : pay < 5 ? pay : GwSystem.bank_coins + 5);
        bank_number(two, GwSystem.bank_coins + pay);
        MBDlgWinInsertCreate(2, pay == 0 ? 0x1202 : pay < 5 ? 0x1201 : 0x1200, (s32)one, pay > 0 && pay < 5 ? (s32)two : 0, 0, 0, 0);
        if (pay > 0) {
            MBDlgWinClose();
            GwSystem.bank_coins += pay;
            MB1_BankCoinHide();
            MBCoinChangeCreate(cur, -pay);
            MBCoinTakeCreate(cur, -pay);
            HuPrcSleep(30);
            func_800EC6A8_shared_board();
        }
        bank_said();
    } else if (GwSystem.bank_coins != 0) {
        bank_number(one, GwSystem.bank_coins);
        MBDlgWinInsertCreate(2, 0x1203, (s32)one, 0, 0, 0, 0);
        func_800EC9DC_shared_board();
        MBDlgWinClose();
        MBCoinChangeCreate(cur, GwSystem.bank_coins);
        MBCoinTakeCreate(cur, GwSystem.bank_coins);
        GwSystem.bank_coins = 0;
        MB1_BankCoinHide();
        MBVecForwardSet(&MBPlayerGet(cur)->player_obj->rot);
        MBPlayerMotionSet(-1, 5, 0);
        func_8004ACE0_main(0x274, cur);
        HuPrcSleep(30);
        MBPlayerMotionSet(-1, -1, 2);
        func_800EC6A8_shared_board();
        bank_said();
    } else {
        MBDlgWinExec(2, 0x1204);
    }
    if (passing) {
        func_800DB884_shared_board(cur);
        HuPrcSleep(10);
    }
}

s32 mpu_vm_bowser_bank(void); // (ultimate_vm.c)
static void mp2_bank(void) {
    const s16 (*bk)[2] = paths()->banks;
    s16 at = MBMasuCurGet();
    for (; (*bk)[0] >= 0 && (*bk)[0] != at; bk++) {}
    if ((*bk)[0] < 0) return;
    mpu_board_log(10, at, GwSystem.bank_coins);
    if (!mpu_vm_bowser_bank()) bank_visit(at);
}

// The item shop: Chilly Waters' own (MB1Ev_ShopMasu, asm), which pops its shop up beside its two shop spaces (119, 124).
// On any other space it opens only the window (as it does for the Item Shop phone), as MP2's does: its shop is
// painted on the board.
void MB1Ev_ShopMasu(void);
#define SHOP_STOCK (*(s32*)0x8011E1D8) // which of Chilly's two shops' goods
s32 mpu_vm_bowser_shop(void); // (ultimate_vm.c)
// Who keeps the shop says so as MP3's comes up beside its space (0x8010BAC8): Baby Bowser, or Toad, who has another
// voice for a player he can sell nothing to (no coins, three items, the last turn). A shop that opens only its window is silent.
static void shop_voice(s32 host) {
    s32 me = GwSystem.current_player_index;
    if (me >= 4) return;
    HuAudFXPlay(host == 2 ? 0x2A0
                : GwPlayer[me].coin == 0 || MBItemFindEmpty(me) == -1 || GwSystem.current_turn == GwSystem.total_turns ? 0x29A : 0x298);
}
static void mp2_shop(void) {
    const s16 (*sh)[2] = paths()->shops;
    GW_PLAYER* p = MBPlayerGet(GwSystem.current_player_index);
    s16 at = MBMasuLinkMasuIdGet(p->clink, p->cidx);

    for (; (*sh)[0] >= 0 && (*sh)[0] != at; sh++) {}
    if ((*sh)[0] < 0) {
        return;
    }
    mpu_board_log(12, at, (*sh)[1]);
    if (at == 131 && mpu_vm_bowser_shop()) { // (Bowser Land's second alone: its first, 140, has the code of every board's shop)
        MBMasuCurSet(at);
        return;
    }
    SHOP_STOCK = 0;
    {
        s16* who = (s16*)((u8*)&GwSystem + 0x54); // whose shop it is: 0 either's, 1 Toad's, else Baby Bowser's
        s32 lab[20], was = *who;
        if (mpu_lab_get(lab) && lab[18] == 995) *who = 2; // (Debug Tests)
        if (*who == 0) *who = rand8() % 3 == 0 ? 2 : 1; // (MP3's own odds)
        shop_voice(*who);
        MB1Ev_ShopMasu();
        *who = was;
    }
    MBMasuCurSet(at);
}

// The board's own events (happening spaces, trains, gates, Boos, tolls ...): the MP2 helper opens MP2's board with the
// players where they stand and plays MP2's event there (request 1400 + board, engines/mp2 patches/ultimate_helper.c),
// then the players go on here from where it left them. What a board keeps between events is the helper's, but its first
// four words, which are kept here too as its rounds and turns move them: Horror Land's day and night (0, 1 day, 2, 3
// night), Bowser Land's rounds to the parade, Mystery Land's curses (by player).
s32 mpu_foreign_minigame(s32 game, s32* request, s32* result);
void func_800E9AF0_shared_board(Vec* arg0, s32 arg1);
void MBPlayerPosFixSet(s32 playerNo, s32 arg1);
extern s32 mbWalkNum;
extern s32 D_80105288_shared_board;
extern s16 D_800C9930_main;
#define ITEM_SKELETON_KEY 1
#define EVENT_WORDS 4
static s16 sWords[EVENT_WORDS];
static s32 sBoardGame;
#include "ultimate_save.h"
// Mario Party's boards go the same way through the MP1 helper (engines/mp1), whose words these are by board
// (sEventWords there): DK's Thwomps' sides (one a word), which of Yoshi's two spots has Toad, Luigi's doors, Toad (0) or
// Bowser at Mario's castle, Magma Mountain's eruption (the turns left, whose they are, 1 as it ends).
static s32 sWordsKnown; // an event has told them (what a board starts from is not always 0)
static u8 sErupted[256]; // Magma Mountain: the blue spaces the eruption made red

// Yoshi's and Mario's stars don't move about: MP1's own Toad sells them, in an event.
static s32 own_star(void) {
    return board() == MP1_YOSHI || board() == MP1_MARIO;
}
static void own_star_place(s16* star, s16* guide) {
    if (board() == MP1_YOSHI) {
        s32 swapped = mpu_vm_on() ? mpu_vm_word1(5) : sWords[0]; // (Toad and Bowser have changed islands)
        *star = swapped ? 76 : 74; // (MP1's 0x800F7E24, 0x800F7E8C: on 74 Bowser waits once they have, on 76 until then)
        *guide = swapped ? 59 : 58;
    } else {
        *star = 60;
        *guide = 4;
    }
}

// Chaos Mode's blue spaces are not where MP1's own are, and it has red ones of its own: while Magma Mountain erupts (MP1 has
// one of its blue spaces red) every blue one there is becomes red, and those alone are blue again as it ends. 1: that is done.
s32 mpu_eruption_chaos(void) {
    s32 i, on = 0, n = 0;
    if (!mpu_chaos || board() != MP1_MAGMA || !mpu_vm_on()) return 0;
    for (i = 0; i < gTotalSpaces && i < 256; i++) on |= sMp1Own[i] == 1 && mpu_vm_space(i) == 2;
    for (i = 0; i < gTotalSpaces && i < 256; i++) {
        const s32 type = MBMasuGet(i)->space_type;
        if (on && type == 1) {
            MBMasuTypeSet(i, 2);
            sErupted[i] = 1;
            n++;
        } else if (!on && sErupted[i]) {
            if (type == 2) MBMasuTypeSet(i, 1), n++;
            sErupted[i] = 0;
        }
    }
    if (n) {
        mpu_board_log(57, on, n);
        func_800EBDAC_shared_board();
    }
    return 1;
}
static void eruption_show(void) {
    s32 i;
    if (mpu_eruption_chaos()) return;
    if (mpu_vm_on()) { // MP1's own code says (vm_types_in_chain); the star places, laid as blue after it, are red too
        for (i = 0; i < gTotalSpaces && i < 256; i++) {
            if (mpu_vm_space(i) == 2 && MBMasuGet(i)->space_type == 1) MBMasuTypeSet(i, 2);
        }
        func_800EBDAC_shared_board();
        return;
    }
    for (i = 0; i < gTotalSpaces && i < 256; i++) {
        if (sWords[0] > 0 && MBMasuGet(i)->space_type == 1) {
            MBMasuTypeSet(i, 2);
            sErupted[i] = 1;
        } else if (sWords[0] <= 0 && sErupted[i]) {
            if (MBMasuGet(i)->space_type == 2) MBMasuTypeSet(i, 1);
            sErupted[i] = 0;
        }
    }
}
extern Object* D_8011FA70_ChillyWaters; // the star where it stands

// Where Yoshi's Toad is now. (The board's places are laid before its own program says which island he starts on.)
static void own_star_now(void) {
    if (own_star()) {
        s16 star, guide;
        s32 i;
        own_star_place(&star, &guide);
        if (star != mb1ev_StarMasu[0]) {
            MBMasuTypeSet(mb1ev_StarMasu[0], 3);
            MBMasuTypeSet(star, 0xE);
        }
        for (i = 0; i < STAR_POSITIONS_TOTAL; i++) {
            mb1ev_StarMasu[i] = star;
            mb1ev_StarGuideMasu[i] = guide;
            MBMasuStarSet(i, guide);
        }
        if (D_8011FA70_ChillyWaters != NULL) D_8011FA70_ChillyWaters->coords = MBMasuGet(guide)->coords;
        func_800EBDAC_shared_board();
    }
}

// What an event changed on an MP1 board, shown here.
static void mp1_event_shown(void) {
    if (board() == MP1_MAGMA) eruption_show();
    own_star_now();
}

// Horror Land by night has its own picture (MP2's store, 0x15).
static s32 night(void) {
    return board() == 3 && (mpu_vm_on() ? mpu_vm_word2(0) : sWords[0]) >= 2;
}

static s16 sHidden1 = -1; // where MP1's hidden block is
static void events_new_game(void) {
    s32 i;
    sBoardGame++;
    sHidden1 = -1;
    mpu_vm_new_game();
    for (i = 0; i < EVENT_WORDS; i++) sWords[i] = 0;
    if (board() == 4 || board() == 6) sWords[0] = 5;
    sWordsKnown = !is_mp1() || board() == MP1_DK || board() == MP1_YOSHI || board() == MP1_LUIGI || board() == MP1_MARIO || board() == MP1_MAGMA;
    for (i = 0; i < 256; i++) sErupted[i] = 0;
    mpu_load_board(); // (a loaded party: as they were)
}

// What the board keeps for a saved party (ultimate_menu.c): its events' words and its red spaces.
void mpu_board_keep(MpuBoardKept* k, s32 back) {
    s32 i;
    for (i = 0; i < EVENT_WORDS; i++) if (back) sWords[i] = k->words[i]; else k->words[i] = sWords[i];
    for (i = 0; i < 256; i++) if (back) sErupted[i] = k->erupted[i]; else k->erupted[i] = sErupted[i];
    if (back) { sWordsKnown = k->known; sPoisoned = k->poisoned; sTurnLost = k->turn_lost; }
    else { k->known = sWordsKnown; k->poisoned = sPoisoned; k->turn_lost = sTurnLost; }
}

static s32 item_slot(GW_PLAYER* p, s32 item) {
    s32 i;
    for (i = 0; i < 3; i++) {
        if (p->itemNo[i] == item) return i;
    }
    return -1;
}

#define ACT_GUIDE 100 // the board's guide shows its star: 100 the first, 101 the next (the helpers' event 4)
static s32 foreign_event(s16 space, s16 act) {
    static s32 req[26 + 24];
    static s32 res[9 + 29];
    s32 k, i, cur = GwSystem.current_player_index;
    s32 played, dark = night();

    if (mpu_vm_on() && act < ACT_GUIDE) { // its own code runs here (ultimate_vm.c)
        s16 was = MBMasuCurGet();
        if (space >= 0) MBMasuCurSet(space);
        played = mpu_vm_event(space, act, 1);
        MBMasuCurSet(was);
        return played;
    }
    req[0] = 1400 + (is_mp1() ? board() - MP1_DK : board() - 1);
    for (k = 0; k < 4; k++) {
        GW_PLAYER* p = &GwPlayer[k];
        req[1 + k] = p->chr;
        req[5 + k] = (p->stat & 1) ? 1 : 0;
        req[9 + k] = p->cpu_difficulty;
        req[13 + k] = 0;
        req[17 + k] = p->coin;
        req[21 + k] = p->star;
        req[33 + k] = p->clink;
        req[37 + k] = p->cidx;
        req[41 + k] = !is_mp1() && item_slot(p, ITEM_SKELETON_KEY) >= 0 ? ITEM_SKELETON_KEY : -1;  // the same number in MP2
    }
    req[25] = cur < 4 ? cur : 0;
    req[26] = sBoardGame;
    req[27] = space;
    req[28] = act;
    req[29] = GwSystem.current_turn;
    req[30] = GwSystem.total_turns;
    k = GwSystem.star_spawn_indices[GwSystem.current_star_spawn];
    req[31] = k < 0 ? 0 : k > 6 ? 6 : k;
    req[32] = mbWalkNum;
    req[45] = sWordsKnown;
    for (i = 0; i < EVENT_WORDS; i++) req[46 + i] = sWords[i];

    if (act >= ACT_GUIDE) {
        played = mpu_foreign_minigame(is_mp1() ? 1 : 2, req, res);
        mpu_board_log(played ? 16 : 17, space, act);
        return played;
    }
    WipeCreateOut(0, 0x10);
    HuPrcSleep(0x11);
    played = mpu_foreign_minigame(is_mp1() ? 1 : 2, req, res);
    if (played) {
        for (k = 0; k < 4; k++) {
            GW_PLAYER* p = &GwPlayer[k];
            s32 item = res[25 + k];
            p->coin = res[1 + k] < 0 ? 0 : res[1 + k] > 999 ? 999 : res[1 + k];
            p->star = res[5 + k] < 0 ? 0 : res[5 + k] > 99 ? 99 : res[5 + k];
            if (res[9 + k] != req[33 + k] || res[13 + k] != req[37 + k]) {
                MBMoveMasuSet(k, res[9 + k], res[13 + k]);
                p->nlink = res[17 + k];
                p->nidx = res[21 + k];
            } else if (k == cur && act == 1) {
                p->nlink = res[17 + k];
                p->nidx = res[21 + k];
            }
            if (item < 0 && req[41 + k] >= 0) {
                p->itemNo[item_slot(p, ITEM_SKELETON_KEY)] = -1;
            }
        }
        for (i = 0; i < EVENT_WORDS; i++) sWords[i] = res[33 + i];
        sWordsKnown = 1;
        if (is_mp1()) mp1_event_shown();
    }
    mpu_board_log(played ? 16 : 17, space, act);
    if (night() != dark) {
        MBBackKill();
        MBBackLoad(0);
    }
    MBPlayerMotionSet(-1, -1, 2);
    for (k = 0; k < 4; k++) MBPlayerPosFixSet(k, 1);
    if (cur < 4) func_800E9AF0_shared_board(&MBPlayerGet(cur)->player_obj->coords, 0);
    HuPrcVSleep();
    WipeCreateIn(0, 0x10);
    HuPrcSleep(0x11);
    return played ? res[37] : 0;
}

// The board's event 4 (as a game starts and when the star has moved): MP3's Tumble shows the star. On MP1's and MP2's
// boards their own guide does, in their own scene. Where MP1's star never moves (its cake, Yoshi's, Mario's) he does so
// once. Eternal Star's says each Baby Bowser has a star, which isn't so here: Tumble still.
void MB1Ev_StarMapView(void);
void MBExit(void);
void MB1_ObjectSetup(void);
static s32 guide_skip(s32 first) { // his star never moves, or (tests) straight to the first turn
    s32 lab[20];
    if (board() > 0 && mpu_lab_get(lab) && (lab[17] & 64) && first) return 2;
    return own_star() || board() == MP1_PEACH;
}
static void guide_show(void) {
    s32 first = GwSystem.current_star_spawn == 0 && GWBoardFlagCheck(4) == 0;
    s32 fixed = guide_skip(first);
    if (board() <= 0 || (!(fixed == 2 || (fixed && !first)) && !foreign_event(-1, first ? ACT_GUIDE : ACT_GUIDE + 1))) {
        MB1Ev_StarMapView();
        return;
    }
    MBExit();
    omOvlReturnEx(1);
    omOvlKill();
    HuPrcVSleep();
}

// Eternal Star's seven stars, each with a Baby Bowser: the spaces look it (a Chance Time one where a star has gone, as
// on the original), and MP3's idea of "the star" (its items') is one of those still there: any of them, drawn each time the board comes up (the Magic Lamp's
// genie, the user's rule).
extern Object* D_8011FA78_ChillyWaters[];
s32 mpu_vm_space(s16 space);
static void eternal_stars(void) {
    s32 i, any = -1, many = 0;
    if (board() != MP1_ETERNAL) return;
    for (i = 0; i < 7; i++) {
        s32 there = mpu_vm_space(mb1ev_StarMasu[i]) == 5;
        MBMasuTypeSet(mb1ev_StarMasu[i], there ? 0xE : 5);
        if (there && rand8() % ++many == 0) any = i;
    }
    if (any >= 0) GwSystem.star_spawn_indices[GwSystem.current_star_spawn] = any;
    if (D_8011FA70_ChillyWaters != NULL) MBModelDispOff(D_8011FA70_ChillyWaters);
}

RECOMP_PATCH void MB1Ev_OpStarMapView(void) {
    Hu3DCamInit(2);
    CameraScissorSet(1, &D_8011E8B8_ChillyWaters);
    MB1_ObjectSetup();
    if (board() > 0) { // his own scene on his own board (ultimate_vm.c)
        s32 first = GwSystem.current_star_spawn == 0 && GWBoardFlagCheck(4) == 0, skip = guide_skip(first);
        if (skip != 2 && (!skip || first) && mpu_vm_board(4)) {
            eternal_stars();
            return;
        }
    }
    MBStart(2);
    omAddPrcObj(guide_show, 0x1005, 0x1000, 0);
}

// MP1's and MP2's boards have seven star places, MP3's eight: the eighth (mp2_spaces' own) stays last in the order and is never
// come to. After the seventh the order is made anew, as theirs do it: their own scenes have only seven, and what comes after
// those in their memory is another thing (the guide showed "The next Star is here" where there was none).
void MB1Ev_StarShuffle(void);
static void star_eighth_last(void) {
    s8* at = &GwSystem.star_spawn_indices[0];
    s32 k;
    for (k = 0; k < STAR_POSITIONS_TOTAL - 1; k++) if (at[k] == STAR_POSITIONS_TOTAL - 1) at[k] = at[STAR_POSITIONS_TOTAL - 1];
    at[STAR_POSITIONS_TOTAL - 1] = STAR_POSITIONS_TOTAL - 1;
}
static void star_of_seven(void) {
    s8* at = &GwSystem.star_spawn_indices[0];
    if (GwSystem.current_star_spawn == STAR_POSITIONS_TOTAL - 1) {
        // (A party saved by an older version may have the star there: it stays where it is.)
        const s32 stays = at[STAR_POSITIONS_TOTAL - 1] != STAR_POSITIONS_TOTAL - 1;
        const s32 was = at[stays ? STAR_POSITIONS_TOTAL - 1 : STAR_POSITIONS_TOTAL - 2];
        s32 k, first = stays ? 0 : STAR_POSITIONS_TOTAL - 2;
        GwSystem.current_star_spawn = 0;
        GWBoardFlagSet(4); // (every place has had it)
        MB1Ev_StarShuffle();
        star_eighth_last();
        for (k = 0; k < STAR_POSITIONS_TOTAL - 1; k++) if (at[k] == was) break; // the last one: never the first again at once
        if (k < STAR_POSITIONS_TOTAL - 1 && (stays || k == 0)) {
            at[k] = at[first];
            at[first] = was;
        }
        return;
    }
    star_eighth_last();
}

// Mario Party's Boos (the board events that open its scene 0x65): MP3's Boo in their place, who asks for coins like
// MP2's and MP3's (MP1's steals coins for nothing): { board, the space passed, where Boo stands }.
static const s16 sMp1Boos[][3] = {
    { MP1_DK, 129, 0x6F }, { MP1_DK, 10, 0x62 }, { MP1_YOSHI, 73, 0x3E }, { MP1_WARIO, 106, 0x55 }, { MP1_LUIGI, 105, 0x51 },
    { MP1_MARIO, 59, 1 }, { MP1_MAGMA, 68, 0x40 }, { MP1_ETERNAL, 86, 0 }, { -1, -1, -1 },
};
void MB1Ev_Teresa(void);
void MB1_TeresaGuideCreateAll(void);
extern s16 D_8011D39C_ChillyWaters[];    // where Chilly Waters' Boo stands
extern s16 D_8011D354_ChillyWaters[][2]; // ... and on the whole map
extern Object* D_8011FB08_ChillyWaters;  // Boo, copied for the event

static Object* sBooStanding[2]; // at his places, but for his event
static s32 boo_at(s16 space) {
    s32 i;
    for (i = 0; sMp1Boos[i][0] >= 0; i++) {
        if (sMp1Boos[i][0] == board() && (space < 0 || sMp1Boos[i][1] == space)) return i;
    }
    return -1;
}

// Boo of the board: at his place on MP1's, out of sight on the others (MP2's own events have theirs; the Boo Bell's
// scene copies this model).
static void boo_create(void) {
    s32 boo = boo_at(-1), i;
    D_8011D39C_ChillyWaters[0] = boo >= 0 ? sMp1Boos[boo][2] : 0;
    D_8011D354_ChillyWaters[0][0] = D_8011D354_ChillyWaters[0][1] = -200;
    MB1_TeresaGuideCreateAll();
    D_8011FB08_ChillyWaters->coords.y = -20000.0f; // (hidden: the event's copies are made from it)
    sBooStanding[0] = sBooStanding[1] = NULL;
    for (i = 0; boo >= 0 && !mpu_boo_own && i < 2 && sMp1Boos[boo + i][0] == board(); i++) { // (DK's has two; MP1's own the board itself makes)
        // (his own model, not a copy of the event's: that one can fade, and what can isn't drawn behind a dice block)
        Object* it = i == 0 ? MBModelCreate(0xA, NULL) : MBModelLinkCreate(sBooStanding[0]);
        if (it == NULL) break;
        it->velocity.x = 15.0f;
        it->coords = MBMasuGet(sMp1Boos[boo + i][2])->coords;
        it->flags |= 2;
        it->scale.x = it->scale.y = it->scale.z = 0.5f; // (Mario Party's Boo is about a player's size)
        sBooStanding[i] = it;
    }
}

// Mario Party's Koopa Troopa, who gives coins to those who pass the start (his event is the helper's): MP3's model of
// him stands at his place on each board (Eternal Star has none).
#define MODEL_KOOPA 0x2C
static void koopa_create(void) {
    static const s16 at[8] = { 0x5D, 0x3A, 0x37, 0x3D, 0x46, 0, 0x39, -1 }; // by board: his events' spots
    s32 b = board() - MP1_DK;
    Object* koopa;
    if (b < 0 || b > 7 || at[b] < 0) return;
    koopa = MBModelCreate(MODEL_KOOPA, NULL);
    koopa->coords = MBMasuGet(at[b])->coords;
    koopa->flags |= 2;
    MBMotionSet(koopa, -1, 2);
}

// The Magic Lamp on MP2's boards (as MB1Ev_ItemMajinLamp): MP2's own lamp and its sound, then MP2's own genie
// (func_800FC9E0_shared_board, ultimate_vm.c).
#define LAMP_SPARK ((void (*)(Vec*, f32, f32, s32, const Vec*, s32))0x8010F088) // func_8010F088_ChillyWaters
Object* vm_model_create2(s32 model, u32* motions);
s32 vm_sound2(s16 n);
void func_800EB24C_shared_board(s16, s8*, s8*);
void func_800FC9E0_shared_board(void);
void func_8004A7C4_main(s32);
void func_8004A0E0_main(void);
void* MBPlayerVibrateObjCreate(s16, s16, s16);
void MBPlayerVibrateObjKill(void*);
void WipeColorSet(u8, u8, u8);
static void lamp_floats(Object* lamp, s32 angle, s32 i) {
    static const Vec dir[8] = {
        { 1.0f, 1.0f, 1.0f }, { 1.0f, 2.0f, 1.0f }, { 0.0f, 2.0f, 1.0f }, { -1.0f, 1.0f, 1.0f },
        { -1.0f, -1.0f, 1.0f }, { 0.0f, -1.0f, 1.0f }, { -1.0f, 2.0f, 1.0f }, { 1.0f, -1.0f, 1.0f }
    };
    Vec at;
    lamp->coords.y = 2.0f * sindf(angle) + 30.0f;
    if (!(i & 1)) return;
    at.x = lamp->coords.x - 15.0f;
    at.y = lamp->coords.y + 15.0f;
    at.z = lamp->coords.z;
    LAMP_SPARK(&at, 0.1f, 2.0f, 1, &dir[(i / 2) & 7], 0);
}
static void mp2_lamp(void) {
    GW_PLAYER* p = MBPlayerGet(-1);
    Object* lamp;
    void* shake;
    s32 angle, i = 0;
    s8 link, at;
    ((void (*)(void))0x8010FE54)(); // func_8010FE54_ChillyWaters
    lamp = vm_model_create2(0x71, NULL);
    Hu3DModelScaleSet(lamp->omObj1->model[0], 0.0f, 0.0f, 0.0f);
    lamp->coords = p->player_obj->coords;
    for (lamp->coords.y = 100.0f; lamp->coords.y > 30.0f;) {
        lamp->coords.y -= 1.0f;
        HuPrcVSleep();
    }
    vm_sound2(0x366);
    func_8004A7C4_main(0xB4);
    shake = MBPlayerVibrateObjCreate(-1, 3, 5);
    for (angle = 0xB4; angle < 0x438; angle += 0x14) {
        lamp_floats(lamp, angle, i++);
        HuPrcVSleep();
    }
    MBPlayerVibrateObjKill(shake);
    WipeColorSet(0xFF, 0xFF, 0xFF);
    func_800EB24C_shared_board(mb1ev_StarMasu[GwSystem.star_spawn_indices[GwSystem.current_star_spawn]], &link, &at);
    p->clink = p->nlink = p->blink = link;
    p->cidx = at;
    p->nidx = at + 1;
    p->bidx = at - 1;
    p->rev &= ~1;
    func_800FC9E0_shared_board();
    func_8004A0E0_main();
    while (1) {
        lamp_floats(lamp, angle, i++);
        HuPrcVSleep();
        angle += 0x14;
        if (angle == 0x500) func_80003A70_main(0);
    }
}

// Boo's event on each of MP3's boards, when MP1's comes in his place (Board Changes: Boo).
s32 mpu_vm_boo_on(void);
void mpu_vm_boo(void);
static s32 mp3_boo(void (*fn)(void)) {
    static const u32 sBoo[6] = { 0, 0x8010D9E4, 0x8010DF54, 0x8010DA1C, 0x8010D428, 0x8010F20C };
    const s32 b = GwSystem.current_board_index;
    if (board() != 0 || b < 0 || b > 5 || !mpu_vm_boo_on()) return 0;
    return b == 0 ? fn == MB1Ev_Teresa : (u32)fn == sBoo[b];
}

static void event_pass(void) {
    if (GwSystem.current_player_index >= 4) return;
    if (boo_at(MBMasuCurGet()) >= 0 && !mpu_boo_own) {
        mpu_board_log(16, MBMasuCurGet(), 200);
        Object* here = sBooStanding[boo_at(MBMasuCurGet()) - boo_at(-1)];
        // (0x4000: the event's Boo stands there too and as big, us.toml's hook; without it he's on the player's next space)
        D_8011D39C_ChillyWaters[0] = 0x4000 | sMp1Boos[boo_at(MBMasuCurGet())][2];
        if (here != NULL) MBModelDispOff(here);
        MB1Ev_Teresa();
        D_8011D39C_ChillyWaters[0] &= 0xFFF;
        if (here != NULL) MBModelDispOn(here);
        return;
    }
    if (foreign_event(MBMasuCurGet(), 1)) D_80105288_shared_board |= 2;
}

// A mushroom space's event. MP3's turn (MBMain) runs a happening space's (MBHatenaFuncSet) after a landing and, on its
// board 3, rolls again if halfWordBytes[3] says so: board 3 for that moment.
static s16 sTypeKept = -1; // the landed space's own type, while it is a happening one for the event
static s16 sDoorOpen;
static s16 sRollAgain; // a mushroom's second roll comes: Debug Tests' event leaves who rolls where they are
void mpu_boards_reset(void) { // as mpu_vm_reset
    sRollAgain = 0;
    sFakeSpace = -1;
    sBowserWaits = 0;
    sDoorOpen = -1;
    sTypeKept = -1;
    sDuelHad = 0;
    sPoisoned = 0;
    sTurnLost = 0;
}
static s16 sBoardWas, sWordWas; // (one of MP3's own boards' to put back)
static void board_back(void) {
    HuPrcSleep(3);
    GwSystem.current_board_index = sBoardWas;
    if (sBoardWas == 3) GwSystem.boardData.halfWordBytes[3] = sWordWas;
    omDelPrcObj(NULL);
}

extern void (*D_80101B6C_shared_board)(void); // what a landing on a happening space starts
static void (*sHatenaWas)(void);
static void landing_is(void (*fn)(void)) { // (an MP3 board's own happening is put back after)
    if (sTypeKept < 0) sHatenaWas = D_80101B6C_shared_board;
    MBHatenaFuncSet(fn);
}
// MBMain asks for a duel before a landing's event, but on a happening space after it: a space that is one only for its event
// had both. So none after (the event is over and the turn goes on to that question), and none in a turn lost, who hasn't moved.
s32 mpu_no_duel(void) {
    s32 had = sDuelHad;
    sDuelHad = 0;
    return had || sTurnLost;
}
static void landing_over(void) {
    MBHatenaFuncSet(sHatenaWas);
    if (sTypeKept >= 0) MBMasuTypeSet(MBMasuCurGet(), sTypeKept);
    sTypeKept = -1;
}

// MP1's mushroom block (its 0x80041A38, 0x80040D9C, 0x8003F400, 0x800413B0, 0x8003FEFC and 0x8003FA5C): it grows over the
// player's head as it turns, floats there while its faces change from the one mushroom to the other, is hit with a jump,
// bursts, and the mushroom that was in it (a poisonous one in three) swings in its place. MP1's own model and pictures, in
// MP3's measures (a tenth of MP1's, as MP3's own dice); its sounds are MP1's too.
#define BLOCK_FILE(id) ((id) + 0x02000000) // (MP1_FILES, ultimate_vm.c)
#define BLOCK_SIZE 0.1f
#define BLOCK_OVER 25.0f
s16 Hu3DModelCreate(u8* data, u32 how);
void Hu3DModelPosSet(s16 model, f32 x, f32 y, f32 z);
void Hu3DModelRotSet(s16 model, f32 x, f32 y, f32 z);
void Hu3DModelScaleSet(s16 model, f32 x, f32 y, f32 z);
void func_8001ACDC_main(s16 model);
void func_8001C2FC_main(s16 model, s32 a, s32 b);
s32 func_8001C954_main(s16 model);
void func_8001D558_main(s16 model, f32 small, f32 far, s32 way);
void func_80033430_main(s16 anim);
s32 mpu_block_faces(void* form, void* faces, s32 at, char* name) asm("HmfAnimCreate");
s32 vm_sound(s16 n);
s32 vm_sound_player(s16 n, s16 player);
void vm_sound_stop(s16 held);
Process* func_800E210C_shared_board(s32 kind, s32 y, s32 on);
void MBHelpWinKill(Process* window);
void MBPlayerMotionWait(s32 player);
void func_800F2388_shared_board(s32 player, s16 motion, s16 at, s16 frames, u16 how);
static struct {
    s16 model, faces, group, picture, hum;
    void* data;
    s32 state;    // 0 it grows, 1 floats, 2 bursts, 3 gone
    s32 count;    // half the wave's angle
    f32 wave, turn, small, far;
    f32 swing, swing_at; // the mushroom's
    s32 player;
    s32 hidden;   // MP1's hidden block, not a mushroom space's
    f32 sunk;     // how far what was in it has sunk to the player
} sBlock;
s32 mpu_sfx2(s32 n, void* params);
static s32 block_sound(s16 mp1, s16 mp2) { // (MP2's bank has the same ones; not the first, MP3's 0x10E)
    return is_mp1() ? vm_sound(mp1) : mp2 == 0x10E ? HuAudFXPlay(mp2) : mpu_sfx2(mp2, NULL);
}
static void block_gone(void) {
    if (sBlock.model < 0) return;
    func_8001ACDC_main(sBlock.model);
    if (sBlock.data != NULL) {
        func_80033430_main(sBlock.faces);
        DataClose(sBlock.data);
    }
    sBlock.model = -1;
    sBlock.state = 3;
}
static void block_step(void) {
    const Vec* at = &GwPlayer[sBlock.player].player_obj->coords;
    f32 size = BLOCK_SIZE, y = at->y + BLOCK_OVER;
    if (sBlock.model >= 0) {
        if (sBlock.state == 0) {
            size += BLOCK_SIZE * sBlock.wave * sindf(sBlock.count * 2);
            sBlock.turn += 22.5f;
            sBlock.count = (sBlock.count + 25) % 180;
            sBlock.wave -= 0.05f;
            if (sBlock.wave <= 0.001f) {
                size = BLOCK_SIZE;
                sBlock.count = 0;
                sBlock.state = 1;
                if (!sBlock.hidden) sBlock.hum = block_sound(0x4F, 0x335);
            }
        } else if (sBlock.state == 1) {
            y += 10.0f * BLOCK_SIZE * sindf(sBlock.count * 2);
            sBlock.count = (sBlock.count + 5) % 180;
        }
        if (sBlock.state < 2) {
            Hu3DModelPosSet(sBlock.model, at->x, y, at->z);
            Hu3DModelRotSet(sBlock.model, 0.0f, sBlock.turn, 0.0f);
            Hu3DModelScaleSet(sBlock.model, size, size, size);
        } else {
            *(f32*)0x800A0A7C = sBlock.wave; // (how far its pieces have turned)
            func_8001C2FC_main(sBlock.model, 0x22000, 0x20000);
            func_8001D558_main(sBlock.model, sBlock.small, sBlock.far, 2);
            sBlock.wave += 39.0f;
            sBlock.small += 0.05f;
            sBlock.far += (10.0f - sBlock.far) / 30.0f;
            if (sBlock.small > 1.0f) block_gone();
        }
    }
    if (sBlock.group >= 0) {
        Vec over = *at;
        f32 on[2];
        f32 scale = 1.0f + sBlock.swing * sindf(sBlock.swing_at);
        scale *= sBlock.sunk < 20.0f ? 1.0f - sBlock.sunk / 20.0f : 0.0f;
        if (sBlock.swing > 0.0f && (sBlock.swing_at += 20.0f) >= 360.0f) {
            sBlock.swing_at -= 360.0f;
            sBlock.swing -= 0.05f;
            if (sBlock.swing < 0.001f) sBlock.swing = 0.0f;
        }
        over.y += BLOCK_OVER - sBlock.sunk;
        MBCamera3Dto2D(&over, on);
        if (on[1] < 28.0f) on[1] = 28.0f; // (whole, at the board's upper edge too)
        HuSprScaleSet(sBlock.group, 0, scale, scale);
        func_80054904_main(sBlock.group, 0, on[0], on[1]);
    }
}
static void block_process(void) {
    while (1) {
        block_step();
        HuPrcVSleep();
    }
}
static Process* block_make(s32 player, s32 hidden) {
    sBlock.player = player;
    sBlock.hidden = hidden;
    sBlock.sunk = 0.0f;
    sBlock.group = -1;
    sBlock.model = Hu3DModelCreate(DataRead(BLOCK_FILE(hidden ? 0xA0003 : 0xA0002)), 0x6A9);
    func_8001C8A8_main(sBlock.model, 1);
    Hu3DModelScaleSet(sBlock.model, 0.0f, 0.0f, 0.0f);
    func_8001C2FC_main(sBlock.model, 0x20000, 0x20000);
    sBlock.data = hidden ? NULL : DataRead(BLOCK_FILE(0xA000A));
    if (!hidden) sBlock.faces = mpu_block_faces(*(void**)(*(u32*)0x800D03F8 + sBlock.model * 0xC0 + 0x64), sBlock.data, 0, "starxi_DEF");
    func_8001C448_main(sBlock.model);
    func_8001C954_main(sBlock.model);
    sBlock.state = 0;
    sBlock.count = 0x87;
    sBlock.wave = 1.0f;
    sBlock.turn = -90.0f;
    sBlock.small = 0.0f;
    sBlock.far = 1.0f;
    sBlock.hum = -1;
    block_step();
    block_sound(0x6A, 0x10E);
    return omAddPrcObj(block_process, 0x1000, 0, 0);
}
static void block_hit(s32 what) { // 0 a mushroom, 1 a poisonous one; a hidden block's: 2 Boo, 3 Koopa Troopa, 4 Bowser
    const s32 poison = what == 1;
    void* file = DataRead(BLOCK_FILE(what >= 2 ? 0xA000C + what : poison ? 0xA000D : 0xA000C));
    sBlock.state = 2;
    if (sBlock.hum >= 0) {
        if (is_mp1()) vm_sound_stop(sBlock.hum);
        else HuAudFXStop(sBlock.hum);
        sBlock.hum = -1;
    }
    sBlock.wave = 0.0f;
    sBlock.swing = 1.0f;
    sBlock.swing_at = 270.0f;
    sBlock.picture = func_80055810_main(file);
    DataClose(file);
    sBlock.group = HuSprGrpCreate(1, 5);
    func_80055024_main(sBlock.group, 0, sBlock.picture, 0);
    HuSprPriSet(sBlock.group, 0, 0x4000);
    HuSprAttrSet(sBlock.group, 0, 0x1000);
    func_800550F4_main(sBlock.group, 0, 1);
    HuSprScaleSet(sBlock.group, 0, 0.0f, 0.0f);
    if (poison) MBPlayerVibrate(sBlock.player, 6);
    if (what >= 2 && is_mp1()) vm_sound(0x5D);
    else block_sound(poison || what == 4 ? 0x100 : 0xFF, poison || what == 4 ? 0xD : 0xC);
}
static void block_over(Process* process) {
    omDelPrcObj(process);
    block_gone();
    if (sBlock.group >= 0) {
        HuSprGrpKill(sBlock.group);
        HuSprKill(sBlock.picture);
        sBlock.group = -1;
    }
}
static void block_voice(s32 good) {
    const s32 cur = GwSystem.current_player_index;
    if (is_mp1()) vm_sound_player(good ? 0x451 : 0x44A, cur);
    else func_8004ACE0_main(good ? 0x274 : 0x262, cur);
}
// MBMain is told to roll again (it does for a happening space of its board 3).
static void roll_again(void) {
    sRollAgain = 1;
    sBoardWas = GwSystem.current_board_index;
    sWordWas = GwSystem.boardData.halfWordBytes[3];
    GwSystem.current_board_index = 3;
    GwSystem.boardData.halfWordBytes[3] = 1;
    omAddPrcObj(board_back, 0x1000, 0, 0);
}
static void mushroom_event(void) {
    s32 cur = GwSystem.current_player_index;
    s32 poison = rand8() % 3 == 0;
    Process *block, *help;

    if (mpu_mushrooms == 4 && MBItemFindEmpty(cur) == -1) {
        HuPrcSleep(8);
        MBDlgResultWinExec(0x3C00); // (no room: MP3's words at an item space)
        landing_over();
        sDuelHad = 1;
        omDelPrcObj(NULL);
    }
    HuPrcSleep(30);
    help = func_800E210C_shared_board(2, 0xA0, 1);
    block = block_make(cur, 0);
    HuPrcSleep(20);
    while (!(GwPlayer[cur].stat & PLAYER_IS_CPU) && !(D_800D5558_main[GwPlayer[cur].pad] & 0x8000)) HuPrcVSleep();
    MBPlayerMotionSet(cur, 2, 0);
    GwPlayer[cur].player_obj->velocity.y = 20.0f * BLOCK_SIZE;
    GwPlayer[cur].player_obj->velocity.z = -3.0f * BLOCK_SIZE;
    HuPrcSleep(5);
    block_hit(poison);
    func_800F2388_shared_board(cur, -1, 0, 10, 2);
    HuPrcSleep(21);
    MBHelpWinKill(help);
    mpu_board_log(22, cur, poison);
    if (mpu_mushrooms == 4) { // to keep: MP3's item of the same name
        GwPlayer[cur].itemNo[MBItemFindEmpty(cur)] = poison ? 2 : 0;
        if (!poison) {
            func_800F2388_shared_board(-1, 5, 0, 6, 0);
            HuPrcSleep(12);
            block_voice(1);
        }
        MBDlgWinInsertCreate(-1, (s32)(poison ? "\x0b" "You got a \x03\x0f" "Poison Mushroom\x16\x19\xc2\xff" : "\x0b" "You got a \x06\x0f" "Mushroom\x16\x19\xc2\xff"), 0, 0, 0, 0, 0);
    } else if (poison) {
        MBDlgWinInsertCreate(-1, (s32)"\x0b" "You picked a \x03\x0f" "Poisonous Mushroom\x16\x19\xc2\xff", 0, 0, 0, 0, 0);
        sPoisoned |= 1 << cur;
    } else {
        func_800F2388_shared_board(-1, 5, 0, 6, 0);
        HuPrcSleep(12);
        block_voice(1);
        MBPlayerMotionWait(-1);
    }
    if (poison || mpu_mushrooms == 4) {
        func_800EC9DC_shared_board();
        MBDlgWinClose();
        MBDlgWinKill();
    }
    if (poison && mpu_mushrooms != 4) {
        func_800F2388_shared_board(-1, 3, 0, 6, 0);
        HuPrcSleep(9);
        block_voice(0);
    }
    block_over(block);
    if (poison && mpu_mushrooms != 4) HuPrcSleep(40);
    MBPlayerMotionSet(-1, -1, 2);
    landing_over();
    if (!poison && mpu_mushrooms != 4) {
        roll_again();
    } else {
        sDuelHad = 1;
    }
    omDelPrcObj(NULL);
}

// MP1's hidden block (Board Changes: Hidden Blocks): one on the board, under a blue or a red space that has nothing else, found by
// landing there, then under another. What is in it is one of three, as likely each: Boo (the board's own, or MP1's: Board Changes),
// With both games' it is MP3's three blocks, and what is in the one found one of six, as likely each (user, 29 Dec): MP3's own in
// half of them. Koopa Troopa, who gives 20 coins, and Bowser, who takes some: MP1's scenes 0x60 and 0x45. (its 0x8005727C, 0x80041C64)
s32 mpu_hidden_from; // whose hidden blocks: 0 MP3's, 1 MP1's, 2 both, 3 none
extern s16 kakusiMasuStar, kakusiMasuCoin, kakusiMasuItem;
s32 mpu_vm_boo_here(void);
void mpu_vm_hidden_scene(s32 scene);
static s32 sHiddenGot;
void MBBlockMasuUpdate_001101B4(void);
static s32 hidden_debug(void) { // Debug Tests: 5 Boo, 6 Koopa Troopa, 7 Bowser, wherever one lands
    s32 lab[20];
    const s32 what = mpu_lab_get(lab) ? lab[17] >> 25 & 7 : 0;
    return what >= 5 ? what - 4 : 0;
}
static u8 sChaosOff[256]; // Chaos Mode has painted over a happening space: its event is off (chaos_paint)
static s16 sChaosFrom[256];  // ... and where it has made one, whose event of the board's own that is, + 1 (0: none, or its own)
static s32 chaos_from(s32 space) {
    return mpu_chaos != 0 && space >= 0 && space < 256 && MBMasuGet(space)->space_type == 4 ? sChaosFrom[space] - 1 : -1;
}
static s32 event_off(s32 space) {
    return mpu_chaos != 0 && space >= 0 && space < 256 && sChaosOff[space];
}
static s32 hidden_place(s32 space) {
    const s32 type = MBMasuGet(space)->space_type;
    event_list_entry* e = MBMasuGet(space)->event_list;
    if (type != 1 && type != 2) return 0;
    for (; e != NULL && e->activation_type != 0; e++) if (e->activation_type == 3) return 0;
    return !mpu_vm_on() || event_off(space) || !mpu_vm_event(space, 3, 0);
}
// Where MP3's three hidden blocks go. The game's own draws among as many blue spaces as there are less its table of the stars'
// places, and draws again while it gets one that had a block lately, for good if there is no other: Peach's Birthday Cake has its
// one star place in that table eight times, and Chaos Mode leaves few blue spaces (the board stood still as the first turn
// began). Here it is one of those that will do; if there are none, one that had a block lately, or none at all.
s32 MBRand(f32 most);
#define STAR_TBL ((s16*)0x801054B8)
#define STAR_TBL_N (*(s16*)0x801054F8)
#define EXT_TBL ((s16*)0x801052B8)
static s32 in_table(const s16* t, s32 n, s32 space) {
    s32 i;
    for (i = 0; i < n; i++) if (t[i] == space) return 1;
    return 0;
}
static s32 block_fits(s32 space, const s16* had, s32 early) {
    if (MBMasuGet(space)->space_type != 1 || in_table(STAR_TBL, STAR_TBL_N, space)) return 0;
    if (early && in_table(EXT_TBL, D_801054B6_shared_board, space)) return 0;
    if (space == kakusiMasuStar || space == kakusiMasuCoin || space == kakusiMasuItem) return 0;
    if (had != NULL && in_table(had, 10, space)) return 0;
    return board() <= 0 || hidden_place(space);
}
static void block_put(s16* where, const s16* had, u16* drawn) {
    s32 how, i, n, pick;
    if (*where != -1) return;
    for (how = 0; how < 3; how++) {
        const s16* no = how == 0 ? had : NULL;
        const s32 early = how < 2 && *drawn < 5;
        for (n = 0, i = 0; i < gTotalSpaces; i++) n += block_fits(i, no, early);
        if (n > 0) break;
    }
    if (how == 3) return;
    pick = MBRand(n);
    for (i = 0; i < gTotalSpaces; i++) {
        if (!block_fits(i, how == 0 ? had : NULL, how < 2 && *drawn < 5) || pick-- != 0) continue;
        *where = i;
        break;
    }
    ++*drawn;
    mpu_board_log(49, *where, n);
}
s32 GWBoardFlagCheck(s32);
RECOMP_PATCH void MBBlockMasuUpdate_001101B4(void) {
    if (!GWBoardFlagCheck(0xF)) return;
    block_put(&kakusiMasuCoin, (s16*)0x800CE1E8, (u16*)0x800D03FC);
    block_put(&kakusiMasuStar, (s16*)0x800D59E0, (u16*)0x800CE208);
    block_put(&kakusiMasuItem, (s16*)0x800CC378, (u16*)0x800CDD68);
}
// (the spaces have been painted anew: a block goes from under one that is blue no more)
static void blocks_after_paint(s32 turn) {
    s16* const all[3] = { &kakusiMasuStar, &kakusiMasuCoin, &kakusiMasuItem };
    s32 i;
    for (i = 0; i < 3; i++) {
        const s32 at = *all[i];
        if (at >= 0 && (at >= gTotalSpaces || MBMasuGet(at)->space_type != 1)) *all[i] = -1;
    }
    if (turn && !(mpu_hidden_from & 1)) MBBlockMasuUpdate_001101B4();
}
static void hidden_hide(void) {
    s32 i, n = 0, at;
    for (i = 0; i < gTotalSpaces; i++) n += hidden_place(i);
    if (n == 0) return;
    at = (rand8() << 8 | rand8()) % n;
    for (i = 0; i < gTotalSpaces; i++) if (hidden_place(i) && at-- == 0) break;
    sHidden1 = i;
}
static void hidden_event(void) {
    const s32 cur = GwSystem.current_player_index;
    Process *block, *help;
    MBPlayerVibrate(-1, 5);
    MBDlgWinInsertCreate(-1, (s32)"\x0b" "Why\x85\x85\x82 you\\ve found a \x06\x0f" "Hidden Block\x16\x19\xc2\xff", 0, 0, 0, 0, 0);
    func_800EC9DC_shared_board();
    MBDlgWinClose();
    MBDlgWinKill();
    help = func_800E210C_shared_board(2, 0xA0, 1);
    block = block_make(cur, 1);
    HuPrcSleep(20);
    while (!(GwPlayer[cur].stat & PLAYER_IS_CPU) && !(D_800D5558_main[GwPlayer[cur].pad] & 0x8000)) HuPrcVSleep();
    MBPlayerMotionSet(cur, 2, 0);
    GwPlayer[cur].player_obj->velocity.y = 20.0f * BLOCK_SIZE;
    GwPlayer[cur].player_obj->velocity.z = -3.0f * BLOCK_SIZE;
    HuPrcSleep(5);
    block_hit(1 + sHiddenGot);
    func_800F2388_shared_board(cur, -1, 0, 10, 2);
    HuPrcSleep(20);
    MBHelpWinKill(help);
    if (is_mp1()) vm_sound(sHiddenGot == 1 ? 0x81 : sHiddenGot == 2 ? 0x83 : 0x82);
    else if (sHiddenGot == 1) HuAudFXPlay(0x133);
    HuPrcSleep(20);
    while (sBlock.sunk < 25.0f) {
        sBlock.sunk += 1.0f;
        HuPrcVSleep();
    }
    block_over(block);
    HuPrcSleep(5);
    omDelPrcObj(NULL);
}
static void hidden_blocks(s16 space) { // someone has landed there; before the space's own
    if (mpu_hidden_from & 1) kakusiMasuStar = kakusiMasuCoin = kakusiMasuItem = -1; // (MP3 has none)
    if (((mpu_hidden_from == 0 || mpu_hidden_from == 3) && !hidden_debug()) || GwSystem.current_player_index > 3) return;
    if (hidden_debug()) {
        if (!hidden_place(space)) return;
    } else if (mpu_hidden_from == 2) {
        s16* const found = space == kakusiMasuStar ? &kakusiMasuStar : space == kakusiMasuCoin ? &kakusiMasuCoin : space == kakusiMasuItem ? &kakusiMasuItem : NULL;
        if (found == NULL || !hidden_place(space) || (rand8() & 1)) return;
        *found = -1; // (it goes under another space, as one of MP3's does)
        MBBlockMasuUpdate_001101B4();
    } else {
        if (sHidden1 < 0 || sHidden1 >= gTotalSpaces || !hidden_place(sHidden1)) hidden_hide();
        if (space != sHidden1) return;
    }
    sHiddenGot = hidden_debug() ? hidden_debug() : 1 + rand8() % 3;
    mpu_board_log(24, space, sHiddenGot);
    HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj(hidden_event, 0x4800, 0, 0));
    HuPrcChildWait();
    sHidden1 = -1;
    if (sHiddenGot == 1) mpu_vm_boo_here();
    else mpu_vm_hidden_scene(sHiddenGot == 2 ? 0x60 : 0x45);
}

// A Mini-Game space's event with the option on: the item space's wheel, with minigames of every kind from the three games
// (ultimate_menu.c), then the board leaves for it as it does after a round (MBMain), but comes back to the turn's end.
extern s32 mpu_wheel_all;
void mpu_wheel_all_groups(s32 cur);
Process* func_800E0F84_shared_board(void);
void func_800F7108_shared_board(void);
extern s16 D_80105664_shared_board; // why the board closes: 2 a minigame
extern s16 D_80105666_shared_board; // 1: the music fades too
extern char* D_80101170_shared_board[]; // the banner over a wheel, by category: 3 " ITEM   GAME"
static void minigame_event(void) {
    static char banner[] = "  MINI=GAME "; // (twelve letters, as the item wheel's)
    s32 cur = GwSystem.current_player_index;
    char* items = D_80101170_shared_board[3];
    const s32 hidden = MBPlayerComCheck(-1) != 0 && GwSystem.show_com_minigames != 0; // a computer's own minigames aren't shown
    HuPrcSleep(8);
    if (hidden && mpu_wheel_only_alone()) goto unseen; // (nothing to choose between, as at MP3's own)
    D_80101170_shared_board[3] = banner;
    mpu_wheel_all = 1;
    func_800F7108_shared_board();
    HuPrcChildLink(HuPrcCurrentGet(), func_800E0F84_shared_board());
    HuPrcChildWait();
    mpu_wheel_all = 0;
    D_80101170_shared_board[3] = items;
    landing_over();
    if (hidden && mpu_wheel_alone()) { // a computer alone in it, and those are hidden: only what it won
        static const u8 chance[4] = { 40, 60, 80, 90 };
        s32 won;
        MBStatusDispMoveSet(1); // (the wheel sent the panels away)
        HuPrcSleep(22);
    unseen:
        won = MBRandCheck100(chance[GwPlayer[cur].cpu_difficulty & 3]) ? 10 : -5;
        if (GwPlayer[cur].coin + won < 0) won = -GwPlayer[cur].coin;
        mpu_board_log(24, cur, 1000 + won);
        if (won != 0) {
            MBCoinChangeCreate(cur, won);
            MBCoinTakeCreate(cur, won);
            MBPlayerMotionSet(-1, won > 0 ? 5 : 4, 0);
            HuPrcSleep(50);
            MBPlayerMotionSet(-1, -1, 2);
        }
        sDuelHad = 1;
        omDelPrcObj(NULL);
    }
    mpu_wheel_all_groups(cur);
    mpu_board_log(24, cur, GwSystem.minigame_index);
    mbGameMode = 7;
    D_800D1360.unk_20 = 0xA;
    D_80105666_shared_board = 1;
    D_80105664_shared_board = 2;
    while (1) HuPrcSleep(-1);
}

// A mushroom space as a shop: its window, as at the shops painted on the boards (mp2_shop).
// The shop of the MP3 board being played: each has its own copy of Chilly Waters', with its data at its own places. Its
// Item Shop phone's function (MBItemHookSet 0xE) ends by calling it: jal, nop, lui, sh r0 (the shop's host forgotten).
static void own_shop(void) {
    u32* code = *(u32**)0x80102C90;
    s32 i;
    for (i = 3; code != NULL && i < 0x100; i++) {
        if (code[i] == 0xA420D0AC && code[i - 3] >> 26 == 3) {
            ((void (*)(void))(0x80000000 | (code[i - 3] & 0x3FFFFFF) << 2))();
            return;
        }
    }
}
static void shop_event(void) {
    s16 at = MBMasuCurGet();
    HuPrcSleep(8);
    mpu_board_log(12, at, -1);
    if (board() > 0) {
        s32 was = GwSystem.forceShopHost;
        if (was == 0) GwSystem.forceShopHost = rand8() % 3 == 0 ? 2 : 1; // (MP3's own odds)
        shop_voice(GwSystem.forceShopHost);
        SHOP_STOCK = 0;
        MB1Ev_ShopMasu();
        GwSystem.forceShopHost = was;
    } else own_shop();
    MBMasuCurSet(at);
    landing_over();
    sDuelHad = 1;
    omDelPrcObj(NULL);
}

// The shop space of an MP1 board: open to who passes, as MP2's and MP3's shops are: a path
// point, which takes no step of the dice and where nobody stops.
static void new_shop(void) {
    s16 at = MBMasuCurGet();
    // (its host as often Toad as Baby Bowser: MP3's own is Toad two times in three; 1 Toad, 2 Baby Bowser)
    if (GwSystem.forceShopHost == 0) GwSystem.forceShopHost = 1 + (rand8() >> 3 & 1);
    mpu_board_log(12, at, -1 - GwSystem.forceShopHost);
    shop_voice(GwSystem.forceShopHost);
    SHOP_STOCK = 0;
    MB1Ev_ShopMasu();
    GwSystem.forceShopHost = 0;
    MBMasuCurSet(at);
}

// The walk that brought the player here is over, a backward one too: the Reverse Mushroom's mark makes the next one backward,
// with all that holds for one (back_next: gates, Whomps, dead ends).
static void reverse_event(void) {
    HuPrcSleep(8);
    HuAudFXPlay(0x133);
    MBDlgWinInsertCreate(-1, (s32)"\x0b" "Roll again and go\n\x03\x0f" "backwards\x16\x19\xc2\xff", 0, 0, 0, 0, 0);
    func_800EC9DC_shared_board();
    MBDlgWinClose();
    MBDlgWinKill();
    mpu_board_log(50, GwSystem.current_player_index, MBMasuCurGet());
    landing_over();
    MBPlayerGet(GwSystem.current_player_index)->rev |= 0x80;
    roll_again();
    omDelPrcObj(NULL);
}

static void turn_lost_event(void) {
    sTurnLost = 0;
    landing_over();
    sDuelHad = 1;
    omDelPrcObj(NULL);
}

// Called as a landing counts (MBMain): a mushroom space, or a turn lost, goes MBMain's way for a happening space.
RECOMP_PATCH void MBPlayerMasuColorSet(s16 playerNo, s16 spaceType) {
    GW_PLAYER* player = MBPlayerGet(playerNo);
    s16 at = MBMasuCurGet();

    if (playerNo == -1 && at >= 0 && GwSystem.current_player_index < 4) {
        if (sTurnLost) {
            landing_is(turn_lost_event);
            sTypeKept = MBMasuGet(at)->space_type;
            MBMasuTypeSet(at, 4);
            if (player->color == 0) player->color = 4;
            return;
        }
        if (spaceType == 6 && is_reverse_space(at)) {
            landing_is(reverse_event);
            sTypeKept = 6;
            MBMasuTypeSet(at, 4);
        } else if (spaceType == 6 && ((is_mini_space(at) && (sOnePlayerAll > 0 || (sOnePlayerAll == 0 && !is_mp1()))) ||
                               (mpu_mushrooms == 3 && is_mushroom_space(at)))) {
            landing_is(minigame_event);
            sTypeKept = 6;
            MBMasuTypeSet(at, 4);
        } else if (spaceType == 6 && mpu_mushrooms && is_mushroom_space(at)) {
            landing_is(mpu_mushrooms == 2 ? shop_event : mushroom_event);
            sTypeKept = 6;
            MBMasuTypeSet(at, 4);
        }
    }
    switch (spaceType) {
        case 1:
            player->color = 1;
            break;
        case 2: case 12:
            player->color = 2;
            break;
        case 0: case 4: case 5: case 6: case 7: case 9: case 15:
            player->color = 4;
            break;
        default: // (Pirate Land's cannon: back at the start by now, but a happening space it was, green)
            player->color = playerNo == -1 && sHappened ? 4 : 0;
            break;
    }
}

// The dice (MBMain waits for this process): none in a turn lost, whose player stays where they are.
#define DICE_PROCESS ((void (*)(void))0x800DCDD4) // func_800DCDD4_shared_board, which has no symbol to link to
typedef struct { s32 playerNo; s32 unk_04; char unk_08[8]; } DiceData;
static void turn_lost_dice(void) {
    MBDlgWinInsertCreate(-1, (s32)"\x0b" "You\\re still sick from the\n\x03\x0f" "Poisonous Mushroom\x16\x19\xc2\xff", 0, 0, 0, 0, 0);
    func_800EC9DC_shared_board();
    MBDlgWinClose();
    MBDlgWinKill();
    omDelPrcObj(NULL);
}

// Debug Tests' event: every player's turn starts right before that space, and whatever the dice show, they go 1.
static s32 sEventTest = 0;
RECOMP_PATCH s32 func_800DCD9C_shared_board(s32 player) { // what was rolled
    s8* roll = &D_800CDBD0_main[player].rollValue[D_800CDBD0_main[player].rollValueIdx];
    if (sEventTest == 2 && player < 4 && *roll > 0) *roll = 3, sEventTest = 0; // (once: it is counted down)
    else if (sEventTest && player < 4 && *roll > 1) *roll = 1;
    return *roll;
}
static s32 path_next(s16* link, s16* idx);
// (What runs down a road takes who is on it: the others stand there. Western Land's trains know their own track.)
void MBPlayerPosMasuSet(s16, s16);
static const struct { s8 board; s16 event; s16 at[3]; } sTestOthers[] = {
    { 1, 61, { -1 } }, { 1, 53, { -1 } }, { 1, 174, { -1 } }, { 1, 176, { -1 } }, { 1, 178, { -1 } },
    { 2, 9, { 12, 14, 60 } }, { 2, 25, { 24, 43, 46 } }, { 3, 1, { 101, 8, 91 } }, { 3, 13, { 101, 8, 91 } },
    { 4, 95, { 62, 66, 58 } }, { 4, 10, { 12, 98, 65 } }, { 4, 30, { 40, 36, 33 } },
    { MP1_DK, 47, { 51, 34, 22 } }, // (the boulder)
    { 6, 900, { 38, 31, 55 } }, { 6, 901, { 62, 6, 88 } }, { 6, 902, { 62, 10, 31 } }, { 6, 903, { 42, 47, 24 } }, { 6, 904, { 42, 18, 29 } },
};
static const u8 sTrack[3][3] = { { 56, 58, 63 }, { 70, 74, 78 }, { 88, 93, 97 } }; // (by where the train stands)
static void test_others(s32 playerNo, s32 event) {
    s32 k, n = 0, e;
    s16 l, i;
    for (e = 0; e < ARRAY_COUNT(sTestOthers); e++) {
        if (sTestOthers[e].board == mpu_board && sTestOthers[e].event == event) break;
    }
    if (e == ARRAY_COUNT(sTestOthers)) return;
    for (k = 0; k < 4; k++) {
        s32 at;
        if (k == playerNo) continue;
        at = sTestOthers[e].at[0] < 0 ? sTrack[mpu_vm_word2(0) % 3][n] : sTestOthers[e].at[n];
        n++;
        for (l = 0; at >= 0 && l < D_80105212_shared_board; l++) {
            for (i = 0; i < MBMasuLinkNumGet(l); i++) {
                if (MBMasuLinkMasuIdGet(l, i) != at) continue;
                MBMoveMasuSet(k, l, i);
                MBPlayerPosMasuSet(k, at);
                at = -1;
                break;
            }
        }
    }
}
// Its number is space + 1000 * (word + 1) + 10000 * value when one of the board's words has to be so for it: Horror Land's
// night, Space Land's countdown and police cars. `now`: the board stands already.
s32 mpu_vm_call(u32 fn, s32 a0, s32 a1, s32 a2);
// Horror Land's day (905) or night (906) comes whenever the board does: at the start and with each round.
s32 mpu_sky_test(void) {
    s32 lab[20];
    return board() == 3 && mpu_lab_get(lab) && (lab[18] - 1 == 905 || lab[18] - 1 == 906) ? lab[18] - 1 : 0;
}
void mpu_event_test_word(s32 now) {
    s32 lab[20], want, n, v;
    if (mpu_sky_test()) {
        mpu_vm_word2_set(0, mpu_sky_test() == 906 ? 2 : 0);
        return;
    }
    if (!mpu_vm_on() || !mpu_lab_get(lab) || (want = lab[18] - 1) < 1000) return;
    n = want / 1000 % 10 - 1;
    v = want / 10000;
    if (n < 0) return; // (none: a gate's test, the key's)
    if (board() == MP1_MARIO && !now) mpu_vm_word1_set(n, v);
    if (board() < 1 || board() > 6) return;
    if (mpu_vm_word2(n) == v || (board() == 3 && mpu_vm_word2(n) >= v)) return;
    if (now && board() != 4) return; // (night comes with the board's next making)
    mpu_vm_word2_set(n, v);
    if (now) mpu_vm_call(n == 0 ? 0x801069D8 : 0x80106820, n - 1, 0, 0);
}
// Bowser Land's parade goes by its three arrows (900-904, its five ways), and only where somebody is on its way.
static s32 foreign_event(s16 space, s16 act);
void mpu_vm_arrow(s32 k, s32 way);
void mpu_vm_arrow_between(s32 k, s32 from, s32 to, f32 t);
void func_800FC7C8_shared_board(void);
void func_800FC8A4_shared_board(void);
void MBCameraFocusModeSet(s16);
void MBCameraZoomSet(f32);
Process* func_800F29EC_shared_board(void);
static void parade_test(s32 playerNo, s32 way) {
    static const s8 arrows[5][3] = { { 0, 0, 0 }, { 1, 0, 0 }, { 1, 1, 0 }, { 2, 0, 0 }, { 2, 0, 1 } };
    s32 k;
    if (!mpu_vm_on()) return;
    for (k = 0; k < 3; k++) {
        mpu_vm_arrow(k, arrows[way][k]);
    }
    mpu_vm_word2_set(0, 1);
    test_others(playerNo, 900 + way);
    func_800FC8A4_shared_board(); // (the dice's help text)
    foreign_event(-2, 7);
    MBCameraFocusModeSet(1); // (it ends with the board shut: a turn's start opens it, which has been already)
    MBCameraZoomSet(1.0f);
    HuPrcChildLink(HuPrcCurrentGet(), func_800F29EC_shared_board());
    HuPrcChildWait();
    func_800FC7C8_shared_board();
}
static s16 sTestLink = -1, sTestIdx; // MP3's boards: the way on he is given, whatever the board says as he sets off
static s32 sTestHappening;
static void chaos_turn(void);
// Debug Tests' "Chaos Mode: new ? spaces": each turn before another of those Chaos Mode has made (ultimate_ui.cpp turns it on).
#define TEST_CHAOS 990
static s32 chaos_test(void) {
    s32 lab[20];
    return mpu_lab_get(lab) && lab[18] - 1 == TEST_CHAOS;
}
static s32 chaos_new(s32 i);
static s16 chaos_test_space(void) {
    s32 i, k, n = 0;
    chaos_turn();
    for (i = 0; i < gTotalSpaces; i++) n += chaos_new(i);
    if (n == 0) return -1;
    k = sTestHappening++ * (n / 4 + 1) % n; // (all over the board)
    for (i = 0; i < gTotalSpaces; i++) if (chaos_new(i) && k-- == 0) break;
    return i;
}
static s32 event_test(s32 playerNo) {
    s32 lab[20], want, tries;
    s16 l, i;
    s32 bank_pass = 0;
    sEventTest = 0;
    if (sRollAgain) {
        sRollAgain = 0;
        return 0;
    }
    if (board() == 0 && playerNo < 4 && mpu_lab_get(lab) && (lab[18] == 998 || lab[18] == 999)) { // MP3's boards: the star's place, or the false one's
        if (lab[18] == 998 && sFakeSpace < 0) { // (nobody has multiplied them yet: one at another of the star's places)
            const s16 (*stars)[2] = paths()->stars;
            for (i = 0; i < 8 && (stars[i][0] == sStarSpace || stars[i][0] == sDarkSpace); i++) {}
            if (i < 8) {
                sFakeSpace = stars[i][0];
                sFakeGuide = stars[i][1];
                func_800EBDAC_shared_board();
            }
        }
        want = lab[18] == 999 ? sStarSpace : sFakeSpace;
        for (l = 0; want >= 0 && l < D_80105212_shared_board; l++) {
            for (i = 0; i < MBMasuLinkNumGet(l); i++) {
                if (MBMasuLinkMasuIdGet(l, i) != want) continue;
                MBMoveMasuSet(playerNo, l, i ? i - 1 : 1); // (the first of a path: from the one after it)
                GwPlayer[playerNo].nlink = l;
                GwPlayer[playerNo].nidx = i;
                sTestLink = l;
                sTestIdx = i;
                MBPlayerPosFixSet(playerNo, 1);
                func_800E9AF0_shared_board(&MBPlayerGet(playerNo)->player_obj->coords, 0);
                mpu_board_log(25, want, l * 100 + i);
                return 1;
            }
        }
        return 0;
    }
    if (board() < 0 || playerNo >= 4 || !mpu_lab_get(lab) || (want = lab[18] - 1) < 0) return 0;
    if (want == TEST_CHAOS) {
        want = chaos_test_space();
        if (want < 0) return 0;
    } else if (board() == 0 && want == 199) { // (a Happening Space of theirs)
        s32 n = 0, k;
        for (i = 0; i < gTotalSpaces; i++) n += MBMasuGet(i)->space_type == 4;
        if (n == 0) return 0;
        k = sTestHappening++ % n; // (the next one every turn)
        for (i = 0; i < gTotalSpaces; i++) {
            if (MBMasuGet(i)->space_type == 4 && k-- == 0) break;
        }
        want = i;
    }
    if (board() == 0 && want >= 200) return 0; // (MP3's boards: a space of theirs alone)
    mpu_event_test_word(1);
    if (board() == 3 && (want == 21021 || want == 31021)) { // Big Boo: 150 coins and a star for all, so that either theft can be tried
        for (i = 0; i < 4; i++) {
            GwPlayer[i].coin = 150;
            if (GwPlayer[i].star < 1) GwPlayer[i].star = 1;
        }
    }
    if (board() == 8 && want == 22) { // Peach's seeds: a star for each of the others, for the plant to take
        s32 k;
        for (k = 0; k < 4; k++) {
            if (k != playerNo && GwPlayer[k].star < 1) GwPlayer[k].star = 1;
        }
    }
    if (want / 10000 == 4 || want / 10000 == 5) { // a locked gate: with a Skeleton Key, or with no item at all
        s32 k;
        for (k = 0; k < 3; k++) GwPlayer[playerNo].itemNo[k] = -1;
        if (want / 10000 == 4) GwPlayer[playerNo].itemNo[0] = 1;
        MBStatusItemIconSprReinit(playerNo);
    }
    want %= 1000;
    if (want >= 900 && want <= 904) {
        if (board() == 6) parade_test(playerNo, want - 900);
        return 0;
    }
    if (want == 905 || want == 906) return 0;
    if (board() == 1 && (want == 174 || want == 176 || want == 178)) {
        want = 174 + mpu_vm_word2(0) % 3 * 2; // (the station it stands at: it has gone on to the next one since)
    }
    if (want == 992) { // (an MP1 board's added ones: the players land on one, pass the other, land on one, land on the other)
        want = sBankSpace[playerNo & 1];
        bank_pass = playerNo == 1;
    }
    if (want == 991) { // (a board of MP2's bank: two pass it, two land there)
        want = paths()->banks[0][0];
        bank_pass = playerNo < 2;
    }
    if (want == 996) want = sShopSpace; // (the one Ultimate adds)
    if (want == 995) want = 997;
    if (want == 994) want = paths()->shops[0][0]; // (Baby Bowser's shop, mp2_shop)
    if (want == 997) want = mpu_vm_baby() >= 0 ? mb1ev_StarMasu[mpu_vm_baby()] : -1; // (Baby Bowser's)
    if (want == 993) { // (an item space, for the Bowser Bomb in its minigame)
        for (i = 0; i < gTotalSpaces && MBMasuGet(i)->space_type != 6; i++) {}
        want = i < gTotalSpaces ? i : -1;
        GwPlayer[playerNo].itemNo[0] = GwPlayer[playerNo].itemNo[1] = GwPlayer[playerNo].itemNo[2] = -1;
        MBStatusItemIconSprReinit(playerNo);
    }
    if (want == 998) want = mb1ev_StarMasu[GwSystem.star_spawn_indices[GwSystem.current_star_spawn]]; // (wherever the star is)
    for (tries = 0; tries < 8; tries++) { // (a junction's way is at random)
        for (l = 0; l < D_80105212_shared_board; l++) {
            for (i = 0; i < MBMasuLinkNumGet(l); i++) {
                s16 link = l, idx = i;
                if (MBMasuLinkMasuIdGet(l, i) == want) continue;
                if (!path_next(&link, &idx) || MBMasuLinkMasuIdGet(link, idx) != want) continue;
                MBMoveMasuSet(playerNo, l, i);
                GwPlayer[playerNo].nlink = link;
                GwPlayer[playerNo].nidx = idx;
                if (board() == 0) {
                    sTestLink = link, sTestIdx = idx;
                    if (want == 143) { // (Chilly Waters' snowman: the others stand where the snowball comes by)
                        s32 k, n = idx;
                        for (k = 0; k < 4; k++) {
                            if (k == playerNo || ++n >= MBMasuLinkNumGet(link)) continue;
                            MBMoveMasuSet(k, link, n);
                            MBPlayerPosMasuSet(k, MBMasuLinkMasuIdGet(link, n));
                        }
                    }
                }
                if (GwPlayer[playerNo].coin < 50) GwPlayer[playerNo].coin = 50;
                MBPlayerPosFixSet(playerNo, 1);
                func_800E9AF0_shared_board(&MBPlayerGet(playerNo)->player_obj->coords, 0);
                sEventTest = bank_pass ? 2 : 1;
                test_others(playerNo, want);
                mpu_board_log(25, want, l * 100 + i);
                return 1;
            }
        }
    }
    return 0;
}

RECOMP_PATCH Process* func_800DD6C4_shared_board(s32 playerNo) {
    Process* proc;
    DiceData* data;

    chaos_turn();
    event_test(playerNo);

    if (playerNo < 4 && (sPoisoned >> playerNo & 1)) {
        sPoisoned &= ~(1 << playerNo);
        sTurnLost = 1;
        D_800CDBD0_main[playerNo].rollValue[D_800CDBD0_main[playerNo].rollValueIdx] = 0;
        mpu_board_log(23, playerNo, 0);
        return omAddPrcObj(turn_lost_dice, 0x1000, 0, 0x40);
    }
    proc = omAddPrcObj(DICE_PROCESS, 0, 0, 0x40);
    data = HuMemMemoryAlloc(proc->heap, sizeof(DiceData));
    proc->user_data = data;
    data->playerNo = playerNo;
    data->unk_04 = 0;
    return proc;
}

// The space itself, or (tests, --ultimate-lab-space 4: blue spaces made happening ones) the board's next with an event.
static s16 land_space(s16 at) {
    const s16 (*e)[2] = paths()->events;
    s16 first = at;
    s32 i;
    for (i = 0; e[i][0] >= 0; i++) {
        if (e[i][1] != 3) continue;
        if (first == at || e[i][0] >= at) first = e[i][0];
        if (e[i][0] >= at) break;
    }
    return first;
}

static void event_land(void) {
    if (GwSystem.current_player_index >= 4) return;
    foreign_event(land_space(MBMasuCurGet()), 3);
}

// A round is over on Horror Land: day and night take two rounds each (MP2's func_8010F23C).
static void horror_round(void) {
    sWords[0] = (sWords[0] + 1) & 3;
}

// A round starts on Bowser Land: every fifth has Bowser's parade (MP2's func_8011056C counts it down itself).
static void bowser_round(void) {
    if (sWords[0] > 1) {
        sWords[0]--;
    } else {
        foreign_event(-2, 7);
    }
}

// A player's turn starts on Mystery Land: one who is cursed rolls the slow dice (MP2's func_8010E64C), MP3's poison's.
static void mystery_turn(void) {
    s32 k = GwSystem.current_player_index;
    if (k < 4 && (mpu_vm_on() ? mpu_vm_word2(k) : sWords[k]) != 0) {
        sWords[k] = 0;
        if (mpu_vm_on()) mpu_vm_word2_set(k, 0);
        MBPlayerGet(k)->rev = (MBPlayerGet(k)->rev & ~(0x40 | 0x04 | 0x02)) | 0x20 | 0x08;
        GwSystem.slow_dice_flags |= 1 << k;
    }
}

// Luigi's doors change over as each round but the first starts (MP1's func_800F93AC shows them).
static void luigi_round(void) {
    if (GwSystem.current_turn > 1) foreign_event(-2, 7);
}

// Where a path of Luigi's ends at a door, the door says which way on (the four events at MP1's func_800F8138).
static void luigi_door(void) {
    GW_PLAYER* p = MBPlayerGet(GwSystem.current_player_index);
    s32 to = luigi_way(MBMasuCurGet());
    if (to >= 0) {
        p->nlink = to;
        p->nidx = 0;
    }
}

// A Thwomp of DK's steps behind the one who went by, over to the other way (MP1's func_800F8248).
static void dk_thwomp(void) {
    switch (MBMasuCurGet()) {
        case 69: sWords[0] = 1; break;
        case 72: sWords[0] = 0; break;
        case 56: sWords[1] = 1; break;
        case 66: sWords[1] = 0; break;
        case 26: sWords[2] = 1; break;
        case 37: sWords[2] = 0; break;
    }
}

// A turn starts on Magma Mountain: the eruption lasts so many turns of the one who set it off (MP1's func_800F85EC),
// and MP1 says when it ends (func_800F8664).
static void magma_turn(void) {
    if (sWords[0] > 0 && GwSystem.current_player_index == sWords[1] && --sWords[0] == 0) {
        eruption_show();
        sWords[2] = 1;
        foreign_event(-5, 7);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The Bowser Bomb (MP2's item, ultimate_items.c): as the round's turns are over, each one a player holds goes off, and
// Bowser comes out of a shop (MP2's Baby Bowser turned into him) or somewhere on the paths, goes on as far as three dice
// say, and takes all the coins of everyone he meets.
#define ITEM_BOWSER_BOMB 21
s32 mpu_items_bomb(void);
void mpu_items_board(void);
extern u32 D_801011E0_shared_board[]; // Bowser's motions (MBKSuitCreate's for the fifth player): 0 walks
extern s32 mbCharNameMesTbl[];
void MBDlgWinInsertCreate(s16 who, s32 mes, s32 a, s32 b, s32 c, s32 d, s32 e);
void MBDlgWinClose(void);
void MBDlgWinKill(void);
void MBCoinChangeStatusCreate(s32 player, s32 coins);
void MBCoinTakeCreate(s32 player, s32 coins);
void MBStatusItemIconSprReinit(s32 player);

void MBCameraFocusModeSet(s16 mode);
void MBCameraFocusVecSet(Vec* at);
static void bowser_says(s32 who, const char* text, s32 a, s32 b) {
    MBDlgWinInsertCreate(who, (s32)text, a, b, 0, 0, 0);
    MBDlgWinClose();
    MBDlgWinKill();
}

static s32 chain_place(s16 space, s16* link, s16* idx) {
    s16 l, i;
    for (l = 0; l < D_80105212_shared_board; l++) {
        for (i = 0; i < D_80105218_shared_board[l].chainIndicies; i++) {
            if (D_80105218_shared_board[l].spaces[i] == space) {
                *link = l;
                *idx = i;
                return 1;
            }
        }
    }
    return 0;
}

// The next place on the paths; a junction's way at random. 0 where there is none.
static s32 locked_gate(s16 space, void* fn);
static s32 sFirstWay; // (tests: always a junction's first way)
// One of MP3's own boards: this way on comes to a Skeleton Key gate before the next junction.
static s32 path_next(s16* link, s16* idx);
static s32 gate_ahead(s16 link, s16 idx) {
    const s16* gates = sMp3Gates[GwSystem.current_board_index < 6 ? GwSystem.current_board_index : 0];
    s32 n, i;
    for (n = 0; n < 40; n++) {
        const s16 at = MBMasuLinkMasuIdGet(link, idx);
        const Mp2Junction* j = paths()->juncs;
        for (i = 0; gates[i] >= 0; i++) if (gates[i] == at) return 1;
        for (; j->space >= 0; j++) if (j->space == at) return 0;
        if (!path_next(&link, &idx)) return 0;
    }
    return 0;
}
static s32 path_next(s16* link, s16* idx) {
    const s16 (*e)[4] = paths()->ends;
    const Mp2Junction* j = paths()->juncs;
    s16 at = MBMasuLinkMasuIdGet(*link, *idx), gate = luigi_way(at);
    s32 k;
    if (gate >= 0) {
        *link = gate;
        *idx = 0;
        return 1;
    }
    for (; j->space >= 0; j++) {
        if (j->space == at) {
            k = sFirstWay ? 0 : rand8() % j->n;
            if (GwSystem.current_player_index == 4 && j->n > 1 && locked_gate(at, mp2_junction)) k = 1 + rand8() % (j->n - 1); // (Bowser has no Skeleton Key)
            if (board() == 0 && GwSystem.current_player_index == 4 && gate_ahead(j->chain[k], j->idx[k])) { // (nor on MP3's boards)
                s32 i;
                for (i = 1; i < j->n && gate_ahead(j->chain[(k + i) % j->n], j->idx[(k + i) % j->n]); i++) {}
                mpu_board_log(51, at, (k + i) % j->n);
                k = (k + i) % j->n;
            }
            *link = j->chain[k];
            *idx = j->idx[k];
            return 1;
        }
    }
    if (*idx + 1 < D_80105218_shared_board[*link].chainIndicies) {
        (*idx)++;
        return 1;
    }
    {
        const s16 (*any)[4] = NULL; // (a space two chains end at: this chain's own way on first)
        for (; (*e)[0] >= 0; e++) {
            if ((*e)[0] != at) continue;
            if (any == NULL) any = e;
            if ((*e)[3] < 0 || (*e)[3] == *link) break;
        }
        if ((*e)[0] < 0) e = any;
        if (e == NULL) return 0;
        *link = (*e)[1];
        *idx = (*e)[2];
        return 1;
    }
}

// MP2's own, on its boards: Bowser has a turn after the players', in the board's dress and with his song. Its own scenes
// (ultimate_vm.c) are how he comes, meets players and goes; between them MP3's dice, three of them, and its steps.
s32 mpu_vm_bowser_make(void);
s32 mpu_vm_bowser(s32 what, s32 holder, s32 slot);
s16 mpu_song(s32 game, s16 n);
s16 HuAudSeqPlay(s16 musId);
void MBKSuitMotionSet(s16 motion, s32 how);
void MBKSuitKill(void);
Process* MBTelopCreate(s32 playerNo);
Process* MBCameraZoomMotStart(f32 zoom);
s32 func_800DCD9C_shared_board(s32 playerNo);
void func_800DBFBC_shared_board(s32 playerNo);
#define STEP_SOUND ((void (*)(s32))0x800F95FC) // func_800F95FC_shared_board, the same
#define LAST_STEP_SOUND ((void (*)(s32))0x800F965C) // func_800F965C_shared_board, which has no symbol to link to
void func_800FC7C8_shared_board(void);
void func_800FC8A4_shared_board(void);
Process* func_800DD6C4_shared_board(s32 playerNo);
#define BOWSER 4
extern s16 D_80102D38_shared_board, D_80102D3A_shared_board[2]; // the banner's sprite group and pictures
static u8 sBombTold; // bit per player: MP2's word that Bowser comes at the end of the round has been said

// The same on MP3's own boards (with the black star option: Baby Bowser is there to be turned into him; without, for the
// Appearing Act, he comes out of nowhere on the paths). MP3's Bowser, as its boards have no dress for him, and its own
// burst of light, the Bowser Suit's, which is MP2's; the steps, times and sounds are MP2's scenes' (Western Land's
// 0x8010EB88, 0x8010F430, 0x8010F1FC).
extern Object* D_801011FC_shared_board;
s32 mpu_sfx2(s32 n, void* params);
Object* MBKSuitCreate(void);
void MBKSuitDispOff(void); // (shows him: the names of the two are the wrong way round)
s32 MBStatusDispMoveSet(s32 way);
s32 func_800F5278_shared_board(void);
void MBStatusItemDispSetAll(s32 on);
s32 MBStatusItemDispGet(s32 player);
void MBStatusItemOfsApply(s32 player, s32 slot, f32 x, f32 y);
void MBStatusItemTPLvlSet(s32 player, s32 slot, s16 level);
void func_800F6848_shared_board(s32 player, s32 slot, f32* x, f32* y);
void MBStatusItemPosSet(s32 player, s32 slot, s16 x, s16 y);
void MBPlayerVibrate(s16, s16);
void func_800DE9AC_shared_board(s32 player, s32 dice);
void MBCoinTakeCreateSound(s32 player, s32 coins, s32 loud);
Process* func_800ED128_shared_board(Vec* from, Vec* to, Vec* out, s32 frames);
Process* MBPlayerPosMoveCreate(Vec* from, Vec* to, Vec* out, s32 frames);
void MBVecForwardSet(Vec* out);
void HuAudSeqFadeOut(s16 speed);




#define MODEL_BURST 0x22
#define MODEL_MTX(model) ((void*)(*(u32*)0x800D03F8 + (model) * 0xC0 + 0x74))
static void burst(Object* gone, Object* come) {
    Object* o = MBModelCreate(MODEL_BURST, NULL);
    s16 model = o->omObj1->model[0];
    Object* at = come != NULL ? come : gone;
    f32 size, angle = 0.0f;
    mpu_sfx2(0x36C, NULL);
    func_8001C258_main(model, 0x180, 0);
    func_8001C8E4_main(model, 0x1800);
    func_8001C448_main(model);
    HuVecCopyXYZ(&o->coords, at->coords.x, at->coords.y + 30.0f, at->coords.z + 20.0f);
    for (size = 1.0f; size < 10.0f; size += 1.0f, angle += 20.0f) {
        HuVecCopyXYZ(&o->scale, size, size, size);
        func_8008A430_main(MODEL_MTX(model), angle);
        HuPrcVSleep();
    }
    if (gone != NULL) MBModelDispOff(gone);
    if (come != NULL) MBModelDispOn(come);
    for (; size >= 1.0f; size -= 1.0f, angle += 20.0f) {
        HuVecCopyXYZ(&o->scale, size, size, size);
        func_8008A430_main(MODEL_MTX(model), angle);
        HuPrcVSleep();
    }
    MBModelKill(o);
}
static s32 baby_there(void) {
    return board() == 0 && sDarkSpace >= 0 && sDarkObj != NULL;
}
static s32 own_make(void) {
    const s16 (*sh)[2] = paths()->shops;
    GW_PLAYER* b = &GwPlayer[4];
    s16 link = 0, idx = 0;
    s32 n = 0;
    Object* o = MBKSuitCreate(); // (he, unseen: the player whose turn it is is the fifth)
    if (o == NULL) return 0;
    for (; sh[n][0] >= 0; n++) {}
    if (baby_there()) chain_place(sDarkSpace, &link, &idx);
    else if (n == 0 || !chain_place(sh[rand8() % n][0], &link, &idx)) link = rand8() % D_80105212_shared_board;
    b->clink = b->nlink = link;
    b->cidx = idx;
    b->nidx = idx + 1;
    o->coords = baby_there() ? sDarkObj->coords : MBMasuGet(MBMasuLinkMasuIdGet(link, idx))->coords;
    MBMotionSet(o, -1, 2);
    return 1;
}
static void panels_wait(void) {
    while (func_800F5278_shared_board() != 0) HuPrcVSleep();
}
const s16 mpu_bomb_way[4][2] = { { 56, 35 }, { -104, 35 }, { 56, -133 }, { -104, -133 } }; // from each panel, in MP2
// Where it ends, right above him in the middle of the screen: an item's place is told from its panel's (56, 19).
f32 mpu_bomb_end(s32 player, s32 y) {
    const f32* panel = (const f32*)(0x801057E0 + player * 0x6C);
    return y ? 76.0f - (panel[5] + 19.0f) : 160.0f - (panel[4] + 56.0f);
}
static void own_comes(s32 holder, s32 slot) {
    GW_PLAYER* b = &GwPlayer[4];
    Vec dir;
    s32 i;
    HuPrcChildLink(HuPrcCurrentGet(), MBCameraZoomMotStart(1.3f));
    HuPrcChildWait();
    if (holder >= 0) { // the bomb goes from its owner's panel to Baby Bowser
        f32 x, y;
        MBStatusDispMoveSet(0x19);
        panels_wait();
        MBStatusItemDispSetAll(1);
        MBStatusItemTPLvlSet(holder, slot, 0x100);
        MBStatusDispMoveSet(0x1A);
        panels_wait();
        HuPrcSleep(20);
        MBCameraFocusModeSet(3);
        mpu_sfx2(0x375, NULL);
        func_800F6848_shared_board(holder, slot, &x, &y);
        for (i = 1; i <= 30; i++) {
            MBStatusItemPosSet(holder, slot, x + (mpu_bomb_end(holder, 0) - x) * i / 30, y + (mpu_bomb_end(holder, 1) - y) * i / 30);
            HuPrcVSleep();
        }
        HuPrcSleep(20);
        for (i = 1; i < 10; i++) {
            MBStatusItemTPLvlSet(holder, slot, 255 - i * 25);
            MBStatusItemOfsApply(holder, slot, 0.0f, 2.0f);
            HuPrcVSleep();
        }
        MBStatusItemTPLvlSet(holder, slot, 0);
        for (i = slot; i < 2; i++) GwPlayer[holder].itemNo[i] = GwPlayer[holder].itemNo[i + 1];
        GwPlayer[holder].itemNo[2] = -1;
        MBCameraFocusModeSet(1);
    }
    for (i = 0; i < 4; i++) MBPlayerVibrate(i, 4);
    burst(baby_there() ? sDarkObj : NULL, b->player_obj);
    if (baby_there()) { // down onto the space
        Vec* to = &MBMasuGet(sDarkSpace)->coords;
        MBVecDirGet(&b->player_obj->coords, to, &dir);
        func_800ED128_shared_board(&b->player_obj->rot, &dir, &b->player_obj->rot, 8);
        HuPrcSleep(8);
        MBKSuitMotionSet(0, 2);
        MBPlayerPosMoveCreate(&b->player_obj->coords, to, &b->player_obj->coords, 10);
        HuPrcSleep(10);
        MBKSuitMotionSet(-1, 2);
    }
    if (MBStatusItemDispGet(0) != 0) { // the panels as they were
        MBStatusDispMoveSet(0x19);
        panels_wait();
        MBStatusItemDispSetAll(0);
        MBStatusItemIconSprReinit(-1);
        MBStatusDispMoveSet(0x1A);
        panels_wait();
    }
    MBVecForwardSet(&dir);
    func_800ED128_shared_board(&b->player_obj->rot, &dir, &b->player_obj->rot, 8);
    HuPrcSleep(8);
    MBKSuitMotionSet(5, 2);
    HuPrcSleep(30);
    mpu_sfx2(0x123, NULL);
    bowser_says(4, "\x0b\x1a\x1a\x1a\x1aWah\x82 hah\x82 hah\x82 HAH\xc2\n\x1a\x1a\x1a\x1aIt\\s me\x82 the one and only\n\x1a\x1a\x1a\x1a\x03\x0f" "Bowser\xc2\xc2\x16\x19\xff\x0b\x1a\x1a\x1a\x1aI\\m going for a walk\x82 and\n\x1a\x1a\x1a\x1a" "everyone I meet gives me\n\x1a\x1a\x1a\x1a\x03\x0f" "all their Coins\xc2\xc2\x16\x19\xff", 0, 0);
    MBKSuitMotionSet(-1, 2);
    HuPrcVSleep();
    func_800DE9AC_shared_board(4, 3);
}
static void own_meets(void) {
    static char names[128];
    GW_PLAYER* b = &GwPlayer[4];
    s16 at = MBMasuLinkMasuIdGet(b->clink, b->cidx);
    s32 who[4], n = 0, k, i, total = 0, most = -1;
    Vec dir;
    for (k = 0; k < 4; k++) {
        if (MBMasuLinkMasuIdGet(GwPlayer[k].clink, GwPlayer[k].cidx) != at) continue;
        who[n++] = k;
        total += GwPlayer[k].coin;
        MBPlayerVibrate(k, 4);
    }
    if (n == 0) return;
    k = func_800DBEC0_shared_board(4);
    MBKSuitMotionSet(-1, 2);
    MBVecForwardSet(&dir);
    func_800ED128_shared_board(&b->player_obj->rot, &dir, &b->player_obj->rot, 8);
    HuPrcSleep(8);
    mpu_sfx2(0x123, NULL);
    if (total == 0) {
        if (n == 1) bowser_says(4, "\x0b\x1a\x1a\x1a\x1aWah\x82 hah\x82 hah\x82 HAH\xc2\n\x1a\x1a\x1a\x1aI\\ve been looking for you\x82\n\x1a\x1a\x1a\x1a\x11\xc2\xff\x0b\x1a\x1a\x1a\x1aWhat\xc3\xc2 You don\\t have\n\x1a\x1a\x1a\x1a" "any \x0f" "Coins\xc3\xc2\x16 How boring\x85\xff", mbCharNameMesTbl[GwPlayer[who[0]].chr], 0);
        else bowser_says(4, "\x0b\x1a\x1a\x1a\x1aStop right there\xc2\n\x1a\x1a\x1a\x1aGive me \x03\x0f" "all your Coins\xc2\x16\x19\xff\x0b\x1a\x1a\x1a\x1aWhat\xc3\xc2 None of you has\n\x1a\x1a\x1a\x1a" "any \x0f" "Coins\xc3\xc2\x16 How boring\x85\xff", 0, 0);
    } else {
        // (the text's own words for who is met, one insert each)
        static const char* const met[4] = {
            "\x0b\x1a\x1a\x1a\x1aWah\x82 hah\x82 hah\x82 HAH\xc2\n\x1a\x1a\x1a\x1aI\\ve been looking for you\x82\n\x1a\x1a\x1a\x1a\x11\xc2\xff\x0b\x1a\x1a\x1a\x1aNow hand over\n\x1a\x1a\x1a\x1a\x03\x0f" "all your Coins\xc2\xc2\x16\x19\xff",
            "\x0b\x1a\x1a\x1a\x1aWah\x82 hah\x82 hah\x82 HAH\xc2\n\x1a\x1a\x1a\x1aI\\ve found you\x82\n\x1a\x1a\x1a\x1a\x11 and \x12\xc2\xff\x0b\x1a\x1a\x1a\x1aNow both of you hand over\n\x1a\x1a\x1a\x1a\x03\x0f" "all your Coins\xc2\xc2\x16\x19\xff",
            "\x0b\x1a\x1a\x1a\x1aWah\x82 hah\x82 hah\x82 HAH\xc2\n\x1a\x1a\x1a\x1aI\\ve found you\x82 \x11\x82\n\x1a\x1a\x1a\x1a\x12 and \x13\xc2\xff\x0b\x1a\x1a\x1a\x1aNow all of you hand over\n\x1a\x1a\x1a\x1a\x03\x0f" "all your Coins\xc2\xc2\x16\x19\xff",
            "\x0b\x1a\x1a\x1a\x1aWah\x82 hah\x82 hah\x82 HAH\xc2\n\x1a\x1a\x1a\x1a" "Everyone in one place\xc2\n\x1a\x1a\x1a\x1aThis is my lucky day\xc2\xff\x0b\x1a\x1a\x1a\x1aNow all of you hand over\n\x1a\x1a\x1a\x1a\x03\x0f" "all your Coins\xc2\xc2\x16\x19\xff",
        };
        MBDlgWinInsertCreate(4, (s32)met[n - 1], mbCharNameMesTbl[GwPlayer[who[0]].chr], n > 1 ? mbCharNameMesTbl[GwPlayer[who[1]].chr] : 0, n > 2 ? mbCharNameMesTbl[GwPlayer[who[2]].chr] : 0, 0, 0);
        MBDlgWinClose();
        MBDlgWinKill();
        for (i = 0; i < n; i++) if (most < 0 || GwPlayer[who[i]].coin > GwPlayer[who[most]].coin) most = i;
        for (i = 0; i < n; i++) {
            s32 coins = GwPlayer[who[i]].coin;
            if (coins >= 5) func_8004ACE0_main(0x286, who[i]); // (the player's cry)
            MBPlayerVibrate(who[i], 3);
            MBCoinChangeStatusCreate(who[i], -coins);
            MBCoinTakeCreateSound(who[i], -coins, i == most);
        }
        MBKSuitMotionSet(5, 2);
        HuPrcSleep(30);
    }
    if (k) func_800DB884_shared_board(4);
    MBKSuitMotionSet(0, 2);
}
static void own_goes(void) {
    HuAudSeqFadeOut(0x3C);
    burst(GwPlayer[4].player_obj, baby_there() ? sDarkObj : NULL);
    HuAudSeqPlay(D_800CE198_main);
    bowser_says(-1, "\x0b\x03\x0f" "Bowser\x16\x19 has gone home happy\xc2\nHold on to your \x0f" "Coins\x16\x82 everyone\xc2\xff", 0, 0);
}
static void bowser_scene(s32 what, s32 holder, s32 slot) {
    if (mpu_vm_on() && !is_mp1()) mpu_vm_bowser(what, holder, slot);
    else if (what == 10) own_comes(holder, slot);
    else if (what == 11) own_meets();
    else own_goes();
}
// Tests (Debug Tests' bomb): the players wait on his way: one on its first space, two together on the next, one on the
// third, which he reaches whatever his dice say.
static void bomb_victims(s16 link, s16 idx) {
    s16 last = MBMasuLinkMasuIdGet(link, idx), at;
    s32 i, k = 0, n = 0;
    sFirstWay = 1;
    for (i = 0; i < 100 && n < 3 && path_next(&link, &idx); i++) {
        at = MBMasuLinkMasuIdGet(link, idx);
        if (at == last) continue;
        last = at;
        if (MBMasuGet(at)->space_type == 3) continue;
        n++;
        do {
            MBMoveMasuSet(k, link, idx);
            GwPlayer[k].player_obj->coords = MBMasuGet(at)->coords;
            if (n == 2) GwPlayer[k].player_obj->coords.x += k == 1 ? -25.0f : 25.0f;
            if (GwPlayer[k].coin < 5 && k != 3) GwPlayer[k].coin = 10 + k * 5;
            k++;
        } while (n == 2 && k == 2);
    }
}
// MP3 has a player's dice 25 over the feet, which is inside Bowser: over his head while he throws them.
extern f32 D_80105708_shared_board;
#define BOWSER_DICE 60.0f
static s8 sBowserDice;
static void bowser_dice(void) {
    while (sBowserDice) {
        D_80105708_shared_board = BOWSER_DICE;
        HuPrcVSleep();
    }
    omDelPrcObj(NULL);
}
static s32 bowser_turn(s32 holder, s32 slot) {
    static const u8 pace[] = { 5, 10, 15 };
    GW_PLAYER* b = &GwPlayer[BOWSER];
    s32 cur = GwSystem.current_player_index, i, f, lab[20];
    s16 link, idx, last;
    Process* dice;

    WipeCreateOut(0, 0x10);
    HuPrcSleep(0x11);
    GwSystem.current_player_index = BOWSER;
    if (!(mpu_vm_on() && !is_mp1() ? mpu_vm_bowser_make() : own_make())) {
        GwSystem.current_player_index = cur;
        WipeCreateIn(0, 0x10);
        HuPrcSleep(0x11);
        return 0;
    }
    if (mpu_lab_get(lab) && lab[16] == ITEM_BOWSER_BOMB && holder >= 0) bomb_victims(b->clink, b->cidx);
    b->stat |= 1; // a computer
    b->rev = 0;
    b->coin = 0;
    MBCameraFocusModeSet(1);
    MBCameraZoomSet(1.0f);
    func_800E9AF0_shared_board(&b->player_obj->coords, 0);
    HuPrcVSleep();
    HuAudSeqPlay(mpu_song(2, 0x3C));
    WipeCreateIn(0, 0x10);
    HuPrcSleep(0x15);
    HuPrcChildLink(HuPrcCurrentGet(), MBTelopCreate(BOWSER));
    HuPrcSleep(2);
    if (D_80102D38_shared_board != -1 && mpu_bomb_fs() != 0) { // MP3's banner has the players' pictures alone: MP2's BOWSER START, before it is seen
        void* data = DataRead(0x010A0139);
        s16 was = D_80102D3A_shared_board[0];
        D_80102D3A_shared_board[0] = func_80055810_main(data);
        DataClose(data);
        func_80055024_main(D_80102D38_shared_board, 0, D_80102D3A_shared_board[0], 0);
        HuSprKill(was);
    }
    HuPrcChildWait();
    mpu_board_log(20, holder, 10);
    bowser_scene(10, holder, slot);

    HuPrcChildLink(HuPrcCurrentGet(), MBCameraZoomMotStart(1.3f));
    sBowserDice = 1;
    omAddPrcObj(bowser_dice, 0x1002, 0, 0);
    dice = func_800DD6C4_shared_board(BOWSER);
    HuPrcChildWait();
    HuPrcSleep(1);
    HuPrcChildLink(HuPrcCurrentGet(), dice);
    HuPrcChildWait();
    mbWalkNum = func_800DCD9C_shared_board(BOWSER);
    mpu_board_log(20, holder, mbWalkNum);

    link = b->clink;
    idx = b->cidx;
    last = MBMasuLinkMasuIdGet(link, idx);
    MBKSuitMotionSet(0, 2);
    for (i = 0; i < 200 && mbWalkNum > 0; i++) {
        Vec from = b->player_obj->coords, to, dir;
        s32 frames = pace[GwSystem.walk_speed < 3 ? GwSystem.walk_speed : 1], type, k;
        s16 at;
        if (!path_next(&link, &idx)) break;
        at = MBMasuLinkMasuIdGet(link, idx);
        b->clink = link;
        b->cidx = idx;
        if (at == last) continue;
        last = at;
        to = MBMasuGet(at)->coords;
        MBVecDirGet(&from, &to, &dir);
        b->player_obj->rot = dir;
        for (f = 1; f <= frames; f++) {
            f32 t = (f32)f / frames;
            b->player_obj->coords.x = from.x + (to.x - from.x) * t;
            b->player_obj->coords.y = from.y + (to.y - from.y) * t;
            b->player_obj->coords.z = from.z + (to.z - from.z) * t;
            HuPrcVSleep();
        }
        type = MBMasuGet(at)->space_type;
        if (type != 3) { // (path points don't count, as for the players)
            func_800DBFBC_shared_board(BOWSER);
            mbWalkNum--;
        }
        if (mbWalkNum > 0) STEP_SOUND(type);
        else LAST_STEP_SOUND(type);
        for (k = 0; k < 4; k++) if (MBMasuLinkMasuIdGet(GwPlayer[k].clink, GwPlayer[k].cidx) == at) break;
        if (k == 4) continue;
        mpu_board_log(21, k, GwPlayer[k].coin);
        bowser_scene(11, -1, 0);
        MBKSuitMotionSet(0, 2);
    }
    mbWalkNum = 0;
    sBowserDice = 0;
    D_80105708_shared_board = 25.0f;
    sFirstWay = 0;
    MBKSuitMotionSet(-1, 2);
    HuPrcSleep(8);
    bowser_scene(12, -1, 0);
    HuAudSeqPlay(D_800CE198_main);
    MBKSuitKill();
    b->player_obj = NULL;
    GwSystem.current_player_index = cur;
    MBCameraFocusModeSet(0);
    func_800E9AF0_shared_board(&MBPlayerGet(cur)->player_obj->coords, 0);
    MBCameraFocusModeSet(1);
    HuPrcSleep(10);
    return 1;
}
// MP2 says that somebody has a bomb: as the turn ends in which they got it, while the picture is still on them (said only as the
// next one's started, the camera went back from that player to the bomb's and to that player again). As a turn starts it is said
// of a bomb that came to somebody in another's turn; one the round's last player got goes off at once, unsaid.
static void bomb_told_of(u32 who);
static void bomb_told(void) {
    bomb_told_of(15);
}
static void bomb_turn_over(void) {
    if (GwSystem.current_player_index >= 0 && GwSystem.current_player_index < 3 && mpu_items_bomb()) bomb_told_of(1 << GwSystem.current_player_index);
}
static void bomb_told_of(u32 who) {
    s32 k, cur = GwSystem.current_player_index, lab[20];
    if (board() == 0 && mpu_lab_get(lab) && lab[16] == ITEM_BOWSER_BOMB && item_slot(&GwPlayer[0], ITEM_BOWSER_BOMB) < 0) { // (Debug Tests)
        GwPlayer[0].itemNo[0] = ITEM_BOWSER_BOMB;
        MBStatusItemIconSprReinit(-1);
    }
    for (k = 0; k < 4; k++) {
        s32 slot = item_slot(&GwPlayer[k], ITEM_BOWSER_BOMB);
        if (slot < 0) sBombTold &= ~(1 << k);
        if (slot < 0 || (sBombTold >> k & 1) || !(who >> k & 1)) continue;
        sBombTold |= 1 << k;
        GwSystem.current_player_index = k;
        if (mpu_vm_on()) mpu_vm_bowser(9, k, slot);
        else bowser_says(-1, "\x0b\x03\x0f" "Bowser\x16\x19 will show his ugly face\nwhen this turn ends\x85\nHow unfortunate\xc2\xff", 0, 0);
        GwSystem.current_player_index = cur;
    }
}
static event_list_entry sBombTurn[] = { { 7, 1, bomb_told }, { 0, 0, NULL } };

static void bomb_round(void) { // (one a round, as MP2 has it)
    s32 k, slot;
    for (k = 0; k < 4; k++) {
        if ((slot = item_slot(&GwPlayer[k], ITEM_BOWSER_BOMB)) < 0) continue;
        sBombTold &= ~(1 << k);
        sBowserWaits = 0;
        bowser_turn(k, slot);
        return;
    }
}
// MP2's Bowser space, its Appearing Act: he walks over the board at the end of the round.
s32 mpu_bowser_waits(s32 set) {
    if (set) sBowserWaits = 1;
    return sBowserWaits;
}
static void bowser_act(void) {
    s32 k;
    if (!sBowserWaits) return;
    for (k = 0; k < 4; k++) if (board() > 0 && !is_mp1() && item_slot(&GwPlayer[k], ITEM_BOWSER_BOMB) >= 0) return; // (the bomb's: once)
    sBowserWaits = 0;
    bowser_turn(-1, 0);
}
static event_list_entry sBowserAct[] = { { 7, 1, bowser_act }, { 0, 0, NULL } };
static event_list_entry sBombRound[] = { { 7, 1, bomb_round }, { 0, 0, NULL } };

static event_list_entry sPassList[] = { { 1, 1, event_pass }, { 0, 0, NULL } };
static event_list_entry sLandList[] = { { 3, 1, event_land }, { 0, 0, NULL } };
static event_list_entry sHorrorRound[] = { { 7, 1, horror_round }, { 0, 0, NULL } };
static event_list_entry sBowserRound[] = { { 7, 1, bowser_round }, { 0, 0, NULL } };
static event_list_entry sMysteryTurn[] = { { 7, 1, mystery_turn }, { 0, 0, NULL } };

static event_list_entry sLuigiRound[] = { { 7, 1, luigi_round }, { 0, 0, NULL } };
static event_list_entry sMagmaTurn[] = { { 7, 1, magma_turn }, { 0, 0, NULL } };
static event_list_entry sDoorList[] = { { 1, 1, luigi_door }, { 0, 0, NULL } };
static event_list_entry sThwompList[] = { { 1, 1, dk_thwomp }, { 0, 0, NULL } };
static const s16 sDoors[] = { 107, 104, 106, 111 };
static const s16 sThwomps[] = { 69, 72, 56, 66, 26, 37 };

static s32 has_event(s16 space, s16 act) {
    const s16 (*e)[2] = paths()->events;
    for (; e != NULL && (*e)[0] >= 0; e++) {
        if ((*e)[0] == space && (*e)[1] == act) return 1;
    }
    return 0;
}

static event_list_entry sShopList[] = { { 1, 1, mp2_shop }, { 0, 0, NULL } };
static event_list_entry sNewShopList[] = { { 1, 1, new_shop }, { 0, 0, NULL } };
static event_list_entry sBankList[] = { { 1, 1, mp2_bank }, { 0, 0, NULL } };
// A bank added to an MP1 board: MP3's space for it and all it does and says, with no building.
static void new_bank(void) {
    bank_visit(MBMasuCurGet());
}
static event_list_entry sNewBankList[] = { { 1, 1, new_bank }, { 0, 0, NULL } };
static event_list_entry sChainEndList[] = { { 1, 1, mp2_chain_end }, { 0, 0, NULL } };
static event_list_entry sJunctionList[] = { { 1, 2, mp2_junction }, { 0, 0, NULL } };

static f32 dist2(SpaceData* a, SpaceData* b) {
    f32 dx = a->coords.x - b->coords.x;
    f32 dz = a->coords.z - b->coords.z;
    return dx * dx + dz * dz;
}

// The spaces a party adds, the same ones each time the board is made (their places come from the party's own number): never
// where something is already, nor within two steps of another battle or Game Guy space, and far from them: one of the
// farther places there are. On Yoshi's Tropical Island there is a battle on each side.
static u32 sDraw;
static s32 draw(s32 n) {
    sDraw = sDraw * 1103515245 + 12345;
    return (s32)((sDraw >> 16) & 0x7FFF) % n;
}
static s32 taken(s16 space, s32 events) { // something of the board's is there
    const Mp2BoardPaths* b;
    s32 i;
    if (board() == 0) return MBMasuGet(space)->event_list != NULL;
    b = paths();
    for (i = 0; i < STAR_POSITIONS_TOTAL; i++) if (sStars[i] == space || sGuides[i] == space) return 1;
    for (i = 0; i < events; i++) if (sEvents[i].space_index == space) return 1;
    for (i = 0; b->events != NULL && b->events[i][0] >= 0; i++) if (b->events[i][0] == space) return 1;
    return boo_at(space) >= 0;
}
static s32 steps_near(s16 a, s16 b) { // within two steps on some path
    s32 l, i, j;
    for (l = 0; l < D_80105212_shared_board; l++) {
        s32 n = D_80105218_shared_board[l].chainIndicies;
        s16* at = D_80105218_shared_board[l].spaces;
        for (i = 0; i < n; i++) {
            if (at[i] != a) continue;
            for (j = i - 2; j <= i + 2; j++) if (j >= 0 && j < n && at[j] == b) return 1;
        }
    }
    return 0;
}
// On Wario's Battle Canyon nobody can use a shop beside a cannon (the four and Bowser's): none within two steps of one, nor
// right by it on another path.
static s32 by_cannon(s16 space) {
    static const u8 cannons[] = { 101, 90, 107, 103, 94 };
    s32 i;
    for (i = 0; i < 5; i++) {
        if (steps_near(space, cannons[i]) || dist2(MBMasuGet(space), MBMasuGet(cannons[i])) < 40.0f * 40.0f) return 1;
    }
    return 0;
}
#define NEW_MUSHROOM 16 // MP1's, item spaces to everything else
#define NEW_MINI 17
#define NEW_REVERSE 18 // MP3's duel boards'
static s32 new_space(s32 type, s32 side, s32 events) { // side: -1 the left half only, 1 the right
    static f32 far[256];
    f32 left = 1.0e9f, right = -1.0e9f, best = -1.0f;
    s32 i, j, n = 0, pick;
    for (i = 0; i < gTotalSpaces; i++) {
        f32 x = MBMasuGet(i)->coords.x;
        if (x < left) left = x;
        if (x > right) right = x;
    }
    for (i = 0; i < gTotalSpaces && i < 256; i++) {
        SpaceData* s = MBMasuGet(i);
        far[i] = -1.0f;
        if ((s->space_type != 1 && s->space_type != 2) || taken(i, events)) continue;
        if (type == 3) { // (the shop: away from the crossroads)
            const Mp2Junction* q = paths()->juncs;
            for (; q->space >= 0 && !steps_near(i, q->space); q++) {}
            if (q->space >= 0) continue;
            if (board() == MP1_LUIGI && i >= 45 && i <= 48) continue; // (the top left corner, behind its door)
            if (board() == MP1_WARIO && by_cannon(i)) continue;
        }
        if (side != 0 && (s->coords.x > (left + right) * 0.5f) != (side > 0)) continue;
        far[i] = 1.0e12f;
        for (j = 0; j < gTotalSpaces; j++) {
            SpaceData* o = MBMasuGet(j);
            f32 d;
            if (o->space_type != 9 && o->space_type != 12 && o->space_type != 15 && j != sShopSpace && !(type == 6 && o->space_type == 6) && !(type == 5 && o->space_type == 5) && !(type == 7 && o->space_type == 7) &&
                !is_reverse_space(j) && (is_mp1() || (!is_mini_space(j) && !is_mushroom_space(j)))) continue;
            d = steps_near(i, j) ? -1.0f : dist2(s, o);
            if (d < far[i]) far[i] = d;
        }
        if (far[i] > best) best = far[i];
    }
    if (best < 0.0f) return -1;
    for (i = 0; i < gTotalSpaces && i < 256; i++) n += far[i] >= best * 0.4f && far[i] >= 0.0f; // (squares: six tenths as far)
    pick = draw(n);
    for (i = 0; i < gTotalSpaces && i < 256; i++) {
        if (far[i] >= best * 0.4f && far[i] >= 0.0f && pick-- == 0) break;
    }
    MBMasuTypeSet(i, type >= NEW_MUSHROOM ? 6 : type);
    if (type == NEW_MUSHROOM) mushroom_space(i, 1);
    if (type == NEW_MINI) mini_space(i, 1);
    if (type == NEW_REVERSE) reverse_space(i, 1);
    mpu_board_log(40, i, type);
    return i;
}
// MP1's mushroom and Mini-Game spaces on a board of MP2's or MP3's.
static s32 mp1_spaces_on(void) {
    s32 lab[20];
    return (mpu_extras >> 23 & 15) != 0 || mpu_chaos || (mpu_lab_get(lab) && (lab[16] == 8 || lab[16] == 10));
}
static s32 reverse_on(void) {
    s32 lab[20];
    return mpu_reverse != 0 || mpu_chaos || (mpu_lab_get(lab) && lab[16] == 3);
}
static void mp1_spaces(s32 events) {
    s32 i, mushrooms = mpu_extras >> 23 & 3, minis = mpu_extras >> 25 & 3;
    for (i = 0; i < mushrooms; i++) new_space(NEW_MUSHROOM, 0, events);
    for (i = 0; i < minis; i++) new_space(NEW_MINI, 0, events);
}
// One of MP3's own boards starts (func_800E6FBC, in MBStart): its spaces have their events by now, which keep the added
// ones off the stars' places and all else. The board made anew without its events (MBStart(1)) has the ones there were.
static u32 sAddedFor;
static s16 sAdded[6];
void mpu_debug_mp1_space(s32 space, s32 kind) { // Debug Tests' blue spaces (8 the mushroom, 10 the minigame, 3 the reverse space)
    MBMasuTypeSet(space, 6);
    if (kind == 3) reverse_space(space, 1);
    else if (kind == 8) mushroom_space(space, 1);
    else mini_space(space, 1);
}
static void mp3_board_spaces(void) {
    s32 lab[20], i, n = 0;
    s32 most = (mpu_extras >> 23 & 3);
    u32 now = ((u32)mpu_extras << 4 | (GwSystem.current_board_index + 1)) ^ (u32)mpu_reverse << 28;
    if (board() != 0 || ((mpu_extras >> 23 & 15) == 0 && mpu_reverse == 0) || gTotalSpaces <= 0 || D_80105218_shared_board == NULL) return;
    if (mpu_lab_get(lab) && lab[16] != 0 && lab[16] != ITEM_BOWSER_BOMB) return;
    if (sAddedFor != now) {
        sAddedFor = now;
        for (i = 0; i < 6; i++) sAdded[i] = -1;
        sDraw = (mpu_extras >> 7 & 0xFFFF) * 31 + GwSystem.current_board_index;
        draw(2);
        mp1_spaces(0);
        for (i = 0; i < mpu_reverse; i++) new_space(NEW_REVERSE, 0, 0);
        for (i = 0; i < gTotalSpaces && n < most; i++) if (is_mushroom_space(i)) sAdded[n++] = i;
        for (n = 2, i = 0; i < gTotalSpaces && n < 4; i++) if (is_mini_space(i)) sAdded[n++] = i;
        for (n = 4, i = 0; i < gTotalSpaces && n < 6; i++) if (is_reverse_space(i)) sAdded[n++] = i;
    } else {
        for (i = 0; i < 6; i++) if (sAdded[i] >= 0) mpu_debug_mp1_space(sAdded[i], i < 2 ? 8 : i < 4 ? 10 : 3);
    }
    func_800EBDAC_shared_board();
}
// Chaos Mode. Every space somebody can land on is of a kind drawn by lot, from the party's own number (so the same on every
// computer and after a load) and, with 2, the turn's. The paths, the star, the start, shops, banks and whatever else stands
// on the board stay, so the star is there to be had as ever. The happening spaces go by the board (the user's list): kept as
// they are, or moved about with as many as there were at least, or as many as the lot gives. One that is moved or new does what
// the board's nearest own does (chaos_from): what its event does is the same wherever that is, but for the ones in kStay.
// Bowser Land's own (pipes, the Blooper's show and its ways out) stay, and a new one turns one of the three red arrows by chance, which say
// where Bowser's parade goes: as passing one for five coins does (MP2's 0x80111588), for nothing.
// Waluigi's Island's own stay too, and a new one is any of its three: the dynamite counts down, or its two gates change, seen from
// the one or the other.
enum { HAPPENS_KEPT, HAPPENS_MOVED, HAPPENS_ANY, HAPPENS_ARROW, HAPPENS_ISLAND };
static void view_glide(const Vec* from, const Vec* to) {
    s32 i;
    for (i = 1; i <= 14; i++) {
        Vec at;
        const f32 t = i / 14.0f, by = t * t * (3.0f - 2.0f * t);
        at.x = from->x + (to->x - from->x) * by;
        at.y = from->y + (to->y - from->y) * by;
        at.z = from->z + (to->z - from->z) * by;
        func_800E9AF0_shared_board(&at, 0);
        HuPrcVSleep();
    }
}
static void arrow_event(void) {
    static const u8 places[3] = { 130, 150, 152 };
    const Vec me = MBPlayerGet(GwSystem.current_player_index)->player_obj->coords;
    Vec there;
    const s32 best = (s32)MBRand(3.0f) % 3; // (any of the three)
    s32 k, was, way;
    HuPrcSleep(8);
    was = mpu_vm_word2(1 + best);
    way = best == 0 ? (was + 1) % 3 : was ^ 1; // (the first has three ways)
    there = MBMasuGet(places[best])->coords;
    MBCameraFocusModeSet(0);
    view_glide(&me, &there);
    HuPrcSleep(4);
    mpu_sfx2(0x404, NULL);
    for (k = 1; k <= 20; k++) {
        mpu_vm_arrow_between(best, was, way, k / 20.0f);
        HuPrcVSleep();
    }
    mpu_vm_arrow(best, way);
    mpu_board_log(58, best * 10 + was, way);
    HuPrcSleep(16);
    view_glide(&there, &me);
    MBCameraFocusModeSet(1);
    omDelPrcObj(NULL);
}
static event_list_entry sArrowList[] = { { 3, 2, arrow_event }, { 0, 0, NULL } };
static s32 chaos_rule(void) {
    static const u8 rules[15] = { 0, HAPPENS_ANY, HAPPENS_KEPT, HAPPENS_MOVED, HAPPENS_ANY, HAPPENS_KEPT,
        HAPPENS_ARROW, // (Bowser Land's fifteen each have an event of their place)
        HAPPENS_KEPT, HAPPENS_KEPT, HAPPENS_MOVED, HAPPENS_ANY, HAPPENS_MOVED, HAPPENS_MOVED, HAPPENS_MOVED, HAPPENS_ANY };
    if (board() > 0) return board() < 15 ? rules[board()] : HAPPENS_KEPT;
    if (GwSystem.current_board_index == 5) return HAPPENS_ISLAND;
    return GwSystem.current_board_index == 3 || GwSystem.current_board_index == 0 ? HAPPENS_MOVED : HAPPENS_KEPT; // (Woody Woods; Chilly Waters' five at the top)
}
// Where no new happening space may come: what's inside of Chilly Waters' way round, the ice and what leads there. (Which of its two
// snowballs rolls is by chance at every landing, by the event itself.)
static s32 chaos_never(s32 i) {
    return board() <= 0 && GwSystem.current_board_index == 0 && i >= 45 && i != 66 && i != 77 && i != 88; // (the way round: 0-44 and those)
}
// One of the board's own happening spaces that may go: not one whose event is of its place, or that has another for who passes.
static s32 chaos_goes(s32 i) {
    static const u8 kStay[][2] = { { MP1_LUIGI, 16 }, { MP1_LUIGI, 61 }, { MP1_LUIGI, 62 }, { MP1_MAGMA, 51 },
        { 0, 31 }, { 0, 33 }, { 0, 34 }, { 0, 63 }, { 0, 73 }, { 0, 74 } }; // (Woody Woods' by the trees; its others turn the signs)
    s32 k;
    for (k = 0; k < (s32)(sizeof(kStay) / sizeof(kStay[0])); k++) if (kStay[k][0] == board() && kStay[k][1] == i) return 0;
    return chaos_rule() == HAPPENS_MOVED || chaos_rule() == HAPPENS_ANY;
}
static u8 sChaosWas[256];
static event_list_entry* sChaosEvent[256];
static s32 sChaosTurn;
static s32 chaos_space(s32 i) { // one of those: its kind may change (2: a happening space)
    event_list_entry* e = MBMasuGet(i)->event_list;
    s32 was = sChaosWas[i], land = 0, other = 0;
    if (was != 1 && was != 2 && was != 4 && was != 5 && was != 6 && was != 9 && was != 12 && was != 15) return 0;
    for (; e != NULL && e->activation_type != 0; e++) {
        if (e->activation_type == 3) land = 1;
        else other = 1;
    }
    if (was == 4) return !other && chaos_goes(i) ? 2 : 0;
    return !land;
}
static s32 chaos_empty(s32 i) { // it has no event at all, so that it can have one
    event_list_entry* e = sChaosEvent[i];
    return e == NULL || e->activation_type == 0;
}
static s32 chaos_passes(s32 i) { // something happens there to who only passes too: not for another space to have
    event_list_entry* e = sChaosEvent[i];
    for (; e != NULL && e->activation_type != 0; e++) if (e->activation_type != 3) return 1;
    return 0;
}
static void chaos_happens(s32 i) {
    s32 k, from = -1;
    f32 best = 0.0f;
    const s32 arrow = chaos_rule() == HAPPENS_ARROW;
    if (arrow && !mpu_vm_on()) return;
    if (chaos_rule() == HAPPENS_ISLAND) {
        static const u8 kinds[3] = { 1, 56, 28 }; // (those of its own that nothing else happens at)
        from = kinds[draw(3)];
    } else if (sChaosWas[i] != 4 && board() <= 0 && GwSystem.current_board_index == 3) { // (Woody Woods' three signs, by chance)
        static const u8 kSigns[3] = { 79, 12, 59 };
        from = kSigns[draw(3)];
    } else if (sChaosWas[i] != 4 && !arrow) {
        const s32 car = board() == 4 ? draw(2) : -1; // (Space Land's two cars, from above and from below: either, by chance)
        for (k = 0; k < gTotalSpaces && k < 256; k++) {
            f32 x, z, d;
            if (sChaosWas[k] != 4 || !chaos_goes(k) || chaos_passes(k)) continue;
            if (car >= 0 && (k == 10 || k == 87) != car) continue;
            x = MBMasuGet(k)->coords.x - MBMasuGet(i)->coords.x;
            z = MBMasuGet(k)->coords.z - MBMasuGet(i)->coords.z;
            d = x * x + z * z;
            if (from >= 0 && d >= best) continue;
            from = k;
            best = d;
        }
        if (from < 0) return;
    }
    mushroom_space(i, 0);
    mini_space(i, 0);
    reverse_space(i, 0);
    sErupted[i] = 0;
    MBMasuTypeSet(i, 4);
    MBMasuGet(i)->event_list = arrow ? sArrowList : sChaosEvent[from < 0 ? i : from];
    sChaosFrom[i] = from + 1;
    sChaosOff[i] = 0;
}
static s32 chaos_new(s32 i) { return chaos_from(i) >= 0 || (mpu_chaos != 0 && MBMasuGet(i)->event_list == sArrowList); } // (the tests)
static void chaos_paint(void) {
    static const u8 kinds[] = { 1, 1, 1, 1, 1, 2, 2, 2, 2, 5, 5, 6, 6, 9, 9, 12, 12, 15, 15, NEW_MUSHROOM, NEW_MUSHROOM, NEW_MINI, NEW_MINI, NEW_REVERSE, NEW_REVERSE };
    const s32 rule = chaos_rule();
    s32 lab[20], i, kind, happens, what, had = 0, has = 0;
    const s32 often = mpu_lab_get(lab) && ((lab[17] >> 30 & 1) || lab[18] - 1 == TEST_CHAOS) ? 2 : 8; // (tests: every other one)
    sChaosTurn = GwSystem.current_turn;
    sDraw = (mpu_extras >> 7 & 0xFFFF) * 31 + board() * 7 + GwSystem.current_board_index + (mpu_chaos == 2 ? GwSystem.current_turn * 7919 : 0);
    draw(2);
    for (i = 0; i < gTotalSpaces && i < 256; i++) {
        SpaceData* s = MBMasuGet(i);
        kind = kinds[draw(sizeof(kinds))];
        happens = draw(often) == 0;
        s->event_list = sChaosEvent[i];
        sChaosFrom[i] = 0;
        sChaosOff[i] = 0;
        what = chaos_space(i);
        if (rule == HAPPENS_ISLAND && i >= 32 && i <= 51) what = 0; // (they change all together each turn, by the board itself)
        if (what == 0 || s->space_type == 0xE || s->space_type == 3) continue; // (the star is there now, or Baby Bowser)
        mushroom_space(i, 0);
        mini_space(i, 0);
        reverse_space(i, 0);
        if (happens && rule != HAPPENS_KEPT && !chaos_never(i) && (what == 2 || chaos_empty(i))) {
            chaos_happens(i);
            if (s->space_type == 4) continue;
        }
        if (what == 2) s->event_list = NULL, sChaosOff[i] = 1; // (its event would come whatever its kind, MP1's and MP2's own too)
        sErupted[i] = 0; // (its red is the lot's from here on)
        MBMasuTypeSet(i, kind >= NEW_MUSHROOM ? 6 : kind);
        if (kind == NEW_MUSHROOM) mushroom_space(i, 1);
        if (kind == NEW_MINI) mini_space(i, 1);
        if (kind == NEW_REVERSE) reverse_space(i, 1);
    }
    for (i = 0; i < gTotalSpaces && i < 256; i++) had += sChaosWas[i] == 4, has += MBMasuGet(i)->space_type == 4;
    for (i = 0; rule == HAPPENS_MOVED && has < had && i < 2000; i++) {
        const s32 at = draw(gTotalSpaces < 256 ? gTotalSpaces : 256), type = MBMasuGet(at)->space_type;
        what = chaos_space(at);
        if (what == 0 || type == 4 || type == 0xE || type == 3 || chaos_never(at) || (what != 2 && !chaos_empty(at))) continue;
        chaos_happens(at);
        has += MBMasuGet(at)->space_type == 4;
    }
    had = has = 0;
    if (board() == MP1_MAGMA) eruption_show();
    func_800EBDAC_shared_board();
    for (i = 0; i < gTotalSpaces && i < 256; i++) had += sChaosWas[i] == 4, has += MBMasuGet(i)->space_type == 4;
    mpu_board_log(48, mpu_chaos, sChaosTurn);
    mpu_board_log(49, had, has); // (happening spaces, the board's own and now)
}
static s32 chaos_on(void) {
    s32 lab[20];
    return mpu_chaos != 0 && gTotalSpaces > 0 && !(mpu_lab_get(lab) && lab[16] != 0 && lab[16] != ITEM_BOWSER_BOMB);
}
static void chaos_made(void) { // the board is new, with all its events
    s32 i;
    if (!chaos_on()) return;
    for (i = 0; i < gTotalSpaces && i < 256; i++) {
        sChaosWas[i] = MBMasuGet(i)->space_type;
        sChaosEvent[i] = MBMasuGet(i)->event_list;
    }
    chaos_paint();
    blocks_after_paint(0);
}
static void chaos_turn(void) { // somebody's turn begins
    if (mpu_chaos == 2 && chaos_on() && sChaosTurn != GwSystem.current_turn) {
        chaos_paint();
        blocks_after_paint(1);
    }
}

// Waluigi's Island's happening space, by the one the player is on.
void func_80119748_w06(void);
void func_80119E00_w06(s32 at);
RECOMP_PATCH void func_8011A110_w06(void) {
    GW_PLAYER* p = MBPlayerGet(-1);
    s32 at = MBMasuLinkMasuIdGet(p->clink, p->cidx);
    HuPrcSleep(8);
    if (chaos_from(at) >= 0) at = chaos_from(at);
    switch (at) {
        case 1: case 4: case 6: case 8: case 55: case 77: func_80119748_w06(); break;
        default: func_80119E00_w06(at); break;
    }
    omDelPrcObj(NULL);
}

// Woody Woods' happening space: by the one the player is on, the trees that stand beside it or one of the three signs turned.
void func_801183D4_w04(void);
void func_801191B8_w04(void);
void func_8011A4E0_w04(s32 sign);
RECOMP_PATCH void func_8011A858_w04(void) {
    GW_PLAYER* p = MBPlayerGet(-1);
    s32 at = MBMasuLinkMasuIdGet(p->clink, p->cidx);
    HuPrcSleep(8);
    if (chaos_from(at) >= 0) at = chaos_from(at);
    switch (at) {
        case 63: case 73: case 74: func_801183D4_w04(); break;
        case 31: case 33: case 34: func_801191B8_w04(); break;
        case 79: func_8011A4E0_w04(0); break;
        case 12: func_8011A4E0_w04(1); break;
        case 59: func_8011A4E0_w04(2); break;
    }
    omDelPrcObj(NULL);
}

extern s32 D_80104070_shared_board;
RECOMP_PATCH void func_800E6FBC_shared_board(void) {
    D_80104070_shared_board = 3;
    if (sFresh) {
        sFresh = 0;
        mp3_board_spaces();
        chaos_made();
    }
}
static s32 new_spaces(s32 events) {
    s32 i, guys = mpu_extras >> 1 & 3, bowsers = mpu_extras >> 3 & 3;
    s32 lab[20];
    sShopSpace = -1;
    if (guys == 0 || (mpu_lab_get(lab) && lab[16] != 0 && lab[16] != ITEM_BOWSER_BOMB)) return events;
    if (guys == 3) guys = 0;
    sDraw = (mpu_extras >> 7 & 0xFFFF) * 31 + board();
    draw(2);
    if (is_mp1() && !(mpu_extras >> 29 & 1)) {
        s32 side = board() == MP1_YOSHI;
        s32 one = mpu_extras >> 27 & 1;
        new_space(9, one ? 0 : -side, events);
        if (!one) new_space(9, side, events);
    }
    for (i = 0; i < guys; i++) new_space(15, 0, events);
    if (!is_mp1()) mp1_spaces(events);
    for (i = 0; is_mp1() && i < bowsers; i++) new_space(12, 0, events);
    if (is_mp1() && !(mpu_mushrooms_word & 16)) {
        s32 at = new_space(3, 0, events);
        if (at >= 0) {
            sShopSpace = at;
            sEvents[events].space_index = at;
            sEvents[events].event_list = sNewShopList;
            events++;
        }
    }
    for (i = 0; is_mp1() && i < (mpu_mushrooms_word >> 5 & 3); i++) new_space(6, 0, events);
    if (is_mp1()) { // Chance Time; Yoshi's Tropical Island has its own: one more at most
        s32 more = mpu_mushrooms_word >> 28 & 3;
        if (board() == MP1_YOSHI && more > 1) more = 1;
        for (i = 0; i < more; i++) new_space(5, 0, events);
    }
    for (i = 0; is_mp1() && i < mpu_banks && events < MAX_EVENTS; i++) {
        const s32 at = new_space(7, 0, events);
        if (at < 0) break;
        if (i < 2) sBankSpace[i] = at;
        if (i == 0) sBankSpace[1] = at;
        sEvents[events].space_index = at;
        sEvents[events].event_list = sNewBankList;
        events++;
    }
    for (i = 0; i < mpu_reverse; i++) new_space(NEW_REVERSE, 0, events);
    return events;
}

// MP2's space types as MP3's, its stars and Toad's spots, and its path events.
static const s16 sTrays[6][3] = { { 151, 150 }, { 101, 103 }, { 133, 132 }, { 124, 123 }, { 90, 91 }, { 118, 121, 119 } }; // (the banks' coins)
static void mp2_spaces(void) {
    const Mp2BoardPaths* b = paths();
    s32 i, j, n = 0, k = 0;

    for (i = 0; b->stars[i][0] >= 0 && n < STAR_POSITIONS_TOTAL; i++) {
        sStars[n] = b->stars[i][0];
        sGuides[n] = b->stars[i][1];
        n++;
    }
    if (own_star()) {
        for (n = 0; n < STAR_POSITIONS_TOTAL; n++) own_star_place(&sStars[n], &sGuides[n]);
    }
    if (n == 0) {
        // none listed (an MP1 board whose stars are its own gimmick): a blue space to start from, Toad on it
        for (j = 0; j < gTotalSpaces; j++) {
            if (MBMasuGet(j)->space_type == 1) {
                sStars[0] = j;
                sGuides[0] = j;
                n = 1;
                break;
            }
        }
    }
    // MP2 has seven: the eighth is the blue space farthest from the others, Toad at the last one's spot.
    while (n < STAR_POSITIONS_TOTAL && n > 0) {
        s32 best = -1;
        f32 bestD = -1.0f;
        for (j = 0; j < gTotalSpaces; j++) {
            SpaceData* s = MBMasuGet(j);
            f32 nearest = -1.0f;
            s32 m;
            if (s->space_type != 1) continue;
            for (m = 0; m < n; m++) {
                f32 d = dist2(s, MBMasuGet(sStars[m]));
                if (nearest < 0.0f || d < nearest) nearest = d;
            }
            if (nearest > bestD) { bestD = nearest; best = j; }
        }
        if (best < 0) break;
        sStars[n] = best;
        sGuides[n] = sGuides[n - 1];
        n++;
    }
    for (i = 0; i < gTotalSpaces; i++) {
        SpaceData* s = MBMasuGet(i);
        if (is_mp1()) {  // MBMasuCreate made MP1's types MP3's, but some of its star places are path points there
            for (i = 0; i < n && !own_star(); i++) MBMasuTypeSet(sStars[i], 1);
            break;
        }
        switch (s->space_type) {
            case 0: case 3: case 8: case 10: case 11: case 13:
                MBMasuTypeSet(i, 3);  // path points, junctions, Toad's spots, shops: not spaces
                break;
            default:
                break;
        }
    }
    {
        // --ultimate-lab-space <type>: every blue space but the star places that type (tests: Chance Time, Bowser...).
        s32 lab[20];
        if (mpu_lab_get(lab) && lab[16] != 0 && lab[16] != ITEM_BOWSER_BOMB) {
            for (i = 0; i < gTotalSpaces; i++) {
                s32 j, star = 0;
                for (j = 0; j < STAR_POSITIONS_TOTAL; j++) {
                    if (sStars[j] == i) star = 1;
                }
                if (!star && MBMasuGet(i)->space_type == 1) {
                    MBMasuTypeSet(i, lab[16] == 8 || lab[16] == 10 || lab[16] == 3 ? 6 : lab[16]);
                    if (lab[16] == 3) reverse_space(i, 1);
                    if (lab[16] == 10) mini_space(i, 1); // (Debug Tests' MP1 minigame)
                    if (lab[16] == 8) mushroom_space(i, 1); // (Debug Tests' MP1 mushroom)
                    if (lab[16] == 4 && b->events != NULL) MBMasuGet(i)->event_list = sLandList;
                }
            }
        }
    }
    for (i = 0; i < STAR_POSITIONS_TOTAL; i++) {
        mb1ev_StarMasu[i] = sStars[i];
        mb1ev_StarGuideMasu[i] = sGuides[i];
        sBlockTbl[i] = sStars[i];
        if (own_star()) continue;
        sEvents[k].space_index = sStars[i];
        sEvents[k].event_list = D_8011E048_ChillyWaters;
        k++;
    }
    sBlockTbl[STAR_POSITIONS_TOTAL] = -1;
    for (i = 0; b->ends[i][0] >= 0 && k < MAX_EVENTS; i++) {
        if (has_event(b->ends[i][0], 1)) continue;  // MP2's event sends the player on
        for (j = 0; board() == MP1_LUIGI && j < 4 && sDoors[j] != b->ends[i][0]; j++) {}
        if (board() == MP1_LUIGI && j < 4) continue;
        sEvents[k].space_index = b->ends[i][0];
        sEvents[k].event_list = sChainEndList;
        k++;
    }
    for (i = 0; b->juncs[i].space >= 0 && k < MAX_EVENTS; i++) {
        if (has_event(b->juncs[i].space, 1)) continue;
        sEvents[k].space_index = b->juncs[i].space;
        sEvents[k].event_list = sJunctionList;
        k++;
    }
    for (i = 0; b->banks[i][0] >= 0 && k < MAX_EVENTS; i++) {
        sEvents[k].space_index = b->banks[i][0];
        sEvents[k].event_list = sBankList;
        k++;
    }
    for (i = 0; b->shops[i][0] >= 0 && k < MAX_EVENTS; i++) {
        sEvents[k].space_index = b->shops[i][0];
        sEvents[k].event_list = sShopList;
        k++;
    }
    if (!is_mp1()) for (i = 0; i < 2; i++) D_8011D3A0_ChillyWaters[i] = sTrays[board() - 1][i];
    for (i = 0; b->events != NULL && b->events[i][0] >= 0 && k < MAX_EVENTS; i++) {
        sEvents[k].space_index = b->events[i][0];
        sEvents[k].event_list = b->events[i][1] == 3 ? sLandList : sPassList;
        k++;
    }
    if (board() == 3 || board() == 5 || board() == 6) {
        sEvents[k].space_index = board() == 3 ? -3 : board() == 5 ? -5 : -2;
        sEvents[k].event_list = board() == 3 ? sHorrorRound : board() == 5 ? sMysteryTurn : sBowserRound;
        k++;
    }
    for (i = 0; board() == MP1_LUIGI && i < 4; i++) {
        sEvents[k].space_index = sDoors[i];
        sEvents[k].event_list = sDoorList;
        k++;
    }
    for (i = 0; board() == MP1_DK && i < 6; i++) {
        sEvents[k].space_index = sThwomps[i];
        sEvents[k].event_list = sThwompList;
        k++;
    }
    if (board() == MP1_LUIGI || board() == MP1_MAGMA) {
        sEvents[k].space_index = board() == MP1_LUIGI ? -2 : -5;
        sEvents[k].event_list = board() == MP1_LUIGI ? sLuigiRound : sMagmaTurn;
        k++;
    }
    if (board() == MP1_MAGMA) eruption_show();
    if (k < MAX_EVENTS) {
        sEvents[k].space_index = -3;
        sEvents[k].event_list = sBowserAct;
        k++;
    }
    if (mpu_items_bomb() && k < MAX_EVENTS) {
        sEvents[k].space_index = -3;
        sEvents[k].event_list = sBombRound;
        k++;
        if (k < MAX_EVENTS) {
            sEvents[k].space_index = -5;
            sEvents[k].event_list = sBombTurn;
            k++;
        }
        {
            // --ultimate-lab-space 21 (tests): the first player starts with a bomb each round.
            s32 lab[20];
            if (mpu_lab_get(lab) && lab[16] == ITEM_BOWSER_BOMB && item_slot(&GwPlayer[0], ITEM_BOWSER_BOMB) < 0) GwPlayer[0].itemNo[0] = ITEM_BOWSER_BOMB;
        }
    }
    k = new_spaces(k);
    mpu_places_mend();
    k = merge_events(k);
    sEvents[k].space_index = -1;
    sEvents[k].event_list = NULL;
}

// MB1_StarGuideCreate (31B9F0.c) as it was. The Millennium Star is MP3's: MP1's and MP2's boards have their own Toad
// where the star is, so there it isn't seen.
extern s16 D_8011D37C_ChillyWaters[];
extern s16 D_8011D334_ChillyWaters[][2];
extern Process* D_8011FA98_ChillyWaters[];
Process* func_800EDB98_shared_board(Object*, f32, f32);
void func_800D771C_shared_board(s16, Object*, s16, s16);
void func_800D7790_shared_board(s8, Vec*, s16, s16);
void func_800461B4_main(s16);
RECOMP_PATCH void MB1_StarGuideCreate(s16 n) {
    Object* o;
    if (D_8011FA78_ChillyWaters[n] != NULL) return;
    o = MBModelCreate(0x3A, NULL);
    func_800461B4_main(o->omObj1->model[0]);
    if (D_8011FA70_ChillyWaters == NULL) D_8011FA70_ChillyWaters = o;
    D_8011FA78_ChillyWaters[n] = o;
    o->flags |= 2;
    HuVecCopyXYZ(&o->scale, 0.6f, 0.6f, 0.6f);
    o->velocity.x = 10.0f;
    D_8011FA98_ChillyWaters[n] = func_800EDB98_shared_board(o, 6.0f, 2.0f);
    HuVecCopy3F(&o->coords, &MBMasuGet(D_8011D37C_ChillyWaters[n])->coords);
    // (On the whole map: MP2's boards put Toad there themselves, an MP1 board's star is on its space; each of Eternal
    // Star's seven is seen by its space.)
    if (board() <= 0) {
        func_800D771C_shared_board(0xB, o, D_8011D334_ChillyWaters[n][0], D_8011D334_ChillyWaters[n][1]);
    } else if (is_mp1() && board() != MP1_ETERNAL) {
        func_800D7790_shared_board(0xB, &MBMasuGet(mb1ev_StarMasu[n])->coords, 0, 0);
    }
    if (board() > 0) MBModelDispOff(o);
}

// The coins on the tray beside each bank, one for every ten in it (at most five): MP2's own spaces for them, Bowser
// Land's third bank's too, which MP3's boards have no pile for.
extern Object* mb1_BankCoinMdl[10];
extern Object* mb1_BankCoinBaseMdl;
extern Vec D_8011D3A4_ChillyWaters[5];
extern Vec D_8011D3E0_ChillyWaters[];
void MB1_BankCoinCreate(s16 n);
void MB1_BankCoinHide(void);
static Object* sTray3[5];
RECOMP_PATCH void MB1_BankCoinHide(void) {
    if (is_mp1()) return; // (its added banks are a space alone)
    s32 count = (GwSystem.bank_coins + 9) / 10, i;
    if (board() == 6) { // (Bowser Bank's own coins: the more it has lent, the fewer; one is always there)
        count = 5 - (GwSystem.bank_coins - 1) / 10;
        if (count < 1) count = 1;
        if (count > 5) count = 5;
    }
    for (i = 0; i < 10; i++) {
        if (i % 5 < count) MBModelDispOn(mb1_BankCoinMdl[i]); else MBModelDispOff(mb1_BankCoinMdl[i]);
    }
    if (board() != 6) return;
    for (i = 0; i < 5; i++) {
        if (sTray3[i] == NULL) continue;
        if (i < count) MBModelDispOn(sTray3[i]); else MBModelDispOff(sTray3[i]);
    }
}
RECOMP_PATCH void MB1_BankCoinCreateAll(void) {
    s32 i;
    mb1_BankCoinBaseMdl = NULL;
    for (i = 0; i < 10; i++) {
        mb1_BankCoinMdl[i] = NULL;
        MB1_BankCoinCreate(i);
    }
    for (i = 0; i < 5; i++) {
        Object* coin;
        sTray3[i] = NULL;
        if (board() != 6 || (coin = MBModelLinkCreate(mb1_BankCoinBaseMdl)) == NULL) continue;
        sTray3[i] = coin;
        coin->flags |= 2;
        HuVecAdd(&MBMasuGet(sTrays[5][2])->coords, &D_8011D3A4_ChillyWaters[i], &coin->coords);
        coin->omObj1->rot.x = D_8011D3E0_ChillyWaters[i].x;
        coin->omObj1->rot.z = D_8011D3E0_ChillyWaters[i].z;
    }
    MB1_BankCoinHide();
}

RECOMP_PATCH void MB1_ObjectSetup(void) {
    Vec sp10;
    SpaceData* space;
    s32 i;

    // (MP2's events make a process for each puff of smoke: more of them than MP3's boards ever have.)
    omInitObjMan(board() > 0 ? 0xE0 : 0xA0, board() > 0 ? 0x70 : 0x28);
    HmfLightColorSet(1, 0xFF, 0xFF, 0xFF);
    HmfLightColorSet(2, 0xC8, 0xC8, 0xC8);
    MBObjectSetup(3, 0x23A, 5, 0);
    { // (Debug Tests' event: the bank has coins from the start)
        s32 lab[20];
        if (mpu_lab_get(lab) && lab[18] != 0 && GwSystem.current_turn <= 1 && GwSystem.bank_coins == 0) GwSystem.bank_coins = 35;
    }
    if (board() > 0) {
        mp2_spaces();
        if (!is_mp1()) MB1_BankCoinCreateAll(); // the coins on the tray painted beside each bank: MP2 has them too (Pirate Land's 0x801066CC)
        MBMasuBlockTblExtSet(sBlockExt);
        MBMasuBlockTblSet(sBlockTbl);
    } else {
        MBMasuBlockTblExtSet(&D_8011D31C_ChillyWaters);
        MBMasuBlockTblSet(D_8011D320_ChillyWaters);
        space = MBMasuGet(0x77);
        MBVecDirGet(&space->coords, &MBMasuGet(0x73)->coords, &sp10);
        MBMasuArrowAngleAdd(MBVecAngleGet(&sp10) + 180.0f);
        space = MBMasuGet(0x7C);
        MBVecDirGet(&space->coords, &MBMasuGet(0x6E)->coords, &sp10);
        MBMasuArrowAngleAdd(MBVecAngleGet(&sp10) + 180.0f);
        space = MBMasuGet(0x8F);
        MBVecDirGet(&space->coords, &MBMasuGet(0x80)->coords, &sp10);
        MBMasuArrowAngleAdd(MBVecAngleGet(&sp10) + 180.0f);
    }
    MBItemHookSet(0, &MB1Ev_Teresa);
    MBItemHookSet(1, board() > 0 && !is_mp1() ? &mp2_lamp : &MB1Ev_ItemMajinLamp);
    MBItemHookSet(9, &MB1Ev_ItemMajinLampStar);
    MBItemHookSet(2, &MB1Ev_ItemWarpBlock);
    MBItemHookSet(3, &MB1Ev_ItemRobBox);
    MBItemHookSet(4, &MB1Ev_KSuitStart);
    MBItemHookSet(5, &MB1Ev_KSuitEnd);
    MBItemHookSet(6, &MB1Ev_ItemKinoko);
    MBItemHookSet(7, &MB1Ev_ItemShake);
    MBItemHookSet(8, &MB1Ev_ItemPhoneMove);
    MBItemHookSet(0xA, &MB1Ev_ItemNKinoko);
    MBItemHookSet(0xB, &MB1Ev_ItemRKinoko);
    MBItemHookSet(0xE, &MB1Ev_ItemShopPhone);
    MBItemHookSet(0xF, &MB1Ev_ItemKoopaPhone);
    MBItemHookSet(0x10, &MB1Ev_ItemStarYoke);
    MBItemHookSet(0x11, &MB1Ev_ItemKeyManUse);
    MBItemHookSet(0x12, &MB1Ev_ItemNullUse);
    MBItemHookSet(0x13, &MB1Ev_ItemExchangeBox);
    MBItemHookSet(0x14, &MB1Ev_ItemGambleCoin);
    MBItemHookSet(0x15, &MB1Ev_ItemAfter5);
    MBItemHookSet(0xC, &MB1Ev_ItemKoopaNKinoko);
    MBItemHookSet(0xD, &MB1Ev_ItemKoopaRKinoko);
    MBComItemDecideHookSet(&MB1_ComItemDecide);

    for (i = 0; i < STAR_POSITIONS_TOTAL; i++) {
        MBMasuStarSet(i, mb1ev_StarGuideMasu[i]);
    }

    if (board() > 0 && !is_mp1()) mpu_vm_fresh2(); // (a new game: the order of the star's places is MP2's own)
    if (GWBoardFlagCheck(0xE) != 0) {
        GWBoardFlagClear(0xE);
        MB1Ev_StarNextPos();
    }

    if (board() > 0) star_of_seven();
    { // Tests (MPU_LAB_DUEL 8, 16, 32): the players start by the first star, the shop or the bank, with coins.
        s32 lab[20];
        if (board() > 0 && mpu_lab_get(lab) && (lab[17] & 56) && GwSystem.current_turn <= 1 && GwSystem.current_star_spawn == 0) {
            s16 star = lab[17] & 16 ? paths()->shops[0][0] : lab[17] & 32 ? (boo_at(-1) >= 0 ? sMp1Boos[boo_at(-1)][1] : paths()->banks[0][0]) : mb1ev_StarMasu[GwSystem.star_spawn_indices[0]];
            start_by(star);
        }
    }
    MB1Ev_StarMasuInit();
    sBabySpace = -1;
    if (board() > 0 && !is_mp1() && mpu_vm_on()) {
        s32 baby = mpu_vm_baby();
        if (baby >= 0 && baby < STAR_POSITIONS_TOTAL && baby != GwSystem.star_spawn_indices[GwSystem.current_star_spawn]) mpu_baby_space(mb1ev_StarMasu[baby]);
    }
    MB1_StarGuideCreateAll();
    if (board() > 0) {
        boo_create();
        if (!is_mp1()) koopa_create(); // (MP1's own setup makes him)
        { // Tests (MPU_LAB_DUEL 1 << 24): everybody under Bowser's reverse curse at the start.
            s32 lab[20], i;
            if (mpu_lab_get(lab) && (lab[17] >> 24 & 1) && GwSystem.current_turn <= 1) {
                for (i = 0; i < 4; i++) MBPlayerGet(i)->rev |= 0x80 | 0x40 | 0x10;
            }
        }
        func_80116AA0_ChillyWaters(); // (what circles a player under a mushroom's or Bowser's curse, back with the board)
        func_800EBDAC_shared_board();
        return;
    }
    MB1_TeresaGuideCreateAll();
    MB1_BankCoinCreateAll();
    func_801088B4_ChillyWaters();
    func_80108B24_ChillyWaters();
    func_80108BA4_ChillyWaters();
    func_80116AA0_ChillyWaters();
    func_800EBDAC_shared_board();
    omAddPrcObj(MB1Ev_SnowmanObjMain, 0x4800, 0, 0);
}

void MBMapScrollExec(s32);
s32 WipeStatGet(void);
s32 mpu_vm_boo_map(void);
// The board for its map alone ("See Map" in a scene of MP1's: ultimate_vm.c vm_see_map), then back.
RECOMP_PATCH void MB1_BoardReload(void) {
    Hu3DCamInit(1);
    MB1_ObjectSetup();
    if (board() > 0 && mpu_vm_board(3)) {
        if (is_mp1()) eternal_stars();
    } else {
        MBStart(1);
    }
    if (board() > 0) WipeCreateIn(0xFF, 0x10);
}
// (what MBStart(1) starts)
RECOMP_PATCH void func_800FF0F8_shared_board_00112D18(void) {
    const s32 boo = mpu_vm_boo_map();
    HuPrcVSleep();
    if (board() == 0 && boo) WipeCreateIn(0xFF, 0x10);
    if (board() > 0 || boo) while (WipeStatGet() != 0) HuPrcVSleep();
    MBMapScrollExec(GwPlayer[GwSystem.current_player_index].pad);
    if (board() > 0 || boo) {
        WipeCreateOut(0xFF, 0x10);
        while (WipeStatGet() != 0) HuPrcVSleep();
    }
    MBExit();
    omOvlReturnEx(1);
    omOvlKill();
    HuPrcVSleep();
}

// The overlay's events (31B510.c's list): 5 is a scene of an MP1 board's own (ultimate_vm.c).
extern s32 D_8011D250_ChillyWaters[];
extern s16 omovlevtno;
RECOMP_PATCH void func_801059A0_ChillyWaters(void) {
    if (omovlevtno == 5) {
        mpu_vm_scene();
        return;
    }
    ovlEventCall(D_8011D250_ChillyWaters, omovlevtno);
}

// The events that were the MP1 program's: its board's own code runs here now, where it has one for the space.
static s32 was_foreign(void* fn) {
    return fn == event_pass || fn == event_land || fn == luigi_round || fn == luigi_door || fn == dk_thwomp || fn == magma_turn || fn == horror_round || fn == bowser_round;
}

s16 mpu_song(s32 game, s16 n);
RECOMP_PATCH void MB1_Create(void) {
    { // (MP2's boards 1-6 and MP1's 7-14 play their own; the second is what everything on a board goes back to)
        static const u8 songs[] = { 8, 9, 11, 10, 12, 13, 8, 9, 10, 11, 12, 13, 14, 15 };
        s16 song = 0x18;
        if (board() > 0 && board() <= 14) song = mpu_song(board() <= 6 ? 2 : 1, songs[board() - 1]);
        HuAudSeqPlay(song);
        D_800CE198_main = song;
    }
    func_800F8D6C_shared_board(0x18);
    Hu3DCamInit(2);
    MB1_ObjectSetup();
    if (board() > 0) {
        mpu_board_log(0, board(), gTotalSpaces);
        {
            static s32 sStartDone = 0;
            s32 c = mpu_board_start_test();
            if (c >= 0 && !sStartDone) {
                s32 k;
                for (k = 0; k < 4; k++) {
                    MBMoveMasuSet(k, c, 0);
                }
            }
            sStartDone = 1;
        }
        MBMasuEventTblAdd(sEvents);
        MBHatenaFuncSet(NULL);
        if (mpu_vm_board(2)) { // its own setup of the board, which starts it
            eternal_stars();
            return;
        }
        MBStart(0);
        return;
    }
    MBMasuEventTblAdd(mb1_CommonEventTbl);
    MBMasuEventTblAdd(mb1_SpecialEventTbl);
    MBHatenaFuncSet(&MB1Ev_SnowmanStart);
    MBMasuEventTblAdd(mb1_TeresaEventTbl);
    MBMasuEventTblAdd(mb1_TurnStatusEventTbl);
    MBStart(0);
}

// MBMasuEventCall (FA250.c) with a check on the space index. MP3 keeps a player's start space in a signed byte (its
// boards start below 128), so the turn-start events (activations 8, 9) asked for MP2's starts as negatives (Space
// Land's 132 as -124, which read a garbage event list and crashed; Western Land's 165 as -91 got lucky). Read as the
// unsigned byte; anything else out of range is logged and has no event.
extern event_list_entry* D_80105278_shared_board_list asm("D_80105278_shared_board");
extern event_list_entry* D_8010527C_shared_board_list asm("D_8010527C_shared_board");
extern event_list_entry* D_80105280_shared_board_list asm("D_80105280_shared_board");
extern event_list_entry* D_80105284_shared_board_list asm("D_80105284_shared_board");
extern s32 D_80105288_shared_board;
void MBMasuCurSet(s16 arg0);

// The space a player is on is a signed byte (GwSystem.current_space_index): MP3's boards have under 128 spaces, MP2's
// up to 182, so 128 and up read back negative (Western Land's star space 135 failed MB1Ev_StarCheck, its bank 138
// was never found, the turn-start events asked for -124). Read it unsigned; -1..-5 stay (no space, MP3's own lists).
RECOMP_PATCH s16 MBMasuCurGet(void) {
    s16 v = GwSystem.current_space_index;
    return (v >= -5 && v <= -1) ? v : (s16)(v & 0xFF);
}

// A locked gate on the way: MP2's own code asks for the Skeleton Key there, and without one goes past (a plain junction's
// arrows let everybody through).
static s32 locked_gate(s16 space, void* fn) {
    static const u8 gates[6][2] = { { 169, 170 }, { 119, 121 }, { 3, 20 }, { 1, 4 }, { 107, 110 }, { 132, 148 } };
    return fn == mp2_junction && board() >= 1 && board() <= 6 && (space == gates[board() - 1][0] || space == gates[board() - 1][1]);
}


// ---------------------------------------------------------------------------------------------------------------------
// Walking backwards (Reverse Mushroom, Bowser's reverse curse) on MP1's and MP2's boards. Neither game has it, so their
// paths only say how to go on: at the start of a path the walk went on below its first place, for ever (a player stuck
// at a crossroad, the save with a place no path has, and what is written by such a place's space anywhere in memory).
// The ways back are what leads to a place: the place before it on its path, and the ends and crossroads that go on
// there. MP3's boards let a player who walks backwards choose at a crossroad among all ways but the one he came from:
// here too, where the crossroad is a plain one (a gate, a toll, a Thwomp is only walked past, back).

typedef struct {
    s16 link, idx; // where to go on
    s16 at;        // its space (the arrow points there)
    s16 ahead;     // a crossroad's own way: he walks on forwards
} BackWay;
#define MAX_WAYS 5
static BackWay sWays[MAX_WAYS];
static s16 sWayCount;

static s16 path_at(s16 link, s16 idx) {
    if (link < 0 || link >= D_80105212_shared_board || idx < 0 || idx >= D_80105218_shared_board[link].chainIndicies) return -1;
    return D_80105218_shared_board[link].spaces[idx];
}
static s32 way_add(BackWay* w, s32 n, s16 link, s16 idx, s16 here_, s16 from, s16 ahead) {
    s16 at = path_at(link, idx);
    s32 i;
    if (at < 0 || at == here_ || at == from || n >= MAX_WAYS - 1) return n;
    for (i = 0; i < n; i++) if (w[i].at == at) return n;
    w[n].link = link;
    w[n].idx = idx;
    w[n].at = at;
    w[n].ahead = ahead;
    return n + 1;
}
// The path that ends in a space (only: that one, if not -1).
static s32 way_add_end(BackWay* w, s32 n, s16 space, s16 only, s16 here_, s16 from) {
    s16 l, last;
    for (l = 0; l < D_80105212_shared_board; l++) {
        last = D_80105218_shared_board[l].chainIndicies - 1;
        if ((only < 0 || only == l) && path_at(l, last) == space) return way_add(w, n, l, last, here_, from, 0);
    }
    return n;
}
// Wario's Battle Canyon: each island's path is a ring that ends in its cannon, which stands beside the first space. So who
// walks backwards off that comes to the cannon; it fires, and he goes on backwards from where he lands (the user's rule).
static s32 is_cannon(s16 space) {
    static const u8 cannons[5] = { 101, 90, 107, 103, 94 };
    s32 i;
    if (board() != MP1_WARIO) return 0;
    for (i = 0; i < 5; i++) if (cannons[i] == space) return 1;
    return 0;
}
static s32 back_ways(s16 link, s16 idx, s16 from, BackWay* w) {
    const s16 (*e)[4] = paths()->ends;
    const Mp2Junction* j;
    s16 at = path_at(link, idx), l, i;
    s32 n = 0, k;
    if (board() == MP1_WARIO && link >= 4 && link <= 7) { // (short paths over pieces of the rings: the ring's own places)
        static const s8 ring[4] = { 2, 3, 8, 1 }, first[4] = { 1, 16, 15, 12 };
        idx = first[link - 4] + (link == 7 ? -idx : idx);
        link = ring[link - 4];
    }
    n = way_add(w, n, link, idx - 1, at, from, 0);
    if (idx == 0 && is_cannon(path_at(link, D_80105218_shared_board[link].chainIndicies - 1))) {
        n = way_add(w, n, link, D_80105218_shared_board[link].chainIndicies - 1, at, from, 0);
    }
    for (l = 103; idx == 0 && board() == MP1_LUIGI && l <= 111; l++) { // (Luigi's gates, as they are now)
        if (luigi_way(l) == link) n = way_add_end(w, n, l, -1, at, from);
    }
    for (; (*e)[0] >= 0; e++) {
        if (luigi_way((*e)[0]) != -2) continue;
        if (is_cannon((*e)[0])) continue; // (it shoots him somewhere else)
        if ((*e)[0] == TOWER_TOP && board() == MP1_MARIO) continue; // (thrown down from there to the start: no way back up)
        if ((*e)[1] == link && (*e)[2] == idx) n = way_add_end(w, n, (*e)[0], (*e)[3], at, from);
    }
    for (j = paths()->juncs; j->space >= 0; j++) {
        if (luigi_way(j->space) >= 0) continue;
        for (k = 0; k < j->n; k++) {
            if (j->chain[k] == link && j->idx[k] == idx) n = way_add_end(w, n, j->space, -1, at, from);
        }
    }
    for (l = 0; n == 0 && idx == 0 && l < D_80105212_shared_board; l++) { // the space is on another path too
        for (i = 1; l != link && i < D_80105218_shared_board[l].chainIndicies; i++) {
            if (path_at(l, i) == at) n = way_add(w, n, l, i - 1, at, from, 0);
        }
    }
    return n;
}
// A way back that only leads to where no path comes from (the start line) is none.
static s32 way_leads(BackWay way, s16 from) {
    BackWay next[MAX_WAYS];
    s32 i, n;
    for (i = 0; i < 64; i++) {
        n = back_ways(way.link, way.idx, from, next);
        if (n != 1) return n > 1;
        from = way.at;
        way = next[0];
    }
    return 1;
}
static const Mp2Junction* crossroad(s16 space) {
    const Mp2Junction* j = paths()->juncs;
    if (luigi_way(space) >= 0) return NULL; // (shut on both sides)
    for (; j->space >= 0; j++) if (j->space == space) return j;
    return NULL;
}
static s32 path_only(s16 space) { // a path's end or a crossroad: what is there only sends players on
    const s16 (*e)[4] = paths()->ends;
    s32 i;
    for (; (*e)[0] >= 0; e++) if ((*e)[0] == space) return 1;
    if (luigi_way(space) != -2) return 1;
    for (i = 0; board() == MP1_DK && i < 6; i++) if (sThwomps[i] == space) return 1;
    return crossroad(space) != NULL;
}
static void back_take(s32 k) {
    GW_PLAYER* p = MBPlayerGet(GwSystem.current_player_index);
    p->nlink = sWays[k].link;
    p->nidx = sWays[k].idx;
    if (sWays[k].ahead) p->rev &= ~1;
    mpu_board_log(30, sWays[k].at, sWays[k].ahead);
}
static void back_choose(void) { // as mp2_junction
    s16 arrows[MAX_WAYS + 1];
    UnkEA790Struct* win;
    s32 sel, i, n;
    for (i = 0; i < sWayCount; i++) arrows[i] = sWays[i].at;
    arrows[sWayCount] = -1;
    MBPlayerMotionSet(-1, -1, 2);
    HuPrcVSleep();
    MB1_BranchHelpStart();
    win = func_800D76A0_shared_board(GwSystem.current_player_index, arrows);
    func_800D742C_shared_board(win, GwSystem.current_player_index, 0);
    if (MBPlayerComCheck(-1)) {
        n = rand8() % sWayCount;
        for (i = 0; i < n; i++) func_800D7250_shared_board(win, -2);
        func_800D7250_shared_board(win, -4);
    }
    sel = func_800D7518_shared_board(win);
    func_800D6CA0_shared_board(win);
    MB1_BranchHelpEnd();
    back_take(sel < 0 || sel >= sWayCount ? 0 : sel);
    omDelPrcObj(NULL);
}
// A pipe, a warp or a cannon walked into from its far end: the way back is a path's end with an event, much farther off
// than a step. Nobody walks there across the map: he sinks in where he stands and comes out at the other end.
static s32 far_off(s16 a, s16 b) {
    f32 all = 0.0f;
    s32 l, i, n = 0;
    for (l = 0; l < D_80105212_shared_board; l++) {
        for (i = 1; i < D_80105218_shared_board[l].chainIndicies; i++, n++) {
            all += dist2(MBMasuGet(path_at(l, i - 1)), MBMasuGet(path_at(l, i)));
        }
    }
    return n > 0 && dist2(MBMasuGet(a), MBMasuGet(b)) > 4.0f * all / n;
}
static void back_size(Object* o, s32 out) {
    s32 i;
    for (i = 0; i <= 12; i++) {
        f32 v = (out ? i : 12 - i) / 12.0f;
        if (v < 0.02f) v = 0.02f;
        HuVecCopyXYZ(&o->scale, v, v, v);
        HuPrcVSleep();
    }
}
static void back_through(s16 link, s16 idx) {
    s32 who = GwSystem.current_player_index;
    GW_PLAYER* p = MBPlayerGet(who);
    s16 from_link = p->clink, from_idx = p->cidx;
    u8 rev = p->rev, stat = p->stat;
    mpu_board_log(34, path_at(from_link, from_idx), path_at(link, idx));
    p->stat |= 4; // (or his size is put right each frame)
    MBPlayerMotionSet(-1, -1, 2);
    func_8004ACE0_main(0x3A, who);
    back_size(p->player_obj, 0);
    MBMoveMasuSet(who, link, idx);
    MBPlayerPosFixSet(who, 1);
    MBMasuCurSet(path_at(link, idx));
    p->blink = from_link;
    p->bidx = from_idx;
    p->rev = rev;
    HuPrcSleep(12); // (the camera comes along)
    back_size(p->player_obj, 1);
    HuVecCopyXYZ(&p->player_obj->scale, 1.0f, 1.0f, 1.0f);
    p->stat = stat;
}
// MP2's locked gates: a crossroad whose first way is behind the gate. From behind, who has no key turns round there; who has
// one is asked, and then chooses at the crossroad which way to go on. From the crossroad the gate is one of his ways if he
// has a key.
s32 mpu_vm_door(s16 gate, s32 what);
void func_800ED20C_shared_board(s16, s32, s16); // a player turns to a space
static s16 sDoorOpen = -1; // the gate he is walking through
static s16 sDoorAt, sDoorTo; // for door_ask
static s32 sDoorHow, sDoorOpened;
static void door_ask(void) {
    MBPlayerMotionSet(-1, -1, 2);
    func_800ED20C_shared_board(-1, 8, sDoorTo);
    HuPrcSleep(8);
    sDoorOpened = mpu_vm_door(sDoorAt, sDoorHow);
    omDelPrcObj(NULL);
    while (1) HuPrcVSleep();
}
static s32 door_open(s16 gate, s16 to, s32 how) {
    sDoorAt = gate;
    sDoorTo = to;
    sDoorHow = how;
    sDoorOpened = 0;
    HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj(door_ask, 0x4800, 0, 0));
    HuPrcChildWait();
    if (sDoorOpened) sDoorOpen = gate;
    mpu_board_log(35, gate, sDoorOpened);
    return sDoorOpened;
}
static void door_close(void) { // he is through
    if (sDoorOpen >= 0) mpu_vm_door(sDoorOpen, 3);
    sDoorOpen = -1;
}
static void onward(GW_PLAYER* p) { // the way on forwards from where he stands; at a path's end, on the one it goes on in
    const s16 (*e)[4] = paths()->ends;
    s16 at = path_at(p->clink, p->cidx);
    p->nlink = p->clink;
    p->nidx = p->cidx + 1;
    if (path_at(p->nlink, p->nidx) >= 0) return;
    for (; (*e)[0] >= 0; e++) {
        if ((*e)[0] != at || ((*e)[3] >= 0 && (*e)[3] != p->clink)) continue;
        p->nlink = (*e)[1];
        p->nidx = (*e)[2];
        return;
    }
}
static void turn_round(GW_PLAYER* p, s16 at, s16 from) {
    p->rev &= ~1;
    p->nlink = p->blink;
    p->nidx = p->bidx;
    if (from < 0 || from == at || (from == TOWER_TOP && board() == MP1_MARIO)) onward(p);
    mpu_board_log(31, at, from);
}
// The Whomps: each stands on one of a crossroad's two ways, the one its word says. Nobody walks through one: who comes to it
// from behind turns round, and from the crossroad its way is none of his. DK's has three (0 on the first arrow's way, but the
// third's on the second's), Horror Land too (by day and by night; its own arrows are the other way round at 4 and 9).
static s16 whomp_way(s16 gate) { // the space he bars the way to, -1 none
    static const struct { s8 board, word, turned; s16 gate; } at[6] = {
        { MP1_DK, 0, 0, 116 }, { MP1_DK, 1, 0, 126 }, { MP1_DK, 2, 1, 133 }, { 3, 2, 1, 4 }, { 3, 3, 0, 16 }, { 3, 4, 1, 9 },
    };
    const Mp2Junction* j = paths()->juncs;
    s32 i, word;
    for (i = 0; i < 6 && (at[i].board != board() || at[i].gate != gate); i++) {}
    if (i == 6 || (!is_mp1() && !mpu_vm_on())) return -1;
    word = is_mp1() ? (mpu_vm_on() ? mpu_vm_word1(at[i].word) : sWords[at[i].word]) : mpu_vm_word2(at[i].word);
    for (; j->space >= 0; j++) if (j->space == gate) return j->arrows[(word != 0) ^ at[i].turned];
    return -1;
}
static s16 sWhomp;
static void whomp_met(void) {
    MBPlayerMotionSet(-1, -1, 2);
    func_800ED20C_shared_board(-1, 8, sWhomp);
    HuPrcSleep(15);
    omDelPrcObj(NULL);
    while (1) HuPrcVSleep();
}
// Where a player walking backwards goes next from where he stands.
static void back_next_from(s32 again);
static void back_next(void) { back_next_from(0); }
static void back_next_from(s32 again) {
    GW_PLAYER* p = MBPlayerGet(GwSystem.current_player_index);
    s16 at = path_at(p->clink, p->cidx), from = path_at(p->blink, p->bidx);
    const Mp2Junction* j = crossroad(at);
    s32 i, n = back_ways(p->clink, p->cidx, from, sWays), m = 0;
    for (i = 0; i < n; i++) if (way_leads(sWays[i], at)) sWays[m++] = sWays[i];
    if (m) n = m;
    if (j != NULL && !has_event(at, 1) && !locked_gate(at, mp2_junction)) {
        const s16 barred = whomp_way(at);
        for (i = 0; i < j->n; i++) if (j->arrows[i] != barred) n = way_add(sWays, n, j->chain[i], j->idx[i], at, from, 1);
    }
    if (j != NULL && locked_gate(at, mp2_junction)) {
        for (i = 0; i < j->n; i++) {
            if (i == 0 && (from == j->arrows[0] || !mpu_vm_door(at, 0))) continue;
            n = way_add(sWays, n, j->chain[i], j->idx[i], at, from, 1);
        }
    }
    sWayCount = n;
    if (n == 0) { // no way back: round, and on forwards
        turn_round(p, at, from);
        return;
    } else if (n == 1) {
        back_take(0);
    } else {
        HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj(back_choose, 0x4800, 0, 0));
        HuPrcChildWait();
    }
    if (j != NULL && locked_gate(at, mp2_junction) && path_at(p->nlink, p->nidx) == j->arrows[0]) {
        if (!door_open(at, j->arrows[0], 2)) turn_round(p, at, from);
        return;
    }
    if ((p->rev & 1) && again < 4) {
        s16 to = path_at(p->nlink, p->nidx);
        j = crossroad(to);
        if (j != NULL && whomp_way(to) == at) {
            mpu_board_log(38, to, at);
            sWhomp = to;
            HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj(whomp_met, 0x4800, 0, 0));
            HuPrcChildWait();
            turn_round(p, at, from);
            return;
        }
        if (j != NULL && locked_gate(to, mp2_junction) && at == j->arrows[0]) {
            if (!mpu_vm_door(to, 0) || !door_open(to, to, 1)) turn_round(p, at, from);
            return;
        }
        if (to >= 0 && has_event(to, 1) && far_off(at, to)) {
            back_through(p->nlink, p->nidx);
            back_next_from(again + 1);
        }
    }
}
static void cannon_landed(GW_PLAYER* p) { // shot there by a cannon he walked into backwards: on, backwards
    p->rev |= 1;
    p->blink = p->clink;
    p->bidx = p->cidx + 1;
    back_next();
    mpu_board_log(55, path_at(p->clink, p->cidx), path_at(p->nlink, p->nidx));
}
// A player at a place no path has (a party saved after such a walk): the nearest real space of that path.
static void place_mend(GW_PLAYER* p) {
    s16 i, n, low = p->cidx < 0;
    if (path_at(p->clink, p->cidx) >= 0) return;
    if (p->clink < 0 || p->clink >= D_80105212_shared_board) p->clink = 0;
    n = D_80105218_shared_board[p->clink].chainIndicies;
    for (i = low ? 0 : n - 1; i >= 0 && i < n; i += low ? 1 : -1) {
        if (MBMasuGet(path_at(p->clink, i))->space_type != 3) break;
    }
    if (i < 0 || i >= n) i = 0;
    mpu_board_log(32, p->clink * 1000 + (p->cidx & 0xFF), i);
    p->cidx = i;
    p->nlink = p->blink = p->clink;
    p->nidx = i + 1;
    p->bidx = i - 1;
    p->rev &= ~1;
}
void mpu_places_mend(void) {
    s32 i;
    for (i = 0; board() > 0 && D_80105218_shared_board != NULL && i < 4; i++) place_mend(&GwPlayer[i]);
}

static s32 masu_event_call(s16 arg0, s16 arg1);
void mpu_vm_toll_over(void); // ultimate_vm.c
// Who sells there is met as the star's seller is (MB1Ev_StarMasu), to the last word but one.
extern s16 mbDlgWinId, mbCameraBtnF, mbItemBtnF;
s32 func_800DBEC0_shared_board(s32);
void func_800DB884_shared_board(s32);
Process* MBCameraZoomMotStart(f32);
s32 func_800EDC40_shared_board(void);
void MBMapScrollExec(s32);
void func_8005FE54_main(s16, s16);
void func_8005B63C_main(s16, s32, s32);
void func_8005F698_main(s16, s16, s16, s16, u8);
void func_8005F744_main(s16, s16, s16, s16);
s32 func_8005E1D8_main(s16, s16, s32);
void omPrcSetStatBit(Process*, s32);
void omPrcResetStatBit(Process*, s32);
#define SPEAKER_STAR 0x16
#define MODEL_BABY_BOWSER 0x39
static void zoom_to(f32 z) {
    HuPrcChildLink(HuPrcCurrentGet(), MBCameraZoomMotStart(z));
    HuPrcChildWait();
}
static s32 fake_choice(void) { // 0 yes, 1 no, 2 the map; a computer says yes, as it does to the star
    s32 me = GwSystem.current_player_index, pad = GwPlayer[me].pad;
    s16 keys[4] = { 0, 0, 0, 0 };
    if (GwPlayer[me].stat & 1) {
        func_8005B63C_main(mbDlgWinId, 2, 2);
        keys[pad] = -0x8000;
        func_8005F698_main(keys[0], keys[1], keys[2], keys[3], func_800EDC40_shared_board());
    } else {
        func_8005FE54_main(mbDlgWinId, 1 << pad);
        keys[pad] = -1;
        func_8005F744_main(keys[0], keys[1], keys[2], keys[3]);
    }
    return func_8005E1D8_main(mbDlgWinId, 0, 1);
}
static void fake_event(void) {
    s32 me = GwSystem.current_player_index, sel, i;
    GW_PLAYER* p = &GwPlayer[me];
    mpu_board_log(46, me, sFakeGuide);
    func_800DBEC0_shared_board(me);
    MBPlayerMotionSet(-1, -1, 2);
    func_800ED20C_shared_board(-1, 8, sFakeGuide);
    mpu_board_log(46, me, -1);
    zoom_to(1.6f);
    HuAudFXPlay(0x159);
    if (p->itemTurn != 0) {
        MBDlgWinInsertCreate(SPEAKER_STAR, 0x4805, mbCharNameMesTbl[p->chr], 0, 0, 0, 0);
        func_800EC9DC_shared_board();
        MBDlgWinClose();
        MBDlgWinKill();
    }
    if (p->star >= 99 || p->coin < 20) {
        MBDlgWinExec(SPEAKER_STAR, p->star >= 99 ? 0x4804 : 0x4801);
        sel = 1;
    } else {
        do {
            MBDlgWinInsertCreate(SPEAKER_STAR, 0x4800, mbCharNameMesTbl[p->chr], 0, 0, 0, 0);
            sel = fake_choice();
            MBDlgWinClose();
            MBDlgWinKill();
            if (sel == 2) {
                mbCameraBtnF = 1;
                mbItemBtnF = 0;
                omPrcSetStatBit(HuPrcCurrentGet(), 0x80);
                MBMapScrollExec(p->pad);
                omPrcResetStatBit(HuPrcCurrentGet(), 0x80);
                mbCameraBtnF = 0;
                mbItemBtnF = 1;
            }
        } while (sel == 2);
        if (sel != 0) MBDlgWinExec(SPEAKER_STAR, 0x4803);
    }
    mpu_board_log(43, sel, p->coin);
    if (sel == 0) {
        Vec at = sFakeObj->coords;
        Object* baby;
        MBCoinChangeCreate(me, -20);
        MBCoinTakeCreate(me, -20);
        HuPrcSleep(30);
        MBDlgWinExec(SPEAKER_STAR, 0x4802);
        HuAudFXPlay(0x143);
        for (i = 0; i < 16; i++) { // round he goes ...
            sFakeObj->scale.x = sFakeObj->scale.y = sFakeObj->scale.z = 0.6f * (16 - i) / 16.0f;
            HuPrcVSleep();
        }
        MBModelDispOff(sFakeObj);
        baby = MBModelCreate(MODEL_BABY_BOWSER, NULL);
        baby->coords = at;
        MBMotionSet(baby, -1, 2);
        for (i = 1; i <= 12; i++) { // ... and it is Baby Bowser
            baby->scale.x = baby->scale.y = baby->scale.z = i / 12.0f;
            HuPrcVSleep();
        }
        HuPrcSleep(10);
        bowser_says(SPEAKER_BABY, "\x0b\x1a\x1a\x1a\x1aWah hah hah\xc2 Fooled you\xc2\n\x1a\x1a\x1a\x1aThere\\s no \x07Star\x19 here\x82 but\n\x1a\x1a\x1a\x1athanks for the \x03" "20 Coins\xc2\x19\xff", 0, 0);
        for (i = 12; i >= 0; i--) {
            baby->scale.x = baby->scale.y = baby->scale.z = i / 12.0f;
            HuPrcVSleep();
        }
        MBModelKill(baby);
        sFakeType = 1;
    }
    func_800DB884_shared_board(me);
    zoom_to(1.3f);
    omDelPrcObj(NULL);
    while (1) HuPrcVSleep();
}
// Baby Bowser's black star, MP2's words and rules: five coins of who comes by, or all there are; now and then he gives
// five by mistake, the likelier the further back they are; and Bowser (the suit) gets what he has taken, or twenty.
static void dark_event(void) {
    static const u8 odds[4] = { 2, 5, 15, 20 };
    static char number[8];
    s32 me = GwSystem.current_player_index, n = 0, rank = 0, k;
    GW_PLAYER* p = &GwPlayer[me];
    func_800DBEC0_shared_board(me);
    MBPlayerMotionSet(-1, -1, 2);
    func_800ED20C_shared_board(-1, 8, paths()->stars[sDarkAt][1]);
    zoom_to(1.6f);
    HuAudFXPlay(0x143);
    for (k = 0; k < 4; k++) rank += GwPlayer[k].star > p->star || (GwPlayer[k].star == p->star && GwPlayer[k].coin > p->coin);
    if (p->itemTurn != 0) {
        bowser_says(SPEAKER_BABY, "\x0b\x1a\x1a\x1a\x1a\x04\x0f" "Buh\x82 buh\x82 Bowser\xc2\x16\x19\n\x1a\x1a\x1a\x1aI was hoping to see you\xc2\xff", 0, 0);
        n = sDarkTaken > 0 ? sDarkTaken : 20;
        bank_number(number, n);
        bowser_says(SPEAKER_BABY, sDarkTaken > 0 ? "\x0b\x1a\x1a\x1a\x1aI stole these \x06\x0f\x11 Coins\x16\x19\n\x1a\x1a\x1a\x1a" "for you\xc2\n\x1a\x1a\x1a\x1aIt isn\\t much\x82 but here you go\xc2\xff"
                                                 : "\x0b\x1a\x1a\x1a\x1aIt isn\\t much\x82\n\x1a\x1a\x1a\x1a" "but here are \x06\x11 Coins\xc2\x19\xff", (s32)number, 0);
    } else if (p->coin <= 0) {
        bowser_says(SPEAKER_BABY, "\x0b\x1a\x1a\x1a\x1aI\\m here to cause trouble\n\x1a\x1a\x1a\x1aon behalf of Bowser\xc2\n\x1a\x1a\x1a\x1aGimme \x03\x0f" "5 Coins\xc2\x16\x19\xff", 0, 0);
        bowser_says(SPEAKER_BABY, "\x0b\x1a\x1a\x1a\x1a" "Erm\x85\x85\x85\n\x1a\x1a\x1a\x1aYou don\\t have any \x0f" "Coins\xc2\x16\n\x1a\x1a\x1a\x1aTch\xc2 You ruined my fun\xc2\xff", 0, 0);
    } else {
        s32 kind = rand8() * 100 / 256 < odds[rank];
        bowser_says(SPEAKER_BABY, "\x0b\x1a\x1a\x1a\x1aI\\m here to cause trouble\n\x1a\x1a\x1a\x1aon behalf of Bowser\x85\xff", 0, 0);
        n = kind ? 5 : p->coin >= 5 ? -5 : -p->coin;
        bank_number(number, -n);
        bowser_says(SPEAKER_BABY, kind ? "\x0b\x1a\x1a\x1a\x1aNow then\x82\n\x1a\x1a\x1a\x1ahere are \x06\x0f" "5 Coins\xc2\x16\x19\n\x1a\x1a\x1a\x1aI\\m so nice\xc2 Heh\x82 heh\x82 HEH\xc2\xff"
                        : n == -5 ? "\x0b\x1a\x1a\x1a\x1aNow then\x82\n\x1a\x1a\x1a\x1agimme \x03\x0f" "5 Coins\xc2\x16\x19\n\x1a\x1a\x1a\x1aSo nice of you\xc2 Heh\x82 heh\x82 HEH\xc2\xff"
                        : n == -1 ? "\x0b\x1a\x1a\x1a\x1aNow then\x82\n\x1a\x1a\x1a\x1agimme \x03\x0f" "1 Coin\xc2\x16\x19\n\x1a\x1a\x1a\x1aYou\\re so nice\xc2 Heh\x82 heh\x82 HEH\xc2\xff"
                        : "\x0b\x1a\x1a\x1a\x1aNow then\x82\n\x1a\x1a\x1a\x1agimme \x03\x0f\x11 Coins\xc2\x16\x19\n\x1a\x1a\x1a\x1aYou\\re so nice\xc2 Heh\x82 heh\x82 HEH\xc2\xff", (s32)number, 0);
        if (kind) bowser_says(SPEAKER_BABY, "\x0b\x1a\x1a\x1a\x1aHeyyy\xc2 Wait a sec\x85\x85\x85\n\x1a\x1a\x1a\x1aThat\\s not right\xc2\xc3\xc2\n\x1a\x1a\x1a\x1a\x0fHey\xc2 Don\\t tell anyone\x82 OK\xc3\x16\xff", 0, 0);
        if (n < 0) sDarkTaken -= n;
    }
    mpu_board_log(48, me, n);
    if (n != 0) {
        MBCoinChangeCreate(me, n);
        MBCoinTakeCreate(me, n);
        HuPrcSleep(30);
    }
    func_800DB884_shared_board(me);
    zoom_to(1.3f);
    omDelPrcObj(NULL);
    while (1) HuPrcVSleep();
}
// The star was bought: it goes on, and nobody stands anywhere else. (func_800EDA58's body otherwise.)
s16 func_800F8858_shared_board(void);
void MBOvlCall(s32, s16, u16);
void func_800FF7C4_shared_board(s32, s16, s16);
RECOMP_PATCH s32 func_800EDA58_shared_board(void) {
    sFakeSpace = -1;
    if (mpu_dark_on()) { // Baby Bowser goes where it was
        sDarkAt = GwSystem.star_spawn_indices[GwSystem.current_star_spawn];
        sDarkWaits = 1;
    }
    GWBoardFlagSet(GwSystem.unk_0E);
    GWBoardFlagSet(0xE);
    if (func_800F8858_shared_board() == 1) {
        if (GWBoardFlagCheck(3) != 0) {
            MBOvlCall(-2, 4, 0x192);
            return 1;
        }
    } else if (GWBoardFlagCheck(3) != 0) {
        func_800FF7C4_shared_board(-2, 4, 2);
        return 1;
    }
    return 0;
}

// The Magic Lamp on Mario's Rainbow Castle: MP3 goes straight on to the dice after its star, and what comes after one there (the
// tower turns and throws the player down to the start) never came: they stayed on the tower, whose path leads nowhere. It
// comes before the dice now. (The dice's help lines are made next, func_800FC7C8 as it is.)
s32 mpu_vm_event_open(void);
extern void* D_80101E60_shared_board;
extern void* D_80101E64_shared_board;
extern void* D_80101E68_shared_board;
extern void* D_80101E6C_shared_board;
static void lamp_after_star(void) {
    GW_PLAYER* p;
    if (*(s32*)0x800D1240 != 0xA || board() != MP1_MARIO || GwSystem.current_player_index >= 4 || mpu_vm_event_open() != TOWER_TOP) return;
    p = MBPlayerGet(GwSystem.current_player_index); // (at the top or, as the lamp puts them, right before it)
    MBMasuEventCall(TOWER_TOP, 2);
    MBMasuCurSet(path_at(p->clink, p->cidx));
}
RECOMP_PATCH void func_800FC7C8_shared_board(void) {
    s32 y = 0xA0;
    if (board() == MP1_YOSHI) { // (a lamp takes whose turn it is to where Toad is)
        s16 star, guide;
        own_star_place(&star, &guide);
        if (star != mb1ev_StarMasu[0]) own_star_now();
    }
    lamp_after_star();
    if (D_80101E60_shared_board == NULL) D_80101E60_shared_board = func_800E210C_shared_board(2, y, 1);
    if (D_80101E64_shared_board == NULL && !(GwSystem.cur_player_used_item & 1)) {
        y += 14;
        D_80101E64_shared_board = func_800E210C_shared_board(0xD, y, 1);
    }
    if (D_80101E68_shared_board == NULL) {
        y += 14;
        D_80101E68_shared_board = func_800E210C_shared_board(3, y, 1);
    }
    if (D_80101E6C_shared_board == NULL) {
        y += 14;
        D_80101E6C_shared_board = func_800E210C_shared_board(0xB, y, 1);
    }
}

// (what MP3's boards have in their lists for the start of a turn, mb1_TurnStatusEventTbl: the word that one is under a
// mushroom's or Bowser's curse, slow dice or backwards, and the end of what circles him)
void MB1Ev_NKinokoTurnStart(void);
void MB1Ev_RKinokoTurnStart(void);
void mpu_lamp_song_end(s32 over); // ultimate_title.c
void mpu_lamp_song_declined(void);
#define LAMP_ASKS (*(s8*)0x800A12D0) // (the Magic Lamp's star: MB1Ev_ItemMajinLampStar)
void mpu_dice_turn_start(void); // ultimate_dice.c: MP1's dice blocks (Fase 2g)
s16 mpu_dice_after(void);
RECOMP_PATCH s32 MBMasuEventCall(s16 arg0, s16 arg1) {
    GW_PLAYER* p;
    s8 link, idx;
    s32 ret;
    if (arg0 == -5 && arg1 == 7 && GwSystem.current_player_index < 4) mpu_dice_turn_start(); // a turn starts: its roll may be an MP1 block
    if (arg1 == 1 && LAMP_ASKS == 1) {
        s32 lab[20];
        if (mpu_lab_get(lab) && (lab[17] >> 29 & 1)) GwPlayer[GwSystem.current_player_index].coin = 5; // (tests: too few for the star)
        LAMP_ASKS = 2;
        ret = MBMasuEventCall(arg0, arg1);
        mpu_lamp_song_declined();
        return ret;
    }
    if (arg1 == 3) sHappened = arg0 >= 0 && arg0 < gTotalSpaces && MBMasuGet(arg0)->space_type == 4;
    if (arg1 == 3 && sHappened && GwSystem.current_player_index < 4) mpu_board_log(54, GwSystem.current_player_index * 1000 + arg0, GwPlayer[GwSystem.current_player_index].stats.prize.hatenaPrize);
    if (arg0 == -5 && arg1 == 7 && mpu_dark_on() && GwSystem.current_player_index < 4) bomb_told(); // a turn starts
    if (arg0 == -3 && arg1 == 7 && mpu_dark_on()) { // a round over
        bomb_round();
        bowser_act();
    }
    if (arg1 == 1 && arg0 >= 0 && arg0 == sDarkSpace && sDarkObj != NULL && mpu_dark_on() && GwSystem.current_player_index < 4) {
        s16 was = MBMasuCurGet();
        MBMasuCurSet(arg0);
        HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj(dark_event, 0x4800, 0, 0));
        HuPrcChildWait();
        MBMasuCurSet(was);
        return 0;
    }
    if (arg1 == 1 && board() == 0) mpu_board_log(45, arg0, sFakeSpace * 10 + (sFakeObj != NULL));
    if (board() == 0 && arg1 == 1 && arg0 >= 0 && arg0 == sFakeSpace && sFakeObj != NULL && GwSystem.current_player_index < 4) {
        s16 was = MBMasuCurGet();
        MBMasuCurSet(arg0);
        sFakeType = 0;
        HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj(fake_event, 0x4800, 0, 0));
        HuPrcChildWait();
        MBMasuCurSet(was);
        if (sFakeType) { // he is gone, and it is a space like the others
            sFakeSpace = -1;
            MBMasuTypeSet(arg0, 1);
            func_800EBDAC_shared_board();
        }
        return 0;
    }
    { // tests (MPU_LAB_DUEL 1024): everybody walks backwards, always
        s32 lab[20];
        if (arg0 == -5 && arg1 == 7 && mpu_lab_get(lab) && (lab[17] >> 16 & 31) && GwSystem.current_player_index < 4) { // (<< 16: this item + 1, every turn)
            const s32 asked = (lab[17] >> 16 & 31) - 1, item = asked >= 19 ? 12 : asked; // (19, 20: only the next one or two have it)
            s32 k;
            if (asked < 19) GwPlayer[GwSystem.current_player_index].itemNo[0] = item;
            for (k = 0; item == 12 && k < 4; k++) { // (Boo Repellant: whoever Boo is sent to has one, and every other turn he can go for a star)
                GwPlayer[k].itemNo[0] = asked < 19 || (k - GwSystem.current_player_index - 1 & 3) < asked - 18 ? item : -1;
                if (GwPlayer[k].coin < 10) GwPlayer[k].coin = 10;
                if (GwSystem.current_turn % 2 == 0 && GwPlayer[k].star < 1) GwPlayer[k].star = 1;
                if (GwSystem.current_turn % 2 == 0 && k == GwSystem.current_player_index && GwPlayer[k].coin < 60) GwPlayer[k].coin = 60;
            }
        }
        if (arg0 == -5 && arg1 == 7 && mpu_lab_get(lab) && (lab[17] >> 28 & 1)) GwSystem.forceShopHost = 2; // (Baby Bowser has the shops)
        if (arg0 == -5 && arg1 == 7 && board() > 0 && mpu_lab_get(lab) && (lab[17] & 1024) && GwSystem.current_player_index < 4) {
            s16 l, i, t;
            for (t = 0; t < 50; t++) { // (from anywhere)
                l = rand8() % D_80105212_shared_board;
                i = rand8() % D_80105218_shared_board[l].chainIndicies;
                if (MBMasuGet(path_at(l, i))->space_type != 3) break;
            }
            if (lab[17] & 2048) { // (or from behind a locked gate, in turns; the first two players have keys)
                static s32 turn;
                s32 want = (turn++ >> 1) & 1, g, seen = 0;
                if (whomp_way(board() == 3 ? 4 : 116) >= 0 && (board() != 3 || (turn & 1))) { // (behind a Whomp, in turns; Horror Land has both)
                    static const s16 gates[2][3] = { { 116, 126, 133 }, { 4, 16, 9 } };
                    static s32 next;
                    const Mp2Junction* j = crossroad(gates[board() == 3][next++ % 3]);
                    const s32 k = whomp_way(j->space) == j->arrows[1];
                    l = j->chain[k];
                    i = j->idx[k] + 1;
                    want = -1;
                }
                for (g = 0; g < gTotalSpaces; g++) {
                    const Mp2Junction* j = crossroad(g);
                    if (j == NULL || !locked_gate(g, mp2_junction) || seen++ != want) continue;
                    l = j->chain[0];
                    for (i = j->idx[0]; i < D_80105218_shared_board[l].chainIndicies - 1 && MBMasuGet(path_at(l, i))->space_type == 3; i++) {}
                }
                GwPlayer[GwSystem.current_player_index].itemNo[0] = GwSystem.current_player_index < 2 ? 1 : -1;
            }
            if ((lab[17] & 2048) && board() == MP1_MARIO) { // (Rainbow Castle: a round from where the tower throws one down, or up to it; then a round backwards)
                static s32 turns;
                const s32 k = turns++ & 7, up = k == 2 || k == 3;
                p = MBPlayerGet(GwSystem.current_player_index);
                for (l = 0; k < 4 && l < D_80105212_shared_board; l++) {
                    for (i = 0; i < D_80105218_shared_board[l].chainIndicies && path_at(l, i) != (up ? 53 : 4); i++) {}
                    if (i < D_80105218_shared_board[l].chainIndicies) break;
                }
                if (k < 4) {
                    MBMoveMasuSet(GwSystem.current_player_index, l, i);
                    MBPlayerPosFixSet(GwSystem.current_player_index, 1);
                }
                if (!up) p->rev |= 0x80;
                mpu_board_log(52, k * 100 + path_at(p->clink, p->cidx), path_at(p->blink, p->bidx));
            } else {
            MBMoveMasuSet(GwSystem.current_player_index, l, i);
            MBPlayerPosFixSet(GwSystem.current_player_index, 1);
            MBPlayerGet(GwSystem.current_player_index)->rev |= 0x80;
            }
        }
        if (arg1 == 9 && board() > 0 && mpu_lab_get(lab) && (lab[17] & 1024)) {
            p = MBPlayerGet(GwSystem.current_player_index);
            mpu_board_log(33, p->clink * 1000 + (p->cidx & 0xFF), p->rev);
        }
    }
    if (arg1 == 5 && arg0 >= 0) { // a turn is over
        ret = masu_event_call(arg0, arg1);
        if (D_80105664_shared_board < 0) bomb_turn_over();
        return ret;
    }
    if (arg1 == 1 || arg1 == 9) door_close();
    if (arg1 == 8 && board() == 0 && sTestLink >= 0 && GwSystem.current_player_index < 4) { // (tests)
        ret = masu_event_call(arg0, arg1);
        p = MBPlayerGet(GwSystem.current_player_index);
        p->nlink = sTestLink;
        p->nidx = sTestIdx;
        sTestLink = -1;
        return ret;
    }
    if (board() > 0 && arg0 == -5 && arg1 == 7 && GwSystem.current_player_index < 4) { // a turn starts, for one under a curse too
        mpu_lamp_song_end(0);
        mpu_vm_toll_over();
        ret = masu_event_call(arg0, arg1);
        MB1Ev_NKinokoTurnStart();
        MB1Ev_RKinokoTurnStart();
        return ret;
    }
    if (arg1 == 2 && GwSystem.current_player_index < 4 && is_cannon(arg0)) { // (loaded, or after Bowser's visit: now it fires)
        p = MBPlayerGet(GwSystem.current_player_index);
        s32 back = p->rev & 1;
        link = p->clink;
        idx = p->cidx;
        ret = masu_event_call(arg0, arg1);
        if (back && (p->clink != link || p->cidx != idx)) cannon_landed(p);
        return ret;
    }
    if (board() <= 0 || GwSystem.current_player_index >= 4 || (arg1 != 1 && arg1 != 9)) return masu_event_call(arg0, arg1);
    p = MBPlayerGet(GwSystem.current_player_index);
    if (arg1 == 9) { // the walk begins: MP3 has turned him to where he came from, which may be nowhere
        ret = masu_event_call(arg0, arg1);
        if ((p->rev & 1) && board() == MP1_MARIO && path_at(p->nlink, p->nidx) == TOWER_TOP && path_at(p->clink, p->cidx) != 53) {
            // (thrown down from the tower, he came from its top: forwards from the start)
            p->rev &= ~1;
            onward(p);
            mpu_board_log(31, path_at(p->clink, p->cidx), TOWER_TOP);
        } else if ((p->rev & 1) && path_at(p->nlink, p->nidx) < 0) back_next();
        else if (!(p->rev & 1) && path_at(p->nlink, p->nidx) < 0 && path_at(p->clink, p->cidx) >= 0) { // (past a path's end: never on into what lies behind it)
            onward(p);
            mpu_board_log(60, path_at(p->clink, p->cidx), path_at(p->nlink, p->nidx));
        }
        return ret;
    }
    if (!(p->rev & 1)) return masu_event_call(arg0, arg1);
    link = p->clink;
    idx = p->cidx;
    ret = path_only(arg0) && !is_cannon(arg0) ? 0 : masu_event_call(arg0, arg1);
    if (is_cannon(arg0)) {
        if (p->clink != link || p->cidx != idx) cannon_landed(p);
        else if (!(ret & 1)) back_next();
        return ret; // (1: a scene comes first)
    }
    if (p->clink != link || p->cidx != idx) { // it took him elsewhere: on from there
        p->rev &= ~1;
        return ret;
    }
    back_next();
    return ret;
}

void MB1Ev_StarMasu(void);
s32 func_800DCD9C_shared_board(s32);
static s32 masu_event_call(s16 arg0, s16 arg1) {
    event_list_entry* entry;
    Process* proc;
    s16 prevSpace;
    s32 day_done, moved = 0, star_own = 0;
    s32 ret;

    if ((GwSystem.current_player_index == 4) && (arg1 != 1)) {
        return 0;
    }
    if (arg0 < -5 && (arg0 & 0xFF) < gTotalSpaces) {
        arg0 &= 0xFF;
    }
    if (arg0 >= gTotalSpaces || arg0 < -5 || arg0 == -1) {
        GW_PLAYER* p = MBPlayerGet(GwSystem.current_player_index < 4 ? GwSystem.current_player_index : 0);
        mpu_board_log(7, arg0, arg1);
        mpu_board_log(8, p->clink, p->cidx);
        mpu_board_log(9, p->nlink, p->nidx);
        return 0;
    }

    switch (arg0) {
        case -2: entry = D_80105278_shared_board_list; break;
        case -3: entry = D_8010527C_shared_board_list; break;
        case -4: entry = D_80105280_shared_board_list; break;
        case -5: entry = D_80105284_shared_board_list; break;
        default: entry = MBMasuGet(arg0)->event_list; break;
    }

    { // Tests (MPU_LAB_DUEL 2 or 3): on Chilly Waters every landing is on its bank.
        s32 lab[20];
        if (arg1 == 1 && arg0 >= 0 && board() <= 0 && mpu_lab_get(lab) && (lab[17] & 3) >= 2 && func_800DCD9C_shared_board(GwSystem.current_player_index) <= 0) {
            if (GwSystem.bank_coins == 0) GwSystem.bank_coins = 5;
            arg0 = 0x17;
            entry = MBMasuGet(arg0)->event_list;
        }
    }
    day_done = 0;
    ret = 0;
    prevSpace = MBMasuCurGet();
    MBMasuCurSet(arg0);
    if (arg1 == 3 && arg0 >= 0) hidden_blocks(arg0);
    if (arg1 == 3 && chaos_from(arg0) >= 0) { // Chaos Mode's happening space: what the one it is after does
        mpu_board_log(53, arg0, chaos_from(arg0));
        arg0 = chaos_from(arg0);
        MBMasuCurSet(arg0);
        moved = 1;
    }

    // The round's end is also the Bob-omb's (its list has Horror Land's slot, alone or merged with it): the board's own
    // day and night come first, and then not a second time below.
    if (arg0 == -3 && arg1 == 7 && board() == 3) {
        event_list_entry* e;
        s32 bomb = 0, round = 0;
        for (e = entry; e != NULL && e->activation_type != 0; e++) {
            bomb |= e->event_fn == bomb_round;
            round |= e->event_fn == horror_round;
        }
        if (bomb) {
            if (mpu_vm_event(arg0, arg1, 0)) {
                mpu_vm_event(arg0, arg1, 1);
                day_done = 1;
            } else if (!round) {
                horror_round();
            }
        }
    }
    if (!day_done && mpu_vm_on() && !(arg1 == 3 && !moved && event_off(arg0)) && !(arg1 == 1 && boo_at(arg0) >= 0 && !mpu_boo_own) && mpu_vm_event(arg0, arg1, 0)) {
        event_list_entry* e;
        s32 own = 0;
        for (e = entry; e != NULL && e->activation_type != 0; e++) own |= e->activation_type == arg1 && !was_foreign(e->event_fn) && !locked_gate(arg0, e->event_fn) && (arg1 != 1 || e->event_fn != MB1Ev_StarMasu);
        if (!own) {
            mpu_vm_event(arg0, arg1, 1);
            ret = D_80105288_shared_board;
            entry = NULL;
            // A scene opens (the star's): who came stands still there, as MP1's own walk has it, and does not walk on the spot.
            if (arg1 == 1 && is_mp1() && D_80105664_shared_board >= 0) MBPlayerMotionSet(-1, -1, 2);
        }
        star_own = own && arg1 == 1 && board() > 0;
        // Yoshi's Tropical Island: the first space over each bridge ends the Thwomp's toll (the word that it is paid, which puts
        // whose turn it is in the middle of the bridge whenever the board is made anew). An added bank or shop there is beside it.
        if (own && arg1 == 1 && board() == MP1_YOSHI && (arg0 == 37 || arg0 == 50)) mpu_vm_event(arg0, arg1, 1);
    }
    if (entry != NULL) {
        while (entry->activation_type != 0) {
            if (entry->activation_type == arg1 && !(day_done && entry->event_fn == horror_round)) {
                D_80105288_shared_board = 0;
                if (star_own && entry->event_fn == MB1Ev_StarMasu) {
                    // The star's space has something of Ultimate's beside it: the star is still sold by the board's own Toad,
                    // not in the scene of MP3's, whose words and picture are the Millennium Star's.
                    mpu_board_log(56, arg0, 1);
                    mpu_vm_event(arg0, arg1, 1);
                } else if (arg1 == 1 && mp3_boo(entry->event_fn)) {
                    mpu_vm_boo();
                } else switch (entry->execution_type) {
                    case 1:
                        entry->event_fn();
                        break;
                    case 2:
                        if (board() > 0 && entry->event_fn == MB1Ev_StarMasu) mpu_board_log(56, arg0, 0); // (the board has none of its own there)
                        proc = HuPrcCurrentGet();
                        HuPrcChildLink(proc, omAddPrcObj(entry->event_fn, 0x4800, 0, 0));
                        HuPrcChildWait();
                        break;
                }
                ret |= D_80105288_shared_board;
            }
            entry++;
        }
    }
    if (arg1 == 9) { // the walk begins: an MP1 block rolled does its part (ultimate_dice.c); a Warp put the player elsewhere
        s16 warped = mpu_dice_after();
        if (warped >= 0) prevSpace = warped;
    }

    MBMasuCurSet(prevSpace);
    return ret;
}

// boardcall's entry 0 (boardcall/31B3E0.c): with an MP2 board chosen, whichever map the party picked loads Chilly
// Waters' overlay (board index 0), which plays it.
void MBOvlCallInit(void);
void mpu_file_remap_set(u32 from, u32 to);
RECOMP_PATCH void func_801059D0_boardcall(void) {
    events_new_game();
    if (is_mp1()) {
        GwSystem.current_board_index = 0;
        // (its own opening shows its own title; the pause screen's logo is its board list's, dir 10 files 0x114..)
        mpu_file_remap_set(0x130016, 0);
        mpu_file_remap_set(0x13001C, 0);
        mpu_file_remap_set(0x13007D, (MP1_DIR_SPACES << 16) | (0x114 + board() - 7));
    } else if (board() > 0) {
        GwSystem.current_board_index = 0;
        // The board opening (opboard, asm) shows two pictures read from tables at 0x80108F80 / 0x80108F98: the board's
        // logo (0x130016 + board, 226x120) and its name banner (0x13001C + board, 226x36). MP2's logos are its dir 10
        // files 0x17C.. (130x60, board order); MP2 has no name banner (dir 10's 250x30 sets 0x12.. and 0x133.. are
        // "<character> START", 0x1C is "BOWSER EVENT"), so the banner gets file 0x10F, which opboard draws as nothing
        // (another sprite layout: 3 frames; tried twice, no harm): the logo carries the name.
        mpu_file_remap_set(0x130016, (MP2_DIR_SPACES << 16) | (0x17C + board() - 1));
        mpu_file_remap_set(0x13001C, (MP2_DIR_SPACES << 16) | 0x10F);
        // the pause screen's board logo (D_801014D0_shared_board: 0x13007D + board, 150x50): MP2's logo too
        mpu_file_remap_set(0x13007D, (MP2_DIR_SPACES << 16) | (0x17C + board() - 1));
    } else { // (one of MP3's after one of the others')
        mpu_file_remap_set(0x130016, 0);
        mpu_file_remap_set(0x13001C, 0);
        mpu_file_remap_set(0x13007D, 0);
    }
    if (_CheckFlag(0) != 0) {
        GWBoardFlagSet(1);
    } else {
        GWBoardFlagClear(1);
    }
    omInitObjMan(0xA, 0);
    MBOvlCallInit();
    omOvlGotoEx(0x47, 1, 0x192);
    omOvlHisChg(0, 0x47, 1, 0x192);
}
