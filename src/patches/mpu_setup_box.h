#ifndef MPU_SETUP_BOX_H
#define MPU_SETUP_BOX_H

// A page of MP3's party setup drawn in the box that Tumble's caption grows into (mpu_setup_box.c). From Mario Party
// Trinity's mp3-patches/setup_box.h (GPL-3.0, github.com/n64hub/mario-party-trinity-recomp), adapted to Ultimate:
// the pictures are src/game/mpu_pictures.cpp's (mpu_picture), the natives' addresses are this project's syms.ld.

#include "game/window.h"
#include "game/sprite.h"
#include "game/audio.h"
#include "game/data.h"

// src/game/mpu_pictures.cpp's: a picture as an MP3 sprite file at dst, its size (dst NULL: the size alone; 0: none).
s32 mpu_picture(s32 kind, void* dst, s32 look, s32 detail);
// The engine's (lib/mario-party-engine/src/hud.cpp): a sprite that jumped is drawn where it is, with no frames in
// between; NULL forgets them all.
void recomp_hud_sprite_nudge(void* sprite, s32 quarters, s32 jumped);

void* HuMemMemoryAllocTemp(u32 size);
void* HuMemMemoryAllocPerm(u32 size);
void HuMemMemoryFreeTemp(void* ptr);
void HuMemMemoryFreePerm(void* ptr);
void HuPrcVSleep(void);
s16 func_80055810_main(void*);                // a sprite file in memory as a picture
void func_8010B998_msetup();                  // Tumble's text put away
s32 func_8010D684_msetup(s16 pad, s16* held); // the buttons pressed
extern u8 D_800A2194_main[];                  // each letter's width
extern s16 D_8011A890_msetup;                 // Tumble's caption

#define PAD_A 0x8000
#define PAD_B 0x4000
#define PAD_Z 0x2000
#define PAD_START 0x1000
#define PAD_UP 0x0800
#define PAD_DOWN 0x0400
#define PAD_LEFT 0x0200
#define PAD_RIGHT 0x0100
#define PAD_L 0x0020
#define PAD_R 0x0010

#define SOUND_MOVE 1
#define SOUND_PRESS 2
#define SOUND_NO 4
#define SOUND_OPEN 0x11D
#define SOUND_CLOSE 0x137

#define SPRITE_HIDDEN 0x8000
#define WINDOW_SPRITES 22
#define WINDOW_TEXT 1 // the sprite the text is

// mpu_picture's kinds (Trinity's numbers, for the pieces that came from it).
#define PICTURE_PILL 5   // Trinity's ON or OFF switch: look's bit 0 on, bit 1 the row chosen, bit 2 greyed out
#define PICTURE_ARROW 6  // ◀ (look 0) or ▶ (look 1): the selector's
#define PICTURE_BADGE 8  // the L (look 0) or R button's
#define PICTURE_BOX 10   // the box's pieces, 10 to 18 (look: MP3's caption file, read)
#define PICTURE_PLAIN 20 // one colour, look as RGBA
#define PICTURE_TAB 21   // a tab: look's bit 0 the one open, its width from bit 8 up

// The box open: BOX_FRAMES after it is as small as the caption.
#define BOX_X 20
#define BOX_Y 22
#define BOX_W 280
#define BOX_H 204
#define BOX_FRAMES 10
#define BOX_PIECES 9 // the first of a page's sprites and pictures
#define PAGE_X (BOX_X + BOX_W / 2) // its middle
// Over all of the screen but MP3's single pictures (the board's, the players' signs), which are nearest of all, at 1 and
// 2: pictures_behind.
#define BOX_PRIORITY 0x140
#define BAR_PRIORITY 0x130
#define PILL_PRIORITY 0x120
#define LIST_TEXT_PRIORITY 0x110

s16 picture_make(s32 kind, s32 look, s32 detail);
void sprite_set(s16 group, s16 member, s16 anim, s32 priority, s32 x, s32 y, f32 wide, f32 high);
void sprite_show(s16 group, s16 member, s32 shown);
s16 text_make(s32 x, s32 y, s32 w, s32 h, f32 scale, s32 priority);
void text_scale(s16 window, f32 scale);
void text_set(s16 window, s32 message);
void text_close(s16 window);
void box_pictures(s16* anims);
void box_sprites(s16 group, const s16* anims);
void box_move(s16 group, const s16* anims, s32 from, s32 to);
void caption_show(s32 shown);
void pictures_behind(s32 behind);
// patches/window_text.c's HuSprAttrReset asks this: a text drawn smaller than its size is shown as the game shows it.
s32 mpu_setup_text_is_small(s16 group);

#endif
