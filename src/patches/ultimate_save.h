// A saved party: what MP3's own save has (GwSystem and the players), the Party page's options, and what an MP1 or MP2
// board keeps besides (ultimate_menu.c saves and loads it, ultimate_ui.cpp has the files and the Load Game page, which
// reads the first eight numbers, the system and the players).
#ifndef ULTIMATE_SAVE_H
#define ULTIMATE_SAVE_H
typedef struct {
    s16 words[4];
    s32 known;
    u8 poisoned, turn_lost, pad[2];
    u8 erupted[256];
} MpuBoardKept;
typedef struct {
    s32 on;
    s16 words[16];
    u8 system[0x60];
} MpuVmKept; // the other game's own variables, in its own program
typedef struct {
    s32 version, board, duels, wheel, mushrooms, one_p, extras, spare; // (spare: the false star of an MP3 board; extras: 0 in a party saved before there were any)
    u8 system[0x68];
    u8 players[4][0x38];
    MpuBoardKept kept;
    MpuVmKept vm;
    s32 custom[6]; // the Custom list of minigames (none in a party saved before there was one)
} MpuSave; // 788 bytes (ultimate_ui.cpp saves_found)
void mpu_board_keep(MpuBoardKept* k, s32 back);
void mpu_vm_keep(MpuVmKept* k, s32 back);
void mpu_load_board(void);     // a party being loaded: the board's part, as a new game's was set
void mpu_load_board_made(void); // ... and the rest, after the other game's board has set up a new game's
#endif
