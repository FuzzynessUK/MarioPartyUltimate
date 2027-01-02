// ONLINE PLAY AND ULTIMATE'S OPTIONS. A sixth lift, green, between the red one and the yellow one, opens Ultimate's
// options over the game (Load Game, Game Options, Options, Mods, Exit: ultimate_ui.cpp's mpu_lift_open; Fase 3, docs/fase3
// 2b), in Party Mode always. It is place 12 (ULTIMATE_LIFT), through the same hooks as the online one below.
//
// Online on the mode select: a fifth Star Lift, purple, on the lawn between the blue one (the Battle Royal
// Map) and the yellow one (the Mini-Game Room). Choosing it opens the engine's room over the game
// (src/game/online_room.cpp). It is there only in Party Mode, and only while mp3_online_on() says so: without Online the
// mode select is the game's own.
//
// The mode select (overlay 0x77, modesel) is one loop, func_8010BA70_modesel, over the place the glove is at: 3 the
// castle, 5 the board games' cards, 7 to 9 the red, blue and yellow lifts, 10 the Millennium Star. Every step of it takes
// that number, and with one past 10 does nothing, so the new lift is place 11 (ONLINE_LIFT) and each step it needs has
// a hook in us.toml that calls a function here:
// - func_8010AF90, which loads the scene's models: mp3_online_lift_load, at its end;
// - func_8010D8DC, a direction pressed: mp3_online_lift_move, for the moves to the lift and off it;
// - func_8010E000 and func_8010E138, where the glove and the camera go: mp3_online_lift_glove, mp3_online_lift_place;
// - func_8010DC6C, the place's message: mp3_online_lift_message;
// - func_8010CD00, A pressed: mp3_online_lift_chosen.
//
// The lift is the game's own blue model (file 0xD0008) with the three blues of its palette replaced, and its texture
// renamed: the game's lifts all name theirs tw_star, and the game loads a texture of one name once. It is set down,
// bobs and turns while the glove is on it as the game's three do (func_80109BC0, func_8010B824 and func_8010B940).

#include "patches.h"
#include "mallocblock.h"
#include "game/audio.h"
#include "game/data.h"
#include "game/hmfman.h"
#include "game/object.h"
#include "game/util.h"
#include "game/window.h"
ROLLBACK_STATE_BEGIN // (what this file keeps is the game's state)

#define CASTLE 3
#define BLUE_LIFT 8
#define YELLOW_LIFT 9
#define ONLINE_LIFT 11
#define ULTIMATE_LIFT 12 // Fase 3 (docs/fase3, 2b): the green lift, to Ultimate's options
#define RED_LIFT 7

// A direction pressed, in the mode select's buttons.
#define PRESS_UP 0x800
#define PRESS_DOWN 0x400
#define PRESS_LEFT 0x200
#define PRESS_RIGHT 0x100

// Where the lifts stand, and how far over them the glove points (as with the other three, 20). The game's red lift is at
// (250, 25, 355), its blue one at (-250, 25, 355) and its yellow one at (0, 25, 70) (the table func_8010E138 reads, at
// 0x8010F304): the online lift between the blue and the yellow, the green one between the red and the yellow.
#define LIFT_X -150.0f
#define LIFT_Y 25.0f
#define LIFT_Z 190.0f
#define GREEN_X 150.0f
#define GLOVE_OVER 20.0f

#define BLUE_LIFT_MODEL 0xD0008
#define BLUE_LIFT_SIZE 0xE1E
// Hu3DModelCreate's flags for the game's own lifts; 8 of them frees the file once the model is made.
#define LIFT_FLAGS 0xAA9

// What the glove's slide and the camera's take, in frames (func_8010DE88's own moves).
#define SLIDE 8

#define PARTY_MODE 1
#define SFX_CHOSEN 3

// The game's selected lift turns this much a frame (func_8010E3A4's call of func_8010B940).
#define TURN 7.8261f

// A message window of the mode select's: the window, and the text it was given from memory, freed with the next.
typedef struct {
    s16 window;
    void* text;
    s32 unk8;
} ModeselWindow;

extern ModeselWindow D_80110998_modesel[];
extern char D_8010F530_modesel[];  // "star_blue_group", the lift in its model
extern char D_8010F53C_modesel[];  // "blue_kage_group", its shadow

s32 func_800465D0_main(void);                       // PARTY_MODE, or 0 in Story Mode
void* func_8001D33C_main(s16 model, char* name);    // a model's part, -1 for none
void func_80088800_main(Mtx* to, f32 x, f32 y, f32 z);
void func_80105F84_modesel(s32 glove);              // shows the glove
void func_80105FB4_modesel(s32 glove);              // hides it
void func_801076D0_modesel(s32 window);             // shows a message window
void func_80107700_modesel(s32 window);             // hides it
void func_80109188_modesel(s32 place, s32 frames);  // the camera's slide to a place
void func_8010DC6C_modesel(s32 place);              // a place's message
void func_8010E280_modesel(s32 glove, s32 place);   // the glove's slide to it, SLIDE frames
void func_8010EBF8_modesel(void);                   // shows the plate with the mode's name
void func_8010EC40_modesel(void);                   // hides it

s32 mp3_online_on(void);
s32 mp3_online_show(void);
s32 mp3_online_showing(void);
s32 mp3_online_sound(void);
void mpu_lift_open(void);            // ultimate_ui.cpp: Ultimate's options over the game
s32 mpu_lift_poll(void);             // -1 while they are up, 0 closed, 5000 a saved party picked on Load Game
void mpu_menu_load_from_lift(void);  // ultimate_menu.c: that party goes on

// The blue lift's colours in its palette, and each new lift's: the online one purple, the green one green.
static const u32 lift_colours[][3] = {
    { 0x4BC1FBFF, 0xC98BFFFF, 0x7BE37BFF },
    { 0x4293FDFF, 0xA04DF5FF, 0x3FC44FFF },
    { 0x2460B3FF, 0x6420B4FF, 0x1B7F2CFF },
};

// The messages, in the game's own character codes: the lifts' words, with the place's name in the outlined green the
// others' have (5 and 0xF, then 0x16 and 0x19 back), and 0xC2 for "!".
static const u8 lift_message[] = "\x0BThis Star Lift goes to\n\x05\x0FOnline Play\x16\x19\xC2";
static const u8 green_message[] = "\x0BThis Star Lift goes to\n\x05\x0FUltimate Options\x16\x19\xC2";

typedef struct {
    s32 on;  // whether this mode select has the lift
    s32 place;
    f32 x;
    s16 model;
    u8* star;    // its two parts; each has its matrix at 0x58
    u8* shadow;
    s32 pointed_at;
    f32 angle;
} Lift;

static Lift lifts[2]; // 0 the online lift, 1 the green one

static Lift* lift_at(s32 place) {
    s32 i;
    for (i = 0; i < 2; i++) {
        if (lifts[i].on && (lifts[i].place == place)) {
            return &lifts[i];
        }
    }
    return NULL;
}

static void lift_part_placed(Lift* lift, u8* part, f32 y) {
    Mtx* matrix = (Mtx*)(part + 0x58);

    func_80088800_main(matrix, 0.0f, y, 0.0f);
    func_800185A4_main(matrix, lift->angle);
}

// Each frame: the bob of func_80109BC0, and a whole turn over and over while the glove is on it. work[0] is the lift.
static void lift_bobs(omObjData* object) {
    Lift* lift = &lifts[object->work[0]];
    s32 party = func_800465D0_main() == PARTY_MODE;
    f32 y = 8.0f * sindf((f32)(s32)object->work[1] * 1.4117647f) + 16.0f;

    object->work[1] += 4;
    if (lift->pointed_at || (lift->angle > 0.0f)) {
        lift->angle += TURN;
        if (lift->angle >= 360.0f) {
            lift->angle = 0.0f;
        }
    }
    lift_part_placed(lift, lift->star, y);
    lift_part_placed(lift, lift->shadow, (y > 8.0f) ? 4.0f : -200.0f);
    // The game hides a model with its flag 4.
    func_8001C258_main(lift->model, 4, party ? 0 : 4);
}

// The blue lift's file made a new lift's: its colours and its texture's name (tw_otar, tw_gtar), since the game loads
// a texture of one name once.
static void lift_recoloured(u8* file, s32 which) {
    u32* words = (u32*)file;
    u32 i;
    u32 colour;

    for (i = 0; i < BLUE_LIFT_SIZE / sizeof(u32); i++) {
        for (colour = 0; colour < ARRAY_COUNT(lift_colours); colour++) {
            if (words[i] == lift_colours[colour][0]) {
                words[i] = lift_colours[colour][1 + which];
                break;
            }
        }
    }
    for (i = 0; i + 3 < BLUE_LIFT_SIZE; i++) {
        if ((file[i] == 't') && (file[i + 1] == 'w') && (file[i + 2] == '_') && (file[i + 3] == 's')) {
            file[i + 3] = which == 0 ? 'o' : 'g';
        }
    }
}

static void lift_made(s32 which, s32 place, f32 x) {
    Lift* lift = &lifts[which];
    u8* file = DataRead(BLUE_LIFT_MODEL);

    lift_recoloured(file, which);
    lift->model = Hu3DModelCreate(file, LIFT_FLAGS);
    Hu3DModelPosSet(lift->model, x, LIFT_Y, LIFT_Z);
    Hu3DModelRotSet(lift->model, 0.0f, 0.0f, 0.0f);
    Hu3DModelScaleSet(lift->model, 1.0f, 1.0f, 1.0f);
    func_8001C814_main(lift->model, -1, 1);
    lift->star = func_8001D33C_main(lift->model, D_8010F530_modesel);
    lift->shadow = func_8001D33C_main(lift->model, D_8010F53C_modesel);
    lift->place = place;
    lift->x = x;
    lift->pointed_at = FALSE;
    lift->angle = 0.0f;
    {
        omObjData* object = omAddObj(6, 0, 0, -1, lift_bobs);
        object->work[0] = which;
        object->work[1] = rand8();
    }
    lift->on = TRUE;
}

// The mode select's models are loaded: the lifts with them (the online one only with Online; its object's work[1] is
// its bob's start).
void mp3_online_lift_load(void) {
    lifts[0].on = lifts[1].on = FALSE;
    lift_made(1, ULTIMATE_LIFT, GREEN_X);
    if (mp3_online_on()) {
        lift_made(0, ONLINE_LIFT, LIFT_X);
    }
}

// A direction pressed at `place`: the place it leads to when a new lift is one of the two, with the slide there done and
// its message up, or -1 for the game's own move. Up from the blue lift and left from the yellow one lead to the online
// lift; up from the red lift and right from the yellow one to the green lift. Each leads back to its two, and up to the
// castle.
s32 mp3_online_lift_move(s32 place, s32 buttons) {
    s32 to = place;
    s32 online = lifts[0].on, green = lifts[1].on;

    if ((!online && !green) || (func_800465D0_main() != PARTY_MODE)) {
        return -1;
    }
    if (place == ONLINE_LIFT) {
        if (buttons & PRESS_UP) {
            to = CASTLE;
        } else if (buttons & (PRESS_LEFT | PRESS_DOWN)) {
            to = BLUE_LIFT;
        } else if (buttons & PRESS_RIGHT) {
            to = YELLOW_LIFT;
        }
    } else if (place == ULTIMATE_LIFT) {
        if (buttons & PRESS_UP) {
            to = CASTLE;
        } else if (buttons & (PRESS_RIGHT | PRESS_DOWN)) {
            to = RED_LIFT;
        } else if (buttons & PRESS_LEFT) {
            to = YELLOW_LIFT;
        }
    } else if (online && (((place == BLUE_LIFT) && (buttons & PRESS_UP)) || ((place == YELLOW_LIFT) && !(buttons & PRESS_UP) && (buttons & PRESS_LEFT)))) {
        to = ONLINE_LIFT;
    } else if (green && (((place == RED_LIFT) && (buttons & PRESS_UP)) || ((place == YELLOW_LIFT) && !(buttons & PRESS_UP) && (buttons & PRESS_RIGHT)))) {
        to = ULTIMATE_LIFT;
    }
    if (to == place) {
        return ((place == ONLINE_LIFT) || (place == ULTIMATE_LIFT)) ? place : -1;
    }
    lifts[0].pointed_at = (to == ONLINE_LIFT);
    lifts[1].pointed_at = (to == ULTIMATE_LIFT);
    func_80109188_modesel(to, SLIDE);
    func_8010E280_modesel(1, to);
    func_8010DC6C_modesel(to);
    return to;
}

// Where a new lift is, for the camera. FALSE for a place that isn't one.
s32 mp3_online_lift_place(s32 place, f32* x, f32* y, f32* z) {
    Lift* lift = lift_at(place);

    if (lift == NULL) {
        return FALSE;
    }
    *x = lift->x;
    *y = LIFT_Y + GLOVE_OVER;
    *z = LIFT_Z;
    return TRUE;
}

// Where the glove is at the lift, on the screen.
s32 mp3_online_lift_glove(s32 place, s32* x, s32* y) {
    Vec at;
    Vec2f screen;

    if (!mp3_online_lift_place(place, &at.x, &at.y, &at.z)) {
        return FALSE;
    }
    Hu3DCam3DToScreen(0, &at, &screen);
    *x = screen.x;
    *y = screen.y;
    return TRUE;
}

// The lift's message, put up as func_80107730_modesel does a message of the game's, whose way for one from memory
// takes two-byte characters.
s32 mp3_online_lift_message(s32 place) {
    ModeselWindow* window = &D_80110998_modesel[0];

    if (lift_at(place) == NULL) {
        return FALSE;
    }
    func_8005D294_main(window->window);
    if (window->text != NULL) {
        func_80019C00_main(window->text);
        window->text = NULL;
    }
    func_8005B43C_main(window->window, (s32)(place == ULTIMATE_LIFT ? green_message : lift_message), -1, -1);
    return TRUE;
}

// A pressed on a new lift: over the mode select without its glove, plate and message, the room (online) or Ultimate's
// options (green), until the player leaves them. A match started in the room starts the game again, and this never
// returns; nor does a saved party picked on the options' Load Game, which goes on.
s32 mp3_online_lift_chosen(s32 place) {
    s32 effect;
    s32 answer;

    if (lift_at(place) == NULL) {
        return FALSE;
    }
    HuAudFXPlay(SFX_CHOSEN);
    if (place == ONLINE_LIFT && !mp3_online_show()) {
        return TRUE;
    }
    func_80105FB4_modesel(1);
    func_80107700_modesel(0);
    func_8010EC40_modesel();
    if (place == ONLINE_LIFT) {
        while (mp3_online_showing()) {
            HuPrcVSleep();
            effect = mp3_online_sound();
            if (effect != 0) {
                HuAudFXPlay(effect);
            }
        }
    } else {
        mpu_lift_open();
        while ((answer = mpu_lift_poll()) == -1) {
            HuPrcVSleep();
        }
        if (answer == 5000) {
            mpu_menu_load_from_lift();
            while (TRUE) {
                HuPrcVSleep(); // (the board's overlay takes over at the frame's end)
            }
        }
    }
    func_801076D0_modesel(0);
    func_8010EBF8_modesel();
    func_80105F84_modesel(1);
    return TRUE;
}
