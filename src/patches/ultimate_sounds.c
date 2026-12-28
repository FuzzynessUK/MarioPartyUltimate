#include "patches.h"
#include "rom.h"

// Mario Party 2's sound effects in MP3's own player. MP2 has the same player and the same kind of bank (SBF0: the waves'
// table, the waves, the effects' programs and their curves), so its effects follow MP3's in the list of programs, from
// MP2_SFX on. Waves and curves go by their number in a program's track: the player gets the tables of the voice it is
// about to work on (us.toml, mpu_sfx_voice). All of it is read from the player's ROM (ultimate_title.c: MP2's at 0x2000000).

#define MP2_BANK (0x2000000 + 0x190A090)
#define MP2_SFX 2000  // (as src/game/ultimate_vm.cpp has it)
#define MP2_COUNT 0x4D4
#define MP3_COUNT 0x540

typedef struct {
    void* player;
    u32 waves; // 0x04
    void* voices;
    u32* programs; // 0x0C
    u32 curves;    // 0x10
    u8 unk_14[0x14];
    s16 count;     // 0x28
} SfxState;
#define SFX (*(SfxState**)0x800A97BC)

#define MADE_COUNT 24 // (Waluigi's and Daisy's versions of them, after MP2's own)
ROLLBACK_STATE static u32 sPrograms[MP2_SFX + MP2_COUNT + MADE_COUNT];
static u8 sWaves[0x19900] __attribute__((aligned(16)));
static u8 sTracks[0xFA68 + 8] __attribute__((aligned(16)));
static u8 sCurves[0x1D8 + 8] __attribute__((aligned(16)));
static u8 sHead[0x40] __attribute__((aligned(16)));
// Its waves' table again, with those of Waluigi's and Daisy's voices after it (MP3's, and the dance's from files).
#define MP2_WAVES 0x20D
enum { GOT, LOST, HAPPY, SUPER, HURT, MOVE1, MOVE2, MOVE3, KINDS, CLIPS = 2 * KINDS };
static const u16 sVoices[2][KINDS] = { { 0x108, 0x109, 0x12F, 0x10B, 0x10C, 0x12F, 0x108, 0x129 }, { 0x10F, 0x110, 0x130, 0x112, 0x113, 0x10F, 0x114, 0x12A } };
static const u16 sSteps[2][3] = { { 5000, 8200, 4100 }, { 9000, 8200, 4700 } }; // (the starts of longer ones, in samples)
static u32 sTable[MP2_WAVES + CLIPS + 10][4];
static u32 sParts[CLIPS + 10][6]; // the waves' own records, where one is cut short or a file's
ROLLBACK_STATE static u8 sHeads[MADE_COUNT][0x120];      // the effects made theirs: the head, then its parts
ROLLBACK_STATE static struct { s16 n, wave; } sMade[24];
ROLLBACK_STATE static s32 sMades;
s32 mpu_vm_speaks(s32 k);
s32 mpu_sfx_clip(s32 n, u32* out);
s32 mpu_sfx_plain(s32 n, u32* out);
s32 mpu_lab_sfx(s32 n); // (tests: another in its place)
static u32 sLoops[2][3 + 8]; // (the first, the last, how many times, the decoder's start)
static s32 sState; // 0 not tried, 1 there, -1 no

void mpu_sfx_tables(u32 waves3, u32 curves3, u32 waves2, u32 curves2);
s32 func_80007080_main(s32 id, void* params);

static void read(u32 rom, void* to, s32 size) {
    for (; size > 0; size -= 0x4000, rom += 0x4000, to = (u8*)to + 0x4000) dmaRead(rom, to, size > 0x4000 ? 0x4000 : (size + 7) & ~7);
}

static s32 load(void) {
    const u32* h = (const u32*)sHead;
    read(MP2_BANK + 0x40, sHead, 0x40);
    // (the count of waves, their table's place and size .. the programs' count, place and size, the curves' the same)
    if (h[1] != 0x20D || h[3] != sizeof(sWaves) || h[7] != MP2_COUNT || h[9] != 0xFA68 || h[10] != 0x11) return 0;
    read(MP2_BANK + h[2], sWaves, h[3]);
    read(MP2_BANK + h[8], sTracks, h[9]);
    return 1;
}

// Their offsets made places (MP3's func_80003CB8_main, func_80003DF4_main and func_80003EE4_main do MP3's).
static void place(void) {
    const u32* h = (const u32*)sHead;
    const u32 waves = MP2_BANK + h[5], base = (u32)sWaves;
    u32 k;
    s32 i;
    read(MP2_BANK + h[11], sCurves, sizeof(sCurves) - 8);
    for (k = 0; k < h[1]; k++) {
        u32* s = (u32*)(sWaves + k * 16);
        u32* w;
        if (((u8*)s)[0xE]) continue;
        ((u8*)s)[0xE] = 1;
        s[0] += base;
        s[2] += base;
        w = (u32*)s[2];
        // How long it takes to come in and to go: MP3's player steps its volumes by 184 samples (5770 us), and the waves
        // both games have come in at once in MP3's bank and go in that long.
        if (((u32*)s[0])[0] <= 1000) ((u32*)s[0])[0] = 0;
        if (((u32*)s[0])[2] < 5770) ((u32*)s[0])[2] = 5770;
        if (((u8*)w)[9]) continue;
        ((u8*)w)[9] = 1;
        w[0] += waves;
        w[4] += base;
        if (w[3]) w[3] += base;
    }
    // The two that are plain samples there, coded for MP3's player (src/game/ultimate_roms.cpp).
    for (k = 0; k < 2; k++) {
        u32 p[12];
        u32* w;
        if (!mpu_sfx_plain(k, p)) continue;
        w = (u32*)((u32*)sWaves)[p[0] * 4 + 2];
        if (((u8*)w)[8] != 1) continue;
        ((u8*)w)[8] = 0;
        w[0] = p[2];
        w[1] = p[3];
        w[4] = ((u32*)((u32*)sWaves)[p[1] * 4 + 2])[4];
        if (w[3]) {
            for (i = 0; i < 3; i++) sLoops[k][i] = ((u32*)w[3])[i];
            for (i = 0; i < 8; i++) sLoops[k][3 + i] = p[4 + i];
            w[3] = (u32)sLoops[k];
        }
    }
    for (k = 0; k < MP2_COUNT; k++) {
        const u32 at = ((u32*)sTracks)[k];
        u8* p = sTracks + at;
        sPrograms[MP2_SFX + k] = at ? (u32)p : 0;
        if (at) for (i = 0; i < ((s8*)p)[0]; i++) *(u32*)(p + 0xC + i * 8) += (u32)sTracks;
    }
    for (k = 0; k < h[10]; k++) {
        u32* c = (u32*)sCurves + k;
        if (*c) *c += (u32)sCurves;
    }
}

static void voices(const SfxState* s) {
    const u32 (*own)[4] = (const u32 (*)[4])s->waves;
    s32 k, j, i;
    for (k = 0; k < MP2_WAVES; k++) for (i = 0; i < 4; i++) sTable[k][i] = ((u32*)sWaves)[k * 4 + i];
    for (k = 0; k < 2; k++) for (j = 0; j < KINDS; j++) {
        const u32* from = own[sVoices[k][j]];
        u32* to = sTable[MP2_WAVES + k * KINDS + j];
        for (i = 0; i < 4; i++) to[i] = from[i];
        if (j < MOVE1) continue;
        for (i = 0; i < 6; i++) sParts[k * KINDS + j][i] = ((u32*)from[2])[i];
        i = sSteps[k][j - MOVE1] / 16 * 9;
        if (sParts[k * KINDS + j][1] > (u32)i) sParts[k * KINDS + j][1] = i;
        to[2] = (u32)sParts[k * KINDS + j];
    }
    for (k = 0; k < 10; k++) {
        u32 clip[3];
        const u32* from = own[0x12F];
        u32* to = sTable[MP2_WAVES + CLIPS + k];
        if (!mpu_sfx_clip(k, clip)) continue;
        for (i = 0; i < 4; i++) to[i] = from[i];
        for (i = 0; i < 6; i++) sParts[CLIPS + k][i] = ((u32*)from[2])[i];
        sParts[CLIPS + k][0] = clip[0];
        sParts[CLIPS + k][1] = clip[1];
        to[1] = clip[2];
        to[2] = (u32)sParts[CLIPS + k];
    }
}

// Whether they are there, joined to what the player has now.
static s32 joined(void) {
    SfxState* s = SFX;
    s32 k;
    if (s == NULL || sState < 0) return 0;
    if (s->programs == sPrograms) return 1;
    if (s->count != MP3_COUNT) return 0;
    if (sState == 0) {
        sState = load() ? 1 : -1;
        if (sState < 0) return 0;
        place();
    }
    for (k = 0; k < MP3_COUNT; k++) sPrograms[k] = s->programs[k];
    voices(s);
    mpu_sfx_tables(s->waves, s->curves, (u32)sTable, (u32)sCurves);
    s->programs = sPrograms;
    s->count = MP2_SFX + MP2_COUNT + MADE_COUNT;
    return 1;
}

static u8 byte(const u8* p, s32 i) { return p[i]; }
// Effect n with Luigi's or Peach's voice, played for Waluigi or Daisy: theirs in it (a part picks its wave with 0x93 and its
// rate with 0xB5). The voices are waves 0x64 to 0x6B, four each; Move to the Music's steps are effects 0x199 to 0x1A0.
// The number to play it by: its own, or that of the version made. (A sound starts a moment after it is asked for: with one
// number for both, Luigi cheering beside Waluigi had his voice, and Peach Daisy's: Torpedo Targets' hits.)
static s32 voiced(s32 n) {
    u8* head = sTracks + ((u32*)sTracks)[n];
    const s32 parts = ((s8*)head)[0], dance = n >= 0x199 && n <= 0x1A0;
    s32 k = -1, wave = HAPPY, i, p, says;
    u8* to;
    if (((u32*)sTracks)[n] == 0 || parts < 1 || parts > 4) return n;
    if (dance) {
        static const u8 kinds[8] = { HAPPY, MOVE3, MOVE2, MOVE1, MOVE1, MOVE2, MOVE3, HAPPY };
        k = n >= 0x19D;
        wave = kinds[n - 0x199];
    }
    for (p = 0; p < parts && k < 0; p++) {
        const u8* at = *(u8**)(head + 0xC + p * 8);
        s32 v;
        static const u8 luigi[4] = { HAPPY, LOST, SUPER, HURT }, peach[4] = { HAPPY, LOST, GOT, HURT };
        if (byte(at, 0) != 0x93) continue;
        v = at[1] << 8 | at[2];
        if (v >= 0x64 && v < 0x68) k = 0, wave = luigi[v - 0x64];
        else if (v >= 0x68 && v < 0x6C) k = 1, wave = peach[v - 0x68];
        else if (v == 0x78 || v == 0x79) k = v - 0x78;
    }
    if (k < 0) return n;
    says = mpu_vm_speaks(k);
    if (!(says & 1)) return n;
    if (!dance && n >= 0xF5 && n < 0xFB) wave = GOT;
    if (!dance && n >= 0x10A && n < 0x110) wave = SUPER;
    wave += k * KINDS;
    if (dance && says >> 8) { // by the button: the arrows' files are 1 to 4 and A's 5; Waluigi's Z his 1 again, B his 2
        static const s8 file[2][7] = { { 4, 1, 0, 0, 1, 2, 3 }, { 4, -1, -1, 0, 1, 2, 3 } };
        const s32 button = (says >> 8) - 1;
        if (button < 7 && file[k][button] >= 0 && sTable[MP2_WAVES + CLIPS + k * 5 + file[k][button]][2]) wave = CLIPS + k * 5 + file[k][button];
    }
    wave += MP2_WAVES;
    for (i = 0; i < sMades; i++) if (sMade[i].n == n && sMade[i].wave == wave) return MP2_COUNT + i;
    if (sMades == ARRAY_COUNT(sHeads)) sMades = 0;
    sMade[sMades].n = n;
    sMade[sMades].wave = wave;
    to = sHeads[sMades++];
    for (i = 0; i < 0xC + parts * 8; i++) to[i] = head[i];
    for (p = 0; p < parts; p++) {
        u8* at = *(u8**)(head + 0xC + p * 8);
        u8* copy = to + 0x2C + p * 0x3C;
        s32 v = at[1] << 8 | at[2];
        if (at[0] != 0x93 && !(dance && at[0] == 0x92)) continue;
        if (!dance && !(v >= 0x64 && v < 0x6C) && v != 0x78 && v != 0x79) continue;
        for (i = 0; i < 0x3C; i++) copy[i] = at[i];
        copy[1] = wave >> 8;
        copy[2] = wave;
        if (copy[3] == 0xB5) {
            copy[4] = sTable[wave][1] >> 8;
            copy[5] = sTable[wave][1];
        }
        *(u8**)(to + 0xC + p * 8) = copy;
    }
    sPrograms[MP2_SFX + MP2_COUNT + sMades - 1] = (u32)to;
    return MP2_COUNT + sMades - 1;
}

// mpu_sfx2(n, params): MP2's effect n, as its 0x80014B30 plays it: the number that stops it and changes it, -1 none. That
// is a stand-in for its voice, as for MP3's own effects (frame_facts.c): given the voice's own number, the stops, pitches and
// levels of every MP2 minigame went to another sound or to none (Face Lift's pulls droned on one note into the results).
s32 func_80007064_main(s32 id);
s32 func_8004AC5C_main(s16 id, s16 player);
s32 mpu_sfx2(s32 n, void* params) {
    n = mpu_lab_sfx(n);
    if (n < 0 || n >= MP2_COUNT || !joined()) return -1;
    n = voiced(n);
    return params == NULL ? func_80007064_main(MP2_SFX + n) : func_8004AC5C_main(MP2_SFX + n, ((s32*)params)[2] - 1);
}

// Which one plays MP2's effect n, -1 none (its 0x800153CC). MP3's own function looked for MP2's number among numbers of its
// own and always said none: Bowser Slots started its reels' loop again each frame, so that only its first, silent moment
// was played, and heard it at the pause alone.
s32 mpu_sound_playing(s32 id);
s32 vm_sound_playing(s16 n) {
    return n < 0 || n >= MP2_COUNT ? -1 : mpu_sound_playing(MP2_SFX + voiced(n));
}

// The library's own (a song's volume, by an event to its player), but silent for footage (MPU_LAB_NO_MUSIC).
s32 mpu_lab_no_music(void);

RECOMP_PATCH void alSeqpSetVol(ALSeqPlayer* seqp, s16 vol) {
    s16 evt[8]; // type 10 (AL_SEQP_VOL_EVT), then its volume
    evt[0] = 10;
    evt[2] = mpu_lab_no_music() ? 0 : vol;
    alEvtqPostEvent((void*)((u8*)seqp + 0x48), (void*)evt, 0);
}
