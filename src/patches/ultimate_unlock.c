#include "patches.h"

// Mario Party Ultimate: everything unlocked from the start (user's request, 2026-12-23): no "?????" for a minigame not
// played yet (the boards' roulettes, the minigame lists). GWMgUnlockCheck (save.c) reads a minigame's bit in
// GwCommon.mgUnlock; every minigame is now unlocked whatever the save holds (the save itself isn't changed).
RECOMP_PATCH s16 GWMgUnlockCheck(s16 arg0) {
    (void)arg0;
    return 1;
}
