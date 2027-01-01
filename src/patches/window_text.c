// A message box's text, hidden while the box opens and closes (the General tab's Message Box Text, at Hide During
// Animation; at Original the game's own). The rule is lib/mario-party-engine's patches/window_text.c, the same in the
// three games; here are this game's calls to it.
//
// A message box (window.c's TextWindow) is a group of 22 sprites: the frame is member 0, the text member 1 (a picture
// the game draws the text into, func_8005DAA4_main, which shows it), the "next" arrow member 2. The box opens by
// growing from a line to its full height in about nine frames (func_80060C14_main) and closes by shrinking back in five
// (func_80061A5C_main), each step through func_8005BB18_main, which keeps the box's scale (TextWindow +0xEC and +0xF0)
// and sets it on all 22 sprites. The board's boxes (func_80061388_main) widen from a point and then grow from a line
// to full height in a few frames, through func_8005BBC0_main, the same but for members 4 to 11. So those two tell the
// engine each box's height scale, and the sprite manager's show (HuSprAttrReset) and hide (HuSprAttrSet) ask it about
// the text.
//
// func_8005BB18_main and func_8005BBC0_main are not in the decomp (INCLUDE_ASM); the ones here do what the game's do
// (their recompiled code: store the scale, then HuSprScaleSet on members 0 to 21, or 0 to 3 and 12 to 21).
// HuSprAttrReset and HuSprAttrSet are sprman.c's.

#include "patches.h"
#include "engine_names.h"
#include "../lib/mario-party-engine/patches/window_text.h"

// sprman.c's: set when a sprite is shown or hidden.
extern s32 D_800A1EA0_main;

#define WINDOW_SPRITES 0x16

RECOMP_PATCH void func_8005BB18_main(s16 winId, f32 sx, f32 sy) {
    TextWindow* win = &D_800CC69C_main[winId];
    s16 group = win->unk_6C;
    s16 i;

    *(f32*)((u8*)win + 0xEC) = sx;
    *(f32*)((u8*)win + 0xF0) = sy;
    for (i = 0; i < WINDOW_SPRITES; i++) {
        HuSprScaleSet(group, i, sx, sy);
    }
    window_text_scaled(winId, group, sy);
}

// The same, leaving members 4 to 11 (the board's boxes, func_80061388_main, open through this one).
RECOMP_PATCH void func_8005BBC0_main(s16 winId, f32 sx, f32 sy) {
    TextWindow* win = &D_800CC69C_main[winId];
    s16 group = win->unk_6C;
    s16 i;

    *(f32*)((u8*)win + 0xEC) = sx;
    *(f32*)((u8*)win + 0xF0) = sy;
    for (i = 0; i < 4; i++) {
        HuSprScaleSet(group, i, sx, sy);
    }
    for (i = 12; i < WINDOW_SPRITES; i++) {
        HuSprScaleSet(group, i, sx, sy);
    }
    window_text_scaled(winId, group, sy);
}

s32 mpu_setup_text_is_small(s16 group); // patches/mpu_setup_box.c

RECOMP_PATCH void HuSprAttrReset(s16 group, s16 member, s32 attr) {
    HuSprite* sprite_ptr = HuSprGrpData[group]->members[member];

    // A text the party setup's pages draw smaller than its window (mpu_setup_box.c's text_scale) would never show under
    // the rule, which waits for a window's full height: it is shown as the game shows it.
    if (!(member == 1 && mpu_setup_text_is_small(group))) {
        attr = window_text_showing(group, member, attr);
    }

    if ((sprite_ptr->unk_5C & 0x8000) && (attr & 0x8000)) {
        D_800A1EA0_main = 1;
    }
    if ((sprite_ptr->unk_5C & 0x4000) && (attr & 0x4000)) {
        D_800A1EA0_main = 1;
    }
    sprite_ptr->unk_5C &= ~attr;
    sprite_ptr->unk_24 = sprite_ptr->unk_5C;
}

RECOMP_PATCH void HuSprAttrSet(s16 group, s16 member, s32 attr) {
    HuSprite* sprite_ptr = HuSprGrpData[group]->members[member];

    window_text_hiding(group, member, attr);

    if (!(sprite_ptr->unk_5C & 0x8000) && (attr & 0x8000)) {
        D_800A1EA0_main = 1;
    }
    if (!(sprite_ptr->unk_5C & 0x4000) && (attr & 0x4000)) {
        D_800A1EA0_main = 1;
    }
    sprite_ptr->unk_5C |= attr;
    sprite_ptr->unk_24 = sprite_ptr->unk_5C;
}

// Several players may be the same character. Where a message names the three others, in the players' order (whom Boo, an item
// or a duel is for), or all four, and any two of the party share a character, each has their outfit: "Peach", "Peach Western"
// (the party page gives nobody the outfit of another in the same character; should it be so, their numbers follow).
// The words to come in a message are given one by one, so the first are gone over again when the last is there.
static char sNamed[4][24];
s32 mpu_outfit(s32 pad, s32 chr); // (mpu_whose.cpp)
static s16 sNamesWin = -1;
static s8 sNamesOf[4] = { -1, -1, -1, -1 }; // the characters named so far, by place

static s32 name_of(u32 what) { // the character a word is the name of (MP3's text, or letters as they are), or -1
    static const char* const names[8] = { "MARIO", "LUIGI", "PEACH", "YOSHI", "WARIO", "DK", "WALUIGI", "DAISY" };
    const u8* c = (const u8*)what;
    s32 k, i, n;
    if (what >= 0x1C00 && what < 0x1C08) return what - 0x1C00;
    if (what <= 0x80000000) return -1;
    for (k = 0; k < 8; k++) {
        for (i = n = 0; i < 24 && c[i]; i++) {
            u8 l = c[i] >= 'a' && c[i] <= 'z' ? c[i] - 32 : c[i];
            if (l <= ' ') continue; // (colours)
            if (names[k][n] == 0 || l != (u8)names[k][n]) break;
            n++;
        }
        if (c[i] == 0 && names[k][n] == 0) return k;
    }
    return -1;
}
static void insert(s16 win_id, u32 what, s8 place) { // func_8005B6BC_main as it was
    TextWindow* win = &D_800CC69C_main[win_id];
    if (win->unk_B8[place] != 0 && win->usingStringIDBool[place] != 0) func_800365E8_main(win->unk_B8[place]);
    if (0x80000000 < what) {
        win->usingStringIDBool[place] = 0;
        win->unk_B8[place] = (char*)what;
    } else {
        win->usingStringIDBool[place] = 1;
        win->unk_B8[place] = func_800364DC_main((void*)what);
    }
    win->unk_B2[place] = -1;
}
u32 mpu_numbered_name(s32 p) { // player p's name with their outfit, or 0 where nobody shares a character
    static const char* const names[8] = { "Mario", "Luigi", "Peach", "Yoshi", "Wario", "DK", "Waluigi", "Daisy" };
    static const char* const lands[6] = { "", " Western", " Pirate", " Horror", " Space", " Mystery" };
    s32 k, i, n, outfit, shared = 0, alike = 0;
    const char* name;
    for (k = 1; k < 4; k++) for (i = 0; i < k; i++) shared |= GwPlayer[i].chr == GwPlayer[k].chr;
    if (!shared || p < 0 || p > 3 || GwPlayer[p].chr > 7) return 0;
    name = names[GwPlayer[p].chr];
    outfit = mpu_outfit(GwPlayer[p].pad, GwPlayer[p].chr);
    for (k = 0; k < 4; k++) alike |= k != p && GwPlayer[k].chr == GwPlayer[p].chr && mpu_outfit(GwPlayer[k].pad, GwPlayer[k].chr) == outfit;
    for (n = 0; name[n]; n++) sNamed[p][n] = name[n];
    name = lands[outfit < 0 || outfit > 5 ? 0 : outfit];
    for (i = 0; name[i]; i++) sNamed[p][n++] = name[i];
    if (alike) {
        sNamed[p][n++] = ' ';
        sNamed[p][n++] = 'P';
        sNamed[p][n++] = '1' + p;
    }
    sNamed[p][n] = 0;
    return (u32)sNamed[p];
}
s32 mpu_longest_name(void) { // the letters of the longest of them, 0 where nobody shares a character
    s32 p, n, most = 0;
    for (p = 0; p < 4; p++) {
        const char* name = (const char*)mpu_numbered_name(p);
        if (name == NULL) return 0;
        for (n = 0; name[n]; n++) {}
        if (n > most) most = n;
    }
    return most;
}
// How wide a word to come is (func_8006022C_main as it was): what a window's size is reckoned by, before it is there.
void func_800605A4_main(u32 what);
static s8 sMeasured[4] = { -1, -1, -1, -1 };
static void measure(u32 what, s16 place) {
    *(u8*)0x800BDA6A = 1;
    *(s16*)0x800BDA6E = 0;
    *(s16*)0x800BDA6C = 0;
    func_800605A4_main(what);
    *(u8*)0x800CD2A4 = 0;
    *(u8*)(0x800D5206 + place) = *(u8*)0x800BDA6D;
}
static void number_names(s16 win_id, s32 count, const s8* of) { // (no window: their widths)
    s32 who[4], k, p;
    for (k = p = 0; k < count; k++, p++) {
        if (count == 3 && p == GwSystem.current_player_index) p++;
        if (p > 3 || of[k] != GwPlayer[p].chr) return;
        who[k] = p;
    }
    for (k = 0; k < count; k++) {
        const u32 name = mpu_numbered_name(who[k]);
        if (name && win_id < 0) measure(name, k);
        else if (name) insert(win_id, name, k);
    }
}
RECOMP_PATCH void func_8006022C_main(u32 what, s16 place) {
    s32 k;
    measure(what, place);
    if (place < 0 || place > 3) return;
    if (place == 0) for (k = 0; k < 4; k++) sMeasured[k] = -1;
    sMeasured[place] = name_of(what);
    if (place >= 2) number_names(-1, place + 1, sMeasured);
}
RECOMP_PATCH void func_8005B6BC_main(s16 win_id, u32 what, s8 place) {
    s32 k;
    insert(win_id, what, place);
    if (place < 0 || place > 3) return;
    if (sNamesWin != win_id || place == 0) {
        for (k = 0; k < 4; k++) sNamesOf[k] = -1;
        sNamesWin = win_id;
    }
    sNamesOf[place] = name_of(what);
    if (place >= 2) number_names(win_id, place + 1, sNamesOf);
}
