#include "patches.h"
#include "rom.h"
#include "game/board.h"
#include "../lib/marioparty3/src/overlays/ovl_80_shared_board/FA250.h"

// Mario Party Ultimate: Mario Party's own board events on Mario Party 3's board engine.
//
// The boards of MP1 are drawn and walked by MP3's engine (ultimate_boards.c). Their events are the ROM's own code: each
// board's overlay, and the scenes it opens (Rainbow Castle's tower, Thwomp's toll, ...), run by ultimate_vm.cpp inside
// this program. The two games are one engine, so what that code calls is mostly MP3's function of the same work (the
// table, ultimate_vm_table.h, made by tools/gen_vm_table.py), and what differs is stood in for here. MP1's turn and
// MP3's go through the same steps with the same numbers for a space's events, so the board's own tables of them work.

typedef struct { u32 at; void* fn; u32 how; } VmEntry;
extern const VmEntry sVmMp1[], sVmMp2[], sVmMp1Mini[]; // at the end

s32 mpu_vm_open(s32 game, const VmEntry* table, s32 afresh);
s32 mpu_vm_overlay(s32 n);
extern s32 mpu_extras; // ultimate_boards.c
extern s32 mpu_boo_own;
static void bonus_stars(void);
static void bowser_scene(void);
s32 mpu_bowser_waits(s32 set); // ultimate_boards.c
s32 mpu_lab_get(s32* out);
extern s16 mb1ev_StarFlag[];
void mpu_vm_log(s32 a, s32 b, s32 c);
void mpu_vm_text(s32 n, u8* to, s32 size);
void mpu_page_draw(s32 tongues, u16* to);
void mpu_event_test_word(s32 now); // ultimate_boards.c
s32 mpu_sky_test(void);
void mpu_vm_own(u32 from, u32 to, s32 alone, const VmEntry* instead);
s32 mpu_vm_call(u32 fn, s32 a0, s32 a1, s32 a2);

extern s32 mpu_board;
extern s16 omovlevtno;
extern s32 D_80105288_shared_board; // what an event tells the turn (1: its space's next event, 2: walk on)
extern u8 D_8010175C_shared_board[];
extern u32* D_80101734_shared_board[];
extern s16 gTotalSpaces;
extern s16 D_800CC698_main;
extern u8* sWindows asm("D_800CC69C_main");

Object* MBModelCreate(u8, u32*);
void MBMoveMasuSet(s16, s16, s16);
void func_8001F3A8_main(s16, u8, u8, u8);
void MBGuideFaceSet(Object*, s32);
s32 mpu_jingle(s32) asm("func_8004A950_main");
void MBDlgWinCreate(s16, u32);
void MBDlgWinExec(s16, u32);
void MBDlgResultWinExec(u32);
void MBWinInsertOpen(u32, u32, u32, u32, u32, u32);
Object* MBModelFileCreate(s32, s32, f32, f32, u32*);
void MBModelDispOff(Object*);
void MBModelDispOn(Object*);
void MBStart(u32);
void MBExit(void);
void MBBackCreate(s32, s32);
void func_800E6630_shared_board(u32);
void func_800FF794_shared_board(s32, s32, s32, s32);
void* DataRead(s32);
void MBPlayerVibrate(s16, s16);
s16 HuAudFXPlay(s16);
void HuAudFXStop(s32);

#define MP1_FILES 0x02000000 // MP1's directories (ultimate_data.c), and MP2's
#define MP2_FILES 0x01000000
#define SCENE_EVENT 5        // the board overlay's event that runs one of their scenes
#define VM8(a) (*(u8*)(sBase + ((a) & 0x7FFFFF)))
#define VM16(a) (*(s16*)(sBase + ((a) & 0x7FFFFF)))
#define VM32(a) (*(s32*)(sBase + ((a) & 0x7FFFFF)))
#define WIN(a) (sBase + ((a) & 0x7FFFFF))
#define MP1_OVLEVT 0x800C597A
#define MP2_BABY 0x800F93C4      // which of the star's places has Baby Bowser (-1: none)
#define MP2_BABY_STAR 0x800F8D12 // the star was his: he is where it was said to be

static s32 sBase;       // the other game's program (0: there is none)
static s32 sMp2;        // it is Mario Party 2's (1), not Mario Party's (0)
static s32 sScene, sSceneEvent;
// Everything this file keeps is the game's state, put back when an online minigame goes back a few frames, but for the sound
// library's (below), which is this computer's.
ROLLBACK_STATE_BEGIN
static s32 sSetup;      // its board's setup is running: 1 the board's scenery, 2 a new game's
static s32 sFresh = 1;  // a new game: its variables start anew
static s32 sEnding;     // the board's ending: the scene that comes when this one returns (-1: none, the title)
static s32 sInEvent;    // a space's event of MP1's runs
static s32 sEventRet;   // what a space's event said (bit 0: it has a part for after the scene it opened) ...
static s16 sEventSpace = -1; // whose event it was: its second part is that space's, wherever the player has got to
static s32 sLeft;       // ... and it did open one: MP3 forgets it while the board is away
extern s32 D_80105660_shared_board;
static u32 sTables[8];  // the board's tables of events (its own addresses made ours)
static s32 sTableCount;
static u8 sAsked[2];
static s32 sScene2;     // one of MP2's openings or endings runs

#include "ultimate_save.h"
void mpu_vm_new_game(void) {
    sFresh = 1;
}

s32 mpu_vm_on(void) {
    return mpu_board >= 1 && sBase != 0;
}

// The number of a model's part by its name (MP3's own, 0x68 bytes a part, its name first). MP1 only compares a sum of the
// first 23 letters, and one of its names is a letter pair short of the part it means (Peach's body, that Grab Bag hangs
// her bag on: hers and Daisy's lay loose in the middle of the scene): where a scene of MP1's finds none, by those letters.
s16 func_80011460_main(u8* name);
s32 strcmp(const char* a, const char* b);
RECOMP_PATCH s16 func_8002C834_main(u8* file, char* name) {
    const s32 count = *(s16*)(file + 0x10), sum = func_80011460_main((u8*)name);
    u8* parts = *(u8**)(file + 0x60);
    s32 i, k;
    for (i = 0; i < count; i++) if (*(s16*)(parts + i * 0x68 + 0x26) == sum && strcmp((char*)parts + i * 0x68, name) == 0) return i;
    if (sBase != 0 && !sMp2) {
        for (i = 0; i < count; i++) {
            for (k = 0; k < 23 && name[k] == (char)parts[i * 0x68 + k]; k++) if (name[k] == 0) return i;
            if (k == 23) return i;
        }
    }
    return -1;
}

// The line of a scene's picture that stays where it is when it is zoomed to fill a wide window: low in an opening or an
// ending, where the characters stand over the players' panels, and else the middle.
extern s32 omovl;
f32 mpu_picture_line(void) {
    return mpu_vm_on() && omovl == 0x48 && (sScene == 0x62 || sScene2) ? 192.0f : 120.0f;
}

static s32 sMiniOn, sMiniGame;
static s32 sToys;         // Mecha-Marathon's pictures read since the scene came
// The size of the models, which the background says: 0.1 on every board. MP1's scenes also have ones without a background
// (Eternal Star's flight), where MP3's answer would be 1.
extern s32 omovl;
extern f32* D_80101248_shared_board;
extern s32* D_80101244_shared_board; // (this one is cleared when it goes)
RECOMP_PATCH f32 MBBackMdlScaleGet(void) {
    if (D_80101244_shared_board == NULL && mpu_vm_on() && !sMp2 && omovl == 0x48) return 0.1f;
    if (D_80101248_shared_board == NULL) return 1.0f;
    return D_80101248_shared_board[5];
}

// --- The scenes ------------------------------------------------------------------------------------------------------

// MP1's func_800587EC(overlay, event, the way the board closes) as a space's event calls it: MP3's own way to leave the
// board for a scene and come back to the turn where it was, to an event of this board's overlay that runs theirs.
void vm_call_scene4(s32 overlay, s16 event, s16 stat, s16 how) {
    mpu_vm_log(1, overlay, event);
    sScene = overlay;
    sSceneEvent = event;
    sLeft = 1;
    func_800FF794_shared_board(-2, SCENE_EVENT, stat, how);
}
void vm_call_scene(s32 overlay, s16 event, s16 stat) {
    vm_call_scene4(overlay, event, stat, 0);
}

// Chance Time of any of the games (MP1's overlay 1, MP2's 0x34), on any board: a scene like theirs. Its program is
// opened once the board is gone, and the board's number is one of that game's while it runs.
static s32 sGuest;      // the game whose Chance Time comes (0: none)
static s32 sGuestBowser; // it is MP2's Bowser space (its overlay 0x53) that comes
static s32 sGuestOn, sGuestBoard;
static s8 sTurnOf = -1; // whose turn it is, while MP2's Bowser is at the one the Bowser Phone called him to
static s32 sMini = -1;  // it is a minigame of theirs, this overlay of it (mpu_vm_minigame)
static s32 sMiniOn;     // ... and runs
// MP2's results after a game: its runners go along the rows, flat pictures, and its box is over the numbers. Zoomed with the
// picture behind them the first ran out of the top.
// Nor MP1's Chance Time: its blocks went out of the top.
s32 mpu_flat_scene(void) {
    return mpu_vm_on() && !sMiniOn && (sScene == (sMp2 ? 0x51 : 0x64) || (!sMp2 && sScene == 1));
}
static s32 sGuestLast5; // it is the last five turns' that comes (mpu_vm_last5)
static s32 sGuestBoo; // it is MP1's Boo (its scene 0x65), on a board of MP2's or MP3's (Board Changes: Boo)
static s32 sGuestScene; // it is this scene of MP1's (what its hidden block had: 0x60 Koopa Troopa, 0x45 Bowser)
void mpu_vm_guest(s32 game) {
    sGuest = game;
    sGuestScene = 0;
    sGuestBowser = sGuestLast5 = sGuestBoo = 0;
    sMini = -1;
}
void mpu_vm_guest_bowser(void) {
    mpu_vm_guest(2);
    sGuestBowser = 1;
}
// MP1's Boo where one of MP2's or MP3's is passed: the board is left for his scene as MP1's own event does it (vm_call_scene4),
// and comes back to the walk. His picture is one of MP1's boards': one like this board.
s32 mpu_vm_boo_on(void) {
    return mpu_boo_own && mpu_board < 7;
}
void mpu_vm_boo(void) {
    mpu_vm_guest(1);
    sGuestBoo = 1;
    mpu_vm_log(1, 0x65, 0);
    func_800FF794_shared_board(0x48, SCENE_EVENT, 1, 0);
}
void mpu_vm_hidden_scene(s32 scene) {
    mpu_vm_guest(1);
    sGuestScene = scene;
    mpu_vm_log(1, scene, 0);
    func_800FF794_shared_board(0x48, SCENE_EVENT, 1, 0);
}
static s32 boo_board(void) {
    static const u8 mp3[6] = { 5, 2, 3, 0, 4, 4 }, mp2[6] = { 3, 2, 0, 7, 0, 6 };
    return 7 + (sGuestBoard < 1 ? mp3[GwSystem.current_board_index % 6] : mp2[sGuestBoard - 1]);
}
// The last five turns, an MP1 or MP2 board's own scene (Koopa Troopa's, 0x3F; MP2's, 0x40) in place of MP3's roulette.
s32 mpu_vm_last5(void) {
    if (mpu_board < 1 || mpu_board > 14) return 0;
    mpu_vm_guest(mpu_board >= 7 ? 1 : 2);
    sGuestLast5 = 1;
    return 5; // (SCENE_EVENT)
}
void func_8001766C_main(void);

// --- Their minigames -------------------------------------------------------------------------------------------------
//
// A minigame of MP2's is a scene like the others: its own code, on MP3's engine. Its messages ("START!", "FINISH!", who
// won, the time) are its game's own code too, run once a frame here as its main loop does. What it gives goes back as the
// helper programs' results do (mpu_vm_mini_done, ultimate_menu.c).
#define MP2_MES 0x80068E64
#define MP1_MES 0x800759C4
#define MP1_PLAYER(k) (0x800F32B0 + (k) * 0x30)
#define MP2_CHALLENGER 0x800F8D1C
#define MP2_OPPONENTS 0x800F8D1A
#define MP2_DUEL_WON 0x800FC880
s32 mpu_vm_rules(void);
static s32 sMiniGame; // its number
static s16 sTheatre = -1; // Slot Machine's (vm_model_flags)
static s32 sMiniRules; // it starts with its page of rules
static s32 sDuelRules; // (MP2's duels have none: the Goomba tells them; not with the minigames' pages' Skip Instructions, rules -1)
s32 mpu_vm_in_minigame(void) { return sMiniOn; }
// Log Jam, The Beat Goes On and Rockin' Raceway, MP2's Saber Swipes, Mushroom Brew and Rock, Paper, Mario take a press only if it is A, B or Z and nothing
// else in that frame. A button bound to two of the N64's (Z on the left shoulder, which is L too) was a wrong one there.
u16 mpu_buttons_asked(void) {
    const s32 exact = sMiniOn ? sMp2 && (sMiniGame == 201 || sMiniGame == 202 || sMiniGame == 205) : omovl == 0x13 || omovl == 0x20 || omovl == 0x2C;
    return exact ? 0xF000 : 0xFFFF; // (A, B, Z and START)
}
static s16 sMiniCoins[4], sMiniStars[4]; // what each has as it starts
static s32 sTrackIn, sTrackInNext; // the speedrun: it must be driven in less than this many thirtieths of a second (0: its own minute)
static s32 sTrack, sTrackNext; // which of the five courses of MP2's Driver's Ed, from 0: its next one only (Free Play)
void mpu_vm_drivers_course(s32 track, s32 in) { sTrackNext = track; sTrackInNext = in; }
static s32 ends_early(void);
static s32 sLongRules, sLongNext; // the speedrun's, for the next one only
// Challenges' Driver's Ed (1) and Hot Rope Jump (2), for the next one only; what they came to is told (ultimate_challenge.inl).
static s32 sChallenge, sChallengeNext;
void mpu_vm_challenge(s32 which) { sChallengeNext = which; }
void mpu_vm_next_clear(void) { sLongNext = sChallengeNext = sTrackNext = sTrackInNext = 0; }
void mpu_challenge_told(s32 what, s32 value); // 0 the swings so far, 1 the last of them, 2 the drive in thirtieths of a second (-1: not finished)
void mpu_vm_minigame(s32 game, s32 overlay, s32 id, s32 rules) {
    sLongRules = sLongNext;
    sLongNext = 0;
    sChallenge = sChallengeNext;
    sChallengeNext = 0;
    sTrack = sTrackNext;
    sTrackNext = 0;
    sTrackIn = sTrackInNext;
    sTrackInNext = 0;
    mpu_vm_guest(game);
    sMini = overlay;
    sMiniGame = id;
    sMiniRules = id < 200 && rules > 0 && mpu_vm_rules();
    sDuelRules = rules >= 0;
    if (sMiniRules) sMini = game == 1 ? 0x6F : id < 0x1E ? 0x5F : 0x60; // (its page of rules, which goes on to the game)
}
// A sprite's flags. Mecha-Marathon sets them for the sprite -1 too, a byte before the list: nobody's in MP2, the memory's
// own in MP3.
void func_80032FC0_main(s16 n, u16 off, u16 on);
void vm_sprite_flags(s16 n, u16 off, u16 on) {
    if (n >= 0) func_80032FC0_main(n, off, on);
}
// An object of a minigame's scene: MP1's Pipe Maze puts motions 13 and 14 in a list it asks to have five.
omObjData* vm_object(s16 priority, u16 models, u16 motions, s16 group, omObjFunc func) {
    omObjData* o = omAddObj(priority, models, motions == 0 ? 0 : motions < 16 ? 16 : motions, group, func);
    *(u16*)((u8*)o + 0x44) = motions;
    return o;
}
// The processor's clock (some of MP1's minigames start their random numbers with it): as many counts as a console's would
// have run for the game's frames, the same on every computer of a match (engines/mp1/patches/determinism.c).
extern u32 frame_refreshes; // (patches/frame_facts.c)
s32 mpu_vm_clock(u32* refreshes); // (ultimate_vm.cpp) whether a match is on
u32 vm_count(void) {
    return frame_refreshes * 781250u;
}
// How a song's channel is (four words). Move to the Music puts its beat right by the song, which each computer of a match
// plays in its own time: there it finds what it last found, and counts in frames alone (engines/mp2/patches/netplay.c).
void func_80003BF4_main(s32 song, u8 channel, s32* to);
void vm_channel(s32 song, u8 channel, s32* to) {
    func_80003BF4_main(song, channel, to);
    if (sMiniOn && sMp2 && sMiniGame == 18 && mpu_vm_clock(&frame_refreshes)) to[2] = VM16(0x8010D720);
}
// MP1's sprites: the place of one it works on itself (its own record of it: ultimate_vm.cpp theirs, Sprites), and where a
// place of the scene is in the picture (its way leaves the sprite's depth alone).
// MP3 works a sprite's place out again only when its group says something changed (+0xC), which its own functions see to:
// here every frame for the groups a scene has asked about.
static u8 sOwnSprites[256];
static void own_sprites(void) {
    s32 k;
    for (k = 0; k < 256; k++) {
        u8* group = sOwnSprites[k] ? *(u8**)(0x800CDD70 + k * 4) : NULL;
        if (group != NULL) *(s32*)(group + 0xC) = 1;
    }
}
u32 vm_sprite1(s16 group, s16 n) {
    sOwnSprites[group & 255] = 1;
    return (u32)HuSprGet(group, n) - 0x80000000 + 0x9B000000;
}
void func_80054B1C_main(s16 group, s16 n, s16 camera, f32 x, f32 y, f32 z);
s32 camera_view_split(s32 left, s32 right);
f32 camera_view_split_x(f32 middle, f32 x);
extern HuCamera* gCameraList;
void vm_sprite_at1(s16 group, s16 n, s16 camera, f32 x, f32 y, f32 z) {
    u8* s = (u8*)HuSprGet(group, n);
    const u32 depth = *(u32*)(s + 0x44);
    HuCamera* c = &gCameraList[camera];
    func_80054B1C_main(group, n, camera, x, y, z);
    *(u32*)(s + 0x44) = depth;
    // (on a half or a quarter of a split screen, which a wide window moves out: with it)
    if (camera_view_split((s32)c->screenLeft, (s32)c->screenRight)) *(f32*)(s + 0x48) = camera_view_split_x(c->screenPos.x / 4.0f, *(f32*)(s + 0x48));
}
// ... and as big as it is from there. That size takes the sprite's own size's place in MP1; MP3 has the two beside each
// other and shows their product, which grew with each frame where a scene then makes the size it finds larger or smaller.
void func_80054EE0_main(s16 group, s16 n, s16 camera, f32 x, f32 y, f32 z);
void vm_sprite_sized1(s16 group, s16 n, s16 camera, f32 x, f32 y, f32 z) {
    f32* s = (f32*)HuSprGet(group, n);
    s[0x60 / 4] = s[0x50 / 4]; // (when it is behind the camera the size stays as it was)
    s[0x64 / 4] = s[0x54 / 4];
    func_80054EE0_main(group, n, camera, x, y, z);
    s[0x50 / 4] = s[0x60 / 4];
    s[0x54 / 4] = s[0x64 / 4];
    s[0x60 / 4] = s[0x64 / 4] = 1.0f;
}
// MP1's effects: its own player of them runs in the window (its bank, its little programs of volume and pitch, who gives way
// to whom). What that one plays them on, the library's sound player, is in MP3 too, for its own effects (func_8006D3D0_main
// to func_8006DD40_main). It works on the one player in its synthesizer's record; MP1's is a second one beside it, put there
// for as long as a call of MP1's or its turn in the sound's thread takes. It is made once and stays, with its memory outside
// the window, as that thread works on it.
#define MP1_ROM 0x4000000
#define MP1_FX_BANK (MP1_ROM + 0x1832AE0) // (the first of its two sets of sounds, with 81 songs)
#define MP1_FX_BANK2 (MP1_ROM + 0x1BB8460) // (the second, with 7 songs: second_set)
#define SNDP_SIZE 0x54
#define SYN_SNDP (*(void**)(*(u8**)0x800A2884 + 0xC))
ROLLBACK_STATE_END
static u8 sSndp[SNDP_SIZE + 0xC] __attribute__((aligned(16)));
static u8 sSndpHeap[0x4000] __attribute__((aligned(16)));
static u8 sVoices[0xA00] __attribute__((aligned(16))); // Waluigi's and Daisy's voices in MP1's minigames
ROLLBACK_STATE static u8 sSndpMemory[0x28000] __attribute__((aligned(16))); // (MP1's player: its records, which are the game's, and its bank)
ROLLBACK_STATE static u32 sSndpUsed;
static s32 sSndpSounds; // how many it has (0: not made yet)
void func_8006D3D0_main(void* sndp, void* config);
s32 func_8006D4E8_main(void* sndp); // its turn in the sound's thread
s16 mpu_sndp_allocate(void* sound) asm("alSndpAllocate");
void mpu_sndp_free(s16 id) asm("alSndpDeallocate");
void func_8006DD40_main(s16 id); // which one the next calls are for
void func_8006DAB0_main(void);
void func_8006DCE0_main(void);
s32 func_8006D3A0_main(void);
void func_8006DBE0_main(f32 pitch);
void func_8006DC40_main(s16 id, u8 priority);
void func_8006DC80_main(s16 volume);
void func_8006DB80_main(u8 pan);
void func_8006DB20_main(u8 mix);
void func_80077250_main(void* heap, void* base, s32 size);
#define SNDP(call) do { void* own = SYN_SNDP; SYN_SNDP = sSndp; call; SYN_SNDP = own; } while (0)
void* vm_sndp_memory(u32 size) {
    void* p = sSndpMemory + sSndpUsed;
    if (size == SNDP_SIZE) return sSndp;
    size = (size + 15) & ~15;
    if (sSndpUsed + size > sizeof(sSndpMemory)) return NULL;
    sSndpUsed += size;
    return p;
}
void vm_sndp_read(u32 rom, u8* to, s32 size) {
    for (; size > 0; size -= 0x4000, rom += 0x4000, to += 0x4000) dmaRead(rom, to, size > 0x4000 ? 0x4000 : (size + 7) & ~7);
}
// MP1's own player of effects took a turn each screen refresh, in its sound's thread; here the game's thread gives it two a
// picture, and what the second one asks of the library is put half a picture later (millionths of a second).
static s32 sSndpLater;
static s32 sndp_turn(void* sndp) {
    const s32 later = sSndpLater;
    s32 n;
    sSndpLater = 0;
    SNDP(n = func_8006D4E8_main(sndp));
    sSndpLater = later;
    return n;
}
typedef struct AlLink { struct AlLink *next, *prev; } AlLink;
typedef struct { AlLink node; s32 delta; u32 event[4]; } AlEvent;
#define AL_LINK ((void (*)(void*, void*))0x800771FC)
#define AL_UNLINK ((void (*)(void*))0x8007721C)
// The library's own (alEvtqPostEvent: a list of what is to happen, each so long after the one before it), but for that.
RECOMP_PATCH void alEvtqPostEvent(ALEventQueue* q, ALEvent* ev, ALMicroTime delta) {
    AlLink* queue = (AlLink*)q;
    const u32* event = (const u32*)ev;
    const u32 mask = osSetIntMask(1);
    AlEvent* e = (AlEvent*)queue[0].next; // (the free ones)
    AlLink* at;
    s32 k, last;
    if (e == NULL) {
        osSetIntMask(mask);
        return;
    }
    AL_UNLINK(e);
    for (k = 0; k < 4; k++) e->event[k] = event[k];
    if (sSndpLater != 0 && (u8*)queue >= sSndp && (u8*)queue < sSndp + SNDP_SIZE && delta != 0x7FFFFFFF) delta += sSndpLater;
    last = delta == 0x7FFFFFFF;
    for (at = queue + 1; at != NULL; at = at->next) {
        AlEvent* next = (AlEvent*)at->next;
        if (next == NULL) {
            e->delta = last ? 0 : delta;
            AL_LINK(e, at);
            break;
        }
        if (delta < next->delta) {
            e->delta = delta;
            next->delta -= delta;
            AL_LINK(e, at);
            break;
        }
        delta -= next->delta;
    }
    osSetIntMask(mask);
}
// MP3's effects ask for a new place for each note, and give the last one's back only if they stopped it themselves. MP2's have
// notes that end of themselves with another after them (799 and 809, on the boards): each kept its place for good, and with
// none of the fourteen left no effect was heard any more. The voice that asks (its sound is in its own record) gives its
// silent one back first.
typedef struct { u8 voice[0x1C]; void* sound; s16 priority; f32 pitch; s32 state; s16 vol; u8 pan, mix; } SndpPlace;
RECOMP_PATCH ALSndId alSndpAllocate(ALSound* sound) {
    u8* sndp = SYN_SNDP;
    SndpPlace* place = *(SndpPlace**)(sndp + 0x40);
    const s32 count = *(s32*)(sndp + 0x44);
    s32 k;
    if (sndp != sSndp) for (k = 0; k < count; k++) if (place[k].sound == sound && place[k].state == 0) place[k].sound = NULL;
    for (k = 0; k < count; k++, place++) {
        if (place->sound != NULL) continue;
        place->sound = sound;
        place->priority = 5;
        place->state = 0;
        place->pitch = 1.0f;
        place->pan = 0x40;
        place->mix = 0;
        place->vol = 32767 * ((u8*)sound)[0xD] / 127;
        return k;
    }
    return -1;
}
void vm_sndp_deallocate(void* sndp, s16 id);
NETPLAY_STATE static u8 sSndpTaken[32];
void vm_sndp_new(void* sndp, s32* config) {
    s16 k;
    for (k = 0; k < 32; k++) if (sSndpTaken[k]) vm_sndp_deallocate(sndp, k); // (MP1's player begins anew)
    if (sSndpSounds == 0) {
        SNDP(func_8006D3D0_main(sndp, config));
        *(void**)(sSndp + 8) = (void*)sndp_turn;
        sSndpSounds = config[0];
    }
}
// Whose turn is next in the sound's thread, and when: MP3's looks at its three players only (its effects', its music's and
// its jingles'), not at the list of all; MP1's effects are a fourth.
RECOMP_PATCH s32 func_8006BD3C_main(u8** next) {
    u8* syn = *(u8**)0x800A2884;
    const s32 now = *(s32*)(syn + 0x2C);
    u8* all[4];
    s32 k, first = 0x7FFFFFFF;
    all[0] = *(u8**)(syn + 0xC);
    all[1] = *(u8**)(syn + 4);
    all[2] = *(u8**)(syn + 8);
    all[3] = sSndpSounds != 0 ? sSndp : NULL;
    if (all[3] != NULL && *(u32*)(sSndp + 0x10) - (u32)now + 0x8000 > 0x18000) *(s32*)(sSndp + 0x10) = now; // (the sound began anew)
    *next = NULL;
    for (k = 0; k < 4; k++) {
        if (all[k] == NULL || *(s32*)(all[k] + 0x10) - now >= first) continue;
        first = *(s32*)(all[k] + 0x10) - now;
        *next = all[k];
    }
    return *(s32*)(*next + 0x10);
}
// Whether one still plays is the sound thread's to say, each computer's in its own time: MP1's player gave its voices away in
// another order on each, and a number of one kept by a minigame parted two copies of a match (Tug o' War). In a match it is
// reckoned from the sound's own length (its envelope's attack, decay and release, in millionths of a second) and the game's
// frames, a little longer than it takes: the same on every copy.
typedef struct { s32 left, release; f32 pitch; u32 from; u8 how; } SndpClock; // (how: 0 over, 1 playing, 2 its release; left < 0 and playing: it repeats)
NETPLAY_STATE static SndpClock sSndpClock[32];
// The numbers MP1 has are the lowest free by that reckoning; the library's own are this computer's affair.
NETPLAY_STATE static s16 sSndpNow; // the one the next calls are for
static s16 sSndpReal[32]; // the library's number + 1, 0 none
static u8 sSndpLeft[32]; // the library's: given back by MP1 before it was over
// What MP1 has asked of each of its numbers, and what of that this computer's library has been told. A frame an online
// minigame plays again (the engine's netplay/rollback.h) tells it nothing; where that frame came out otherwise than the
// first time, mpu_vm_sounds_put_right tells the library after it.
typedef struct {
    void* sound;
    u32 from; // the frame it was started
    f32 pitch;
    s16 volume;
    u8 pan, mix, priority;
    u8 how; // 1 started, 2 stopped
    u8 set; // which of them were given: 1 the pitch, 2 its volume, 4 the pan, 8 the mix, 16 the priority
} SndpAsked;
ROLLBACK_STATE static SndpAsked sSndpAsked[32];
static SndpAsked sSndpTold[32];
s32 mpu_rb_fx(s32 kind, s32 id, s32 option, s32 voice); // src/game/netplay.cpp
#define PLAYED_AGAIN() mpu_rb_fx(0, 0, 0, 0)
#define ASK(n, field, value, bit) do { \
        sSndpAsked[(n) & 31].field = value; \
        sSndpAsked[(n) & 31].set |= bit; \
        if (PLAYED_AGAIN()) return; \
        sSndpTold[(n) & 31] = sSndpAsked[(n) & 31]; \
    } while (0)
#define SNDP_NOW (&sSndpClock[sSndpNow & 31])
// The library's current one is MP1's: 0 when that has none.
static s32 sndp_real(void) {
    const s16 real = sSndpReal[sSndpNow & 31];
    if (real != 0) SNDP(func_8006DD40_main(real - 1));
    return real;
}
static void sndp_left(void) {
    s32 k, n;
    for (k = 0; k < 32; k++) {
        if (!sSndpLeft[k]) continue;
        SNDP(func_8006DD40_main(k));
        SNDP(n = func_8006D3A0_main());
        if (n == 0) {
            sSndpLeft[k] = 0;
            SNDP(mpu_sndp_free(k));
        }
    }
}
static s32 sndp_clock(SndpClock* c) {
    f32 gone = (f32)(frame_refreshes - c->from) * 16667.0f;
    c->from = frame_refreshes;
    if (c->how == 1 && c->left >= 0) {
        gone *= c->pitch;
        if (gone >= (f32)c->left) { c->how = 2; c->left = c->release; }
        else c->left -= (s32)gone;
    } else if (c->how == 2) {
        if (gone >= (f32)c->left) c->how = 0;
        else c->left -= (s32)gone;
    }
    return c->how;
}
// The library's own of a number of MP1's is given back: at once, or when it is over.
static void sndp_give_back(s16 id) {
    const s16 real = sSndpReal[id & 31];
    s32 n;
    sSndpReal[id & 31] = 0;
    if (real == 0) return;
    SNDP(func_8006DD40_main(real - 1));
    SNDP(n = func_8006D3A0_main());
    if (n != 0) {
        SNDP(func_8006DCE0_main());
        sSndpLeft[real - 1] = 1;
    } else SNDP(mpu_sndp_free(real - 1));
}
s16 vm_sndp_allocate(void* sndp, void* sound) {
    s16 n, real;
    const s32* envelope = *(s32**)sound; // (attack, decay, release)
    SndpClock* c;
    const s32 again = PLAYED_AGAIN();
    if (!again) sndp_left();
    for (n = 0; n < 32 && n < sSndpSounds && sSndpTaken[n]; n++) {}
    if (n >= 32 || n >= sSndpSounds) return -1;
    sSndpAsked[n] = (SndpAsked){ sound };
    if (!again) {
        if (sSndpReal[n] != 0) sndp_give_back(n);
        SNDP(real = mpu_sndp_allocate(sound));
        sSndpReal[n] = real >= 0 && real < 32 ? real + 1 : 0;
        sSndpTold[n] = sSndpAsked[n];
    }
    sSndpTaken[n] = 1;
    c = &sSndpClock[n];
    c->how = 0;
    c->pitch = 1.0f;
    c->left = envelope[1] < 0 ? -1 : envelope[0] + envelope[1];
    c->release = (envelope[2] > 0 ? envelope[2] : 0) + 100000; // (three frames more)
    return n;
}
void vm_sndp_deallocate(void* sndp, s16 id) {
    sSndpTaken[id & 31] = 0;
    sSndpAsked[id & 31] = (SndpAsked){ NULL };
    if (PLAYED_AGAIN()) return;
    sSndpTold[id & 31] = sSndpAsked[id & 31];
    sndp_give_back(id);
}
void vm_sndp_set(void* sndp, s16 id) { sSndpNow = id; }
s16 vm_sndp_get(void* sndp) { return sSndpNow; }
// An effect just played has not begun until the sound's thread has had its turn: MP1's player, which here asks in the same
// frame, took it for one that is over and gave its voice away. It counts as playing until then.
static u8 sSndpBegins[32];
void vm_sndp_play(void* sndp) {
    sSndpBegins[sSndpNow & 31] = 16;
    SNDP_NOW->how = 1;
    SNDP_NOW->from = frame_refreshes;
    sSndpAsked[sSndpNow & 31].from = frame_refreshes;
    ASK(sSndpNow, how, 1, 0);
    if (sndp_real()) SNDP(func_8006DAB0_main());
}
void vm_sndp_stop(void* sndp) {
    SndpClock* c = SNDP_NOW;
    if (sndp_clock(c) == 1) { c->how = 2; c->left = c->release; }
    ASK(sSndpNow, how, 2, 0);
    if (sndp_real()) SNDP(func_8006DCE0_main());
}
s32 vm_sndp_state(void* sndp) {
    s32 n = 0;
    u8* begins = &sSndpBegins[sSndpNow & 31];
    const s32 reckoned = sndp_clock(SNDP_NOW);
    if (sndp_real()) SNDP(n = func_8006D3A0_main());
    if (n != 0) *begins = 0;
    else if (*begins != 0) { (*begins)--; n = 1; }
    return mpu_vm_clock(&frame_refreshes) ? reckoned : n;
}
void vm_sndp_pitch(void* sndp, f32 pitch) {
    sndp_clock(SNDP_NOW);
    if (pitch > 0.0f) SNDP_NOW->pitch = pitch;
    ASK(sSndpNow, pitch, pitch, 1);
    if (sndp_real()) SNDP(func_8006DBE0_main(pitch));
}
void vm_sndp_priority(void* sndp, s16 id, u8 priority) { ASK(id, priority, priority, 16); if (sSndpReal[id & 31]) SNDP(func_8006DC40_main(sSndpReal[id & 31] - 1, priority)); }
void vm_sndp_volume(void* sndp, s16 volume) { ASK(sSndpNow, volume, volume, 2); if (sndp_real()) SNDP(func_8006DC80_main(volume)); }
void vm_sndp_pan(void* sndp, u8 pan) { ASK(sSndpNow, pan, pan, 4); if (sndp_real()) SNDP(func_8006DB80_main(pan)); }
void vm_sndp_mix(void* sndp, u8 mix) { ASK(sSndpNow, mix, mix, 8); if (sndp_real()) SNDP(func_8006DB20_main(mix)); }
// Once a frame in a match, after what was played again (patches/netplay.c).
void mpu_vm_sounds_put_right(void) {
    const s16 now = sSndpNow;
    s16 k, real;
    if (sSndpSounds == 0) return;
    for (k = 0; k < 32; k++) {
        const SndpAsked* a = &sSndpAsked[k];
        SndpAsked* t = &sSndpTold[k];
        const s32 off = (s32)(a->from - t->from);
        if (a->sound == t->sound && a->how == t->how && a->from == t->from && a->pitch == t->pitch && a->volume == t->volume &&
            a->pan == t->pan && a->mix == t->mix && a->priority == t->priority && a->set == t->set) continue;
        if (a->sound != t->sound || a->how < t->how || (a->how != 0 && t->how != 0 && (off > 20 || off < -20))) {
            sndp_give_back(k); // another sound than the one heard
            if (a->sound != NULL) {
                SNDP(real = mpu_sndp_allocate(a->sound));
                sSndpReal[k] = real >= 0 && real < 32 ? real + 1 : 0;
            }
            t->how = 0;
        }
        sSndpNow = k;
        if (sndp_real()) {
            if (a->set & 16) SNDP(func_8006DC40_main(sSndpReal[k] - 1, a->priority));
            if (a->set & 1) SNDP(func_8006DBE0_main(a->pitch));
            if (a->set & 2) SNDP(func_8006DC80_main(a->volume));
            if (a->set & 4) SNDP(func_8006DB80_main(a->pan));
            if (a->set & 8) SNDP(func_8006DB20_main(a->mix));
            if (a->how == 1 && t->how == 0 && sndp_clock(SNDP_NOW) == 1) SNDP(func_8006DAB0_main());
            if (a->how == 2 && t->how == 1) SNDP(func_8006DCE0_main());
        }
        *t = *a;
    }
    sSndpNow = now;
}
ROLLBACK_STATE_BEGIN
// MP1 has two sets of songs and effects, each numbered from its own start. Its menus, a board's story after the game (0x41)
// and the results (0x64) are the second's (omOvlGotoEx, 0x800C599E); everything else the first's.
static s32 sSoundSet;
static s32 second_set(void) {
    return !sMiniOn && (sScene == 0x41 || sScene == 0x61 || sScene == 0x63 || sScene == 0x64 || (sScene >= 0x66 && sScene <= 0x68) || sScene == 0x81);
}
static void mp1_sounds(s32 set) {
    s32 k;
    for (k = 0; k < 32; k++) if (sSndpTaken[k]) vm_sndp_deallocate(NULL, k); // (the last scene's)
    // (the second's records have a place of their own: what fades out of the one set as the other begins still reads its own)
    sSndpUsed = set ? sizeof(sSndpMemory) - 0x6000 : 0;
    if (sSndpSounds == 0) func_80077250_main((void*)WIN(0x800CDAA8), sSndpHeap, sizeof(sSndpHeap));
    sSoundSet = set;
    VM32(0x800C1888) = set ? MP1_FX_BANK2 : MP1_FX_BANK;
    k = mpu_vm_call(0x8000D65C, 0, 0, 0);
    VM16(0x800C5976) = 1;
    mpu_vm_log(32, k, sSndpUsed);
    mpu_vm_log(33, sSndpSounds, 0);
}
// The same for a board of MP1's and its scenes, and its player's turn once a frame while one is on (from frame_facts.c, as a sound
// goes on when the scene that began it is over; a minigame has its own, mini_messages).
static void windows_hidden(void);
static void board_sounds(void) {
    s32 k;
    if (sMp2) return;
    for (k = 0; k < 13; k++) VM16(0x800F0A08 + k * 2) = 0x7F; // (each voice's level: its omMain's doing, 0x800603F0; what fades starts there)
    VM32(0x802F0060) = (u32)sVoices; // (mpu_vm_who.h's records)
    mp1_sounds(0);
}
// Its effects fade by an object its program makes as it starts, which a board here never had: the boulder of DK's Jungle
// Adventure rolled on in the ears for good. The same done here (0x800608EC): each of its thirteen voices, its own volume
// less a part a frame, then stopped.
NETPLAY_STATE static f32 sFadeAt[13], sFadeBy[13];
static void board_fade(s32 held, s32 frames) {
    if (held < 0 || held >= 13 || mpu_vm_call(0x800115C8 | 1, held, 0, 0) == 0) return;
    sFadeAt[held] = VM16(0x800F0A08 + held * 2);
    if (sFadeAt[held] < 1.0f) sFadeAt[held] = 1.0f; // (0 is none here: a silent one is still stopped, as there)
    sFadeBy[held] = frames > 0 ? sFadeAt[held] / frames : sFadeAt[held];
}
static void fades_turn(void) {
    s32 k;
    for (k = 0; k < 13; k++) {
        if (sFadeAt[k] <= 0.0f) continue;
        if (mpu_vm_call(0x800115C8 | 1, k, 0, 0) == 0) sFadeAt[k] = 0.0f; // (over by itself)
        else if ((sFadeAt[k] -= sFadeBy[k]) > 0.0f) mpu_vm_call(0x800123DC | 1, k, (s32)sFadeAt[k], 0);
        else {
            mpu_vm_call(0x800123DC | 1, k, 0, 0);
            mpu_vm_call(0x800117AC | 1, k, 0, 0);
            sFadeAt[k] = 0.0f;
        }
    }
}
static void effects_turn(void) {
    s32 k;
    fades_turn();
    mpu_vm_call(0x8000EC14, 0, 0, 0);
    sSndpLater = 16667;
    mpu_vm_call(0x8000EC14, 0, 0, 0);
    sSndpLater = 0;
    for (k = 0; k < 6; k++) VM16(0x800D89B2 + k * 2) = -1; // (six kinds of effect start once a picture: which have)
}
void mpu_lamp_song_watch(void);
void mpu_vm_sounds(void) {
    mpu_lamp_song_watch();
    if (sBase != 0 && !sMp2 && !sMiniOn && sSndpSounds != 0 && omovl >= 0x47 && omovl <= 0x53) effects_turn();
    else if (!sMiniOn && sSndpSounds != 0) { // (what still sounds when its board is left, a machine's hum, had nobody to end it)
        s32 k;
        for (k = 0; k < 32; k++) if (sSndpTaken[k]) vm_sndp_deallocate(NULL, k);
    }
    if (sBase != 0 && !sMp2) windows_hidden();
}
// What the games' own pages of rules settle as a minigame starts. Some 2 vs. 2 games want a place for each player, 0 and 1
// for the one team, 2 and 3 for the other, which of two is by chance: MP2's (func_80108170) Toad Bandstand, Sky Pilots,
// Speed Hockey, Looney Lumberjacks and Torpedo Targets, MP1's (func_800F9E64) Deep Sea Divers. MP1's Key-pa-Way and
// Running of the Bulb draw who begins with the key or the bulb; its three Bumper Ball Mazes are one scene.
// Its item minigames have the five prizes of a set its page of rules draws (a list of its item numbers): the ones a board
// can't give (the Bowser Bomb's, but on MP2's boards; the Item Pool's) are others in their place.
#define MP2_ITEMS 0x800CAFD8
static const u16 sItemSets[4][5] = { { 4, 6, 7, 8, 9 }, { 2, 3, 4, 5, 7 }, { 0, 1, 2, 3, 6 }, { 0, 1, 2, 5, 6 } };
static s32 sItemsOut; // by its numbers, 0 to 9
void mpu_vm_items(s32 out) { sItemsOut = out; }
static void items_kept(u32 at) {
    s32 i, k, n;
    for (i = 0; i < 5; i++) {
        if (!(sItemsOut >> VM16(at + i * 2) & 1)) continue;
        for (n = 0, k = VM16(at + i * 2); n < 10; n++) { // the next one that is in, and not there yet
            s32 j;
            k = (k + 1) % 10;
            for (j = 0; j < 5 && VM16(at + j * 2) != k; j++) {}
            if (!(sItemsOut >> k & 1) && j == 5) break;
        }
        for (; n == 10 && k < 20; k++) if (!(sItemsOut >> k % 10 & 1)) break; // (fewer than five are in: one twice)
        if (k < 20) VM16(at + i * 2) = k % 10;
    }
}
// MP2's duels without their rules: from where the Goomba sets off to tell them to where he is back in his place.
static void duel_rules(void) {
    static const struct { s32 scene; u32 from, to; } t[6] = {
        { 0x3F, 0x801034CC, 0x80103634 }, { 0x42, 0x80103814, 0x801039AC }, { 0x44, 0x8010388C, 0x80103A24 },
        { 0x46, 0x801035C4, 0x8010375C }, { 0x48, 0x801035E8, 0x80103780 }, { 0x4A, 0x80103960, 0x80103AF8 },
    };
    s32 k;
    if (!sMp2 || sMiniGame < 200 || sDuelRules) return;
    for (k = 0; k < 6; k++) {
        if (t[k].scene != sScene || (VM32(t[k].from) & 0xFFFF0000) != 0x3C040000) continue; // (lui a0: his model)
        VM32(t[k].from) = 0x08000000 | (t[k].to & 0x0FFFFFFF) >> 2; // (j)
        VM32(t[k].from + 4) = 0;
    }
}
s32 mpu_longest_name(void); // (window_text.c)
static void boo_window(void) {
    // MP1's Boo asks from whom in a window six columns (of 12) wide: wider for names with their outfits. (li a2, 6)
    if (!sMp2 && sScene == 0x65 && (VM32(0x800F8ACC) & 0xFFFFFF00) == 0x24060000) {
        const s32 k = (mpu_longest_name() * 7 + 12 + 11) / 12; // (their choice's hand before them)
        VM32(0x800F8ACC) = 0x24060000 | (k > 6 ? k : 6);
    }
}
// The speedrun's person has the part that is theirs, whatever the dice or the page of rules gave: MP1's Running of the Bulb the one
// with the bulb, Deep Sea Divers the one in the water, MP2's Sky Pilots the one who steers; in Day at the Races the first pick.
static s32 run_person(void) { // (-1: none, or it isn't the speedrun)
    s32 k, who = -1;
    for (k = 0; k < 4 && (sLongRules & 4); k++) if (!(GwPlayer[k].stat & PLAYER_IS_CPU)) who = who < 0 ? k : 4;
    return who < 4 ? who : -1;
}
static void run_seat(void) {
    const s32 me = run_person(), which = (sMp2 ? 200 : 100) + sMiniGame;
    s32 k, want;
    if (me < 0) return;
    // (Bulb: 0 has it. Of a team's two the first is in the boat, and in the plane's front seat, which steers; the second dives, and flaps.)
    if (which == 211 && VM32(0x80108500) == 0x1040000E && VM32(0x80108544) == 0x02002021) { // (each one's rank: the highest picks first)
        VM32(0x80108500) = 0x1000000E; // (b: never by dice alone)
        VM32(0x80108540) = 0x3A020000 | me; // xori v0, s0, me
        VM32(0x80108544) = 0x2C420001; // sltiu v0, v0, 1
    }
    if (which != 146 && which != 150 && which != 231) return;
    want = which == 146 ? 0 : (GwPlayer[me].group & 2) | (which == 150);
    for (k = 0; k < 4; k++) if (GwPlayer[k].group == want) break;
    if (k == 4 || k == me) return;
    GwPlayer[k].group = GwPlayer[me].group;
    GwPlayer[me].group = want;
}
static void item_sets(void) {
    s32 i, k;
    duel_rules();
    run_seat();
    // MP1's Bumper Ball Mazes, only ever the first player's there: the scene loads the ball's puffs for nobody else, and
    // copied what wasn't there (a crash). (sltiu s4, v0, 1 -> li s4, 1)
    if (!sMp2 && (sMiniGame == 28 || sMiniGame == 37 || sMiniGame == 54) && VM32(0x800F6F04) == 0x2C540001) VM32(0x800F6F04) = 0x24140001;
    if (!sMp2 || sMiniGame < 1 || sMiniGame > 6) return;
    if (sScene == 0x5F || sScene == 0x60) { // (the page of rules, its overlay just loaded)
        for (i = 0; sItemsOut != 0 && i < 4; i++) items_kept((sScene == 0x5F ? 0x80113B50 : 0x801136F0) + i * 10);
    } else if (!sMiniRules) { // no page: a set drawn here
        i = rand8() & 3;
        for (k = 0; k < 5; k++) VM16(MP2_ITEMS + k * 2) = sItemSets[i][k];
        if (sItemsOut != 0) items_kept(MP2_ITEMS);
    }
    for (k = 0; k < 5; k++) mpu_vm_log(41, sItemsOut, VM16(MP2_ITEMS + k * 2));
}
static void mini_places(void) {
    s32 k, n[2] = { 0, 0 }, swap = rand8();
    if (sMiniRules) return; // (its page of rules does)
    if (!sMp2) {
        const s32 maze = sMiniGame == 28 ? 0x33 : sMiniGame == 37 ? 0x34 : sMiniGame == 54 ? 0x35 : 0;
        if (maze) for (k = 0x33; k <= 0x35; k++) mpu_vm_call(k == maze ? 0x800597DC : 0x8005982C, k, 0, 0);
        if (sMiniGame == 45 || sMiniGame == 46) {
            for (k = 0; k < 4; k++) GwPlayer[k].group = k == (swap & 3) ? 0 : ++n[0];
            return;
        }
    }
    if (sMp2 ? sMiniGame != 26 && sMiniGame != 31 && sMiniGame != 32 && sMiniGame != 66 && sMiniGame != 67 : sMiniGame != 50) return;
    for (k = 0; k < 4; k++) n[GwPlayer[k].group != 0]++;
    if (n[0] != 2) return;
    n[0] = n[1] = 0;
    for (k = 0; k < 4; k++) {
        s32 team = GwPlayer[k].group != 0;
        GwPlayer[k].group = team * 2 + (n[team]++ ^ (swap >> team & 1));
    }
}
// The lights MP1 starts each of its scenes with (its omMain): brighter than MP3's own and MP2's, which are the same.
void HmfLightMaxSet(s16 count);
void HmfLightColorSet(s16 light, u8 r, u8 g, u8 b);
void HmfLightDirSet(s16 light, f32 x, f32 y, f32 z);
static void mp1_lights(void) {
    HmfLightMaxSet(3);
    HmfLightColorSet(0, 255, 255, 255);
    HmfLightColorSet(1, 64, 64, 96);
    HmfLightDirSet(1, -100.0f, 100.0f, 100.0f);
    HmfLightColorSet(2, 32, 32, 32);
    HmfLightDirSet(2, 100.0f, 100.0f, 100.0f);
    HmfLightColorSet(3, 0, 0, 0);
    HmfLightDirSet(3, 100.0f, 100.0f, 100.0f);
}
void mpu_vm_records(s32 start); // (ultimate_vm.cpp)
// Their second random number (MP1's 0x800882D0, MP2's 0x800A4890): its own seed, from the dice as a scene opens, so that
// everyone in a match has the same. MP3's (0x8007B1E0) is only its sound mixer's, which steps it as sound is played: that
// one is out of the game's memory (mpu_sound_random).
static u32 sSeed;
u32 vm_random(void) {
    u32 x = sSeed * 4;
    sSeed = ((x + 2) * (x + 3)) >> 2;
    return sSeed;
}
s32 mpu_sound_random(void); // (ultimate_vm.cpp)
RECOMP_PATCH s32 func_8007B1E0_main(void) {
    return mpu_sound_random();
}
static u8 sMiniTeam[4];
static s8 sPractice; // 2: a practice round of a minigame of MP2's
// No messages (START, FINISH, who won) left of the scene before. The games' own clearing, which they only do as they are
// switched on, takes away what each of the eight is (its first byte) but not that it is there (its second): one that was
// still up when a page of rules ended would go on, with the pictures of somebody else.
static void messages_clear(void) {
    s32 k;
    mpu_vm_call(sMp2 ? 0x80068DAC : 0x8007590C, 0, 0, 0);
    for (k = 0; k < 8; k++) VM8((sMp2 ? 0x800F9571 + k * 0x74 : 0x800ED741 + k * 0x68)) = 0;
}
// What the screen is cleared with. Crazy Cutters sets black, and its picture stays two lines lower once its ground has
// shaken and broken, a black line over it (a television hid it): the sand's colour there.
static s32 sSand;
void vm_clear(s32 r, s32 g, s32 b) {
    sSand = sMiniOn && sScene == 0x23;
    if (sSand) r = 181, g = 140, b = 99;
    func_8001F38C_main(r, g, b);
}
static const char* const sWideNames[2] = { "\x82\x76\x82\x60\x82\x6B\x82\x74\x82\x68\x82\x66\x82\x68", "\x82\x63\x82\x60\x82\x68\x82\x72\x82\x78" }; // WALUIGI and DAISY, in the wide letters MP1 has names in
// The course a minigame of MP2's has, as its Mini-Game Coaster chooses it (its rules' page writes it too).
#define MP2_COURSE 0x800FA656
static void mini_open(void) {
    s32 k;
    sScene = sMini;
    sMini = -1;
    sMiniOn = 1;
    sToys = 0;
    sTheatre = -1;
    sPractice = 0;
    for (k = 0; k < 4; k++) sMiniCoins[k] = GwPlayer[k].coin, sMiniStars[k] = GwPlayer[k].star, sMiniTeam[k] = GwPlayer[k].group;
    if (!sMp2) {
        VM16(0x800ED5DE) = sMiniGame - 1;
        for (k = 0; k < 4; k++) VM16(MP1_PLAYER(k) + 8) = GwPlayer[k].coin, VM16(MP1_PLAYER(k) + 0xA) = 0;
        VM32(0x802F0060) = (u32)sVoices; // (mpu_vm_who.h's records)
        VM32(0x802F0068) = (u32)sWideNames;
        mpu_vm_own(0x8007590C, 0x8007BDE8, 0, sVmMp1Mini);
        messages_clear();
        mpu_vm_records(1);
        mini_places();
        mp1_sounds(0);
        return;
    }
    VM8(0x800F8C61) = 2; // (the language: English)
    VM16(0x800F93C8) = sMiniGame;
    if (sScene == 0x33) VM8(MP2_COURSE) = sTrack;
    VM16(0x800F9208) = D_800CC698_main; // (a battle's pot, which its page of rules tells)
    for (k = 0; k < 4; k++) VM16(0x800FD2C0 + k * 0x34 + 0xA) = VM16(0x800FD2C0 + k * 0x34 + 0xC) = 0;
    mini_places();
    mpu_vm_own(0x80068D24, 0x80072E20, sMiniGame <= 6, NULL);
    messages_clear();
    mpu_vm_records(1);
    if (sMiniGame >= 200) { // a board's duel: the one of group 0 against the one of group 1
        s32 a = 0, b = 1;
        for (k = 3; k >= 0; k--) {
            if (GwPlayer[k].group == 0) a = k;
            if (GwPlayer[k].group == 1) b = k;
        }
        VM16(0x800F93AA) = sMiniGame - 200;
        GwSystem.current_player_index = a;
        VM16(MP2_CHALLENGER) = 1 << a;
        VM16(MP2_OPPONENTS) = 1 << b;
        VM32(MP2_DUEL_WON) = -1;
        mpu_vm_call(0x800683BC, 0x17, 0, 0);
        mpu_vm_call(0x800683BC, 0x19, 0, 0);
    }
}
s32 HuMemHeapAllocPermSizeGet(void);
s32 HuMemHeapAllocTempSizeGet(void);
// A practice round of MP2's (its func_80079128, 80079294 and 80078A08): its label comes and goes, and R ends it.
s16 vm_anim_file(s32 id);
s16 InitEspriteSlot(s16 anim, u16 bank, u16 how);
void func_8000BBD4_main(u16 sprite, s16 x, s16 y);
void func_8000BBFC_main(u16 sprite, s16 alpha);
void func_8000BCC8_main(u16 sprite, s32 how);
f32 sindf(f32);
static s16 sRulesScene;
static u16 practice_label(void) {
    u16 sprite = InitEspriteSlot(vm_anim_file(0x900FB), 0, 1);
    func_8000BBFC_main(sprite, 0x100);
    func_8000BCC8_main(sprite, 1);
    func_8000BBD4_main(sprite, 0xA0, sScene == 0x18 || sScene == 0x11 ? 0x18 : sScene == 0x1A ? 0xC4 : 0xD8);
    return sprite;
}
static void practice_run(u16 sprite, s32 frame) {
    s32 k;
    func_8000BBFC_main(sprite, sindf((frame * 10) % 180) * 255.0f);
    for (k = 0; k < 4; k++) {
        if (*(u16*)(0x800D5558 + k * 2) & 0x10) *(s16*)0x800D530C = 1; // (the minigame ends)
    }
}
static void band_watch(void);
// Hot Bob-omb in the speedrun: the person blown up, there is no next round.
static void bomb_watch(void) {
    s32 me;
    if (!sMiniOn || !sMp2 || sMiniGame != 14 || !ends_early() || VM32(0x80106EE8) != 8 || (me = run_person()) < 0) return;
    if (VM16(0x80106F80 + me * 2) != 0 && VM32(0x80106E80) < 2) VM32(0x80106E80) = 2; // (its place, 3 to 1, given as it is blown up; the rounds so far)
}
// Driver's Ed in the speedrun: as its shorter time is over without the finish crossed, its own minute is over too.
static void drivers_watch(void) {
    s32 lab[20];
    if (!sMp2 || sScene != 0x33 || (sTrackIn == 0 && !sChallenge)) return;
    if (VM8(0x80108680) == 2 && VM16(0x80108682) == 800 && mpu_lab_get(lab) && (lab[17] >> 29 & 1)) VM8(0x801086DB) = 1; // (tests: over the finish)
    if (sTrackIn == 0) return;
    if (VM8(0x80108680) == 2 && VM8(0x801086DB) == 0 && VM16(0x80108682) >= sTrackIn && VM16(0x80108682) < 1800) VM16(0x80108682) = 1800;
}
// Hot Rope Jump in Challenges: MP2's own as on the Coaster (whoever else is out of it, it goes on until the first player is), on to
// a thousand swings. Its speeds come of a list, after so many swings the next (count, kind, the camera's, speed): here the list is one
// line that stays, whose speed is another one after every five, ten or fifteen swings, both by dice alone. All are between the game's own
// slowest and fastest. The flames, small and blue at first, grow big and orange with the first change as there, and shrink and grow
// again with each one after it (the list's third word: 0 small, 1 big; what they touch goes by it). Its counter stops at 255 and its number has two figures: we count on, and the number is hidden and shown by us out of the
// same figures, with MP1's stroke (its own Hot Rope Jump's) before the 1000.
#define ROPE_SWINGS 1000
#define ROPE_GOAL VM32(0x8010C110)
#define ROPE_STATE VM32(0x8010C114) // 3 it turns; 4 and up: it is over
#define ROPE_COUNT VM32(0x8010C144)
#define ROPE_LINE 0x8010C148 // the list's first line
#define ROPE_RUNS 0x80111150 // what turns it, its function at 0x14
#define ROPE_FIGURES 0x80111322
static s32 sRopeSet, sRopeNext, sRopeSpeed, sRopeTold, sRopeAll, sRopeWas, sRopeBig;
s16 func_8000B838_main(s32);
void func_8000BD50_main(u16 sprite, s16 figure);
static s32 sRopeStroke;
static u16 sRopeFigures[9]; // the number's four from its last, the stroke, 1000
s32 mpu_mp1_bg_present(void);
void func_8000BF00_main(u16 sprite, f32 turned);
void func_8000BB54_main(u16 sprite);
void func_8000BB94_main(u16 sprite);
static void rope_figure(s32 k, s32 figure) { // (-1: none)
    if (figure < 0) { func_8000BB94_main(sRopeFigures[k]); return; }
    func_8000BB54_main(sRopeFigures[k]);
    func_8000BD50_main(sRopeFigures[k], figure);
}
static void rope_number(void) {
    s32 k, n = sRopeAll;
    for (k = 0; k < 4; k++, n /= 10) rope_figure(k, k > 0 && n == 0 ? -1 : n % 10);
    rope_figure(4, sRopeStroke); // (a figure chosen before the first picture is lost)
    for (k = 5; k < 9; k++) rope_figure(k, k == 5);
}
static void rope_figures(void) {
    s32 k;
    const s32 stroke = mpu_mp1_bg_present();
    const s16 figures = vm_anim_file(0x38);
    for (k = 0; k < 9; k++) {
        sRopeFigures[k] = InitEspriteSlot(k == 4 && stroke ? func_8000B838_main(0x420009 + MP1_FILES) : figures, 0, 1);
        func_8000BBFC_main(sRopeFigures[k], 0x100);
        func_8000BCC8_main(sRopeFigures[k], 1);
        func_8000BBD4_main(sRopeFigures[k], k < 4 ? 222 - k * 14 : 236 + (k - 4) * 14, 24);
    }
    sRopeStroke = stroke ? 0 : 1; // (a 1 lying over, without MP1's)
    if (!stroke) func_8000BF00_main(sRopeFigures[4], 30.0f);
    rope_number();
}
static void rope_watch(void) {
    static const f32 speeds[8] = { 0.48f, 0.6f, 0.75f, 0.9f, 1.05f, 1.25f, 1.45f, 1.7f };
    s32 lab[20], k, way, test;
    if (!sMp2 || sScene != 0x0C || sChallenge != 2) { sRopeSet = 0; return; }
    test = mpu_lab_get(lab) ? lab[17] : 0;
    if (!sRopeSet) {
        if (ROPE_GOAL != 50 || (k = VM32(ROPE_RUNS)) >= 0 || *(u16*)(k + 0x16) != 0x3620) return; // (80103620, as the window has it)
        sRopeSet = 1;
        ROPE_GOAL = 30000;
        for (k = 0; k < 2; k++) mpu_vm_call(0x80082418, VM16(ROPE_FIGURES), k, 0x8000); // (not drawn)
        VM32(ROPE_LINE) = -1;
        sRopeNext = 5; // (as there)
        sRopeSpeed = 1;
        sRopeTold = sRopeAll = sRopeWas = sRopeBig = 0;
        if (test >> 28 & 1) { // (tests: its last ones)
            sRopeAll = ROPE_SWINGS - 14;
            sRopeNext = sRopeAll + 5;
            sRopeWas = ROPE_COUNT = 193;
        }
        rope_figures();
    }
    if (test >> 29 & 1) for (k = 0; k < 4; k++) if ((way = VM32(0x800FFFD8 + k * 4)) < 0 && (way = *(s32*)(way + 0x4C)) < 0) *(s16*)(way + 0xC) = 30000; // (tests: four computers that jump in time for ever)
    if (ROPE_STATE == 3) {
        if (ROPE_COUNT > sRopeWas) sRopeAll += ROPE_COUNT - sRopeWas;
        if (ROPE_COUNT >= 200) ROPE_COUNT = 100;
        sRopeWas = ROPE_COUNT;
        if (sRopeAll >= ROPE_SWINGS) ROPE_GOAL = 0; // (as this swing is over it is won)
        if (sRopeAll >= sRopeNext) {
            sRopeNext = sRopeAll + 5 + rand8() % 3 * 5;
            do way = rand8() % 8; while (way == sRopeSpeed);
            sRopeSpeed = way;
            sRopeBig ^= 1;
            mpu_vm_log(97, sRopeAll, way * 10 + sRopeBig);
        }
        VM32(ROPE_LINE + 8) = sRopeBig ? 0x3F800000 : 0;
        VM32(ROPE_LINE + 12) = *(const s32*)&speeds[sRopeSpeed];
    } else if (ROPE_STATE > 3 && !sRopeTold) {
        sRopeTold = 1;
        mpu_challenge_told(1, sRopeAll);
    }
    rope_number();
}
static s32 sWrong[4], sWrongWas[4];
// Yoshi's Tongue Meeting goes dark the moment its last words are gone (its state, 4 of 5): it stays a while longer first, for
// the two who met to be looked at. In a state that is none of its own, meanwhile.
#define TONGUE_STATE VM16(0x800F9420)
#define TONGUE_HOLD 90
static s32 sTongueHold;
static void tongue_end(void) {
    if (sMp2 || sMiniGame != 9 || sScene != 8) { sTongueHold = 0; return; }
    if (sTongueHold == 0 && TONGUE_STATE == 4) TONGUE_STATE = 14, sTongueHold = 1;
    else if (sTongueHold > 0 && sTongueHold < TONGUE_HOLD && ++sTongueHold == TONGUE_HOLD) TONGUE_STATE = 4;
}
// The instruction pages of the two minigames MP1 never opens: their rows are there, but as copies of Slot Car Derby's. (Their
// words: mpu_vm_text.)
#define RULES_ROW(n) (0x8010E4F4 + (n) * 20) // whose it is (0 one player's, 1 four's), its picture, the numbers of its controls
#define RULES_SHOW(n) (0x8010E970 + (n) * 20) // what shows the moves: four functions, and which moves
static void hidden_rules(void) {
    s32 k;
    if (sMp2 || sScene != 0x6F) return;
    VM8(RULES_ROW(6)) = 0;
    VM8(RULES_ROW(8)) = 1;
    VM16(RULES_ROW(6) + 8) = 0x3A0;
    VM16(RULES_ROW(8) + 8) = 0x3A2;
    for (k = 0; k < 4; k++) VM32(RULES_SHOW(6) + k * 4) = VM32(RULES_SHOW(8) + k * 4) = VM32(RULES_SHOW(0) + k * 4);
    VM32(RULES_SHOW(6) + 16) = 0xF; // (walks, jumps, comes down on its behind)
    VM32(RULES_SHOW(8) + 16) = 1;
    if ((sMiniGame == 7 || sMiniGame == 9) && VM32(0x800F95D4) == 0x0C01FD53) VM32(0x800F95D4) = 0x0C000101; // jal 0x80000404: vm_page_picture (in its start-up code, which nothing here runs)
}
void vm_page_picture(void* file, u16* to, s32 wide, void* work) {
    mpu_page_draw(sMiniGame == 9, to);
}
// Its scene's edges, in a window wider than the console's: the ground ended in the picture at both sides, so it goes on there,
// and the water ended below the top.
#define TONGUE_GROUND 1292.6f // how wide it is
static s32 sTongueGround;
static void tongue_ground(void) {
    omObjData* o;
    s32 k;
    if (sMp2 || sMiniGame != 9 || sScene != 8 || sTongueGround || (o = (omObjData*)VM32(0x800F9474)) == NULL || o->model[1] == 0) return;
    sTongueGround = 1;
    for (k = -1; k <= 1; k += 2) Hu3DModelPosSet(Hu3DModelLink(o->model[0]), k * TONGUE_GROUND, 0.0f, 0.0f);
}
static void tongue_edges(void) {
    s32 first;
    sTongueGround = 0;
    if (sMp2 || sMiniGame != 9 || sScene != 8) return;
    // Whoever is Yoshi has no rider and the green one, for there was only ever one of him: two or more couldn't be told apart.
    // The first has the green, the others the colour drawn for them, as everybody else. (Both places asked who is Yoshi:
    // lb v1,chr(v1); addiu v0,zero,3. Now whether this player's number is the first one's.)
    for (first = 0; first < 4 && GwPlayer[first].chr != 3; first++) {}
    if (VM32(0x800F7180) == 0x806332B4 && VM32(0x800F7184) == 0x24020003) {
        VM32(0x800F7180) = 0x02E01821; // addu v1,s7,zero (the player's number)
        VM32(0x800F7184) = 0x24020000 | first; // addiu v0,zero,first
    }
    if (VM32(0x800F7F34) == 0x00161600 && VM32(0x800F7F38) == 0x00021603 && VM32(0x800F7F3C) == 0x24030003) {
        VM32(0x800F7F34) = 0x3C028010; // lui v0,0x8010
        VM32(0x800F7F38) = 0x8442946A; // lh v0,-0x6B96(v0) (the player's number)
        VM32(0x800F7F3C) = 0x24030000 | first; // addiu v1,zero,first
    }
    if (VM32(0x800F662C) == 0x3C01432A) VM32(0x800F662C) = 0x3C01433A; // 170 -> 186
    // It starts once the first rider's animation is over (0x800F8CD0 looks for a player who isn't Yoshi). With four Yoshis there
    // is no rider at all and it waited for ever: then nothing is waited for.
    if (GwPlayer[0].chr == 3 && GwPlayer[1].chr == 3 && GwPlayer[2].chr == 3 && GwPlayer[3].chr == 3 && VM32(0x800F8CD0) == 0x27BDFFD8) {
        VM32(0x800F8CD0) = 0x03E00008; // jr ra
        VM32(0x800F8CD4) = 0x24020001; // addiu v0,zero,1
    }
}
static void mini_messages(void) {
    s32 frame = 0;
    s32 practice = sPractice == 2;
    u16 label = practice ? practice_label() : 0;
    for (frame = 0; frame < 4; frame++) sWrong[frame] = sWrongWas[frame] = 0;
    frame = 0;
    for (;;) {
        if (frame++ % 120 == 0) mpu_vm_log(26, HuMemHeapAllocPermSizeGet(), HuMemHeapAllocTempSizeGet()); // (tests: memory in use)
        mpu_vm_call(sMp2 ? MP2_MES : MP1_MES, 0x800D1FF4, 0, 0); // (where the list of what is drawn has got to)
        own_sprites();
        if (practice) practice_run(label, frame);
        band_watch();
        drivers_watch();
        bomb_watch();
        rope_watch();
        tongue_end();
        tongue_ground();
        if (!sMp2) effects_turn(); // (its effects' player, once a picture as there)
        if (!sMp2) VM32(0x800ED4B0) = (s32)sWindows + 0x28; // (its windows: only their pictures' group is ever asked for)
        HuPrcVSleep();
    }
}
void mpu_vm_mini_done(s32 how, const s32* coins, const s32* bonus); // ultimate_menu.c
// What the speedrun's goals ask of a minigame that its coins don't tell, for each player, as the program has it at its end.
s32 mpu_goal_got[4];
// Mario Bandstand counts how far off each note was, all in one number (the player's record, + 4): ten for one missed, five and
// more for one that brings the stars of a mistake up (0x800F9430; the conductor from seven). So it is looked at each picture.
static void band_watch(void) {
    s32 k;
    if (sMp2 || sMiniGame != 39 || VM32(0x800ED430) != 1) return;
    for (k = 0; k < 4; k++) {
        const u32 who = VM32(0x800FD6D0 + k * 4), rec = who >> 28 == 8 ? *(u32*)(who + 0x50) : 0, play = rec >> 28 == 8 ? *(u32*)(rec + 0xE4) : 0;
        s32 now, p;
        if (play >> 28 != 8) continue;
        p = *(u8*)(rec + 0x58) & 3;
        now = *(s32*)(play + 4);
        if (now - sWrongWas[p] >= (*(u8*)(who + 0x4C) ? 5 : 7)) sWrong[p]++;
        sWrongWas[p] = now;
    }
}
static void goal_over(void) {
    s32 k;
    for (k = 0; k < 4; k++) {
        s32* got = &mpu_goal_got[k];
        *got = 0;
        if (sMp2) {
            if (sMiniGame == 38) *got = VM32(0x8010C144); // Hot Rope Jump: the jumps
            continue;
        }
        switch (sMiniGame) {
            case 7: *got = VM16(0x80103D9E) == 1; break;     // Same Game: the chest (ten coins; the one by itself is one)
            case 14: *got = VM16(0x800FD592 + k * 2); break; // Crazy Cutter: the points
            case 15: *got = VM16(0x800FCA02 + k * 2); break; // Face Lift: the points
            case 18: *got = VM8(0x800FD88E) == 1 && VM8(0x800FD88E + 0xA4) == 1 && VM8(0x800FD88E + 2 * 0xA4) == 1; break; // Bowl Over: all three players are down (its own word for it, 0x800FD2F7, wants the three pins behind them too)
            case 39: *got = sWrong[k]; break;                // Mario Bandstand: the mistakes
            case 47: *got = VM32(0x800FE4C8); break; // Hot Rope Jump: the jumps
        }
    }
    mpu_vm_log(35, mpu_goal_got[0] * 1000 + mpu_goal_got[1], mpu_goal_got[2] * 1000 + mpu_goal_got[3]);
}
// The speedrun: a minigame one plays alone was finished, as its own game has it (1; 0 not). MP1 says so at the end of the program, in
// the coins won: 10 for having done it, taking some for not. Teetering Towers has the coins picked up on the way in them too: it is its
// own word that says so (when the end was reached; 0xFFFF before that, 0xFFFE fallen off or out of time). The
// slot machine and the plants give what was got. MP2's Driver's Ed gives none: every car sent off (2), and before the time was up.
s32 mpu_alone_won;
static void alone_over(void) {
    s32 k, won = 0;
    if (sMp2) {
        mpu_alone_won = sMiniGame == 57 && (VM16(0x801086DA) & 0xFF) == 2 && VM16(0x80108682) < (sTrackIn ? sTrackIn : 0x709);
    } else {
        for (k = 0; k < 4; k++) if (VM16(MP1_PLAYER(k) + 0xA) > won) won = VM16(MP1_PLAYER(k) + 0xA);
        if (sMiniGame == 7) mpu_alone_won = VM16(0x80103D9E) == 1; // (Same Game: the chest)
        else mpu_alone_won = won >= (sMiniGame == 3 || sMiniGame == 16 ? 1 : 10) && (sMiniGame != 26 || (u32)VM32(0x800FA93C) < 0xFFFE);
    }
    if (sChallenge == 1) mpu_challenge_told(2, mpu_alone_won ? VM16(0x80108682) : -1);
    mpu_vm_log(34, mpu_alone_won, sMp2 ? (VM16(0x801086DA) & 0xFF) * 10000 + VM16(0x80108682) : won);
}
static void mini_over(s32 overlay) {
    s32 k, coins[4], bonus[4];
    if (sPractice == 2) { // back to the rules
        sPractice = 0;
        for (k = 0; k < 4; k++) VM16(0x800FD2C0 + k * 0x34 + 0xA) = VM16(0x800FD2C0 + k * 0x34 + 0xC) = 0;
        sScene = sRulesScene;
        sSceneEvent = 0;
        omOvlGotoEx(omovl, SCENE_EVENT, 0x192);
        return;
    }
    alone_over();
    goal_over();
    for (k = 0; k < 4; k++) {
        if (sMp2) {
            coins[k] = VM16(0x800FD2C0 + k * 0x34 + 0xA);
            bonus[k] = VM16(0x800FD2C0 + k * 0x34 + 0xC);
        } else {
            coins[k] = VM16(MP1_PLAYER(k) + 0xA) + GwPlayer[k].coin - sMiniCoins[k]; // (some take coins, some give stars)
            bonus[k] = GwPlayer[k].star - sMiniStars[k];
            GwPlayer[k].coin = sMiniCoins[k];
            GwPlayer[k].star = sMiniStars[k];
        }
        if (sMiniGame >= 200) coins[k] = k == VM32(MP2_DUEL_WON) ? 10 : 0, bonus[k] = k == VM32(MP2_DUEL_WON) ? 0 : 1;
        mpu_vm_log(31, coins[k], bonus[k]);
    }
    for (k = 0; k < 4; k++) GwPlayer[k].group = sMiniTeam[k]; // (their places in it are over)
    mpu_vm_records(0);
    if (!sMp2) {
        mpu_vm_call(0x8001165C, 0, 0, 0);
        for (k = 0; k < 32; k++) if (sSndpTaken[k] && sSndpClock[k].how == 1 && sSndpClock[k].left < 0) vm_sndp_deallocate(NULL, k); // (what repeats ends with it)
    }
    sMiniOn = 0;
    if (sSand) func_8001F38C_main(0, 0, 0), sSand = 0;
    mpu_board = sGuestBoard;
    if (mpu_board >= 1 && mpu_board <= 6) VM16(0x800F93AA) = mpu_board - 1;
    sGuestOn = 0;
    mpu_vm_mini_done(overlay == 0x6F, coins, bonus);
}
static void guest(void) {
    s32 own = sGuest == 1 ? mpu_board >= 7 : (mpu_board >= 1 && mpu_board <= 6);
    sGuestBoard = mpu_board;
    sGuestOn = 1;
    func_8001766C_main(); // (the board's faces are gone with it)
    sEnding = 0;
    if (!own) mpu_board = sGuestBoo || sGuestScene ? boo_board() : sGuest == 1 ? 7 : 1;
    sMp2 = sGuest == 2;
    sBase = sMp2 ? mpu_vm_open(2, sVmMp2, !own) : mpu_vm_open(1, sVmMp1, !own);
    if (sBase == 0) return;
    mpu_vm_clock(&frame_refreshes);
    board_sounds();
    if (sMp2) {
        VM16(0x800F93AA) = mpu_board - 1;
        sScene = sGuestBowser ? 0x53 : 0x34;
        if (sGuestBowser && GwSystem.playerIndexVisitingBowser != GwSystem.current_player_index) { // (MP2's scene is the current player's)
            sTurnOf = GwSystem.current_player_index;
            GwSystem.current_player_index = GwSystem.playerIndexVisitingBowser & 3;
        }
        if (sGuestBowser) { // (his Chance Time is the first one's of team 0: the visited player's, not always the first's)
            s32 k;
            for (k = 0; k < 4; k++) GwPlayer[k].group = k != GwSystem.current_player_index;
        }
    } else {
        VM16(0x800ED5C2) = mpu_board - 7;
        if (!own) mpu_vm_call(0x8003FCD4, 0, 0, 0);
        sScene = sGuestBoo ? 0x65 : sGuestScene ? sGuestScene : 1;
    }
    if (sGuestLast5) sScene = sMp2 ? 0x40 : 0x3F;
    sGuestLast5 = 0;
    sSeed = rand8() << 24 | rand8() << 16 | rand8() << 8 | rand8();
    if (sMini >= 0) mini_open();
    sSceneEvent = 0;
    sGuest = 0;
}
static s8 sPlaces[2] = {-1, -1}; // who change places after MP1's Chance Time
static void guest_gone(void) {
    if (sGuestOn) mpu_board = sGuestBoard;
    if (sTurnOf >= 0) GwSystem.current_player_index = sTurnOf;
    sTurnOf = -1;
    if (sGuestOn && sPlaces[0] >= 0) {
        u8* a = (u8*)&GwPlayer[sPlaces[0]];
        u8* b = (u8*)&GwPlayer[sPlaces[1]];
        s32 k;
        for (k = 0x0F; k <= 0x16; k++) { // where one stands, goes next and came from
            u8 t = a[k];
            a[k] = b[k];
            b[k] = t;
        }
    }
    sPlaces[0] = -1;
    sGuestOn = sGuestBoo = 0;
}

// MP2's Bowser space. Multiplying Toads is for MP2's and MP3's boards, and Bowser's walk for MP2's, and MP3's with the black star space (user: neither on MP1's): coins for him instead
// where there is none.
s32 mpu_vm_guests_board(void) { return sGuestOn ? sGuestBoard : mpu_board; }
s32 mpu_dark_on(void); // ultimate_boards.c
static void bowser_scene(void) {
    s32 on = mpu_vm_guests_board();
    s32 lab[20], test = mpu_lab_get(lab) ? lab[17] >> 12 & 7 : 0;
    if (on >= 7) VM32(0x801047A4) = 0xA0375DA2;
    if (on >= 7 || (on < 1 && !mpu_dark_on())) VM32(0x801047B0) = 0xA0375DA2;
    if (test > 0) { // tests: that event as the first two
        static const u8 reg[8] = { 0, 23, 22, 21, 19, 20, 0, 0 };
        VM32(0x801046CC) = 0xA0205DA2 | reg[test] << 16;
    }
}
// START pauses a minigame of MP1's and MP2's as MP3's own pause does (func_800499B0_main: it stops the minigame's objects
// and processes, the song and the effects), with the game's own window: PAUSE and what each button does (MP1's
// GamePauseStart, MP2's 0x80072834, which run in here).
void func_80048E88_main(void); // (the pause's own object)
void func_800453FC_main(void);
void func_8005F364_main(s16 win);
extern Process* D_800CE298_main;
static s32 sPaused, sPauseNames; // (and which player the window names next)
// MP1's window, of its own process (0x8007B52C, which writes in its own kind of window's record): what the buttons do, for
// both sides of a team game (0x800C6268: how its players are put, then the two texts), and its picture of the word.
s16 vm_win_picture(s16 win, s32 id, s16 x, s16 y, u16 bank);
void vm_string(s16 win, u32 what, s16 x, s16 y);
void vm_insert(s16 win, u32 what, s8 k);
void vm_win_hide(s16 w);
void vm_win_show(s16 w);
s32 vm_win_create(s16 x, s16 y, s16 w, s16 h);
void* vm_data_read(s32 id);
static s16 pause_window(s16 y) {
    const s16 win = vm_win_create(0x3C, y, 0xC8, 0x3C);
    u8* w = sWindows + win * 0x27C;
    s16 k, group;
    func_8005BE30_main(win, 0);
    w[0x29] = 0;
    w[0x2A] = 1;
    func_8005C02C_main(win, 0);
    func_8005BEE0_main(win, 0);
    k = vm_win_picture(win, 0xB001A, 0, 0, 0);
    group = *(s16*)(w + 0x6C);
    HuSprPriSet(group, k, 1);
    HuSprScaleSet(group, k, 3.325f, 3.75f);
    HuSprAttrSet(group, k, 0x1001008);
    func_80055458_main(group, k, 0xC0);
    func_80055420_main(group, k, 0x10, 0x10, 0x40);
    return win;
}
static u32 mp1_text(u32 id);
static u32 mp1_name(s32 k); // (what a window calls player k)
void func_8005B43C_main(s16 win, s32 mes, s32 a, s32 b);
static void pause_mp1(void) {
    const u32 how = 0x800C6268 + VM16(0x800ED5DE) * 6;
    const s32 two = (u16)VM16(how + 4) != 0, type = (u8)VM8(how);
    const s16 y = two ? 0x46 : 0x6E;
    static u8 words[0x240]; // (the second window's own: a text's room is one for all)
    const u8* from;
    s16 win[2], sheet, group, k, teams = 1, side[2] = { 0, type == 2 ? 2 : 1 };
    void* data;
    HuPrcSleep(2);
    win[0] = pause_window(y);
    win[1] = two ? pause_window(y + 0x46) : -1;
    if (two) {
        for (k = 0; k < 4; k++) if (GwPlayer[k].group > 1) teams = 0;
        for (k = 0; k < 4; k++) {
            const u8 team = GwPlayer[k].group;
            const s8 at = type == 2 ? (teams ? side[team != 0]++ : team) : type == 3 ? side[team != 0]++ : k;
            if (type != 3 || team == 0) vm_insert(win[0], mp1_name(k), at);
            if (type == 2 || (type == 3 && team != 0)) vm_insert(win[1], mp1_name(k), at);
        }
        for (k = 0, from = (u8*)mp1_text((u16)VM16(how + 4)); k < 0x23F && from[k]; k++) words[k] = from[k];
        words[k] = 0;
        func_8005B43C_main(win[1], (s32)words, -1, -1);
    }
    vm_string(win[0], (u16)VM16(how + 2), -1, -1);
    data = vm_data_read(0xB001B);
    *(s16*)0x800D0A38 = sheet = func_80055810_main(data);
    *(s16*)0x800D6ADA = group = HuSprGrpCreate(1, 5);
    DataClose(data);
    func_80055024_main(group, 0, sheet, 0);
    HuSprAttrSet(group, 0, 0x1001000);
    func_80054904_main(group, 0, 0xA0, y - 0x14);
    HuSprPriSet(group, 0, 1);
    HuPrcVSleep();
    mpu_vm_call(0x800602AC, 0xFA, 0, 0);
    VM8(0x800F3B80) = 1;
    for (;;) HuPrcVSleep();
}
// What MP2's scenes begin with (0x80079128): its pause, which is made for them here (start_scene's end), and the object that
// fades effects, whose work is MP3's own. Without it no effect of a minigame's faded out, and a pause left them playing.
void func_8004CF30_main(void);
void vm_scene_begin(void) {
    if (sMp2 && *(u32*)0x800D6A40 == 0) func_8004CF30_main();
}
static Process* sPauseWindow;
static void pause_watch(void) { // it may be left once the window is there
    for (;;) {
        HuPrcVSleep();
        *(u8*)0x800D2132 = VM8(sMp2 ? 0x800FDEAE : 0x800F3B80);
    }
}
RECOMP_PATCH void func_800453BC_main(void) {
    sPaused = sMiniOn;
    sPauseNames = 0;
    if (sPaused) {
        VM8(sMp2 ? 0x800FDEAE : 0x800F3B80) = 0;
        *(u8*)0x800CB99C = 1; // (windows made from now on are the pause's: words go on in them)
        if (sMp2) mpu_vm_call(0x80072834, 0, 0, 0);
        else {
            sPauseWindow = omAddPrcObj(pause_mp1, 0x3FFF, 0x1000, 0);
            omPrcSetStatBit(sPauseWindow, 0xA0);
            mpu_vm_call(0x80060C84, 4, 0, 0);
        } // (its effects, which are not MP3's)
    }
    D_800CE298_main = omAddPrcObj(sPaused ? pause_watch : func_800453FC_main, 0x3FFF, 0x800, 0);
    omPrcSetStatBit(D_800CE298_main, 0xA0);
}
RECOMP_PATCH void func_80045A90_main(void) {
    s32 k;
    if (sPaused) {
        *(u8*)0x800CB99C = 0;
        if (sMp2) {
            mpu_vm_call(0x80072E20, 0, 0, 0);
            VM8(0x800F851A) = 0;
        } else { // (its windows are gone with the system of them)
            HuSprGrpKill(*(s16*)0x800D6ADA);
            HuSprKill(*(s16*)0x800D0A38);
            omDelPrcObj(sPauseWindow);
            mpu_vm_call(0x80060D4C, 0, 0, 0);
        }
        sPaused = 0;
    } else {
        HuSprGrpKill(*(s16*)0x800D6ADA);
        HuSprKill(*(s16*)0x800D0A38);
        if (*(u16*)0x800CE214 == 0) for (k = 0; k < 3; k++) func_8005F364_main(((s16*)0x800B2340)[k]);
    }
    omDelPrcObj(D_800CE298_main);
}
// MP2's results: what waits beyond the right edge (the rows, the detailed page's coins and stars) stood in a wide window's.
static void results_apart(void) {
    static const u16 at[] = { 0x78B8, 0x78DC, 0x78F8, 0x7970, 0x79AC, 0x79E8, 0x7AB4, 0x7BAC, 0x7C78 }; // (addiu a2, r0, x)
    s32 k;
    for (k = 0; k < 9; k++) if ((VM32(0x80100000 + at[k]) & 0xFFFFFE00) == 0x24060000) VM32(0x80100000 + at[k]) += 64;
    for (k = 0; k < 4; k++) VM16(0x801086B0 + k * 2) += 48; // (they come 16 a frame)
    // The first page, put a screen (0x140) to the right while START's page is seen, and slid as far to the left at the end:
    // its place numbers (x 42) stood at a wide window's right edge.
    if (VM32(0x80105600) == 0x24120140) VM32(0x80105600) += 0x80; // addiu s2, r0
    if (VM32(0x80105620) == 0x24C60140) VM32(0x80105620) += 0x80; // addiu a2, a2
    if (VM32(0x80105648) == 0x24060140) VM32(0x80105648) += 0x80; // addiu a2, r0
    if (VM32(0x801075E8) == 0x2A42FEC0) VM32(0x801075E8) -= 0x80; // slti v0, s2
}
void mpu_vm_scene(void) {
    s32 entry;
    if (sGuest) {
        guest();
        if (sBase == 0) { // (it was there when it was drawn)
            sGuest = 0;
            guest_gone();
            omOvlReturnEx(1);
            return;
        }
    }
    if (sGuestOn && sGuestBoo && mpu_board < 7) { // (back from the board's map)
        mpu_board = boo_board();
        sMp2 = 0;
        sBase = mpu_vm_open(1, sVmMp1, 0);
        mpu_vm_clock(&frame_refreshes);
        board_sounds();
    } else if (sGuestOn && sGuestBoard < 1 && sBase != 0) mpu_board = sMp2 ? 1 : 7; // (back from the board)
    // For a crash report: whose scene, the minigame (or -1), the board, and the memory in use.
    mpu_vm_log(42, (sMp2 + 1) << 12 | sScene, sMiniOn ? sMiniGame : -1);
    mpu_vm_log(43, mpu_board << 16 | GwSystem.current_board_index, HuMemHeapAllocPermSizeGet());
    entry = mpu_vm_overlay(sScene);
    if (!sMp2 && !sMiniOn && second_set() != sSoundSet) mp1_sounds(second_set());
    bonus_stars();
    if (sMp2 && sScene == 0x53) bowser_scene();
    if (sMp2 && sScene == 0x51) results_apart();
    if (!sMp2 && !sMiniOn && (sScene == 0x64 || sScene == 0x40)) { // the same of MP1's: the first page waits beside the table
        static const u16 at[] = { 0x8ED4, 0x8EF4, 0x8F1C };
        s32 k;
        for (k = 0; k < 3; k++) if ((VM32(0x800F0000 + at[k]) & 0xFFFF) == 0x140) VM32(0x800F0000 + at[k]) += 64;
    }
    VM16(sMp2 ? 0x800CD414 : MP1_OVLEVT) = sSceneEvent;
    boo_window();
    if (sMiniOn) {
        messages_clear();
        item_sets();
        *(u8*)0x800A2150 = 0; // (the windows went with the scene before: the pause and the game's own would write in what is left)
    }
    if (sMiniOn && !sMp2 && sScene == 0) { // Memory Match looks into the sprites of a splash itself: where MP3 has them
        VM32(0x800FD538) = 0x8E230010; // lw r3, 0x10(r17): the second list of the group's
        VM32(0x800FD53C) = 0xAC60008C; // sw r0: the time, 0x58 there
        VM32(0x800FD540) = 0xA460008A; // sh r0: the frame, 0x50 there
        VM32(0x800FD548) = 0xA462000E; // sh r2: 0xA there
    }
    if (sMiniOn && !sMp2 && sScene == 0x6F && VM32(0x800F85EC) == 0x8E2600EC) { // the tab over the rules is as big as the window: where MP3 keeps that (its record begins 0x28 on)
        VM32(0x800F85EC) = VM32(0x800F8640) = 0x8E2600C4; // lw r6, 0xC4(r17)
        VM32(0x800F85F4) = VM32(0x800F8648) = 0x8E2700C8; // lw r7, 0xC8(r17)
    }
    if (sMiniOn && !sMp2) { // each scene of a minigame of MP1's, its page of rules too
        bzero(sOwnSprites, sizeof(sOwnSprites));
        VM8(0x800C5982) = 0; // (no scene change on its way: its own main loop clears this)
    }
    if (sMiniOn) hidden_rules(), tongue_edges();
    if (!sMp2) mp1_lights(); // (its boards then set their own; its endings and minigames do not)
    ((void (*)(void))entry)();
    if (sMiniOn) omPrcSetStatBit(omAddPrcObj(mini_messages, 0x100, 0x2000, 0), 0xA0); // (it draws while the game is paused too)
    sPaused = 0;
    if (sMiniOn && sScene != (sMp2 ? 0x5F : 0x6F) && (!sMp2 || sScene != 0x60)
        && !(sMp2 && sScene >= 0x3F && sScene <= 0x4B)) { // (nor MP2's duels: they have no pause)
        *(u16*)0x800A1766 |= 4; // (what a scene of MP3's is called with when it may be paused)
        func_80048E88_main();
    }
}

// Mario Party 2's have one scene for all its openings (0x55), and theirs after a game: the bonus stars (0x52), the
// board's story (0x4F or 0x50) and the curtain call (0x51).
static s32 open2(void);
static s32 scene2(s32 overlay) {
    if (mpu_board < 1 || mpu_board > 6) return 0;
    sFresh = 1;
    if (!open2()) return 0;
    VM16(0x800F93AA) = mpu_board - 1;
    sAsked[0] = sAsked[1] = 0;
    sScene2 = 1;
    sScene = overlay;
    sSceneEvent = 0;
    return SCENE_EVENT;
}

// The party's Bonus Stars. MP2's ending asks its own Bonus setting before them; MP1's has none: without them it goes from
// the coins' count straight to who has won (0x42, and 0x43 when nobody has a star).
static void bonus_stars(void) {
    s32 off = mpu_extras & 1;
    if (sMp2) {
        if (sScene == 0x52) VM32(0x80103E0C) = off ? 0x10000326 : 0; // beq r2, r0, past them: always or never
    } else if (off && sScene == 0x42) {
        VM32(0x800F81C0) = 0x0803E351; // j 0x800F8D44
        VM32(0x800F81C4) = 0;
    } else if (off && sScene == 0x43) {
        VM32(0x800F8388) = 0x0803E39F; // j 0x800F8E7C
        VM32(0x800F838C) = 0;
    }
}

// The board's opening (its overlay 0x62: the story, the order's dice, 10 coins each) instead of MP3's, as a scene of
// the board's. 0: no program to run it in.
// The board was left by the escape menu's Main Menu, wherever its events stood: nothing of them is kept.
void HuAudFXStop(s32);
void mpu_vm_reset(void) {
    s32 n;
    for (n = 0; n < 32; n++) if (sSndpTaken[n]) vm_sndp_deallocate(NULL, n); // (stops it: one that repeats would go on for good)
    HuAudFXStop(-1);
    sSetup = sEnding = sScene2 = sSceneEvent = sLeft = sEventRet = 0;
    sEventSpace = -1;
    sGuest = sGuestOn = sGuestBoo = 0;
    sPlaces[0] = -1;
    sFresh = 1;
    // (nor of a minigame: the next board's opening, over, was taken for its end, and MP3's results came, then another board)
    sMini = -1;
    sMiniOn = sPractice = sPaused = 0;
    if (sSand) func_8001F38C_main(0, 0, 0), sSand = 0;
}
s32 mpu_vm_opening(void) {
    s32 k;
    sLeft = 0;
    sEnding = 0;
    if (mpu_board >= 1 && mpu_board <= 6) return scene2(0x55);
    if (mpu_board < 7 || mpu_board > 14) return 0;
    sMp2 = 0;
    sBase = mpu_vm_open(1, sVmMp1, 1);
    if (sBase == 0) return 0;
    mpu_vm_clock(&frame_refreshes);
    board_sounds();
    VM16(0x800ED5C2) = mpu_board - 7;
    mpu_vm_call(0x8003FCD4, 0, 0, 0);
    sScene = 0x62;
    sSceneEvent = 0;
    for (k = 0; k < 4; k++) GwPlayer[k].stat |= 4;
    return SCENE_EVENT;
}
// The opening puts the players in their order.
void vm_swap_players(s32 a, s32 b) {
    u8* x = (u8*)&GwPlayer[a];
    u8* y = (u8*)&GwPlayer[b];
    s32 k;
    for (k = 0; k < sizeof(GW_PLAYER); k++) {
        u8 t = x[k];
        x[k] = y[k];
        y[k] = t;
    }
}
// Where a player's panel stands: only the last five turns' scene moves them itself.
s32 MBStatusDispMoveSet(s32);
void MBStatusPosSet(s32, s16, s16);
extern s16 PlayerBoardStatusRootPosition[][2];
extern u8 D_800A176C_main;
// MP2's scene moves some of them by writing its own list of them (0x48 bytes each: the frames left, where it is and
// goes, the speed), which its board would follow: here vm_panels does.
#define PANEL(i) (0x80101510 + (i) * 0x48)
#define VMF(a) (*(f32*)WIN(a))
void vm_status_pos(s32 player, s16 x, s16 y) {
    u32 p = PANEL(player);
    MBStatusPosSet(player, x, y);
    VMF(p + 0x10) = VMF(p + 0x18) = x;
    VMF(p + 0x14) = VMF(p + 0x1C) = y;
    VMF(p + 0x20) = VMF(p + 0x24) = VMF(p + 0x28) = VMF(p + 0x2C) = 0.0f;
    VM16(p + 0xC) = -2;
}
void vm_status_side(s32 player, s32 side) {
    if (sMiniOn || sScene == 0x40 || sScene == 0x53) vm_status_pos(player, PlayerBoardStatusRootPosition[side * 4 + player][0], PlayerBoardStatusRootPosition[side * 4 + player][1]);
}
void mpu_vm_panels(void) { // every frame
    s32 i;
    if (!sGuestOn || !sMp2 || sScene != 0x40 || sBase == 0 || omovl != 0x48 || D_800A176C_main != 0) return;
    for (i = 0; i < 4; i++) {
        u32 p = PANEL(i);
        if (VM16(p + 0xC) <= 0) continue;
        VM16(p + 0xC)--;
        VMF(p + 0x10) += VMF(p + 0x20);
        VMF(p + 0x14) += VMF(p + 0x24);
        VMF(p + 0x20) += VMF(p + 0x28);
        VMF(p + 0x24) += VMF(p + 0x2C);
        if (VM16(p + 0xC) == 0) {
            VMF(p + 0x10) = VMF(p + 0x18);
            VMF(p + 0x14) = VMF(p + 0x1C);
        }
        MBStatusPosSet(i, VMF(p + 0x10), VMF(p + 0x14));
    }
}
void vm_status_move(s32 how) {
    if (sScene == 0x3F || (!sMp2 && !sMiniOn && (sScene == 0x64 || sScene == 0x40))) MBStatusDispMoveSet(how); // and MP1's results
}
s32 vm_zero(void) {
    return 0;
}
s32 vm_places(s16 a, s16 b) { // whether two players stand apart
    return GwPlayer[a & 3].clink != GwPlayer[b & 3].clink || GwPlayer[a & 3].cidx != GwPlayer[b & 3].cidx;
}
void vm_places_change(s16 a, s16 b) {
    sPlaces[0] = a & 3;
    sPlaces[1] = b & 3;
}

// A player's place, as the panels show it. The story of an MP1 board's ending takes everybody's stars away, into the box: the
// places stay what they were when it began.
#define STORY 0x41
s32 mpu_vm_on(void);
s32 MBPlayerScoreGet(s32);
static s32 sPlaces4[4];
static s32 place_of(s32 player) {
    const s32 mine = MBPlayerScoreGet(player);
    s32 k, n = 0;
    for (k = 0; k < 4; k++) n += k != player && MBPlayerScoreGet(k) > mine;
    return n;
}
static void places_kept(void) {
    s32 k;
    for (k = 0; k < 4; k++) sPlaces4[k] = place_of(k);
}
RECOMP_PATCH s32 BoardPlayerRankCalc(s32 player) {
    if (player >= 0 && player < 4 && mpu_board >= 7 && mpu_board <= 14 && sScene == STORY && mpu_vm_on()) return sPlaces4[player];
    return place_of(player);
}

// The board's ending instead of MP3's: the bonus stars (0x42, or 0x43 when nobody has a star), the board's story (0x41)
// and the results (0x64, or 0x40), one after the other as scenes of the board's; then the title.
void mpu_reset_to_title(void);
extern s32 omovl;
s32 mpu_vm_ending(void) {
    s32 k, stars = 0;
    sLeft = 0;
    if (mpu_board >= 1 && mpu_board <= 6) {
        s32 lab[20];
        k = scene2(mpu_lab_get(lab) && lab[18] - 1 == 951 ? 0x51 : 0x52); // (951, tests: straight to the results)
        sEnding = k ? -1 : 0; // (they call each other)
        return k;
    }
    if (mpu_board < 7 || mpu_board > 14) return 0;
    sMp2 = 0;
    sBase = mpu_vm_open(1, sVmMp1, 1);
    if (sBase == 0) return 0;
    mpu_vm_clock(&frame_refreshes);
    board_sounds();
    VM16(0x800ED5C2) = mpu_board - 7;
    mpu_vm_call(0x8003FCD4, 0, 0, 0);
    for (k = 0; k < 4; k++) stars += GwPlayer[k].star;
    sScene = stars ? 0x42 : 0x43;
    sEnding = stars ? 0x41 : -1;
    sSceneEvent = 0;
    return SCENE_EVENT;
}

s32 vm_return(s16 level) {
    if (sMiniOn) {
        mpu_vm_log(30, level, 0);
        mini_over(0x70);
        return 1;
    }
    if (sSetup) return 0;
    sScene2 = 0;
    if (sGuestOn && sMp2 && sScene == 0x53 && VM16(0x800F8D16) != 0) { // Bowser's Appearing Act
        VM16(0x800F8D16) = 0;
        mpu_bowser_waits(1);
    }
    guest_gone();
    if (sEnding != 0) {
        if (sEnding < 0) {
            sEnding = 0;
            mpu_reset_to_title();
            return 1;
        }
        if (sEnding == STORY) places_kept();
        sScene = sEnding;
        sEnding = -1;
        omOvlGotoEx(omovl, SCENE_EVENT, 0x192);
        return 1;
    }
    return omOvlReturnEx(level);
}
// MP1's 3D sprites (its func_8004F8DC): 32 of them, and its own list of who uses them.
void vm_sprites_init(void) {
    s32 i;
    if (sSetup) return;
    func_800142A0_main(0x20);
    for (i = 0; i < 16; i++) VM32(0x800D8264 + i * 8) = VM32(0x800D8260 + i * 8) = 0;
}
// Something drawn in place of a model. MP1's one of Magma Mountain's story (0x8010920C) clears the depth between its two
// cameras with lists that name MP1's own memory: the same words here.
static void clear_depth(Gfx** pos, s32 a, s32 b) {
    static const u32 words[] = {
        0xFE000000, 0x003D0800, 0xFF10013F, 0x003D0800, 0xE7000000, 0, 0xE3000A01, 0x00300000, 0xE200001C, 0,
        0xF7000000, 0xFFFCFFFC, 0xF64FC3BC, 0, 0xE7000000, 0, 0xFF10013F, 0x02000000,
    };
    u32* to = (u32*)*pos;
    u32 i;
    for (i = 0; i < ARRAY_COUNT(words); i++) *to++ = words[i];
    *pos = (Gfx*)to;
}
// Where the picture being drawn is: segment 2 as each starts, but MP3's models have their own there, and what is drawn
// after them would take one of those for it. A list of that one command, kept as each picture starts (us.toml,
// func_8000EBEC_main), sets it again.
static u32 sPictureList[4] __attribute__((aligned(8))) = { // (eight: the chip reads its lists by eights, and ran past the end of one at four)
    0xDB060008, 0, 0xDF000000, 0 };
void mpu_picture_list(u32* list); // (ultimate_vm.cpp)
// Face Lift copies the picture of the four faces, which goes smaller and smaller around the winner's.
static void (*sFaceCopy)(Gfx**, s32, s32);
static void face_copy(Gfx** pos, s32 a, s32 b) {
    u32* to = (u32*)*pos;
    to[0] = 0xDE000000;
    to[1] = (u32)sPictureList;
    *pos = (Gfx*)(to + 2);
    sFaceCopy(pos, a, b);
}
s16 vm_draw_hook(s32 a, u32 fn, u8 flags) {
    void (*call)(Gfx**, s32, s32) = (void (*)(Gfx**, s32, s32))fn;
    if (fn - (u32)sBase == 0x10920C) call = clear_depth;
    if (sMiniOn && !sMp2 && sScene == 0x0E && fn - (u32)sBase == 0xFACB8) {
        mpu_picture_list(sPictureList);
        sFaceCopy = call;
        call = face_copy;
    }
    return func_8001AC8C_main(a, call, flags);
}
// Whether a picture starts from the plain colour (a scene that draws over the last one says no).
extern u8 D_800CD280_main;
void vm_clear_screen(u8 on) {
    D_800CD280_main = on;
}
// MP2's Bowser space: a Bowser Bomb is somewhere already.
s32 vm_bomb_waits(void) {
    s32 i;
    for (i = 0; i < 12; i++) if (GwPlayer[i & 3].itemNo[i >> 2] == 21) return 1;
    return mpu_bowser_waits(0);
}
// Multiplying Toads: the star goes on to its next place and stays where it was as well, with a Toad at both.
void mpu_fake_star(void); // ultimate_boards.c
void vm_toads(void) {
    if (sGuestBoard < 1) { // MP3's
        mpu_fake_star();
        GWBoardFlagSet(0xE);
        return;
    }
    s32 at = GwSystem.star_spawn_indices[GwSystem.current_star_spawn];
    VM16(MP2_BABY) = at;
    VM16(MP2_BABY_STAR) = 1;
    GWBoardFlagSet(mb1ev_StarFlag[at]);
    GWBoardFlagSet(0xE);
}
// It calls the board for a while (event 4: the star's new place is shown), and is then at its own next event.
extern s32 D_80101B40_shared_board[];
void vm_goto(s32 overlay, s16 event, u16 stat);
void vm_ovl_call(s32 overlay, s16 event, u16 stat) {
    mpu_vm_log(3, overlay, event);
    if (sMiniOn) { // (from a minigame's rules page to the minigame)
        vm_goto(overlay, event, stat);
        return;
    }
    sScene = 0x53;
    sSceneEvent = 1;
    mpu_board = sGuestBoard;
    omOvlCallEx(sGuestBoard < 1 ? D_80101B40_shared_board[GwSystem.current_board_index] : 0x48, event, stat);
}
void vm_ovl_his(s32 level, s32 overlay, s16 event, u16 stat) {
    if (sMiniOn && sMp2 && (overlay == 0x5F || overlay == 0x60)) sPractice = 2, sRulesScene = overlay; // (the minigame comes back to it)
}
void vm_goto(s32 overlay, s16 event, u16 stat) {
    mpu_vm_log(2, overlay, event);
    if (sMiniOn) {
        if (overlay == 0x70 || overlay == 0x6F) {
            mini_over(overlay);
            return;
        }
        if (sScene == 0x6F && overlay == 0x25 && (sMiniGame == 7 || sMiniGame == 9)) overlay = sMiniGame - 1; // (their pages, copies of Slot Car Derby's, go on to it)
        sScene = overlay;
        sSceneEvent = event;
        if (sMp2 && overlay == 0x33) VM8(MP2_COURSE) = sTrack;
        omOvlGotoEx(omovl, SCENE_EVENT, 0x192);
        return;
    }
    if (sScene == 0x53) { // Bowser's Chance Time
        sScene = overlay;
        sSceneEvent = event;
        omOvlGotoEx(omovl, SCENE_EVENT, 0x192);
        return;
    }
    if (sEnding != 0) {
        if (overlay == STORY) places_kept();
        sScene = overlay;
        omOvlGotoEx(omovl, SCENE_EVENT, 0x192);
    }
}
void vm_init_objects(s16 objects, s32 processes) {
    VM16(0x800F5144) = 0; // (what MP1's clears: a scene over, ...)
    VM16(0x800ED56C) = 0;
    VM16(0x800F65BA) = 0;
    VM32(0x800F3858) = 0;
    VM8(0x800F64F8) = 0;
    VM32(0x800F64E0) = 0;
    if (!sSetup) omInitObjMan(objects, processes);
}
// A minigame's: with room for what the pause adds (its object, its windows, their words).
void vm_init_minigame(s16 objects, s32 processes) {
    omInitObjMan(objects + 2, processes + 4);
}

// --- The board -------------------------------------------------------------------------------------------------------

void vm_events(u32 table) {
    if (sTableCount < 8) sTables[sTableCount++] = table;
}
void vm_start(s32 how) {
    if (sSetup == 1) MBStart(how);
}
void vm_event_flag(s32 v) {
    D_80105288_shared_board = v;
}

// How the board comes back after an event has left it (Horror Land's night): MP3's own word for it.
// MP2 has three kinds more than MP3, all of a shape that closes and opens, which MP3's 0xC is too: Mystery Land's 0xC,
// and Horror Land's sun (0xD, white as day comes) and moon (0xE). They go by 0x4C-0x4E here, and take MP2's shapes.
// Type 0 is a plain fade in both of theirs, which is MP3's 0xB (its 0 closes in stripes).
// The party's board: a scene of the other game sets mpu_board to one of its own as it plays.
static s32 home_board(void) {
    return sGuestOn ? sGuestBoard : mpu_board;
}
// MP1's 1-8 (a circle, a star, Bowser, "?", "!", a square, a burst, a Bob-omb) go by 0x51-0x58 and take its own shapes.
#define MP1_BOARD (home_board() >= 7 && home_board() <= 14)
#define FADE(type) ((!sMp2 || MP1_BOARD) && (type) >= 1 && (type) <= 8 ? 0x50 + (type) : (type) >= 0xC && (type) <= 0xE ? 0x40 + (type) : ((type) > 0xB && (type) != 0xFF) || (type) == 0 ? 0xB : (type))
#define WIPE_STATE (*(u8*)0x800CC0BA)
#define WIPE_BUSY (*(u8*)0x800CCF84)
#define WIPE_TYPE (*(u8*)0x800A26D0)
#define WIPE_LENGTH (*(f32*)0x800D0A3C)
#define WIPE_AT (*(f32*)0x800D51F4)
static s32 sShape; // the file of the shape, 0 MP3's own
static s32 sSolid; // a shape that doesn't fade as it closes (MP1's star, square and burst)
// MP3's own code on one of MP1's boards: MP1 comes to a board and leaves it with its star, and its rules and the
// minigame's result with a plain fade, where MP3 has stripes, tiles and a circle.
static s16 wipe_kind(s16 type, s16 time) {
    if (MP1_BOARD && omovl == 0x6A && (type == 0 || type == 0xFF)) return 0x55; // (MP3's Chance Time)
    if (!MP1_BOARD || type < 0 || type > 10) return type;
    if (type >= 3 && type <= 5) return 0x50 + type; // (stripes over a picture of Bowser, a "?" or a "!")
    if (omovl == 0x48) return type == 0 && time < 0x10 ? 0xB : 0x52;
    return type == 0 && (omovl == 0x70 || omovl == 0x71 || (omovl >= 0x74 && omovl <= 0x77)) ? 0xB : type;
}
static void wipe_start(s32 way, s16 type, s16 time) {
    if (WIPE_BUSY) return;
    WIPE_STATE = way;
    WIPE_BUSY = 1;
    if (way == 1 && type == 0xFF && omovl == 0x6A) type = wipe_kind(type, time);
    if (way == 1 && type == 0xFF && omovl == 0x48) type = wipe_kind(2, time) == 0x52 ? 0x52 : 0xFF; // (back on MP1's board)
    if (type != 0xFF) {
        type = wipe_kind(type, time);
        sShape = type >= 0x4C && type <= 0x4E ? MP2_FILES + 0x1D + type - 0x4C : type >= 0x52 && type <= 0x58 ? MP1_FILES + 0x2C + type - 0x51 : 0;
        sSolid = type == 0x52 || type == 0x56 || type == 0x57;
        if (type == 0x51) type = 1; // (the circle is the same in both)
        if (way == 1 && type == 0x4D) WipeColorSet(0xFF, 0xFF, 0xFF);
        WIPE_TYPE = sShape ? 0xC : type;
    }
    WIPE_LENGTH = time;
    WIPE_AT = 0.0f;
}
RECOMP_PATCH void WipeCreateIn(s32 type, s32 time) {
    wipe_start(1, type, time);
}
RECOMP_PATCH s32 WipeCreateOut(s32 type, s32 time) {
    s32 busy = WIPE_BUSY;
    wipe_start(2, type, time);
    return busy ? busy : time;
}
// Between two turns the picture closes and opens: from the side in MP3, from the top and the bottom on MP1's boards
// (0x8005313C, 0x80053214).
extern RectF D_80101770_shared_board;
static void turn_shut(f32 shut) { // 0 open, 1 shut
    D_80101770_shared_board.x1 = 16.0f;
    D_80101770_shared_board.x2 = 304.0f;
    D_80101770_shared_board.y1 = 12.0f + shut * 108.0f;
    D_80101770_shared_board.y2 = 228.0f - shut * 108.0f;
    CameraScissorSet(0, &D_80101770_shared_board);
}
RECOMP_PATCH void func_800F2834_shared_board(void) {
    if (mpu_board >= 7 && mpu_board <= 14) {
        turn_shut(1.0f);
        return;
    }
    D_80101770_shared_board.x1 = 16.0f;
    D_80101770_shared_board.y1 = 12.0f;
    D_80101770_shared_board.x2 = 16.0f;
    D_80101770_shared_board.y2 = 228.0f;
    CameraScissorSet(0, &D_80101770_shared_board);
}
RECOMP_PATCH void func_800F288C_shared_board_001064AC(void) {
    const s32 mp1 = mpu_board >= 7 && mpu_board <= 14;
    s32 i;
    D_80101770_shared_board.x1 = 16.0f;
    D_80101770_shared_board.x2 = 304.0f;
    for (i = 1; i <= 9; i++) {
        HuPrcVSleep();
        if (mp1) turn_shut(i / 9.0f);
        else {
            D_80101770_shared_board.x1 += 32.0f;
            CameraScissorSet(0, &D_80101770_shared_board);
        }
    }
    omDelPrcObj(NULL);
}
RECOMP_PATCH void func_800F2958_shared_board_00106578(void) {
    const s32 mp1 = mpu_board >= 7 && mpu_board <= 14;
    s32 i;
    D_80101770_shared_board.x1 = 16.0f;
    D_80101770_shared_board.x2 = mp1 ? 304.0f : 16.0f;
    for (i = 1; i <= 9; i++) {
        HuPrcVSleep();
        if (mp1) turn_shut(1.0f - i / 9.0f);
        else {
            D_80101770_shared_board.x2 += 32.0f;
            CameraScissorSet(0, &D_80101770_shared_board);
        }
    }
    omDelPrcObj(NULL);
}
void* func_800635F4_main(s32 file);
void func_800636D8_main(Gfx** gfx, f32 scale, f32 alpha);
// The shine on a model that has one (MP2's gold Bob-omb in Mystery Land's ending). MP3 draws it in the light's colour and where the
// light is; MP1 (0x80032C98) and MP2 (0x80037C7C) in the material's own, seen from straight ahead.
RECOMP_PATCH void func_8002C0EC_main(void* form, s16 part) {
    const u8* light = *(u8**)0x800CB8A8 + *(s16*)0x800CC0B4 * 0x10;
    const f32* eye = *(f32**)0x800D10F4 + 4;
    Hilite* shine = *(Hilite**)0x800CE20C;
    const u32 flags = *(u32*)(*(u8**)((u8*)form + 0x60) + part * 0x68 + 0x50);
    const s32 theirs = sBase != 0;
    u32 colour = theirs ? 0xFFFFFFFF : (*(u32*)light & 0xFFFFFF00) | 0xFF; // (white: the statue's own)
    u32** at = (u32**)0x800D1FF4;
    u32* g = *at;
    Mtx seen;
    *g++ = 0xDE000000, *g++ = 0x800A1118;
    guLookAtHilite(&seen, (LookAt*)((u8*)shine + 0x40), shine, eye[0], eye[1], eye[2], eye[3], eye[4], eye[5], eye[6], eye[7], eye[8],
        theirs ? 0.0f : (s8)light[8], theirs ? 0.0f : (s8)light[9], theirs ? 115.0f : (s8)light[10], 0.0f, 0.0f, 115.0f, 32, 32);
    *g++ = 0xDC08000A, *g++ = (u32)shine + 0x40;
    *g++ = 0xDC08030A, *g++ = (u32)shine + 0x50;
    *g++ = 0xFA000000, *g++ = colour;
    *g++ = 0xFB000000, *g++ = 0x40404080;
    *g++ = 0xFD900000, *g++ = ((u32*)0x800A114C)[flags >> 25 & 3];
    *g++ = 0xF5900000, *g++ = 0x07014050;
    *g++ = 0xE6000000, *g++ = 0;
    *g++ = 0xF3000000, *g++ = 0x070FF400;
    *g++ = 0xE7000000, *g++ = 0;
    *g++ = 0xF5800400, *g++ = 0x00014050;
    *g++ = 0xF2000000, *g++ = 0x0007C07C;
    *g++ = 0xF2000000 | (shine->h.x1 & 0xFFF) << 12 | (shine->h.y1 & 0xFFF);
    *g++ = ((shine->h.x1 + 0x7C) & 0xFFF) << 12 | ((shine->h.y1 + 0x7C) & 0xFFF); // (tile 0, as MP3 has it)
    *g++ = 0xE200001C, *g++ = flags & 0x10000 ? 0x00504B50 : 0x00504F50;
    *at = g;
    *(s32*)0x800D0440 = 0;
    *(s32*)0x800CE2F0 = 0, *(s32*)0x800CE2F4 = -1;
    *(s32*)0x800D1FD0 = 0, *(s32*)0x800D1FD4 = -1;
}
RECOMP_PATCH s32 func_80065D80_main(Gfx** gfx) { // 0xC opens ...
    f32 half = WIPE_LENGTH * 0.5f;
    if (WIPE_LENGTH == 0.0f) return 0;
    if (WIPE_AT == 0.0f) func_800635F4_main(sShape ? sShape : 0x18);
    func_800636D8_main(gfx, WIPE_AT / WIPE_LENGTH * 2.0f, half < WIPE_AT && !sSolid ? 1.0f - (WIPE_AT - half) / half : 1.0f);
    return !(WIPE_LENGTH <= WIPE_AT);
}
RECOMP_PATCH s32 func_80065E88_main(Gfx** gfx) { // ... and closes
    f32 half = WIPE_LENGTH * 0.5f;
    if (WIPE_LENGTH == 0.0f) return 0;
    if (WIPE_AT == 0.0f) func_800635F4_main(sShape ? sShape : 0x18);
    func_800636D8_main(gfx, (1.0f - WIPE_AT / WIPE_LENGTH) * 2.0f, WIPE_AT < half && !sSolid ? WIPE_AT / half : 1.0f);
    return !(WIPE_LENGTH <= WIPE_AT);
}
void func_800FF75C_shared_board(s32);
void vm_wipe_in_type(s16 type) {
    *(s16*)0x800A12C8 = FADE(type);
}
void vm_fade_in(s16 type, s16 time) {
    WipeCreateIn(FADE(type), time);
}
void vm_fade_out(s16 type, s16 time) {
    WipeCreateOut(FADE(type), time);
}
void vm_leave(s32 type) {
    func_800FF75C_shared_board(FADE(type));
}

// The spaces as MP1 has them (32 bytes each: the type at 1, the place at 4), in its measure.
s32 mpu_mp1_type(s32 i); // ultimate_boards.c
static void spaces(void) {
    u8* to = (u8*)(sBase + 0x300000);
    s32 i;
    for (i = 0; i < gTotalSpaces && i < 256; i++, to += 32) {
        SpaceData* s = MBMasuGet(i);
        to[1] = mpu_mp1_type(i);
        ((f32*)to)[1] = s->coords.x * 10.0f;
        ((f32*)to)[2] = s->coords.y * 10.0f;
        ((f32*)to)[3] = s->coords.z * 10.0f;
        ((f32*)to)[4] = 0.0f;
        ((f32*)to)[5] = 0.0f;
        ((f32*)to)[6] = 0.0f;
        *(s32*)(to + 28) = 0;
    }
    VM32(0x800D8108) = sBase + 0x300000;
}
// MP1's flag for the last five turns, which its own turns would set: Koopa Troopa gives 20 coins at the start then, not 10.
static void last_five_told(void) {
    const s32 left = GwSystem.total_turns - GwSystem.current_turn + 1;
    mpu_vm_call(left >= 1 && left <= 5 ? 0x800597DC : 0x8005982C, 0x42, 0, 0);
}

// The board is set up (ultimate_boards.c MB1_Create): its overlay's own setup makes its scenery and gives its events, and
// starts the turn (MBStart). 0 when there is none.
static s32 mp2_board(s32 event);
void MBMoveMasuSet(s16 playerNo, s16 link, s16 idx);
// Yoshi's Tropical Island: a Thwomp's toll is paid and the bridge crossed (or a party saved with that word still up).
void mpu_vm_toll_over(void) {
    if (mpu_board != 9 || !mpu_vm_on() || VM16(0x800ED15A) == 0) return;
    mpu_vm_log(41, VM16(0x800ED158), 0);
    VM16(0x800ED15A) = 0;
}
s32 mpu_vm_board(s32 event) {
    s32 fresh = sFresh, k;
    s8 at[4][4];
    if (mpu_board >= 1 && mpu_board <= 6) return mp2_board(event);
    if (mpu_board < 7) return 0;
    sMp2 = 0;
    sBase = mpu_vm_open(1, sVmMp1, fresh);
    if (sBase == 0) return 0;
    mpu_vm_clock(&frame_refreshes);
    board_sounds();
    sFresh = 0;
    VM16(0x800ED5C2) = mpu_board - 7; // which board (its scenes' backgrounds go by it)
    sTableCount = 0;
    mpu_vm_call(0x8003FCD4, 0, 0, 0); // its dice: none yet (0 would be MP3's first sprites)
    if (fresh) { // what its variables are in a new game (its event 1, which puts the players at the start too)
        s32 entry = mpu_vm_overlay(0x36 + mpu_board - 7);
        for (k = 0; k < 4; k++) {
            at[k][0] = GwPlayer[k].clink; at[k][1] = GwPlayer[k].cidx;
            at[k][2] = GwPlayer[k].nlink; at[k][3] = GwPlayer[k].nidx;
        }
        sSetup = 2;
        VM16(MP1_OVLEVT) = 1;
        ((void (*)(void))entry)();
        // (where they all begin: Peach's, Yoshi's, Wario's, Luigi's and Eternal Star's isn't the first path. A loaded party's
        // players, and a test's, stand where they were.)
        s32 begins = GwSystem.current_turn <= 1;
        for (k = 0; k < 4; k++) begins = begins && at[k][0] == 0 && at[k][1] == 0;
        if (begins) {
            for (k = 0; k < 4; k++) MBMoveMasuSet(k, GwPlayer[k].clink, 0);
        } else for (k = 0; k < 4; k++) {
            GwPlayer[k].clink = at[k][0]; GwPlayer[k].cidx = at[k][1];
            GwPlayer[k].nlink = at[k][2]; GwPlayer[k].nidx = at[k][3];
        }
        mpu_vm_log(40, GwPlayer[0].clink, GwPlayer[0].cidx);
        if (!mpu_boo_own) mpu_vm_call(0x800597DC, 0xF, 0, 0); // no Boo of its own: MP3's stands there (ultimate_boards.c)
        mpu_load_board_made();
        mpu_vm_toll_over();
    }
    mpu_event_test_word(0); // (tests: who stands on Rainbow's tower)
    last_five_told();
    if (GWBoardFlagCheck(4)) mpu_vm_call(0x800597DC, 0x44, 0, 0); // (each star place has had it: no "first Star" again)
    {
        s32 entry = mpu_vm_overlay(0x36 + mpu_board - 7);
        spaces();
        sSetup = 1;
        VM16(MP1_OVLEVT) = event;
        ((void (*)(void))entry)();
        sSetup = 0;
    }
    if (sLeft && event != 4 && event != 3) {
        D_80105660_shared_board = sEventRet;
        sLeft = 0;
    }
    mpu_vm_log(3, mpu_board, sTableCount);
    return 1;
}

// The board's own events of a space (act: 1 passed, 2 after what that opened, 3 landed, 4 after that, 5, 7): run as MP3
// runs its own. How many there were.
// (Not the ones that open MP1's Chance Time, its overlay 1: that is MP3's turn's here, any game's version of it.)
static s32 chance_time(u32 fn) {
    if (sMp2) return 0;
    static const u32 sChance[] = { 0x800F970C, 0x800F79BC, 0x800F7F4C, 0x800F96C8, 0x800F8E08, 0x800F7E94, 0x800F8560, 0x800F8A94 };
    return fn - (u32)sBase == sChance[mpu_board - 7] - 0x80000000;
}

// Boo's of MP2's boards (not Big Boo's of Horror Land's night), when MP1's comes in his place.
static const u32 sBoo[] = { 0x8010BA48, 0x8010A1B0, 0x8010FDE0, 0x8010A724, 0x8010A56C, 0x8010ABC0 };
static s32 mp2_boo(u32 fn) {
    return sMp2 && mpu_vm_boo_on() && mpu_board >= 1 && fn - (u32)sBase == sBoo[mpu_board - 1] - 0x80000000;
}

// --- Boo Repellant ---------------------------------------------------------------------------------------------------
// MP3's item, which only its own Boo knew of. MP2's Boo (the same code on its six boards: `coins` and `star` are the two
// thefts, `got` where the star is handed over) and Mario Party's (his scene 0x65) are sent away by it here just the same.
#define REPELLANT 12
s32 MBItemFind(s32, s32);
void MBItemRemoveEmpty(s32);
s32 MB1Ev_TeresaSteal(s32);
s32 func_8010CA54_ChillyWaters(s32);
void mpu_vm_resume(u32 at); // (ultimate_vm.cpp)
#define JAL(a) (0x0C000000 | ((a) & 0x0FFFFFFF) >> 2)
typedef struct { u32 coins, star, got; } BooThefts;
static const BooThefts sBooThefts[6] = {
    { 0x8010AB7C, 0x8010A27C, 0x8010C2F8 }, { 0x801092E4, 0x801089E4, 0x8010AA38 }, { 0x80109C74, 0x80109374, 0x801106C8 },
    { 0x80109858, 0x80108F58, 0x8010AFD0 }, { 0x801096A0, 0x80108DA0, 0x8010ADF4 }, { 0x80109CF4, 0x801093F4, 0x8010B46C },
};
// "(Cough), (cough), (cough)": he comes back with nothing, on any board. Whoever sent him takes it as MP3's players take bad luck.
#define BOO_COUGHS 0x6215
void MBDlgWinExecY(s16, s32, s32);
void MBPlayerMotionSet(s16, s16, u16);
GW_PLAYER* MBPlayerGet(s32);
void MBVecForwardSet(Vec* out);
static u8 sCoughAlone; // (Mario Party's scene has the player's own there)
RECOMP_PATCH void MBDlgWinExec(s16 who, u32 mes) {
    const s32 cur = GwSystem.current_player_index;
    MBDlgWinExecY(who, mes, -1);
    if (mes != BOO_COUGHS || sCoughAlone || cur > 3 || MBPlayerGet(cur)->player_obj == NULL) return;
    MBVecForwardSet(&MBPlayerGet(cur)->player_obj->rot);
    MBPlayerMotionSet(-1, 3, 0);
    func_8004ACE0_main(0x286, cur);
    HuPrcSleep(60);
    MBPlayerMotionSet(-1, -1, 2);
}
static u32 sBooGives; // the call that hands the star over, while his excuse is in its place
static s32 repels(s32 victim) { return victim >= 0 && victim < 4 && MBItemFind(victim, REPELLANT) != -1; }
static void boo_sent_away(const BooThefts* t) {
    sBooGives = VM32(t->got);
    VM32(t->got) = JAL(t->coins); // (vm_boo_coins, once he is back)
}
// Big Boo's scene, back with the stars: it has words for one, two and three of them. Where it goes on for none (a jump past
// them), his excuse is called once, when everybody has sent him away.
#define BIG_BOO_NONE 0x801132C8
#define BIG_BOO_LEAVES 0x801133A8
#define BIG_BOO_COINS 0x80113100 // (and "I have brought 0 Coins!!! Be grateful to me!")
static u32 sBigGoesOn, sBigAt;
void mpu_theft_for(s32 frames); // netplay.c
void mpu_robbed_for(s32 pad, s32 frames);
s32 vm_boo_coins(s32 victim) {
    const BooThefts* t = &sBooThefts[(mpu_board - 1) % 6];
    if (sBigGoesOn != 0 && mpu_board == 3 && (u32)VM32(sBigAt) == JAL(t->coins)) {
        VM32(sBigAt) = sBigGoesOn;
        sBigGoesOn = 0;
        HuPrcSleep(30);
        MBDlgWinExec(7, BOO_COUGHS);
        if (sBigAt == BIG_BOO_COINS) mpu_vm_resume(BIG_BOO_LEAVES); // (or his window would be closed again, and "0 Coins" cheered)
        return 0;
    }
    if ((u32)VM32(t->got) == JAL(t->coins)) {
        VM32(t->got) = sBooGives;
        HuPrcSleep(30);
        MBDlgWinExec(7, BOO_COUGHS);
        return 0;
    }
    if (!repels(victim)) {
        s32 took;
        mpu_theft_for(600);
        mpu_robbed_for(GwPlayer[victim & 3].pad, 900);
        took = mpu_vm_call(t->coins | 1, victim, 0, 0);
        mpu_theft_for(0);
        mpu_robbed_for(0, 0);
        return took;
    }
    MB1Ev_TeresaSteal(victim);
    boo_sent_away(t);
    mpu_vm_resume(t->got - 0x14); // (where he comes back from a star's theft)
    return 0;
}
static s32 sBigTook, sBigLeft;
static void big_boo_one(void) {
    sBigTook += func_8010CA54_ChillyWaters((s32)HuPrcCurrentGet()->user_data);
    sBigLeft--;
    omDelPrcObj(NULL);
}
static void big_boo_empty(u32 at) {
    if (mpu_board != 3) return;
    sBigAt = at;
    sBigGoesOn = VM32(at);
    VM32(at) = JAL(sBooThefts[2].coins); // (vm_boo_coins)
}
s32 vm_boo_star(s32 victim) {
    const BooThefts* t = &sBooThefts[(mpu_board - 1) % 6];
    const s32 cur = GwSystem.current_player_index;
    s32 k, kept = 0;
    if (victim >= 0) {
        if (!repels(victim)) return mpu_vm_call(t->star | 1, victim, 0, 0);
        func_8010CA54_ChillyWaters(victim);
        boo_sent_away(t);
        return 0;
    }
    // Big Boo: a star of everybody's at once (he says himself how many he got, none too)
    for (k = 0; k < 4; k++) if (k != cur && GwPlayer[k].star > 0 && repels(k)) kept |= 1 << k;
    if (!kept) return mpu_vm_call(t->star | 1, victim, 0, 0);
    for (k = 0; k < 4; k++) {
        if (!(kept >> k & 1)) continue;
        func_8010CA54_ChillyWaters(k); // (one by one: the item's pictures are kept once, till it is all gone, a little after him)
        HuPrcSleep(20);
    }
    sBigTook = sBigLeft = 0;
    for (k = 0; k < 4; k++) {
        if (k == cur || GwPlayer[k].star <= 0 || (kept >> k & 1)) continue;
        sBigLeft++;
        omAddPrcObj(big_boo_one, 0x1000, 0, 0)->user_data = (void*)k;
    }
    while (sBigLeft > 0) HuPrcVSleep();
    if (sBigTook == 0) big_boo_empty(BIG_BOO_NONE);
    return sBigTook;
}

// Big Boo's other theft: everybody's coins at once. Who has none is left out of it, asked once as it begins: so are they
// who send him away, whose coins are out of his sight till its first pause.
static s16 sHidden[4];
static void coins_back(void) {
    s32 k;
    for (k = 0; k < 4; k++) {
        GwPlayer[k].coin += sHidden[k];
        sHidden[k] = 0;
    }
    omDelPrcObj(NULL);
}
s32 vm_boo_coins_all(u8* took) {
    const s32 cur = GwSystem.current_player_index;
    s32 k, kept = 0, left = 0;
    mpu_robbed_for(4, 900);
    for (k = 0; k < 4; k++) {
        took[k] = 0;
        if (k == cur || GwPlayer[k].coin == 0) continue;
        if (repels(k)) kept |= 1 << k;
        else left++;
    }
    for (k = 0; k < 4; k++) {
        if (!(kept >> k & 1)) continue;
        func_8010CA54_ChillyWaters(k);
        HuPrcSleep(20);
    }
    if (!left) {
        mpu_robbed_for(0, 0);
        if (kept) big_boo_empty(BIG_BOO_COINS);
        return 0;
    }
    if (kept) {
        for (k = 0; k < 4; k++) {
            sHidden[k] = kept >> k & 1 ? GwPlayer[k].coin : 0;
            GwPlayer[k].coin -= sHidden[k];
        }
        omAddPrcObj(coins_back, HuPrcCurrentGet()->priority, 0, 0);
    }
    mpu_theft_for(600);
    k = mpu_vm_call(0x8010A9B0 | 1, (s32)took, 0, 0);
    mpu_theft_for(0);
    mpu_robbed_for(0, 0);
    return k;
}

// Mario Party's Boo has a scene to himself, without the players' panels the item is shown at on a board: here it is held
// up to him.
static s16 sRepelSpark;
static void repel_spark(void) {
    static const s8 at[6][2] = { { -26, -20 }, { 22, 14 }, { 4, -30 }, { -20, 18 }, { 28, -14 }, { -2, 24 } };
    const s32 n = (s32)HuPrcCurrentGet()->user_data;
    const s16 group = HuSprGrpCreate(1, 0);
    s32 i;
    func_80055024_main(group, 0, sRepelSpark, 0);
    HuSprPriSet(group, 0, 9);
    HuSprAttrSet(group, 0, 0x1000);
    func_80054904_main(group, 0, 148 + at[n][0], 76 + at[n][1]);
    func_80055420_main(group, 0, 0xFF, 0xFF, 0xFF);
    for (i = 0; i < 26; i++) {
        HuSprScaleSet(group, 0, i * 0.1f, i * 0.1f);
        func_80055458_main(group, 0, 0xFF - i * 10);
        HuPrcVSleep();
    }
    HuSprGrpKill(group);
    omDelPrcObj(NULL);
}
static s16 repel_picture(s32 id) {
    void* data = DataRead(id);
    const s16 picture = func_80055810_main(data);
    DataClose(data);
    return picture;
}
s32 vm_boo_takes(s32 star, s32 victim) { // (its 0x800F7B54: he is off, takes it, and gives it)
    s16 bottle, charm, group;
    s32 i, k;
    if (!repels(victim)) {
        s32 got;
        if (!star) mpu_robbed_for(GwPlayer[victim & 3].pad, 900); // (he may press against it)
        got = mpu_vm_call(0x800F7B54 | 1, star, victim, 0);
        mpu_robbed_for(0, 0);
        return got;
    }
    GwPlayer[victim].itemNo[MBItemFind(victim, REPELLANT)] = -1;
    MBItemRemoveEmpty(victim);
    bottle = repel_picture(0x21002C);
    charm = repel_picture(0x1301BA);
    sRepelSpark = repel_picture(0x1301B9);
    group = HuSprGrpCreate(2, 2); // (as MB1Ev's 0x801127D8: the bottle, and what comes out of it)
    func_800550F4_main(group, 0, 1);
    func_80055024_main(group, 0, bottle, REPELLANT);
    HuSprPriSet(group, 0, 9);
    HuSprAttrSet(group, 0, 0x1000);
    func_800554C4_main(group, 0, -1);
    func_80055024_main(group, 1, charm, 0);
    HuSprPriSet(group, 1, 9);
    HuSprAttrSet(group, 1, 0x9000);
    func_80055420_main(group, 1, 0xFF, 0xFF, 0xFF);
    HuSprScaleSet(group, 1, 2.0f, 2.0f);
    func_800554C4_main(group, 1, 0);
    func_80054904_main(group, 1, -0x14, -5);
    for (i = -32; i <= 78; i += 5) {
        func_80054904_main(group, 0, 200, i);
        HuPrcVSleep();
    }
    HuPrcSleep(10);
    HuSprAttrReset(group, 1, 0x8000);
    k = HuAudFXPlay(0x14C);
    for (i = 0; i < 24; i++) {
        omAddPrcObj(repel_spark, 0x1000, 0, 0)->user_data = (void*)(i % 6);
        HuPrcSleep(i % 6 == 5 ? 7 : 2);
    }
    HuPrcSleep(30);
    HuAudFXStop(k);
    HuSprAttrSet(group, 1, 0x8000);
    for (i = 15; i >= 0; i--) {
        func_80055458_main(group, 0, i * 16);
        HuPrcVSleep();
    }
    HuSprGrpKill(group);
    HuSprKill(charm);
    HuSprKill(bottle);
    HuSprKill(sRepelSpark);
    sCoughAlone = 1;
    MBDlgWinExec(7, BOO_COUGHS);
    sCoughAlone = 0;
    HuPrcSleep(10);
    k = GwSystem.current_player_index & 3; // (as its own theft of nothing ends)
    mpu_vm_call(0x8003E81C, VM32(0x800F9608), 2, 0);
    HuPrcSleep(5);
    mpu_vm_call(0x80060468, 0x44A, VM8(MP1_PLAYER(k) + 4), 0);
    HuPrcSleep(50);
    return 0;
}

static void mp2_before(void);
static void mp2_after(void);
s32 mpu_vm_event(s16 space, s16 act, s32 run) {
    s32 t, n = 0, ret = 0;
    if (!mpu_vm_on()) return 0;
    if ((act == 2 || act == 4) && sEventSpace >= 0) space = sEventSpace;
    if (run) sEventSpace = act == 1 || act == 3 ? space : -1;
    if (sMp2 && run) mp2_before();
    if (!sMp2 && run && act == 1) last_five_told(); // (the board may not have been made anew since the turns became the last five)
    sInEvent = run && !sMp2;
    for (t = 0; t < sTableCount; t++) {
        s16* row = (s16*)sTables[t];
        for (; row[0] != -1; row += 4) {
            s16* e = *(s16**)(row + 2);
            if (row[0] != space) continue;
            for (; e != NULL && e[0] != 0; e += 4) {
                u32 fn = *(u32*)(e + 2);
                if (e[0] != act || (act == 3 && chance_time(fn))) continue;
                n++;
                if (!run) continue;
                mpu_vm_log(4, space, act);
                D_80105288_shared_board = 0;
                if (act == 1 && mp2_boo(fn)) {
                    mpu_vm_boo();
                } else if (e[1] == 1) {
                    ((void (*)(void))fn)();
                } else {
                    HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj((process_func)fn, 0x4800, 0, 0));
                    HuPrcChildWait();
                }
                ret |= D_80105288_shared_board;
            }
        }
    }
    if (sMp2 && run) mp2_after();
    if (run) sInEvent = 0;
    if (n && run) {
        D_80105288_shared_board = ret;
        sEventRet = ret;
        mpu_vm_log(5, space, ret);
    }
    return n;
}

// The space whose passing opened a scene, till what comes after that has run (act 2); -1 none.
s32 mpu_vm_event_open(void) {
    return mpu_vm_on() ? sEventSpace : -1;
}

// --- What MP1's functions are here -----------------------------------------------------------------------------------

void vm_nothing(void) {
}
// The flags of MP1 (0x80059798) and MP2 (0x80068328). One of each tells a minigame that it is played on Minigame Island or on
// the Coaster, where Hot Rope Jump goes on to 40 and to 50 jumps: so it does in the speedrun (ultimate_tour.h).
void mpu_vm_long_rules(s32 on) {
    sLongNext = on;
}
// ... and there a minigame is over as soon as the person is out of it, whoever else is still in (ultimate_goals.h's list).
static s32 ends_early(void) {
    return (sLongRules & 2) && sScene != 0x6F && sScene != 0x5F && sScene != 0x60; // (not their pages of rules)
}
s32 vm_flag1(s32 n) {
    if (n == 0x2B && sMiniOn && sLongRules && (sMiniGame == 47 || ends_early())) return 1;
    return VM8(0x800ED148 + n / 8) & (1 << (n & 7));
}
s32 vm_flag2(s32 n) {
    if (n == 0xC && sMiniOn && sLongRules && (sMiniGame == 38 || ends_early())) return 1;
    return VM8(0x800F8CD8 + n / 8) & (1 << (n & 7));
}
// A board's song goes down before a scene's fanfare and comes up again after it (0x800500A4 and 0x80050160: in fifteen frames
// and in seventy-five). The scene waits for both: without them the star's next words came that much too soon.
void func_8004A9DC_main(s8 volume);
#define SONG_FULL 127
void vm_song_dip(void) {
    s32 k;
    for (k = 14; k > 0; k--) {
        func_8004A9DC_main(SONG_FULL * k / 15);
        HuPrcVSleep();
    }
    func_8004A9DC_main(0);
}
void vm_song_rise(void) {
    s32 k;
    for (k = 1; k < 75; k++) {
        func_8004A9DC_main(SONG_FULL * k / 75);
        HuPrcVSleep();
    }
    func_8004A9DC_main(SONG_FULL);
}
// A player is put on a space (0x8004D7D8). MP1's others stand beside the middle of theirs all the time; MP3's go aside only as
// somebody walks up to them, and so they do when a space's event brings somebody (DK's boulder).
void MBPlayerPosFixSet(s32 player, s32 frames);
void vm_place(s16 player, s16 link, s16 at) {
    GW_PLAYER* p = MBPlayerGet(player);
    s32 k;
    if (link >= 0) p->clink = p->nlink = link;
    if (at >= 0) p->cidx = at, p->nidx = at + 1;
    if (!sInEvent || p != MBPlayerGet(-1)) return;
    for (k = 0; k < 4; k++) if (&GwPlayer[k] != p) MBPlayerPosFixSet(k, 8);
}
// Something MP3 has no need of that is a process its caller waits for: one that ends at once.
static void done_at_once(void) {
    omDelPrcObj(NULL);
    while (1) HuPrcVSleep();
}
void* vm_wait_nothing(void) {
    return omAddPrcObj((process_func)done_at_once, 0x1002, 0, 0);
}
// The board's picture drawn open from the left and shut again (Luigi's gates change over between two rounds, when it is shut).
void* func_800F292C_shared_board(void);
void* func_800F29EC_shared_board(void);
void* vm_board_open(void) {
    return func_800F29EC_shared_board();
}
void* vm_board_shut(void) {
    return func_800F292C_shared_board();
}
// The View Map of a board's event. MP3's stays open while mbCameraBtnF is on, which its own events turn on for it; MP2 has no
// such thing, and the map went as it came.
extern s16 mbCameraBtnF, mbItemBtnF;
void MBMapScrollExec(s32 pad);
void omPrcSetStatBit(Process*, s32);
void omPrcResetStatBit(Process*, s32);
void vm_map_scroll(s32 pad) {
    s16 camera = mbCameraBtnF, item = mbItemBtnF;
    mbCameraBtnF = 1;
    mbItemBtnF = 0;
    omPrcSetStatBit(HuPrcCurrentGet(), 0x80);
    MBMapScrollExec(pad);
    omPrcResetStatBit(HuPrcCurrentGet(), 0x80);
    mbCameraBtnF = camera;
    mbItemBtnF = item;
}
// A junction of MP2's own code (Space Land's middle, 0x8010E828; the locked gates; some of Horror and Bowser Land's): the
// buttons' help beside the arrows (each board's own 0x80103BC4 and 0x80103C94) is MP3's, which turns on MP3's words for R and Z and is put away while a map shows.
void MB1_BranchHelpStart(void);
void MB1_BranchHelpEnd(void);
void vm_help_start(void) {
    MB1_BranchHelpStart();
}
void vm_help_end(void) {
    MB1_BranchHelpEnd();
}
// The arrows at a crossroad of a board of MP1's (its 0x8003C14C, which waits for the choice): R and Z show the map meanwhile, as at MP3's.
s32 func_800D7518_shared_board(void* arrows);
s32 vm_way_chosen(void* arrows) {
    s32 way;
    mbCameraBtnF = 1;
    way = func_800D7518_shared_board(arrows);
    mbCameraBtnF = 0;
    return way;
}
// "See Map" in a scene of a board of MP1's (its func_8004F28C: the scene, and its event that asks again): the board comes up
// for its map alone (event 3, as MP3's own MB1_BoardReload: func_800FF0F8's map), then that scene again.
void vm_see_map(s32 scene, s16 event) {
    mpu_vm_log(31, scene, event);
    sScene = scene;
    sSceneEvent = event;
    if (sGuestBoo) {
        mpu_board = sGuestBoard;
        omOvlCallEx(sGuestBoard < 1 ? D_80101B40_shared_board[GwSystem.current_board_index] : 0x48, 3, 0x192);
        return;
    }
    omOvlCallEx(omovl, 3, 0x92);
}
s32 mpu_vm_boo_map(void) { // whether the board is up for his scene's map
    return sGuestOn && sGuestBoo && mpu_board < 7;
}
// The faces and signs on the whole map (Z). MP2's numbers for them aren't MP3's: its 6 is Toad at the star (MP3's
// Waluigi), its 11 Baby Bowser (MP3's star, the one that glows), and Bowser Land's 13 and 14 are past MP3's list. The
// pictures are MP2's own (ultimate_boards.c map_marks).
s32 func_800D771C_shared_board(s32, void*, s32, s32);
void func_800D7790_shared_board(s32, void*, s32, s32);
static s32 map_mark(s32 kind) {
    return kind == 6 ? 11 : kind == 11 ? 6 : kind >= 13 ? kind - 13 : kind;
}
s32 vm_map_mark(s32 kind, void* object, s32 x, s32 y) {
    return func_800D771C_shared_board(map_mark(kind), object, x, y);
}
void vm_map_mark_at(s32 kind, void* place, s32 x, s32 y) {
    func_800D7790_shared_board(map_mark(kind), place, x, y);
}
s32 vm_minus(void) {
    return -1;
}

static s32 file(s32 id) {
    return id + (sMp2 ? MP2_FILES : MP1_FILES);
}
// A file of Luigi's or Peach's while the player last asked about is Waluigi or Daisy: theirs, or NULL.
s32 mpu_vm_own_file(s32 id, s32 chr, void* to, s32 game);
#define WINS 0x400 // (Waluigi wins and loses as himself, not in Luigi's movements)
#define BULB (sMiniOn && !sMp2 && sMiniGame == 46 ? 0x200 : 0) // Running of the Bulb: Daisy holds it further from her
void* HuMemMemoryAllocPerm(s32);
s32 mpu_vm_who(s32 id);
static s32 sAsMotion;     // 0x100: the file is asked for its movement alone (vm_motion_file)
static s32 sWhose;        // the last file's: 6, 7, or 0 for the one it is of
static u8 sWho[256];      // a minigame's models: whose each is, the same way
// MP1's results: the large faces' movements, a file a frame, are the first's (Luigi's 0x34-0x53, Peach's 0x82-0xBB) and the
// last's (0x54-0x81, 0xBC-0xF2). With both Waluigi and Luigi in the game the one asked about last was shown. His character, or
// -1: another file (the first frame of all is a standing face too, any player's).
static s32 face_whose(s32 id) {
    s32 n = id & 0xFFFF, last;
    if (sMp2 || sMiniOn || (sScene != 0x64 && sScene != 0x40) || id >> 16 != 0x10 || n <= 0x34 || n > 0xF2 || n == 0x82) return -1;
    last = (n >= 0x54 && n < 0x82) || n >= 0xBC;
    return GwPlayer[VM16(0x800ED154 + (last ? 3 : 0) * 2) & 3].chr;
}
s32 mpu_outfit(s32 pad, s32 chr); // (mpu_whose.cpp)
static void* own_file(s32 id) {
    s32 k, size;
    void* p;
    if (sMiniOn && !sMp2 && sMiniGame == 9 && sScene == 8 && id == 0x1A0004) { // the player's own Yoshi (0x800F946A), in his costume
        GW_PLAYER* rider = &GwPlayer[VM16(0x800F946A) & 3];
        s32 worn = rider->chr == 3 ? mpu_outfit(rider->pad, 3) : 0;
        size = worn > 0 ? mpu_vm_own_file(id, 0x100 | worn, NULL, 1) : 0;
        if (size == 0 || (p = HuMemMemoryAllocPerm(size)) == NULL) return NULL;
        mpu_vm_own_file(id, 0x100 | worn, p, 1);
        return p;
    }
    if (sMiniOn) {
        static const s8 of[7] = { -1, 0, 1, 3, 4, 5, 2 }; // MP1's characters by their files' directory
        s32 whose = sWhose = mpu_vm_who(id);
        if (whose == 0 && !sMp2 && sAsMotion == 0 && id >> 16 >= 1 && id >> 16 <= 6 && ((id & 0xFFFF) == 0x9E || (id & 0xFFFF) == 0x9F)) {
            whose = of[id >> 16]; // (one of the six in one of MP2's costumes: that model on MP1's bones)
            size = mpu_vm_own_file(id, whose, NULL, 1);
        } else {
            size = whose != 0 ? mpu_vm_own_file(id, whose, NULL, (1 + sMp2) | sAsMotion | BULB | 0x400) : 0;
        }
        mpu_vm_log(27, id, sWhose != 0 ? size : -1);
        if (size == 0) return NULL;
        p = HuMemMemoryAllocPerm(size);
        if (p) mpu_vm_own_file(id, whose, p, (1 + sMp2) | sAsMotion | BULB | 0x400);
        else mpu_vm_log(25, id, size);
        return p;
    }
    s32 face = face_whose(id);
    for (k = 6; k < 8; k++) {
        if (face >= 0 ? face != k : (VM32(0x802F0044 + (k - 6) * 4) != k && id != (sMp2 ? 0x440002 : 0x130004))) continue;
        if ((size = mpu_vm_own_file(id, k, NULL, (1 + sMp2) | BULB | WINS)) == 0) continue;
        p = HuMemMemoryAllocPerm(size);
        if (p) mpu_vm_own_file(id, k, p, (1 + sMp2) | BULB | WINS);
        else mpu_vm_log(25, id, size); // (no room for it)
        return p;
    }
    return NULL;
}
// Luigi or Peach as a scene has them (1, 2), as who it means: Waluigi or Daisy when that one was asked for last.
static s32 twin(s32 chr) {
    s32 last = chr == 1 || chr == 2 ? VM32(0x802F0040 + chr * 4) : chr;
    return last == chr + 5 ? last : chr;
}

#define PLAYER_MODEL 0xE0
s32 vm_player_model(s16 player) {
    GW_PLAYER* p = &GwPlayer[player < 0 ? GwSystem.current_player_index : player];
    return PLAYER_MODEL + p->chr;
}

void MBPlayerModelCreate(s16 player, u32* motions, s32 kind);
// A scene that needs the players' own board models (the counters move with them) makes them again.
// Their movements are the scene's own list (MP1's files), which its numbers go by.
// MP1's scenes have MP1's characters (MP3's have other bones: Yoshi crouches in MP1's movements). Waluigi's and Daisy's
// files are made from Luigi's and Peach's (mpu_vm_own_file): OWN marks one, func_8000B108_main and func_800D8E88 make it.
#define OWN 0x40000000
#define OWN_DAISY 0x20000000
#define OWN_MP2 0x10000000
// (bits 24 to 26: one of the other six, + 1, in one of MP2's costumes in MP1's scenes)
static u32 theirs(s32 id, s32 chr) {
    if ((chr < 6 && sMp2) || mpu_vm_own_file(id, chr, NULL, (1 + sMp2) | WINS) == 0) return file(id);
    if (chr < 6) return OWN | (chr + 1) << 24 | id;
    return OWN | (chr == 7 ? OWN_DAISY : 0) | (sMp2 ? OWN_MP2 : 0) | id;
}
void* mpu_vm_own_data(u32 id) {
    s32 chr = id & OWN_DAISY ? 7 : 6, game = id & OWN_MP2 ? 2 : 1, size;
    void* p;
    if (!(id & OWN) || (id & 0x80000000)) return NULL;
    if (id >> 24 & 7) chr = (id >> 24 & 7) - 1;
    id &= 0x00FFFFFF;
    game |= BULB | WINS;
    size = mpu_vm_own_file(id, chr, NULL, game);
    p = HuMemMemoryAllocPerm(size);
    if (p != NULL) mpu_vm_own_file(id, chr, p, game);
    return p;
}
extern s16 D_80102AB8_shared_board[];
RECOMP_PATCH s16 func_800D8E88_shared_board(s32 id) {
    void* own = mpu_vm_own_data(id);
    s16 motion = func_8001F1FC_main(own ? own : DataRead(id), 8);
    D_80102AB8_shared_board[motion]++;
    return motion;
}
static Object* character(s32 chr, s32 id, s32 shadow, f32 size, f32 shadow_size, u32* motions) {
    static u32 list[24];
    u32 i;
    list[0] = motions != NULL && motions[0] < 23 ? motions[0] : 0;
    for (i = 1; i <= list[0]; i++) list[i] = theirs(motions[i], chr);
    return MBModelFileCreate(theirs(id, chr), shadow == -1 ? -1 : file(shadow), size, shadow == -1 ? 0.0f : shadow_size, list[0] ? list : NULL);
}
static u8 sWhose1[256];    // by a model's number: whose it is of MP1's scenes', + 1 (mp1_character)
static u8 sPlain[256];     // ... and one that is no model of the board's (vm_form_file)
static u8 sCharacter[256]; // by a model's number: it is a player's character (vm_model_seen)
static void character_model(Object* o, u8 on) {
    s16 n = o != NULL && o->omObj1 != NULL ? o->omObj1->model[0] : -1;
    if (n >= 0 && n < 256) {
        sCharacter[n] = on;
        sPlain[n] = 0;
    }
}
// (MP1's own tables: 0x800C54A8 the characters' models, 0x800C5490 their movements on the boards)
static Object* mp1_character(s32 chr, u32* motions) {
    s32 as = chr == 6 ? 1 : chr == 7 ? 2 : chr, model = VM8(0x800C54A8 + as);
    s32* t = (s32*)WIN(0x800C4350 + model * 16);
    Object* o = character(chr, t[0], t[1], *(f32*)&t[2], *(f32*)&t[3], motions != NULL ? motions : (u32*)WIN(VM32(0x800C5490 + as * 4)));
    if (o != NULL) {
        o->unk8 = model;
        character_model(o, 1);
        if (o->omObj1 != NULL && (u16)o->omObj1->model[0] < 256) sWhose1[o->omObj1->model[0]] = chr + 1;
    }
    return o;
}
// MP1's 0x800211BC: how much of a model is seen. A character's is how much is gone (its shadow's isn't).
// A movement given back (MP1's 0x800399F0, MP2's 0x8003E888): none (-1, Look Away's) is nobody's, where the games' own mark
// whatever is before their list of them as gone: the head of its piece of memory.
void func_80033354_main(s16 motion);
void vm_motion_free(s16 motion) {
    if (motion >= 0) func_80033354_main(motion);
}
void func_8001F9E4_main(s16 model, u8 seen);
void vm_model_seen(s16 model, u8 v) {
    func_8001F9E4_main(model, model >= 0 && model < 256 && sCharacter[model] ? 255 - v : v);
}
static void own_size(void) { // (MP3's func_800F248C: a player is as large as it was made, unless a scene says otherwise)
    GW_PLAYER* p = HuPrcCurrentGet()->user_data;
    for (;;) {
        HuPrcVSleep();
        if (!(p->stat & 4)) HuVecCopyXYZ(&p->player_obj->scale, 1.0f, 1.0f, 1.0f);
    }
}
void vm_board_model(s16 player, u32* motions) {
    s16 who = player < 0 ? GwSystem.current_player_index : player;
    GW_PLAYER* p = &GwPlayer[who & 3];
    Process* proc;
    if (sSetup) return; // (the board's own are MP3's)
    p->turn = who;
    p->player_obj = mp1_character(p->chr, motions);
    proc = omAddPrcObj(own_size, 0x5000, 0, 0);
    p->unk_20 = proc;
    proc->user_data = p;
}
void vm_board_model_own(s16 player) { // (with the board's movements)
    vm_board_model(player, NULL);
}

// MP2's scenes ask for the players' models one after the other: whose the next Luigi (0) or Peach (1) is.
static s32 new_player(s32 peach) {
    s32 k, n = 0, at[4];
    for (k = 0; k < 4; k++) {
        s32 chr = GwPlayer[k].chr;
        if (chr == 1 + peach || chr == 6 + peach) at[n++] = chr;
    }
    return n ? at[sAsked[peach]++ % n] : -1;
}
// MP1's MBModelCreate(model, motions): its table of the boards' models; a player's (vm_player_model) is MP3's.
// Eternal Star's opening: Baby Bowser waits beside MP1's picture until he is called, where a wide window shows him.
static void cohort(void) {
    Object* o = HuPrcCurrentGet()->user_data;
    f32 x;
    MBModelDispOff(o);
    HuPrcVSleep();
    HuPrcVSleep();
    x = o->coords.x;
    while (o->coords.x == x) HuPrcVSleep();
    MBModelDispOn(o);
    omDelPrcObj(NULL);
    for (;;) HuPrcVSleep();
}
void mpu_vm_loading(s32 on);
Object* vm_model_create(u8 model, u32* motions) {
    static u32 list[24];
    s32* t = (s32*)(sBase + ((sMp2 ? 0x800CB160 : 0x800C4350) & 0x7FFFFF) + model * 16);
    u32 i;
    // Rock, Paper, Mario's three out of the pipes are the game's own, whoever plays and whatever they wear.
    const s32 plain = sMp2 && sMiniOn && sMiniGame == 205 && model < 6;
    if (model < 6 && !plain) { // one of its characters: MP3's of the player who has it (Waluigi goes by Luigi, Daisy by Peach)
        s32 k;
        for (k = -1; k < 4; k++) {
            s32 chr = GwPlayer[k < 0 ? GwSystem.current_player_index & 3 : k].chr;
            if ((chr == 6 ? 1 : chr == 7 ? 2 : chr) == model) {
                model = PLAYER_MODEL + chr;
                break;
            }
        }
    }
    if (model >= PLAYER_MODEL) {
        s32 chr = model - PLAYER_MODEL;
        if (!sMp2) return mp1_character(chr, motions);
        if (motions != NULL && motions[0] < 23 && chr < 6) {
            list[0] = motions[0];
            for (i = 1; i <= motions[0]; i++) list[i] = file(motions[i]);
            return MBModelCreate(D_8010175C_shared_board[chr], list);
        }
        return MBModelCreate(D_8010175C_shared_board[chr], D_80101734_shared_board[chr]);
    }
    if (sMp2 && !plain && (t[0] & 0xFFFF) >= 0xD1 && (t[0] & 0xFFFF) <= 0xDD && ((t[0] >> 16) == 3 || (t[0] >> 16) == 7)) {
        // MP2's Luigi or Peach in some costume: theirs who play as Waluigi or Daisy too
        s32 chr = new_player((t[0] >> 16) == 7);
        if (chr >= 6 && motions == NULL) return MBModelCreate(D_8010175C_shared_board[chr], D_80101734_shared_board[chr]);
        // (the scene's own movements by its own numbers: with their boards' ones they slid about in the wrong ones)
        if (chr >= 6) {
            Object* o = character(chr, (t[0] & ~0xFFFF) | 0xD1, t[1], *(f32*)&t[2], *(f32*)&t[3], motions);
            character_model(o, 0);
            return o;
        }
    }
    list[0] = 0;
    if (motions != NULL && motions[0] < 23) {
        list[0] = motions[0];
        for (i = 1; i <= motions[0]; i++) list[i] = file(motions[i]);
    }
    mpu_vm_log(6, model, t[0]);
    {
        // (the cards by Peach's seeds and the heads in Wario's cannons, one for each of MP1's characters: Waluigi's and Daisy's are made)
        const s32 card = !sMp2 && model >= 0x1D && model <= 0x22 ? twin(model - 0x1D) : !sMp2 && model >= 0x45 && model <= 0x4A ? twin(model - 0x45) : 0;
        Object* o;
        mpu_vm_loading(plain ? 3 : !sMp2 && t[0] == 0x000A00CD ? 2 : 0); // (the star on the bow of Luigi's ship: MP1 lights it cream)
        o = MBModelFileCreate(card > 5 ? theirs(t[0], card) : file(t[0]), file(t[1]), *(f32*)&t[2], *(f32*)&t[3], list[0] ? list : NULL);
        mpu_vm_loading(0);
        if (o != NULL) o->unk8 = model;
        character_model(o, !sMp2 && (model == 6 || model == 0x6D)); // (Bowser and the Boo who steals fade like the players)
        if (!sMp2 && sScene == 0x62 && model == 0x78 && o != NULL) omAddPrcObj(cohort, 0x1000, 0, 0)->user_data = o;
        return o;
    }
}

// A copy of a model: MP3's looks its size up in its own table by the number, which is MP1's here: the first one's then.
Object* MBModelLinkCreate(Object* from);
Object* vm_model_copy(Object* from) {
    Object* o = MBModelLinkCreate(from);
    s32 k;
    if (o == NULL) return o;
    for (k = 0x3C; k <= 0x40; k += 4) { // the model, its shadow
        u8* a = *(u8**)((u8*)from + k);
        u8* b = *(u8**)((u8*)o + k);
        if (a != NULL && b != NULL) (*(f32**)(b + 0x5C))[1] = (*(f32**)(a + 0x5C))[1];
    }
    if (from->omObj1 != NULL && from->omObj1->model[0] >= 0 && from->omObj1->model[0] < 256) character_model(o, sCharacter[from->omObj1->model[0]]);
    return o;
}

// A window hidden and shown whole (MP1's 0x80071598 and 0x8007166C: every picture it is made of).
#define GROUP(w) (((u8**)0x800CDD70)[*(s16*)(sWindows + (w) * 0x27C + 0x6C)])
static u32 sHid[40];
static s16 sHidIn[40]; // (its sprites' group and one, while it is hidden)
void vm_win_hide(s16 w) {
    u8* g = GROUP(w);
    s32 k, n = *(u16*)(g + 0xA);
    if (sHidIn[w] != *(s16*)(sWindows + w * 0x27C + 0x6C) + 1) sHid[w] = 0;
    sHidIn[w] = *(s16*)(sWindows + w * 0x27C + 0x6C) + 1;
    for (k = 0; k < n && k < 32; k++) {
        u8* m = ((u8**)(g + 0x10))[k];
        if (m == NULL || (*(s32*)(m + 0x5C) & 0x8000)) continue;
        HuSprAttrSet(*(s16*)(sWindows + w * 0x27C + 0x6C), k, 0x8000);
        sHid[w] |= 1u << k;
    }
}
// The buttons in a hidden window's words are pictures MP3 makes as it gets to them, after the window was hidden: START and
// A stood alone under the results while they were still told. (every frame)
static void windows_hidden(void) {
    s32 w;
    for (w = 0; w < 40; w++) {
        if (sHidIn[w] == 0) continue;
        if (*(s16*)(sWindows + w * 0x27C + 0x6C) + 1 == sHidIn[w] && GROUP(w) != NULL) vm_win_hide(w); // (it may have gone with its scene)
        else sHidIn[w] = 0;
    }
}
void vm_win_pri(s16 w, s16 pri) {
    u8* win = sWindows + w * 0x27C;
    func_8005BE30_main(w, pri);
    if (*(s16*)(win + 0x274) >= 0) HuSprPriSet(*(s16*)(win + 0x6C), *(s16*)(win + 0x274), pri + 1);
    if (*(s16*)(win + 0x276) >= 0) HuSprPriSet(*(s16*)(win + 0x6C), *(s16*)(win + 0x276), pri + 1);
}
// The big letters ("RESULTS"): MP3's own maker, in its own structure; the sprites' numbers go where MP1 has them
// (groups at 0x14, pictures at 0x34; MP3's at 0x20 and 0x40).
s16 big_letters(void*, const char*, u8, s16, s16) asm("func_8003A308_main");
void func_80037258_main();
void mpu_letters(s16* groups); // (ultimate_vm.cpp: a progress bar behind them does not stretch them)
s16 vm_letters(u8* m, const char* text, u8 kind, s16 x, s16 y) {
    static s32 own[0x100 / 4];
    s32 k;
    s16 r = big_letters(own, text, kind, x, y);
    mpu_letters((s16*)((u8*)own + 0x20));
    for (k = 0; k < 16; k++) {
        ((s16*)(m + 0x14))[k] = ((s16*)((u8*)own + 0x20))[k];
        ((s16*)(m + 0x34))[k] = ((s16*)((u8*)own + 0x40))[k];
    }
    return r;
}
// (MP2 has them where MP3 does.)
s16 vm_letters2(u8* m, const char* text, u8 kind, s16 x, s16 y) {
    static s32 own[0x100 / 4];
    s32 k;
    s16 r = big_letters(own, text, kind, x, y);
    mpu_letters((s16*)((u8*)own + 0x20));
    for (k = 0; k < 16; k++) {
        ((s16*)(m + 0x20))[k] = ((s16*)((u8*)own + 0x20))[k];
        ((s16*)(m + 0x40))[k] = ((s16*)((u8*)own + 0x40))[k];
    }
    return r;
}
void vm_letters_close2(u8* m) {
    s32 k;
    for (k = 0; k < 16; k++) {
        if (((s16*)(m + 0x20))[k] != -1) HuSprGrpKill(((s16*)(m + 0x20))[k]);
        if (((s16*)(m + 0x40))[k] != -1) HuSprKill(((s16*)(m + 0x40))[k]);
        ((s16*)(m + 0x20))[k] = ((s16*)(m + 0x40))[k] = -1;
    }
    func_80037258_main();
}
s16 func_8000B838_main(s32);
static u32 text2(u32 id, s32 room);
s16 HmfAnimRead(HmfData* to, s32 id, char* name);
s16 vm_anim_read(HmfData* to, s32 id, char* name) {
    return HmfAnimRead(to, file(id), name);
}
// Chance Time writes its names out: it asks for the first one's character, then the second's.
static const char sWALUIGI[] = "WALUIGI", sDAISY[] = "DAISY";
s32 mpu_vm_s0(void); // (ultimate_vm.cpp)
void vm_win_insert2(s16 win, u32 what, s16 k) {
    s32 at = mpu_vm_s0();
    if (!sPaused && sMiniOn && (sScene == 0x5F || sScene == 0x60) && what >= 0x1BA && what < 0x1C0 && at >= 0 && at < 4 && GwPlayer[at].chr > 5) {
        what = (u32)(GwPlayer[at].chr == 6 ? sWALUIGI : sDAISY); // (a page of rules names the player its s0 is at)
    }
    if (!sPaused && what >= 0x1BA && what < 0x1C0) { // (those texts are a character's number, which MP3 has no text by)
        static const char* const plain[6] = { "MARIO", "LUIGI", "PEACH", "YOSHI", "WARIO", "DK" };
        what = (u32)plain[what - 0x1BA];
    }
    if (sPaused && what >= 0x1BA && what < 0x1C0) { // the pause's names, player by player: who each really is
        static const char* const names[8] = { "\x05MARIO\x08", "\x05LUIGI\x08", "\x05PEACH\x08", "\x05YOSHI\x08", "\x05WARIO\x08", "\x05" "DK\x08", "\x05WALUIGI\x08", "\x05" "DAISY\x08" };
        s32 n, chr = what - 0x1BA;
        for (n = 0; n < 4 && GwPlayer[sPauseNames & 3].chr % 6 != chr % 6 && GwPlayer[sPauseNames & 3].chr != chr + 5; n++) sPauseNames++;
        if (n < 4) chr = GwPlayer[sPauseNames++ & 3].chr;
        func_8005B6BC_main(win, (u32)names[chr & 7], k);
        return;
    }
    if (sScene == 0x34 && what >= 0x80000000) {
        const char* t = (const char*)what;
        s32 stand = t[0] == 'L' && t[1] == 'U' && t[2] == 'I' ? 1 : t[0] == 'P' && t[1] == 'E' && t[2] == 'A' ? 2 : -1;
        s32 first = VM32(0x802F004C), last = VM32(0x802F0040), chr = k == 0 ? first : last;
        if (stand > 0 && k < 2) {
            if (chr != stand && chr != stand + 5) chr = k == 0 ? last : first;
            if (chr == 6 && stand == 1) what = (u32)sWALUIGI;
            if (chr == 7 && stand == 2) what = (u32)sDAISY;
        }
    }
    func_8005B6BC_main(win, text2(what, 1 + (k & 3)), k);
}
// The width of a word to come in a text, for the window's size.
void func_8006022C_main(u32 mes, s16 k);
void vm_size_insert(u32 what, s16 k) {
    func_8006022C_main(text2(what, 1 + (k & 3)), k);
}
void vm_back_load(s32 n) {
    MBBackCreate(n, 1);
}
void vm_letters_kill(u8* m) {
    s32 k;
    for (k = 0; k < 16; k++) {
        if (((s16*)(m + 0x14))[k] != -1) HuSprGrpKill(((s16*)(m + 0x14))[k]);
        if (((s16*)(m + 0x34))[k] != -1) HuSprKill(((s16*)(m + 0x34))[k]);
        ((s16*)(m + 0x14))[k] = ((s16*)(m + 0x34))[k] = -1;
    }
}
void vm_letters_close(u8* m) {
    vm_letters_kill(m);
    func_80037258_main();
}
void vm_win_show(s16 w) {
    s32 k;
    for (k = 0; k < 32; k++) {
        if (sHid[w] & (1u << k)) HuSprAttrReset(*(s16*)(sWindows + w * 0x27C + 0x6C), k, 0x8000);
    }
    sHid[w] = sHidIn[w] = 0;
}
// (MP2's 0x8007A7FC: a view's edges and back, from the view at +0x30. Balloon Burst draws it a frame before it is made.)
void func_8004BCE4_main(void* view);
void vm_view_edges(u8* view) {
    if (*(void**)(view + 0x30) != NULL) func_8004BCE4_main(view);
}
// Mecha-Marathon's toys (MP2's files 0x350010 to 0x350021: the head's six colours, the body's, the elbows', three a player
// in the players' order): Waluigi's and Daisy's are Wario's purple and Donkey Kong's orange in shades of their own, not
// Luigi's green and Peach's pink. A picture's head has where its colours are at +0xC and how many at +0x1A.

static void* toy(s32 id) {
    const s32 k = (id - 0x350010) / 6, of = (id - 0x350010) % 6, player = sToys++ / 3 & 3;
    const s32 chr = GwPlayer[player].chr;
    u8* data;
    s32 i;
    if (chr != (of == 1 ? 6 : of == 2 ? 7 : -1)) return NULL;
    data = DataRead(file(0x350010 + k * 6 + (chr == 6 ? 4 : 5)));
    if (data == NULL) return NULL;
    for (i = 0; i < data[0x1A]; i++) {
        u16* c = (u16*)(data + *(u32*)(data + 0xC)) + i;
        s32 r = *c >> 11, g = *c >> 6 & 31, b = *c >> 1 & 31;
        if (chr == 6 ? g > 1 || b < 14 : r < 14 || b > 1 || g * 10 > r * 6) continue; // (its face, its belt, its key)
        if (chr == 6) r = r * 5 / 8, b = b * 7 / 8;
        else r = r * 5 / 4 > 31 ? 31 : r * 5 / 4, g = g * 4 / 3;
        *c = r << 11 | g << 6 | b << 1 | (*c & 1);
    }
    return data;
}
void* vm_data_read(s32 id) {
    if (sMp2 && id >= 0x350010 && id < 0x350022) {
        void* own = toy(id);
        if (own) return own;
    }
    void* own = own_file(id);
    u8* data;
    if (own) return own;
    data = DataRead(file(id));
    if (data == NULL) mpu_vm_log(44, file(id), HuMemHeapAllocPermSizeGet()); // (for a crash report: nothing is there, or no room)
    // Crazy Cutters' drill: its picture's face reaches a quarter of a row past the picture, a thin line under every drill
    // in a big window. It stops at the last row (engines/mp2/src/game/model_fixes.cpp).
    if (sMp2 && id == 0x33001E && data != NULL && *(u32*)data == 0x464F524D && *(u32*)(data + 4) == 0x904) {
        static const u8 at[4][2] = { { 0xBD, 0x00 }, { 0xBE, 0x3E }, { 0xC6, 0x00 }, { 0xC7, 0x3E } };
        s32 k;
        if (data[0x1FB] == 0x3E && data[0x1FC] == 0xAC && data[0x207] == 0x3E && data[0x208] == 0xAC) {
            for (k = 0; k < 4; k++) data[0x100 + at[k][0]] = at[k][1];
            for (k = 0; k < 2; k++) {
                u8* v = data + (k == 0 ? 0x1FB : 0x207);
                v[1] = 0xA5;
                v[2] = 0x55;
                v[3] = 0x55;
            }
        }
    }
    return data;
}
// A picture (of its own files) put on a window: MP3's func_8005B7B8, whose pictures are MP3's.
s16 vm_win_picture(s16 win, s32 id, s16 x, s16 y, u16 bank) {
    u8* w = sWindows + win * 0x27C;
    s16 group = *(s16*)(w + 0x6C), k;
    void* data;
    for (k = 4; k < 12 && ((s16*)(w + 0x6E))[k] != -1; k++) {}
    if (k == 12) return -1;
    data = vm_data_read(id);
    ((s16*)(w + 0x6E))[k] = func_80055810_main(data);
    DataClose(data);
    func_80055024_main(group, k, ((s16*)(w + 0x6E))[k], bank);
    func_80054904_main(group, k, x, y);
    func_800554C4_main(group, k, 0);
    return k;
}
// One of MP1's texts, in memory of its own (as MP1 has it, for its big letters).
void* vm_text_load(s32 id) {
    u8* to = HuMemMemoryAllocPerm(0x400);
    if (to != NULL) mpu_vm_text(id, to, 0x400);
    return to;
}
// MP1's models that are no board characters (a stone, a leaf, a flash) are as big as those are: they need the size the
// background says too. (Its Chance Time has none of them.)
static f32 plain_scale(void) {
    return sMp2 || sMiniOn || sScene == 1 ? 1.0f : MBBackMdlScaleGet();
}
// (its materials are drawn as MP1 draws them while they are of its own files)
void mpu_vm_model_read(s32 id, s32 model);
// MP1's files of pictures for its models (read by its func_80039084). A file with one palette is of grey pictures: MP1 draws
// them as 4 bits a pixel or 8 by the file's own number of bits (its 0x19), MP3 by the top bit of the byte before it (set:
// 4), and takes that bit on a file of coloured pictures for grey as well. BOMbsketball's explosion, 8 bits with the bit
// set, came out as stripes. So while MP3 reads the file the bit is what makes it draw them as MP1 does.
s32 func_800329B4_main(void*);
static u8 pictures_as_mp1(u8* file) {
    const u8 was = file[0x18];
    if (file[0x1A] != 0) file[0x18] = (was & 0x7F) | (file[0x1A] == 1 && file[0x19] == 4 ? 0x80 : 0);
    return was;
}
s32 vm_pictures(u8* file) {
    const u8 was = pictures_as_mp1(file);
    const s32 made = func_800329B4_main(file);
    file[0x18] = was;
    return made;
}
s32 vm_billboard(u8* file, s32 how, s32 set) {
    u8 was;
    s32 made;
    if (file == (u8*)-1) return HmfSprModelCreate(file, how, set); // (one of pictures already read)
    was = pictures_as_mp1(file);
    made = HmfSprModelCreate(file, how, set);
    file[0x18] = was;
    return made;
}
// Coin Block Bash draws its coins' shadow by the list of a model it only loads for that (its func_80100160). In MP1 a part's
// list loads the part's texture; MP3 keeps that as a list of its own (the part's 0x64) which its model drawing calls
// first, so the shadow came out in the coin's texture. Here the model's list calls it before the part's.
static void shadow_list(s32 model) {
    u32* form = *(u32**)(*(u8**)0x800D03F8 + model * 0xC0 + 0x64);
    u32* lists = (u32*)form[0x3C / 4];
    u32 texture = ((u32*)form[0x60 / 4])[0x64 / 4];
    u32* list = texture != 0 ? HuMemMemoryAllocPerm(0x10) : NULL;
    if (list == NULL) return;
    list[0] = 0xDE000000;
    list[1] = texture;
    list[2] = 0xDE010000;
    list[3] = lists[0];
    lists[0] = (u32)list;
}
// Coffin Congestion's coffins (three parts, 80 corners) can fade, and what can is drawn see-through all the time, which writes
// no depth: the red inside, drawn after the front, showed through it at its corner. They write it, whenever their lists are made.
static void coffin_depth(s16 model) {
    const u8* form = *(u8**)(*(u8**)0x800D03F8 + model * 0xC0 + 0x64);
    u32** lists;
    s32 part, k;
    if (!sMiniOn || !sMp2 || sMiniGame != 3 || form == NULL || *(u16*)(form + 0x10) != 3 || *(u16*)(form + 0x18) != 80) return;
    lists = *(u32***)(form + 0x3C);
    for (part = 0; part < 3 && lists != NULL && lists[part] != NULL; part++) {
        for (k = 0; k < 120 && (lists[part][k] >> 24) != 0xDF; k += 2) {
            if (lists[part][k] == 0xE200001C && lists[part][k + 1] == 0x005049D8) lists[part][k + 1] |= 0x20;
        }
    }
}
void func_8001FA68_main(s16 model);
void vm_model_fades(s16 model) { // MP2's 0x8002D124
    func_8001FA68_main(model);
    coffin_depth(model);
}
void vm_model_seen2(s16 model, u8 seen) { // MP2's 0x8002D0A0
    func_8001F9E4_main(model, seen);
    coffin_depth(model);
}
// Same Game's room is a picture as wide as the console's. The two bare walls behind its sides, which a wider window shows past
// it, went away from the camera, full bright, and left black over and under them: they stand flat at its edge, as dark as it is.
#define ROOM_WALL 170 // how wide they are
static void same_walls(s32 model) {
    typedef struct { s16 x, y, z, flag, s, t; u8 color[4]; } Corner;
    static const s16 first[2] = { 353, 369 };
    Corner* v = *(Corner**)(*(u8**)(*(u8**)0x800D03F8 + model * 0xC0 + 0x64) + 0x40);
    s32 k, i;
    for (k = 0; k < 2; k++) for (i = 0; i < 4; i++) {
        Corner* c = &v[first[k] + i];
        if (c->x != 64 || (c->y != 237 && c->y != -64)) return;
        if (c->y == -64) {
            c->y = 237;
            c->x -= ROOM_WALL;
        }
        c->color[0] = 0x66;
        c->color[1] = 0x5C;
        c->color[2] = 0x27;
    }
}
s32 vm_form_file(s32 id, s32 how) {
    void* own = own_file(id);
    s32 model;
    mpu_vm_loading(own == NULL);
    model = (own ? Hu3DModelCreate(own, how) : func_8000B108_main(file(id), how)) & 0xFFFF;
    mpu_vm_loading(0);
    if (model < 256) {
        f32 scale = plain_scale();
        sWho[model] = own ? sWhose : 0;
        sPlain[model] = scale != 1.0f;
        if (sPlain[model]) Hu3DModelScaleSet(model, scale, scale, scale);
        if (sMiniOn && !sMp2) mpu_vm_model_read(id, model);
        if (sMiniOn && !sMp2 && sMiniGame == 22 && id == 0x350007) shadow_list(model);
        if (sMiniOn && !sMp2 && sMiniGame == 7 && id == 0x180000) same_walls(model);
        // Rainbow Run's beam has a blue line across it, a little under it, near its end: MP2 draws it behind the beam, where it
        // isn't seen, MP3 before it. It is the first thing in the model's list.
        if (sMiniOn && sMp2 && sMiniGame == 16 && id == 0x1F0000) {
            u32* list = *(u32**)*(u32*)(*(u8**)(*(u8**)0x800D03F8 + model * 0xC0 + 0x64) + 0x3C);
            s32 k;
            for (k = 0; k < 60; k += 2) {
                if (list[k] != 0x01004008 || list[k + 1] != 0x01000000 || (list[k + 2] >> 24) != 7) continue;
                list[k + 2] = list[k + 3] = 0; // (its two triangles, drawn by themselves)
                break;
            }
        }
        mpu_vm_log(own ? 24 : 23, model, id); // (a size the scene gives it goes through the interpreter, which scales it)
    }
    return model;
}
void vm_background_store(void) {
    func_800E6630_shared_board(0);
}
void vm_background(s32 n) {
    MBBackCreate(24 + n, 1);
}
void vm_model_fog(void) {
}
// A model a scene fills in itself: MP3 leaves some of its file as it finds it in memory, and draws by more of it than
// MP2 does (how many corners a piece has, its lists from the last picture).
static void* sEmpty[128]; // (those models' files)
s32 vm_empty_model(s32 kind, void* list, s32 how) {
    static const u8 set[] = { 0x00, 0x0A, 0x0B, 0x0E, 0x0F, 0x10, 0x11, 0x14, 0x15 };
    s32 model = func_8001A894_main(kind, list, how), k;
    u8* f;
    if (model < 0 || model >= 128 || (f = *(u8**)(*(u8**)0x800D03F8 + model * 0xC0 + 0x64)) == NULL) return model;
    sEmpty[model] = f;
    for (k = 0; k < 0x38; k++) {
        u32 j;
        for (j = 0; j < sizeof(set) && set[j] != k; j++) {
        }
        if (j == sizeof(set)) f[k] = 0;
    }
    for (k = 0x40; k < 0xDC; k += 4) {
        if (k != 0x60 && k != 0xD4 && k != 0xD8) *(s32*)(f + k) = 0;
    }
    return model;
}
// How a model is drawn: MP3 makes its lists again after some of these by itself, and one of the scene's own has nothing to
// make them from.
// MP1's Slot Machine draws its theatre once, alone and with the picture blacked out, and has the screen's memory for a
// picture behind the stage from then on. That memory stays empty here (nor did the picture reach past 4:3): the theatre, the
// first of the models it shows, stays instead.

void vm_model_flags(s16 model, s32 mask, s32 on) {
    u8* m = *(u8**)0x800D03F8 + model * 0xC0;
    if (sMiniOn && !sMp2 && sMiniGame == 3 && sScene == 0x02 && mask == 4) {
        if (sTheatre < 0 && on == 0) sTheatre = model;
        if (model == sTheatre) on = 0;
    }
    func_8001C258_main(model, mask, on);
    if ((u16)model < 128 && *(void**)(m + 0x64) == sEmpty[model] && sEmpty[model] != NULL) *(u32*)(m + 0x18) &= ~0x800000;
}
// An address for the graphics chip, which has 24 bits: the scene's own memory is above those, and the renderer takes it whole.
u32 vm_physical(u32 at) {
    return at >= 0x80800000 && at < 0xA0000000 ? at : at & 0x1FFFFFFF;
}
// Which camera draws a model (the setter is func_8001C8A8_main, which has no way to ask).
#define MODELS (*(u8**)0x800D03F8)
s16 vm_model_layer(s16 model) {
    return MODELS[model * 0xC0 + 1];
}
// MP1's own "file into a model's motion list" (its 0x8001755C): the file's number converted.
s16 func_8000B13C_main(s32);
s16 vm_motion_file(s32 id) {
    void* own;
    sAsMotion = 0x100;
    own = own_file(id);
    sAsMotion = 0;
    if (own) return Hu3DModelCreate(own, 0x1D);
    return func_8000B13C_main(file(id));
}
s16 vm_model_motion(s16 model) {
    return MODELS[model * 0xC0 + 2];
}
// Where a model's motion is, and its length (MP1's 0x80025D18 and 0x80025D40; MP3's func_8001C718 and func_8001C760 are
// those of the motion it blends into: with them a jump was over as it began).
f32 vm_motion_time(s16 model) {
    return *(f32*)(MODELS + model * 0xC0 + 0x40);
}
f32 vm_motion_last(s16 model) {
    return *(s16*)(*(u32*)0x800CCF58 + MODELS[model * 0xC0 + 2] * 0x18 + 2);
}
// A model's movement worked out ahead (MP1's 0x800202E8, MP2's 0x800231D8), for func_80016FB4_main to show a frame of. It lists
// which part each matrix is of, down the model's tree, and shows them as if it had listed which matrix each part has. The same
// where the parts are numbered down the tree; Waluigi's aren't (Cast Aways: his head was a foot). So it is turned round here.
s16* func_80016784_main(s16 model, s16 step);
s16* vm_motion_baked(s16 model, s16 step) {
    s16* baked = func_80016784_main(model, step);
    s16* parts = *(s16**)(baked + 2);
    s16 of[64];
    s32 i, count = *(s16*)(*(u8**)(MODELS + model * 0xC0 + 0x64) + 0x16);
    if (count > 64) return baked;
    for (i = 0; i < count; i++) of[i] = parts[i];
    for (i = 0; i < count; i++) if (of[i] < 0 || of[i] >= count) return baked;
    for (i = 0; i < count; i++) parts[of[i]] = i;
    return baked;
}
// How far a model has blended into its next motion (MP1's 0x80025FF0), and its second motion gone (0x800284E4).
void vm_model_time(s16 model, u32 blend) {
    *(u32*)(MODELS + model * 0xC0 + 0x54) = blend;
}
void vm_model_over(s16 model) {
    MODELS[model * 0xC0 + 6] = 0xFF;
}
// MP1's message with a text of its own (GMesCreate's kinds 6 and 7: "CHANCE TIME"). The scene moves its size and
// opacity in MP1's table, and the letters follow.
// (MP2's is as MP3's: kind 9, and everything past the text 0xC on.)
#define MES (sMp2 ? 0x800F9570 : 0x800ED740)
void func_80045208_main(char* to, const char* text);
static void mes_run(void) {
    u8* m = &VM8(MES);
    s32 k, far = sMp2 ? 0xC : 0, n = *(s16*)(m + 8);
    while (*(s16*)(m + 4) <= *(s16*)(m + 6) && m[1] != 4 && m[1] != 0) {
        s16 g = *(s16*)(m + 0x14 + far);
        func_80054904_main(g, 0, *(f32*)(m + 0x54 + far), *(f32*)(m + 0x58 + far));
        for (k = 0; k < n; k++) {
            HuSprScaleSet(g, k, *(f32*)(m + 0x5C + far), *(f32*)(m + 0x60 + far));
            func_80055458_main(g, k, m[3]);
        }
        (*(s16*)(m + 4))++;
        HuPrcVSleep();
    }
    if (m[1] != 0) {
        if (far) vm_letters_close2(m);
        else vm_letters_close(m);
    }
    m[1] = 0;
    omDelPrcObj(HuPrcCurrentGet());
    for (;;) HuPrcVSleep();
}
s16 vm_mes(s16 kind, const char* text, s32 x, s32 y, f64 sx, f64 sy, s32 font) {
    char plain[64];
    u8* m = &VM8(MES);
    s32 n = 0, far = sMp2 ? 0xC : 0;
    if (kind != 6 + (far ? 2 : 0) && kind != 7 + (far ? 2 : 0)) return -1;
    func_80045208_main(plain, text);
    while (plain[n] != 0) n++;
    m[0] = kind; m[1] = 1; m[2] = font; m[3] = 0xFF;
    *(s16*)(m + 4) = 0; *(s16*)(m + 6) = 0x3C; *(s16*)(m + 8) = n;
    *(f32*)(m + 0x54 + far) = x; *(f32*)(m + 0x58 + far) = y;
    *(f32*)(m + 0x5C + far) = sx; *(f32*)(m + 0x60 + far) = sy; *(f32*)(m + 0x64 + far) = 0;
    if (far) vm_letters2(m, plain, font, -1, -1);
    else vm_letters(m, plain, font, -1, -1);
    omAddPrcObj(mes_run, 0x100, 0x1000, 0);
    return 0;
}
void HuAudSeqFadeOut(s16 speed);
void vm_song_down(void) {
    HuAudSeqFadeOut(15);
}
void vm_vibrate(s16 player, s16 how) {
    if (!(GwPlayer[player & 3].stat & 1)) MBPlayerVibrate(player, how);
}
void vm_vibrate2(s16 player, s16 how) {
    MBPlayerVibrate(player, how);
}
// The star has been bought in MP1's scene (its func_8004D8A4 is MP3's func_800EDA58): it moves on, and the guide shows
// where before the turn goes on. On the cake, Yoshi's and Mario's boards it never moves.
void MBOvlCall(s32 overlay, s16 event, u16 stat);
void vm_star_moves(void) {
    if (sMp2) { // Baby Bowser goes where the star was
        VM16(MP2_BABY) = GwSystem.star_spawn_indices[GwSystem.current_star_spawn];
        VM16(MP2_BABY_STAR) = 0;
        GWBoardFlagSet(mb1ev_StarFlag[GwSystem.star_spawn_indices[GwSystem.current_star_spawn]]);
        GWBoardFlagSet(0xE);
        func_800FF794_shared_board(-2, 4, 2, 0); // (as MP3's func_800EDA58 while a board runs)
        return;
    }
    if (mpu_board == 14) { // Eternal Star: a star with each Baby Bowser; once all are gone, they are back
        mpu_vm_call(0x800597DC, VM16(0x800ED5DA), 0, 0);
        mpu_vm_call(0x800597DC, 0x4E, 0, 0);
        if (GwSystem.current_star_spawn == 6) MBOvlCall(-2, 4, 0x192);
        return;
    }
    if (mpu_board == 8 || mpu_board == 9 || mpu_board == 12) return;
    GWBoardFlagSet(mb1ev_StarFlag[GwSystem.star_spawn_indices[GwSystem.current_star_spawn]]);
    GWBoardFlagSet(0xE);
    MBOvlCall(-2, 4, 0x192);
}
void vm_exit(void) {
    MBExit();
}

s32 vm_chain_index(s16 space, u16 link) {
    s32 i;
    for (i = 0; i < MBMasuLinkNumGet(link); i++) {
        if (MBMasuLinkMasuIdGet(link, i) == space) return i;
    }
    return -1;
}
void mpu_board_log(s32 what, s32 a, s32 b);
void mpu_baby_space(s16 space);
s32 mpu_vm_baby_star(void) {
    return mpu_vm_on() && sMp2 && VM16(MP2_BABY_STAR) != 0;
}
s32 mpu_vm_kept16(s32 game, u32 address);
s32 mpu_vm_baby(void) {
    return mpu_vm_kept16(1, MP2_BABY); // (as the board comes back a minigame of MP1's may be in the window still)
}
void vm_type_set(s16 space, s32 type) {
    if (type == 15) mpu_baby_space(space);
    else MBMasuTypeSet(space, type);
    mpu_board_log(41, space, type);
}
void vm_space_type(s16 space, s32 type) {
    mpu_vm_log(7, space, type);
    if (space >= 0 && space < 256) *(u8*)(sBase + 0x300000 + space * 32 + 1) = type;
}

// All of one type on a path become another: Magma Mountain's eruption makes the blue ones red, and its end blue again. The
// board that is seen is MP3's: there too.
// MP1's colour over the whole picture (the eruption's red) is an 8 dot square made 312 x 232: here it covers any window.
void vm_sprite_scale(s16 group, s16 member, f32 x, f32 y) {
    if (x >= 39.0f && y >= 29.0f) { x = 120.0f; y = 32.0f; }
    HuSprScaleSet(group, member, x, y);
}

void func_800EBDAC_shared_board(void);
s32 mpu_eruption_chaos(void); // ultimate_boards.c
extern s32 mpu_chaos;
void vm_types_in_chain(u16 link, u16 from, u16 to) {
    s32 i;
    for (i = 0; i < MBMasuLinkNumGet(link); i++) {
        s16 space = MBMasuLinkMasuIdGet(link, i);
        u8* type = (u8*)(sBase + 0x300000 + space * 32 + 1);
        if (space < 0 || space >= 256 || *type != from) continue;
        *type = to;
        if (!mpu_chaos && MBMasuGet(space)->space_type == from) MBMasuTypeSet(space, to);
    }
    if (mpu_eruption_chaos()) return;
    func_800EBDAC_shared_board(); // (the spaces drawn, by their colours)
}

// What MP1's board has at a space (its own type).
s32 mpu_vm_space(s16 space) {
    return *(u8*)(sBase + 0x300000 + space * 32 + 1);
}

void vm_spr_frame(s16 group, s16 member, s16 v) {
    u8* spr = (u8*)HuSprGet(group, member);
    *(s16*)(spr + 0xE) = v;
}

// --- Words -----------------------------------------------------------------------------------------------------------

static u32 text(u32 id, s32 room) {
    static u8 sText[7][0x400];
    if (id >= 0x80000000) return id;
    if (room == 0) { // a window's words begin in white (8), as MP1's windows do: MP3's in black
        sText[0][0] = 8;
        mpu_vm_text(id, sText[0] + 1, sizeof(sText[0]) - 1);
        return (u32)sText[0];
    }
    mpu_vm_text(id, sText[room], sizeof(sText[0]));
    return (u32)sText[room];
}

// A window as MP1 makes one: in sight at once, and its place is its corner.
// MP1 hides its players' panels in its scenes; MP3's stay, so a window at the very top starts below them.
#define BELOW_PANELS(y) ((y) < 48 ? 48 : (y))
static s32 window(s32 x, s32 y, s32 w, s32 h, s32 portrait) {
    y = BELOW_PANELS(y);
    s32 win = func_80061188_main(portrait, x, y, w, h, 0);
    if (!sMp2) VM32(0x800ED4B0) = (s32)sWindows + 0x28; // (a scene writes the rows' height and left edge of its tables into them)
    func_8005BCA4_main(win, 0, 0);
    func_8005BA90_main(win, x, y);
    func_8005FFA8_main(win);
    return win;
}
s32 vm_win_create(s16 x, s16 y, s16 w, s16 h) {
    s32 win = window(x, y, w, h, -1);
    if (win >= 0 && win < 40) sHidIn[win] = 0;
    return win;
}
// Its talk window with a face (0x800C6050, 28 bytes each: two files, then sizes and places): MP3 has the same with its
// own seven, one of which is his for as long as it takes.
s32 vm_win_portrait(s16 x, s16 y, s16 who) {
    u32* row = (u32*)0x800A23BC; // (the third)
    u32* his = (u32*)(sBase + 0xC6050 + who * 28);
    u32 was[7];
    s32 k, win;
    for (k = 0; k < 7; k++) {
        was[k] = row[k];
        row[k] = k < 2 ? file(his[k]) : his[k];
    }
    mpu_vm_log(13, who, his[2] >> 16);
    win = func_80060880_main(x, y, 2);
    for (k = 0; k < 7; k++) row[k] = was[k];
    if (win >= 0) { // its colours, not MP3's (a blue edge round the bubble, grey words): the edge yellow, the words dark blue
        u8* w = sWindows + win * 0x27C;
        if (*(s16*)(w + 0x276) > 0) func_80055420_main(*(s16*)(w + 0x6C), *(s16*)(w + 0x276), 0xFF, 0xD3, 0x4F);
        // (its colours of words, 0x800C5DFA on, each one on from MP3's; its own plain one is the first, ours begin in the eighth)
        func_8005C060_main(win, 1, 0x20, 0x0E, 0x71);
        func_8005C060_main(win, 2, 0xE7, 0x00, 0x14);
        func_8005C060_main(win, 4, 0x00, 0xAB, 0x29);
        func_8005C060_main(win, 5, 0x00, 0x3E, 0xF9);
        func_8005C060_main(win, 6, 0xFF, 0xFF, 0x00);
        func_8005C060_main(win, 7, 0x20, 0x0E, 0x71);
    }
    return win;
}
static void not_toads(u8* t);
static const char sWaluigi[] = "Waluigi", sDaisy[] = "Daisy";
static u32 mp1_text(u32 id) { return text(id, 0); }
static u32 mp1_name(s32 k) {
    const s32 chr = GwPlayer[k].chr;
    return chr == 6 ? (u32)sWaluigi : chr == 7 ? (u32)sDaisy : 0x2C + VM8(MP1_PLAYER(k) + 4);
}
// MP1's windows take nine words into their text (its codes 0x11 to 0x19), MP3's five: the last four went over the window's
// own fields, and the scene of the last five turns, which names all four players and their places, could stop the game.
// They are kept here and written into the text itself.
static u8 sMore[4][0x40];
static s16 sMoreWin = -1;
static u32 more_in(u32 what) {
    static u8 words[0x400];
    const u8* from = (const u8*)what;
    s32 n = 0, i;
    for (; *from && n < 0x3FF; from++) {
        if (*from < 0x16 || *from > 0x19 || !sMore[*from - 0x16][0]) {
            words[n++] = *from;
            continue;
        }
        for (i = 0; i < 0x3F && sMore[*from - 0x16][i] && n < 0x3FF; i++) words[n++] = sMore[*from - 0x16][i];
    }
    words[n] = 0;
    return (u32)words;
}
// A word that is a colour and nothing else (the lottery's seeds that are gone go black): MP1 has that colour till the next
// one comes, MP3's windows leave the next two colours out after it, and the seeds still there were black as well. Written
// into the text itself.
static u8 sInk[5];
static s16 sInkWin = -1;
static u32 inked(u32 what) {
    static u8 words[0x400];
    const u8* from = (const u8*)what;
    s32 n = 0;
    for (; *from && n < 0x3FF; from++) {
        const u8 ink = *from >= 0x11 && *from <= 0x15 ? sInk[*from - 0x11] : 0;
        words[n++] = ink ? ink : *from;
    }
    words[n] = 0;
    return (u32)words;
}
void vm_string(s16 win, u32 what, s16 x, s16 y) {
    mpu_vm_log(8, win, what);
    if (sMp2) { // (its bubbles are light: black words; each window keeps its own, the Bowser roulette has seven at once)
        static u8 words[24][0x240];
        u8* to = words[win % 24];
        u8* from = (u8*)text2(what, 0);
        s32 i, there = (u32)from >= 0x80000000; // (else a number of MP3's texts)
        if (sPaused) *to++ = 8; // (but the pause's window is dark: white ones)
        for (i = 0; there && i < 0x23E && from[i]; i++) to[i] = from[i];
        to[i] = 0;
        not_toads(to);
        if (sPaused) to--;
        func_8005B43C_main(win, there ? (s32)to : (s32)from, x, y);
        return;
    }
    if ((sScene == 0x64 || sScene == 0x40) && !sMiniOn && win >= 0) { // the results' table: its rows' height, MP1's place for it
        u8* w = sWindows + win * 0x27C;
        if (w[0x30] == 0x12) w[0x28] = 0x12;
    }
    what = text(what, 0);
    if (sMoreWin == win && what >= 0x80000000) what = more_in(what);
    if (sInkWin == win && what >= 0x80000000) what = inked(what);
    sInkWin = -1;
    // Each window keeps its own words here too: a window that is there without being typed reads them later, and the table of
    // the detailed results had the last window's (what Toad says) in every cell.
    if (what >= 0x80000000 && win >= 0) {
        static u8 words[24][0x400];
        u8* to = words[win % 24];
        const u8* from = (const u8*)what;
        s32 i;
        for (i = 0; i < 0x3FF && from[i]; i++) to[i] = from[i];
        to[i] = 0;
        what = (u32)to;
    }
    func_8005B43C_main(win, what, x, y);
}
// (Its names of characters go by their numbers, where Waluigi is Luigi and Daisy is Peach: whom it asked for last.)
s32 mpu_vm_s0(void); // (ultimate_vm.cpp)
u32 mpu_numbered_name(s32 p); // (window_text.c)
void vm_insert(s16 win, u32 what, s8 k) {
    s32 at = mpu_vm_s0();
    // Boo's list of the three others (his scene): a colour and a name for each, in the players' order. Players who are the same
    // character can't be told apart by it: their numbers with them, as the other games' lists have them.
    if (!sMp2 && sScene == 0x65 && what >= 0x80000000 && (k == 1 || k == 3 || k == 5) && sInkWin == win && sInk[k - 1]) {
        s32 p, n = k / 2;
        for (p = 0; p < 4; p++) if (p != GwSystem.current_player_index && n-- == 0) break;
        if (((const u8*)what)[0] > ' ' && p < 4) {
            const u32 name = mpu_numbered_name(p);
            if (name) what = name;
        }
    }
    if (sMiniOn && !sMp2 && sScene == 0x6F && what >= 0x2C && what < 0x32 && at >= 0 && at < 4 && GwPlayer[at].chr > 5) {
        what = (u32)(GwPlayer[at].chr == 6 ? sWaluigi : sDaisy); // (its page of rules names the player its s0 is at)
    }
    if (what >= 0x80000000) {
        const char* t = (const char*)what;
        s32 stand = t[0] == 'L' && t[1] == 'u' ? 1 : t[0] == 'P' && t[1] == 'e' ? 2 : -1;
        s32 chr = twin(stand);
        if (sGuestOn && !sMp2 && sScene == 1 && stand > 0 && (u8)k < 2) { // Chance Time asks for both, then names them
            s32 a = GwPlayer[VM8(0x801012E0) & 3].chr, b = GwPlayer[VM8(0x801012E1) & 3].chr;
            s32 is_a = a == stand || a == stand + 5, is_b = b == stand || b == stand + 5;
            if (is_a || is_b) chr = is_a && is_b ? (k ? b : a) : is_a ? a : b;
        }
        if (chr == 6 && t[0] == 'L' && t[1] == 'u' && t[4] == 'i') what = (u32)sWaluigi;
        if (chr == 7 && t[0] == 'P' && t[1] == 'e' && t[4] == 'h') what = (u32)sDaisy;
    }
    if (k >= 0 && k < 5 && !sMp2 && what >= 0x80000000 && ((const u8*)what)[0] - 1u < 8 && ((const u8*)what)[1] == 0) {
        s32 i;
        if (sInkWin != win) for (i = 0; i < 5; i++) sInk[i] = 0;
        sInkWin = win;
        sInk[k] = ((const u8*)what)[0];
        return;
    }
    if (!sMp2 && sScene == 0x3F && what >= 0x80000000 && ((const u8*)what)[0] == '1' && ((const u8*)what)[3] == 0x0E) {
        what = (u32)"1st\x10\x0E"; // (the last five turns' standings: narrower than 2nd in MP3's letters, its name came a stop earlier)
    }
    if (k >= 5 && !sMp2) {
        s32 i;
        const u8* from;
        if (k > 8) return;
        if (sMoreWin != win) {
            sMore[0][0] = sMore[1][0] = sMore[2][0] = sMore[3][0] = 0;
            sMoreWin = win;
        }
        from = (const u8*)text(what, 6);
        for (i = 0; i < 0x3F && from[i]; i++) sMore[k - 5][i] = from[i];
        sMore[k - 5][i] = 0;
        return;
    }
    func_8005B6BC_main(win, text(what, 1 + (k < 0 || k > 4 ? 0 : k)), k);
}

// --- Sounds ----------------------------------------------------------------------------------------------------------

// Both games' effects are their own, from their own banks: MP2's by MP3's player (ultimate_sounds.c), MP1's by its own one, which
// runs in the window (mp1_sounds). What a scene keeps of one is that player's own number.
s32 mpu_sfx2(s32 n, void* params);
s32 vm_sound_playing(s16 n); // (ultimate_sounds.c)
void func_80007C80_main(s32, s32);
#define OWN(f, a, b) mpu_vm_call((f) | 1, a, b, 0) /* the game's own function, where the table has another for it */
// Whose the next voice is: 6 Waluigi's, 7 Daisy's, 0x11 and 0x12 Luigi's and Peach's own, 0 not known (ultimate_vm.cpp; a
// minigame then finds that out by what it reads).
s32 mpu_vm_in_minigame(void);
static void says(s32 chr) {
    VM32(0x802F0064) = chr > 5 ? chr : chr == 1 || chr == 2 ? 0x10 + chr : 0;
}
s32 vm_sound_char(s16 n, u8 chr);
s32 vm_sound_stand(s16 n, u8 chr);
// (On a board some of MP1's events add the character to the number themselves: five voices of each of its seven.)
#define MP1_CRIES 0x443
s32 vm_sound(s16 n) {
    const s32 cry = !sMp2 && !sMiniOn && n >= MP1_CRIES && n < MP1_CRIES + 5 * 7 ? (n - MP1_CRIES) % 7 : 0;
    if (cry == 1 || cry == 2) return vm_sound_stand(n - cry, cry);
    says(0);
    return sMp2 ? mpu_sfx2(n, NULL) : (s16)OWN(0x800602AC, n, 0);
}
s32 vm_sound_char(s16 n, u8 chr) {
    const s32 stand = chr == 6 ? 1 : chr == 7 ? 2 : chr;
    says(chr);
    return sMp2 ? mpu_sfx2(n + stand, NULL) : (s16)OWN(0x80060468, n, stand);
}
// The same as the other game asks for it, by a character it knows: Luigi's may be Waluigi's and Peach's Daisy's. The
// interpreter keeps whose character was read last, as it really is (ultimate_vm.cpp, asked).
s32 vm_sound_stand(s16 n, u8 chr) {
    s32 k, own = 0, other = 0;
    if (chr == 1 || chr == 2) {
        for (k = 0; k < 4; k++) {
            own |= GwPlayer[k].chr == chr;
            other |= GwPlayer[k].chr == chr + 5;
        }
        if (other && (!own || VM32(0x802F0040 + chr * 4) == chr + 5)) chr += 5;
    }
    if (sMp2 && mpu_vm_in_minigame()) { // (there, whose number was read last is not kept so)
        says(0);
        return mpu_sfx2(n + (chr == 6 ? 1 : chr == 7 ? 2 : chr), NULL);
    }
    return vm_sound_char(n, chr);
}
// MP2's effect n of a character's, in a player's own voice of those it may have (its 0x8007975C): several cheer at once.
static s32 sound_char_of(s16 n, u8 chr, s32 place) {
    s32 params[14] = { 0x200, 0, place + 1 };
    says(chr);
    return mpu_sfx2(n + (chr == 6 ? 1 : chr == 7 ? 2 : chr), params);
}
s32 vm_sound_player(s16 n, s16 player) {
    const s32 who = (player < 0 ? GwSystem.current_player_index : player) & 3;
    return sMp2 ? sound_char_of(n, GwPlayer[who].chr, who) : vm_sound_char(n, GwPlayer[who].chr);
}
void vm_sound_level(s16 held, s16 v);
// A victory's cry, at its moment of the motion (MP2's 0x800732B0, the same with its level and with its player): which one and
// when is in MP2's own table by the character's files and the motion's file. MP3's of the same has MP3's cries.
ROLLBACK_STATE static u8 sCheers[8], sCheerPlace; // (the last asked of each: one asked again begins anew)
static void cheer_run(void) {
    const u32 w = (u32)HuPrcCurrentGet()->user_data;
    const s32 chr = w & 7, player = (s32)(w >> 4 & 7) - 1, level = (s32)(w >> 8 & 0xFF) - 1;
    s32 wait = w >> 16 & 0x7F, held;
    for (; wait > 0; wait--) {
        HuPrcVSleep();
        if (sCheers[chr] != w >> 24) omDelPrcObj(NULL);
    }
    held = sound_char_of(w >> 23 & 1 ? 0x10A : 0x103, chr, player >= 0 ? player : sCheerPlace++ & 3);
    if (held >= 0 && level >= 0) vm_sound_level(held, level);
    omDelPrcObj(NULL);
}
omObjData* func_80045F1C_main(u32 key, s16 level, s16 player);
omObjData* vm_cheer_of(u32 key, s16 level, s16 player) {
    s32 chr, file, k, own = 0, other = 0, wait;
    Process* proc;
    for (chr = 0; chr < 6 && VM8(0x800CD214 + chr) != (key >> 16 & 0xFF); chr++) {}
    for (file = 0; file < 13 && VM8(0x800CD180 + file) != (key & 0xFF); file++) {}
    if (chr == 6) return func_80045F1C_main(key, level, player); // (files of MP3's)
    if (file == 13 || (wait = VM8(VM32(0x800CD1FC + chr * 4) + file)) == 0xFF) return NULL;
    if (player >= 0 && player < 4) chr = GwPlayer[player].chr;
    else if (chr == 1 || chr == 2) { // (as vm_sound_stand)
        for (k = 0; k < 4; k++) {
            own |= GwPlayer[k].chr == chr;
            other |= GwPlayer[k].chr == chr + 5;
        }
        if (other && (!own || VM32(0x802F0040 + chr * 4) == chr + 5)) chr += 5;
    }
    proc = omAddPrcObj(cheer_run, 0x100, 0x800, 0);
    sCheers[chr]++;
    proc->user_data = (void*)((u32)sCheers[chr] << 24 | (file == 11) << 23 | ((wait + 1) >> 1 & 0x7F) << 16 | ((level < 0 ? 0 : level + 1) & 0xFF) << 8
        | (player >= 0 && player < 4 ? player + 1 : 0) << 4 | chr);
    return NULL;
}
omObjData* vm_cheer(u32 key) { return vm_cheer_of(key, -1, -1); }
omObjData* vm_cheer_level(u32 key, s16 level) { return vm_cheer_of(key, level, -1); }
void vm_sound_stop(s16 held) {
    if (sMp2) HuAudFXStop(held); // (-1: all of them)
    else OWN(0x8006071C, held, 0);
}
// What an event does to a sound that plays, by the other game's own function: 7 its level, 8 its pitch, 9 it fades out.
static void engine_sound_set(s32 kind, s16 held, s32 v) {
    if (!sMp2 && kind == 9 && !sMiniOn) {
        board_fade(held, v);
        return;
    }
    if (!sMp2) {
        OWN(kind == 7 ? 0x8006035C : kind == 8 ? 0x80060440 : 0x80060BC8, held, v);
        return;
    }
    if (kind == 7) func_80007C80_main(held, v);
    if (kind == 8) HuAudFXPitchSet(held, v);
    if (kind == 9) func_8004AEF0_main(held, v);
}
void vm_sound_level(s16 held, s16 v) { // MP2's 0x800798F8, MP1's 0x8006035C
    engine_sound_set(7, held, v);
}
void vm_sound_pitch(s16 held, s16 v) { // MP2's 0x800796F0, MP1's 0x80060440
    engine_sound_set(8, held, v);
}
void vm_sound_fade(s16 held, s16 frames) { // MP2's 0x800799A4, MP1's 0x80060BC8
    engine_sound_set(9, held, frames);
}

// A model coming apart (MP2's 0x8002AC10, MP1's 0x80026B8C): every face goes off from the middle by `far` and is `small`
// smaller, and in way 2 it turns too, by an angle the minigame keeps in its own game's memory. MP3's function of the same
// work has other lengths, turns otherwise, and by an angle of its own (nobody here moves it): Bowser's Big Blast's head and
// the bursting balloons went apart in slivers. Way 0 is the same in all three.
f32 sindf(f32);
f32 cosdf(f32);
void func_8001D558_main(s16, f32, f32, s32);
void vm_scatter(s16 model, f32 small, f32 far, s32 way) {
    static const f32 lengths[8] = { 1.0f, 0.8f, 1.1f, 1.3f, 0.5f, 1.2f, 0.9f, 1.5f };
    const u8* form = *(u8**)(*(u32*)0x800D03F8 + model * 0xC0 + 0x64);
    const f32 size = 1.0f - small;
    const u8 *face, *from;
    u8* to;
    f32 s = 0.0f, c = 1.0f;
    s32 i, k, faces;
    way &= 0xF;
    if (form == NULL || (way != 1 && way != 2)) {
        func_8001D558_main(model, small, far, way);
        return;
    }
    if (way == 2) {
        const f32 angle = VMF(sMp2 ? 0x800CA02C : 0x800C34A4);
        s = sindf(angle);
        c = cosdf(angle);
    }
    faces = *(u16*)(form + 0x1A);
    face = *(u8**)(form + 0xB0);
    from = *(u8**)(form + 0x40);
    to = *(u8**)(form + 0x44 + *(u8*)0x800D2008 * 4);
    for (i = 0; i < faces; i++, face += 0x18) {
        const f32 away = far == 1.0f ? far : far * lengths[i & 7];
        s16 mid[3], place[3];
        for (k = 0; k < 3; k++) {
            mid[k] = (s16)((const f32*)(face + 0xC))[k];
            place[k] = (s16)(mid[k] * away);
        }
        for (k = 0; k < (face[0] & 0x7F); k++) {
            const s32 at = ((const s16*)(face + 4))[k] * 16;
            const s16* v = (const s16*)(from + at);
            s16* out = (s16*)(to + at);
            const f32 x = v[0] - mid[0], y = v[1] - mid[1], z = v[2] - mid[2];
            f32 a = x, b = y, d = z;
            if (way == 2) switch (i & 3) {
                case 1: a = x * c - z * s; d = x * s + z * c; break;
                case 3: a = x * c + y * s; b = -x * s + y * c; break;
                default: b = y * c + z * s; d = -y * s + z * c; break;
            }
            out[0] = (s16)(a * size + place[0]);
            out[1] = (s16)(b * size + place[1]);
            out[2] = (s16)(d * size + place[2]);
        }
    }
}

// The stage of MP1's endings: five sprites over the map, part of its picture (overlay 0x41's 0x800FFE6C, 0x800FFF08).
void mpu_picture_group(s32 group);
void vm_ending_stage(s32* group) {
    s32 i;
    for (i = 0; i < 5; i++) HuSprAttrReset((s16)*group, i, 0x8000);
    mpu_picture_group((s16)*group);
}
void vm_ending_stage_freed(s32* group, s32* pictures) {
    s32 i;
    mpu_picture_group(-1);
    HuSprGrpKill((s16)*group);
    for (i = 0; i < 5; i++) HuSprKill((s16)pictures[i]);
}
// Wario's flag waves there (its 0x801001D0, 0x800FFF5C): the cloth's corners, each frame, from the ones it was made with.
void vm_ending_flag(s16 model, f32 time) {
    const u8* form = *(u8**)(*(u32*)0x800D03F8 + model * 0xC0 + 0x64);
    const s16* from;
    s16* to;
    s32 i;
    if (form == NULL) return;
    from = *(s16**)(form + 0x40);
    to = *(s16**)(form + 0x44 + *(u8*)0x800D2008 * 4);
    if (to == NULL || to == from) return;
    for (i = 0; i < *(s16*)(form + 0x18); i++, from += 8, to += 8) {
        const f32 x = from[0] + 910.0f;
        if (from[0] > -600) continue; // (the pole; the cloth is from -910 on)
        to[2] = (s16)(from[2] + (x / 190.0f * 60.0f + 30.0f) * (sindf(x * 1084.0f / (190.0f + x) - time * 360.0f) - sindf(-time * 360.0f)));
    }
}

void vm_sound_fade_all(s16 frames) { // MP2's 0x80079614, MP1's 0x80060398
    func_8004AB0C_main(frames);
    if (!sMp2 && !sMiniOn) for (s32 k = 0; k < 13; k++) board_fade(k, frames);
    else if (!sMp2) OWN(0x80060398, frames, 0);
}
// One whose place depends on a second number, as the player's (MP2's 0x8007975C and 0x80079798, MP1's 0x80060540).
s32 vm_sound_for(s16 n, s16 who) {
    says(sMp2 && who >= 0 && who < 4 && mpu_vm_in_minigame() ? GwPlayer[who].chr : 0); // (a minigame's: that player's)
    if (!sMp2) return (s16)OWN(0x80060540, n, who);
    if (n == 0) return 0;
    {
        s32 params[14] = { 0x200, 0, who + 1 };
        return mpu_sfx2(n, params);
    }
}
void vm_sound_stop_all_of(s16 n) { // (MP1's only)
    if (!sMp2) OWN(0x80060758, n, 0);
}
s16 mpu_song(s32 game, s16 n);
s16 HuAudSeqPlay(s16 musId);
void HuAudSeqFadeOut(s16 speed);
void mpu_lamp_song_end(s32 over); // ultimate_title.c
void mpu_genie_song(s16 h);
static s16 sCueSong = -1;
static u32 sCueTime; // (frames of the minigame it has played)
void mpu_song_cue(s16 n, s32 channel, u32 us, u8* volume, u8* pan, u8* echo); // ultimate_title.c
void vm_song_cue(u8 channel, u8* out) {
    if (channel == 7) sCueTime++; // (the first it asks for, each frame the song plays)
    mpu_song_cue(sCueSong, channel, sCueTime * 33333, out + 4, out + 5, out + 6);
}
s32 vm_song(s16 n) {
    mpu_vm_log(12, n, 0);
    sCueSong = n > 0 ? mpu_song(1, n) : -1;
    sCueTime = 0;
    if (n == 43) mpu_lamp_song_end(0); // (a star is his)
    return n > 0 ? HuAudSeqPlay(mpu_song(1, sSoundSet && !sMiniOn ? 81 + n : n)) : -1;
}
s32 mpu_jingle(s32) asm("func_8004A950_main"); // (the music stops at once)
void vm_song_stop(void) {
    mpu_jingle(0);
}
u32 func_800034D8_main(s32 h);
// How the song is: (0x200 about to start,) 0x100 paused, else the library's own (0 stopped, 1 playing, 2 stopping): MP3's
// player of songs is a later one of the same, with several at once (its records of 0x34 bytes, func_80001ADC_main).
s32 vm_song_state(void) {
    u8* all = *(u8**)0x800A97B8;
    s32 n = *(s16*)0x800CDBC8;
    u8* song;
    if (all == NULL || n < 0 || n >= *(s8*)(all + 0x18)) return 0;
    song = *(u8**)all + n * 0x34;
    if (*(u32*)(song + 0x14) & 2) return 0x100;
    // (whether it plays: from the facts every copy of a match has (frame_facts.c), not the sound thread's own word)
    n = func_800034D8_main(n);
    return n >= 3 ? 1 : n;
}

// --- Mario Party 2 ---------------------------------------------------------------------------------------------------
//
// Its boards are at MP3's size and its events run on the board itself, with no scenes of their own.

#define MP2_OVLEVT 0x800CD414
#define MP2_PLAYER(k) (0x800FD2C0 + (k) * 0x34)
#define MP2_WORDS 0x800F8CE4     // what a board keeps between its events (its day and night, its turns to the parade ...)
#define MP2_SONG 0x800E1F88      // the board's own song
#define SKELETON_KEY 1

static s32 overlay2(void) {
    static const u8 n[6] = { 0x3E, 0x41, 0x43, 0x45, 0x47, 0x49 };
    return mpu_vm_overlay(n[mpu_board - 1]);
}

static s32 open2(void) {
    sMp2 = 1;
    sBase = mpu_vm_open(2, sVmMp2, sFresh);
    if (sBase == 0) sMp2 = 0;
    if (sBase != 0) VM8(0x800F8C61) = 2; // its language, for the buttons' help: English
    return sBase;
}

static s32 sDark = -1; // Horror Land as it was last made
// A new game: its variables as its event 1 starts them, the order of the star's places with them (before MP3 makes the
// board's own things, which go by that order).
void mpu_vm_fresh2(void) {
    s32 k;
    s8 at[4][4];
    if (mpu_board < 1 || mpu_board > 6 || !sFresh || !open2()) return;
    sFresh = 0;
    VM16(0x800F93AA) = mpu_board - 1;
    VM16(MP2_BABY) = -1;
    VM32(0x800CCC18) = 1;
    for (k = 0; k < 4; k++) {
        at[k][0] = GwPlayer[k].clink; at[k][1] = GwPlayer[k].cidx;
        at[k][2] = GwPlayer[k].nlink; at[k][3] = GwPlayer[k].nidx;
    }
    sSetup = 2;
    {
        s32 entry = overlay2();
        VM16(MP2_OVLEVT) = 1;
        ((void (*)(void))entry)();
    }
    sSetup = 0;
    for (k = 0; k < 4; k++) {
        GwPlayer[k].clink = at[k][0]; GwPlayer[k].cidx = at[k][1];
        GwPlayer[k].nlink = at[k][2]; GwPlayer[k].nidx = at[k][3];
    }
    GwSystem.star_spawn_indices[7] = 7; // (MP3's eighth place)
    sDark = -1;
    mpu_load_board_made();
    {
        s32 lab[20];
        if (mpu_lab_get(lab) && lab[18] == 996) VM16(MP2_BABY_STAR) = 1; // (Debug Tests: a false Toad)
    }
    mpu_event_test_word(0); // (before the board's picture is chosen: Horror Land by night)
}

static s32 mp2_board(s32 event) {
    s32 entry;
    if (sFresh) sDark = -1;
    if (sFresh) mpu_vm_fresh2();
    if (!open2()) return 0;
    VM16(0x800F93AA) = mpu_board - 1;
    sTableCount = 0;
    if (GWBoardFlagCheck(4)) mpu_vm_call(0x8006836C, 0x44, 0, 0); // (each star place has had it: no "first Star" again)
    entry = overlay2();
    mpu_event_test_word(0);
    if (mpu_board == 3) { // day or night came with the round: the sun or the moon opens the board
        s32 dark = VM16(MP2_WORDS) >= 2;
        if (event == 1) sDark = -1;
        if (mpu_sky_test()) sDark = !dark;
        if (sDark >= 0 && sDark != dark && *(s16*)0x800A12C8 == -1) *(s16*)0x800A12C8 = dark ? 0x4E : 0x4D;
        mpu_vm_log(15, dark, *(s16*)0x800A12C8 * 100 + *(s32*)0x800D1240);
        sDark = dark;
    }
    sSetup = 1;
    VM16(MP2_OVLEVT) = event;
    ((void (*)(void))entry)();
    sSetup = 0;
    // An event left the board and is back (4 a landing's, 2 a passing's, as Horror Land's lantern): what it told the turn.
    if (event == 2 && (*(s32*)0x800D1240 == 4 || (*(s32*)0x800D1240 == 2 && sEventSpace >= 0))) {
        D_80105660_shared_board = sEventRet;
        mpu_vm_log(14, *(s32*)0x800D1240, sEventRet);
    }
    mpu_vm_log(3, mpu_board, sTableCount);
    return 1;
}

// The other game's variables of the board, for a saved party.
void mpu_vm_keep(MpuVmKept* k, s32 back) {
    const u32 words = sMp2 ? MP2_WORDS : 0x800ED154, system = sMp2 ? 0x800F93A8 : 0x800ED5C0;
    s32 i;
    if (!back) k->on = sBase != 0;
    if (sBase == 0 || !k->on) return;
    for (i = 0; i < 16; i++) if (back) VM16(words + i * 2) = k->words[i]; else k->words[i] = VM16(words + i * 2);
    for (i = 0; i < 0x60; i++) if (back) VM8(system + i) = k->system[i]; else k->system[i] = VM8(system + i);
}

// One of the words its board keeps (Horror Land's night).
s32 mpu_vm_kept16(s32 game, u32 address); // (ultimate_vm.cpp) as it is in that game's program, in the window or kept
s32 mpu_vm_word2(s32 n) { // (asked as the board comes back, when a minigame of MP1's may be in the window still)
    return mpu_vm_kept16(1, MP2_WORDS + n * 2);
}

void mpu_vm_word2_set(s32 n, s32 v) {
    VM16(MP2_WORDS + n * 2) = v;
}
s32 mpu_vm_word1(s32 n) {
    return mpu_vm_kept16(0, 0x800ED154 + n * 2);
}
void mpu_vm_word1_set(s32 n, s32 v) { // (Mario Party's boards')
    VM16(0x800ED154 + n * 2) = v;
}

// Bowser Land's red arrows, each where its word has it, and on its way from one way to another.
f32 sindf(f32);
f32 cosdf(f32);
void mpu_vm_arrow_between(s32 k, s32 from, s32 to, f32 t) {
    f32* arrow = (f32*)VM32(0x80114A74 + k * 4);
    const f32* ways = (f32*)(sBase + (0x80112E54 & 0x7FFFFF) + k * 12);
    f32 by = ways[to] - ways[from], a;
    if (arrow == NULL) return;
    if (by > 180.0f) by -= 360.0f;
    if (by < -180.0f) by += 360.0f;
    a = ways[from] + by * t;
    arrow[6] = sindf(a);
    arrow[8] = cosdf(a);
}
void mpu_vm_arrow(s32 k, s32 way) {
    f32* arrow = (f32*)VM32(0x80114A74 + k * 4);
    f32 a = *(f32*)(sBase + (0x80112E54 & 0x7FFFFF) + k * 12 + way * 4);
    mpu_vm_word2_set(1 + k, way);
    if (arrow == NULL) return;
    arrow[6] = sindf(a);
    arrow[8] = cosdf(a);
}

// Its players have one item, MP3's three: its gates see a Skeleton Key (the same number in both) if there is one.
static s32 key_slot(s32 player) {
    s32 i;
    for (i = 0; i < 3; i++) {
        if (GwPlayer[player].itemNo[i] == SKELETON_KEY) return i;
    }
    return -1;
}
static s8 sKeys[4]; // (where, while an event runs)
static void mp2_before(void) {
    s32 k;
    for (k = 0; k < 4; k++) {
        sKeys[k] = key_slot(k);
        VM8(MP2_PLAYER(k) + 0x19) = sKeys[k] >= 0 ? SKELETON_KEY : 0xFF;
    }
}
void MBItemRemoveEmpty(s32);
void MBStatusItemIconSprReinit(s16);
static void key_used(s32 k) {
    if (sKeys[k] >= 0 && VM8(MP2_PLAYER(k) + 0x19) == 0xFF) {
        GwPlayer[k].itemNo[sKeys[k]] = -1;
        MBItemRemoveEmpty(k);
        MBStatusItemIconSprReinit(k);
        sKeys[k] = -1;
    }
}
static void mp2_after(void) {
    s32 k;
    for (k = 0; k < 4; k++) key_used(k);
}

// Bowser Land's Bowser Bank, by MP2's own code (its 0x80108650): 5 coins on loan to who passes, and who lands pays all of it back.
// What is owed is GwSystem.bank_coins here, which is saved and the same for everyone in a match.
#define MP2_LOAN 0x800F8D1E
void MB1_BankCoinHide(void);
void vm_loan_trays(void) {
    GwSystem.bank_coins = VM16(MP2_LOAN);
    MB1_BankCoinHide();
}
#define MP2_SUIT(k) VM8(MP2_PLAYER(k) + 0x1A) // (Bowser himself is given more than others)
static s32 in_suit(s32 k) {
    return k >= 0 && k < 4 && (GwPlayer[k].itemTurn & 1);
}
s32 mpu_vm_bowser_bank(void) {
    const s32 cur = GwSystem.current_player_index & 3;
    if (!mpu_vm_on() || !sMp2 || mpu_board != 6) return 0;
    mp2_before();
    MP2_SUIT(cur) = in_suit(cur);
    VM16(MP2_LOAN) = GwSystem.bank_coins;
    mpu_vm_call(0x80108650, 0, 0, 0);
    vm_loan_trays();
    MP2_SUIT(cur) = 0;
    mp2_after();
    return 1;
}

// Bowser Land's Item Shop, by MP2's own code (its 0x80111EDC): it says what one needs, and takes the money, or all there is. Five
// items, by its own chances, without those the item pool leaves out; the Bowser Bomb at Ultimate's price. One who has no room for
// an item is sent on, as there with one.
s32 mpu_items_out_mp2(void); // ultimate_items.c
s32 mp2_item_to_mp3(s32 item); // ultimate_menu.c
#define BOWSER_BOMB 21
s32 mpu_vm_bowser_shop(void) {
    static const s8 items[5] = { 0, 1, 3, 5, 8 }, chance[5] = { 40, 25, 5, 20, 10 };
    const s32 cur = GwSystem.current_player_index & 3, out = mpu_items_out_mp2();
    s32 k, all = 0, sum = 0, room = MBItemFind(cur, -1), got;
    if (!mpu_vm_on() || !sMp2 || mpu_board != 6) return 0;
    for (k = 0; k < 5; k++) if (!(out >> items[k] & 1)) all += chance[k];
    for (k = 0; k < 5; k++) {
        if (all == 0 ? items[k] != 3 : !(out >> items[k] & 1)) sum += chance[k];
        VM16(0x80113BFC + k * 2) = all == 0 ? sum * 100 / 95 : sum * 100 / all; // (of a hundred, each with those before it)
    }
    VM16(0x80113BF4) = 30;
    for (k = 0; k < 4; k++) VM8(MP2_PLAYER(k) + 0x19) = k != cur ? (MBItemFind(k, BOWSER_BOMB) != -1 ? 3 : 0xFF) : room != -1 ? 0xFF : 0; // (3: one bomb at a time)
    MP2_SUIT(cur) = in_suit(cur);
    HuPrcChildLink(HuPrcCurrentGet(), omAddPrcObj((process_func)(sBase + (0x80111EDC & 0x7FFFFF)), 0x4800, 0, 0));
    HuPrcChildWait();
    MP2_SUIT(cur) = 0;
    got = VM8(MP2_PLAYER(cur) + 0x19);
    mpu_vm_log(35, room, got);
    if (room != -1 && got != 0xFF) {
        GwPlayer[cur].itemNo[room] = mp2_item_to_mp3(got);
        MBStatusItemIconSprReinit(cur);
    }
    return 1;
}

// The Magic Lamp's genie: on MP2's boards MP2's own scene (its overlay 0x54), after which the turn goes on with the star's
// event as after MP3's (0x52).
#define GENIE 0x54
extern s32 mbGameMode;
void func_800FC8A4_shared_board(void);
RECOMP_PATCH void func_800FC9E0_shared_board(void) {
    mbGameMode = 0xB;
    func_800FC8A4_shared_board();
    if (mpu_vm_on() && sMp2 && mpu_board <= 6) vm_call_scene4(GENIE, 0, 0xB, 0);
    else func_800FF794_shared_board(0x52, 0, 0xB, 0);
}

// The Boo Bell calls the Boo of the option (Board Changes: Boo): MP1's in his scene, from which the turn comes back to its
// dice, or the board's own (MP2's boards have MP2's; MP3's is on the others).
GW_PLAYER* MBPlayerGet(s32);
extern void (*MBItemSubFunctions[])(void);
void MBMasuCurSet(s16);
s16 MBMasuLinkMasuIdGet(u16, u16);
void MBStatusShrink(s32);
void MBStatusItemDispSetAll(s32);
void MBStatusGrow(s32);
void func_8004A0E0_main(void);
static void bell_gone(void) {
    GwPlayer[GwSystem.current_player_index].itemNo[*(s32*)0x80100F90] = -1;
    MBItemRemoveEmpty(GwSystem.current_player_index);
    MBStatusItemIconSprReinit(-1);
}
// The Boo of Board Changes comes to the player who stands here (a hidden block's): 1 if the board is left for him.
s32 mpu_vm_boo_here(void) {
    if (mpu_boo_own) {
        mpu_vm_boo();
        return 1;
    }
    if (mpu_vm_on() && sMp2 && mpu_board <= 6) {
        mp2_before();
        ((void (*)(void))((u32)sBase + (sBoo[mpu_board - 1] - 0x80000000)))();
        mp2_after();
    } else {
        MBItemSubFunctions[0]();
    }
    return 0;
}
RECOMP_PATCH s32 MBItemTereBellExec(void) {
    GW_PLAYER* p = MBPlayerGet(-1);
    MBItemSubFunctions[7]();
    MBMasuCurSet(MBMasuLinkMasuIdGet(p->clink, p->cidx));
    MBStatusShrink(-1);
    MBStatusItemDispSetAll(0);
    MBStatusGrow(-1);
    if (mpu_boo_own) {
        bell_gone();
        mbGameMode = 0xA; // (back to the dice)
        func_800FC8A4_shared_board();
        mpu_vm_boo();
        func_8004A0E0_main(); // (the others go on again, which wait while an item is used: the board can close)
        HuPrcSleep(-1);
    }
    if (mpu_vm_on() && sMp2 && mpu_board <= 6) {
        mp2_before();
        ((void (*)(void))((u32)sBase + (sBoo[mpu_board - 1] - 0x80000000)))();
    } else {
        MBItemSubFunctions[0]();
    }
    bell_gone();
    return 1;
}
// The panels show the players' items, or again their coins: by then what a scene has used up is gone (the Bowser Bomb,
// which else stood under its owner's panel till the next change).
void MBStatusItemDispSetAll(s32);
void vm_items_view(s32 on) {
    if (!on) mp2_after();
    MBStatusItemDispSetAll(on);
}
// Bowser's turn on a board of MP2's (its Bowser Bomb, and Bowser's Appearing Act): its own scenes, which each board gives
// its turn at the start (its func_8004D60C): 9 somebody has a bomb now, 10 he comes, 11 he meets players, 12 he goes.
#define BOWSER_BOMB 3
#define MP2_SUIT 0x800CC1F0       // Bowser's model
#define MP2_BABY_MODEL 0x800F64C8 // Baby Bowser's, who stands on the board
#define MP2_BABY_SPACE 0x800DF9A0 // ... and where
extern Object* D_801011FC_shared_board;
void MBKSuitKill(void);
void MBModelDispOff(Object*);
Object* vm_model_create(u8 model, u32* motions);
void vm_link_find(s16 masu, s16* link, s16* at);
static u32 sBowserTurn[14];
void vm_turn_event_set(s32 type, u32 fn) {
    if (type >= 9 && type < 14) sBowserTurn[type] = fn;
}
s32 mpu_vm_bowser(s32 what, s32 holder, s32 slot) { // slot: which of the holder's items the bomb is
    if (!mpu_vm_on() || !sMp2 || sBowserTurn[what] == 0) return 0;
    mpu_vm_log(4, -9, what);
    mp2_before();
    if (holder >= 0) {
        sKeys[holder] = slot;
        VM8(MP2_PLAYER(holder) + 0x19) = BOWSER_BOMB;
    }
    ((void (*)(void))sBowserTurn[what])();
    mp2_after(); // (the bomb is gone if it says so)
    return 1;
}
// He is made as the board dresses him, unseen where Baby Bowser is, as the fifth player.
s32 mpu_vm_bowser_make(void) {
    u32 motions;
    s16 link = 0, at = 0;
    Object* o;
    Object* baby;
    if (!mpu_vm_on() || !sMp2 || sBowserTurn[10] == 0) return 0;
    motions = VM32(0x800CC1D8 + (mpu_board - 1) * 4);
    baby = (Object*)VM32(MP2_BABY_MODEL);
    if (motions == 0 || baby == NULL) return 0;
    MBKSuitKill();
    o = vm_model_create(VM8(0x800CC128 + mpu_board - 1), (u32*)(motions < sBase ? WIN(motions) : motions));
    D_801011FC_shared_board = o;
    VM32(MP2_SUIT) = (u32)o;
    GwPlayer[4].player_obj = o;
    o->coords = baby->coords;
    vm_link_find((s16)VM16(MP2_BABY_SPACE), &link, &at);
    GwPlayer[4].clink = GwPlayer[4].nlink = link;
    GwPlayer[4].cidx = at;
    GwPlayer[4].nidx = at + 1;
    MBModelDispOff(o);
    mpu_vm_log(6, 2000 + mpu_board, VM16(MP2_BABY_SPACE));
    return 1;
}
// A locked gate reached from behind (a player walking backwards, ultimate_boards.c), in MP2's own words: 0 whether the
// player has a key; 1 asks for it, as in front of the gate, and opens it (1) or not (0); 2 opens it without asking (the
// arrows have asked); 3 closes it. Per board: its gates' spaces, and its functions that ask (0 yes, 1 no, 2 a look at the
// map), open, close and show the map.
s32 mpu_vm_door(s16 gate, s32 what) {
    static const struct { s16 space[2]; u32 ask, open, close, map; } doors[6] = {
        { { 169, 170 }, 0x801081CC, 0x80106574, 0x80106618, 0x80103A64 },
        { { 119, 121 }, 0x801069E8, 0x801065BC, 0x80106660, 0x80103A64 },
        { { 3, 20 }, 0x80107068, 0x80106898, 0x8010693C, 0x80103DB0 },
        { { 4, 1 }, 0x80106C70, 0x8010665C, 0x80106700, 0x80103A64 },
        { { 107, 110 }, 0x80106C60, 0x80106608, 0x801066AC, 0x80103A64 },
        { { 148, 132 }, 0x801071EC, 0x801069C0, 0x80106A64, 0x80103DBC },
    };
    s32 b = mpu_board - 1, me = GwSystem.current_player_index, n, a;
    if (!mpu_vm_on() || !sMp2 || b < 0 || b > 5 || me > 3) return 0;
    for (n = 0; n < 2 && doors[b].space[n] != gate; n++) {}
    if (n == 2) return 0;
    if (what == 0) return key_slot(me) >= 0;
    if (what == 3) {
        mpu_vm_call(doors[b].close, n, 0, 0);
        return 1;
    }
    if (key_slot(me) < 0) return 0;
    mp2_before();
    if (what == 1) {
        mpu_vm_call(0x80067170, -1, 1, 0);
        for (;;) {
            mpu_vm_call(0x800560A4, 20, 19, 0);
            a = mpu_vm_call(doors[b].ask, n, 0, 0);
            mpu_board_log(36, a, n);
            mpu_vm_call(0x80056144, 0, 0, 0);
            mpu_vm_call(0x80056168, 0, 0, 0);
            if (a != 2) break;
            mpu_vm_call(doors[b].map, 0, 0, 0);
        }
        if (a != 0) { // no, or B
            if (a == 1) mpu_vm_call(0x8005600C, 20, 21, 0);
            return 0;
        }
    }
    VM8(MP2_PLAYER(me) + 0x19) = 0xFF;
    mp2_after();
    if (what == 1) mpu_vm_call(0x8005600C, 20, 20, 0);
    mpu_board_log(37, gate, 0);
    mpu_vm_call(doors[b].open, n, 0, 0);
    HuPrcSleep(20);
    return 1;
}
// (the picture of the item in the player's panel: the key's)
static s32 slot(s32 player) {
    return sKeys[player & 3] < 0 ? 0 : sKeys[player & 3];
}
void MBStatusItemRotSet(s32, s32, f32);
void MBStatusItemPosSet(s32, s32, s32, s32);
void MBStatusItemOfsApply(s32, s32, f32, f32);
void func_800F6848_shared_board(s32, s32, f32*, f32*);
extern const s16 mpu_bomb_way[4][2]; // (ultimate_boards.c)
f32 mpu_bomb_end(s32 player, s32 y);
static f32 sFlyFrom[2], sFlyOff[2];
void vm_item_rot(s32 player, f32 v) {
    MBStatusItemRotSet(player, slot(player), v);
}
void vm_item_tp(s32 player, s32 v) {
    func_80055458_main(*(s16*)(0x801057EA + (player) * 0x6C), slot(player) + 2, v);
}
void vm_item_pos(s32 player, f32* x, f32* y) {
    func_800F6848_shared_board(player, slot(player), x, y);
    sFlyFrom[0] = *x, sFlyFrom[1] = *y;
    sFlyOff[0] = mpu_bomb_end(player & 3, 0) - (*x + mpu_bomb_way[player & 3][0]);
    sFlyOff[1] = mpu_bomb_end(player & 3, 1) - (*y + mpu_bomb_way[player & 3][1]);
}
// The Bowser Bomb's way to Baby Bowser is so much from MP2's one place for an item. MP3's three are elsewhere: led to
// the same end, right above him (it stopped beside him, the more so on a wide screen).
void vm_item_pos_set(s32 player, s32 x, s32 y) {
    f32 t = (x - sFlyFrom[0]) / mpu_bomb_way[player & 3][0];
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    MBStatusItemPosSet(player, slot(player), x + sFlyOff[0] * t, y + sFlyOff[1] * t);
}
void vm_item_ofs(s32 player, f32 x, f32 y) {
    MBStatusItemOfsApply(player, slot(player), x, y);
}
void vm_item_icon(s32 player) {
    key_used(player);
}

void vm_cam_init(s16 n) {
    if (!sSetup) Hu3DCamInit(n);
}
void vm_init_objects2(s16 objects, s32 processes) {
    VM16(0x801011FC) = 0; // (what MP2's clears: a scene over)
    if (!sSetup) omInitObjMan(objects + 2 * sMiniOn, processes + 8 * sMiniOn);
}
// Where a space is on the paths: MP2 has it written in 2 bytes each (often right into a player's place), MP3 in 1.
void vm_link_find(s16 masu, s16* link, s16* at) {
    s32 l, i;
    for (l = 0; l < *(u16*)0x80105212; l++) {
        for (i = 0; i < MBMasuLinkNumGet(l); i++) {
            if (MBMasuLinkMasuIdGet(l, i) != masu) continue;
            *link = l;
            *at = i;
            return;
        }
    }
}
void vm_move_masu(s16 player, s16 link, s16 at) {
    if (!sSetup) MBMoveMasuSet(player, link, at);
}
void vm_sprites_init2(void) {
    s32 i;
    if (sSetup) return;
    func_800142A0_main(0x20);
    for (i = 0; i < 16; i++) VM32(0x800E1BE4 + i * 8) = VM32(0x800E1BE0 + i * 8) = 0;
}
Object* vm_model_create2(s32 model, u32* motions) {
    return vm_model_create(model, motions);
}
Object* vm_model_file(s32 id, s32 shadow, f32 size, f32 shadow_size, u32* motions) {
    static u32 list[24];
    u32 i;
    if (shadow == -1) shadow_size = 0.0f; // (none)
    if (motions != NULL && motions[0] < 23) {
        list[0] = motions[0];
        for (i = 1; i <= motions[0]; i++) list[i] = file(motions[i]);
        motions = list;
    }
    return MBModelFileCreate(file(id), file(shadow), size, shadow_size, motions);
}
void vm_model_layer2(s16 model, u8 clear, u8 set) {
    func_8001F3A8_main(model, 3, clear, set);
}
void* vm_data_read_temp(s32 id) {
    void* own = own_file(id);
    if (own) return own;
    return DataReadTemp(file(id));
}
// The face of a guide: a file of its own.
// (and the first: its faces are numbered without MP3's two new players, 0x800C9D64)
void MBGuideFaceCreate(Object*, s16, s16, s32);
void vm_face_create2(Object* o, s16 kind, s16 who, s32 id) {
    MBGuideFaceCreate(o, kind, who == 12 ? 5 : who >= 6 ? who + 2 : who, file(id));
}
void vm_face2(Object* o, s32 id) {
    MBGuideFaceSet(o, file(id));
}
// Its scenes' players, in the board's costume: characters' files by the board (0x800CC8D0; to talk 0x800CC908,
// 0x800CC940). Waluigi and Daisy are MP3's.
#define PLAYER2(p) (((u32)(p) - WIN(0x800FD2C0)) / 0x34 & 3)
void func_80017954_main(s16, s16, s16, s16);
s32 func_80017B6C_main(s16, s16, s16);
void func_80017B20_main(s16, s16, u8, u8);
void vm_player_create2(s16 player, u32* motions, s32 kind) {
    s16 who = player < 0 ? GwSystem.current_player_index : player;
    GW_PLAYER* p = &GwPlayer[who & 3];
    s32 chr = p->chr, as = chr == 6 ? 1 : chr == 7 ? 2 : chr;
    const u8* t = (const u8*)WIN(kind == 0 ? 0x800CC8D0 : kind == 1 ? 0x800CC908 : 0x800CC940);
    s32 board = sMiniOn && sMiniGame >= 200 ? sMiniGame - 200 : mpu_board - 1; // (a duel is dressed as its own board)
    s32* m = (s32*)WIN(0x800CB160 + t[board * 6 + as] * 16);
    p->turn = who;
    // (Waluigi and Daisy on the bones of Luigi and Peach in their plain clothes, in MP2's movements)
    p->player_obj = character(chr, chr < 6 ? m[0] : (m[0] & ~0xFFFF) | 0xD1, m[1], *(f32*)&m[2], *(f32*)&m[3], motions);
    p->unk_20 = NULL; // (the process of the board's own model, long gone with it: ending it with this one crashed)
    mpu_vm_log(6, 1000 + kind, chr);
}
void vm_players_none(void) {
    s32 i;
    for (i = 0; i < 4; i++) {
        GwPlayer[i].player_obj = NULL;
        GwPlayer[i].unk_20 = NULL;
    }
}
// MP2's players have 13 faces (0x800C9E00, in the character's files 0x800C9C5C), MP3's have 7: Waluigi and Daisy, whom
// MP2 never had, keep their plain one for the rest.
static s32 player_face(s32 chr, s16 kind, s16 n) {
    s32 id;
    if (chr >= 6) return func_80017B6C_main(chr, kind, n > 6 ? 0 : n);
    if (n < 0 || n > 12) return -1;
    id = VM16(0x800C9E00 + (n * 3 + kind) * 2);
    return id == -1 ? -1 : file(VM16(0x800C9C5C + chr * 2) << 16 | id);
}
// MP1's characters' faces (its 0x80021B14 makes one, 0x80021CDC shows another): a texture, by its name in the model, played
// from a file of the character's, 0xA0 the blinks (0xA1 in the smaller model) and 0xA2 the shut eyes. (how: 0x80 the larger
// model, the face below it.) Waluigi's and Daisy's are MP3's; one of the others in an outfit of MP2's keeps the plain one.
#define FACES1 0x800C31F8 // the textures' names, the characters' directories before them
struct HmfData;
s32 mpu_face_make(void* model, void* anim, s32 at, char* name) asm("HmfAnimCreate");
s16 mpu_face_swap(void* model, u16 from, s32 at, char* name) asm("func_80032694_main");
void mpu_face_free(s16 anim) asm("func_80033354_main");
void func_8001C448_main(s16);
#define MP3_FACES ((char**)0x800A063C)
static s16 sFaces1[8][4];
static void face1(s16 model, s32 chr, s32 how) {
    const s32 n = how & 3, low = !(how & 0x80), dir = VM16(0x800C31EC + (chr >= 6 ? chr - 5 : chr) * 2);
    s32 id = dir << 16 | (low ? 0xA1 : n == 0 ? 0xA0 : 0xA2);
    char* name = chr >= 6 ? MP3_FACES[chr] : (char*)VM32(FACES1 + (chr + (low ? 6 : 0)) * 4);
    void* hmf = *(void**)(*(u8**)0x800D03F8 + model * 0xC0 + 0x64);
    void* data;
    if (n > 1 || hmf == NULL || (chr < 6 && mpu_vm_own_file(dir << 16 | 0x9E, chr, NULL, 1) != 0)) return;
    data = DataRead(chr >= 6 ? func_80017B6C_main(chr, 0, 0) : file(id));
    if (data == NULL) return;
    sFaces1[chr][n] = mpu_face_make(hmf, data, 0, name);
    DataClose(data);
}
static s32 face1_of(s16 model, s16 chr) {
    s32 own = (u16)model < 256 ? sWhose1[model] - 1 : -1;
    if (own >= 0 && (own == chr || own == chr + 5)) return own;
    return twin(chr);
}
void vm_player_face_make(s16 model, s16 chr, s16 how) {
    s32 k, who = face1_of(model, chr);
    if (sMiniOn || (u16)chr > 5 || (u16)model >= 128) return;
    for (k = 0; k < 4; k++) sFaces1[who][k] = -1;
    face1(model, who, how);
    func_8001C448_main(model);
}
void vm_player_face(s16 model, s16 chr, s16 how) {
    s32 who = face1_of(model, chr), n = how & 3;
    s16 was;
    void* hmf;
    if (sMiniOn || (u16)chr > 5 || (u16)model >= 128) return;
    if ((was = sFaces1[who][n]) == -1) {
        face1(model, who, how);
        return;
    }
    hmf = *(void**)(*(u8**)0x800D03F8 + model * 0xC0 + 0x64);
    if (hmf == NULL) return;
    sFaces1[who][n] = mpu_face_swap(hmf, was, 0, who >= 6 ? MP3_FACES[who] : (char*)VM32(FACES1 + (who + (how & 0x80 ? 0 : 6)) * 4));
    mpu_face_free(was);
}
// Faces of a scene's own player models (MP2's 0x80025384, 0x80025554 and 0x80025684): its characters are numbered
// without MP3's two new ones, who are whoever was asked about last.
static s32 face_of(s32 chr, s16 model) {
    if (sMiniOn && sMp2 && (chr == 1 || chr == 2)) return sWho[model & 0xFF] == chr + 5 ? chr + 5 : chr;
    return chr >= 6 ? chr + 2 : twin(chr);
}
void vm_face_make2(s16 model, s16 kind, s16 chr, s32 id) {
    s32 who = face_of(chr, model);
    func_80017790_main(model, kind, who, who == 6 || who == 7 ? func_80017B6C_main(who, sMiniOn ? 1 : kind, 0) : file(id));
}
void vm_face_put2(s16 model, s16 kind, s16 chr, s16 n) {
    func_80017954_main(model, kind, face_of(chr, model), n);
}
s16 vm_anim_file(s32 id) {
    void* own = own_file(id);
    if (own) { // (func_8000B838_main, of a file that is there)
        s16 picture = func_80055810_main(own);
        HuMemMemoryFreePerm(own);
        return picture;
    }
    return func_8000B838_main(file(id));
}
s32 func_800329B4_main(void*);
static s16 vm_face_of(void* own) { // (func_80017AD8_main, of a file that is there)
    s16 face = func_800329B4_main(own);
    HuMemMemoryFreePerm(own);
    return face;
}
s16 vm_face_file(s32 id) {
    s32 last, k;
    if (sMiniOn && sMp2) {
        void* own = own_file(id);
        return own ? vm_face_of(own) : func_80017AD8_main(file(id));
    }
    for (last = 6; sMp2 && last < 8; last++) {
        if (twin(last - 5) != last || id >> 16 != VM16(0x800C9C5C + (last - 5) * 2)) continue;
        for (k = 0; k < 39; k++) {
            if (VM16(0x800C9E00 + k * 2) == (id & 0xFFFF)) return func_80017AD8_main(func_80017B6C_main(last, k % 3, k / 3 > 6 ? 0 : k / 3));
        }
    }
    return func_80017AD8_main(file(id));
}
void vm_player_face2(u8* player, s16 kind, s16 n) {
    GW_PLAYER* p = &GwPlayer[PLAYER2(player)];
    s32 id = player_face(p->chr, kind, n);
    if (id == -1 || p->player_obj == NULL) return;
    MBGuideFaceCreate(p->player_obj, kind, p->chr, id);
}
void vm_player_face_set2(u8* player, s16 n) {
    GW_PLAYER* p = &GwPlayer[PLAYER2(player)];
    s32 id;
    if (p->player_obj == NULL) return;
    id = player_face(p->chr, p->player_obj->omObj1->work[1], n);
    if (id != -1) MBGuideFaceSet(p->player_obj, id);
}
void vm_face_play2(Object* o) {
    func_80017B20_main(o->omObj1->work[1], o->omObj1->work[2], 1, 1);
}
void vm_face_play_once2(Object* o) {
    func_80017B20_main(o->omObj1->work[1], o->omObj1->work[2], 1, 0);
}
void vm_song2(s16 n) {
    mpu_vm_log(12, n, VM16(MP2_SONG));
    if (n > 0) HuAudSeqPlay(mpu_song(2, n));
}
// The picture of a group's sprite. An empty line of big letters gives what its stack held (Time Bomb's: 0x5000), which on
// the console reads something of its memory and shows nothing, and here read outside of it.
void func_80055024_main(s16 group, s16 member, s16 sprite, u16 frame);
void vm_sprite_picture(s16 group, s16 member, s16 sprite, u16 frame) {
    if (sprite < 0 || sprite >= 0x400) return;
    func_80055024_main(group, member, sprite, frame);
}
// MP2's 0x80079428: a tune over the song, which plays on (one caught in Sneak 'n' Snore, one out in Bowser's Big Blast).
s16 func_80003310_main(s16);
s32 mpu_vm_in_minigame(void);
extern s16 D_800C9930_main;
s32 vm_song_over(s16 n) {
    mpu_vm_log(12, n, -2);
    mpu_lamp_song_end(1);
    s16 h = n > 0 && *(u16*)0x800A1900 != 0 ? func_80003310_main(mpu_song(2, n)) : 0;
    if (sScene == GENIE) {
        D_800C9930_main = h; // (the star's event, MP3's, ends it)
        mpu_genie_song(h);
    }
    return h;
}
void vm_song_out(s16 frames) {
    mpu_vm_log(12, -1, frames);
    HuAudSeqFadeOut(frames);
}
s32 vm_jingle(s16 n) {
    return mpu_jingle(n);
}
s32 vm_sound2(s16 n) {
    return vm_sound(n);
}

// The buttons' help under the dice and the train's block: words in MP2's own program.
void vm_hint_words(u8* to, u32 words) {
    func_8005FBA4_main(to, words < sBase ? WIN(words) : words); // (its text is mostly in the window already)
}

// Western Land's train: which way it goes is asked of a block with the train's and a Goomba's faces, hit aboard (MP2's
// 0x80048A48; one in six is the Goomba). MP3's block, with nothing rolled: the spaces left are for after the ride.
#define BLOCK_CREATE ((void (*)(s32, s32, s32, char**))0x800DC718) // func_800DC718_shared_board, which has no symbol to link to
void func_800DCBCC_shared_board(s32 player);
void func_800EE688_shared_board(Object*, f32, f32);
void func_800F2388_shared_board(s32, s16, s16, s16, u16);
void MBCamera3Dto2D(Vec*, f32*);
void MBPlayerMotionSet(s16, s16, u16);
extern u8 D_8010570F_shared_board;
extern s16 D_800CDD64_main;
extern u16 D_800D5558_main[4];
static s32 sWay; // 0 the Goomba (backwards), 1 forward
static void way_block(void) {
    char* none[6] = { NULL, NULL, NULL, NULL, NULL, NULL };
    s32 player = (s32)HuPrcCurrentGet()->user_data, i;
    GW_PLAYER* p = &GwPlayer[player];
    f32 at[2];
    Vec over;
    s16 group, picture;
    void* data;

    D_8010570F_shared_board = 0;
    BLOCK_CREATE(player, file(0xA0193), -1, none);
    D_8010570F_shared_board = 2; // (a block that rolls no number)
    HuPrcSleep(20);
    while (!(p->stat & 1) && !(D_800D5558_main[p->pad] & 0x8000)) HuPrcVSleep();
    MBPlayerMotionSet(player, 2, 0);
    func_800EE688_shared_board(p->player_obj, 2.0f, -0.3f);
    D_800CDD64_main = 0;
    HuPrcSleep(5);
    func_800DCBCC_shared_board(player);
    sWay = rand8() % 6 != 0;
    vm_sound2(sWay ? 0xC : 0xD);
    func_800F2388_shared_board(player, -1, 0, 10, 2);
    mpu_vm_log(14, sWay, D_800CDBD0_main[player].rollValue[D_800CDBD0_main[player].rollValueIdx]);

    data = DataRead(file(sWay ? 0xA0198 : 0xA0199)); // its face, where it was
    picture = func_80055810_main(data);
    DataClose(data);
    group = HuSprGrpCreate(1, 5);
    func_80055024_main(group, 0, picture, 0);
    HuSprPriSet(group, 0, 0x4000);
    HuSprAttrSet(group, 0, 0x1000);
    for (i = 0; i < 45; i++) {
        f32 size = i < 8 ? i * 0.15f : i < 12 ? 1.2f - (i - 8) * 0.05f : 1.0f;
        over = p->player_obj->coords;
        over.y += 25.0f;
        MBCamera3Dto2D(&over, at);
        func_80054904_main(group, 0, (s16)at[0], (s16)at[1]);
        HuSprScaleSet(group, 0, size, size);
        HuPrcVSleep();
    }
    HuSprGrpKill(group);
    HuSprKill(picture);
    omDelPrcObj(NULL);
}
Process* vm_way_block(s32 player) {
    Process* proc = omAddPrcObj(way_block, 0, 0x1000, 0);
    proc->user_data = (void*)(player & 3);
    return proc;
}
s32 vm_way(s32 player) {
    return sWay;
}
// Debug Tests' trains: the k-th of the track's spaces the next train passes (-1: none), for somebody to stand on.
s32 mpu_vm_track(s32 k) {
    s32 leg = VM16(0x800F8CE4), n;
    if (!sMp2 || leg < 0 || leg > 2) return -1;
    n = VM16(0x801135A4 + leg * 2);
    k = (k + 1) * n / 4;
    return k < n ? ((s16*)WIN(VM32(0x80111BF4 + leg * 4)))[k] : -1;
}

// Its windows: its words, and its own faces beside them (0x800CDB98 for the talk's, 0x800CDAC0 for a guide's), in the
// places of MP3's while one is made.
#define TALKERS 28
#define SPARE 27 // (MP2 has more faces than MP3 has places: one past them is shown in the last)
static s32 sSpeaker;
static s16 speaker(s16 who) {
    sSpeaker = who;
    return who >= TALKERS ? SPARE : who;
}
static void faces(s32* was, s32 on) {
    s32* mine = (s32*)0x800A25D0;
    s32* his = (s32*)(sBase + (0x800CDB98 & 0x7FFFFF));
    s32 k;
    for (k = 0; k < TALKERS; k++) {
        if (on) was[k] = mine[k];
        mine[k] = on ? file(his[k == SPARE && sSpeaker >= TALKERS ? sSpeaker : k]) : was[k];
    }
}
static s32 sWords2; // the talk's words take turns in two rooms (one window goes as the next comes)
static u8 sText2[2][6][0x300];
// On MP3's boards a star sells itself: Bowser multiplies Stars there.
static void not_toads(u8* t) {
    if (sScene != 0x53 || !sGuestOn || sGuestBoard > 0) return;
    for (; *t; t++) if (t[0] == 'T' && t[1] == 'o' && t[2] == 'a' && t[3] == 'd') t[0] = 'S', t[1] = 't', t[2] = 'a', t[3] = 'r';
}
// Several of its characters named together (whom Boo robs, whom the relic curses): MP2 asks for all of them and names them
// after, so whom it asked for last says nothing (Daisy playing, a Peach was "Daisy" as well). They are the players in their
// order, most often without whose turn it is: chr[] made who each really is. 0: they aren't.
static s32 named_players(s32* chr, s32 n) {
    s32 real[4];
    s32 all, k, at = 0;
    if (n < 3 || n > 4) return 0;
    for (all = 0; all < 2 && at != n; all++) {
        for (k = at = 0; k < 4 && at < n; k++) {
            const s32 who = GwPlayer[k].chr;
            if (!all && k == GwSystem.current_player_index) continue;
            if ((who > 5 ? who - 5 : who) == chr[at]) real[at++] = who;
        }
    }
    if (at != n) return 0;
    for (k = 0; k < n; k++) chr[k] = real[k];
    return 1;
}
static s32 sKnown = -1; // who the next name in a text really is, where that is known
static u32 text2(u32 id, s32 room);
// A window's text and its five words, with their names looked at together.
static void text2_with(u32* mes, u32* words) {
    s32 chr[5], has[5];
    s32 i, k, n = 0;
    for (k = 0; k < 5; k++) {
        const u8* w = (const u8*)words[k];
        has[k] = -1;
        if (words[k] < 0x80000000) continue;
        for (i = 0; w[i] != 0; i++) {
            if (w[i] == 0x18 && w[i + 1] < 8) {
                has[k] = n;
                chr[n++] = w[i + 1];
                break;
            }
        }
    }
    if (!named_players(chr, n)) n = 0;
    *mes = text2(*mes, 0);
    for (k = 0; k < 5; k++) {
        sKnown = n != 0 && has[k] >= 0 ? chr[has[k]] : -1;
        words[k] = text2(words[k], k + 1);
    }
    sKnown = -1;
}
static u32 text2(u32 id, s32 room) {
    if (id == 0) return id;
    if (id >= 0x80000000) { // words made on the spot; 0x18 and a number is a character's name, which MP3 has as a text
        static const char* const names[8] = { "Mario", "Luigi", "Peach", "Yoshi", "Wario", "DK", "Waluigi", "Daisy" };
        u8* c = (u8*)id;
        u8* to = sText2[sWords2][room];
        s32 named = 0, n = 0, k, many = 0;
        s32 chr[4];
        if (c[0] == 0x18 && c[1] < 8 && c[2] == 0) return 0x1C00 + (sKnown >= 0 ? sKnown : twin(c[1])); // (their tables have six)
        for (k = 0; c[k] != 0; k++) {
            if (c[k] != 0x18 || c[k + 1] >= 8) continue;
            if (many < 4) chr[many] = c[k + 1];
            many++;
            k++;
        }
        if (!named_players(chr, many)) many = 0;
        while (*c != 0 && n < 0x2F0) { // (or among other words, as in the relic's list of whom to curse)
            if (*c == 0x18 && c[1] < 8) {
                const char* name = names[many ? chr[named] : sKnown >= 0 ? sKnown : twin(c[1])];
                while (*name) to[n++] = *name++;
                c += 2;
                named++;
            } else {
                to[n++] = *c++;
            }
        }
        to[n] = 0;
        return named ? (u32)to : id;
    }
    mpu_vm_text(id, sText2[sWords2][room], sizeof(sText2[0][0]));
    not_toads(sText2[sWords2][room]);
    return (u32)sText2[sWords2][room];
}
// What a window is doing (0: it is done). Those scenes leave the button to the players; with only computers nobody
// would press it (MP2 had no such game).
extern s32 D_800A12C0_main;
s32 vm_win_state2(s16 win) {
    static s32 n;
    s32 k, state = func_8005E0C0_main(win);
    if (!sScene2 || state == 0) {
        n = 0;
        return state;
    }
    if (++n < 90) return state;
    n = 0;
    for (k = 0; k < 4; k++) {
        if (!(GwPlayer[k].stat & 1)) return state;
    }
    func_8005B63C_main(win, 2, 2); // (it goes by the computers' presses)
    func_8005F698_main(-0x8000, -0x8000, -0x8000, -0x8000, D_800A12C0_main);
    return state;
}
// (how much room a text takes)
void vm_text_size2(s32 n, s16* size, u32 mes) {
    func_80060394_main(1, size, text2(mes, 0));
}
void MBDlgWinInsertCreate(s16 who, u32 mes, u32 a, u32 b, u32 c, u32 d, u32 e);
void vm_dlg_insert(s16 who, u32 mes, u32 a, u32 b, u32 c, u32 d, u32 e) {
    s32 was[TALKERS];
    mpu_vm_log(8, who, mes);
    sWords2 ^= 1;
    u32 words[5];
    words[0] = a; words[1] = b; words[2] = c; words[3] = d; words[4] = e;
    text2_with(&mes, words);
    who = speaker(who);
    faces(was, 1);
    MBDlgWinInsertCreate(who, mes, words[0], words[1], words[2], words[3], words[4]);
    faces(was, 0);
}
void vm_dlg_create(s16 who, u32 mes) {
    s32 was[TALKERS];
    mpu_vm_log(8, who, mes);
    sWords2 ^= 1;
    mes = text2(mes, 0);
    who = speaker(who);
    faces(was, 1);
    MBDlgWinCreate(who, mes);
    faces(was, 0);
}
void vm_dlg_exec(s16 who, u32 mes) {
    s32 was[TALKERS];
    mpu_vm_log(8, who, mes);
    sWords2 ^= 1;
    mes = text2(mes, 0);
    who = speaker(who);
    faces(was, 1);
    MBDlgWinExec(who, mes);
    faces(was, 0);
}
void MBDlgWinExecY(s16, s32, s32);
void vm_dlg_exec_y(s16 who, u32 mes, s16 y) {
    mpu_vm_log(8, who, mes);
    sWords2 ^= 1;
    MBDlgWinExecY(who, text2(mes, 0), y);
}
// (the same, and its words go on by themselves: Bowser's beam and parade)
void vm_dlg_exec_hold(s16 who, u32 mes) {
    *(s16*)0x80101482 = 1;
    vm_dlg_exec(who, mes);
    *(s16*)0x80101482 = 0;
}
void vm_dlg_result(u32 mes) {
    mpu_vm_log(8, -1, mes);
    sWords2 ^= 1;
    MBDlgResultWinExec(text2(mes, 0));
}
void vm_win_insert_open(u32 mes, u32 a, u32 b, u32 c, u32 d, u32 e) {
    mpu_vm_log(8, -2, mes);
    sWords2 ^= 1;
    {
        u32 words[5];
        words[0] = a; words[1] = b; words[2] = c; words[3] = d; words[4] = e;
        text2_with(&mes, words);
        MBWinInsertOpen(mes, words[0], words[1], words[2], words[3], words[4]);
    }
}
// A talk's face appears and goes by a circle that grows over its 40x40 pixels (`comes`) or takes
// them away from the other corner (0). MP3's faces are all of 8 bits, and its function of it only knew those; MP2's are of 16 too.
extern u8 D_800D2008_main;
void* HuMemAllocTag(s32, s16);
void func_80019C00_main(void*);
RECOMP_PATCH void func_800615B8_main(s16 win, s32 comes) {
    TextWindow* w = &D_800CC69C_main[win];
    HuSprite* spr = HuSprGet(w->unk_6C, w->unk274);
    HuSprite_Unk84_Struct* tex = spr->unk_84;
    void** pixels = (void**)tex->unk00;
    void* own = *pixels;
    s32 wide = tex->unk18 == 16, size = wide ? 3200 : 1600;
    // (its pictures were taken from the heap and given back at once, when the last of them could still be waiting to be
    // drawn: they are here for good, for four windows in turn)
    static u64 room[4][3][400];
    static u32 turn;
    u8* buf[3];
    u8 none = 0;
    s32 i, k, x, y, frames = comes ? 6 : 3, from = comes ? 10 : 30;

    turn++;
    for (i = 0; i < 3; i++) {
        buf[i] = (u8*)room[turn & 3][i];
        bzero(buf[i], size);
    }
    if (!wide) { // the colour that is none
        u8* pal = (u8*)tex->unk0C + 1;
        for (none = 0; none < tex->unk1A && (pal[none * 2] & 1); none++) {}
    }
    for (k = 1; k <= frames; k++) {
        u8* to = buf[D_800D2008_main];
        f32 r = 42.42641f * (1.0f - cosdf(90.0f / frames * k));
        for (y = 0; y < 40; y++) {
            for (x = 0; x < 40; x++) {
                s32 in = (x - from) * (x - from) + (y - from) * (y - from) <= r * r;
                s32 at = y * 40 + x;
                if (wide) ((u16*)to)[at] = in == (comes != 0) ? ((u16*)own)[at] : 0;
                else to[at] = in == (comes != 0) ? ((u8*)own)[at] : none;
            }
        }
        *pixels = buf[D_800D2008_main];
        HuPrcVSleep();
    }
    *pixels = own;
}

s32 vm_win_portrait2(s16 x, s16 y, s16 kind) {
    u32* row = (u32*)0x800A23BC; // (the third, as vm_win_portrait)
    u32* his = (u32*)(sBase + (0x800CDAC0 & 0x7FFFFF) + kind * 24);
    u32 was[7];
    s32 k, win;
    for (k = 0; k < 7; k++) {
        was[k] = row[k];
        row[k] = k == 0 ? file(his[0]) : k == 1 ? 0 : his[k - 1];
    }
    mpu_vm_log(13, kind, his[0]);
    win = func_80060880_main(x, y, 2);
    for (k = 0; k < 7; k++) row[k] = was[k];
    return win;
}

#include "ultimate_vm_table.h"
