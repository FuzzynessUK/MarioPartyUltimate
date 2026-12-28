// A board's tile read and decompressed where it is asked for, on the game's own thread, which is how a match does it:
// the loader's two threads work on while a rollback puts the frame back that asked them, so a slot could be given back
// under them (they then wrote through its empty pointer). For patches/background.c and patches/duel_background.c, whose
// OverlayBgEntry, GAME_SLOTS and SLOTS these are.
s32 mpu_tiles_now(void);                          // src/game/ultimate_online.cpp: 1 in a match
void mpu_rom_read(void* to, u32 rom, u32 size);   // and there: the bytes, at once
void hvqMpsInit1(u8 alpha);
void hvqMpsDecodeStart1(void* data);
void hvqMpsDecode1(void* data, u16* output, s32 stride, u8* work);

static u32 packed_tile[0x2000 / 4] __attribute__((aligned(16)));
// The tile whose picture each slot past the game's holds (its place in the ROM): those pictures are not put back by a
// rollback, their slots are, so what is there may have to be made again (tiles_put_right).
static s32 held[SLOTS - GAME_SLOTS];

static void tile_now(OverlayBgEntry* s, s32 index, void* start, u8* work, void (*slide)(u8*, u8*, s32)) {
    mpu_rom_read(packed_tile, s->romAddr, s->compressedSize);
    if (packed_tile[0] == 0x48565153) { // "HVQS"
        hvqMpsInit1(0xFF);
        hvqMpsDecodeStart1(start);
        hvqMpsDecode1(&packed_tile[1], (u16*)s->pixels, TILE_WIDTH, work);
    } else {
        slide((u8*)&packed_tile[1], (u8*)s->pixels, SLOT_BYTES);
    }
    if (index >= GAME_SLOTS) held[index - GAME_SLOTS] = s->romAddr;
}
