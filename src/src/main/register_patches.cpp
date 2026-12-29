#include "marioparty3.h"
#include "../../RecompiledPatches/patches_bin.h"
#include "../../RecompiledPatches/recomp_overlays.inl"

#include "librecomp/overlays.hpp"
#include "librecomp/game.hpp"

#include <vector>

// The patches' own bytes: with the version, what two copies of an online match compare (ultimate_online.cpp).
std::vector<uint8_t> mpu_patch_bytes() {
    const auto* p = reinterpret_cast<const uint8_t*>(marioparty_patches_bin);
    return std::vector<uint8_t>(p, p + sizeof(marioparty_patches_bin));
}

// The patches (patches/, recompiled by N64Recomp patches.toml) over the game's functions they replace.
void marioparty::register_patches() {
    recomp::overlays::register_patches(marioparty_patches_bin, sizeof(marioparty_patches_bin), section_table, ARRLEN(section_table));
    recomp::overlays::register_base_exports(export_table);
    recomp::overlays::register_base_events(event_names);
    recomp::overlays::register_manual_patch_symbols(manual_patch_symbols);
}
