#include "patches.h"

// Mario Party Ultimate: everything unlocked from the start (user's request, 2026-12-23): no "?????" for a minigame not
// played yet (the boards' roulettes, the minigame lists). GWMgUnlockCheck (save.c) reads a minigame's bit in
// GwCommon.mgUnlock; every minigame is now unlocked whatever the save holds (the save itself isn't changed).
RECOMP_PATCH s16 GWMgUnlockCheck(s16 arg0) {
    (void)arg0;
    return 1;
}

// The characters and boards MP3 opens by its save's flags, open whatever the save holds (Fase 2, D9: "liberar tudo,
// todos os mapas e personagens", as Mario Party Trinity opens every board; the save itself isn't changed): Daisy (flag
// 0x2E) and Waluigi (0x2F) on its party setup's character select (func_80111650_msetup asks for them at indexes 3 and
// 7), Duel's Backtrack (0x30) and Waluigi's Island (0x31) on its board select. Every other flag is as save.c reads it.
#include "game/gamework_data.h"

#define FLAG_DAISY 0x2E
#define FLAG_WALUIGI 0x2F
#define FLAG_BACKTRACK 0x30
#define FLAG_WALUIGIS_ISLAND 0x31

RECOMP_PATCH s32 _CheckFlag(s32 flag) {
    if (flag == FLAG_DAISY || flag == FLAG_WALUIGI || flag == FLAG_BACKTRACK || flag == FLAG_WALUIGIS_ISLAND) {
        return 1 << flag % 8;
    }
    return GwCommon.flag[flag / 8] & (1 << flag % 8);
}
