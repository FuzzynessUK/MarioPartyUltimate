#include "patches.h"
#include "game/hvq.h"
#include "rom.h"

// Mario Party Ultimate's title screen, the game's part of it (the screens are src/game/ultimate_ui.cpp's): the menu's
// music, any song of the three games. All of it is read
// from the player's ROMs, joined in one (MP3's at 0, MP2's at 0x2000000, MP1's at 0x4000000).

#define MP2_ROM 0x2000000
#define MP1_ROM 0x4000000

typedef struct { u32 rom, size, wave, waveSize; } MusBank;
typedef struct { void* seqp; u8* seq; void* bank; void* unk_0C; s32 seqSize; u8 unk_14[0x19]; s8 bankIdx; u8 unk_2E[6]; } MusPlayer; // 0x34
typedef struct { MusPlayer* players; u8* songs; MusBank* banks; void* unk_0C; void* unk_10; s16 unk_14, unk_16; s8 playerCount, unk_19, unk_1A, unk_1B; s16 count; } MusState;

s32 mpu_ui_music(void);                                   // the song chosen, 0 for none
s32 mpu_mp1_bg_present(void);
void func_8004A950_main(void);
void HuAudSeqFadeOut(s16 speed);
s16 HuAudSeqPlay(s16 musId);
extern s16 D_800A1904_main; // the song playing, -1 none
extern u16 D_800A1906_main; // bit 0: it has ended

static u8 sFile[0x4000] __attribute__((aligned(16)));

// (words; clang makes a plain loop, and bcopy, a memmove, which these patches haven't got)
static void copy(const void* from, void* to, s32 size) {
    const volatile u32* f = from;
    u32* t = to;
    for (; size > 0; size -= 4) *t++ = *f++;
}

static u32 rd32(const u8* p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }

static u32 rom32(u32 at) {
    static u8 four[16] __attribute__((aligned(16)));
    dmaRead(at, four, 8);
    return rd32(four);
}

// MP3's music player has a table of its songs (16 bytes: the player, the volume, the instruments in the bank, the bank,
// a word, the place in the ROM, the size) and one of its banks. MP2 has the same player, and MP1 the same songs and banks
// in an older file, so theirs follow MP3's in the table: 131 + MP2's 98, then 229 + MP1's 81 and its other file's 7.
// The first player (the music's; the other plays the jingles) gets room for the biggest of them.
#define MP3_SONGS 131
#define MP2_SONGS 98
#define MP1_SONGS 88
#define MUS (*(MusState**)0x800A97B8)
static u8 sSongs[(MP3_SONGS + MP2_SONGS + MP1_SONGS) * 16] __attribute__((aligned(16)));
// The library lets a player use the bank another has loaded already. Where all songs have one bank that is well; here the
// first one then loaded another game's over it, under the tune the second still played (a crash as a battle's page of
// rules came). So the second player's songs have their banks under numbers of their own.
#define BANK_MP2_OVER 4
#define BANK_MP3_OVER 5
static MusBank sBanks[6];
static u8 sBankRoom[0x2A000] __attribute__((aligned(16)));
static u8 sSeqRoom[0x8000] __attribute__((aligned(16)));
// The second player's, for MP2's tunes over a song (it plays both games' instruments).
static u8 sBankRoom2[0x1E000] __attribute__((aligned(16)));
static u8 sSeqRoom2[0x2400] __attribute__((aligned(16)));

static u8 sOwnVolume[MP3_SONGS + MP2_SONGS + MP1_SONGS];

static void song(s32 n, u8 vol, u8 set, u8 bank, u32 rom, u32 size) {
    u8* s = sSongs + n * 16;
    s[0] = 0; s[1] = vol * 7 / 10; s[2] = set; s[3] = bank; // (theirs are that much louder than MP3's)
    sOwnVolume[n] = vol;
    s[4] = 7; s[5] = s[6] = s[7] = 0;
    ((u32*)s)[2] = rom;
    ((u32*)s)[3] = size;
}

static void music_all(void) {
    MusState* m = MUS;
    s32 i, k, n;
    if (m == NULL || m->songs == sSongs || m->count != MP3_SONGS) return;
    copy(m->songs, sSongs, MP3_SONGS * 16);
    sBanks[0] = m->banks[0];
    sBanks[BANK_MP3_OVER] = sBanks[0];
    for (i = 0; i < MP3_SONGS; i++) {
        if ((sSongs[i * 16] & 15) == 1 && sSongs[i * 16 + 3] == 0) sSongs[i * 16 + 3] = BANK_MP3_OVER;
    }
    for (i = MP3_SONGS; i < MP3_SONGS + MP2_SONGS + MP1_SONGS; i++) copy(sSongs, sSongs + i * 16, 16); // silence
    if (rom32(MP2_ROM + 0x1750450) == 0x4D424630) { // "MBF0"
        const u32 file = MP2_ROM + 0x1750450;
        dmaRead(file + 0x40, sFile, MP2_SONGS * 16 + 16);
        for (i = 0; i < MP2_SONGS; i++) {
            const u8* s = sFile + i * 16;
            song(MP3_SONGS + i, s[1], s[2], 1, file + rd32(s + 8), rd32(s + 12));
            // (its own player, and how it takes it: a tune over the song, as the one of being caught in Sneak 'n' Snore,
            // is the second player's, and the song plays on under it)
            sSongs[(MP3_SONGS + i) * 16] = s[0];
            sSongs[(MP3_SONGS + i) * 16 + 4] = s[4];
            if ((s[0] & 15) == 1) sSongs[(MP3_SONGS + i) * 16 + 3] = BANK_MP2_OVER;
        }
        sBanks[1].rom = file + rd32(sFile + MP2_SONGS * 16);
        sBanks[1].size = rd32(sFile + MP2_SONGS * 16 + 4);
        sBanks[1].wave = file + rd32(sFile + MP2_SONGS * 16 + 8);
        sBanks[BANK_MP2_OVER] = sBanks[1];
    }
    for (k = 0, n = MP3_SONGS + MP2_SONGS; k < 2; k++) {
        const u32 file = MP1_ROM + (k == 0 ? 0x15396A0 : 0x1778BC0);
        const s32 songs = k == 0 ? 81 : 7;
        dmaRead(file, sFile, 4 + songs * 24 + 4);
        if (rd32(sFile) != (0x53320000u | songs)) break; // "S2" and how many
        for (i = 0; i < songs; i++, n++) {
            const u8* s = sFile + 4 + i * 8;
            const u8* b = sFile + 4 + songs * 8 + i * 16; // its instruments, volume, then the bank's place and size, the waves'
            song(n, b[1], b[0], 2 + k, file + rd32(s), rd32(s + 4));
            sBanks[2 + k].rom = file + rd32(b + 4);
            sBanks[2 + k].size = rd32(b + 8);
            sBanks[2 + k].wave = file + rd32(b + 12);
        }
    }
    for (i = MP3_SONGS; i < MP3_SONGS + MP2_SONGS + MP1_SONGS; i++) {
        u32* s = (u32*)(sSongs + i * 16);
        if (s[3] > sizeof(sSeqRoom) || sBanks[sSongs[i * 16 + 3]].size > sizeof(sBankRoom)) copy(sSongs, s, 16);
    }
    func_8004A950_main(); // nothing plays as the rooms change
    m->players[0].seq = sSeqRoom;
    m->players[0].seqSize = sizeof(sSeqRoom);
    m->players[0].bank = sBankRoom;
    m->players[0].bankIdx = -1; // none in it: the next song loads its own
    m->players[1].seq = sSeqRoom2;
    m->players[1].seqSize = sizeof(sSeqRoom2);
    m->players[1].bank = sBankRoom2;
    m->players[1].bankIdx = -1;
    m->banks = sBanks;
    m->songs = sSongs;
    m->count = MP3_SONGS + MP2_SONGS + MP1_SONGS;
}

s32 mpu_vm_in_minigame(void); // ultimate_vm.c
// The number a song of Mario Party's (1) or Mario Party 2's (2) has here.
s16 mpu_song(s32 game, s16 n) {
    music_all();
    n += game == 2 ? MP3_SONGS : MP3_SONGS + MP2_SONGS;
    // (in a minigame, among its own game's effects, as loud as there)
    if (MUS != NULL && MUS->songs == sSongs && n < MUS->count) sSongs[n * 16 + 1] = mpu_vm_in_minigame() ? sOwnVolume[n] : sOwnVolume[n] * 7 / 10;
    return n;
}

// The song over the board's: a battle's (0x3E) is MP2's own on its boards (its 0x3D).
extern s32 mpu_board;

void mpu_vm_log(s32 a, s32 b, s32 c);
static u8 sLampSong; // the Magic Lamp's song (0x3C) is the last one started over another
void func_800035E8_main(s16 h);
// MP3's star tune takes the lamp's song's place on the second player. MP1's is the first player's, and a star not taken
// has none: the lamp's song played on, turn after turn. (over: another song is over the board's now, nothing to stop)
void mpu_lamp_song_end(s32 over) {
    if (sLampSong && !over) func_800035E8_main(*(s16*)0x800D037E);
    sLampSong = 0;
}
static s32 stars_now(void) {
    s32 i, n = 0;
    for (i = 0; i < 4; i++) n += *(s8*)(0x800D1108 + i * 0x38 + 0xE);
    return n;
}
static s32 sLampStars;
// (every frame) An MP1 board's star is his: its fanfare is an effect.
void mpu_lamp_song_watch(void) {
    if (sLampSong && mpu_board >= 7 && mpu_board <= 14 && stars_now() > sLampStars) mpu_lamp_song_end(0);
}
RECOMP_PATCH s16 func_8004A5C4_main(s32 song) {
    u8* fade = *(u8**)0x800D6A40;
    if ((s16)song == 0) return -1;
    if (*(u16*)0x800A1900 == 0) return 0;
    if (song == 0x3E && mpu_board >= 1 && mpu_board <= 6) song = mpu_song(2, 0x3D);
    *(u16*)0x800A1906 = (*(u16*)0x800A1906 | 0x20) & 0xFF6F;
    *(s16*)0x800D037E = func_80003310_main(song);
    sLampSong = (s16)song == 0x3C;
    sLampStars = stars_now();
    mpu_vm_log(16, song, *(s16*)0x800D037E);
    if (fade != NULL) *(s16*)(*(u8**)(fade + 0x5C) + 0x34) = -1;
    return *(s16*)0x800D037E;
}

// Each frame of the title and the minigame select: the song chosen plays, begun again when it ends.
void mpu_menu_music(void) {
    static s32 wait;
    s32 want = mpu_ui_music();
    music_all();
    if (want <= 0 || MUS == NULL || want >= MUS->count) {
        if (D_800A1904_main != -1) HuAudSeqFadeOut(30);
        return;
    }
    if (D_800A1904_main == want && (D_800A1906_main & 1) && ++wait > 30) D_800A1904_main = -1;
    if (D_800A1904_main != want) {
        wait = 0;
        HuAudSeqPlay(want);
    }
}
