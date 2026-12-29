// Mario Party 1's rules pages open on a cloud with a face that grows out of black until it fills the screen, while the
// players and the props already wait left of the 4:3 picture: in a wider window they stood in the black beside it.
// Here, where MP3's engine draws the page (ultimate_vm.cpp): every other model hidden till the cloud covers the window,
// and the cloud grown as much further as the window is wider (engines/mp1/src/game/instructions.cpp says more).
#include <cstring>
#include "recomp.h"
#include "librecomp/helpers.hpp"

namespace {
    constexpr gpr Models = (int32_t)0x800D03F8; // MP3's, 0xC0 bytes each: flags at 0x18 (4 hidden), its file at 0x64
    constexpr int32_t Size = 0xC0, Flags = 0x18, File = 0x64, Hidden = 4, Count = 128;
    bool hid[Count];
    int32_t files[Count];
}

extern "C" void mp_instructions_cloud(uint8_t* rdram, gpr form) {
    const gpr models = (gpr)(int32_t)MEM_W(0, Models);
    for (int k = 0; k < Count; k++) {
        const gpr m = models + k * Size;
        hid[k] = k != (int16_t)form && ((uint32_t)MEM_W(File, m) - 0x80000000u) < 0x800000u && MEM_W(File, m) != (int32_t)0x80000000 && !(MEM_W(Flags, m) & Hidden);
        if (!hid[k]) continue;
        files[k] = MEM_W(File, m);
        MEM_W(Flags, m) |= Hidden;
    }
}
extern "C" void mp_instructions_cloud_end(uint8_t* rdram) {
    const gpr models = (gpr)(int32_t)MEM_W(0, Models);
    for (int k = 0; k < Count; k++) {
        if (hid[k] && MEM_W(File, models + k * Size) == files[k]) MEM_W(Flags, models + k * Size) &= ~Hidden;
    }
    // (which ones is kept, till the next page's: online this frame may be played again, and has to do the same)
}

namespace mp_display_list { float play_aspect(); } // (lib/mario-party-engine: the shape every copy of a match agreed on)

extern "C" gpr mp_instructions_cloud_step(uint8_t* rdram, gpr step) {
    (void)rdram;
    const float ratio = mp_display_list::play_aspect() / (4.0f / 3.0f);
    if (ratio <= 1.0f) return step;
    const float scaled = (4.0f * ratio - 2.1f) / 19.0f;
    uint32_t bits;
    std::memcpy(&bits, &scaled, sizeof(bits));
    return (gpr)(int32_t)bits;
}
