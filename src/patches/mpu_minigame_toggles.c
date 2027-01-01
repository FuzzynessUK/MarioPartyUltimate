// The Mini-Game option of Party (in game)'s setup (Fase 2h, docs/fase2): which minigames a party draws from, at MP3's
// party setup (its msetup overlay, 0x78). From Mario Party Trinity's mp3-patches/minigame_toggles.c (GPL-3.0,
// github.com/n64hub/mario-party-trinity-recomp), by its authors: the star with ALL (Normal Play) on one side and EASY on
// the other, a button for each game beside ALL, and on EASY a list of every minigame, a page for each game, grown out of
// Tumble's caption. Up and Down go from the star to the games' buttons, A presses one, Left, Right or B go back to the
// star, and Start goes on with the side shown from any of them. Easy Play's one button is not gone to: Up or Down opens
// its list at once.
//
// What changed for Ultimate: the choices are Board Changes' own options (src/game/ultimate_ui.cpp's mpu_mg_* natives).
// The games' buttons are Minigames From (WHEEL: every game, one, or two, D11); the list is the Custom Minigames list
// (CUSTOM_OUT, D12), changing it making Minigames From Custom, and "Apply to Normal Play" is Minigames From Custom. The
// list has the Custom list's 1-player minigames too, and its rows are the list's minigames by their index in
// sMpuMinigames. A minigame's book has MP3's preview and rules for its own minigames, the rules alone for MP1's and MP2's (D13). The party always goes on as
// Normal Play for MP3 (the side is Board Changes' to say): EASY chosen makes Minigames From Custom.

#include "patches.h"
#include "game/board.h"
#include "game/data.h"
#include "game/hvq.h"
#include "game/sprite.h"
#include "variables.h"
#include "mpu_setup_box.h"
#include "ultimate_minigames.h" // the list's minigames (sMpuMinigames): their games' own IDs, for MP1's sticks

typedef s16 Array2D[2][18];

typedef struct UnkStarLift {
    char unk_00[4];
    s16 unk4; // the option shown, and the answer: 0 all, 1 the easy ones, -1 back
} UnkStarLift;

// src/game/ultimate_ui.cpp's (Fase 2h).
s32 mpu_mg_count(void);                       // the list's minigames
s32 mpu_mg_info(s32 i);                       // its game (bits 0-3) and kind (4-7: KINDS' order); -1 on no list
s32 mpu_mg_name(s32 i, char* out, s32 size);  // its name, in MP3's text
s32 mpu_mg_on(s32 i);                         // the Custom list has it
void mpu_mg_set(s32 i, s32 on);               // in or out of it (Minigames From, or Duels From, Custom then)
s32 mpu_mg_wheel(void);                       // Minigames From
void mpu_mg_set_wheel(s32 v);
s32 mpu_mg_games(void);                       // the games (bits) the ALL side shows on
void mpu_mg_set_games(s32 bits);              // Minigames From of those games
s32 mpu_mg_game_here(s32 game);               // the list has any of the game's
s32 mpu_mg_rules(s32 i, s32 beside, char* text); // an MP1 or MP2 minigame's rules, lines of MP3's text (D13)
// The Item Pool's Custom list (Fase 3: the same list, of items, from Board Changes' Items tab, mpu_option_page.c).
s32 mpu_item_count(void);
s32 mpu_item_info(s32 i);                     // the games that have it: 1 MP2, 2 MP3
s32 mpu_item_name(s32 i, char* out, s32 size);
s32 mpu_item_on(s32 i);
void mpu_item_set(s32 i, s32 on);             // (the Item Pool is Custom then)
s32 mpu_logo(s32 game, void* dst, s32 max_w, s32 max_h);       // mpu_logos.cpp
s32 mpu_toggle_picture(s32 kind, void* dst, s32 look, s32 detail); // mpu_logos.cpp: Trinity's pictures, its kinds

s16 HmfAnimRead(HmfData* data, s32 file, char* name);
s16 func_8000B838_main(s32 file); // a sprite file's picture
void func_80061388_main(s16);     // a window opened, as MP3 opens it, and closed
void func_80061A5C_main(s16, s16);
void func_80032FC0_main(s16 anim, s32 arg1, s32 arg2);
void func_80033430_main(s16);
void func_8001C258_main(s16, s32, s32);
void func_8001C448_main(s16);
void func_8001ACDC_main(s16);
void Hu3DModelRotSet(s16, f32, f32, f32);
void func_8010B82C_msetup(s32 message);
void func_8010B858_msetup();
void func_8010DDD8_msetup(void*);
omObjData* func_8010DE38_msetup(s32, s32, s32);
void func_8010E4BC_msetup(Array2D*, s32, s32);
void func_8010E4D8_msetup(Array2D*, s32);
void func_8010E8C8_msetup(Array2D*, s32, s32, f32, f32, f32, f32, s32);
s32 func_801138F8_msetup(UnkStarLift* arg0, s32 file, s32* texts, s32 first);
extern s32 D_80119E7C_msetup[]; // the option's texts, in a duel: asked, then one for each side of the star
extern s32 D_80119E88_msetup[]; // in a party
extern char D_8011A6D8_msetup[];
extern s16 D_8011A938_msetup; // 1 for a duel
extern s16 D_8011A948_msetup; // the pad setting up the party

#define GAMES 3
#define GAME_MP3 3
#define KINDS 7 // Trinity's six (4P, 1v3, 2v2, item, battle, duel) and the Custom list's 1-player ones
#define ALL_GAMES 7
#define ALL_KINDS -1
#define MG_PER_KIND 80 // of a game
#define NAME_SIZE 40
#define WHEEL_CUSTOM 4

// The list's minigames of each game and kind, in its order: their indices in it (mpu_mg_info's), read as the star opens.
static s16 kind_ids[GAMES][KINDS][MG_PER_KIND];
static u8 kind_counts[GAMES][KINDS];
static u8 here_games;

// The choices as Board Changes has them: the games Minigames From has (or, for Custom, those the list has any of), and
// whether it is Custom (Trinity's "the list is Normal Play's too").
static struct {
    s32 games;
    s32 normal;
} choices;

static s32 list_items; // the list is the Item Pool's (mpu_items_list_run), not the minigames'

static void list_read(void) {
    s32 n = mpu_mg_count();
    s32 i;

    if (list_items) { // a page for MP2's items and one for MP3's, one line of all of them each
        for (i = 0; i < GAMES * KINDS; i++) {
            kind_counts[0][i] = 0;
        }
        here_games = 0;
        n = mpu_item_count();
        for (i = 0; i < n; i++) {
            s32 info = mpu_item_info(i);
            s32 game;

            for (game = 2; game <= 3; game++) {
                if ((info >> (game - 2) & 1) && kind_counts[game - 1][0] < MG_PER_KIND) {
                    kind_ids[game - 1][0][kind_counts[game - 1][0]++] = i;
                    here_games |= 1 << (game - 1);
                }
            }
        }
        return;
    }
    for (i = 0; i < GAMES * KINDS; i++) {
        kind_counts[0][i] = 0;
    }
    here_games = 1 << (GAME_MP3 - 1);
    for (i = 0; i < n; i++) {
        s32 info = mpu_mg_info(i);
        s32 game = info & 0xF;
        s32 kind = info >> 4 & 0xF;

        if (info < 0 || game < 1 || game > GAMES || kind >= KINDS || kind_counts[game - 1][kind] >= MG_PER_KIND) {
            continue;
        }
        kind_ids[game - 1][kind][kind_counts[game - 1][kind]++] = i;
        here_games |= 1 << (game - 1);
    }
}

static s32 game_here(s32 game) {
    return here_games >> (game - 1) & 1;
}

static s32 games_here(void) {
    return here_games;
}

// The kind's i-th minigame of a game: its index in the list; FALSE past the last. (Trinity's name and easy are the rows'.)
static s32 minigame_at(s32 game, s32 kind, s32 i, s32* id, s32* name, s32* easy) {
    if (i >= kind_counts[game - 1][kind]) {
        return FALSE;
    }
    *id = kind_ids[game - 1][kind][i];
    *name = 0;
    *easy = FALSE;
    return TRUE;
}

static s32 list_has(s32 game, s32 id) {
    (void)game;
    return list_items ? mpu_item_on(id) : mpu_mg_on(id);
}

static void choices_read(void) {
    list_read();
    choices.games = mpu_mg_games() & games_here();
    if (choices.games == 0) {
        choices.games = ALL_GAMES & games_here();
    }
    choices.normal = mpu_mg_wheel() == WHEEL_CUSTOM;
}

// Normal Play's choice into Board Changes: the list (Custom), or the games' buttons (those games), where it was Custom.
static void choices_keep(void) {
    if (list_items) { // (the items' list sets the Item Pool itself)
        return;
    }
    if (choices.normal) {
        mpu_mg_set_wheel(WHEEL_CUSTOM);
        choices.games = mpu_mg_games() & games_here(); // the buttons as the list has the games: it is what is played
        if (choices.games == 0) {
            choices.games = ALL_GAMES & games_here();
        }
    } else if (mpu_mg_wheel() == WHEEL_CUSTOM || (mpu_mg_games() & games_here()) != choices.games) {
        mpu_mg_set_games(choices.games | (ALL_GAMES & ~games_here()));
    }
}

// One of Trinity's pictures (mpu_toggle_picture: 1 to 3 a game's button, 4 the list's, 5 a switch, 6 the list's arrows,
// 7 MP1's Control Stick, 8 a badge, 20 a plain colour), as setup_box's picture_make makes mpu_picture's.
static s16 toggle_make(s32 kind, s32 look, s32 detail) {
    s32 size = mpu_toggle_picture(kind, NULL, look, detail);
    s16 anim;
    void* data;

    if (size == 0 || ((data = HuMemMemoryAllocTemp(size)) == NULL && (data = HuMemMemoryAllocPerm(size)) == NULL)) {
        return -1;
    }
    mpu_toggle_picture(kind, data, look, detail);
    anim = func_80055810_main(data);
    HuMemMemoryFreeTemp(data);
    return anim;
}

static s16 logo_make(s32 game, s32 w, s32 h, s32 detail) {
    s32 size = mpu_logo(game, NULL, w * detail, h * detail);
    s16 anim;
    void* data;

    if (size == 0 || ((data = HuMemMemoryAllocTemp(size)) == NULL && (data = HuMemMemoryAllocPerm(size)) == NULL)) {
        return -1;
    }
    mpu_logo(game, data, w * detail, h * detail);
    anim = func_80055810_main(data);
    HuMemMemoryFreeTemp(data);
    return anim;
}

// The buttons left of the star: the games' on ALL, the list's on EASY. An arrow above and one below them, MP3's own of
// the star's two sides turned upright, show that Up and Down go there; all four are smaller than MP3 has its two.
#define BUTTON_DETAIL 2
#define BUTTON_X 44
#define BUTTONS_Y 34
#define BUTTONS_STEP 25
#define BUTTONS_SCALE 0.85f // the games' three, for room for the arrows over the characters' heads
#define BUTTON_Y 72 // the star's, and the arrows'
#define ARROW_SCALE 0.7f
#define ARROW_GAP 24 // from the list's button's middle to its arrow's
#define BUTTONS_ARROW_GAP 20 // and from a game's
#define BUTTON_PRIORITY 0x2800
#define BUTTON_TEXT_PRIORITY 0x2328
#define ON_STAR -1
#define LABEL_W 80 // the label's lines, set from the left as every text: as wide as they are
#define LABEL2_W 62
#define OFF_X 160 // the star's middle
#define OFF_Y 61  // the first line; the last stands just above the picture's "ALL"
#define OFF_STEP 9
#define OFF_SCALE 0.7f
#define OFF_LINES 2
#define OFF_COLOUR 6      // yellow's place in the palette: white's is the outline's
#define OUTLINE_COLOUR 7
#define OFF_SOLID 0xEF7B  // (239, 239, 239)
#define OFF_SOFT 0xCE73   // (206, 206, 206): the thin strokes stay as light as the rest
#define OFF_OUTLINE 0x294B // (41, 41, 41), the dark of the picture's own lines

static s16 button_group;
static s16 button_anims[GAMES];
static s16 button_texts[2]; // the list's, a line each
static s16 off_texts[OFF_LINES] = { -1, -1 }; // on ALL, a line each
static s16 arrow_anims[2];  // MP3's, the left and the right one
static s32 button_games[GAMES]; // the games', top to bottom; 0 the list's
static s32 button_count;

static s32 buttons_y(s32 i) {
    return button_count == 1 ? BUTTON_Y : BUTTONS_Y + BUTTONS_STEP * i + (GAMES - button_count) * BUTTONS_STEP / 2;
}

static f32 button_scale(s32 i, s32 focus) {
    return (i == focus ? 1.12f : 1.0f) * (button_games[i] == 0 ? 1.0f : BUTTONS_SCALE) / BUTTON_DETAIL;
}

static void button_draw(s32 i, s32 focus) {
    f32 scale = button_scale(i, focus);
    s32 game = button_games[i];

    if (button_anims[i] != -1) {
        HuSprKill(button_anims[i]);
    }
    button_anims[i] = toggle_make(game == 0 ? 4 : game, game == 0 || (choices.games >> (game - 1) & 1), BUTTON_DETAIL);
    sprite_set(button_group, i, button_anims[i], BUTTON_PRIORITY, BUTTON_X, buttons_y(i), scale, scale);
}

static void buttons_focus(s32 focus) {
    s32 i;

    for (i = 0; i < button_count; i++) {
        f32 scale = button_scale(i, focus);

        if (button_anims[i] != -1) {
            HuSprScaleSet(button_group, i, scale, scale);
        }
    }
}

static s32 list_leaves_out(void);

// On ALL, why it is grey, where that is the list's doing: a game left out shows on its own button. Off-white, as the
// star is grey, in these windows' own palette. A letter's soft edge is its colour's second entry, 7 past the first, and
// the outline's is white's: light specks round the dark outline, so here it is as dark as the outline.
static void off_text_show(s32 shown) {
    static const char* const lines[OFF_LINES] = { "\x0B\x07\x0F" "Some Mini\x3DGames\x16\x19",
                                                  "\x0B\x07\x0F" "Off\x16\x19" };
    static const s16 widths[OFF_LINES] = { 96, 24 };
    s32 i;

    if (shown == (off_texts[0] != -1)) {
        return;
    }
    for (i = 0; i < OFF_LINES; i++) {
        if (shown) {
            off_texts[i] = text_make(OFF_X, OFF_Y + OFF_STEP * i, widths[i], 0x14, OFF_SCALE, BUTTON_TEXT_PRIORITY);
            if (off_texts[i] != -1) {
                u16* palette = (u16*)&D_800CC69C_main[off_texts[i]];

                palette[OFF_COLOUR + 1] = OFF_SOLID;
                palette[OFF_COLOUR + 8] = OFF_SOFT;
                palette[OUTLINE_COLOUR + 8] = OFF_OUTLINE;
                func_8005C060_main(off_texts[i], OUTLINE_COLOUR, 0x29, 0x29, 0x29); // takes the others along
            }
            text_set(off_texts[i], (s32)(u32)lines[i]);
        } else {
            text_close(off_texts[i]);
            off_texts[i] = -1;
        }
    }
}

static void buttons_hide(void) {
    s32 i;

    off_text_show(FALSE);
    if (button_group != -1) {
        HuSprGrpKill(button_group);
        button_group = -1;
    }
    for (i = 0; i < GAMES; i++) {
        if (button_anims[i] != -1) {
            HuSprKill(button_anims[i]);
            button_anims[i] = -1;
        }
    }
    for (i = 0; i < 2; i++) {
        text_close(button_texts[i]);
        button_texts[i] = -1;
    }
    button_count = 0;
}

static void buttons_show(s32 easy) {
    s32 gap = easy ? ARROW_GAP : BUTTONS_ARROW_GAP;
    s32 here = games_here();
    s32 i;

    buttons_hide();
    off_text_show(!easy && list_leaves_out());
    if (easy) {
        button_games[button_count++] = 0;
    } else {
        for (i = 1; i <= GAMES; i++) {
            if (here >> (i - 1) & 1) {
                button_games[button_count++] = i;
            }
        }
        if (button_count == 1) { // MP3's alone: nothing to choose
            button_count = 0;
            return;
        }
    }
    button_group = HuSprGrpCreate(button_count + 2, 0);
    if (button_group == -1) {
        button_count = 0;
        return;
    }
    for (i = 0; i < button_count; i++) {
        button_draw(i, ON_STAR);
    }
    for (i = 0; i < 2; i++) { // MP3's left one is the one up, its right one the one down
        sprite_set(button_group, button_count + i, arrow_anims[i], BUTTON_PRIORITY, BUTTON_X,
                   i == 0 ? buttons_y(0) - gap : buttons_y(button_count - 1) + gap, ARROW_SCALE, ARROW_SCALE);
        if (arrow_anims[i] != -1) {
            func_800552DC_main(button_group, button_count + i, 270.0f);
        }
    }
    if (easy) {
        button_texts[0] = text_make(BUTTON_X, BUTTON_Y - 6, LABEL_W, 0x14, 0.8f, BUTTON_TEXT_PRIORITY);
        button_texts[1] = text_make(BUTTON_X, BUTTON_Y + 6, LABEL2_W, 0x14, 0.8f, BUTTON_TEXT_PRIORITY);
        text_set(button_texts[0], (s32)(u32) "\x0B\x05\x0F" "Enable\x5F" "Disable\x16\x19");
        text_set(button_texts[1], (s32)(u32) "\x0B\x05\x0F" "Mini\x3DGames\x16\x19");
    }
}

// Tumble's words on a button.
static char words[128] __attribute__((aligned(8)));
static const char* const game_names[GAMES] = { "Mario Party", "Mario Party 2", "Mario Party 3" };

static char* text_add(char* at, const char* s) {
    while (*s != 0) {
        *at++ = *s++;
    }
    return at;
}

static void button_say(s32 i, s32 only) {
    s32 game = button_games[i];
    char* at = words;

    if (only) {
        at = text_add(at, "\x0B" "One game has to stay on\x85");
    } else {
        at = text_add(at, "\x0B\x05\x0F");
        at = text_add(at, game_names[game - 1]);
        at = text_add(at, choices.games >> (game - 1) & 1 ? "\x16\x19 Mini\x3DGames\nare on\x85"
                                                          : "\x16\x19 Mini\x3DGames\nare off\x85");
    }
    *at = 0;
    func_8010B82C_msetup((s32)(u32)words);
}

// ALL in greys while any minigame is left out of Normal Play. Its picture and EASY's are 16-colour ones of one palette,
// so it is the palette that greys, while ALL's side shows.
static u16 icon_colours[16];
static u16* icon_palette;

static void icon_find(s16 anim) {
    s32 i;
    u8* table;

    icon_palette = NULL;
    if (anim < 0) {
        return;
    }
    table = *(u8**)0x800D408C + *(s16*)(*(u8**)0x800D1714 + anim * 0xC) * 0x18;
    if (*(u16*)(table + 0x14) < 0x8000) { // no address
        return;
    }
    icon_palette = *(u16**)(table + 0x14);
    for (i = 0; i < 16; i++) {
        icon_colours[i] = icon_palette[i];
    }
}

static void icon_grey(s32 grey) {
    s32 i;

    if (icon_palette == NULL) {
        return;
    }
    for (i = 0; i < 16; i++) {
        u16 c = icon_colours[i];

        if (grey) {
            s32 light = ((c >> 11 & 31) * 5 + (c >> 6 & 31) * 9 + (c >> 1 & 31) * 2) / 16;

            light = 4 + light * 5 / 8;
            c = light << 11 | light << 6 | light << 1 | (c & 1);
        }
        icon_palette[i] = c;
    }
}

static s32 list_count(s32 game, s32 of_kind, s32 on);

// Whether Normal Play goes by the list too, and it leaves out a minigame of a game that is on.
static s32 list_leaves_out(void) {
    s32 on = choices.games & games_here();
    s32 i;

    for (i = 1; i <= GAMES; i++) {
        if (choices.normal && (on >> (i - 1) & 1) && list_count(i, ALL_KINDS, FALSE) != 0) {
            return TRUE;
        }
    }
    return FALSE;
}

static s32 normal_draws_all(void) {
    s32 here = games_here();

    return (choices.games & here) == here && !list_leaves_out();
}

// The list: a page for each game here, its logo at the top. A page has a line for all of its game's minigames, then each
// kind's: a line for all of the kind, and its minigames.
#define ROWS 8
#define ROWS_MAX 100
#define ROW_STEP 18
#define ROWS_Y 80 // the first one's middle
#define PAGE_LOGO_Y 34
#define PAGE_LOGO_W 108
#define PAGE_LOGO_H 37
#define PAGE_LOGO_DETAIL 2
#define TITLE_Y 61
#define TITLE_W 142 // its text is set from the left: as wide as that
#define TITLE_ARROW 80 // from the middle to an arrow's
#define TITLE_BADGE 97 // and to the L or R button's, outside it
#define TEXT_LEFT 36
#define TEXT_W 208
#define BAR_RIGHT 246 // short of the switches, the chosen one's 36 pixels too
#define PILL_X 268
#define SCROLL_X 290
#define SCROLL_Y 73
#define SCROLL_H 140
#define REPEAT_AFTER 18
#define REPEAT_EVERY 3
#define MENU_DETAIL 3
#define BOOK_PRIORITY 0xE0
#define BOOK_PICTURE_PRIORITY 0xD0
#define BOOK_MARKER_PRIORITY 0xC0
// A minigame's description: the Mini-Game Room's window for the book its glove is on (func_801090C4_mgmode), its size and
// the places in it the room's, over the row it is of, or under it where there is no room above.
#define BOOK_W 0x110
#define BOOK_H 0x50
#define BOOK_GAP 11 // from the row's middle
#define BOOK_TOP 0x10
#define BOOK_LEFT (PAGE_X - BOOK_W / 2)
#define BOOK_PICTURE_X 52
#define BOOK_PICTURE_Y 40
#define BOOK_PICTURE_SCALE 0.75f
#define BOOK_MARKER_Y 68
#define BOOK_PICTURE_FILE 0x12000E // a sprite of the previews' size
#define BOOK_MARKER_FILE 0x120013  // "EASY SET"
#define BOOK_PICTURE_BYTES 0x6000  // 128x96, 16 bits a pixel
#define BOOK_BUFFERS 3
#define PREVIEWS 0x170000
#define PREVIEW_EASY 0x8000
#define INDENT "\x1A\x1A\x1A\x1A\x1A\x1A\x1A\x1A\x1A\x1A" // past the picture
// MP1's Control Stick, turning, after the name of a minigame that has it turned.
#define STICK_TURN 8  // pictures a turn
#define STICK_EVERY 5 // frames each
#define STICK_DETAIL 3
#define STICK_SCALE 0.9f
#define STICK_GAP 16 // from the name's end to its middle
// The switch at the box's top right, over the title's arrow: its text and, under it, its pill.
#define NORMAL_TEXT_W 112 // at full size, the text wraps past it
#define NORMAL_TEXT_X 251 // past the games' logos, and ends where its pill does
#define NORMAL_TEXT_Y 31
#define NORMAL_PILL_Y 44
#define ON_NORMAL -1 // the row chosen, above the page's first

typedef struct Row {
    s8 kind;
    s16 id; // the list's index; -1 the line of all of the kind, or of the game with ALL_KINDS
    u8 easy;
    s32 name;
} Row;

enum { // the group's sprites
    AT_BOX = 0,
    AT_BAR = AT_BOX + BOX_PIECES,
    AT_TRACK,
    AT_THUMB,
    AT_LOGO,
    AT_ARROWS,
    AT_BADGES = AT_ARROWS + 2, // the L and R buttons'
    AT_PICTURE = AT_BADGES + 2, // the description's, and its "EASY SET"
    AT_MARKER,
    AT_PILLS, // each row's OFF, ON, and those two chosen
    AT_NORMAL = AT_PILLS + ROWS * 4, // the switch's, as a row's
    AT_STICKS = AT_NORMAL + 4, // each row's
    AT_END = AT_STICKS + ROWS
};
enum { // their pictures, the same up to the pills
    ANIM_PILLS = AT_PILLS,
    ANIM_STICKS = ANIM_PILLS + 4,
    ANIM_END = ANIM_STICKS + STICK_TURN
};

static const char* const kind_lines[KINDS] = {
    "\x0B\x05\x0F" "4\x3D" "Player Mini\x3DGames\x16\x19", "\x0B\x05\x0F" "1\x3Dvs\x3D" "3 Mini\x3DGames\x16\x19",
    "\x0B\x05\x0F" "2\x3Dvs\x3D" "2 Mini\x3DGames\x16\x19", "\x0B\x05\x0F" "Item Mini\x3DGames\x16\x19",
    "\x0B\x05\x0F" "Battle Mini\x3DGames\x16\x19",         "\x0B\x05\x0F" "Duel Mini\x3DGames\x16\x19",
    "\x0B\x05\x0F" "1\x3DPlayer Mini\x3DGames\x16\x19",
};

static Row rows[ROWS_MAX];
static char row_names[ROWS_MAX][NAME_SIZE] __attribute__((aligned(8))); // each row's own: a window keeps the text's address
static s32 row_count;
static s32 page_game;
static s16 menu_group;
static s16 menu_anims[ANIM_END];
static s16 menu_title;
static s16 menu_normal;
static s16 menu_names[ROWS];
static s32 on_pill; // the chosen row's switch, not its name

// MP1's minigames that have the Control Stick turned: Pedal Power, Cast Aways, Deep Sea Divers, Tug o' War and Paddle
// Battle. (Bowser's Tug o' War, which has too, is Mini-Game Island's alone.)
static const s8 stick_ids[] = { 0x0C, 0x2B, 0x31, 0x33, 0x34 };

static void row_add(s32 kind, s32 id, s32 name, s32 easy) {
    if (row_count < ROWS_MAX) {
        rows[row_count].kind = kind;
        rows[row_count].id = id;
        rows[row_count].easy = easy;
        rows[row_count++].name = name;
    }
}

// The page's rows, of page_game.
static void rows_make(void) {
    s32 kind;
    s32 i;
    s32 id;
    s32 name;
    s32 easy;

    row_count = 0;
    row_add(ALL_KINDS, -1, list_items ? (s32)(u32) "\x0B\x05\x0F" "All Items\x16\x19" : (s32)(u32) "\x0B\x05\x0F" "All Mini\x3DGames\x16\x19", FALSE);
    for (kind = 0; kind < KINDS; kind++) {
        for (i = 0; minigame_at(page_game, kind, i, &id, &name, &easy); i++) {
            if (i == 0 && !list_items) {
                row_add(kind, -1, (s32)(u32)kind_lines[kind], FALSE);
            }
            if (row_count < ROWS_MAX) {
                if (list_items) {
                    mpu_item_name(id, row_names[row_count], NAME_SIZE);
                } else {
                    mpu_mg_name(id, row_names[row_count], NAME_SIZE);
                }
                name = (s32)(u32)row_names[row_count];
            }
            row_add(kind, id, name, easy);
        }
    }
}

// How many of a game's minigames of a kind (or ALL_KINDS) are on, or off.
static s32 list_count(s32 game, s32 of_kind, s32 on) {
    s32 n = 0;
    s32 kind;
    s32 i;
    s32 id;
    s32 name;
    s32 easy;

    for (kind = 0; kind < KINDS; kind++) {
        for (i = 0; (of_kind == ALL_KINDS || kind == of_kind) && minigame_at(game, kind, i, &id, &name, &easy); i++) {
            n += list_has(game, id) == on;
        }
    }
    return n;
}

static s32 row_on(const Row* row) {
    return row->id < 0 ? list_count(page_game, row->kind, FALSE) == 0 : list_has(page_game, row->id);
}

// A row pressed; FALSE, and nothing changed, if that would leave no minigame of any game. The list changed is the one
// Normal Play goes by too (D12: Minigames From is Custom).
static s32 row_press(const Row* row) {
    s32 on = !row_on(row);
    s32 left = 0;
    s32 i;

    for (i = 1; i <= GAMES; i++) {
        left += game_here(i) ? list_count(i, ALL_KINDS, TRUE) : 0;
    }
    for (i = 0; !on && i < row_count; i++) { // what would be left
        if (rows[i].id >= 0 && (row->id >= 0 ? rows[i].id == row->id : row->kind == ALL_KINDS || rows[i].kind == row->kind)) {
            left -= list_has(page_game, rows[i].id);
        }
    }
    if (left <= 0) {
        return FALSE;
    }
    for (i = 0; i < row_count; i++) {
        if (rows[i].id >= 0 && (row->id >= 0 ? rows[i].id == row->id
                                             : row->kind == ALL_KINDS || rows[i].kind == row->kind)) {
            if (list_items) {
                mpu_item_set(rows[i].id, on);
            } else {
                mpu_mg_set(rows[i].id, on);
            }
        }
    }
    choices.normal = mpu_mg_wheel() == WHEEL_CUSTOM;
    return TRUE;
}

static s32 row_y(s32 i) {
    return ROWS_Y + ROW_STEP * i;
}

static s32 sprite_anim(s32 member) {
    if (member >= AT_STICKS) {
        return menu_anims[ANIM_STICKS];
    }
    return menu_anims[member < AT_PILLS ? member : ANIM_PILLS + (member - AT_PILLS) % 4];
}

static void menu_show(s32 member, s32 shown) {
    if (sprite_anim(member) != -1) {
        sprite_show(menu_group, member, shown);
    }
}

// Whether the row is a minigame's: it has a description, and so a name to choose apart from its switch.
static s32 row_told(s32 at) {
    return !list_items && at != ON_NORMAL && rows[at].id >= 0; // (an item has no book)
}

static s32 row_stick(const Row* row) {
    s32 i;

    for (i = 0; page_game == 1 && row->id >= 0 && i < ARRAY_COUNT(stick_ids); i++) {
        if (sMpuMinigames[row->id].id == stick_ids[i] + 1) { // (Ultimate's MP1 numbers are its debug menu's, one past Trinity's)
            return TRUE;
        }
    }
    return FALSE;
}

// The sticks of the page's rows from top on, each after its row's name.
static void rows_sticks(s32 top) {
    s32 i;

    for (i = 0; menu_anims[ANIM_STICKS] != -1 && i < ROWS; i++) {
        s32 shown = top + i < row_count && row_stick(&rows[top + i]);

        if (shown) {
            const u8* c = (const u8*)(u32)rows[top + i].name;
            s32 x = TEXT_LEFT + STICK_GAP;

            for (; *c != 0; c++) {
                x += D_800A2194_main[*c];
            }
            func_80054904_main(menu_group, AT_STICKS + i, x, row_y(i));
        }
        menu_show(AT_STICKS + i, shown);
    }
}

// All of them a step on, once in STICK_EVERY frames.
static void sticks_turn(void) {
    static s32 frame;
    s32 anim;
    s32 i;

    frame = (frame + 1) % (STICK_TURN * STICK_EVERY);
    anim = menu_anims[ANIM_STICKS + frame / STICK_EVERY];
    for (i = 0; frame % STICK_EVERY == 0 && anim != -1 && menu_anims[ANIM_STICKS] != -1 && i < ROWS; i++) {
        func_80055024_main(menu_group, AT_STICKS + i, anim, 0);
    }
}

// The rows' pills, the bar and the thumb, of the page from its row top on, the row at chosen: its name, or its switch.
// A line of all of a kind and the switch at the top have nothing but the switch.
static void rows_marks(s32 top, s32 at) {
    s32 i;
    s32 j;

    for (i = 0; i < ROWS; i++) {
        s32 chosen = top + i == at && (on_pill || !row_told(at));
        s32 pill = top + i < row_count ? row_on(&rows[top + i]) + (chosen ? 2 : 0) : -1;

        for (j = 0; j < 4; j++) {
            menu_show(AT_PILLS + i * 4 + j, j == pill);
        }
    }
    for (j = 0; j < 4; j++) {
        menu_show(AT_NORMAL + j, !list_items && j == (choices.normal ? 1 : 0) + (at == ON_NORMAL ? 2 : 0));
    }
    if (menu_anims[AT_BAR] != -1) {
        if (at != ON_NORMAL) {
            func_80054904_main(menu_group, AT_BAR, (TEXT_LEFT + BAR_RIGHT) / 2, row_y(at - top));
        }
        menu_show(AT_BAR, at != ON_NORMAL);
    }
    if (menu_anims[AT_THUMB] != -1 && row_count > ROWS) {
        s32 long_y = SCROLL_H * ROWS / row_count;

        HuSprScaleSet(menu_group, AT_THUMB, 1.0f, long_y / 4.0f);
        func_80054904_main(menu_group, AT_THUMB, SCROLL_X,
                           SCROLL_Y + long_y / 2 + (SCROLL_H - long_y) * top / (row_count - ROWS));
        menu_show(AT_TRACK, TRUE);
        menu_show(AT_THUMB, TRUE);
    }
}

static void rows_names(s32 top) {
    s32 i;

    for (i = 0; i < ROWS; i++) {
        text_set(menu_names[i], top + i < row_count ? rows[top + i].name : (s32)(u32) "\x0B");
    }
    rows_sticks(top);
}

// The description of a minigame, as the Mini-Game Room shows it (minigame_room.c's book_show): its picture and "EASY
// SET", its name and its rules, or the last two alone where there is no picture of it yet.
static s16 book = -1;
static s32 book_jumped; // the renderer was told so of its sprites
static void* book_buffers[BOOK_BUFFERS]; // the pictures', in turn: the one on the screen stays whole
static s32 book_next;
static void* book_own; // the picture's own pixels, to be freed with it
static char book_text[512] __attribute__((aligned(8)));

static void** picture_pixels(void) {
    return &func_80055194_main(menu_anims[AT_PICTURE])->unk00->unk00;
}

static void book_make(void) {
    s32 i;

    book = -1;
    book_next = 0;
    book_jumped = FALSE;
    menu_anims[AT_PICTURE] = func_8000B838_main(BOOK_PICTURE_FILE);
    menu_anims[AT_MARKER] = func_8000B838_main(BOOK_MARKER_FILE);
    book_own = *picture_pixels();
    for (i = 0; i < BOOK_BUFFERS; i++) {
        book_buffers[i] = HuMemMemoryAllocPerm(BOOK_PICTURE_BYTES);
    }
}

static void book_free(void) {
    s32 i;

    *picture_pixels() = book_own;
    for (i = 0; i < BOOK_BUFFERS; i++) {
        if (book_buffers[i] != NULL) {
            HuMemMemoryFreePerm(book_buffers[i]);
        }
    }
}

// MP3's message of a minigame's rules, by its index: the room's list (D_80119200_mgmode, not in memory at the setup),
// which is the messages' order but for these.
static s32 book_rules(s32 index) {
    if (index == 0x19) {
        return 0x4429;
    }
    if (index == 0x2B) {
        return 0x4428;
    }
    return index + (index >= 0x1A && index <= 0x27 ? 0x4400 : index >= 0x28 && index <= 0x2A ? 0x4402 : 0x4401);
}

static s32 preview_read(s32 preview, void* buffer) {
    void* image = DataRead(PREVIEWS | preview);
    void* tables = DataRead(PREVIEWS | (preview + 1));
    void* work = HuMemMemoryAllocPerm(0xC00);
    s32 read = image != NULL && tables != NULL && work != NULL;

    if (read) {
        hvqMpsInit1(0xFF);
        hvqMpsDecodeStart1(tables);
        hvqMpsDecode1(image, buffer, 0x80, work);
    }
    if (work != NULL) {
        HuMemMemoryFreePerm(work);
    }
    if (image != NULL) {
        DataClose(image);
    }
    if (tables != NULL) {
        DataClose(tables);
    }
    return read;
}

static void book_fill(const Row* row) {
    void* buffer = book_buffers[book_next];
    s32 easy = row->easy;
    s32 seen;

    if (page_game == GAME_MP3) {
        s32 index = sMpuMinigames[row->id].id - 1; // (the row's id is the list's; MP3's own number from 1)
        s32 preview = *(u16*)((u8*)&D_800A6D44_main[index] + 2);

        seen = buffer != NULL && preview_read(preview & 0x7FF, buffer);
        easy = preview & PREVIEW_EASY;
        func_8005B6BC_main(book, row->name, 0);
        func_8005B43C_main(book, book_rules(index), -1, -1);
    } else {
        const char* name = (const char*)(u32)row->name;
        char* at;

        seen = FALSE; // (no picture of MP1's and MP2's minigames yet: Trinity takes them as they are played)
        at = text_add(book_text, "\x0B\x05\x0F");
        at = text_add(at, name[0] == 0x0B ? name + 1 : name);
        at = text_add(at, "\x16\x19");
        mpu_mg_rules(row->id, seen, at);
        func_8005B43C_main(book, (s32)(u32)book_text, -1, -1);
    }
    if (seen) {
        *picture_pixels() = buffer;
        book_next = (book_next + 1) % BOOK_BUFFERS;
    }
    menu_show(AT_PICTURE, seen);
    menu_show(AT_MARKER, seen && easy);
}

// By the row whose middle is at y. It jumps there: the renderer is not to draw it on the way.
static void book_place(s32 y) {
    s32 top = y - BOOK_GAP - BOOK_H >= BOOK_TOP ? y - BOOK_GAP - BOOK_H : y + BOOK_GAP;
    s16 group = D_800CC69C_main[book].unk_6C;
    s32 i;

    func_8005BA90_main(book, PAGE_X, top + BOOK_H / 2);
    func_80054904_main(menu_group, AT_PICTURE, BOOK_LEFT + BOOK_PICTURE_X, top + BOOK_PICTURE_Y);
    func_80054904_main(menu_group, AT_MARKER, BOOK_LEFT + BOOK_PICTURE_X, top + BOOK_MARKER_Y);
    for (i = 0; i < WINDOW_SPRITES; i++) {
        if (HuSprGrpData[group]->members[i] != NULL) {
            recomp_hud_sprite_nudge(HuSprGrpData[group]->members[i], 0, TRUE);
        }
    }
    recomp_hud_sprite_nudge(HuSprGrpData[menu_group]->members[AT_PICTURE], 0, TRUE);
    recomp_hud_sprite_nudge(HuSprGrpData[menu_group]->members[AT_MARKER], 0, TRUE);
    book_jumped = TRUE;
}

static void book_open(const Row* row, s32 y) {
    book = func_80061188_main(-1, BOOK_LEFT, BOOK_TOP, BOOK_W, BOOK_H, 0);
    if (book == -1) {
        return;
    }
    func_8005BEE0_main(book, 0xFF); // the list is not to show through
    func_8005BE30_main(book, BOOK_PRIORITY);
    book_place(y);
    book_fill(row);
    func_80061388_main(book);
}

static void book_close(void) {
    if (book != -1) {
        menu_show(AT_PICTURE, FALSE);
        menu_show(AT_MARKER, FALSE);
        func_80061A5C_main(book, 0);
        text_close(book);
        book = -1;
    }
}

// The page of a game from its top, the row at chosen: its logo, rows and marks. The logo is large, so only this one's
// is loaded.
static void page_open(s32 game, s32 at) {
    page_game = game;
    rows_make();
    menu_show(AT_LOGO, FALSE);
    if (menu_anims[AT_LOGO] != -1) {
        HuSprKill(menu_anims[AT_LOGO]);
    }
    menu_anims[AT_LOGO] = logo_make(game, PAGE_LOGO_W, PAGE_LOGO_H, PAGE_LOGO_DETAIL);
    sprite_set(menu_group, AT_LOGO, menu_anims[AT_LOGO], PILL_PRIORITY, PAGE_X, PAGE_LOGO_Y, 1.0f / PAGE_LOGO_DETAIL,
               1.0f / PAGE_LOGO_DETAIL);
    menu_show(AT_LOGO, TRUE);
    rows_names(0);
    rows_marks(0, at);
}

// The next game here from page_game, step 1 or -1.
static s32 page_next(s32 step) {
    s32 game = page_game;

    do {
        game = (game - 1 + step + GAMES) % GAMES + 1;
    } while (!game_here(game));
    return game;
}

static void menu_make(void) {
    s32 i;

    for (i = 0; i < ANIM_END; i++) {
        menu_anims[i] = -1;
    }
    menu_title = -1;
    menu_normal = -1;
    for (i = 0; i < ROWS; i++) {
        menu_names[i] = -1;
    }
    box_pictures(&menu_anims[AT_BOX]);
    menu_anims[AT_BAR] = toggle_make(20, 0xF0D0B0FF, 1);
    menu_anims[AT_TRACK] = toggle_make(20, 0xE0CCBCFF, 1);
    menu_anims[AT_THUMB] = toggle_make(20, 0xE08848FF, 1);
    if (games_here() != 1 << (GAME_MP3 - 1)) { // more pages than one
        menu_anims[AT_ARROWS] = toggle_make(6, 0, MENU_DETAIL);
        menu_anims[AT_ARROWS + 1] = toggle_make(6, 1, MENU_DETAIL);
        menu_anims[AT_BADGES] = toggle_make(8, 0, MENU_DETAIL);
        menu_anims[AT_BADGES + 1] = toggle_make(8, 1, MENU_DETAIL);
    }
    for (i = 0; i < 4; i++) {
        menu_anims[ANIM_PILLS + i] = toggle_make(5, i, MENU_DETAIL);
    }
    for (i = 0; game_here(1) && i < STICK_TURN; i++) {
        menu_anims[ANIM_STICKS + i] = toggle_make(7, i, STICK_DETAIL);
    }
    book_make();

    menu_group = HuSprGrpCreate(AT_END, 0);
    if (menu_group == -1) {
        return;
    }
    box_sprites(menu_group, &menu_anims[AT_BOX]);
    sprite_set(menu_group, AT_BAR, menu_anims[AT_BAR], BAR_PRIORITY, 0, 0, (BAR_RIGHT - TEXT_LEFT) / 4.0f, 17 / 4.0f);
    sprite_set(menu_group, AT_TRACK, menu_anims[AT_TRACK], BAR_PRIORITY, SCROLL_X, SCROLL_Y + SCROLL_H / 2, 0.75f,
               SCROLL_H / 4.0f);
    sprite_set(menu_group, AT_THUMB, menu_anims[AT_THUMB], PILL_PRIORITY, SCROLL_X, SCROLL_Y, 1.0f, 1.0f);
    for (i = 0; i < 2; i++) {
        sprite_set(menu_group, AT_ARROWS + i, menu_anims[AT_ARROWS + i], PILL_PRIORITY,
                   PAGE_X + (i == 0 ? -TITLE_ARROW : TITLE_ARROW), TITLE_Y, 1.0f / MENU_DETAIL, 1.0f / MENU_DETAIL);
        sprite_set(menu_group, AT_BADGES + i, menu_anims[AT_BADGES + i], PILL_PRIORITY,
                   PAGE_X + (i == 0 ? -TITLE_BADGE : TITLE_BADGE), TITLE_Y, 1.0f / MENU_DETAIL, 1.0f / MENU_DETAIL);
    }
    for (i = 0; i < ROWS * 4; i++) {
        sprite_set(menu_group, AT_PILLS + i, menu_anims[ANIM_PILLS + i % 4], PILL_PRIORITY, PILL_X, row_y(i / 4),
                   1.0f / MENU_DETAIL, 1.0f / MENU_DETAIL);
    }
    for (i = 0; i < 4; i++) {
        sprite_set(menu_group, AT_NORMAL + i, menu_anims[ANIM_PILLS + i], PILL_PRIORITY, PILL_X, NORMAL_PILL_Y,
                   1.0f / MENU_DETAIL, 1.0f / MENU_DETAIL);
    }
    for (i = 0; i < ROWS; i++) {
        sprite_set(menu_group, AT_STICKS + i, menu_anims[ANIM_STICKS], PILL_PRIORITY, 0, 0, STICK_SCALE / STICK_DETAIL,
                   STICK_SCALE / STICK_DETAIL);
    }
    sprite_set(menu_group, AT_PICTURE, menu_anims[AT_PICTURE], BOOK_PICTURE_PRIORITY, 0, 0, BOOK_PICTURE_SCALE,
               BOOK_PICTURE_SCALE);
    sprite_set(menu_group, AT_MARKER, menu_anims[AT_MARKER], BOOK_MARKER_PRIORITY, 0, 0, 1.0f, 1.0f);
}

// All but the box.
static void menu_marks_hide(void) {
    s32 i;

    for (i = AT_BAR; i < AT_END; i++) {
        menu_show(i, FALSE);
    }
}

static s32 clamped(s32 at, s32 low, s32 high) {
    return at < low ? low : at > high ? high : at;
}

// The list, until B or Start. L or Z goes to the game before's page and R to the next one's. On a minigame's row Left and
// Right go between its name, whose A opens its description, and its switch; they do nothing else.
static void menu_run(void) {
    s32 at = 0;
    s32 top = 0;
    s32 frames = 0;
    s16 held;
    s32 i;

    on_pill = FALSE;
    func_8010B998_msetup();
    menu_make();
    if (menu_group != -1) {
        HuAudFXPlay(SOUND_OPEN);
        caption_show(FALSE);
        pictures_behind(TRUE);
        menu_marks_hide();
        box_move(menu_group, &menu_anims[AT_BOX], 0, BOX_FRAMES);
        menu_title = text_make(PAGE_X, TITLE_Y, TITLE_W, 0x14, 1.0f, LIST_TEXT_PRIORITY);
        text_set(menu_title, list_items ? (s32)(u32) "\x0B\x05\x0F" "Enable\x5F" "Disable Items\x16\x19"
                                        : (s32)(u32) "\x0B\x05\x0F" "Enable\x5F" "Disable Mini\x3DGames\x16\x19");
        menu_normal = text_make(NORMAL_TEXT_X, NORMAL_TEXT_Y, NORMAL_TEXT_W, 0x14, 0.6f, LIST_TEXT_PRIORITY);
        if (menu_normal != -1) {
            func_8005BA90_main(menu_normal, NORMAL_TEXT_X, NORMAL_TEXT_Y); // a new window is kept left of 296
        }
        text_set(menu_normal, list_items ? (s32)(u32) "\x0B" : (s32)(u32) "\x0B" "Apply to Normal Play");
        for (i = 0; i < ROWS; i++) {
            menu_names[i] = text_make(TEXT_LEFT + TEXT_W / 2, row_y(i), TEXT_W, 0x14, 1.0f, LIST_TEXT_PRIORITY);
        }
        for (i = 0; i < 2; i++) {
            menu_show(AT_ARROWS + i, TRUE);
            menu_show(AT_BADGES + i, TRUE);
        }
        page_game = GAME_MP3;
        page_open(page_next(1), 0); // the first one here
        func_8010D684_msetup(D_8011A948_msetup, &held);
    }
    while (menu_group != -1) {
        s32 pad;
        s32 to = at;
        s32 step;
        s32 new_top = top;

        HuPrcVSleep();
        if (book_jumped) {
            recomp_hud_sprite_nudge(NULL, 0, FALSE);
            book_jumped = FALSE;
        }
        sticks_turn();
        pad = func_8010D684_msetup(D_8011A948_msetup, &held);
        if ((pad & PAD_START) || ((pad & PAD_B) && book == -1)) {
            break;
        }
        if (pad & PAD_B) {
            HuAudFXPlay(SOUND_NO);
            book_close();
            continue;
        }
        if (pad & PAD_A) {
            if (row_told(at) && !on_pill) {
                HuAudFXPlay(SOUND_PRESS);
                if (book == -1) {
                    book_open(&rows[at], row_y(at - top));
                } else {
                    book_close();
                }
            } else if (at == ON_NORMAL) {
                HuAudFXPlay(SOUND_PRESS);
                choices.normal ^= 1;
                rows_marks(top, at);
            } else if (row_press(&rows[at])) {
                HuAudFXPlay(SOUND_PRESS);
                rows_marks(top, at);
            } else {
                HuAudFXPlay(SOUND_NO);
            }
            continue;
        }
        if (row_told(at) && (pad & (on_pill ? PAD_LEFT : PAD_RIGHT))) { // the name, or its switch
            HuAudFXPlay(SOUND_MOVE);
            on_pill ^= 1;
            rows_marks(top, at);
            continue;
        }
        if (pad & (PAD_L | PAD_Z | PAD_R)) { // the game before, or the next
            s32 game = page_next(pad & PAD_R ? 1 : -1);

            if (game != page_game) {
                HuAudFXPlay(SOUND_MOVE);
                book_close();
                on_pill = FALSE;
                at = at == ON_NORMAL ? ON_NORMAL : 0;
                top = frames = 0;
                page_open(game, at);
            }
            continue;
        }
        frames = held & (PAD_UP | PAD_DOWN) ? frames + 1 : 0;
        if (frames > REPEAT_AFTER && (frames - REPEAT_AFTER) % REPEAT_EVERY == 0) {
            pad |= held & (PAD_UP | PAD_DOWN);
        }
        step = pad & PAD_UP ? -1 : pad & PAD_DOWN ? 1 : 0;
        if (step != 0) {
            to = at + step;
            if (to < ON_NORMAL || to >= row_count) { // around the ends, but not while held
                to = frames > REPEAT_AFTER ? at : to < ON_NORMAL ? row_count - 1 : ON_NORMAL;
            }
            if (list_items && to == ON_NORMAL) { // (no switch at the top: the items' list has no Normal Play)
                to = frames > REPEAT_AFTER ? at : step < 0 ? row_count - 1 : 0;
            }
        }
        if (to != at) {
            HuAudFXPlay(SOUND_MOVE);
            at = to;
            new_top = clamped(new_top, at - ROWS + 1, at == ON_NORMAL ? 0 : at);
            new_top = clamped(new_top, 0, row_count > ROWS ? row_count - ROWS : 0);
            if (new_top != top) {
                top = new_top;
                rows_names(top);
            }
            rows_marks(top, at);
            if (book != -1 && row_told(at)) { // the description goes along
                book_place(row_y(at - top));
                book_fill(&rows[at]);
            } else {
                book_close();
            }
        }
    }

    if (menu_group != -1) {
        choices_keep();
        HuAudFXPlay(SOUND_CLOSE);
        menu_marks_hide();
        text_close(book);
        book = -1;
        text_close(menu_title);
        text_close(menu_normal);
        for (i = 0; i < ROWS; i++) {
            text_close(menu_names[i]);
        }
        box_move(menu_group, &menu_anims[AT_BOX], BOX_FRAMES, 0);
        HuSprGrpKill(menu_group);
        pictures_behind(FALSE);
        caption_show(TRUE);
    }
    book_free();
    for (i = 0; i < ANIM_END; i++) {
        if (menu_anims[i] != -1) {
            HuSprKill(menu_anims[i]);
        }
    }
}

static void star_turn(s16 star, f32 from, f32 to, f32 step) {
    f32 y;

    for (y = from; step > 0 ? y < to : y > to; y += step) {
        Hu3DModelRotSet(star, 0.0f, y, 0.0f);
        HuPrcVSleep();
    }
}

// A game's button pressed: its minigames left out, or back; the last one stays.
static s32 game_press(s32 game) {
    s32 here = games_here();
    s32 on = (choices.games & here) ^ 1 << (game - 1);

    if (on == 0) {
        return FALSE;
    }
    choices.games = on | (ALL_GAMES & ~here); // one not here is on when it comes back
    choices.normal = FALSE; // the games' buttons again, where it was the list (Custom)
    choices_keep();
    return TRUE;
}

// The option's star: MP3's own screen (func_801138F8_msetup, which the duel's option and others keep), with the buttons.
static s32 option_star(UnkStarLift* arg0, s32 file, s32* texts) {
    Array2D models;
    omObjData* arrows;
    s16 star;
    s16 icon;
    s16 anim;
    s16 held;
    s32 side = 0;
    s32 said = -1;
    s32 focus = ON_STAR;
    s32 i;

    func_8010B998_msetup();
    arg0->unk4 = side;
    choices_read();
    button_group = -1;
    button_anims[0] = button_anims[1] = button_anims[2] = -1;
    button_texts[0] = button_texts[1] = -1;
    off_texts[0] = off_texts[1] = -1;
    button_count = 0;

    func_8010E4BC_msetup(&models, 2, 0);
    star = models[0][12];
    icon = models[1][12];
    anim = HmfAnimRead(*(HmfData**)(*(u8**)0x800D03F8 + star * 0xC0 + 0x64), file, D_8011A6D8_msetup);
    icon_find(anim);
    icon_grey(!normal_draws_all());
    func_8001C448_main(star);
    func_80032FC0_main(anim, 1, 1);
    func_8010E4D8_msetup(&models, 2);
    func_80032FF8_main(anim, side);
    arrows = func_8010DE38_msetup(0x60, 0xE0, 0x48);
    for (i = 0; i < 2; i++) { // its two pictures, each in a slot of its own, and what they were made from
        s16 slot = arrows == NULL ? -1 : arrows->model[i];

        arrow_anims[i] = arrows == NULL ? -1 : arrows->model[2 + i];
        if (slot != -1) {
            HuSprScaleSet(*(s16*)(*(u8**)0x800CD1DC + slot * 0x24 + 4), 0, ARROW_SCALE, ARROW_SCALE);
        }
    }
    func_8010B82C_msetup(texts[0]);
    func_8010B858_msetup();

    HuAudFXPlay(0x2D9);
    func_8010E8C8_msetup(&models, 2, 0xF, 720.0f, 565.0f, 0.1f, 1.52f, 1);
    arrows->work[0] = 1;
    arrows->work[1] = 0x24;
    func_8001C258_main(icon, 4, 4);
    star_turn(star, 0.0f, 180.0f, 25.714286f);
    Hu3DModelRotSet(star, 0.0f, 180.0f, 0.0f);
    buttons_show(side);
    func_8010D684_msetup(D_8011A948_msetup, &held);

    while (1) {
        s32 pad;
        s32 dir;

        if (said != side) {
            func_8010B82C_msetup(texts[1 + side]);
            said = side;
        }
        pad = func_8010D684_msetup(D_8011A948_msetup, &held);

        if ((focus == ON_STAR && (pad & PAD_A)) || (pad & PAD_START)) { // Start from the buttons too
            HuAudFXPlay(SOUND_PRESS);
            if (side == 1) { // EASY: the party plays by the list (D12)
                choices.normal = TRUE;
                choices_keep();
            }
            arg0->unk4 = 0; // MP3's own Easy Play would keep its list's MP3 ones alone: Board Changes says
            break;
        }
        if (focus == ON_STAR && (pad & PAD_B)) {
            HuAudFXPlay(4);
            arg0->unk4 = -1;
            break;
        }
        // On MP3's screen Up and Down turn the star too; here they are the buttons', where there are any.
        dir = pad & PAD_RIGHT ? 1 : pad & PAD_LEFT ? -1 : 0;
        if (button_count == 0 && dir == 0) {
            dir = pad & PAD_UP ? 1 : pad & PAD_DOWN ? -1 : 0;
        }
        if (focus != ON_STAR && (dir != 0 || (pad & PAD_B))) {
            HuAudFXPlay(SOUND_MOVE);
            focus = ON_STAR;
            buttons_focus(focus);
            said = -1;
        } else if (dir != 0) {
            HuAudFXPlay(SOUND_MOVE);
            buttons_hide();
            side ^= 1;
            arrows->work[0] = dir > 0 ? 4 : 3;
            star_turn(star, 180.0f, 180.0f + dir * 180.0f, dir * 45.0f);
            func_80032FF8_main(anim, side);
            icon_grey(side == 0 && !normal_draws_all());
            star_turn(star, 0.0f, dir * 180.0f, dir * 45.0f);
            Hu3DModelRotSet(star, 0.0f, dir * 180.0f, 0.0f);
            buttons_show(side);
        } else if (button_count != 0 && button_games[0] == 0 && (pad & (PAD_UP | PAD_DOWN))) { // the list, at once
            buttons_hide();
            menu_run();
            buttons_show(side);
            said = -1; // the list took the caption
            func_8010D684_msetup(D_8011A948_msetup, &held);
        } else if (button_count != 0 && (pad & (PAD_UP | PAD_DOWN))) {
            HuAudFXPlay(SOUND_MOVE);
            if (pad & PAD_DOWN) { // from the star to the top one, past the last to the star
                focus = focus + 1 >= button_count ? ON_STAR : focus + 1;
            } else {
                focus = focus == ON_STAR ? button_count - 1 : focus - 1;
            }
            buttons_focus(focus);
            if (focus == ON_STAR) {
                said = -1;
            } else {
                button_say(focus, FALSE);
            }
        } else if (focus != ON_STAR && (pad & PAD_A)) {
            if (game_press(button_games[focus])) {
                HuAudFXPlay(SOUND_PRESS);
                button_draw(focus, focus);
                icon_grey(!normal_draws_all());
                off_text_show(list_leaves_out());
                button_say(focus, FALSE);
            } else {
                HuAudFXPlay(SOUND_NO);
                button_say(focus, TRUE);
            }
        }
        HuPrcVSleep();
    }

    buttons_hide();
    arrows->work[0] = 2;
    arrows->work[1] = 0x11;
    star_turn(star, 180.0f, 360.0f, 25.714286f);
    Hu3DModelRotSet(star, 0.0f, 0.0f, 0.0f);
    func_8001C258_main(icon, 4, 0);
    HuAudFXPlay(0x2DA);
    func_8010E8C8_msetup(&models, 2, 7, 360.0f, 400.0f, 1.52f, 0.1f, 1);
    func_8010DDD8_msetup(arrows);
    if (anim >= 0) {
        func_80033430_main(anim);
    }
    func_8001ACDC_main(star);
    func_8001ACDC_main(icon);
    return 0;
}

// The Item Pool's Custom list, from Board Changes' Items tab (mpu_option_page.c): the minigames' list, of items.
void mpu_items_list_run(void) {
    list_items = TRUE;
    list_read();
    menu_run();
    list_items = FALSE;
}

RECOMP_PATCH s16 func_80113E88_msetup(UnkStarLift* arg0) {
    if (D_8011A938_msetup == 1) {
        return func_801138F8_msetup(arg0, 0x00140050, D_80119E7C_msetup, 0);
    }
    return option_star(arg0, 0x00140050, D_80119E88_msetup);
}
