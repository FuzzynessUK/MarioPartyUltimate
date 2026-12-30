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
s32 mpu_ui_song_over(s32 song, u32 rom, u32 size, s32 ended); // shuffled: time for the next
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

// The two lists of the sound's mixing commands, filled in turns: MP3 has room for 700 (0x15E0 bytes), one behind the other, and
// behind the second one the record of where a frame's sound goes. Peach's Birthday Cake's song and the Magic Lamp's as it fades
// took 701: the last one went over that record, a frame of sound over the sound's own heap, and the game was gone.
#define SOUND_LISTS ((u32*)0x800AB7D8)
#define SOUND_LIST_BYTES 0x4000
static u8 sSoundLists[2][SOUND_LIST_BYTES] __attribute__((aligned(16)));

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
    for (i = 0; i < 2; i++) if (SOUND_LISTS[i] != 0) SOUND_LISTS[i] = (u32)sSoundLists[i];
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

// What a song of Mario Party's tells the game that plays to it (Mario Bandstand): it counts each player's notes in a
// channel's volume, pan or echo. The original asks the player of the song; here the song's own file is read as far as the
// time it has played (in microseconds), so that every copy of a match has the same.
typedef struct { const u8* p; const u8* back; s32 left; } SongTrack; // (a byte 0xFE: so many bytes again from so far back)
static u8 song_byte(SongTrack* t) {
    u8 v;
    if (t->left > 0) {
        t->left--;
        return *t->back++;
    }
    v = *t->p++;
    if (v != 0xFE) return v;
    if (*t->p == 0xFE) {
        t->p++;
        return v;
    }
    t->back = t->p - 1 - (t->p[0] << 8 | t->p[1]);
    t->left = t->p[2] - 1;
    t->p += 3;
    return *t->back++;
}
static u32 song_number(SongTrack* t) {
    u32 v = 0;
    u8 b;
    do {
        b = song_byte(t);
        v = v << 7 | (b & 0x7F);
    } while (b & 0x80);
    return v;
}
void mpu_song_cue(s16 n, s32 channel, u32 us, u8* volume, u8* pan, u8* echo) {
    static u8 file[0x800] __attribute__((aligned(16)));
    static s16 has = -1;
    u32* s = (u32*)(sSongs + n * 16);
    u32 end = 0, tick = 0, tempo = 500000, status = 0, per, k;
    SongTrack t;
    *volume = 127; *pan = 64; *echo = 0;
    if (n < 0 || n >= MP3_SONGS + MP2_SONGS + MP1_SONGS || s[3] == 0 || s[3] > sizeof(file)) return;
    if (has != n) dmaRead(s[2], file, (s[3] + 15) & ~15), has = n;
    per = ((u32*)file)[16]; // (ticks in a beat)
    if (per == 0) return;
    // How many ticks: the first track has the tempo.
    for (k = 0; k < 16; k++) {
        const u32 at = ((u32*)file)[k];
        u32 now = 0, a, b, more;
        if (at < 68 || at >= s[3]) continue;
        t.p = file + at; t.back = NULL; t.left = 0;
        status = 0;
        while (t.p < file + s[3]) {
            now += song_number(&t);
            if (k == 0) {
                more = (now - tick) * (tempo / per);
                if (more > us) break;
                us -= more;
                tick = now;
            } else if (now > end) {
                break;
            }
            a = song_byte(&t);
            if (a == 0xFF) {
                a = song_byte(&t);
                if (a == 0x51) {
                    a = song_byte(&t) << 16;
                    a |= song_byte(&t) << 8;
                    a |= song_byte(&t);
                    if (k == 0) tempo = a;
                    continue;
                }
                break; // (its end; none of these songs repeats)
            }
            if (a & 0x80) status = a, a = song_byte(&t);
            if ((status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0) continue;
            b = song_byte(&t);
            if ((status & 0xF0) == 0x90) song_number(&t); // (how long the note is)
            if ((status & 0xF0) != 0xB0 || (status & 15) != channel) continue;
            if (a == 7) *volume = b;
            if (a == 10) *pan = b;
            if (a == 91) *echo = b;
        }
        if (k == 0) end = tick + us / (tempo / per);
    }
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
void func_800039A4_main(s16 h, s16 frames);
// The lamp's star was turned down, or there were too few coins for it: MP3's boards end its song there, MP1's and MP2's
// know no lamp.
static s16 sGenieSong = -1; // on MP2's boards the lamp is MP2's Mushroom Genie's scene, with a song of its own over the board's
void mpu_genie_song(s16 h) {
    sGenieSong = h;
    sLampStars = stars_now();
}
// The lamp has stopped the board's song for its own. MP3 begins the board's again at its star; an MP1 board asks for its song as
// it comes back, but for a song that is on already, as far as anybody knew, nothing happens: silence (Eternal Star, whose star
// has no song of its own in between).
static void board_song_again(void) {
    s16 song = *(s16*)0x800A1904;
    if (mpu_board < 7 || mpu_board > 14 || song <= 0) return;
    *(s16*)0x800A1904 = -1;
    HuAudSeqPlay(song);
    mpu_vm_log(16, -1, song);
}
void mpu_lamp_song_declined(void) {
    if (sGenieSong != -1) { // (a star that is taken ends it itself)
        if (stars_now() <= sLampStars) func_800039A4_main(sGenieSong, 0x3C);
        mpu_vm_log(16, -0x3D, sGenieSong);
        sGenieSong = -1;
        return;
    }
    if (!sLampSong || stars_now() > sLampStars) return;
    mpu_vm_log(16, -0x3C, *(s16*)0x800D037E);
    if (mpu_board >= 1 && mpu_board <= 14) func_800039A4_main(*(s16*)0x800D037E, 0x3C);
    sLampSong = 0;
    board_song_again();
}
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
void mpu_lab_log(s32 what, s32 a, s32 b);
void mpu_menu_music(void) {
    static s32 wait, fades;
    s32 want = mpu_ui_music();
    music_all();
    if (fades > 0 && --fades > 0) return; // (the last one is going out; the next begins after it)
    if (want <= 0 || MUS == NULL || want >= MUS->count) {
        if (D_800A1904_main != -1) HuAudSeqFadeOut(30);
        return;
    }
    if (D_800A1904_main == want && mpu_ui_song_over(want, ((u32*)(sSongs + want * 16))[2], ((u32*)(sSongs + want * 16))[3], D_800A1906_main & 1)) {
        HuAudSeqFadeOut(30);
        fades = 45;
        return;
    }
    if (D_800A1904_main == want && (D_800A1906_main & 1) && ++wait > 30) D_800A1904_main = -1;
    if (D_800A1904_main != want) {
        wait = 0;
        mpu_lab_log(2, 6600, want); // (the menu's song begins)
        HuAudSeqPlay(want);
    }
}
