// Board Changes inside Mario Party 3's party setup (its msetup overlay, 0x78): a page after Bonus, a tab for each group of
// options, the mouse menu's six (D7: Minigames, Items, Spaces, MP1 Boards, MP2 Boards, MP3 Boards), three shown at a
// time, a row for each option. A row turned on or off alone has Trinity's ON or OFF switch, which A, left or right turn;
// a row of other choices has its choice between arrows, which left and right (or A) turn. L or Z and R go between the
// tabs, OK or Start go on to MP3's "Are these settings OK?" and B back to Bonus. Only when the setup is the title's
// Party (in game)'s (mpu_page_open); MP3's own, from its menus, is left as it is.
//
// Which tabs and rows there are, their names and choices and what a row does, and turning a value, are the game's
// natives' (src/game/mpu_option_pages.cpp), so that the mouse menu's Board Changes and this page name the same options
// alike and set the same values. This file draws and reads the pad.
//
// From Mario Party Trinity's mp3-patches/party_options.c (GPL-3.0, github.com/n64hub/mario-party-trinity-recomp), by its
// authors: the box, the tabs, the bar over the row chosen, the line at the bottom, the pad's repeat and Bonus's step.
// What changed: a row may be a choice among several (Trinity's are on or off), a row's window holds its name and its choice
// both (MP3 has too few text windows for two a row), the rows scroll past the sixth, and they come from the natives.

#include "patches.h"
#include "mpu_setup_box.h"

extern s16 D_8011A882_msetup; // the setup's mode: its step sets it and waits for 0
extern s16 D_8011A886_msetup; // the mode's answer: 0 its first, negative B
extern u8 D_8011AA43_msetup;  // Bonus, given (1) or not
extern s16 D_8011A948_msetup; // the pad setting up the party

// src/game/mpu_option_pages.cpp's.
s32 mpu_page_open(void);
s32 mpu_page_tabs(s32* out, s32 most);
s32 mpu_page_tab_name(s32 group, char* out, s32 size);
s32 mpu_page_rows(s32 group, s32* out, s32 most);
s32 mpu_page_text(s32 id, s32 what, char* out, s32 size);
s32 mpu_page_step(s32 id, s32 step);
s32 mpu_page_toggle(s32 id); // 1 on, 0 off, -1 not a row turned on or off alone
s32 mpu_page_has_list(s32 id); // 1: A opens a list (the Item Pool's Custom items)
void mpu_items_list_run(void);      // mpu_minigame_toggles.c: that list
#define TEXT_NAME 0
#define TEXT_VALUE 1
#define TEXT_DOES 2
#define TEXT_SHORT 3

#define GREEN_OK "\x0B\x05\x0FOK\x16\x19"
#define GREEN_TITLE "\x0B\x05\x0F" "Board Changes\x16\x19"

#define MODE_BONUS 7
#define TABS_MOST 16    // a group with more rows than the page is several tabs (mpu_option_pages.cpp)
#define TAB_SLOTS 3     // the tabs shown at once, the open one among them (D7: Trinity's three)
#define ROWS_MOST 16    // a tab's
#define ROWS 6          // on the page at once; more scroll
#define ROW_OK ROWS     // under them, on every tab
#define TITLE_Y 37
#define TITLE_SCALE 1.2f
#define TAB_Y 58
#define TAB_W 62
#define TAB_STEP 67
#define TAB_SCALE 0.9f
#define BADGE_AWAY 113  // an L or R from the middle
#define ROWS_Y 80       // the first row's middle
#define ROW_STEP 17
#define TEXT_LEFT 30
#define TEXT_W 260
#define TEXT_H 0x14
#define TEXT_IN 6       // the letters from their window's side
#define VALUE_MIDDLE 226 // the choices' column, its middle
#define ARROW_AWAY 6    // an arrow from its choice's ends
#define PILL_X 268      // an ON or OFF switch's middle (Trinity's)
#define NAME_FITS (PILL_X - 22 - TEXT_LEFT - TEXT_IN) // a name's width before the switch (its half, 18, and a gap)
#define BAR_LEFT 30
#define BAR_RIGHT 290
#define LINE_Y 194
#define LINE_W 248
#define DOES_Y 206
#define DOES_W 248
#define DOES_SCALE 0.9f
#define TEXT_BLUE 1     // its place among a text's colours
#define DETAIL 3        // a picture's pixels to one of the game's
#define REPEAT_AFTER 18
#define REPEAT_EVERY 6
#define TEXT_MOST 96    // a text's bytes

enum { // the group's sprites, after the box's
    AT_BAR = BOX_PIECES,
    AT_LINE,
    AT_BADGES,
    AT_TABS = AT_BADGES + 2,
    AT_ARROWS = AT_TABS + TAB_SLOTS, // the row chosen's
    AT_PILLS = AT_ARROWS + 2,        // each row's ON or OFF, for a row turned on or off alone
    AT_END = AT_PILLS + ROWS
};
enum { // their pictures, the box's first
    ANIM_BAR = BOX_PIECES,
    ANIM_LINE,
    ANIM_BADGES,
    ANIM_TABS = ANIM_BADGES + 2, // and the open one's
    ANIM_ARROWS = ANIM_TABS + 2,
    ANIM_PILLS = ANIM_ARROWS + 2, // OFF, ON, and those two on the row chosen
    ANIM_END = ANIM_PILLS + 4
};

static s16 page_group;
static s16 page_anims[ANIM_END];
static s16 title_text;
static s16 tab_texts[TABS_MOST];
static s16 row_texts[ROWS + 1]; // OK's too
static s16 does_text;
static s32 tab_groups[TABS_MOST];
static s32 tab_count;
static s32 tab; // the one open
static s32 first_tab; // the one in the first slot
static s32 row_ids[ROWS_MOST];
static s32 row_count;
static s32 top; // the tab's row shown first
static char text_buf[ROWS + 3][TEXT_MOST];
static char tab_buf[TABS_MOST][TEXT_MOST]; // its own: MP3's windows keep the text's address, not a copy

static s32 row_y(s32 row) {
    return ROWS_Y + ROW_STEP * row;
}

static s32 text_width(const char* text) {
    s32 width = 0;

    for (; *text != 0; text++) {
        width += (u8)*text < 0x20 ? 0 : D_800A2194_main[(u8)*text];
    }
    return width;
}

// A text with its middle at x: its letters start at its window's left side.
static s16 text_centred(s32 x, s32 y, const char* text, f32 scale) {
    s16 window = text_make(x, y, text_width(text) + TEXT_IN * 2, TEXT_H, scale, LIST_TEXT_PRIORITY);

    text_set(window, (s32)(u32)text);
    return window;
}

static void text_alpha(s16 window, s32 alpha) {
    if (window != -1) {
        func_80055458_main(D_800CC69C_main[window].unk_6C, WINDOW_TEXT, alpha);
    }
}

static void picture_set(s32 member, s32 anim) {
    if (page_anims[anim] != -1) {
        func_80055024_main(page_group, member, page_anims[anim], 0);
    }
}

// A row's window: its name, then spaces up to where its choice is centred in the choices' column, then the choice.
// Where its choice starts and how wide it is, for the arrows.
static void row_fill(s32 row, s32 with_value, s32* value_x, s32* value_w) {
    char* out = text_buf[row];
    char value[TEXT_MOST];
    s32 id = row_ids[top + row];
    s32 n = mpu_page_text(id, TEXT_NAME, out, TEXT_MOST);
    s32 space = D_800A2194_main[' '] > 0 ? D_800A2194_main[' '] : 4;
    s32 w, x;
    const char* v;

    if (!with_value) { // its name alone: its choice is a switch (Trinity's ON or OFF), which it stops short of
        if (text_width(out) > NAME_FITS) { // its shorter name, then cut at the last word that fits, with "..."
            n = mpu_page_text(id, TEXT_SHORT, out, TEXT_MOST);
            if (text_width(out) > NAME_FITS) {
                s32 dots = D_800A2194_main[0x85] * 3;
                s32 width = 0;
                s32 cut = 1;
                s32 k;
                for (k = 1; k < n && width + D_800A2194_main[(u8)out[k]] + dots <= NAME_FITS; k++) {
                    width += (u8)out[k] < 0x20 ? 0 : D_800A2194_main[(u8)out[k]];
                    if (out[k] == ' ') cut = k;
                }
                n = cut > 1 ? cut : k;
                out[n++] = '\x85';
                out[n++] = '\x85';
                out[n++] = '\x85';
                out[n] = 0;
            }
        }
        text_set(row_texts[row], (s32)(u32)out);
        *value_x = 0;
        *value_w = 0;
        return;
    }
    mpu_page_text(id, TEXT_VALUE, value, TEXT_MOST);
    v = value[0] == 0x0B ? value + 1 : value;
    w = text_width(v);
    x = TEXT_LEFT + TEXT_IN + text_width(out);
    while (x + space <= VALUE_MIDDLE - w / 2 && n < TEXT_MOST - 2) {
        out[n++] = ' ';
        x += space;
    }
    for (; *(const volatile char*)v != 0 && n < TEXT_MOST - 1; v++) {
        out[n++] = *(const volatile char*)v;
    }
    out[n] = 0;
    text_set(row_texts[row], (s32)(u32)out);
    *value_x = x;
    *value_w = w;
}

// The line at the bottom's letters, from `from` on after the n already in `does`, as far as its window shows them
// whole: past its width MP3 draws its "more" arrow over the last letter. A sentence too long ends at the last word that
// fits, with "...". The bytes in `does` then.
#define DOES_FITS (DOES_W - TEXT_IN * 2 - 14) // the arrow's room kept
static s32 does_fit(char* does, s32 n, const volatile char* from) {
    s32 start = n;
    s32 width = 0;
    s32 dots = D_800A2194_main[0x85] * 3;
    s32 word_end = -1; // n after the last whole word that leaves room for the dots
    const volatile char* f;
    s32 all = 0;

    for (f = from; *f != 0; f++) {
        all += (u8)*f < 0x20 ? 0 : D_800A2194_main[(u8)*f];
    }
    for (; *from != 0 && n < TEXT_MOST - 6; from++) {
        u8 c = (u8)*from;
        s32 w = c < 0x20 ? 0 : D_800A2194_main[c];

        if (all <= DOES_FITS) {
            does[n++] = c;
            continue;
        }
        if (c == ' ' && width + dots <= DOES_FITS) {
            word_end = n;
        }
        if (width + w + dots > DOES_FITS) {
            break;
        }
        does[n++] = c;
        width += w;
    }
    if (all > DOES_FITS) {
        n = word_end > start ? word_end : n;
        does[n++] = '\x85';
        does[n++] = '\x85';
        does[n++] = '\x85';
    }
    return n;
}

// The rows shown, the bar over the row chosen with its arrows, and the line at the bottom.
static void rows_show(s32 row) {
    s32 i;
    s32 value_x = 0;
    s32 value_w = 0;
    s32 shown_arrows = FALSE;

    for (i = 0; i < ROWS; i++) {
        s32 toggle = top + i < row_count ? mpu_page_toggle(row_ids[top + i]) : -1;

        if (top + i < row_count) {
            s32 x, w;

            row_fill(i, toggle < 0, &x, &w);
            if (i == row && toggle < 0) {
                value_x = x;
                value_w = w;
                shown_arrows = TRUE;
            }
        } else {
            text_set(row_texts[i], (s32)(u32) "\x0B");
        }
        if (page_anims[ANIM_PILLS] != -1) {
            if (toggle >= 0) {
                picture_set(AT_PILLS + i, ANIM_PILLS + toggle + (i == row ? 2 : 0));
            }
            sprite_show(page_group, AT_PILLS + i, toggle >= 0);
        }
    }
    if (page_anims[ANIM_BAR] != -1) {
        func_80054904_main(page_group, AT_BAR, (BAR_LEFT + BAR_RIGHT) / 2, row_y(row));
    }
    for (i = 0; i < 2; i++) {
        if (page_anims[ANIM_ARROWS + i] != -1) {
            func_80054904_main(page_group, AT_ARROWS + i, i == 0 ? value_x - ARROW_AWAY - 2 : value_x + value_w + ARROW_AWAY + 2,
                               row_y(row));
            sprite_show(page_group, AT_ARROWS + i, shown_arrows);
        }
    }
    if (row == ROW_OK) {
        text_set(does_text, (s32)(u32) "\x0B\x02\x0FPlay with these options\x85\x16\x19");
    } else {
        char* does = text_buf[ROWS + 1];
        char* said = text_buf[ROWS + 2]; // (what the native wrote, copied after the colour: no copy onto itself, which
        const volatile char* from;       // clang makes a memmove of, and these patches have none)
        s32 n = 3;

        does[0] = '\x0B';
        does[1] = '\x02';
        does[2] = '\x0F';
        mpu_page_text(row_ids[top + row], TEXT_DOES, said, TEXT_MOST - 6);
        from = said[0] == 0x0B ? said + 1 : said; // (its own start goes: the colour is ahead of it)
        n = does_fit(does, n, from);
        does[n++] = '\x16';
        does[n++] = '\x19';
        does[n] = 0;
        text_set(does_text, (s32)(u32)does);
    }
}

static s32 tab_slots(void);
static s32 tab_x(s32 i);

static void tab_open(s32 to) {
    s32 i;

    tab = to;
    top = 0;
    row_count = mpu_page_rows(tab_groups[tab], row_ids, ROWS_MOST);
    // The slots show the open tab and those beside it, moved along at the ends as L and R go past them.
    if (tab < first_tab) {
        first_tab = tab;
    } else if (tab >= first_tab + tab_slots()) {
        first_tab = tab - tab_slots() + 1;
    }
    for (i = 0; i < tab_slots(); i++) {
        char* name = tab_buf[i];
        s32 t = first_tab + i;

        picture_set(AT_TABS + i, ANIM_TABS + (t == tab));
        mpu_page_tab_name(tab_groups[t], name, TEXT_MOST);
        // A window as wide as its name, made again for it: a name wider than the last window's ("MP1 Boards") had
        // MP3's "more" arrow over its end.
        text_close(tab_texts[i]);
        tab_texts[i] = text_centred(tab_x(i), TAB_Y, name, TAB_SCALE);
        text_alpha(tab_texts[i], t == tab ? 0xFF : 0xA0);
    }
    rows_show(row_count > 0 ? 0 : ROW_OK);
}

// How many tab slots are shown: every tab, up to TAB_SLOTS.
static s32 tab_slots(void) {
    return tab_count < TAB_SLOTS ? tab_count : TAB_SLOTS;
}

static s32 tab_x(s32 i) {
    return PAGE_X + (i * 2 - tab_slots() + 1) * TAB_STEP / 2;
}

static void page_make(void) {
    s32 i;

    for (i = 0; i < ANIM_END; i++) {
        page_anims[i] = -1;
    }
    box_pictures(page_anims);
    page_anims[ANIM_BAR] = picture_make(PICTURE_PLAIN, 0xF0D0B0FF, 1);
    page_anims[ANIM_LINE] = picture_make(PICTURE_PLAIN, 0xE0CCBCFF, 1);
    for (i = 0; i < 2; i++) {
        page_anims[ANIM_BADGES + i] = picture_make(PICTURE_BADGE, i, DETAIL);
        page_anims[ANIM_TABS + i] = picture_make(PICTURE_TAB, TAB_W << 8 | i, DETAIL);
        page_anims[ANIM_ARROWS + i] = picture_make(PICTURE_ARROW, i, DETAIL);
    }
    for (i = 0; i < 4; i++) { // OFF, ON, OFF chosen, ON chosen
        page_anims[ANIM_PILLS + i] = picture_make(PICTURE_PILL, (i & 1) | (i & 2), DETAIL);
    }

    page_group = HuSprGrpCreate(AT_END, 0);
    if (page_group == -1) {
        return;
    }
    box_sprites(page_group, page_anims);
    sprite_set(page_group, AT_BAR, page_anims[ANIM_BAR], BAR_PRIORITY, 0, 0, (BAR_RIGHT - BAR_LEFT) / 4.0f,
               ROW_STEP / 4.0f);
    sprite_set(page_group, AT_LINE, page_anims[ANIM_LINE], BAR_PRIORITY, PAGE_X, LINE_Y, LINE_W / 4.0f, 0.25f);
    for (i = 0; i < 2; i++) {
        sprite_set(page_group, AT_BADGES + i, page_anims[ANIM_BADGES + i], PILL_PRIORITY,
                   PAGE_X + (i == 0 ? -BADGE_AWAY : BADGE_AWAY), TAB_Y, 1.0f / DETAIL, 1.0f / DETAIL);
        sprite_set(page_group, AT_ARROWS + i, page_anims[ANIM_ARROWS + i], PILL_PRIORITY, 0, row_y(0), 1.0f / DETAIL,
                   1.0f / DETAIL);
    }
    for (i = 0; i < TAB_SLOTS; i++) {
        sprite_set(page_group, AT_TABS + i, page_anims[ANIM_TABS], PILL_PRIORITY, tab_x(i), TAB_Y, 1.0f / DETAIL,
                   1.0f / DETAIL);
    }
    for (i = 0; i < ROWS; i++) {
        sprite_set(page_group, AT_PILLS + i, page_anims[ANIM_PILLS], PILL_PRIORITY, PILL_X, row_y(i), 1.0f / DETAIL,
                   1.0f / DETAIL);
    }
}

// Whether a member of the group is shown with the page: the badges only with more than one tab, a tab only if there
// is one there.
static s32 member_shown(s32 member) {
    if (member >= AT_PILLS) return FALSE; // each row's shows with its row (rows_show)
    if (member >= AT_ARROWS) return page_anims[ANIM_ARROWS] != -1;
    if (member >= AT_TABS) return page_anims[ANIM_TABS] != -1 && member - AT_TABS < tab_slots();
    if (member >= AT_BADGES) return page_anims[ANIM_BADGES] != -1 && tab_count > 1;
    return page_anims[ANIM_BAR + member - AT_BAR] != -1;
}

static void marks_show(s32 shown) {
    s32 i;

    for (i = AT_BAR; i < AT_END; i++) {
        if (shown ? member_shown(i) : page_anims[i >= AT_PILLS ? ANIM_PILLS : i >= AT_ARROWS ? ANIM_ARROWS : i >= AT_TABS ? ANIM_TABS : i >= AT_BADGES ? ANIM_BADGES : ANIM_BAR + i - AT_BAR] != -1) {
            sprite_show(page_group, i, shown);
        }
    }
}

static void texts_make(void) {
    s32 i;

    title_text = text_centred(PAGE_X, TITLE_Y, GREEN_TITLE, TITLE_SCALE);
    for (i = 0; i < tab_slots(); i++) {
        tab_texts[i] = -1; // made for its name (tab_open)
    }
    for (i = 0; i <= ROWS; i++) {
        row_texts[i] = text_make(TEXT_LEFT + TEXT_W / 2, row_y(i), TEXT_W, TEXT_H, 1.0f, LIST_TEXT_PRIORITY);
    }
    text_set(row_texts[ROW_OK], (s32)(u32)GREEN_OK);
    does_text = text_make(PAGE_X - DOES_W * (1.0f - DOES_SCALE) / 2, DOES_Y, DOES_W, TEXT_H, DOES_SCALE,
                          LIST_TEXT_PRIORITY);
    if (does_text != -1) { // MP3's blue is too dark to read here: a lighter one, in this window's own palette alone
        func_8005C060_main(does_text, TEXT_BLUE, 0x60, 0xC0, 0xFF);
    }
}

static void texts_close(void) {
    s32 i;

    text_close(title_text);
    for (i = 0; i < tab_slots(); i++) {
        text_close(tab_texts[i]);
    }
    for (i = 0; i <= ROWS; i++) {
        text_close(row_texts[i]);
    }
    text_close(does_text);
}

// A row's list (the Item Pool's Custom items) over the page: the page goes back into Tumble's caption, the list grows
// out of it as it does from the Mini-Game option's star, and the page comes back as it was when the list is left.
static void list_from_page(void) {
    s32 i;

    marks_show(FALSE);
    texts_close();
    box_move(page_group, page_anims, BOX_FRAMES, 0);
    for (i = 0; i < BOX_PIECES; i++) {
        if (page_anims[i] != -1) {
            sprite_show(page_group, i, FALSE);
        }
    }
    pictures_behind(FALSE);
    caption_show(TRUE);
    mpu_items_list_run();
    caption_show(FALSE);
    pictures_behind(TRUE);
    for (i = 0; i < BOX_PIECES; i++) {
        if (page_anims[i] != -1) {
            sprite_show(page_group, i, TRUE);
        }
    }
    box_move(page_group, page_anims, 0, BOX_FRAMES);
    texts_make();
    marks_show(TRUE);
    tab_open(tab);
}

// The page until it is left: 0 on OK or Start, -1 on B. Not opened (0) for MP3's own setup, or with no tab.
static s32 page_run(void) {
    s32 answer = 0;
    s32 frames = 0;
    s32 row = 0; // on the page, 0 to ROWS - 1, or ROW_OK
    s16 held;
    s32 i;

    if (!mpu_page_open()) {
        return 0;
    }
    tab_count = mpu_page_tabs(tab_groups, TABS_MOST);
    if (tab_count <= 0) {
        return 0;
    }
    func_8010B998_msetup();
    page_make();
    if (page_group != -1) {
        HuAudFXPlay(SOUND_OPEN);
        caption_show(FALSE);
        pictures_behind(TRUE);
        marks_show(FALSE);
        box_move(page_group, page_anims, 0, BOX_FRAMES);
        texts_make();
        marks_show(TRUE);
        first_tab = 0;
        tab_open(0);
        row = row_count > 0 ? 0 : ROW_OK;
        func_8010D684_msetup(D_8011A948_msetup, &held);
    }
    while (page_group != -1) {
        s32 pad;
        s32 step;
        s32 shown = row_count - top < ROWS ? row_count - top : ROWS;

        HuPrcVSleep();
        pad = func_8010D684_msetup(D_8011A948_msetup, &held);
        if ((pad & PAD_START) || ((pad & PAD_A) && row == ROW_OK)) {
            HuAudFXPlay(SOUND_PRESS);
            break;
        }
        if (pad & PAD_B) {
            HuAudFXPlay(SOUND_NO);
            answer = -1;
            break;
        }
        frames = held & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT) ? frames + 1 : 0;
        if (frames > REPEAT_AFTER && (frames - REPEAT_AFTER) % REPEAT_EVERY == 0) {
            pad |= held & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT);
        }
        if ((pad & PAD_A) && row != ROW_OK && mpu_page_has_list(row_ids[top + row])) { // its list (Fase 3: the items')
            HuAudFXPlay(SOUND_PRESS);
            list_from_page();
            rows_show(row);
            func_8010D684_msetup(D_8011A948_msetup, &held);
            continue;
        }
        if ((pad & (PAD_A | PAD_LEFT | PAD_RIGHT)) && row != ROW_OK) { // the row's choice, the one before or after
            HuAudFXPlay(SOUND_MOVE);
            mpu_page_step(row_ids[top + row], pad & PAD_LEFT ? -1 : 1);
            rows_show(row);
            continue;
        }
        if ((pad & (PAD_L | PAD_Z | PAD_R)) && tab_count > 1) { // the tab before, or the next
            HuAudFXPlay(SOUND_MOVE);
            frames = 0;
            tab_open((tab + (pad & PAD_R ? 1 : tab_count - 1)) % tab_count);
            row = row_count > 0 ? 0 : ROW_OK;
            continue;
        }
        step = pad & PAD_UP ? -1 : pad & PAD_DOWN ? 1 : 0;
        if (step != 0) { // through the tab's rows, scrolling past the page's ends, then OK, around
            HuAudFXPlay(SOUND_MOVE);
            if (row == ROW_OK) {
                if (step < 0 && row_count > 0) { // up from OK: the tab's last row
                    top = row_count > ROWS ? row_count - ROWS : 0;
                    row = row_count - top - 1;
                } else if (step > 0 && row_count > 0) { // down from OK: the first
                    top = 0;
                    row = 0;
                }
            } else if (step > 0) {
                if (row + 1 < shown) row++;
                else if (top + shown < row_count) top++;
                else row = ROW_OK;
            } else {
                if (row > 0) row--;
                else if (top > 0) top--;
                else row = ROW_OK;
            }
            rows_show(row);
        }
    }

    if (page_group != -1) {
        HuAudFXPlay(SOUND_CLOSE);
        marks_show(FALSE);
        texts_close();
        box_move(page_group, page_anims, BOX_FRAMES, 0);
        HuSprGrpKill(page_group);
        pictures_behind(FALSE);
        caption_show(TRUE);
    }
    for (i = 0; i < ANIM_END; i++) {
        if (page_anims[i] != -1) {
            HuSprKill(page_anims[i]);
        }
    }
    return answer;
}

// Bonus's step, as MP3's (its mode, then its answer in D_8011AA43), then the page; B on it asks Bonus again. The next
// step's index, the one before on B. (Trinity's, word for word.)
RECOMP_PATCH s16 func_80107E48_msetup(s16 step) {
    while (1) {
        D_8011A882_msetup = MODE_BONUS;
        while (D_8011A882_msetup != 0) {
            HuPrcVSleep();
        }
        D_8011AA43_msetup = D_8011A886_msetup == 0 ? 1 : 0;
        if (D_8011A886_msetup < 0) {
            return step - 1;
        }
        if (page_run() >= 0) {
            return step + 1;
        }
        D_8011A886_msetup = -1; // Bonus comes back as from the step after it
    }
}
