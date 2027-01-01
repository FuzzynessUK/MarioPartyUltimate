// Mario Party Ultimate: the other two games' ROMs, joined after Mario Party 3's in the runtime's ROM.
//
// Mario Party 3 (USA) fills ROM 0 to 32 MB. Before the game's entrypoint runs, mpu_append_roms() puts the player's
// own Mario Party 2 (USA) at ROM 0x2000000 and Mario Party (USA) at 0x4000000, so the game's ordinary PI DMA reads
// them: patches/ultimate_data.c opens their filesystems as directories 0x100+ (MP2) and 0x200+ (MP1).
//
// Where they come from, first found: next to the program or in its config folder (marioparty.us.z64,
// marioparty2.us.z64, or any .z64/.n64/.v64 named in roms.txt in either: the ones chosen are kept in the config folder's,
// which a new version unzipped somewhere else finds too), then the ROMs Mario Party: Recompiled and Mario
// Party 2: Recompiled keep after Load ROM (%LOCALAPPDATA%\MarioPartyRecompiled\marioparty.n64.us.1.0.z64 and
// MarioParty2Recompiled's). A byte-swapped (.v64) or little-endian (.n64) dump is put in big-endian order. A ROM is
// taken only if its XXH3 is the USA version's, unchanged (kSums), as the runtime takes Mario Party 3's. A file that is there
// for a game and isn't that keeps the start page's Play shut till the right one is chosen (mpu_rom_wrong).
// Without them the game plays as Mario Party 3 alone; mpu_rom_present tells the patches which it has.

#include "ultimate_costumes.h"
#include "../../lib/mario-party-engine/src/netplay/sha256.h"
#include <mutex>
#include "mpu_whose.h"
#include <chrono>
#include <atomic>
#include <array>
#include <map>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "recomp.h"
#include "mpu_rerig.h"
#include "mpu_faces1.h"
#include "mpu_faces2.h"
#include "mpu_transplant.h"
#include "mpu_target.h"
#include "mpu_page_picture.h"
extern "C" {
void hvqMpsInit1(uint8_t* rdram, recomp_context* ctx); // MP3's own (RecompiledFuncs)
void hvqMpsDecodeStart1(uint8_t* rdram, recomp_context* ctx);
void hvqMpsDecode1(uint8_t* rdram, recomp_context* ctx);
}
#include "stb/stb_image.h"
#include "xxHash/xxh3.h"
#include "librecomp/game.hpp"
#include "librecomp/helpers.hpp"

namespace recompui::file { std::filesystem::path get_app_folder_path(); }
namespace fs = std::filesystem;

namespace {
    constexpr size_t RomSize = 0x2000000;
    constexpr size_t Mp2Offset = 0x2000000;
    constexpr size_t Mp1Offset = 0x4000000;
    bool present[3] = { false, false, false }; // [1] MP1, [2] MP2
    std::string found_path[3];

    // The three games' ROMs (USA), big-endian: what the header calls each, and its XXH3.
    const char* const kHeader[4] = { "", "MarioParty", "MarioParty2", "MarioParty3" };
    const char* const kGame[4] = { "", "Mario Party", "Mario Party 2", "Mario Party 3" };
    constexpr uint64_t kSums[4] = { 0, 0x19f905a0cbc9fe8fULL, 0xd2dbfb3b4d7a5e81ULL, 0x39f865d6ec68e629ULL };

    // A file as a game's ROM, in big-endian order: "" if it is the right one, else what is wrong with it. named: its header
    // names that game (another version of it, or a changed one).
    std::string rom_problem(const fs::path& path, int game, std::vector<uint8_t>& out, bool& named) {
        named = false;
        const std::string want = std::string(kGame[game]) + " (USA)";
        std::error_code ec;
        const auto size = fs::is_regular_file(path, ec) ? fs::file_size(path, ec) : 0;
        std::ifstream f(path, std::ios::binary);
        if (ec || !f || size < 0x1000) return "That file couldn't be read as a ROM. Choose " + want + ".";
        out.assign(size_t(std::min<uintmax_t>(size, 2 * RomSize)), 0);
        if (!f.read(reinterpret_cast<char*>(out.data()), std::streamsize(out.size()))) return "That file couldn't be read. Try it again, or choose another copy.";
        if (memcmp(out.data(), "PK\3\4", 4) == 0 || memcmp(out.data(), "7z\xBC\xAF", 4) == 0 || memcmp(out.data(), "Rar!", 4) == 0)
            return "That file is an archive. Unpack it first, then choose the ROM inside.";
        // Byte order from the first word: 80 37 12 40 big-endian (.z64), 37 80 40 12 byte-swapped (.v64),
        // 40 12 37 80 little-endian (.n64).
        if (out[0] == 0x37 && out[1] == 0x80) {
            for (size_t i = 0; i + 1 < out.size(); i += 2) std::swap(out[i], out[i + 1]);
        } else if (out[0] == 0x40 && out[1] == 0x12) {
            for (size_t i = 0; i + 3 < out.size(); i += 4) { std::swap(out[i], out[i + 3]); std::swap(out[i + 1], out[i + 2]); }
        }
        if (out[0] != 0x80 || out[1] != 0x37) return "That file isn't an N64 ROM. Choose " + want + ".";
        std::string name(reinterpret_cast<const char*>(out.data()) + 0x20, 20);
        name.resize(strlen(name.c_str()));
        while (!name.empty() && name.back() == ' ') name.pop_back();
        if (name != kHeader[game]) {
            for (int g = 1; g < 4; g++) if (name == kHeader[g]) return std::string("That is ") + kGame[g] + "'s ROM. Choose " + want + " here.";
            return "That is another game's ROM. Choose " + want + ".";
        }
        named = true;
        const char region = char(out[0x3E]);
        if (region != 'E') return std::string("That is the ") + (region == 'P' ? "European" : region == 'J' ? "Japanese" : "wrong") + " version of " + kGame[game] + ". Only the USA version works.";
        if (size != RomSize || XXH3_64bits(out.data(), out.size()) != kSums[game])
            return std::string("That ") + kGame[game] + " ROM fails the checksum: it is damaged or was changed. Choose an unchanged USA ROM.";
        return "";
    }
    std::string wrong[3]; // [1] MP1, [2] MP2: a file is there for it, and what is wrong with that

    // The ROMs chosen, a path a line, the newest first: with the settings, not beside the program (where builds up to 0.9.3
    // kept it, and a new version in a folder of its own had lost them).
    fs::path rom_list() {
        const char* lab = std::getenv("MPU_LAB_ROMLIST"); // tests: another settings folder
        return (lab ? fs::path(lab) : recompui::file::get_app_folder_path()) / "roms.txt";
    }
    std::vector<std::string> lines_of(const fs::path& file) {
        std::vector<std::string> out;
        std::ifstream f(file);
        std::string line;
        while (std::getline(f, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (!line.empty()) out.push_back(line);
        }
        return out;
    }
    bool keep_lines(const std::vector<std::string>& lines) {
        std::error_code ec;
        fs::create_directories(rom_list().parent_path(), ec);
        std::ofstream f(rom_list(), std::ios::binary | std::ios::trunc);
        for (const std::string& l : lines) f << l << "\n";
        return bool(f.flush());
    }
    // An older build's list, beside the program: what it names goes into the settings' one.
    void take_over_list() {
        std::error_code ec;
        const fs::path old = fs::current_path(ec) / "roms.txt";
        if (!fs::exists(old, ec) || fs::equivalent(old, rom_list(), ec)) return;
        std::vector<std::string> all = lines_of(rom_list());
        const size_t had = all.size();
        for (const std::string& l : lines_of(old)) if (std::find(all.begin(), all.end(), l) == all.end()) all.push_back(l);
        if (all.size() != had) keep_lines(all);
    }

    std::vector<fs::path> candidates(const char* file, const char* recomp_folder, const char* stored) {
        std::vector<fs::path> c;
        std::error_code ec;
        fs::path exe_dir = fs::current_path(ec);
        c.push_back(exe_dir / file);
        c.push_back(exe_dir / "roms" / file);
        if (const char* local = getenv("LOCALAPPDATA")) {
            c.push_back(fs::path(local) / "MarioPartyUltimate" / file);
            c.push_back(fs::path(local) / recomp_folder / stored);
        }
        for (const fs::path& list : { rom_list(), exe_dir / "roms.txt" }) {
            for (const std::string& line : lines_of(list)) c.push_back(fs::path(std::u8string(line.begin(), line.end())));
        }
        return c;
    }

    bool find_rom(const char* file, const char* want, const char* recomp_folder, const char* stored, std::vector<uint8_t>& out) {
        const int game = strcmp(want, "MarioParty2") == 0 ? 2 : 1;
        wrong[game].clear();
        for (const fs::path& p : candidates(file, recomp_folder, stored)) {
            std::error_code ec;
            if (!fs::exists(p, ec)) continue;
            bool named = false;
            const std::string problem = rom_problem(p, game, out, named);
            if (problem.empty()) {
                wrong[game].clear();
                found_path[game] = p.string();
                fprintf(stderr, "[ultimate] %s from %s\n", want, p.string().c_str());
                return true;
            }
            if ((named || p.filename() == file) && wrong[game].empty()) {
                wrong[game] = problem;
                fprintf(stderr, "[ultimate] %s: %s\n", p.string().c_str(), problem.c_str());
            }
        }
        fprintf(stderr, "[ultimate] %s not found: its content is left out\n", want);
        return false;
    }
}

// The start page (ultimate_launcher.inl): whether a game's ROM is there, and one the player chose (its place goes to the top
// of roms.txt, if it is that game's).
static int known[3] = { -1, -1, -1 };
bool mpu_has_rom(int game) {
    if (game < 1 || game > 2) return false;
    if (known[game] < 0) {
        take_over_list();
        std::vector<uint8_t> rom;
        known[game] = game == 2 ? find_rom("marioparty2.us.z64", "MarioParty2", "MarioParty2Recompiled", "marioparty2.n64.us.1.0.z64", rom)
                                : find_rom("marioparty.us.z64", "MarioParty", "MarioPartyRecompiled", "marioparty.n64.us.1.0.z64", rom);
    }
    return known[game] == 1;
}
// What is wrong with the file that is there for a game, "" if it is right or there is none (its own words, for the player).
std::string mpu_rom_wrong(int game) {
    return game < 1 || game > 2 || mpu_has_rom(game) ? std::string() : wrong[game];
}
// What is wrong with a file as a game's ROM, "" if nothing (Mario Party 3's too: the runtime only says no).
std::string mpu_rom_problem(int game, const fs::path& file) {
    std::vector<uint8_t> rom;
    bool named = false;
    return rom_problem(file, game, rom, named);
}
bool mpu_choose_rom(int game, const fs::path& file) {
    if (game < 1 || game > 2) return false;
    if (const std::string problem = mpu_rom_problem(game, file); !problem.empty()) {
        if (!mpu_has_rom(game)) wrong[game] = problem;
        return false;
    }
    std::error_code ec;
    const std::u8string at = fs::absolute(file, ec).u8string();
    const std::string line(at.begin(), at.end());
    std::vector<std::string> all = lines_of(rom_list());
    std::erase(all, line);
    all.insert(all.begin(), line);
    known[game] = -1;
    return keep_lines(all);
}

// MP1's board backgrounds as an HVQ store in MP3's layout, at ROM 0x6000000 (Mp1BgOffset), for patches/ultimate_boards.c:
// MP3's board code reads a store (u32 count, u32 offsets) of backgrounds (u32 n, u32 offsets[n]: [0] the 0x3C-byte
// header, [1] the HVQ-MPS table hvqMpsDecodeStart1 reads, [2..] the 64x48 tiles, [n-1] the end), and a tile that isn't
// "HVQS" it unpacks as SLIDE (FA250.c func_800E6CF8: a 4-byte word, then 32-bit flags, 1 a literal byte). MP1's are
// HVQ 2.0, which MP3 can't read: the MP1 helper decodes them once (mpu_mp1_backgrounds) and here each tile becomes
// SLIDE of all literals; the table is MP3's own first background's (unused: no tile is HVQS).
fs::path mpu_mp1_backgrounds(const std::string& rom);
namespace {
    constexpr size_t Mp1BgOffset = 0x6000000;
    bool mp1_bg_present = false;
    void be32(std::vector<uint8_t>& v, size_t at, uint32_t x) {
        v[at] = (uint8_t)(x >> 24); v[at + 1] = (uint8_t)(x >> 16); v[at + 2] = (uint8_t)(x >> 8); v[at + 3] = (uint8_t)x;
    }
    uint32_t rd32be(const uint8_t* p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
    uint32_t rd32le(const uint8_t* p) { return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
    size_t align16(size_t x) { return (x + 15) & ~(size_t)15; }

    void append_mp1_backgrounds(std::vector<uint8_t>& joined) {
        fs::path file = mpu_mp1_backgrounds(found_path[1]);
        if (file.empty()) {
            fprintf(stderr, "[ultimate] MP1's board backgrounds missing: its boards are left out\n");
            return;
        }
        std::ifstream f(file, std::ios::binary);
        std::vector<uint8_t> in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (in.size() < 12 || memcmp(in.data(), "MPU1BG02", 8) != 0) {
            fprintf(stderr, "[ultimate] %s isn't MP1's backgrounds\n", file.string().c_str());
            return;
        }
        // MP3's first background's table (MP3's store, hvq_data_ROM_START)
        const uint8_t* mp3 = joined.data();
        const size_t mp3_store = 0x128CC60;
        size_t e0 = mp3_store + rd32be(mp3 + mp3_store + 4);
        std::vector<uint8_t> table(mp3 + e0 + rd32be(mp3 + e0 + 8), mp3 + e0 + rd32be(mp3 + e0 + 12));

        const uint32_t records = rd32le(in.data() + 8), boards = 8;
        // Each board, each again for its opening, each small for the whole map (below); then MP1's own numbers (24 + n:
        // the scenes of its boards' events, patches/ultimate_vm.c).
        constexpr uint32_t Scenes = 24, Mp1Bgs = 105;
        std::vector<uint8_t> store(align16(4 + 4 * (Scenes + Mp1Bgs)), 0);
        be32(store, 0, Scenes + Mp1Bgs);
        store.reserve(in.size() * 5 / 4 + 0x2000000);
        size_t p = 12;
        for (uint32_t b = 0; b < records; b++) {
            if (p + 8 + 0x40 > in.size()) return;
            const uint32_t bg = rd32le(in.data() + p), tiles = rd32le(in.data() + p + 4);
            const uint8_t* header = in.data() + p + 8;
            p += 8 + 0x40;
            if (p + (size_t)tiles * 0x1800 > in.size()) return;
            uint32_t n = tiles + 3;
            size_t entry = store.size();
            if (b < boards) be32(store, 4 + 4 * b, (uint32_t)entry);
            if (bg < Mp1Bgs) be32(store, 4 + 4 * (Scenes + bg), (uint32_t)entry);
            store.resize(entry + align16(4 + 4 * n), 0);
            be32(store, entry, n);
            auto mark = [&](uint32_t k) { be32(store, entry + 4 + 4 * k, (uint32_t)(store.size() - entry)); };
            mark(0);
            store.insert(store.end(), header, header + 0x40);
            // The camera: MP1's worlds are ten times MP3's (scale 1.0 at 0x14, the eye and the point it looks at, 0x18
            // to 0x2C, as far away; MP2 and MP3 have 0.1). The same picture, but MP3 draws only what is within 1000 of
            // the distance looked at (FA250.c func_800E9358), which left out the players and the spaces.
            for (size_t o = store.size() - 0x40 + 0x14; o < store.size() - 0x40 + 0x30; o += 4) {
                uint32_t bits = rd32be(store.data() + o);
                float v;
                memcpy(&v, &bits, 4);
                v *= 0.1f;
                memcpy(&bits, &v, 4);
                be32(store, o, bits);
            }
            mark(1);
            store.insert(store.end(), table.begin(), table.end());
            store.resize(align16(store.size()), 0);
            for (uint32_t t = 0; t < tiles; t++) {
                mark(2 + t);
                const uint8_t* px = in.data() + p + (size_t)t * 0x1800;
                const uint8_t tag[8] = { 'S', 'L', 'I', 'D', 0, 0, 0x18, 0 };
                store.insert(store.end(), tag, tag + 8);
                for (int g = 0; g < 0x1800 / 32; g++) {
                    const uint8_t flags[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
                    store.insert(store.end(), flags, flags + 4);
                    store.insert(store.end(), px + g * 32, px + g * 32 + 32);
                }
            }
            mark(2 + tiles);
            p += (size_t)tiles * 0x1800;
            if (b >= boards) {
                store.resize(align16(store.size()), 0);
                continue;
            }
            // The board once more for MP3's opening scene (opboard), which stands the players at Chilly Waters' places:
            // the same tiles (offsets from here back to them, modulo 2^32) under Chilly's scene's camera (MP3's background 4).
            store.resize(align16(store.size()), 0);
            size_t again = store.size();
            be32(store, 4 + 4 * (boards + b), (uint32_t)again);
            store.resize(again + align16(4 + 4 * n), 0);
            be32(store, again, n);
            be32(store, again + 4, (uint32_t)(store.size() - again));
            for (uint32_t k = 1; k < n; k++) {
                be32(store, again + 4 + 4 * k, (uint32_t)(entry + rd32be(store.data() + entry + 4 + 4 * k) - again));
            }
            size_t chilly = mp3_store + rd32be(mp3 + mp3_store + 4 + 4 * 4);
            chilly += rd32be(mp3 + chilly + 4);
            size_t h = store.size();
            store.insert(store.end(), header, header + 0x40);
            for (size_t o = 0x10; o < 0x3C; o += 4) be32(store, h + o, rd32be(mp3 + chilly + o));
            // MP3 enlarges the view by the picture's size in screens (FA250.c func_800E90BC): the angle takes that back.
            auto screens = [](const uint8_t* q) {
                return std::max(rd32be(q) * rd32be(q + 8) / 320.0, rd32be(q + 4) * rd32be(q + 12) / 240.0);
            };
            uint32_t bits = rd32be(mp3 + chilly + 0x10);
            float fov;
            memcpy(&fov, &bits, 4);
            const double half = 3.14159265358979 / 360.0;
            fov = (float)(atan(tan(fov * half) * screens(header) / screens(mp3 + chilly)) / half);
            memcpy(&bits, &fov, 4);
            be32(store, h + 0x10, bits);
            // The whole board in one screen (MP3's third background of a board): 5x5 tiles, a third of the size, the
            // board's own camera.
            if (rd32be(header + 8) != 15 || rd32be(header + 12) != 15 || tiles < 225) continue;
            const uint8_t* all = in.data() + p - (size_t)tiles * 0x1800;
            auto texel = [&](size_t x, size_t y) { // the rows of tiles go from the bottom up
                const uint8_t* q = all + ((14 - y / 48) * 15 + x / 64) * 0x1800 + (y % 48 * 64 + x % 64) * 2;
                return (uint32_t)((q[0] << 8) | q[1]);
            };
            store.resize(align16(store.size()), 0);
            const size_t map = store.size();
            be32(store, 4 + 4 * (boards * 2 + b), (uint32_t)map);
            store.resize(map + align16(4 + 4 * 28), 0);
            be32(store, map, 28);
            be32(store, map + 4, (uint32_t)(store.size() - map));
            const std::vector<uint8_t> small_header(store.begin() + entry + rd32be(store.data() + entry + 4),
                                                    store.begin() + entry + rd32be(store.data() + entry + 4) + 0x40);
            const size_t mh = store.size();
            store.insert(store.end(), small_header.begin(), small_header.end());
            be32(store, mh + 8, 5);
            be32(store, mh + 12, 5);
            be32(store, map + 8, (uint32_t)(store.size() - map)); // the unused table, whose size the game takes from here
            store.insert(store.end(), table.begin(), table.end());
            store.resize(align16(store.size()), 0);
            for (uint32_t t = 0; t < 25; t++) {
                be32(store, map + 12 + 4 * t, (uint32_t)(store.size() - map));
                const uint8_t tag[8] = { 'S', 'L', 'I', 'D', 0, 0, 0x18, 0 };
                store.insert(store.end(), tag, tag + 8);
                for (size_t n16 = 0; n16 < 64 * 48; n16++) {
                    if (n16 % 16 == 0) store.insert(store.end(), 4, 0xFF);
                    const size_t x = (t % 5 * 64 + n16 % 64) * 3, y = ((4 - t / 5) * 48 + n16 / 64) * 3;
                    uint32_t c[3] = {};
                    for (size_t k = 0; k < 9; k++) {
                        const uint32_t v = texel(x + k % 3, y + k / 3);
                        c[0] += v >> 11; c[1] += (v >> 6) & 31; c[2] += (v >> 1) & 31;
                    }
                    const uint32_t v = ((c[0] + 4) / 9 << 11) | ((c[1] + 4) / 9 << 6) | ((c[2] + 4) / 9 << 1) | 1;
                    store.push_back((uint8_t)(v >> 8));
                    store.push_back((uint8_t)v);
                }
            }
            be32(store, map + 12 + 4 * 25, (uint32_t)(store.size() - map));
        }
        joined.resize(Mp1BgOffset, 0xFF);
        joined.insert(joined.end(), store.begin(), store.end());
        mp1_bg_present = true;
        fprintf(stderr, "[ultimate] MP1's board backgrounds: %u at ROM 0x%zX (%zu bytes)\n", boards, Mp1BgOffset, store.size());
    }
}

// The Bowser Bomb, MP2's item MP3 hasn't (patches/ultimate_items.c, item 21): MP2's 30x30 picture of it (directory 10,
// file 0x14F) made MP3's two sizes of item picture (24 a panel's big one, 16 its small one: directory 0x13, 0x18E and
// 0x1A2 are the Mushroom's), as a mainfs of one directory after the ROMs, which patches/ultimate_data.c opens as 0x300.
std::filesystem::path mpu_program_dir(); // ultimate_handoff.cpp
// Waluigi's and Daisy's steps in Move to the Music: their voices from MP3's own waves in the player's ROM. No sound files come
// with the game. A player's own ("assets/Waluigi Sounds/Waluigi 1.wav" to 5, Daisy's the same way) are played instead, coded
// as MP3's sounds are and put after the ROMs (engines/mp2's mpu_voices.h). Each has the same place, length and rate either
// way: the game's memory in a match is the same whether or not a player's copy has the files.
#include "mpu_pcm_code.h"
struct DanceClip { uint32_t at = 0, size = 0, rate = 0; };
static DanceClip clips[10];
static void dance_clips(std::vector<uint8_t>& rom) {
    constexpr uint32_t Bank = 0x1A56870, Table = Bank + 0x74, Frames = 1479, Rate = 16000;
    auto word = [&rom](size_t at) { return at + 4 <= rom.size() ? (uint32_t)(rom[at] << 24 | rom[at + 1] << 16 | rom[at + 2] << 8 | rom[at + 3]) : 0u; };
    auto book_of = [&](uint32_t n) {
        const uint32_t book = Table + word(Table + word(Table + n * 16 + 8) + 16), predictors = word(book + 4);
        std::vector<int16_t> b;
        if (word(book) == 2 && predictors > 0 && predictors <= 4) for (uint32_t i = 0; i < 16 * predictors; i++) b.push_back((int16_t)(word(book + 8 + 2 * i) >> 16));
        return b;
    };
    const std::vector<int16_t> b = book_of(0x12F);
    if (b.empty()) return;
    auto mp3s = [&](uint32_t n, size_t most) { // MP3's own wave, its first samples, at our rate
        const uint32_t wave = Table + word(Table + n * 16 + 8), size = word(wave + 4), at = Bank + word(Bank + 0x54) + word(wave), rate = word(Table + n * 16 + 4);
        const std::vector<int16_t> book = book_of(n);
        std::vector<int16_t> out;
        if (book.empty() || size > 0x20000 || (size_t)at + size > rom.size() || rate < 4000 || rate > 32000) return out;
        const std::vector<int16_t> in = mpu_pcm::decoded(&rom[at], size, book);
        const size_t count = std::min(in.size(), most);
        for (size_t i = 0; count > 1; i++) {
            const uint64_t pos = (uint64_t)i * rate * 256 / Rate;
            if ((pos >> 8) + 1 >= count) break;
            const double fade = std::min(1.0, double(count - (pos >> 8)) / 400); // (cut short, it ends without a click)
            out.push_back((int16_t)((in[pos >> 8] * int(256 - (pos & 255)) + in[(pos >> 8) + 1] * int(pos & 255)) / 256 * fade));
        }
        return out;
    };
    static constexpr struct { uint16_t wave, most; } Own[10] = { { 0x12F, 5000 }, { 0x108, 8200 }, { 0x129, 4100 }, { 0x12F, 9000 }, { 0x108, 5000 },
        { 0x10F, 9000 }, { 0x114, 8200 }, { 0x12A, 4700 }, { 0x130, 9600 }, { 0x130, 9600 } };
    for (int c = 0; c < 10; c++) {
        // (MP3's own always: the test builds' sound folders, which an update leaves where they are, made one player's ROM
        // another than the others', and a match with them never began)
        std::vector<int16_t> samples = mp3s(Own[c].wave, Own[c].most);
        samples.resize(Frames * 16, 0);
        const std::vector<uint8_t> data = mpu_pcm::coded(samples, b, (int)b.size() / 16);
        rom.resize((rom.size() + 15) & ~(size_t)15, 0);
        clips[c] = { (uint32_t)rom.size(), (uint32_t)data.size(), Rate };
        rom.insert(rom.end(), data.begin(), data.end());
        rom.resize((rom.size() + 0x1FFF) & ~(size_t)0xFFF, 0); // (the driver reads a little past)
    }
}
// Two of MP2's 525 sound waves are plain 16-bit samples (0x13F, a skateboard's wheels, and 0x17A, that goes round), which
// MP2's player takes as they are and MP3's can't: it decodes every wave, and those came out as hiss. They are coded here
// as all the others are, by the book of the wave named with each, and put after the ROMs.
struct PlainWave { uint32_t wave, like, at = 0, size = 0; int16_t state[16] = {}; };
static PlainWave plain[2] = { { 0x13F, 0x13D }, { 0x17A, 0x17C } };
static void plain_waves(std::vector<uint8_t>& rom) {
    constexpr uint32_t Bank = 0x2000000 + 0x190A090;
    if (rom.size() < Bank + 0x400000) return;
    auto word = [&rom](uint32_t at) { return at + 4 <= rom.size() ? (uint32_t)(rom[at] << 24 | rom[at + 1] << 16 | rom[at + 2] << 8 | rom[at + 3]) : 0u; };
    auto half = [&word](uint32_t at) { return (int16_t)(word(at) >> 16); };
    const uint32_t table = Bank + word(Bank + 0x48), samples = Bank + word(Bank + 0x54);
    for (PlainWave& p : plain) {
        const uint32_t wave = table + word(table + p.wave * 16 + 8), like = table + word(table + p.like * 16 + 8);
        const uint32_t size = word(wave + 4), book = table + word(like + 16), predictors = word(book + 4);
        if (word(wave + 8) >> 24 != 1 || size > 0x10000 || word(book) != 2 || predictors == 0 || predictors > 4) continue;
        std::vector<int16_t> in, b;
        for (uint32_t i = 0; i + 1 < size; i += 2) in.push_back(half(samples + word(wave) + i));
        for (uint32_t i = 0; i < 16 * predictors; i++) b.push_back(half(book + 8 + 2 * i));
        const std::vector<uint8_t> data = mpu_pcm::coded(in, b, (int)predictors);
        // (where it goes round, the 16 samples before its first are the decoder's start: those of the plain wave)
        const uint32_t loop = word(wave + 12), first = loop != 0 ? word(table + loop) & ~15u : 0;
        for (uint32_t i = 0; i < 16; i++) p.state[i] = first + i < in.size() ? in[first + i] : 0;
        rom.resize((rom.size() + 15) & ~(size_t)15, 0);
        p.at = (uint32_t)rom.size();
        p.size = (uint32_t)data.size();
        rom.insert(rom.end(), data.begin(), data.end());
        rom.resize((rom.size() + 0x1FFF) & ~(size_t)0xFFF, 0);
    }
}
// MP1's two banks of effects (the minigames' and the menus') have six such waves each: the splash of Piranha's Pursuit, on its
// rules page too, was a burst of hiss. Its own player reads its banks from here, so the bank's table of waves is put after
// the ROMs again, with these coded by the book of the wave named with each (the one that keeps them best), and what goes round
// given the decoder's start.
static void plain_waves1(std::vector<uint8_t>& rom) {
    struct Coded { uint32_t bank, wave, like; };
    static constexpr Coded Waves[] = {
        { 0x1832AE0, 0x19, 0xA3 }, { 0x1832AE0, 0xF6, 0xA3 }, { 0x1832AE0, 0xF7, 0xA3 }, { 0x1832AE0, 0xF8, 0xA3 }, { 0x1832AE0, 0xFA, 0x27 }, { 0x1832AE0, 0xFB, 0x27 },
        { 0x1BB8460, 0x00, 0x0E }, { 0x1BB8460, 0x01, 0x20 }, { 0x1BB8460, 0x13, 0x0B }, { 0x1BB8460, 0x1C, 0x0E }, { 0x1BB8460, 0x33, 0x2F }, { 0x1BB8460, 0x34, 0x35 },
    };
    auto word = [&rom](size_t at) { return at + 4 <= rom.size() ? (uint32_t)(rom[at] << 24 | rom[at + 1] << 16 | rom[at + 2] << 8 | rom[at + 3]) : 0u; };
    auto half = [&word](size_t at) { return (int16_t)(word(at) >> 16); };
    auto put = [&rom](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) rom[at + i] = (uint8_t)(v >> (24 - 8 * i)); };
    for (const uint32_t which : { 0x1832AE0u, 0x1BB8460u }) {
        const uint32_t bank = (uint32_t)Mp1Offset + which;
        if (word(bank) >> 16 != 0x5433) continue;
        const uint32_t head = bank + 4 + (word(bank) & 0xFFFF) * 8 + 4; // (the count of waves, their table's place and size, the samples' place)
        const uint32_t count = word(head), size = word(head + 8), samples = bank + word(head + 12);
        if (count == 0 || count > 0x400 || size > 0x20000) continue;
        const std::vector<uint8_t> was(rom.begin() + bank + word(head + 4), rom.begin() + bank + word(head + 4) + size);
        std::vector<uint8_t> loops;
        std::vector<uint32_t> puts; // (place in the table, what goes there)
        auto table = [&was](uint32_t at) { return at + 4 <= was.size() ? (uint32_t)(was[at] << 24 | was[at + 1] << 16 | was[at + 2] << 8 | was[at + 3]) : 0u; };
        const uint32_t end = (size + 15) & ~15u;
        for (const Coded& c : Waves) {
            if (c.bank != which || c.wave >= count || c.like >= count) continue;
            const uint32_t wave = table(c.wave * 16 + 8), book = table(table(c.like * 16 + 8) + 16), bytes = table(wave + 4), predictors = table(book + 4);
            if (table(wave + 8) >> 24 != 1 || bytes > 0x40000 || table(book) != 2 || predictors == 0 || predictors > 4) continue;
            std::vector<int16_t> in, b;
            for (uint32_t i = 0; i + 1 < bytes; i += 2) in.push_back(half((size_t)samples + table(wave) + i));
            for (uint32_t i = 0; i < 16 * predictors; i++) b.push_back((int16_t)(table(book + 8 + 2 * i) >> 16));
            const std::vector<uint8_t> data = mpu_pcm::coded(in, b, (int)predictors);
            rom.resize((rom.size() + 15) & ~(size_t)15, 0);
            puts.insert(puts.end(), { wave, (uint32_t)rom.size() - samples, wave + 4, (uint32_t)data.size(), wave + 8, table(wave + 8) & 0xFFFFFF, wave + 16, book });
            rom.insert(rom.end(), data.begin(), data.end());
            if (const uint32_t loop = table(wave + 12); loop != 0) {
                const uint32_t first = table(loop) & ~15u;
                puts.insert(puts.end(), { wave + 12, end + (uint32_t)loops.size() });
                for (uint32_t i = 0; i < 12; i++) loops.push_back(was[loop + i]);
                for (uint32_t i = 0; i < 16; i++) {
                    const uint16_t v = first + i < in.size() ? (uint16_t)in[first + i] : 0;
                    loops.push_back((uint8_t)(v >> 8));
                    loops.push_back((uint8_t)v);
                }
                loops.resize((loops.size() + 15) & ~(size_t)15, 0);
            }
        }
        if (puts.empty()) continue;
        rom.resize((rom.size() + 0x1FFF) & ~(size_t)0xFFF, 0);
        const uint32_t to = (uint32_t)rom.size();
        rom.insert(rom.end(), was.begin(), was.end());
        rom.resize(to + end, 0);
        rom.insert(rom.end(), loops.begin(), loops.end());
        for (size_t k = 0; k < puts.size(); k += 2) put(to + puts[k], puts[k + 1]);
        put(head + 4, to - bank);
        put(head + 8, end + (uint32_t)loops.size());
        rom.resize((rom.size() + 0x1FFF) & ~(size_t)0xFFF, 0);
    }
}
// mpu_sfx_plain(n, u32 out[12]): the wave, the one whose book it has, its place in the ROM, its size, its loop's 16
// samples; 0 past the last or not there.
extern "C" void mpu_sfx_plain(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t n = (uint32_t)ctx->r4;
    const gpr out = (gpr)(int32_t)ctx->r5;
    ctx->r2 = 0;
    if (n >= std::size(plain) || plain[n].at == 0) return;
    MEM_W(0, out) = plain[n].wave; MEM_W(4, out) = plain[n].like; MEM_W(8, out) = plain[n].at; MEM_W(12, out) = plain[n].size;
    for (int i = 0; i < 16; i++) MEM_H(16 + i * 2, out) = plain[n].state[i];
    ctx->r2 = 1;
}

// mpu_lab_no_music(): footage: MPU_LAB_NO_MUSIC=1 keeps every song silent, the effects as they are.
extern "C" void mpu_lab_no_music(uint8_t* rdram, recomp_context* ctx) {
    static const bool on = std::getenv("MPU_LAB_NO_MUSIC") != nullptr;
    _return<int32_t>(ctx, on);
}
// mpu_lab_sfx(n): tests: MPU_LAB_SFX=<effect>=<another> plays MP2's one in another's place (in hexadecimal).
extern "C" void mpu_lab_sfx(uint8_t* rdram, recomp_context* ctx) {
    static const char* asked = getenv("MPU_LAB_SFX");
    ctx->r2 = ctx->r4;
    if (asked == nullptr) return;
    char* then = nullptr;
    const long of = strtol(asked, &then, 16);
    if (*then == '=' && (long)(int32_t)ctx->r4 == of) ctx->r2 = (int32_t)strtol(then + 1, nullptr, 16);
}

// mpu_sfx_clip(n, u32 out[3]): Waluigi's (0 to 4) or Daisy's (5 to 9): its place in the ROM, size and rate; 0 not there.
extern "C" void mpu_sfx_clip(uint8_t* rdram, recomp_context* ctx) {
    const DanceClip& c = clips[(uint32_t)ctx->r4 % 10];
    const gpr out = (gpr)(int32_t)ctx->r5;
    MEM_W(0, out) = c.at; MEM_W(4, out) = c.size; MEM_W(8, out) = c.rate;
    ctx->r2 = c.at != 0;
}

static uint32_t bomb_fs = 0;
namespace {
    uint32_t be32(std::span<const uint8_t> rom, size_t at) { return at + 4 <= rom.size() ? rd32be(rom.data() + at) : 0; }

    std::vector<uint8_t> slide(std::span<const uint8_t> rom, size_t i, size_t len) {
        std::vector<uint8_t> out;
        out.reserve(len);
        i += 4;
        uint32_t word = 0;
        int bits = 0;
        auto at = [&](size_t k) -> uint8_t { return k < rom.size() ? rom[k] : 0; };
        while (out.size() < len) {
            if (bits == 0) { word = be32(rom, i); i += 4; bits = 32; }
            if (word & 0x80000000u) {
                out.push_back(at(i++));
            } else {
                uint32_t b = ((uint32_t)at(i) << 8) | at(i + 1);
                i += 2;
                uint32_t back = b & 0xFFF, count = b >> 12;
                count = count == 0 ? at(i++) + 0x12 : count + 2;
                int64_t p = (int64_t)out.size() - back;
                for (uint32_t k = 0; k < count; k++) {
                    int64_t q = p - 1 + k;
                    out.push_back(q >= 0 ? out[(size_t)q] : 0);
                }
            }
            word <<= 1;
            bits--;
        }
        out.resize(len);
        return out;
    }

    // LZ (type 1, decode.c; tools/mpfs.py lz): a flag byte a time, 1 a literal, 0 a 10-bit place in a 1 KB window
    // (starting at 958) and a 6-bit count + 3.
    std::vector<uint8_t> lz(std::span<const uint8_t> rom, size_t i, size_t len) {
        std::vector<uint8_t> out;
        out.reserve(len);
        uint8_t win[1024] = {};
        uint32_t wp = 958, flag = 0;
        auto at = [&](size_t k) -> uint8_t { return k < rom.size() ? rom[k] : 0; };
        while (out.size() < len) {
            flag >>= 1;
            if (!(flag & 0x100)) flag = 0xFF00 | at(i++);
            if (flag & 1) {
                uint8_t c = at(i++);
                out.push_back(c);
                win[wp] = c;
                wp = (wp + 1) & 0x3FF;
            } else {
                uint32_t b1 = at(i), b2 = at(i + 1);
                i += 2;
                uint32_t pos = b1 | ((b2 & 0xC0) << 2), n = (b2 & 0x3F) + 3;
                for (uint32_t k = 0; k < n && out.size() < len; k++) {
                    uint8_t c = win[(pos + k) & 0x3FF];
                    out.push_back(c);
                    win[wp] = c;
                    wp = (wp + 1) & 0x3FF;
                }
            }
        }
        return out;
    }

    // A file of a mainfs (MP1's or the joined MP3's), uncompressed (type 0), LZ (1) or slide (2-4); else empty.
    std::vector<uint8_t> fs_file_in(std::span<const uint8_t> rom, uint32_t fs, uint32_t dir, uint32_t file) {
        if (dir >= be32(rom, fs)) return {};
        uint32_t d = fs + be32(rom, fs + 4 + 4 * dir);
        if (file >= be32(rom, d)) return {};
        uint32_t f = d + be32(rom, d + 4 + 4 * file);
        uint32_t size = be32(rom, f), type = be32(rom, f + 4);
        if (type == 0 && f + 8 + size <= rom.size()) return std::vector<uint8_t>(rom.begin() + f + 8, rom.begin() + f + 8 + size);
        if (type == 1) return lz(rom, f + 8, size);
        if (type >= 2 && type <= 4) return slide(rom, f + 8, size);
        return {};
    }

    // A CI8 picture file of one picture (header 0x20, piece 0xC, pixels, RGBA5551 palette) at size n by n.
    std::vector<uint8_t> smaller(const std::vector<uint8_t>& in, uint32_t n) {
        if (in.size() < 0x2C) return {};
        const uint32_t pal = rd32be(in.data() + 0xC), pix = rd32be(in.data() + 0x20);
        const uint32_t w = in[0x24] << 8 | in[0x25], h = in[0x26] << 8 | in[0x27], colours = in[0x1A];
        if (in[0x19] != 8 || pix + w * h > in.size() || pal + colours * 2 > in.size() || w == 0 || h == 0) return {};
        std::vector<uint8_t> out(in.begin(), in.begin() + 0x2C);
        be32(out, 0xC, 0x2C + n * n);
        out[0x14] = out[0x16] = out[0x24] = out[0x26] = 0;
        out[0x15] = out[0x17] = out[0x25] = out[0x27] = (uint8_t)n;
        out[0x28] = out[0x2A] = 0;
        out[0x29] = out[0x2B] = (uint8_t)(n / 2);
        auto colour = [&](uint32_t c) { return (uint32_t)(in[pal + 2 * c] << 8 | in[pal + 2 * c + 1]); };
        int clear = 0;
        for (uint32_t c = 0; c < colours; c++) if (!(colour(c) & 1)) { clear = (int)c; break; }
        for (uint32_t y = 0; y < n; y++) {
            for (uint32_t x = 0; x < n; x++) {
                // the mean of what the new pixel covers, then the nearest of the picture's own colours
                double r = 0, g = 0, b = 0, solid = 0, all = 0;
                for (uint32_t j = y * h / n; j < h && j * n < (y + 1) * h; j++) {
                    for (uint32_t i = x * w / n; i < w && i * n < (x + 1) * w; i++) {
                        const double sx = std::min((x + 1.0) * w / n, i + 1.0) - std::max((double)x * w / n, (double)i);
                        const double sy = std::min((y + 1.0) * h / n, j + 1.0) - std::max((double)y * h / n, (double)j);
                        const uint32_t p = in[pix + j * w + i], c = p < colours ? colour(p) : 0;
                        const double s = std::max(0.0, sx) * std::max(0.0, sy);
                        all += s;
                        if (!(c & 1)) continue;
                        solid += s; r += s * (c >> 11); g += s * (c >> 6 & 31); b += s * (c >> 1 & 31);
                    }
                }
                int best = clear;
                if (solid * 2 > all) {
                    double least = 1e9;
                    for (uint32_t k = 0; k < colours; k++) {
                        const uint32_t c = colour(k);
                        if (!(c & 1)) continue;
                        const double dr = (c >> 11) - r / solid, dg = (c >> 6 & 31) - g / solid, db = (c >> 1 & 31) - b / solid;
                        if (dr * dr + dg * dg + db * db < least) { least = dr * dr + dg * dg + db * db; best = (int)k; }
                    }
                }
                out.push_back((uint8_t)best);
            }
        }
        out.insert(out.end(), in.begin() + pal, in.begin() + pal + colours * 2);
        return out;
    }

    // The shop space's tile (MP1's boards), black and white: half Toad, drawn for this, and half MP2's Bowser space without
    // its red, in the rim of MP3's tile. The whole map's small one is the same made smaller. (The tiles are upside down in
    // the ROMs, and this one has to be too.)
    std::vector<uint8_t> shop_tile(const std::vector<uint8_t>& rom, bool small) {
        static const uint16_t toad[32] = {
            0x0000, // ................
            0x0000, // ................
            0x0000, // ................
            0x0000, // ................
            0x000F, // ............####
            0x007F, // .........#######
            0x01FF, // .......#########
            0x03F8, // ......#######...
            0x07F0, // .....#######....
            0x07E0, // .....######.....
            0x0FE0, // ....#######.....
            0x0FE0, // ....#######.....
            0x0FF0, // ....########....
            0x08F8, // ....#...#####...
            0x087F, // ....#....#######
            0x087F, // ....#....#######
            0x087F, // ....#....#######
            0x08FF, // ....#...########
            0x07FF, // .....###########
            0x07E0, // .....######.....
            0x039F, // ......###..#####
            0x017F, // .......#.#######
            0x006F, // .........##.####
            0x006F, // .........##.####
            0x006F, // .........##.####
            0x006F, // .........##.####
            0x007F, // .........#######
            0x007F, // .........#######
            0x003F, // ..........######
            0x001F, // ...........#####
            0x0000, // ................
            0x0000, // ................
        };
        const std::vector<uint8_t> in = fs_file_in(rom, 0x557E20, 0x13, 0x218);
        const std::vector<uint8_t> bowser = fs_file_in(rom, Mp2Offset + 0x41DD30, 10, 0x3B);
        if (in.size() < size_t(16 + 16 * 32 * 4) || bowser.size() < size_t(16 + 32 * 32 * 4)) return {};
        uint8_t v[32][32][2]; // grey, alpha
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            const uint8_t* p = &in[16 + (y * 16 + (x < 16 ? x : 31 - x)) * 4];
            const int r = p[0], g = p[1], b = p[2];
            const double cx = std::abs(x - 15.5), cy = std::abs(y - 15.5);
            int c = 8;
            if (std::max(cx, cy) >= 13.2 || cx + cy >= 18.6) c = r > 200 && g > 200 && b > 150 && b < 240 && r >= g - 10 ? 255 : (r + g + b) / 5;
            else if (x == 16 || std::max(cx, cy) > 12.2 || cx + cy > 17.4) c = 8;
            else if (x < 16) c = toad[31 - y] >> (15 - x) & 1 ? 255 : 8;
            else {
                const uint8_t* q = &bowser[16 + (y * 32 + x) * 4];
                if (q[3] > 200) c = int(8 + 247 * std::clamp((q[0] - 60) / 130.0, 0.0, 1.0));
                if (31 - y <= 8 && x <= 20) c = 255; // (no notch between his head and Toad's)
            }
            v[y][x][0] = uint8_t(c);
            v[y][x][1] = p[3];
        }
        const int n = small ? 8 : 32, k = 32 / n;
        std::vector<uint8_t> out(16 + n * n * 4, 0);
        be32(out, 0, 4); be32(out, 4, 32); be32(out, 8, uint32_t(n)); be32(out, 12, uint32_t(n));
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
            int c = 0, a = 0;
            for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) { c += v[y * k + j][x * k + i][0]; a += v[y * k + j][x * k + i][1]; }
            for (int i = 0; i < 3; i++) out[16 + (y * n + x) * 4 + i] = uint8_t(c / (k * k));
            out[16 + (y * n + x) * 4 + 3] = uint8_t(a / (k * k));
        }
        return out;
    }
    // MP1's mushroom space: its picture goes to its very sides, where a space's square cuts it (its right outline was gone).
    // Its own, 30 wide, with a clear column at each side, as every other space's has. Empty without MP1.
    // A character's space of the duel boards in black and white: the second player's, where both play the same character.
    std::vector<uint8_t> grey_tile(const std::vector<uint8_t>& rom, int chr) {
        std::vector<uint8_t> out = fs_file_in(rom, 0x557E20, 0x13, 0x231 + chr);
        if (out.size() < size_t(16 + 32 * 32)) return out;
        for (size_t i = 16; i + 1 < out.size() - 32 * 32; i += 2) { // (its colours come first)
            const int c = out[i] << 8 | out[i + 1], g = ((c >> 11 & 31) * 77 + (c >> 6 & 31) * 150 + (c >> 1 & 31) * 29) >> 8;
            const int to = g << 11 | g << 6 | g << 1 | (c & 1);
            out[i] = uint8_t(to >> 8); out[i + 1] = uint8_t(to);
        }
        return out;
    }
    // The duel boards' reverse space (a square of 256 colours) in the eight-sided frame of a party board's "?" space.
    std::vector<uint8_t> reverse_tile(const std::vector<uint8_t>& rom, bool small) {
        const std::vector<uint8_t> frame = fs_file_in(rom, 0x557E20, 0x13, 0x21F), in = fs_file_in(rom, 0x557E20, 0x13, 0x22F);
        if (frame.size() < size_t(16 + 16 * 32 * 4) || in.size() < size_t(16 + 512 + 32 * 32)) return {};
        uint8_t v[32][32][4];
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            const uint8_t* p = &frame[16 + (y * 16 + (x < 16 ? x : 31 - x)) * 4];
            const double cx = std::abs(x - 15.5), cy = std::abs(y - 15.5);
            for (int c = 0; c < 4; c++) v[y][x][c] = p[c];
            if (std::max(cx, cy) >= 13.2 || cx + cy >= 18.6) continue;
            const int fx = std::clamp(int(16 + (x - 15.5) * 1.12), 3, 28), fy = std::clamp(int(16 + (y - 15.5) * 1.12), 3, 28);
            const uint8_t* q = &in[16 + in[16 + 512 + fy * 32 + fx] * 2];
            const int color = q[0] << 8 | q[1];
            v[y][x][0] = uint8_t((color >> 11 & 31) * 255 / 31); v[y][x][1] = uint8_t((color >> 6 & 31) * 255 / 31); v[y][x][2] = uint8_t((color >> 1 & 31) * 255 / 31);
            v[y][x][3] = 255;
        }
        const int n = small ? 8 : 32, k = 32 / n;
        std::vector<uint8_t> out(16 + n * n * 4, 0);
        be32(out, 0, 4); be32(out, 4, 32); be32(out, 8, uint32_t(n)); be32(out, 12, uint32_t(n));
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) for (int c = 0; c < 4; c++) {
            int sum = 0;
            for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) sum += v[y * k + j][x * k + i][c];
            out[16 + (y * n + x) * 4 + c] = uint8_t(sum / (k * k));
        }
        return out;
    }
    std::vector<uint8_t> mushroom_tile(const std::vector<uint8_t>& rom) {
        const std::vector<uint8_t> in = fs_file_in(rom, Mp1Offset + 0x31C7E0, 10, 0x43);
        if (in.size() < 16 + 32 * 32 * 4 || rd32be(in.data() + 8) != 32 || rd32be(in.data() + 12) != 32) return {};
        std::vector<uint8_t> out(in.begin(), in.begin() + 16);
        out.resize(16 + 32 * 32 * 4, 0);
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            const int from = x == 0 ? 0 : x == 31 ? 31 : int((x - 0.5f) * 32 / 30);
            for (int c = 0; c < 4; c++) out[16 + (y * 32 + x) * 4 + c] = c == 3 && (x == 0 || x == 31) ? 0 : in[16 + (y * 32 + from) * 4 + c];
        }
        return out;
    }
    // The bomb among the item minigames' pictures (MP3's directory 0x21, 32x32 each): their sheet of sixteen (file 0x2C)
    // with it in one's place, one's own file (0x2D on), and its badge on the rules' screen (directory 0x17, the
    // Mushroom's model 0x38, whose picture is 32-bit). Whose place it takes: mpu_item_list.
    std::vector<uint8_t> bomb_badge(std::vector<uint8_t> in, const std::vector<uint8_t>& bomb) {
        const uint32_t pal = bomb.size() < 0x2C ? 0 : rd32be(bomb.data() + 0xC), pix = pal ? rd32be(bomb.data() + 0x20) : 0;
        const uint32_t w = pal ? bomb[0x24] << 8 | bomb[0x25] : 0, h = pal ? bomb[0x26] << 8 | bomb[0x27] : 0;
        static const uint8_t head[] = { 0x27, 0x20, 0x00, 0x20, 0x00, 0x20, 0x00, 0x00, 0x10, 0x00 };
        const auto at = std::search(in.begin(), in.end(), std::begin(head), std::end(head));
        if (!pal || w > 32 || h > 32 || pix + w * h > bomb.size() || in.end() - at < 10 + 4096) return {};
        uint8_t* to = &*at + 10;
        std::fill(to, to + 4096, 0);
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
            const uint32_t c = pal + 2 * bomb[pix + y * w + x];
            if (c + 1 >= bomb.size()) continue;
            const uint32_t v = bomb[c] << 8 | bomb[c + 1];
            uint8_t* p = to + ((y + (32 - h) / 2) * 32 + x + (32 - w) / 2) * 4;
            p[0] = uint8_t((v >> 11) * 255 / 31); p[1] = uint8_t((v >> 6 & 31) * 255 / 31); p[2] = uint8_t((v >> 1 & 31) * 255 / 31); p[3] = v & 1 ? 255 : 0;
        }
        return in;
    }
    std::vector<uint8_t> bomb_file(std::vector<uint8_t> in, const std::vector<uint8_t>& bomb, uint32_t at) {
        const uint32_t pal = in.size() < 0x20 ? 0 : rd32be(in.data() + 0xC);
        const uint32_t bpal = bomb.size() < 0x2C ? 0 : rd32be(bomb.data() + 0xC), bpix = bpal ? rd32be(bomb.data() + 0x20) : 0;
        const uint32_t w = bpal ? bomb[0x24] << 8 | bomb[0x25] : 0, h = bpal ? bomb[0x26] << 8 | bomb[0x27] : 0;
        if (!pal || !bpal || at + 1024 > pal || pal > in.size() || w > 32 || h > 32 || bpix + w * h > bomb.size()) return {};
        const bool sheet = pal > 0x1000;
        if (!sheet) in.resize(pal); // (its own colours are not needed)
        uint32_t used = (uint32_t)(in.size() - pal) / 2;
        if (used == 0) { in.push_back(0); in.push_back(0); used = 1; }
        std::fill(in.begin() + at, in.begin() + at + 1024, 0); // (0 is the clear one)
        std::vector<int> as(256, -1);
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
            const uint32_t c = bomb[bpix + y * w + x];
            if (bpal + 2 * c + 1 >= bomb.size()) continue;
            const uint32_t v = bomb[bpal + 2 * c] << 8 | bomb[bpal + 2 * c + 1];
            if (!(v & 1)) continue;
            if (as[c] < 0 && used < 255) {
                in.push_back(uint8_t(v >> 8));
                in.push_back(uint8_t(v));
                as[c] = (int)used++;
            } else if (as[c] < 0) { // no room for more colours: the nearest one
                int best = 1 << 30;
                for (uint32_t k = 1; k < used; k++) {
                    const uint32_t q = in[pal + 2 * k] << 8 | in[pal + 2 * k + 1];
                    if (!(q & 1)) continue;
                    const int r = int(q >> 11) - int(v >> 11), g = int(q >> 6 & 31) - int(v >> 6 & 31), b = int(q >> 1 & 31) - int(v >> 1 & 31);
                    if (r * r + g * g + b * b < best) { best = r * r + g * g + b * b; as[c] = (int)k; }
                }
            }
            in[at + (y + (32 - h) / 2) * 32 + x + (32 - w) / 2] = uint8_t(as[c]);
        }
        in[0x1A] = uint8_t(used);
        return in;
    }
    // ---- The three games' logos for the boards' wheels (patches/ultimate_roulette.c): sprites of one size, 32 bits a
    // pixel, files 40 (MP1), 41 (MP2) and 42 (MP3) of the mainfs below. MP1's is its title's picture (directory 9, 0x72,
    // its mask 0x73) and MP3's its title's (directory 0x10, 2). MP2's is painted on its title's background (picture 0x3E
    // of its store at 0x1164160, coded as MP3's: MP3's own decoder reads it here, in a memory of its own).
    std::vector<uint8_t> title_background(const std::vector<uint8_t>& joined, size_t store, uint32_t number) {
        const auto word = [&](size_t at) -> uint32_t { return at + 4 <= joined.size() ? rd32be(joined.data() + at) : 0; };
        const size_t entry = store + word(store + 4 + 4 * number);
        const uint32_t n = word(entry);
        if (number >= word(store) || n != 25 + 3) return {};
        std::vector<uint64_t> memory(0x800000 / 8, 0);
        uint8_t* rdram = reinterpret_cast<uint8_t*>(memory.data());
        const auto put = [&](uint32_t to, size_t from, size_t size) {
            for (size_t k = 0; k < size && from + k < joined.size(); k++) rdram[(to + k) ^ 3] = joined[from + k];
        };
        put(0x400, 0x1000, 0xC0000); // the game's own code and tables
        constexpr uint32_t Table = 0x500000, Tile = 0x540000, Pixels = 0x600000, Work = 0x610000;
        recomp_context ctx{};
        ctx.f_odd = &ctx.f0.u32h;
        const auto run = [&](void (*f)(uint8_t*, recomp_context*), uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
            const auto at = [](uint32_t v) { return (gpr)(int64_t)(int32_t)v; };
            ctx.r29 = at(0x80700000); ctx.r4 = at(a); ctx.r5 = at(b); ctx.r6 = at(c); ctx.r7 = at(d);
            f(rdram, &ctx);
        };
        const uint32_t table = word(entry + 8), table_end = word(entry + 12);
        if (table_end <= table || table_end - table > 0x20000 || word(entry + table) != 0x4856512D) return {};
        put(Table, entry + table, table_end - table);
        run(hvqMpsInit1, 0xFF, 0, 0, 0);
        run(hvqMpsDecodeStart1, 0x80000000 | Table, 0, 0, 0);
        std::vector<uint8_t> out(320 * 240 * 3);
        for (uint32_t t = 0; t < 25; t++) {
            const uint32_t from = word(entry + 12 + 4 * t), to = word(entry + 16 + 4 * t);
            if (to <= from || to - from > 0x8000 || word(entry + from) != 0x48565153) return {}; // "HVQS"
            put(Tile, entry + from, to - from);
            run(hvqMpsDecode1, 0x80000004 | Tile, 0x80000000 | Pixels, 0x40, 0x80000000 | Work);
            for (uint32_t y = 0; y < 48; y++) for (uint32_t x = 0; x < 64; x++) {
                const uint32_t p = Pixels + (y * 64 + x) * 2, c = rdram[p ^ 3] << 8 | rdram[(p + 1) ^ 3];
                uint8_t* o = &out[(((4 - t / 5) * 48 + y) * 320 + t % 5 * 64 + x) * 3]; // (the lowest row first)
                for (int s : { 11, 6, 1 }) { const uint32_t k = c >> s & 31; *o++ = uint8_t(k << 3 | k >> 2); }
            }
        }
        return out;
    }
    // MP2's, cut out of the white cloud it stands on (at 28, 29 of the picture, 262x82), RGBA.
    std::vector<uint8_t> mp2_logo(const std::vector<uint8_t>& back) {
        constexpr int W = 262, H = 82;
        if (back.empty()) return {};
        std::vector<uint8_t> out(W * H * 4, 0);
        std::vector<char> light(W * H), soft(W * H), open(W * H);
        std::vector<int> all, edge;
        for (int k = 0; k < W * H; k++) {
            const int x = k % W, y = k / W;
            const uint8_t* q = &back[((y + 29) * 320 + x + 28) * 3];
            const int high = std::max({ q[0], q[1], q[2] }), low = std::min({ q[0], q[1], q[2] });
            std::copy_n(q, 3, &out[k * 4]);
            light[k] = low > 145;
            soft[k] = (high - low < 62 && high > 105) || low > 150; // the cloud and the letters' shadow on it
            all.push_back(k);
            if (x == 0 || y == 0 || x == W - 1 || y == H - 1) edge.push_back(k);
        }
        const auto flood = [&](const std::vector<int>& from, const std::vector<char>& through) {
            std::vector<char> got(W * H, 0);
            std::vector<int> next;
            const auto take = [&](int k) { if (through[k] && !got[k]) { got[k] = 1; next.push_back(k); } };
            for (int k : from) take(k);
            while (!next.empty()) {
                const int k = next.back(), x = k % W, y = k / W;
                next.pop_back();
                if (x > 0) take(k - 1);
                if (x < W - 1) take(k + 1);
                if (y > 0) take(k - W);
                if (y < H - 1) take(k + W);
            }
            return got;
        };
        int first = 40 * W + 4;
        while (first < 40 * W + 60 && !light[first]) first++;
        const std::vector<char> cloud = flood({ first }, light);
        for (int k : all) open[k] = !cloud[k];
        const std::vector<char> outside = flood(edge, open);
        std::vector<int> cloudy;
        for (int k : all) { if (cloud[k]) cloudy.push_back(k); if (outside[k]) soft[k] = 0; }
        const std::vector<char> pale = flood(cloudy, soft);
        for (int k : all) open[k] = !outside[k] && !pale[k];
        for (int k : all) {
            if (!open[k]) continue;
            const std::vector<char> piece = flood({ k }, open);
            const bool letters = std::count(piece.begin(), piece.end(), 1) >= 150;
            for (int j : all) if (piece[j]) { open[j] = 0; out[j * 4 + 3] = letters ? 255 : 0; }
        }
        return out;
    }
    // A picture (RGBA) as the wheel's sprite: what is not clear of it, as large as LogoW x LogoH takes, in the middle.
    std::vector<uint8_t> logo_file(const std::vector<uint8_t>& in, int w, int h) {
        constexpr int LogoW = 216, LogoH = 60;
        int l = w, t = h, r = 0, b = 0;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (in.size() == size_t(w) * h * 4 && in[(y * w + x) * 4 + 3] > 24) {
            l = std::min(l, x); r = std::max(r, x + 1); t = std::min(t, y); b = std::max(b, y + 1);
        }
        if (l >= r) return {};
        const double k = std::max(double(r - l) / LogoW, double(b - t) / LogoH);
        const double left = (l + r) / 2.0 - k * LogoW / 2, top = (t + b) / 2.0 - k * LogoH / 2;
        std::vector<uint8_t> out(0x2C + LogoW * LogoH * 4, 0);
        be32(out, 0, 0x20); be32(out, 4, 0x2C); be32(out, 8, 0x2C); be32(out, 0xC, (uint32_t)out.size());
        be32(out, 0x10, 0x10000); be32(out, 0x14, LogoW << 16 | LogoH); be32(out, 0x18, 0x200000);
        be32(out, 0x20, 0x2C); be32(out, 0x24, LogoW << 16 | LogoH); be32(out, 0x28, LogoW / 2 << 16 | LogoH / 2);
        for (int y = 0; y < LogoH; y++) for (int x = 0; x < LogoW; x++) {
            double sum[4] = {}, area = 0;
            const double x0 = left + k * x, y0 = top + k * y, x1 = x0 + k, y1 = y0 + k;
            for (int j = (int)std::floor(y0); j < y1; j++) for (int i = (int)std::floor(x0); i < x1; i++) {
                const double part = (std::min(x1, i + 1.0) - std::max(x0, (double)i)) * (std::min(y1, j + 1.0) - std::max(y0, (double)j));
                area += part;
                if (part <= 0 || i < 0 || j < 0 || i >= w || j >= h) continue;
                const uint8_t* q = &in[(size_t(j) * w + i) * 4];
                for (int c = 0; c < 3; c++) sum[c] += part * q[3] * q[c];
                sum[3] += part * q[3];
            }
            uint8_t* o = &out[0x2C + (y * LogoW + x) * 4];
            for (int c = 0; c < 3; c++) o[c] = sum[3] > 0 ? (uint8_t)std::min(255.0, sum[c] / sum[3] + 0.5) : 0;
            o[3] = area > 0 ? (uint8_t)std::min(255.0, sum[3] / area + 0.5) : 0;
        }
        return out;
    }
    // The program's own sign for a game whose logo isn't there (no ROM of it): "MARIO PARTY n" in white. No logo comes with it.
    std::vector<uint8_t> plain_sign(int game) {
        std::ifstream f(mpu_program_dir() / "assets" / "ultimate" / ("wheel_mp" + std::to_string(game) + ".png"), std::ios::binary);
        const std::vector<uint8_t> file((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        int w = 0, h = 0, n = 0;
        stbi_uc* pixels = file.empty() ? nullptr : stbi_load_from_memory(file.data(), (int)file.size(), &w, &h, &n, 4);
        if (!pixels) return {};
        const std::vector<uint8_t> in(pixels, pixels + size_t(w) * h * 4);
        stbi_image_free(pixels);
        return logo_file(in, w, h);
    }
    // The logo in the player's own ROM of the game, read as the program starts; nothing of it is kept on the disk.
    std::vector<uint8_t> title_logo(const std::vector<uint8_t>& joined, int game) {
        if (game == 2) return logo_file(mp2_logo(title_background(joined, Mp2Offset + 0x1164160, 0x3E)), 262, 82);
        std::vector<uint8_t> in = game == 3 ? fs_file_in(joined, 0x557E20, 0x10, 2) : present[1] ? fs_file_in(joined, Mp1Offset + 0x31C7E0, 9, 0x72) : std::vector<uint8_t>();
        if (in.size() < 0x2C || in[0x19] != 32) return {};
        const int w = in[0x24] << 8 | in[0x25], h = in[0x26] << 8 | in[0x27];
        if (in.size() < 0x2C + size_t(w) * h * 4) return {};
        if (game == 1) {
            const std::vector<uint8_t> mask = fs_file_in(joined, Mp1Offset + 0x31C7E0, 9, 0x73);
            if (mask.size() < 0x2C + size_t(w) * h) return {};
            for (int k = 0; k < w * h; k++) in[0x2C + k * 4 + 3] = mask[0x2C + k];
        }
        return logo_file(std::vector<uint8_t>(in.begin() + 0x2C, in.begin() + 0x2C + size_t(w) * h * 4), w, h);
    }
    int costumes_made = 0;
    void append_bomb(std::vector<uint8_t>& joined) {
        const std::vector<uint8_t> picture = fs_file_in(joined, Mp2Offset + 0x41DD30, 10, 0x14F);
        const std::vector<uint8_t> files[10] = { smaller(picture, 24), smaller(picture, 16), shop_tile(joined, false), shop_tile(joined, true),
            fs_file_in(joined, Mp2Offset + 0x41DD30, 10, 0x39), fs_file_in(joined, Mp2Offset + 0x41DD30, 10, 0x57), // (MP2's black star)
            bomb_file(fs_file_in(joined, 0x557E20, 0x21, 0x2C), picture, 0x1B0 + 13 * 1024), bomb_file(fs_file_in(joined, 0x557E20, 0x21, 0x2C), picture, 0x1B0 + 14 * 1024),
            bomb_file(fs_file_in(joined, 0x557E20, 0x21, 0x3C), picture, 0x2C), bomb_badge(fs_file_in(joined, 0x557E20, 0x17, 0x38), picture) };
        if (files[0].empty() || files[1].empty()) return;
        // From file 10: Waluigi's five costumes, then Daisy's, each the high, the medium and the low model.
        std::vector<std::vector<uint8_t>> all(files, files + 10);
        const auto start = std::chrono::steady_clock::now();
        const auto read = [&joined](int game, int dir, int file) { return fs_file_in(joined, game == 2 ? Mp2Offset + 0x41DD30 : 0x557E20, dir, file); };
        costumes_made = 0;
        for (int k = 0; k < 30; k++) {
            all.push_back(mpu_costumes_made::made(6 + k / 15, 1 + k % 15 / 3, k % 3, read));
            if (!all.back().empty()) costumes_made++;
            if (const char* to = std::getenv("MPU_LAB_COSTUME_FILES")) std::ofstream(std::string(to) + std::to_string(k) + ".hmf", std::ios::binary).write((const char*)all.back().data(), all.back().size()); // (tests)
        }
        fprintf(stderr, "[ultimate] Waluigi's and Daisy's costumes: %d of 30 models made, %d ms\n", costumes_made, (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
        for (int game = 1; game <= 3; game++) { // 40, 41, 42
            all.push_back(title_logo(joined, game));
            if (all.back().empty()) all.back() = plain_sign(game);
        }
        all.push_back(mushroom_tile(joined)); // 43
        all.push_back(reverse_tile(joined, false)); all.push_back(reverse_tile(joined, true)); // 44, 45
        for (int k = 0; k < 8; k++) all.push_back(grey_tile(joined, k)); // 46 to 53
        const int count = (int)all.size();
        std::vector<uint8_t> fs(8 + 4 + 4 * count, 0); // one directory at 8
        be32(fs, 0, 1); be32(fs, 4, 8);
        be32(fs, 8, count);
        for (int k = 0; k < count; k++) {
            be32(fs, 12 + 4 * k, (uint32_t)fs.size() - 8);
            const size_t at = fs.size();
            fs.resize(at + 8);
            be32(fs, at, (uint32_t)all[k].size()); // uncompressed
            fs.insert(fs.end(), all[k].begin(), all[k].end());
            fs.resize((fs.size() + 3) & ~(size_t)3, 0);
        }
        joined.resize(align16(joined.size()), 0xFF);
        bomb_fs = (uint32_t)joined.size();
        joined.insert(joined.end(), fs.begin(), fs.end());
        joined.resize(align16(joined.size()) + 0x100, 0xFF);
    }
}
bool mpu_costumes_ready() { return costumes_made == 30; } // ultimate_ui.cpp
// mpu_bomb_fs(): its ROM place, 0 without MP2.
extern "C" void mpu_bomb_fs(uint8_t* rdram, recomp_context* ctx) {
    _return<s32>(ctx, (s32)bomb_fs);
}
// mpu_bomb_set(sprite, use): the small picture's sprite, and what choosing the item does (us.toml's hooks where the game
// looks an item's up in tables that end at 20).
// mpu_bomb_slot(k): which of the coming item minigame's five items is the bomb, -1 none (any more). It says which item
// it stood in for, 0 if none.
static int bomb_slot = -1, bomb_stand = 0;
static void file_remap(uint32_t from, uint32_t to);
extern "C" void mpu_bomb_slot(uint8_t* rdram, recomp_context* ctx) {
    const int slot = _arg<0, s32>(rdram, ctx);
    _return<s32>(ctx, bomb_stand);
    bomb_slot = slot;
    if (bomb_stand) {
        file_remap(0x21002C, 0);
        file_remap(0x21002D + bomb_stand, 0);
        file_remap(bomb_stand == 13 ? 0x170043 : 0x170046, 0);
    }
    bomb_stand = 0;
}
// The five are chosen: the Bowser Suit (13) is Baby Bowser's and the Magic Lamp (14) Toad's, so one of them is not there.
// (With an Item Pool, the ones not in it give their places to others, whose pictures the minigame loads by their numbers.)
static uint32_t items_out = 0; // mpu_items_out(out): a bit for each item a party's host took out (patches/ultimate_items.c)
extern "C" void mpu_items_out(uint8_t* rdram, recomp_context* ctx) {
    items_out = (uint32_t)_arg<0, s32>(rdram, ctx);
}
static bool item_in(int item) { return !(items_out >> (item == 21 ? 19 : item) & 1); }
// One of `from` in the pool, but none of `had`; drawn by the game's own dice (as they stand), so every copy online draws the same.
static int item_of(uint8_t* rdram, std::vector<int> from, const std::vector<int>& had, int salt) {
    std::erase_if(from, [](int i) { return !item_in(i); });
    std::vector<int> fresh = from;
    std::erase_if(fresh, [&](int i) { return std::find(had.begin(), had.end(), i) != had.end(); });
    const std::vector<int>& of = fresh.empty() ? from : fresh;
    if (of.empty()) return -1;
    uint32_t n = (uint32_t)MEM_W(0, (gpr)(int32_t)0x80097650) + 0x9E3779B9u * (salt + 1);
    n ^= n >> 15; n *= 0x2C1B3C6Du; n ^= n >> 12;
    return of[n % of.size()];
}
// What Toad or Baby Bowser gives on an item space (func_800F76A4, three at most, -1 the end; its argument 1: a rare one,
// which it names): each not in the pool is another of his, else any.
extern "C" void mpu_item_three(uint8_t* rdram, recomp_context* ctx) {
    if (!items_out) return;
    const gpr list = (gpr)(int32_t)0x80105630, rare = (gpr)(int32_t)0x8010565C;
    const bool toad = MEM_W(0, (gpr)(int32_t)0x80105654) != 0;
    const std::vector<int> his = toad ? std::vector<int>{ 0, 1, 12, 8, 5, 10, 14, 4 } : std::vector<int>{ 1, 6, 7, 5, 11, 13, 2, 3, 9 };
    std::vector<int> had;
    for (int i = 0; i < 3; i++) {
        const int item = MEM_W(i * 4, list);
        if (item < 0) break;
        if (item_in(item)) { had.push_back(item); continue; }
        int to = item >= 15 && item <= 18 ? item_of(rdram, { 15, 16, 17 }, had, i) : -1; // (the watch is one a game)
        if (to < 0) to = item_of(rdram, his, had, i);
        if (to < 0) to = item_of(rdram, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 21 }, had, i);
        if (to < 0) to = item_of(rdram, { 15, 16, 17 }, had, i);
        if (to < 0) { had.push_back(item); continue; }
        had.push_back(to);
        MEM_W(i * 4, list) = to;
        if (ctx->r4 == 1) {
            MEM_W(0, rare) = to;
            if (to < 15 || to > 18) ctx->r4 = 0; // (only the rare ones have their words)
        }
    }
}
static void items_in_pool(uint8_t* rdram) {
    const gpr list = (gpr)(int32_t)0x800A11D0, own = (gpr)(int32_t)0x8010D40C;
    std::vector<int> had;
    if (bomb_stand) had.push_back(bomb_stand);
    for (int i = 0; i < 5; i++) if (i != bomb_slot && item_in(MEM_HU(i * 2, list))) had.push_back(MEM_HU(i * 2, list));
    for (int i = 0; items_out && i < 5; i++) {
        if (i == bomb_slot || item_in(MEM_HU(i * 2, list))) continue;
        const int to = item_of(rdram, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 }, had, i);
        if (to < 0 || to == bomb_stand) continue;
        had.push_back(to);
        MEM_H(i * 2, list) = to;
        MEM_B(i, own) = to;
    }
}
extern "C" void mpu_item_list(uint8_t* rdram) {
    const gpr list = (gpr)(int32_t)0x800A11D0, own = (gpr)(int32_t)0x8010D40C;
    if (bomb_slot < 0 || bomb_slot > 4) { items_in_pool(rdram); return; }
    if (!bomb_stand) {
        bool lamp = false;
        for (int i = 0; i < 5; i++) lamp |= MEM_HU(i * 2, list) == 14;
        bomb_stand = lamp ? 13 : 14;
        file_remap(0x21002C, bomb_stand == 13 ? 0x03000006 : 0x03000007);
        file_remap(0x21002D + bomb_stand, 0x03000008);
        file_remap(bomb_stand == 13 ? 0x170043 : 0x170046, 0x03000009);
    }
    MEM_H(bomb_slot * 2, list) = bomb_stand;
    MEM_B(bomb_slot, own) = bomb_stand;
    items_in_pool(rdram);
}
extern "C" int32_t mpu_bomb_sprite = 0, mpu_bomb_use = 0;
extern "C" int32_t mpu_hidden_said = 0; // (patches/ultimate_items.c: the words for a hidden block's items, then the bomb's picture)
extern "C" void mpu_hidden_words(uint8_t* rdram, recomp_context* ctx) { mpu_hidden_said = (int32_t)ctx->r4; }
extern "C" void mpu_bomb_set(uint8_t* rdram, recomp_context* ctx) {
    mpu_bomb_sprite = (int32_t)ctx->r4;
    mpu_bomb_use = (int32_t)ctx->r5;
}

// mpu_mp1_bg_present(): 1 if MP1's board backgrounds are at ROM 0x6000000.
extern "C" void mpu_mp1_bg_present(uint8_t* rdram, recomp_context* ctx) {
    _return<s32>(ctx, mp1_bg_present ? 1 : 0);
}
bool mpu_mp1_boards_ready() { return mp1_bg_present; } // ultimate_ui.cpp's board select

static void lab_dress(); // below
#include "ultimate_voices.inl"
// Called once before the game's entrypoint, with Mario Party 3's ROM loaded.
// What the joined ROM is made of, by name, for a room to compare before a match (netplay's Hooks::pieces).
static size_t pieces_at[2] = {}; // where the costumes' models begin and end
std::vector<std::pair<std::string, std::array<uint8_t, 16>>> mpu_rom_pieces() {
    static std::mutex mutex;
    static std::vector<std::pair<std::string, std::array<uint8_t, 16>>> all;
    std::lock_guard lock{ mutex };
    const std::span<const uint8_t> rom = recomp::get_rom();
    if (!all.empty() || rom.size() < Mp1Offset + RomSize || pieces_at[1] > rom.size()) return all;
    auto add = [&](const char* name, std::initializer_list<std::pair<size_t, size_t>> parts) {
        ::netplay::Sha256 hash;
        for (const auto& [from, to] : parts) if (to > from) hash.add(rom.data() + from, to - from);
        const auto whole = hash.finish();
        std::array<uint8_t, 16> code;
        std::copy_n(whole.begin(), 16, code.begin());
        all.push_back({ name, code });
    };
    if (present[1]) add("Mario Party 1 ROM", { { Mp1Offset, Mp1Offset + RomSize } });
    if (present[2]) add("Mario Party 2 ROM", { { Mp2Offset, Mp2Offset + RomSize } });
    if (mp1_bg_present) add("set of Mario Party 1 board pictures", { { Mp1BgOffset, pieces_at[0] } });
    if (present[2]) add("set of costumes", { { pieces_at[0], pieces_at[1] } });
    add("Mario Party 3 ROM", { { 0, Mp2Offset }, { pieces_at[1], rom.size() } });
    return all;
}
void mpu_append_roms() {
    take_over_list();
    std::span<const uint8_t> mp3 = recomp::get_rom();
    std::vector<uint8_t> joined(mp3.begin(), mp3.end());
    joined.resize(Mp1Offset + RomSize, 0xFF);
    std::vector<uint8_t> other;
    if (find_rom("marioparty2.us.z64", "MarioParty2", "MarioParty2Recompiled", "marioparty2.n64.us.1.0.z64", other)) {
        memcpy(joined.data() + Mp2Offset, other.data(), RomSize);
        present[2] = true;
    }
    // roms.txt may name either game's ROM: each search checks the header, so a wrong one is skipped.
    if (find_rom("marioparty.us.z64", "MarioParty", "MarioPartyRecompiled", "marioparty.n64.us.1.0.z64", other)) {
        memcpy(joined.data() + Mp1Offset, other.data(), RomSize);
        present[1] = true;
        append_mp1_backgrounds(joined);
    }
    pieces_at[0] = joined.size();
    if (present[2]) append_bomb(joined);
    pieces_at[1] = joined.size();
    lab_dress();
    dance_clips(joined);
    plain_waves(joined);
    if (present[1]) plain_waves1(joined);
    voices::make(joined, present[1], present[2]);
    if (const char* to = std::getenv("MPU_LAB_ROMDUMP")) std::ofstream(to, std::ios::binary).write(reinterpret_cast<const char*>(joined.data()), std::streamsize(joined.size())); // tests
    recomp::set_rom_contents(std::move(joined));
}

// A character's face (30x30, RGBA) for Ultimate's screens, from MP3's score panel's picture of them (file 0x13/0x107
// on, by MP3's numbers): empty if it can't be read.
std::vector<char> mpu_face_picture(int chr) {
    const std::vector<uint8_t> b = fs_file_in(recomp::get_rom(), 0x557E20, 0x13, 0x107 + (chr & 7));
    if (b.size() < 0x2C || be32(b, 0) != 0x20 || (b[0x19] != 4 && b[0x19] != 8)) return {};
    const uint32_t at = be32(b, 0x20), pal = be32(b, 0xC);
    const int w = b[0x24] << 8 | b[0x25], h = b[0x26] << 8 | b[0x27];
    const bool four = b[0x19] == 4;
    const size_t stride = four ? (w + 1) / 2 : w;
    if (w != 98 || h != 38 || at + stride * h > b.size()) return {};
    std::vector<char> out;
    out.reserve(30 * 30 * 4);
    for (int y = 4; y < 34; y++) for (int x = 14; x < 44; x++) {
        const uint8_t v = b[at + y * stride + (four ? x / 2 : x)];
        const size_t p = pal + 2 * (four ? (x & 1 ? v & 15 : v >> 4) : v);
        const int c = p + 2 <= b.size() ? b[p] << 8 | b[p + 1] : 0;
        for (int s : { 11, 6, 1 }) { const int k = c >> s & 31; out.push_back(char(k << 3 | k >> 2)); }
        out.push_back(char(c & 1 ? 255 : 0));
    }
    return out;
}

// A sprite file's first picture (16 bits a pixel, or 8 or 4 with a palette), RGBA; empty if it can't be read.
static std::vector<char> sprite_picture(const std::vector<uint8_t>& b, int& w, int& h) {
    if (b.size() < 0x2C || be32(b, 0) != 0x20) return {};
    const int bits = b[0x19];
    const uint32_t at = be32(b, 0x20), pal = be32(b, 0xC);
    w = b[0x24] << 8 | b[0x25]; h = b[0x26] << 8 | b[0x27];
    const size_t stride = (size_t(w) * bits + 7) / 8;
    if ((bits != 4 && bits != 8 && bits != 16) || w < 1 || h < 1 || w > 400 || h > 400 || at + stride * h > b.size()) return {};
    std::vector<char> out;
    out.reserve(size_t(w) * h * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        size_t p = at + y * stride + size_t(x) * bits / 8;
        if (bits != 16) p = pal + 2 * (bits == 8 ? b[p] : x & 1 ? b[p] & 15 : b[p] >> 4);
        const int c = p + 2 <= b.size() ? b[p] << 8 | b[p + 1] : 0;
        for (int s : { 11, 6, 1 }) { const int k = c >> s & 31; out.push_back(char(k << 3 | k >> 2)); }
        out.push_back(char(c & 1 ? 255 : 0));
    }
    return out;
}

// MP3's star of the players' panels (0) and its flat coin (1), RGBA, for a saved party's places in a room.
std::vector<char> mpu_count_picture(int coin, int& w, int& h) {
    return sprite_picture(coin ? fs_file_in(recomp::get_rom(), 0x557E20, 0x21, 0x26) : fs_file_in(recomp::get_rom(), 0x557E20, 0x13, 0x111), w, h);
}

// A character's round portrait (MP3's file 0x40/5 on, by MP3's numbers; 50x50), RGBA, four times the size and smooth, as it
// is shown large. Empty if it can't be read.
std::vector<char> mpu_portrait_picture(int chr, int& w, int& h) {
    std::vector<char> small = sprite_picture(fs_file_in(recomp::get_rom(), 0x557E20, 0x40, 5 + (chr & 7)), w, h);
    if (small.empty()) return {};
    constexpr int K = 6;
    // The picture is a ring (one flat colour, from 17 to 23 from the middle) with the character over it. The ring
    // alone is drawn anew, as a true circle; the character stays as it is.
    constexpr float Mid = 25.0f, In = 17.0f, Out = 23.0f;
    const auto away = [&](int x, int y) { return std::hypot(x + 0.5f - Mid, y + 0.5f - Mid); };
    int ring[3] = {};
    {
        std::map<int, int> seen;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            const uint8_t* q = reinterpret_cast<const uint8_t*>(&small[(size_t(y) * w + x) * 4]);
            const float d = away(x, y);
            if (q[3] && d > In + 1 && d < Out - 1) seen[q[0] << 16 | q[1] << 8 | q[2]]++;
        }
        int most = 0;
        for (const auto& [c, n] : seen) if (n > most) { most = n; ring[0] = c >> 16; ring[1] = c >> 8 & 255; ring[2] = c & 255; }
    }
    std::vector<char> who = small; // the character alone
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint8_t* q = reinterpret_cast<uint8_t*>(&who[(size_t(y) * w + x) * 4]);
        const float d = away(x, y);
        if (q[3] && d > In - 1.5f && d < Out + 1 && q[0] == ring[0] && q[1] == ring[1] && q[2] == ring[2]) q[3] = 0; // (just that: Mario's hat is nearly its red)
    }
    const std::vector<char> whole = small;
    small = who;
    const int sw = w, sh = h;
    w *= K; h *= K;
    const auto weight = [](float t, float* c) { // Catmull-Rom
        c[0] = ((2 - t) * t - 1) * t / 2; c[1] = ((3 * t - 5) * t * t + 2) / 2; c[2] = ((4 - 3 * t) * t + 1) * t / 2; c[3] = (t - 1) * t * t / 2;
    };
    std::vector<char> out(size_t(w) * h * 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float fx = (x + 0.5f) / K - 0.5f, fy = (y + 0.5f) / K - 0.5f;
        const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
        float cx[4], cy[4], sum[4] = {};
        weight(fx - x0, cx); weight(fy - y0, cy);
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
            const int px = x0 - 1 + i, py = y0 - 1 + j;
            if (px < 0 || py < 0 || px >= sw || py >= sh) continue;
            const uint8_t* q = reinterpret_cast<const uint8_t*>(&small[(size_t(py) * sw + px) * 4]);
            if (q[3] == 0) continue;
            const float k = cx[i] * cy[j];
            for (int c = 0; c < 3; c++) sum[c] += k * q[c];
            sum[3] += k;
        }
        float a = std::clamp((sum[3] - 0.5f) * 2.5f + 0.5f, 0.0f, 1.0f);
        float rgb[3];
        for (int c = 0; c < 3; c++) rgb[c] = sum[3] > 0.01f ? std::clamp(sum[c] / sum[3], 0.0f, 255.0f) : 0.0f;
        const float d = std::hypot((x + 0.5f) / K - Mid, (y + 0.5f) / K - Mid);
        const int nx = std::clamp(int(std::floor((x + 0.5f) / K)), 0, sw - 1), ny = std::clamp(int(std::floor((y + 0.5f) / K)), 0, sh - 1);
        bool here = false; // the ring is to be seen around here (not where the character lies over it to its rim)
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
            const int gx = nx + i, gy = ny + j;
            if (gx < 0 || gy < 0 || gx >= sw || gy >= sh) continue;
            const size_t o = (size_t(gy) * sw + gx) * 4 + 3;
            here = here || (whole[o] != 0 && small[o] == 0);
        }
        const float round = std::clamp((Out - d) * K + 0.5f, 0.0f, 1.0f) * std::clamp((d - In) * K + 0.5f, 0.0f, 1.0f) * (here ? 1.0f : 0.0f);
        const float all = a + round * (1 - a);
        for (int c = 0; c < 3; c++) out[(size_t(y) * w + x) * 4 + c] = char(uint8_t(all > 0.001f ? (rgb[c] * a + ring[c] * round * (1 - a)) / all : 0));
        a = all;
        out[(size_t(y) * w + x) * 4 + 3] = char(uint8_t(a * 255));
    }
    if (const char* to = std::getenv("MPU_LAB_FACES")) std::ofstream(std::string(to) + std::to_string(chr) + ".rgba", std::ios::binary).write(out.data(), out.size()); // (tests)
    return out;
}

// A picture that was cut out of a white page: its edge's pixels are the drawing mixed with white. Each is taken apart again
// into the drawing's colour (a pixel's further in) and how much of it there is, which becomes its alpha.
static void off_white(std::vector<char>& pic, int w, int h) {
    if (pic.empty()) return;
    // Crumbs of the page left in its corners: a few white pixels together, open to the outside.
    std::vector<char> looked(size_t(w) * h, 0);
    for (int i = 0; i < w * h; i++) {
        const auto page = [&](int k) { const uint8_t* c = reinterpret_cast<const uint8_t*>(&pic[size_t(k) * 4]); return c[3] != 0 && std::min({ c[0], c[1], c[2] }) >= 200; };
        if (looked[i] || !page(i)) continue;
        std::vector<int> crumb{ i };
        looked[i] = 1;
        bool open = false;
        for (size_t n = 0; n < crumb.size(); n++) {
            const int x = crumb[n] % w, y = crumb[n] / w;
            for (const auto& [dx, dy] : { std::pair{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) {
                const int nx = x + dx, ny = y + dy, k = ny * w + nx;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h || pic[size_t(k) * 4 + 3] == 0) { open = true; continue; }
                if (!looked[k] && page(k)) { looked[k] = 1; crumb.push_back(k); }
            }
        }
        if (open && crumb.size() <= 14) for (int k : crumb) pic[size_t(k) * 4 + 3] = 0;
    }
    const std::vector<char> was = pic;
    const auto at = [&](int x, int y) { return reinterpret_cast<const uint8_t*>(&was[(size_t(y) * w + x) * 4]); };
    std::vector<uint8_t> deep(size_t(w) * h, 3); // how far from the outside: 0 outside, 1 its edge, 2, 3 or more
    const auto depth = [&](int x, int y) { return x < 0 || y < 0 || x >= w || y >= h ? 0 : int(deep[size_t(y) * w + x]); };
    for (int i = 0; i < w * h; i++) if (was[size_t(i) * 4 + 3] == 0) deep[i] = 0;
    for (int k = 1; k <= 2; k++) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        if (depth(x, y) != 3) continue;
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (depth(x + i, y + j) == k - 1) deep[size_t(y) * w + x] = uint8_t(k);
    }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const int d = depth(x, y);
        if (d != 1 && d != 2) continue;
        const uint8_t* c = at(x, y);
        float least = 1.0f;
        const uint8_t* from = c;
        for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) {
            if (depth(x + i, y + j) < d || (i == 0 && j == 0)) continue;
            const uint8_t* n = at(x + i, y + j);
            float up = 0, down = 0;
            for (int k = 0; k < 3; k++) { up += float(255 - c[k]) * (255 - n[k]); down += float(255 - n[k]) * (255 - n[k]); }
            if (down < 60 * 60) continue; // (as good as white itself)
            const float part = up / down;
            if (part >= least) continue;
            float off = 0; // how far it is from such a mixture
            for (int k = 0; k < 3; k++) off = std::max(off, std::abs(c[k] - (255 - part * (255 - n[k]))));
            if (off > 26) continue;
            least = part;
            from = n;
        }
        if (d == 2 && least > 0.75f) continue;
        char* q = &pic[(size_t(y) * w + x) * 4];
        if (d == 2) { // (one further in is the drawing's own unless the edge outside it is all but gone)
            bool open = false;
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (depth(x + i, y + j) == 1) { const uint8_t* e = at(x + i, y + j); open = open || std::min({ e[0], e[1], e[2] }) > 215; }
            if (!open) continue;
        }
        for (int k = 0; k < 3; k++) q[k] = char(from[k]);
        q[3] = char(uint8_t(std::clamp(least, 0.0f, 1.0f) * 255));
    }
}

// A picture K times the size, smooth, its edge too.
std::vector<char> mpu_enlarged(const std::vector<char>& pic, int w, int h, int K) {
    const auto weight = [](float t, float* c) { // Catmull-Rom
        c[0] = ((2 - t) * t - 1) * t / 2; c[1] = ((3 * t - 5) * t * t + 2) / 2; c[2] = ((4 - 3 * t) * t + 1) * t / 2; c[3] = (t - 1) * t * t / 2;
    };
    std::vector<char> out(size_t(w) * K * h * K * 4);
    for (int y = 0; y < h * K; y++) for (int x = 0; x < w * K; x++) {
        const float fx = (x + 0.5f) / K - 0.5f, fy = (y + 0.5f) / K - 0.5f;
        const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
        float cx[4], cy[4], sum[4] = {};
        weight(fx - x0, cx); weight(fy - y0, cy);
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
            const int px = x0 - 1 + i, py = y0 - 1 + j;
            if (px < 0 || py < 0 || px >= w || py >= h) continue;
            const uint8_t* q = reinterpret_cast<const uint8_t*>(&pic[(size_t(py) * w + px) * 4]);
            const float k = cx[i] * cy[j] * q[3] / 255.0f;
            for (int c = 0; c < 3; c++) sum[c] += k * q[c];
            sum[3] += k;
        }
        char* o = &out[(size_t(y) * w * K + x) * 4];
        for (int c = 0; c < 3; c++) o[c] = char(uint8_t(sum[3] > 0.01f ? std::clamp(sum[c] / sum[3], 0.0f, 255.0f) : 0.0f));
        o[3] = char(uint8_t(std::clamp(sum[3], 0.0f, 1.0f) * 255));
    }
    return out;
}

// The logo a board starts with in its own game (choice: 1..6 MP2's, 7..14 MP1's, 100..105 MP3's, 200..205 its duel boards'), RGBA. MP3's is two
// pictures: the scene and, over its top, the name.
// The minigames' pictures (128 x 96, RGB) from their rules' pages: a game's number * 1000 + the file its table is in, the one
// before it its data (MP2: directory 11 of its mainfs, MP3: 23). MP3's own decoder reads them, in a memory of its own.
std::vector<std::vector<uint8_t>> mpu_minigame_pictures(const std::vector<int>& which) {
    std::vector<std::vector<uint8_t>> out(which.size());
    const std::span<const uint8_t> rom = recomp::get_rom();
    if (rom.size() < 0xC1000) return out;
    std::vector<uint64_t> memory(0x800000 / 8, 0);
    uint8_t* rdram = reinterpret_cast<uint8_t*>(memory.data());
    const auto put = [&](uint32_t to, const uint8_t* from, size_t size) { for (size_t k = 0; k < size; k++) rdram[(to + k) ^ 3] = from[k]; };
    put(0x400, rom.data() + 0x1000, 0xC0000); // the game's own code and tables
    constexpr uint32_t Table = 0x500000, Data = 0x540000, Pixels = 0x600000, Work = 0x610000;
    recomp_context ctx{};
    ctx.f_odd = &ctx.f0.u32h;
    const auto run = [&](void (*f)(uint8_t*, recomp_context*), uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
        const auto at = [](uint32_t v) { return (gpr)(int64_t)(int32_t)v; };
        ctx.r29 = at(0x80700000); ctx.r4 = at(a); ctx.r5 = at(b); ctx.r6 = at(c); ctx.r7 = at(d);
        f(rdram, &ctx);
    };
    run(hvqMpsInit1, 0xFF, 0, 0, 0);
    for (size_t n = 0; n < which.size(); n++) {
        const int game = which[n] / 1000, file = which[n] % 1000;
        const uint32_t fs = game == 2 ? uint32_t(Mp2Offset + 0x41DD30) : 0x557E20, dir = game == 2 ? 11 : 23;
        if (game == 2 && rom.size() < Mp2Offset + 0x2000000) continue;
        const std::vector<uint8_t> table = fs_file_in(rom, fs, dir, file), data = fs_file_in(rom, fs, dir, file - 1);
        if (table.size() < 16 || table.size() > 0x10000 || data.size() < 16 || data.size() > 0x40000 || std::memcmp(table.data(), "HVQ-MPS", 7) != 0) continue;
        put(Table, table.data(), table.size());
        put(Data, data.data(), data.size());
        run(hvqMpsDecodeStart1, 0x80000000 | Table, 0, 0, 0);
        run(hvqMpsDecode1, 0x80000000 | (Data + (data[0] == 'H' ? 4 : 0)), 0x80000000 | Pixels, 128, 0x80000000 | Work);
        std::vector<uint8_t>& o = out[n];
        for (uint32_t k = 0; k < 128 * 96; k++) {
            const uint32_t p = Pixels + k * 2, c = rdram[p ^ 3] << 8 | rdram[(p + 1) ^ 3];
            for (int s : { 11, 6, 1 }) { const uint32_t q = c >> s & 31; o.push_back(uint8_t(q << 3 | q >> 2)); }
        }
    }
    return out;
}
std::vector<char> mpu_board_logo(int choice, int& w, int& h) {
    const auto rom = recomp::get_rom();
    if (choice >= 1 && choice <= 6 && present[2]) {
        static const uint16_t large[6] = { 0x196, 0x1A6, 0x245, 0x1F4, 0x1F6, 0x223 }; // the same pictures, twice the size (260x120)
        std::vector<char> logo = sprite_picture(fs_file_in(rom, Mp2Offset + 0x41DD30, 10, large[choice - 1]), w, h);
        off_white(logo, w, h);
        if (!logo.empty()) return logo;
    }
    if (choice >= 1 && choice <= 6 && present[2]) return sprite_picture(fs_file_in(rom, Mp2Offset + 0x41DD30, 10, 0x17C + choice - 1), w, h);
    if (choice >= 7 && choice <= 14 && present[1]) return sprite_picture(fs_file_in(rom, Mp1Offset + 0x31C7E0, 10, 0x114 + choice - 7), w, h);
    const bool duel = choice >= 200 && choice <= 205;
    if (!duel && (choice < 100 || choice > 105)) return {};
    std::vector<char> logo = sprite_picture(fs_file_in(rom, 0x557E20, 0x13, duel ? 0x22 + choice - 200 : 0x16 + choice - 100), w, h);
    int nw = 0, nh = 0;
    const std::vector<char> name = sprite_picture(fs_file_in(rom, 0x557E20, 0x13, duel ? 0x28 + choice - 200 : 0x1C + choice - 100), nw, nh);
    const int down = 6;
    if (nw != w || nh + down > h) return logo;
    for (int i = 0; i < nw * nh; i++) {
        if (name[i * 4 + 3]) std::copy_n(&name[i * 4], 4, &logo[(i + down * w) * 4]);
    }
    return logo;
}

// The board select's text and picture of an MP1 or MP2 board, as Mario Party Trinity's board select shows them
// (its src/boards.cpp: combined_board_slot, board_picture_file, guest_message, mp1_text, mp1_picture; GPL-3.0,
// github.com/n64hub/mario-party-trinity-recomp, by its authors), for Party (in game)'s board select (Fase 2, D6,
// patches/mpu_board_select.c). choice is Ultimate's number: 1..6 MP2's (Western, Pirate, Horror, Space, Mystery,
// Bowser Land), 7..14 MP1's (its own board select's order).
namespace {
    constexpr uint32_t Mp2Messages = 0x01142DD0, Mp1Messages = 0xFCB860; // each game's message table, in its ROM
    // MP3's look for a board's name (green, set off, back to the window's colour) and its difficulty (red, set off).
    const char NameStart[] = "\x05\x0F", DifficultyStart[] = "\x03\x0F", LookEnd[] = "\x16\x19";

    uint32_t rom32(std::span<const uint8_t> rom, size_t at) { return at + 4 > rom.size() ? 0 : be32(rom, (uint32_t)at); }
    uint16_t rom16(std::span<const uint8_t> rom, size_t at) { return at + 2 > rom.size() ? 0 : (uint16_t)(rom[at] << 8 | rom[at + 1]); }

    // A message of a guest game's table (u32 count, u32 offsets from it, each a u16 size and its text), its bytes.
    std::string raw_message(std::span<const uint8_t> rom, size_t table, int id) {
        std::string out;
        const uint32_t count = rom32(rom, table);
        if (id < 0 || (uint32_t)id >= count || count >= 0x10000) return out;
        const size_t at = table + rom32(rom, table + 4 + 4 * (size_t)id);
        const uint32_t size = rom16(rom, at);
        for (uint32_t i = 0; i < size && at + 2 + i < rom.size() && rom[at + 2 + i] != 0; i++) out.push_back((char)rom[at + 2 + i]);
        return out;
    }

    // An MP2 message as MP3's window draws it: MP2's icon code 0x18 and its argument left out, its colours 0x04 and 0x06
    // made MP3's 0x03 and 0x02, its blank 0xE4 left out and its 0xD4 a c.
    std::string mp2_message(std::span<const uint8_t> rom, int id) {
        const std::string raw = raw_message(rom, Mp2Offset + Mp2Messages, id);
        std::string out;
        for (size_t i = 0; i < raw.size(); i++) {
            char c = raw[i];
            switch ((uint8_t)c) {
            case 0x18: i++; continue;
            case 0x04: c = 0x03; break;
            case 0x06: c = 0x02; break;
            case 0xD4: c = 'c'; break;
            case 0xE4: continue;
            default: break;
            }
            out.push_back(c);
        }
        return out;
    }

    // MP2's board text (its own board select's) in MP3's look: the name (in 0x02 to the last 0x19 before the
    // difficulty) green, the difficulty (0x03 to the line's end) red.
    std::string mp2_text(std::span<const uint8_t> rom, int id) {
        std::string s = mp2_message(rom, id);
        if (s.size() > 2 && s[1] == '\x02') {
            const size_t end = s.rfind('\x19', s.find('\x03'));
            if (end != std::string::npos) {
                std::string name = s.substr(2, end - 2);
                name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return c == '\x02' || c == '\x19'; }), name.end());
                s = std::string("\x0B") + NameStart + name + LookEnd + s.substr(end + 1);
            }
        }
        const size_t difficulty = s.find('\x03');
        if (difficulty != std::string::npos) {
            size_t end = s.find('\x0A', difficulty);
            if (end == std::string::npos) end = s.size();
            std::string line = s.substr(difficulty + 1, end - difficulty - 1);
            line.erase(std::remove(line.begin(), line.end(), '\x19'), line.end());
            s = s.substr(0, difficulty) + DifficultyStart + line + LookEnd + s.substr(end);
        }
        return s;
    }

    // MP1's board text in MP3's look: the name green, its difficulty's stars (';' in MP3's font) red beside it, and the
    // blurb, without MP1's fourth line ("Map Difficulty"), which MP3's three-line window would not show.
    std::string mp1_text(std::span<const uint8_t> rom, int id) {
        const std::string raw = raw_message(rom, Mp1Offset + Mp1Messages, id);
        const size_t name = raw.find('\x05'), name_end = raw.find('\x02'), blurb = raw.find('\x0A'), difficulty = raw.find('\x06');
        if (name == std::string::npos || name_end == std::string::npos || blurb == std::string::npos || blurb < name_end) return raw;
        std::string out = "\x0B";
        out += NameStart + raw.substr(name + 1, name_end - name - 1) + LookEnd;
        if (difficulty != std::string::npos) {
            const size_t stars = (size_t)std::count(raw.begin() + difficulty, raw.end(), '*');
            out += std::string("\x10\x10") + DifficultyStart + std::string(stars, ';') + LookEnd;
        }
        size_t blurb_end = difficulty != std::string::npos ? raw.rfind('\x0A', difficulty) : raw.size();
        if (blurb_end == std::string::npos || blurb_end < blurb) blurb_end = raw.size();
        out += raw.substr(blurb, blurb_end - blurb);
        return out;
    }

    // MP1's board select picture: a model file (an IFF FORM) in its mainfs dir 9 whose four 64x32 textures (BMP1,
    // 8-bit, each with its palette, PAL1, of RGBA32 colours) are the picture's quarters, left to right and down. RGBA.
    std::vector<uint8_t> mp1_picture(std::span<const uint8_t> rom, uint32_t file) {
        const std::vector<uint8_t> form = fs_file_in(rom, (uint32_t)Mp1Offset + 0x31C7E0, 9, file);
        if (form.size() < 12 || std::memcmp(form.data(), "FORM", 4) != 0) return {};
        const auto f32 = [&](size_t at) { return at + 4 > form.size() ? 0u : (uint32_t)form[at] << 24 | form[at + 1] << 16 | form[at + 2] << 8 | form[at + 3]; };
        const auto f16 = [&](size_t at) { return at + 2 > form.size() ? 0u : (uint32_t)(form[at] << 8 | form[at + 1]); };
        std::vector<std::pair<size_t, uint32_t>> bmps;
        std::map<uint32_t, size_t> palettes;
        for (size_t at = 12; at + 8 <= form.size();) {
            const uint32_t n = f32(at + 4);
            if (at + 8 + n > form.size()) break;
            if (std::memcmp(&form[at], "BMP1", 4) == 0) bmps.push_back({ at + 8, n });
            if (std::memcmp(&form[at], "PAL1", 4) == 0) palettes[f16(at + 8)] = at + 8;
            at += 8 + n + (n & 1);
        }
        constexpr int TW = 64, TH = 32, W = 2 * TW, H = 2 * TH;
        if (bmps.size() != 4) return {};
        std::vector<uint8_t> rgba((size_t)W * H * 4);
        for (int t = 0; t < 4; t++) {
            const size_t b = bmps[t].first;
            const auto pal = palettes.find(f16(b + 9));
            if (form[b + 2] != 1 || f16(b + 5) != TW || f16(b + 7) != TH || pal == palettes.end() || bmps[t].second < 17 + TW * TH) return {};
            const size_t colours = pal->second + 4;
            const int x0 = (t % 2) * TW, y0 = (t / 2) * TH;
            for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {
                const size_t c = colours + 4 * form[b + 17 + y * TW + x];
                if (c + 4 > form.size()) return {};
                std::copy(form.begin() + c, form.begin() + c + 4, rgba.begin() + ((size_t)(y0 + y) * W + x0 + x) * 4);
            }
        }
        return rgba;
    }

    // Ultimate's MP2 numbers (1..6) to MP2's board select message and picture (its mainfs dir 9).
    constexpr uint16_t Mp2Message[6] = { 0xC5, 0xC6, 0xC9, 0xC7, 0xC8, 0xCA }, Mp2Picture[6] = { 30, 31, 32, 33, 34, 35 };
    // MP1's (7..14, its own order): its messages and pictures.
    constexpr uint16_t Mp1Message[8] = { 652, 653, 654, 655, 656, 657, 658, 660 }, Mp1Picture[8] = { 17, 20, 18, 19, 21, 22, 23, 24 };
}

std::vector<uint8_t> mpu_sprite_file(int w, int h, const std::vector<uint8_t>& rgba); // mpu_pictures.cpp

// A file of a mainfs in the running ROM (MP3's, with MP2's at 0x2000000 and MP1's at 0x4000000 past it), fs its
// address there; empty if it can't be read. For mpu_logos.cpp.
std::vector<uint8_t> mpu_fs_file(uint32_t fs, uint32_t dir, uint32_t file) { return fs_file_in(recomp::get_rom(), fs, dir, file); }
// Whether a guest game's ROM is there (1 MP1, 2 MP2).
bool mpu_guest_present(int game) { return game >= 1 && game <= 2 && present[game]; }

// A board's text on MP3's board select, in MP3's window codes (from 0x0B); empty without its game's ROM.
// A guest minigame's rules as its game has them, in MP3's codes, on one line (Fase 3, D13: the minigames' list's books,
// patches/mpu_minigame_toggles.c). From Mario Party Trinity's src/room_books.cpp rules(): MP2's explanation screen's
// messages (four u16s a minigame from 1, the first its rules) and its Duels' own windows; MP1's by its message bank's
// order (Ultimate numbers MP1's minigames one past the bank's). Empty without the game.
std::string mpu_guest_rules(int game, int id) {
    constexpr uint32_t MP2_RULES = 0x3BC8B0;
    constexpr int MP2_DUEL = 0x3B;
    constexpr uint16_t MP2_DUEL_RULES[] = { 0x219, 0x21A, 0x224, 0x21B, 0x21D, 0x220 };
    constexpr int MP1_RULES = 0x2E8;
    constexpr char SPACE = '\x10', INDENT = '\x1A';
    const auto rom = recomp::get_rom();
    if ((game == 2 && !present[2]) || (game == 1 && !present[1]) || (game != 1 && game != 2)) return {};
    const bool duel = game == 2 && id >= MP2_DUEL && id < MP2_DUEL + (int)std::size(MP2_DUEL_RULES);
    std::string text;
    if (duel) text = mp2_message(rom, MP2_DUEL_RULES[id - MP2_DUEL]);
    else if (game == 2) text = mp2_message(rom, rom16(rom, Mp2Offset + MP2_RULES + (uint32_t)(id - 1) * 8));
    else text = raw_message(rom, Mp1Offset + Mp1Messages, MP1_RULES + id - 1);
    std::vector<std::string> lines(1);
    for (const char c : text) {
        if (c == '\x0A') lines.emplace_back();
        else if (c == ' ' || c == INDENT) lines.back() += SPACE;
        else if ((uint8_t)c >= 0x20 || c == SPACE) lines.back() += c; // (a game's colours and other codes left out)
    }
    auto empty = [](const std::string& l) { return l.find_first_not_of(SPACE) == std::string::npos; };
    size_t first = 0, last = lines.size();
    if (duel) {
        while (first < last && !empty(lines[first])) first++;
        while (last > first && !empty(lines[last - 1])) last--;
    }
    std::string out;
    for (size_t i = first; i < last; i++) {
        if (lines[i].find('\xFE') != std::string::npos) continue; // (MP2's Item minigames' button for the items)
        for (const char c : lines[i] + SPACE) if (c != SPACE || (!out.empty() && out.back() != SPACE)) out += c;
    }
    while (!out.empty() && out.back() == SPACE) out.pop_back();
    for (char& c : out) c = c == '?' ? '\xC3' : c == '.' ? '\x85' : c; // (an ASCII ? or . crashes MP3's text)
    return out;
}

std::string mpu_board_text(int choice) {
    const auto rom = recomp::get_rom();
    if (choice >= 1 && choice <= 6 && present[2]) return mp2_text(rom, Mp2Message[choice - 1]);
    if (choice >= 7 && choice <= 14 && present[1]) return mp1_text(rom, Mp1Message[choice - 7]);
    return {};
}

// A board's picture on MP3's board select, an MP3 sprite file (MP2's its own board select's, 64x48, as it is; MP1's
// 128x64, from its model's textures); empty without it.
std::vector<uint8_t> mpu_board_select_picture(int choice) {
    const auto rom = recomp::get_rom();
    if (choice >= 1 && choice <= 6 && present[2]) {
        std::vector<uint8_t> f = fs_file_in(rom, (uint32_t)Mp2Offset + 0x41DD30, 9, Mp2Picture[choice - 1]);
        return f.size() < 0x30 ? std::vector<uint8_t>() : f;
    }
    if (choice >= 7 && choice <= 14 && present[1]) {
        const std::vector<uint8_t> rgba = mp1_picture(rom, Mp1Picture[choice - 7]);
        return rgba.empty() ? std::vector<uint8_t>() : mpu_sprite_file(128, 64, rgba);
    }
    return {};
}

// MP3's dice block (dir 0x13's model 0x207), its three nearest sides as a corner of it is seen, RGBA, size by size: the sides'
// pictures are its own six (1, 2, 3, 4, 6 and 10), turned a little by `turn` degrees, all in white. Empty if it can't be read.
std::vector<char> mpu_dice_picture(int which, float turn, int size) {
    const std::vector<uint8_t> b = fs_file_in(recomp::get_rom(), 0x557E20, 0x13, 0x207);
    std::map<int, std::array<uint8_t, 32 * 32 * 4>> sides;
    std::map<int, size_t> palettes;
    for (int pass = 0; pass < 2; pass++) for (size_t at = 12; at + 8 <= b.size();) { // (FORM's chunks)
        if (b[at] < 'A') { at++; continue; } // (a byte between two)
        const uint32_t n = be32(b, at + 4);
        const std::string tag(reinterpret_cast<const char*>(&b[at]), 4);
        const size_t d = at + 8;
        if (d + n > b.size()) break;
        if (tag == "PAL1" && n > 4) palettes[b[d] << 8 | b[d + 1]] = d;
        if (pass == 1 && tag == "BMP1" && n >= 17 && (b[d + 2] << 8 | b[d + 3]) == 0x128 && b[d + 6] == 32 && b[d + 8] == 32) {
            const auto pal = palettes.find(b[d + 9] << 8 | b[d + 10]);
            const bool eight = n - 17 >= 1024;
            if (pal != palettes.end()) for (int i = 0; i < 1024; i++) {
                const uint8_t v = b[d + 17 + (eight ? i : i / 2)];
                const size_t c = pal->second + 4 + 4 * (eight ? v : i & 1 ? v & 15 : v >> 4);
                for (int k = 0; k < 4; k++) sides[b[d] << 8 | b[d + 1]][i * 4 + k] = c + k < b.size() ? b[c + k] : 0;
            }
        }
        at = d + n;
    }
    if (sides.size() < 6) return {};
    // One colour, the white of the backgrounds' stars and rings: a solid frame with a window in each side, and in it the side's
    // number, solid too. The numbers are the sides' own (their blue), made smooth.
    std::vector<std::array<float, 32 * 32>> pic;
    for (const auto& [id, p] : sides) {
        std::array<float, 32 * 32> raw{}, soft{};
        for (int i = 0; i < 1024; i++) raw[i] = std::clamp((float(p[i * 4 + 2]) - float(p[i * 4]) - 60.0f) / 60.0f, 0.0f, 1.0f);
        for (int i = 0; i < 1024; i++) {
            float sum = 0, n = 0;
            for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
                const int a = i % 32 + x, b = i / 32 + y;
                if (a < 0 || b < 0 || a > 31 || b > 31) continue;
                const float w = float((2 - std::abs(x)) * (2 - std::abs(y)));
                sum += w * raw[b * 32 + a], n += w;
            }
            soft[i] = sum / n;
        }
        pic.push_back(soft);
    }
    const auto strength = [&pic](int side, float u, float v, float light) {
        constexpr float edge = 0.13f, round = 0.1f;
        const float gx = std::max(std::abs(u - 0.5f) - (0.5f - edge - round), 0.0f), gy = std::max(std::abs(v - 0.5f) - (0.5f - edge - round), 0.0f);
        if (gx * gx + gy * gy >= round * round) return 0.95f * light;
        const float x = std::clamp(u * 32 - 0.5f, 0.0f, 30.99f), y = std::clamp(v * 32 - 0.5f, 0.0f, 30.99f);
        const int i = int(y) * 32 + int(x);
        const float a = x - int(x), b = y - int(y);
        const auto& p = pic[side];
        return (p[i] * (1 - a) + p[i + 1] * a) * (1 - b) + (p[i + 32] * (1 - a) + p[i + 33] * a) * b > 0.5f ? 1.0f : 0.3f;
    };
    static const int seen[4][3] = { { 0, 3, 5 }, { 2, 4, 1 }, { 5, 0, 2 }, { 1, 5, 4 } };
    constexpr int A = 4; // (each pixel from 4 by 4)
    const float R = size * 0.46f, q = turn * 3.14159265f / 180.0f;
    const auto at = [&](float x, float y) { return std::pair<float, float>(size / 2.0f + (x * std::cos(q) - y * std::sin(q)) * R, size / 2.0f + (x * std::sin(q) + y * std::cos(q)) * R); };
    // left, right and top side: a corner and its two edges
    const std::pair<float, float> l = at(-0.80f, -0.43f), m = at(0, -0.02f), r = at(0.80f, -0.43f), t = at(0, -0.84f), dl = at(-0.80f, 0.45f), dm = at(0, 0.88f);
    struct Side { std::pair<float, float> o, u, v; float light; } side[3] = { { l, m, dl, 0.8f }, { m, r, dm, 0.62f }, { l, t, m, 1.0f } };
    std::vector<char> out(size_t(size) * size * 4, 0);
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        float sum = 0;
        for (int j = 0; j < A; j++) for (int i = 0; i < A; i++) {
            const float px = x + (i + 0.5f) / A, py = y + (j + 0.5f) / A;
            for (int k = 0; k < 3; k++) {
                const Side& f = side[k];
                const float ux = f.u.first - f.o.first, uy = f.u.second - f.o.second, vx = f.v.first - f.o.first, vy = f.v.second - f.o.second, dx = px - f.o.first, dy = py - f.o.second;
                const float det = ux * vy - uy * vx, u = (dx * vy - dy * vx) / det, v = (ux * dy - uy * dx) / det;
                if (u < 0 || v < 0 || u >= 1 || v >= 1) continue;
                sum += strength(seen[which & 3][k], u, v, f.light);
                break;
            }
        }
        for (int n = 0; n < 3; n++) out[(size_t(y) * size + x) * 4 + n] = char(255);
        out[(size_t(y) * size + x) * 4 + 3] = char(uint8_t(255 * sum / (A * A)));
    }
    return out;
}

// The file each joined ROM came from (1 MP1, 2 MP2), for the helpers that play their minigames; empty if missing.
std::string mpu_rom_path(int game) {
    return (game == 1 || game == 2) ? found_path[game] : std::string();
}

// --ultimate-test-foreign <minigame id>: at boot, patches/ultimate_data.c plays that MP2 minigame through the helper.
int mpu_test_foreign_id = 0;
// --ultimate-board <1..6> (tests): Chilly Waters plays as that MP2 board (patches/ultimate_boards.c).
int mpu_board_test_id = 0;
extern "C" void mpu_board_test(uint8_t* rdram, recomp_context* ctx) {
    _return<s32>(ctx, mpu_board_test_id);
}
// --ultimate-board-start <chain> (tests): everyone starts the MP2 board at that chain's first space.
int mpu_board_start_chain = -1;
extern "C" void mpu_board_start_test(uint8_t* rdram, recomp_context* ctx) {
    _return<s32>(ctx, mpu_board_start_chain);
}
// Two of the same character on a duel board (us.toml's hooks). A space somebody has made theirs is of their character's kind (11
// on), so both players' looked and paid alike: always coins, whoever's it was. The board keeps whose each is (19 at most: the
// space, and who + 1). The second player's are drawn as the next character's kind, whose picture is theirs in black and white.
static int duel_same(uint8_t* rdram) { // which character, -1: they are different
    const int a = MEM_BU(0, (gpr)(int32_t)0x800D110B), b = MEM_BU(0x38, (gpr)(int32_t)0x800D110B);
    return a == b && a < 8 ? a : -1;
}
static int duel_owner(uint8_t* rdram, int space) {
    for (int i = 0; i < 19; i++) {
        const int who = MEM_B(i, (gpr)(int32_t)0x800CD082);
        if (who != 0 && MEM_BU(i, (gpr)(int32_t)0x800CD06F) == space) return who - 1;
    }
    return -1;
}
extern "C" int mpu_duel_theirs(uint8_t* rdram, int space) { // the other player's, though of the same character
    if (duel_same(rdram) < 0) return 0;
    const int who = duel_owner(rdram, space);
    return who >= 0 && who != MEM_B(0xF, (gpr)(int32_t)0x800CD058);
}
extern "C" int mpu_duel_drawn(uint8_t* rdram, int type, int space) {
    const int chr = duel_same(rdram);
    return bomb_fs != 0 && chr >= 0 && type == 11 + chr && duel_owner(rdram, space) == 1 ? 11 + (chr + 1) % 8 : type;
}
extern "C" uint32_t mpu_duel_picture(uint8_t* rdram, int type, uint32_t file) {
    const int chr = duel_same(rdram);
    return bomb_fs != 0 && chr >= 0 && type == 11 + (chr + 1) % 8 ? 0x0300002E + chr : file;
}
// File swaps for DataRead / DataReadTemp / DataReadNum (character_models.cpp's hook asks mpu_file_remap first):
// patches/ultimate_boards.c sets them for an MP2 board (its title pictures in Chilly Waters' place). to 0 clears.
static std::vector<std::pair<uint32_t, uint32_t>> mpu_remaps;
extern "C" uint32_t mpu_file_remap(uint32_t file) {
    for (auto& r : mpu_remaps) {
        if (r.first == file) return r.second;
    }
    return file;
}
// MP2's costumes, by character (MP3's numbers, 0 none, 1..5 MP2's: files 0xD4 + 2 * (n - 1) low, + 1 high in the
// character's directory, which has the same number in both games): chosen on ultimate_ui.cpp's screens, worn by the
// character's models everywhere here, and in the helpers' games (ultimate_handoff.cpp's costumes.txt). MP2's models have
// MP3's skeletons and face textures' names. Waluigi's and Daisy's are made here (ultimate_costumes.h).
// Two players who are the same character each have their own (mpu_whose.cpp).
bool mpu_plain_clothes = false; // a model of no player's is read (ultimate_vm.c: Rock, Paper, Mario's three)
uint32_t mpu_costume_file(uint32_t file, int scene) {
    if (mpu_plain_clothes) return file;
    static const int8_t character[8] = { -1, -1, 0, 1, 3, 4, 5, 2 }; // by directory
    const uint32_t dir = file >> 16, n = file & 0xFFFF;
    if ((dir == 8 && n >= 0xA0 && n <= 0xA2) || (dir == 9 && (n == 0 || n == 1 || n == 3))) { // Waluigi's and Daisy's (ultimate_costumes.h)
        const int chr = dir == 8 ? 6 : 7, c = mpu_worn_by(chr, file, scene, true), kind = dir == 8 ? n - 0xA0 : n == 3 ? 2 : n;
        return c < 1 || c > 5 || costumes_made != 30 ? file : 0x03000000 | (10 + (chr - 6) * 15 + (c - 1) * 3 + kind);
    }
    if (present[2] && dir >= 0x102 && dir <= 0x107 && n >= 0xD1 && n <= 0xDD) { // MP2's own scenes, in its board's clothes (or plain ones)
        const int c = mpu_worn_by(character[dir - 0x100], file, scene, true);
        const bool low = n == 0xD3 || (n >= 0xD4 && n % 2 == 0);
        return c < 1 || c > 5 ? file : dir << 16 | (0xD4 + 2 * (c - 1) + (low ? 0 : 1));
    }
    if (!present[2] || dir > 7 || character[dir] < 0 || n < 0xA0 || n > 0xA2) return file;
    const int c = mpu_worn_by(character[dir], file, scene, true);
    if (c < 1 || c > 5) return file;
    return (0x100 + dir) << 16 | (0xD4 + 2 * (c - 1) + (n == 0xA2 ? 0 : 1));
}

extern "C" void mpu_file_remap_set(uint8_t* rdram, recomp_context* ctx) {
    file_remap(_arg<0, uint32_t>(rdram, ctx), _arg<1, uint32_t>(rdram, ctx));
}
static void file_remap(uint32_t from, uint32_t to) {
    for (size_t i = 0; i < mpu_remaps.size(); i++) {
        if (mpu_remaps[i].first == from) { mpu_remaps.erase(mpu_remaps.begin() + i); break; }
    }
    if (to != 0) mpu_remaps.push_back({ from, to });
}

// patches/ultimate_boards.c's log: what, and two numbers.
extern "C" void mpu_board_log(uint8_t* rdram, recomp_context* ctx) {
    static const char* what[] = { "board", "chain end", "junction", "no chain end at", "no junction at", "shared space passed", "chain end event at", "bad event space (space, activation)", "  player at (chain, idx)", "  player next (chain, idx)", "bank (space, spot)", "bank space event (space, activation<<4|has list)", "shop (space, spot)", "message, COM (delay, next)", "  still waiting (state<<8|pads, flags)", "  queue (in, out)", "event played (space, activation)", "event not played (space, activation)" };
    int k = _arg<0, s32>(rdram, ctx);
    fprintf(stderr, "[ultimate] MP2 board: %s%s %d %d\n", (k >= 0 && k < 18) ? what[k] : "?", (k >= 0 && k < 18) ? "" : std::to_string(k).c_str(), _arg<1, s32>(rdram, ctx), _arg<2, s32>(rdram, ctx));
    fflush(stderr);
}
extern "C" void mpu_test_foreign(uint8_t* rdram, recomp_context* ctx) {
    _return<s32>(ctx, mpu_test_foreign_id);
}

// --ultimate-menu: the minigame mode opens in place of the boot logos (patches/ultimate_menu.c).
int mpu_menu = 0; // 1 --ultimate-menu, 2 --ultimate-skip-menu
extern "C" void mpu_menu_on(uint8_t* rdram, recomp_context* ctx) {
    _return<s32>(ctx, mpu_menu);
}

// --ultimate-selftest: patches/ultimate_data.c reads a few files of each game at boot and logs them here.
bool mpu_selftest = false;
extern "C" void mpu_selftest_on(uint8_t* rdram, recomp_context* ctx) {
    _return<s32>(ctx, mpu_selftest ? 1 : 0);
}

// mpu_log_bytes(id, data, size): the file DataRead(id) gave (NULL: data 0), its size and first 16 bytes.
extern "C" void mpu_log_bytes(uint8_t* rdram, recomp_context* ctx) {
    s32 id = _arg<0, s32>(rdram, ctx);
    gpr data = (gpr)(int32_t)ctx->r5;
    s32 size = _arg<2, s32>(rdram, ctx);
    fprintf(stderr, "[ultimate] selftest %08X: %s size %d:", id, data ? "read" : "NULL", size);
    for (int i = 0; data && i < 16 && i < size; i++) {
        fprintf(stderr, " %02X", (uint8_t)MEM_B(i, data));
    }
    fprintf(stderr, "\n");
}

// mpu_rom_present(game): 1 if that game's ROM is joined (1 = Mario Party, 2 = Mario Party 2; 3 always), else 0.
extern "C" void mpu_rom_present(uint8_t* rdram, recomp_context* ctx) {
    s32 game = _arg<0, s32>(rdram, ctx);
    _return<s32>(ctx, game == 3 ? 1 : (game >= 1 && game <= 2 && present[game]) ? 1 : 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// The test lab: --ultimate-lab-<name> <value> (main.cpp). The menu (patches/ultimate_menu.c) reads it with mpu_lab_get
// at its start: a minigame (game 1/2/3 and its id in that game's list) played straight away with these characters
// (MP3's numbers, 6 Waluigi 7 Daisy) and computer flags, or only MP3's results screen for a minigame type (MP3's:
// 0 4P, 1 1v3, 2 2v2, 3 battle) with these coins. While the lab is on, every scene change is logged (survey.cpp).
namespace {
    int lab_game = 0, lab_id = 0, lab_results = -1, lab_board_game = 0, lab_space = 0, lab_ui_pick = 0;
    int lab_chars[4] = { 0, 1, 2, 3 };
    int lab_cpu[4] = { 1, 1, 1, 1 };
    int lab_coins[4] = { 10, 0, -5, 3 };
    bool four(const char* v, int* out) {
        return sscanf(v, "%d,%d,%d,%d", &out[0], &out[1], &out[2], &out[3]) == 4;
    }
}
bool mpu_lab_on = false;
// A lab minigame's players' costumes: MPU_LAB_COSTUMES, as on the party page (ultimate_ui.cpp).
static void lab_dress() {
    const char* e = std::getenv("MPU_LAB_COSTUMES");
    int c[4];
    if (lab_game == 0 || e == nullptr || !four(e, c)) return;
    int chrs[4];
    for (int p = 0; p < 4; p++) chrs[p] = lab_chars[p] & 7;
    mpu_wear(chrs, c);
}
// Debug Tests' party (ultimate_ui.cpp): the lab's space type and flags (MPU_LAB_DUEL's) from the screen. Off again when
// any other party starts.
static std::atomic<bool> debug_on{ false };
static std::atomic<int> debug_space{ 0 }, debug_flags{ 0 }, debug_event{ 0 };
void mpu_debug_set(bool on, int space, int flags, int event) {
    debug_event = on ? event : 0;
    debug_space = on ? space : 0;
    debug_flags = on ? flags : 0;
    debug_on = on;
}
bool mpu_lab_option(const char* name, const char* value) {
    mpu_lab_on = true;
    if (strcmp(name, "minigame") == 0) return sscanf(value, "%d:%d", &lab_game, &lab_id) == 2;
    if (strcmp(name, "chars") == 0) return four(value, lab_chars);
    if (strcmp(name, "cpu") == 0) return four(value, lab_cpu);
    if (strcmp(name, "coins") == 0) return four(value, lab_coins);
    if (strcmp(name, "results") == 0) return sscanf(value, "%d", &lab_results) == 1;
    if (strcmp(name, "board-game") == 0) return sscanf(value, "%d", &lab_board_game) == 1;
    if (strcmp(name, "space") == 0) return sscanf(value, "%d", &lab_space) == 1;
    if (strcmp(name, "ui-pick") == 0) return sscanf(value, "%d", &lab_ui_pick) == 1;
    return false;
}
// --ultimate-lab-ui-pick n: Ultimate's own screens (ultimate_ui.cpp) choose n by themselves a few seconds after they
// open (tests: their buttons are the UI's, which the test input doesn't reach); 0 none.
int mpu_lab_ui_pick() { return lab_ui_pick; }
// Tests: MPU_LAB_AGAIN=<frame>:<pick>,...: on that game frame the main menu is asked for, and this is picked there.
bool mpu_lab_again(long frame) {
    static const char* const all = std::getenv("MPU_LAB_AGAIN");
    long at = 0;
    int pick = 0, used = 0;
    for (const char* t = all; t != nullptr && std::sscanf(t, "%ld:%d%n", &at, &pick, &used) == 2; t += used + (t[used] == ',')) if (at == frame) { lab_ui_pick = pick; return true; }
    return false;
}
// mpu_lab_get(s32 out[16]): 1 if the lab is on: out = game, id, chars[4], cpu[4], results type (-1 none), coins[4],
// board game (--ultimate-lab-board-game 1/2/3: a board's minigames always drawn from that game's; 0 any), space
// (--ultimate-lab-space <MP3 space type>: an MP1/MP2 board's blue spaces all that type, e.g. 5 Chance Time; 0 none),
// MPU_LAB_DUEL's flags, Debug Tests' event (the space it is on, + 1; 0 none).
static int lab_event() {
    return debug_on || !std::getenv("MPU_LAB_EVENT") ? debug_event.load() : std::atoi(std::getenv("MPU_LAB_EVENT")) + 1;
}
// (Debug Tests' "Bowser Bomb item game": an item space's outcome, 0 Toad's, 1 Baby Bowser's, else a minigame.)
extern "C" int mpu_item_space(int drawn) {
    static const char* const wheel = std::getenv("MPU_LAB_BOARD_GAME"); // tests: 5, the boss, needs the wheel
    if (mpu_lab_on && wheel != nullptr && std::atoi(wheel) == 5) return 4;
    return drawn < 2 && (mpu_lab_on || debug_on) && lab_event() == 994 ? 4 : drawn;
}
extern "C" void mpu_lab_get(uint8_t* rdram, recomp_context* ctx) {
    gpr out = (gpr)(int32_t)ctx->r4;
    static const char* duel = std::getenv("MPU_LAB_DUEL"); // tests: every landing a duel (patches/ultimate_roulette.c)
    static const char* pilot = std::getenv("MPU_LAB_PILOT"); // tests: a computer plays for the speedrun's person
    int v[20] = { lab_game, lab_id, lab_chars[0], lab_chars[1], lab_chars[2], lab_chars[3], lab_cpu[0], lab_cpu[1],
                  lab_cpu[2], lab_cpu[3], lab_results, lab_coins[0], lab_coins[1], lab_coins[2], lab_coins[3],
                  lab_board_game ? lab_board_game : std::getenv("MPU_LAB_BOARD_GAME") ? std::atoi(std::getenv("MPU_LAB_BOARD_GAME")) : 0,
                  debug_on ? debug_space.load() : lab_space, (duel ? std::atoi(duel) : 0) | debug_flags.load(),
                  lab_event(), pilot ? std::atoi(pilot) : 0 };
    static const char* const till = std::getenv("MPU_LAB_EVENT_TURNS"); // tests: the event in the first turns only
    if (till != nullptr && (int)MEM_BU(0, (gpr)(int32_t)0x800CD05B) > std::atoi(till)) v[18] = 0;
    if (v[18] == 994) v[15] = 3; // (one of MP3's)
    for (int i = 0; i < 20; i++) MEM_W(i * 4, out) = v[i];
    static const bool match = std::getenv("MPU_LAB_ONLINE") && std::getenv("MPU_LAB_EVENT"); // tests: an event in a match
    _return<s32>(ctx, mpu_lab_on || debug_on || match ? 1 : 0);
}
// Dizzy Dinghies' goal was crossed (us.toml's hook in it); what is asked with 0 forgets it.
static std::atomic<bool> dizzy_goal{ false };
extern "C" void mpu_dizzy_goal(void) { dizzy_goal = true; }
extern "C" void mpu_dizzy_lab(uint8_t* rdram, gpr boat) {
    static const char* const on = std::getenv("MPU_LAB_GOAL"); // (after so many of its frames)
    static const int when = on ? std::max(std::atoi(on), 600) : 0;
    static int turns = 0;
    if (!on || ++turns % (when + 300) != when) return;
    const gpr goal = (gpr)(int32_t)(0x80109E44u + MEM_W(0, (gpr)(int32_t)0x801097ECu) * 0x24);
    for (int i = 0; i < 3; i++) MEM_W(0x18 + i * 4, boat) = MEM_W(i * 4, goal);
    fprintf(stderr, "[ultimate-lab] Dizzy Dinghies: on the finish of course %d, boat %d\n", MEM_BU(0, (gpr)(int32_t)0x800CE20Au) + 1, MEM_H(0, (gpr)(int32_t)0x800CB894u) + 1);
}
extern "C" void mpu_dizzy_done(uint8_t* rdram, recomp_context* ctx) {
    if (_arg<0, s32>(rdram, ctx) == 0) dizzy_goal = false;
    _return<s32>(ctx, dizzy_goal ? 1 : 0);
}
// mpu_lab_log(what, a, b): the lab's log line.
extern "C" void mpu_lab_log(uint8_t* rdram, recomp_context* ctx) {
    static const char* what[] = { "minigame", "minigame not in the list", "results", "result back" };
    int k = _arg<0, s32>(rdram, ctx);
    fprintf(stderr, "[ultimate-lab] %s %d %d\n", (k >= 0 && k < 4) ? what[k] : "?", _arg<1, s32>(rdram, ctx), _arg<2, s32>(rdram, ctx));
    fflush(stderr);
}

// Chance Time's faces (MP1's 0x13/4, MP2's 0x44/2, a 32x32 picture a character): Waluigi's and Daisy's own while they
// play, at the number they have there, their colours put after the file's. Empty: as it is.
#include "ultimate_chance_faces.h"
int mpu_chance_number(uint8_t* rdram, int player);
static std::vector<uint8_t> chance_faces(uint8_t* rdram, bool two) {
    int who[4], number[4];
    bool own = true;
    for (int k = 0; k < 4; k++) {
        who[k] = MEM_BU(k * 0x38 + 3, (gpr)(int32_t)0x800D1108) & 7;
        own = (number[k] = mpu_chance_number(rdram, k)) == who[k] && own;
    }
    if (own) return {};
    std::vector<uint8_t> b = two ? fs_file_in(recomp::get_rom(), Mp2Offset + 0x41DD30, 0x44, 2) : fs_file_in(recomp::get_rom(), Mp1Offset + 0x31C7E0, 0x13, 4);
    if (b.size() < 0x2C) return {};
    const uint32_t pix = mpu_faces::u32(b, 8), pal = mpu_faces::u32(b, 0xC);
    int colours = b[0x1A];
    if (colours == 0 || pal + 2 * colours > b.size() || pix + 6 * 0x400 > pal) return {};
    b.resize(pal + 2 * colours); // (the colours are the file's end)
    const std::vector<uint8_t> theirs = b;
    for (int p = 0; p < 4; p++) if (who[p] < 6 && number[p] != who[p]) { // (somebody else is the same character)
        std::copy_n(theirs.begin() + pix + who[p] * 0x400, 0x400, b.begin() + pix + number[p] * 0x400);
    }
    for (int k = 0; k < 2; k++) {
        if (std::find(who, who + 4, 6 + k) == who + 4 || colours + 12 > 255) continue;
        const ChanceFace& face = kChanceFaces[two][k];
        for (int p = 0; p < 4; p++) if (who[p] == 6 + k) for (int i = 0; i < 0x400; i++) {
            const uint32_t at = pix + number[p] * 0x400;
            const uint8_t ground = theirs[at + 31];
            const char c = face.pixels[i];
            const int n = c <= '9' ? c - '0' : c - 'a' + 10;
            b[at + i] = n == 0 ? ground : uint8_t(colours + n - 1);
        }
        for (int i = 1; i < 13; i++) {
            b.push_back(uint8_t(face.colours[i] >> 8));
            b.push_back(uint8_t(face.colours[i]));
        }
        colours += 12;
    }
    b[0x1A] = uint8_t(colours);
    while (b.size() & 7) b.push_back(0);
    return b;
}

// Files of MP2's minigames made Waluigi's or Daisy's (k), which are no whole character: a minigame's own model with Luigi or
// Peach in it, theirs put there (mpu_transplant.h), and the faces' pictures, MP3's nearest. (As engines/mp2's helper has them.)
static std::vector<uint8_t> own_part(uint32_t id, int k) {
    const auto mp2 = [](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), Mp2Offset + 0x41DD30, d, f); };
    const auto mp3 = [](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), 0x557E20, d, f); };
    const uint32_t dir = id >> 16, n = id & 0xFFFF, own = k == 0 ? 8 : 9, stand = k == 0 ? 3 : 7;
    for (const mpu_transplant::File& f : mpu_transplant::mp2_files()) {
        if (((uint32_t)f.dir << 16 | f.file) != id || f.of != k) continue;
        if (dir == 0x27 && n <= 2) return k == 0 ? mpu_target::made(mp2(dir, n), mp3(8, 160), mp3(8, 2), 4, -25) : mpu_target::made(mp2(dir, n), mp3(9, 0), mp3(7, 2), 16, -40);
        static std::vector<mpu_transplant::Source> sources[2];
        static const uint32_t kinds[2][3] = { { 160, 161, 162 }, { 0, 1, 3 } };
        if (sources[k].empty()) for (int i = 0; i < 3; i++) {
            mpu_transplant::Source x{ mpu_transplant::read(mp2(stand, 0xD1 + i)), mpu_transplant::read(mp3(own, kinds[k][i])) };
            if (!x.stand_in.ok || !x.own.ok) { sources[k].clear(); return {}; }
            mpu_transplant::wholes(x.stand_in);
            mpu_transplant::wholes(x.own);
            sources[k].push_back(std::move(x));
        }
        return mpu_transplant::made(mp2(dir, n), sources[k], k == 0);
    }
    static const uint32_t scenes[][2] = {
        { 0xE0039, 0xA5 }, { 0xE003A, 0xA4 }, { 0xE003B, 0xA4 }, { 0xE0048, 0x25 }, { 0xE0049, 0x25 }, { 0xE004A, 0x1C }, { 0xE004B, 0x1C },
        { 0xF0010, 0xAA }, { 0xF0011, 0xAA }, { 0xF0012, 0xAA }, { 0xF0019, 0x1C }, { 0xF001A, 0x26 }, { 0xF001B, 0x1C }, { 0xF001C, 0x26 },
        { 0x230016, 0xA6 }, { 0x230017, 0xA5 }, { 0x230018, 0xA5 }, { 0x230019, 0x25 }, { 0x23001A, 0x26 }, { 0x23001B, 0x26 },
    };
    for (const auto& s : scenes) if (s[0] == id) return mp3(own, s[1]);
    static const uint32_t faces[2][14] = {
        { 163, 164, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xA6, 0xA8, 0xA4, 0xA6, 0xAA, 0xAA, 0xAB },
        { 26, 27, 0x1C, 0x1D, 0x1E, 0x25, 0x1E, 0x1D, 0x22, 0x1D, 0x25, 0x25, 0x26, 0x27 },
    };
    if (dir == stand && n >= 0xDE && n <= 0xEB) return mp3(own, faces[k][n - 0xDE]);
    return {};
}

// The same for MP1's (the models' heads, Bowser's shoulders, dolls, cars, flags).
static std::vector<uint8_t> own_part1(uint32_t id, int k) {
    const auto mp1 = [](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), Mp1Offset + 0x31C7E0, d, f); };
    const auto mp3 = [](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), 0x557E20, d, f); };
    for (const mpu_transplant::File& f : mpu_transplant::mp1_files()) {
        if (((uint32_t)f.dir << 16 | f.file) != id || f.of != k) continue;
        static std::vector<mpu_transplant::Source> sources[2];
        static const uint32_t kinds[2][2] = { { 160, 162 }, { 0, 3 } };
        if (sources[k].empty()) for (int i = 0; i < 2; i++) {
            mpu_transplant::Source x{ mpu_transplant::read(mp1(k == 0 ? 2 : 6, 0x9E + i)), mpu_transplant::read(mp3(8 + k, kinds[k][i])) };
            if (!x.stand_in.ok || !x.own.ok) { sources[k].clear(); return {}; }
            mpu_transplant::wholes(x.stand_in);
            mpu_transplant::wholes(x.own);
            sources[k].push_back(std::move(x));
        }
        std::vector<uint8_t> b = mpu_transplant::made(mp1(f.dir, f.file), sources[k], k == 0);
        // (Shy Guy Says' are plain all over themselves: with pictures their white flags came out grey, Waluigi's short of a corner)
        return b.empty() || f.dir == 0x3C ? b : mpu_transplant::pictured(b);
    }
    return {};
}

// mpu_vm_own_file(id, character, to, game): a file Mario Party's (1) or Mario Party 2's (2) own scenes ask for by Luigi's or Peach's name while the
// player is Waluigi or Daisy (6, 7), made his or hers: the model on Luigi's bones (mpu_rerig.h), a motion moved to it, a
// small picture redrawn (mpu_faces1.h). Its size, and the file at `to` unless that is 0; 0: nothing of theirs.
// (what Daisy carries in MP1: its place, bone 6 of Peach's, is set by the motions that carry. Hers go where Peach's do seen from
// the body, though her arms hang from elsewhere, and `out` further: Running of the Bulb's bulb went through her)
static void carried(std::vector<uint8_t>& b, const std::vector<uint8_t>& own, const mpu_rerig::Rig& peach, const mpu_rerig::Rig& daisy, double out) {
    using namespace mpu_rerig;
    constexpr int Hook = 6;
    if (peach.bones.size() <= Hook || daisy.bones.size() != peach.bones.size()) return;
    const Pose p = pose_at(own, peach.rest, 0), d = pose_at(b, daisy.rest, 0);
    std::vector<M> tp, td;
    std::vector<V> ap, ad;
    world(peach, p, tp, ap);
    world(daisy, d, td, ad);
    V off = (ap[Hook] - ap[0]) - (ad[Hook] - ad[0]);
    off[2] += out;
    off = off * flipped(td[daisy.bones[Hook].parent]);
    const uint32_t tracks = mpu_rerig::u16(b, 8), values = mpu_rerig::u32(b, 20);
    for (uint32_t t = 0; t < tracks; t++) {
        const uint32_t rec = mpu_rerig::u32(b, 24 + 4 * t);
        if (rec + 16 > b.size()) break;
        const uint32_t first = mpu_rerig::u16(b, rec + 12), keys = mpu_rerig::u16(b, rec + 14);
        const int axis = (int)b[rec + 1] - 0x45;
        if (b[rec] != 0x17 || mpu_rerig::u16(b, rec + 8) != (0x8000 | Hook) || axis < 0 || axis > 2 || values + 4 * (first + 3 * keys) > b.size()) continue;
        for (uint32_t j = 0; j < keys; j++) mpu_rerig::setf(b, values + 4 * (first + 3 * j), (float)(mpu_rerig::f32(b, values + 4 * (first + 3 * j)) + off[axis]));
    }
}
// Which of MP3's motions is Waluigi's own for a win or a loss in a minigame of MP1's or MP2's (their Luigi's was moved to him),
// by its number there; -1 neither. MP2 and MP3 number a character's seven wins, then five
// losses, the same way; MP1 has them in another order (tmp/pyz/walall.py draws each beside his).
static int won_as(bool two, uint32_t n) {
    if (two) return n >= 78 && n <= 89 ? (int)n - 78 + 47 : -1;
    static const int8_t mp1[8] = { 47, 50, 51, 51, 54, 57, 58, 58 }; // 56 to 63
    return n >= 56 && n <= 63 ? mp1[n - 56] : n == 15 ? 48 : n == 16 ? 55 : -1; // (16: Luigi sits down, sad)
}
// MP1's scenes ask a character's model for a part by its name (the head on a pin of Bowl Over, on a balloon). Luigi's (so
// Waluigi's too) and Yoshi's parts have other names in MP2's and MP3's models: MP1's, where one is asked for.
static void mp1_names(std::vector<uint8_t>& b) {
    static const std::pair<std::string, std::string> kNames[] = { { "c001_000-atama_2", "Luigi1-atama_2" },
        { "c001_000-karada_1", "Luigi1-karada_1_2_1" }, { "c003_000-yoshi_body_2_3", "c003_000-yoshi_body_2" } };
    const auto r32 = [&](size_t i) { return (uint32_t)b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3]; };
    const auto w32 = [&](size_t i, uint32_t v) { for (int k = 0; k < 4; k++) b[i + k] = (uint8_t)(v >> (24 - 8 * k)); };
    if (b.size() < 20 || r32(0) != 0x464F524D) return;
    for (size_t at = 12; at + 10 <= b.size();) {
        const uint32_t size = r32(at + 4);
        if (size > b.size() - at - 8) return;
        if (r32(at) != 0x53545247) { at += 8 + size + (size & 1); continue; } // "STRG"
        const size_t from = at + 8, count = b[from] << 8 | b[from + 1];
        std::vector<uint8_t> lengths, text;
        size_t s = from + 2 + count;
        if (s > from + size) return;
        for (size_t k = 0; k < count; k++) {
            const size_t len = b[from + 2 + k];
            if (s + len > from + size) return;
            std::string name(b.begin() + s, b.begin() + s + len);
            for (const auto& q : kNames) if (name == q.first) { name = q.second; break; }
            lengths.push_back((uint8_t)name.size());
            text.insert(text.end(), name.begin(), name.end());
            s += len;
        }
        const size_t end = std::min(b.size(), from + size + (size & 1));
        std::vector<uint8_t> now = { b[from], b[from + 1] };
        now.insert(now.end(), lengths.begin(), lengths.end());
        now.insert(now.end(), text.begin(), text.end());
        now.insert(now.end(), b.begin() + s, b.begin() + from + size);
        w32(at + 4, (uint32_t)now.size());
        w32(4, r32(4) + (uint32_t)(now.size() + (now.size() & 1)) - (uint32_t)(end - from));
        if (now.size() & 1) now.push_back(0);
        b.erase(b.begin() + from, b.begin() + end);
        b.insert(b.begin() + from, now.begin(), now.end());
        return;
    }
}
// mpu_page_draw(tongues, to): the picture on the instruction page of Yoshi's Tongue Meeting, else of Same Game.
extern "C" void mpu_page_draw(uint8_t* rdram, recomp_context* ctx) {
    static std::vector<uint16_t> made[2];
    auto& picture = made[ctx->r4 != 0];
    if (picture.empty()) {
        picture.assign(mpu_page_picture::W * mpu_page_picture::H, 1);
        const auto file = [](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), Mp1Offset + 0x31C7E0, d, f); };
        if (ctx->r4 != 0) mpu_page_picture::tongues(file, picture.data());
        else mpu_page_picture::same_game(file, picture.data());
    }
    for (size_t k = 0; k < picture.size(); k++) MEM_H(2 * k, ctx->r5) = picture[k];
}
extern "C" void mpu_vm_own_file(uint8_t* rdram, recomp_context* ctx) {
    static std::map<uint32_t, std::vector<uint8_t>> all_files[2];
    static mpu_rerig::Carry all_carries[2][8];
    const bool two = (ctx->r7 & 0xFF) == 2, as_motion = (ctx->r7 & 0x100) != 0;
    auto& files = all_files[two];
    auto& carries = all_carries[two];
    const uint32_t id = (uint32_t)ctx->r4, to = (uint32_t)ctx->r6, dir = id >> 16, n = id & 0xFFFF;
    const int chr = (int)(int32_t)ctx->r5, k = chr - 6;
    ctx->r2 = 0;
    if (chr >> 8 == 1) { // Yoshi's Tongue Meeting's Yoshi in a costume (chr & 0xFF)
        static std::map<int, std::vector<uint8_t>> made;
        const int worn = chr & 0xFF;
        if (!present[2] || id != 0x1A0004) return;
        if (!made.count(worn)) {
            made[worn] = mpu_costumes_made::tongue_yoshi(worn, [](int game, int d, int f) { return fs_file_in(recomp::get_rom(), game == 1 ? Mp1Offset + 0x31C7E0 : Mp2Offset + 0x41DD30, d, f); });
            if (const char* lab = std::getenv("MPU_LAB_COSTUME_FILES")) std::ofstream(std::string(lab) + "y" + std::to_string(worn) + ".hmf", std::ios::binary).write((const char*)made[worn].data(), made[worn].size()); // (tests)
        }
        const std::vector<uint8_t>& b = made[worn];
        if (to != 0) for (size_t i = 0; i < b.size(); i++) MEM_B(i, (gpr)(int32_t)to) = (int8_t)b[i];
        ctx->r2 = (gpr)(int32_t)b.size();
        return;
    }
    if (id == (two ? 0x440002u : 0x130004u)) { // Chance Time's faces on the blocks, by who plays
        std::vector<uint8_t> b = chance_faces(rdram, two);
        if (to != 0) for (size_t i = 0; i < b.size(); i++) MEM_B(i, (gpr)(int32_t)to) = (int8_t)b[i];
        ctx->r2 = (gpr)(int32_t)b.size();
        return;
    }
    // (the other six are MP1's own there, unless they wear one of MP2's costumes: that model on MP1's bones)
    if (chr < 0 || chr > 7) return;
    static const int8_t kMp1Dir[8] = { 1, 2, 6, 3, 4, 5, 2, 6 }, kMp2Dir[8] = { 2, 3, 7, 4, 5, 6, 3, 7 };
    const uint32_t stand = two ? kMp2Dir[chr] : kMp1Dir[chr], high = two ? 0xD1 : 0x9E, low = two ? 0xD3 : 0x9F;
    const bool a_model = dir == stand && n >= high && n <= (two ? 0xDDu : low);
    const int worn_now = mpu_worn_by(chr, a_model ? id : 0, MEM_W(0, (gpr)(int32_t)0x800CE200), a_model && to != 0);
    const int costume = worn_now >= 1 && worn_now <= 5 && present[2] && (chr < 6 || costumes_made == 30) ? worn_now : 0;
    if (chr < 6 && (two || costume == 0)) return;
    const bool body = dir == stand, picture = chr < 6 ? false : two ? mpu_faces2::whose(id) == k : (dir == 0 || dir == 10 || dir == 16 || dir == 0x30 || dir == 0x3A || dir == 0x43) &&
        (mpu_faces::portrait(id) ? (id < 0x100082) == (k == 0) : mpu_faces::whose(id) == k);
    if (chr >= 6) {
        static std::map<uint32_t, std::vector<uint8_t>> all_parts[2];
        auto& parts = all_parts[two];
        const uint32_t key = id | (uint32_t)chr << 28 | (as_motion ? 1u << 27 : 0);
        // A whole Luigi or Peach that a scene takes only the movement of (Mecha-Marathon's page of rules): moved to his or her bones
        // as the movements in files of their own are. (As a part it was the stand-in's still: his head stood off his neck.)
        if (as_motion && !parts.count(key)) {
            const auto stand_file = [two](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), two ? Mp2Offset + 0x41DD30 : Mp1Offset + 0x31C7E0, d, f); };
            if (!carries[chr].ok()) mpu_rerig::made(fs_file_in(recomp::get_rom(), 0x557E20, k == 0 ? 8 : 9, k == 0 ? 160 : 0), stand_file(stand, high),
                fs_file_in(recomp::get_rom(), 0x557E20, k == 0 ? 8 : 7, 0), stand_file(stand, 0), k == 0, k == 0 ? 0.92 : 1.0, carries[chr]);
            parts[key] = mpu_rerig::moved(stand_file(dir, n), stand_file(stand, high), carries[chr]);
        }
        // The same figure on that page itself, standing as its own movement has it: the whole of his or hers made over on it.
        if (two && !as_motion && dir == 0x35 && (n == 0x23 || n == 0x24) && !parts.count(key)) {
            const auto stand_file = [](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), Mp2Offset + 0x41DD30, d, f); };
            mpu_rerig::Carry carry;
            std::vector<uint8_t> b = mpu_rerig::made(fs_file_in(recomp::get_rom(), 0x557E20, k == 0 ? 8 : 9, k == 0 ? 160 : 0), stand_file(dir, n),
                fs_file_in(recomp::get_rom(), 0x557E20, k == 0 ? 8 : 7, 0), stand_file(stand, 0), k == 0, k == 0 ? 0.92 : 1.0, carry);
            if (!b.empty()) parts[key] = std::move(b);
        }
        if (!parts.count(key)) parts[key] = two ? own_part(id, k) : own_part1(id, k);
        if (const std::vector<uint8_t>& b = parts[key]; !b.empty()) {
            if (to != 0) for (size_t i = 0; i < b.size(); i++) MEM_B(i, (gpr)(int32_t)to) = (int8_t)b[i];
            ctx->r2 = (gpr)(int32_t)b.size();
            return;
        }
    }
    if (!body && !picture) return;
    auto load = [two](bool mp3, uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), mp3 ? 0x557E20 : two ? Mp2Offset + 0x41DD30 : Mp1Offset + 0x31C7E0, d, f); };
    auto model = [&] {
        if (chr < 6) { // (as engines/mp1's helper makes it)
            const auto mp2 = [](uint32_t d, uint32_t f) { return fs_file_in(recomp::get_rom(), Mp2Offset + 0x41DD30, d, f); };
            return mpu_rerig::made(mp2(kMp2Dir[chr], 0xD5 + 2 * (costume - 1)), load(false, stand, high), mp2(kMp2Dir[chr], 0), load(false, stand, 0), false, 1.0, carries[chr]);
        }
        const std::vector<uint8_t> worn = costume ? fs_file_in(recomp::get_rom(), bomb_fs, 0, 10 + k * 15 + (costume - 1) * 3) : std::vector<uint8_t>();
        if (!worn.empty()) return mpu_rerig::made(worn, load(false, stand, high), load(true, k == 0 ? 8 : 7, 0), load(false, stand, 0), k == 0, k == 0 ? 0.92 : 1.0, carries[chr]);
        return mpu_rerig::made(load(true, k == 0 ? 8 : 9, k == 0 ? 160 : 0), load(false, stand, high), load(true, k == 0 ? 8 : 7, 0),
                               load(false, stand, 0), k == 0, k == 0 ? 0.92 : 1.0, carries[chr]);
    };
    const bool out = !two && chr == 7 && body && (ctx->r7 & 0x200) != 0;
    const int won = !picture && chr == 6 && (ctx->r7 & 0x400) != 0 ? won_as(two, n) : -1;
    const uint32_t mine = picture ? id : (won >= 0 ? 1u << 31 : 0) | id | (uint32_t)costume << 24 | (out ? 1u << 27 : 0) | (uint32_t)chr << 28, whole = stand << 16 | high | (uint32_t)costume << 24 | (uint32_t)chr << 28;
    auto it = files.find(mine);
    if (it == files.end()) {
        std::vector<uint8_t> b;
        if (picture) b = two ? mpu_faces2::redrawn(load, id) : mpu_faces::redrawn(load, id);
        else {
            if (!files.count(whole)) { std::vector<uint8_t> made = model(); if (!two) mp1_names(made); files[whole] = std::move(made); }
            if (n >= high && n <= (two ? 0xDDu : low)) b = files[whole]; // (MP2's from 0xD4 on: the teams' colours)
            else if (carries[chr].ok()) {
                b = load(false, stand, n);
                using namespace mpu_rerig;
                if (b.size() < 24 || mpu_rerig::u32(b, 0) != 0x4D544E58) b.clear(); // "MTNX"
                const uint32_t tracks = b.empty() ? 0 : mpu_rerig::u16(b, 8), values = b.empty() ? 0 : mpu_rerig::u32(b, 20);
                for (uint32_t t = 0; t < tracks; t++) {
                    const uint32_t rec = mpu_rerig::u32(b, 24 + 4 * t);
                    if (rec + 16 > b.size()) break;
                    const uint32_t node = mpu_rerig::u16(b, rec + 8), first = mpu_rerig::u16(b, rec + 12), keys = mpu_rerig::u16(b, rec + 14);
                    const int axis = (int)b[rec + 1] - 0x45, bone = node & 0x7FFF;
                    if (b[rec] != 0x17 || !(node & 0x8000) || axis < 0 || axis > 2 || values + 4 * (first + 3 * keys) > b.size()) continue;
                    for (uint32_t j = 0; j < keys; j++) {
                        const uint32_t at = values + 4 * (first + 3 * j);
                        const float v = f32(b, at), in = f32(b, at + 4), out = f32(b, at + 8);
                        setf(b, at, carries[chr].value(bone, axis, v));
                        setf(b, at + 4, carries[chr].slope(bone, axis, v, in));
                        setf(b, at + 8, carries[chr].slope(bone, axis, v, out));
                    }
                }
                if (!b.empty() && chr >= 6) { // (his feet on the floor the stand-in's are on)
                    static std::map<uint32_t, mpu_rerig::Corners> models[2];
                    const uint32_t theirs = stand << 16 | high;
                    models[two].try_emplace(theirs, load(false, stand, high));
                    models[two].try_emplace(whole, files[whole]);
                    const auto& st = models[two].at(theirs);
                    static std::map<uint32_t, double> floors[2];
                    if (st.rig.ok && !floors[two].count(theirs)) floors[two][theirs] = st.lowest(pose_at(load(false, stand, 0), st.rig.rest, 0));
                    if (won >= 0 && st.rig.ok) {
                        static const mpu_rerig::Corners self(load(true, 8, 160));
                        std::vector<uint8_t> own = brought(load(true, 8, won), self, load(true, 8, 0), models[two].at(whole), carries[chr], floors[two][theirs]);
                        if (!own.empty()) b = std::move(own);
                    } else if (st.rig.ok) planted(b, load(false, stand, n), st, models[two].at(whole), floors[two][theirs]);
                    // (what holds the drill of Crazy Cutter, and what plays Mario Bandstand's drums and violin)
                    if (st.rig.ok && !two && chr == 6 && (n == 0x54 || n == 0x88 || n == 0x89 || n == 0x8B || n == 0x8C || n == 0x91))
                        held(b, load(false, stand, n), st, models[two].at(whole), n == 0x88 || n == 0x89 ? V{ -3, -12, -4 } : V{}); // (his bigger glove behind the violin's neck)
                    if (st.rig.ok && !two && chr == 7) carried(b, load(false, stand, n), st.rig, models[two].at(whole).rig, out ? 12.0 : 0.0);
                }
            }
        }
        it = files.insert_or_assign(mine, std::move(b)).first;
    }
    const std::vector<uint8_t>& b = it->second;
    if (to != 0) for (size_t i = 0; i < b.size(); i++) MEM_B(i, (gpr)(int32_t)to) = (int8_t)b[i];
    ctx->r2 = (gpr)(int32_t)b.size();
}
