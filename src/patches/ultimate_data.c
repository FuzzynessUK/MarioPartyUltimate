#include "patches.h"
#include "game/data.h"
#include "malloc.h"
#include "rom.h"
ROLLBACK_STATE_BEGIN // (what this file keeps is the game's state)

// Mario Party Ultimate: the filesystems of Mario Party 2 and Mario Party, as more directories of Mario Party 3's.
//
// src/game/ultimate_roms.cpp joins the player's MP2 ROM at ROM 0x2000000 and MP1's at 0x4000000. Each game keeps its
// files in a "mainfs" of the same format (a table of directories, each a table of files with a size and compression
// type, which MP3's DecodeData reads: MP1 and MP2 use types 0, 1 and 2 of its five). Here a directory id names whose:
//   0x000 + d: Mario Party 3's directory d (as the game always had)
//   0x100 + d: Mario Party 2's directory d
//   0x200 + d: Mario Party's directory d
//   0x300: Ultimate's own files (the Bowser Bomb's pictures, mpu_bomb_fs)
// so DataRead(((0x100 + d) << 16) | f) reads MP2's file f of directory d, decoded, into the same heaps.
//
// DataRead, DataReadTemp and DataReadNum (hooked by us.toml, so not patched) ask DataDirInit for the directory after
// checking it is below DataDirMax: DataInit sets DataDirMax past every id here, and DataDirInit opens the directory of
// the game the id names. An id past a game's own count, or of a game whose ROM is missing, opens an empty directory
// (DataFileMax 0), so the read returns NULL as one past MP3's count did.

#define MPU_DIR_LIMIT 0x400
#define MP2_FS_ROM (0x2000000 + 0x41DD30)
#define MP1_FS_ROM (0x4000000 + 0x31C7E0)

s32 mpu_rom_present(s32 game);
s32 mpu_bomb_fs(void);

static u32 sMp3DirMax;
// [0] MP3 (the game's own table), [1] MP1, [2] MP2, [3] Ultimate's.
static u32 sFsRom[4];
static u32 sDirMax[4];
static s32* sDirTbl[4];
static s32 sOpened;

void mpu_log_bytes(s32 id, void* data, s32 size);
static void mpu_data_selftest(void);
static void mpu_foreign_selftest(void);
s32 mpu_test_foreign(void);
s32 mpu_foreign_minigame(s32 game, s32* request, s32* result);

static void mpu_open_fs(s32 game, u32 fsRom) {
    HuArchive* header = &gArchive;
    sFsRom[game] = fsRom;
    sDirMax[game] = 0;
    sDirTbl[game] = NULL;
    if (game != 3 && !mpu_rom_present(game)) {
        return;
    }
    dmaRead(fsRom, (u8*)header, 16);
    if (header->count == 0 || header->count > 0xFF) {
        return;
    }
    sDirMax[game] = header->count;
    sDirTbl[game] = (s32*)HuMemMemoryAllocPerm(header->count * 4);
    dmaRead(fsRom + 4, (u8*)sDirTbl[game], header->count * 4);
}

RECOMP_PATCH void DataInit(u32 fsRomPtr) {
    s32 dirTblSize;
    HuArchive* archiveHeader;

    DataRomAddr = fsRomPtr;
    archiveHeader = &gArchive;
    dmaRead(fsRomPtr, (u8*)archiveHeader, 16);
    DataDirMax = archiveHeader->count;
    dirTblSize = archiveHeader->count * 4;
    DataDirTbl = (s32*)HuMemMemoryAllocPerm(dirTblSize);
    dmaRead(fsRomPtr + 4, (u8*)DataDirTbl, dirTblSize);
    DataFileRomAddr = DataRomAddr;
    DataFileMax = DataDirMax;
    DataFileTbl = DataDirTbl;

    sMp3DirMax = DataDirMax;
    sFsRom[0] = fsRomPtr;
    sDirMax[0] = DataDirMax;
    sDirTbl[0] = DataDirTbl;
    if (!sOpened) {
        sOpened = 1;
        mpu_open_fs(2, MP2_FS_ROM);
        mpu_open_fs(1, MP1_FS_ROM);
        if (mpu_bomb_fs() != 0) mpu_open_fs(3, mpu_bomb_fs());
    }
    DataDirMax = MPU_DIR_LIMIT;
    mpu_data_selftest();
    mpu_foreign_selftest();
}

typedef struct {
    u32 tablePtr;
    s32 unk0004;
    s32 unk0008;
    s32 unk000C;
} HuDataInfo;

RECOMP_PATCH void DataDirInit(EArchiveType type, s32 dir) {
    s32 game = (dir >> 8) & 3; // 0 MP3, 1 MP2, 2 MP1, 3 Ultimate's
    s32 d = dir & 0xFF;
    s32 slot = game == 0 ? 0 : (game == 1 ? 2 : game == 2 ? 1 : 3);
    HuArchive* fsHeader;
    HuDataInfo info;
    s32 bytes;

    if (sDirTbl[slot] == NULL || (u32)d >= sDirMax[slot]) {
        // Nothing there: an empty directory, so the caller's file check fails and it returns NULL.
        if (DataFileRomAddr != DataRomAddr) {
            HuMemMemoryFreePerm(DataFileTbl);
        }
        DataFileRomAddr = DataRomAddr;
        DataFileTbl = DataDirTbl;
        DataFileMax = 0;
        return;
    }

    info.tablePtr = sFsRom[slot] + sDirTbl[slot][d];
    if (DataFileRomAddr != info.tablePtr) {
        if (DataFileRomAddr != DataRomAddr) {
            HuMemMemoryFreePerm(DataFileTbl);
        }
        DataFileRomAddr = info.tablePtr;
        fsHeader = &gArchive;
        dmaRead(DataFileRomAddr, (u8*)fsHeader, 16);
        DataFileMax = gArchive.count;
        bytes = DataFileMax * 4;
        DataFileTbl = HuMemMemoryAllocPerm(bytes);
        dmaRead(info.tablePtr + 4, (u8*)DataFileTbl, bytes);
    }
}

// mpu_data_dir(game, d): the directory id of game's (1 MP1, 2 MP2, 3 MP3) directory d, for DataRead's high half.
s32 mpu_data_dir(s32 game, s32 d) {
    return (game == 3 ? 0 : (game == 2 ? 0x100 : 0x200)) + d;
}

// At boot, when the program was started with --ultimate-selftest: reads a few files of each game through DataRead and
// hands their first bytes to the log (src/game/ultimate_roms.cpp), which compares them with the ROM.
s32 mpu_selftest_on(void);
static void mpu_data_selftest(void) {
    static const s32 ids[] = {
        0x00000000, 0x00010000, // MP3
        0x01000000, 0x01000001, 0x01050003, 0x01200000, // MP2
        0x02000000, 0x02000001, 0x02050003, 0x02200000, // MP1
        0x01FF0000, // past MP2's directories: NULL
    };
    s32 i;
    if (!mpu_selftest_on()) {
        return;
    }
    for (i = 0; i < (s32)(sizeof(ids) / sizeof(ids[0])); i++) {
        void* data = DataRead(ids[i]);
        s32 size = 0;
        if (data != NULL) {
            HuFileInfo info;
            DataInfoRead(ARCHIVE_CACHED, ids[i] & 0xFFFF, &info);
            size = info.size;
        }
        mpu_log_bytes(ids[i], data, size);
        DataClose(data);
    }
}

// --ultimate-test-foreign <id>: plays MP2's minigame <id> at boot through the helper (src/game/ultimate_handoff.cpp),
// player 1 a person and the others the computer, and logs what came back.
static void mpu_foreign_selftest(void) {
    s32 req[17];
    s32 res[9];
    s32 i;
    s32 id = mpu_test_foreign();
    if (id == 0) {
        return;
    }
    req[0] = id;
    for (i = 0; i < 4; i++) {
        req[1 + i] = i;        // Mario, Luigi, Peach, Yoshi
        req[5 + i] = i != 0;   // player 1 a person
        req[9 + i] = 2;
        req[13 + i] = 0;
    }
    for (i = 0; i < 9; i++) {
        res[i] = -1;
    }
    i = mpu_foreign_minigame(2, req, res);
    mpu_log_bytes(0x7E570000 | i, res, 36);
}
