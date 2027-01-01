// The survey's natives (patches/survey.c says what it is for): where its struct is, and the hook at omOvlGotoEx's start
// (us.toml) that sends the game to the overlay a script asked for in place of the one it was going to.

#include <cstdio>
#include <cstdlib>
#include "recomp.h"
#include "librecomp/helpers.hpp"
#ifdef MP_ROLLBACK_PROOF
#include "rollback_proof.h"
#endif

namespace {
    // The struct's place in RDRAM, and its words' offsets (patches/survey.c's struct Survey).
    gpr survey_vram = 0;
    constexpr int REQUEST = 0x08;
    constexpr int FROM = 0x0C;
    constexpr int OVERLAY = 0x10;
    constexpr int EVENT = 0x14;
    constexpr int STAT = 0x18;
    constexpr int WARPS = 0x1C;
    constexpr int GROUPS = 0x28;
    constexpr int COMPUTERS = 0x2C;

    // GwPlayer (0x800D1108, 0x38 bytes a player): its group (the team) at 0 and its stat at 4, bit 0 the computer
    // playing it; GwSystem's minigame_index (0x800CD068).
    constexpr gpr GW_PLAYER = (gpr)(int32_t)0x800D1108;
    constexpr int PLAYER_SIZE = 0x38;
    constexpr gpr MINIGAME_INDEX = (gpr)(int32_t)0x800CD068;
}

// recomp_survey_register(survey): the survey's struct, once, at the first frame.
extern "C" void recomp_survey_register(uint8_t* rdram, recomp_context* ctx) {
    survey_vram = ctx->r4;
#ifdef MP_ROLLBACK_PROOF
    uint32_t at = uint32_t(survey_vram) - 0x80000000u;
    mp_rollback::rules().written_from_outside = {{at + REQUEST, at + WARPS}, {at + GROUPS, at + COMPUTERS + 4}};
#endif
}

// The hook: omOvlGotoEx(overlay, event, stat)'s arguments, replaced by the request's if there is one and the game is
// going to the overlay it names in `from` (or `from` is -1).
extern bool mpu_lab_on; // ultimate_roms.cpp: the test lab is on, scene changes logged

int mpu_ui_board_override(); // ultimate_ui.cpp: the MP3 board Ultimate's board select chose, -1 none

bool mpu_setup_end(uint8_t* rdram); // ultimate_ui.cpp: MP3's own setup, from the title's Party (in game), ending (Fase 2c)

extern "C" void mp_survey_goto(uint8_t* rdram, gpr* overlay, gpr* event, gpr* stat) {
    if ((int32_t)*overlay == 0x47 && (int32_t)*event == 0 && mpu_setup_end(rdram)) {
        // Its choices are in the store now: to the title (ovl_boot, as mpu_reset_to_title goes there), which starts the
        // party from them as its Start does, by the one way there is to start one.
        *overlay = 0x58;
        *event = 0;
        *stat = 0x84;
    }
    if ((int32_t)*overlay == 0x47 && (int32_t)*event == 0) {
        // The boards' overlay (boardcall) starting a party: the board Ultimate's board select chose, whichever map
        // MP3's own setup picked (GwSystem.current_board_index, 0x800CD059).
        int board = mpu_ui_board_override();
        if (board >= 0) {
            MEM_B(0, (gpr)(int32_t)0x800CD059) = (int8_t)board;
            fprintf(stderr, "[ultimate-ui] party board %d\n", board);
        }
    }
    if (mpu_lab_on) {
        fprintf(stderr, "[ultimate-lab] goto overlay 0x%X event %d stat 0x%X\n", (int32_t)*overlay, (int32_t)*event, (int32_t)*stat);
        for (int i = 0; i < 4; i++) {
            gpr p = (gpr)(int32_t)0x800D1108 + i * 0x38;
            fprintf(stderr, "[ultimate-lab]   player %d: group %d chr %d coin %d gameCoin %d bonusCoin %d checkCoin %d at %d:%d next %d:%d%s\n", i,
                (int)MEM_BU(0, p), (int)MEM_BU(3, p), (int16_t)MEM_H(0xA, p), (int16_t)MEM_H(6, p), (int16_t)MEM_H(8, p), (int16_t)MEM_H(0xC, p),
                (int)MEM_B(0xF, p), (int)MEM_B(0x10, p), (int)MEM_B(0x11, p), (int)MEM_B(0x12, p),
                (int)MEM_B(0xF, (gpr)(int32_t)0x800CD058) == i ? " <" : "");
        }
        // MPU_DUMP_GW=1: GwSystem (0xA4 bytes) and GwPlayer (4 x 0x38) in hex, for what MP3's setup leaves at a
        // board's start (the title screen's straight-to-board start writes the same).
        static int dump = -1;
        if (dump < 0) { const char* e = getenv("MPU_DUMP_GW"); dump = (e != nullptr && e[0] == '1') ? 1 : 0; }
        if (dump) {
            auto hex = [&](const char* name, uint32_t at, int n) {
                fprintf(stderr, "[ultimate-gw] %s", name);
                for (int i = 0; i < n; i++) fprintf(stderr, "%s%02X", (i % 16) == 0 ? " |" : " ", (int)MEM_BU(i, (gpr)(int32_t)at));
                fprintf(stderr, "\n");
            };
            hex("system", 0x800CD058, 0xA4);
            for (int i = 0; i < 4; i++) hex("player", 0x800D1108 + i * 0x38, 0x38);
        }
    }
    if (survey_vram == 0 || MEM_W(REQUEST, survey_vram) == 0) {
        return;
    }
    int32_t from = MEM_W(FROM, survey_vram);
    if (from != -1 && from != (int32_t)*overlay) {
        return;
    }
#ifdef MP_ROLLBACK_PROOF
    mp_rollback::cant_run_again("a script's overlay taken");
#endif
    *overlay = (int32_t)MEM_W(OVERLAY, survey_vram);
    *event = (int32_t)MEM_W(EVENT, survey_vram);
    *stat = (int32_t)MEM_W(STAT, survey_vram);
    uint32_t groups = MEM_W(GROUPS, survey_vram);
    uint32_t computers = MEM_W(COMPUTERS, survey_vram);
    for (int player = 0; player < 4; player++) {
        gpr base = GW_PLAYER + player * PLAYER_SIZE;
        if (groups != 0xFFFFFFFF) {
            MEM_B(0, base) = (groups >> (24 - player * 8)) & 0xFF;
        }
        if (computers & 0x80000000) {
            MEM_B(4, base) = (MEM_B(4, base) & ~1) | ((computers >> player) & 1);
        }
    }
    if (*overlay >= 0x01 && *overlay <= 0x46) {
        MEM_B(0, MINIGAME_INDEX) = (int8_t)*overlay;
    }
    MEM_W(REQUEST, survey_vram) = 0;
    MEM_W(WARPS, survey_vram) = MEM_W(WARPS, survey_vram) + 1;
}
