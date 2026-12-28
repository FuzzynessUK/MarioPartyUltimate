// Whose character the game's code read last (src/game/mpu_whose.cpp): two players may be the same character in different
// costumes, and the game asks for a character's model, not for a player's. The recompiled functions and the patches are
// compiled with this header in front (CMakeLists.txt): their reads of a GwPlayer's character (0x800D1108, 0x38 bytes a
// player, the character at 3) are written with an offset of 3 or 0x110B, so every other read stays as it was.
#pragma once
#include "recomp.h"

#ifdef __cplusplus
extern "C" {
#endif
void mpu_character_read(uint8_t* rdram, uint32_t player);
#ifdef __cplusplus
}
#endif

static inline uint8_t* mpu_watch_b(uint8_t* rdram, gpr addr) {
    const uint32_t at = (uint32_t)addr - 0x800D110Bu;
    if (at < 4 * 0x38 && at % 0x38 == 0) mpu_character_read(rdram, at / 0x38);
    return rdram + RECOMP_RDRAM_OFFSET(addr ^ 3);
}
#define MPU_WATCHED(literal) (__builtin_constant_p(literal) && ((literal) == 0x3 || (literal) == 0x110B || (literal) == 0x1143 || (literal) == 0x117B || (literal) == 0x11B3))
#undef MEM_BU
#define MEM_BU(offset, reg) (*(MPU_WATCHED(reg) ? mpu_watch_b(rdram, (gpr)((reg) + (offset))) : (uint8_t*)(rdram + RECOMP_RDRAM_OFFSET(((reg) + (offset)) ^ 3))))
#undef MEM_B
#define MEM_B(offset, reg) (*(int8_t*)(MPU_WATCHED(reg) ? mpu_watch_b(rdram, (gpr)((reg) + (offset))) : (uint8_t*)(rdram + RECOMP_RDRAM_OFFSET(((reg) + (offset)) ^ 3))))
