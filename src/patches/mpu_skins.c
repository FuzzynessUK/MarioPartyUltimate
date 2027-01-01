// The outfits on Mario Party 3's character select, in the title's Party (in game)'s setup (Fase 2f, D5, docs/fase2):
// beside the portrait under the cursor, the selector's arrows, and under it the name of the outfit the player choosing
// now would wear. L gives the outfit before and R the next, around MP2's five and the normal one (Ultimate's six,
// src/game/ultimate_ui.cpp's kCostumes), for the player picking now: a person, or a computer player picked with the first
// pad. A character another player has taken can be picked again in another outfit than the one that player wears
// (Ultimate's rule: one character twice only in different outfits). Who chooses none wears the board's own outfit when
// it has one (mpu_setup_end). Only in Party (in game)'s setup (mpu_skins_active); MP3's own, from its menus, is as it was.
//
// MP3's select (func_80110954_msetup, a cursor's process) keeps its picks in an array of its own: each pick's mark (a
// halfword) at s7 and the tile picked at s7 + 8, s5 of them so far. Each cursor's process counts from 0 (the players',
// then the computer players'), so the player picking now is those picked before the process began plus s5. A tile's `taken` holds the mark of who took it: A on a tile whose taken is anything but 0 or UNDER_CURSOR is
// refused, and B takes the last pick back by clearing its tile's taken when that still holds the last pick's mark.
// us.toml hooks skins_buttons in where the cursor's pressed buttons are read (0x80110F98), and skins_close where the
// screen goes (0x80112630).
//
// After Mario Party Trinity's lib/mario-party-3-recomp/patches/skins.c (GPL-3.0, github.com/n64hub/mario-party-trinity-
// recomp), by its authors: the arrows beside the portrait and the outfit's name under it, L and R, where they are put and
// when they show. What changed: the outfits are each player's (Trinity's are each character's), MP2's five and the
// normal one, drawn with the setup pages' pictures and text (patches/mpu_setup_box.c); no colours, skins or extra
// characters; and a character can be picked twice.

#include "patches.h"
#include "mpu_setup_box.h"

// src/game/ultimate_ui.cpp's.
s32 mpu_skins_active(void); // the setup is Party (in game)'s
s32 mpu_skin_outfit(s32 player, s32 chr);       // the outfit player would wear as chr, -1 none to choose
s32 mpu_skin_step(s32 player, s32 chr, s32 step); // the one before (-1) or after (1); -1 none to choose
s32 mpu_skin_name(s32 outfit, char* out, s32 size);
s32 mpu_skin_free(s32 player, s32 chr);
void mpu_skin_restart(void);                    // the select opened: the picks and outfits forgotten         // 1: nobody else has chr in that outfit
void mpu_skin_pick(s32 player, s32 chr, s32 mark); // chr picked by player with the game's mark; -1 taken back
s32 mpu_skin_count(void);                       // how many players have picked
s32 mpu_skin_holder(s32 chr, s32 except);       // the mark of a player but except who has chr, -1 none
s32 mpu_skin_chr(s32 player);                   // the character player picked, -1 none
s32 mpu_skin_mark(s32 player);                  // the game's mark of the player's pick

extern u8 D_80119C68_msetup[8]; // the character of each tile

typedef struct {
    s16 group;
    s16 portrait;
    s16 portrait_dim;
    s16 taken; // 0 when free, UNDER_CURSOR under a cursor, else the mark of who took it
} SkinTile;

typedef struct {
    SkinTile* tiles;
    char unk_04[4];
    s16 (*places)[2]; // each tile's place on the screen
    s16 cursor;       // the tile under it
} SkinCursor;

#define TILES 8
#define PLAYERS 4
#define UNDER_CURSOR 0x10
#define ARROW_AWAY 20    // from the portrait's middle (Trinity's)
#define NAME_AWAY 21     // down from it (Trinity's 21.5)
#define NAME_SCALE 0.75f // Trinity's OUTFIT_SCALE
#define TEXT_IN 6 // a window's letters from its side
#define TEXT_H 0x14
#define LABEL_PRIORITY 500 // in front of the portraits (Trinity's)
#define DETAIL 3
#define TEXT_MOST 40

static s16 label_group = -1;
static s16 arrow_anims[2] = { -1, -1 };
static s16 name_text = -1;
static s32 shown_at = -1; // the tile the labels are at, -1 for none
static s32 shown_player = -1;
static s32 shown_outfit = -1;
static char name_buf[TEXT_MOST];
static void cursors_forget(void);
static SkinTile* last_tiles; // the tiles, as the last cursor had them (for skins_close)

static void labels_make(void) {
    s32 i;

    if (label_group != -1) {
        return;
    }
    for (i = 0; i < 2; i++) {
        arrow_anims[i] = picture_make(PICTURE_ARROW, i, DETAIL);
    }
    label_group = HuSprGrpCreate(2, 0);
    if (label_group == -1) {
        return;
    }
    for (i = 0; i < 2; i++) {
        sprite_set(label_group, i, arrow_anims[i], LABEL_PRIORITY, 0, 0, 1.0f / DETAIL, 1.0f / DETAIL);
        sprite_show(label_group, i, FALSE);
    }
}

static void labels_hide(void) {
    s32 i;

    if (label_group != -1) {
        for (i = 0; i < 2; i++) {
            sprite_show(label_group, i, FALSE);
        }
    }
    text_close(name_text);
    name_text = -1;
    shown_at = -1;
}

// Each player's character for the rest of MP3's setup (MP3's D_8011AA34_msetup, which it copies to GwPlayer), once all
// four have picked. The select writes it from the tiles' marks, and a tile picked twice has only its last picker's mark,
// so the others got the first free tiles' characters, which could be another player's pick too; and the setup's later
// steps crash on one character twice. So each gets the character picked where nobody before has it, and the others one
// that nobody picked. The party itself starts with the characters picked (the store takes them from mpu_skin_chr:
// src/game/ultimate_ui.cpp's mpu_setup_end).
#define PICKED ((volatile u8*)0x8011AA34)
#define LEVELS ((volatile u8*)0x8011AA38) // each player's computer skill level (0xFF: a player's own, none)
#define HUMANS (*(volatile u8*)0x8011AA40)   // how many players are people: the computers are the ones after

static void picked_unique(void) {
    s32 chr[PLAYERS];
    s32 i, k, c;

    for (i = 0; i < PLAYERS; i++) {
        chr[i] = mpu_skin_chr(i);
        if (chr[i] < 0) {
            return;
        }
    }
    for (i = 0; i < PLAYERS; i++) {
        s32 given = chr[i];

        for (k = 0; k < i; k++) {
            if ((s32)PICKED[k] == given) {
                given = -1;
            }
        }
        for (c = 0; given < 0 && c < TILES; c++) { // one nobody picked and nobody before has
            s32 used = FALSE;
            for (k = 0; k < PLAYERS; k++) {
                used |= chr[k] == c || (k < i && (s32)PICKED[k] == c);
            }
            if (!used) {
                given = c;
            }
        }
        PICKED[i] = (u8)given;
    }
    // And the tiles as the setup's later steps look each player up by: each player's mark on the tile of the character
    // it has now, and no other tile marked (a tile picked twice had only its last picker's mark, and a step that found
    // no tile for a player read through a null pointer).
    if (last_tiles != NULL) {
        for (k = 0; k < TILES; k++) {
            last_tiles[k].taken = 0;
        }
        for (i = 0; i < PLAYERS; i++) {
            for (k = 0; k < TILES; k++) {
                if (D_80119C68_msetup[k] == PICKED[i]) {
                    last_tiles[k].taken = mpu_skin_mark(i);
                }
            }
        }
    }
    // And each computer's skill level, which the select's end gives a computer by its tile: the one that picked a
    // character twice found none and kept "none" (0xFF). The level screen starts its cursor at the first computer's and,
    // with everybody's the same, gives all of them that one, so the levels' labels were read from a file of level 0xFF
    // and the game closed (docs/handoff/05, mpu_trace). Such a computer gets another computer's level, or Normal.
    for (i = HUMANS; i < PLAYERS; i++) {
        if (LEVELS[i] == 0xFF) {
            u8 level = 1; // Normal
            for (k = HUMANS; k < PLAYERS; k++) {
                if (LEVELS[k] != 0xFF) {
                    level = LEVELS[k];
                }
            }
            LEVELS[i] = level;
        }
    }
}

// The screen is going: each player's character for the rest of the setup, and the labels' pictures gone.
void skins_close(void) {
    s32 i;

    picked_unique();
    last_tiles = NULL;
    cursors_forget();
    labels_hide();
    if (label_group != -1) {
        HuSprGrpKill(label_group);
        label_group = -1;
    }
    for (i = 0; i < 2; i++) {
        if (arrow_anims[i] != -1) {
            HuSprKill(arrow_anims[i]);
            arrow_anims[i] = -1;
        }
    }
}

// The arrows and the outfit's name at the tile, for the player; none if its character has no outfits to choose.
static void labels_show(SkinCursor* cursor, s32 at, s32 player) {
    s32 outfit = mpu_skin_outfit(player, D_80119C68_msetup[at]);
    s32 x, y, i;

    if (at == shown_at && player == shown_player && outfit == shown_outfit) {
        return;
    }
    labels_hide();
    if (outfit < 0) {
        return;
    }
    labels_make();
    x = cursor->places[at][0] - 6;
    y = cursor->places[at][1] + 2;
    if (label_group != -1) {
        for (i = 0; i < 2; i++) {
            func_80054904_main(label_group, i, (s16)(x + (i == 0 ? -ARROW_AWAY : ARROW_AWAY)), (s16)y);
            sprite_show(label_group, i, TRUE);
        }
    }
    mpu_skin_name(outfit, name_buf, TEXT_MOST);
    { // a window as wide as the name, its middle under the portrait's (a window's letters start at its left side)
        s32 w = TEXT_IN * 2;
        const char* c;
        for (c = name_buf; *c != 0; c++) {
            w += (u8)*c < 0x20 ? 0 : D_800A2194_main[(u8)*c];
        }
        name_text = text_make(x, y + NAME_AWAY, w, TEXT_H, NAME_SCALE, LIST_TEXT_PRIORITY);
    }
    text_set(name_text, (s32)(u32)name_buf);
    shown_at = at;
    shown_player = player;
    shown_outfit = outfit;
}

// Which player a cursor's picks are for: its process counts its own (the players' picks, then the computer players' in
// another process from 0 again), so the first it makes is the player after those picked before it (mpu_skin_count
// when it first reads the buttons), kept for each cursor until the screen goes.
#define CURSORS 4
static SkinCursor* cursor_of[CURSORS];
static s32 cursor_base[CURSORS];

static s32 player_base(SkinCursor* cursor) {
    s32 i;

    for (i = 0; i < CURSORS; i++) {
        if (cursor_of[i] == cursor) {
            return cursor_base[i];
        }
    }
    for (i = 0; i < CURSORS; i++) {
        if (cursor_of[i] == NULL) {
            cursor_of[i] = cursor;
            cursor_base[i] = mpu_skin_count();
            return cursor_base[i];
        }
    }
    return mpu_skin_count();
}

static void cursors_forget(void) {
    s32 i;

    for (i = 0; i < CURSORS; i++) {
        cursor_of[i] = NULL;
    }
}

// Each tile someone has picked, as the game is to see it this frame: free for the player picking now where that player
// could pick its character again (nobody has it in the outfit that player wears: mpu_skin_free), so that the cursor,
// which passes over taken tiles, stops there; else taken, with the mark of who has it. The portraits stay dim. Before
// the game reads the buttons and moves the cursor, every frame: the game itself sets a tile under the cursor and clears
// one it leaves.
static void tiles_taken(SkinCursor* cursor, s32 player, s32 at) {
    s32 t;

    for (t = 0; t < TILES; t++) {
        s32 chr = D_80119C68_msetup[t];
        s32 mark = mpu_skin_holder(chr, player);

        if (mark < 0) {
            continue; // nobody has it: the game's
        }
        if (player < PLAYERS && mpu_skin_free(player, chr)) {
            cursor->tiles[t].taken = t == at ? UNDER_CURSOR : 0;
        } else {
            cursor->tiles[t].taken = mark;
        }
    }
}

// A cursor's pressed buttons, each frame it reads them, before the game does: what the game goes on with. picks: how
// many its process has picked, marks: that process's array of its picks' marks, their tiles at marks + 4.
u32 skins_buttons(SkinCursor* cursor, u32 buttons, s32 picks, s16* marks) {
    s32 at = cursor->cursor;
    SkinTile* tile;
    s32 chr;
    s32 player;

    if (!mpu_skins_active() || at < 0 || at >= TILES || picks < 0 || picks > PLAYERS) {
        return buttons;
    }
    tile = &cursor->tiles[at];
    chr = D_80119C68_msetup[at];
    if (last_tiles == NULL) { // the select opened (again, where the setup went back to it): nobody has picked yet
        mpu_skin_restart();
    }
    last_tiles = cursor->tiles;
    player = player_base(cursor) + picks;
    tiles_taken(cursor, player, at);
    if (buttons & PAD_B) { // the last pick taken back: a character picked twice stays with who else has it
        labels_hide();
        if (picks > 0) {
            s32 last = marks[4 + picks - 1];
            s32 mark;

            if (last >= 0 && last < TILES &&
                (mark = mpu_skin_holder(D_80119C68_msetup[last], player - 1)) >= 0) {
                cursor->tiles[last].taken = mark; // not the last pick's mark: the game leaves it taken
            }
            mpu_skin_pick(player - 1, -1, 0);
        }
        return buttons;
    }
    if (player >= PLAYERS) {
        labels_hide();
        return buttons;
    }
    if (buttons & PAD_A) {
        if ((tile->taken & ~UNDER_CURSOR) != 0 && mpu_skin_free(player, chr)) {
            tile->taken = UNDER_CURSOR; // taken, but not in this outfit: the game lets it be picked again
        }
        if ((tile->taken & ~UNDER_CURSOR) == 0) {
            mpu_skin_pick(player, chr, marks[picks]); // the mark the game is about to give the tile
        }
        labels_hide();
        return buttons;
    }
    if ((buttons & (PAD_L | PAD_R)) && mpu_skin_step(player, chr, (buttons & PAD_L) ? -1 : 1) >= 0) {
        HuAudFXPlay(SOUND_MOVE);
        buttons &= ~(PAD_L | PAD_R);
    }
    labels_show(cursor, at, player);
    return buttons;
}
