// MP1's and MP2's minigames on MP3's engine (ultimate_vm.cpp): for whom each file, voice and name is, of the two who share Luigi's
// number and the two who share Peach's. The rules are the helper programs' (engines/mp2/src/game/ultimate_helper.cpp's
// mpu_swap_file and mpu_big_names), on what the scene's code reads in the window. Included inside ultimate_vm.cpp's
// namespace, after its memory functions.
#pragma once

namespace who {
    bool any[2] = {}; // Waluigi plays, Daisy plays

    void begin(uint8_t* rdram, bool one_player) {
        int32_t party[4];
        for (int p = 0; p < 4; p++) party[p] = MEM_BU(p * 0x38 + 3, (gpr)(int32_t)Mp3Players);
        any[0] = any[1] = false;
        for (int32_t c : party) if (c == 6 || c == 7) any[c - 6] = true;
        mpu_pick::party(party);
        mpu_pick::hero = -1;
        mpu_pick::scene(one_player);
    }
    // The scene's code read player `slot`'s character.
    void looked_up(uint8_t* rdram, int slot) {
        const int chr = MEM_BU(slot * 0x38 + 3, (gpr)(int32_t)Mp3Players);
        mpu_pick::looked_up(slot, chr == 6 ? 1 : chr == 7 ? 2 : chr);
    }
    // The next file of a pair's is for this player, and the next voice theirs.
    void for_player(uint8_t* rdram, int slot) {
        if (slot < 0 || slot > 3) return;
        for (int i = 0; i < 2; i++) mpu_character_read(rdram, (uint32_t)slot); // (twice: it is sure)
        looked_up(rdram, slot);
        for (mpu_pick::Pair& p : mpu_pick::pairs) {
            p.scan = p.looked_up >= 0 ? 1u << p.looked_up : 0;
            p.sure = p.looked_up >= 0;
        }
    }
    bool speaks(int k) {
        const mpu_pick::Pair& p = mpu_pick::pairs[k];
        if (p.players.empty()) return false;
        if (std::find(p.swapped.begin(), p.swapped.end(), !p.swapped[0]) == p.swapped.end()) return p.swapped[0]; // (all alike: several of one character)
        return p.spoke >= 0 && p.swapped[p.spoke];
    }

    // In a board's scenes the patches say whose the next voice is (ultimate_vm.c, says).
    bool told(uint8_t* rdram, int k) { return rd32(rdram, win(0x802F0064u)) == (uint32_t)(6 + k); }

    // Scenes' own expressions of Luigi and Peach (the file, whose).
    const std::pair<uint32_t, int> SceneFaces[] = {
        { 0xE0039, 0 }, { 0xE003A, 0 }, { 0xE003B, 0 }, { 0xE0048, 1 }, { 0xE0049, 1 }, { 0xE004A, 1 }, { 0xE004B, 1 },
        { 0xF0010, 0 }, { 0xF0011, 0 }, { 0xF0012, 0 }, { 0xF0019, 1 }, { 0xF001A, 1 }, { 0xF001B, 1 }, { 0xF001C, 1 },
        { 0x230016, 0 }, { 0x230017, 0 }, { 0x230018, 0 }, { 0x230019, 1 }, { 0x23001A, 1 }, { 0x23001B, 1 },
    };
    // Whether `file` is read for Waluigi (6) or Daisy (7); 0 for the one it is of. Each read counts.
    int file(uint32_t file) {
        if (game == 0) {
            const uint32_t dir = file >> 16, n = file & 0xFFFF;
            const int k = dir == 2 ? 0 : dir == 6 ? 1 : -1; // (Luigi's files, Peach's)
            for (const mpu_transplant::File& f : mpu_transplant::mp1_files())
                if (((uint32_t)f.dir << 16 | f.file) == file) return any[f.of] && mpu_pick::swapped(f.of, file, true) ? 6 + f.of : 0;
            if (const int f = mpu_faces::whose(file); f >= 0) return any[f] && mpu_pick::swapped(f, file, false) ? 6 + f : 0;
            return k >= 0 && any[k] && mpu_pick::swapped(k, file, n == 0x9E || n == 0x9F) ? 6 + k : 0;
        }
        for (const mpu_transplant::File& f : mpu_transplant::mp2_files()) {
            if (((uint32_t)f.dir << 16 | f.file) == file) return any[f.of] && mpu_pick::swapped(f.of, file, true) ? 6 + f.of : 0;
        }
        for (const auto& [f, of] : SceneFaces) if (f == file) return any[of] && mpu_pick::swapped(of, file, false) ? 6 + of : 0;
        if (const int f = mpu_faces2::whose(file); f >= 0) return any[f] && mpu_pick::swapped(f, file, false) ? 6 + f : 0;
        const uint32_t n = file & 0xFFFF;
        const int k = file >> 16 == 3 ? 0 : file >> 16 == 7 ? 1 : -1;
        if (k < 0 || !any[k]) return 0;
        return mpu_pick::swapped(k, file, n >= 0xD1 && n <= 0xDD) ? 6 + k : 0;
    }

    // The names in the big letters' texts ("PEACH WON!"), which its code looks up by character as it draws them, in the
    // pointers at 0x800CD028 (seven, then three free words). With both of a pair playing, whose each name is is settled
    // as the text starts, and Waluigi's and Daisy's have numbers 7 and 8.
    constexpr uint32_t Names = 0x800CD028u, Own = 0x802F8000u;
    bool open[2] = {};
    bool duel = false; // one of the six duels (their overlays), which put the placing there: 0 who won, not their coins
    // Whether both characters of a pair are played, by two players or more (two Peaches and a Daisy).
    bool mixed(int k) {
        const std::vector<bool>& s = mpu_pick::pairs[k].swapped;
        return any[k] && s.size() > 1 && std::find(s.begin(), s.end(), !s[0]) != s.end();
    }
    // Whose the `n` names of a pair's in a text are, in order: everyone's of them, or the winners' (those who `won`, bits by
    // index), or all one winner's character's if the winners are alike. False: not to be told yet (`of` is a guess).
    bool whose_names(const mpu_pick::Pair& p, int n, uint32_t won, int (&of)[4]) {
        const int size = (int)p.players.size();
        int winners[4], w = 0;
        bool alike = true;
        for (int i = 0; i < size; i++) if (won >> i & 1) {
            winners[w++] = i;
            alike = alike && p.swapped[i] == p.swapped[winners[0]];
        }
        const int first = p.spoke >= 0 ? p.spoke : 0;
        for (int i = 0; i < 4; i++) of[i] = n >= size ? i % size : w == n ? winners[i % w] : w > 0 && alike ? winners[0] : (first + i) % size;
        return n >= size || w == n || (w > 0 && alike);
    }
    uint32_t winners(uint8_t* rdram, const mpu_pick::Pair& p) {
        uint32_t won = 0;
        for (size_t i = 0; i < p.players.size(); i++) if ((MEM_HU(0, (gpr)(int32_t)win(0x800FD2C0u + p.players[i] * 0x34 + 0xC)) != 0) != duel) won |= 1u << i;
        return won;
    }
    void name(uint8_t* rdram, int n, uint32_t to) { wr32(rdram, win(Names + 4 * n), win(to)); }
    // The numbers a pair's names in a text have: their own, the one after the seven, and the last (only one pair can have three).
    int name_at(int k, int i) { return i == 0 ? k + 1 : i == 1 ? k + 7 : 9; }
    int named[2] = {}; // how many names of the pair's the text has
    void settle(uint8_t* rdram, int k) {
        const mpu_pick::Pair& p = mpu_pick::pairs[k];
        int of[4];
        open[k] = !whose_names(p, named[k], winners(rdram, p), of);
        for (int i = 0; i < named[k] && i < 3; i++) name(rdram, name_at(k, i), Own + 16 * (p.swapped[of[i]] ? k : 2 + k));
    }
    void big_names_drawn(uint8_t* rdram) { // (the coins may come right after the text)
        for (int k = 0; k < 2; k++) if (open[k] && mixed(k)) settle(rdram, k);
    }
    void big_names(uint8_t* rdram, recomp_context* ctx) {
        static const char texts[4][9] = { "WALUIGI", " DAISY ", " LUIGI ", " PEACH " };
        for (int n = 0; n < 4; n++) for (int i = 0; i < 8; i++) MEM_B(i, (gpr)(int32_t)win(Own + 16 * n)) = texts[n][i];
        bool both[2];
        for (int k = 0; k < 2; k++) {
            both[k] = mixed(k);
            name(rdram, k + 1, Own + 16 * (any[k] && !both[k] ? k : 2 + k));
            name(rdram, k + 7, Own + 16 * k);
            open[k] = false;
        }
        if (((uint32_t)ctx->r4 & 0xFF) == 8 && (uint32_t)ctx->r5 >= 0x80000000u) { // a text of its own (Face Lift's four names, a corner each)
            const int p = ((int32_t)ctx->r7 > 0x78 ? 2 : 0) + ((int32_t)ctx->r6 > 0xA0 ? 1 : 0);
            // Each stays by its face, which a wider picture spreads out (the shape every copy of a match agreed on).
            if (scene_overlay == 0x21) ctx->r6 = (gpr)(int32_t)(160.0f + ((int32_t)ctx->r6 - 160) * std::fmax(1.0f, mp_display_list::play_aspect() / (4.0f / 3.0f)));
            const int k = MEM_BU(p * 0x38 + 3, (gpr)(int32_t)0x800D1108) - 6;
            if (k != 0 && k != 1) return;
            const uint32_t to = Own + 0x40 + 16 * k; // (letters of two bytes each)
            for (int i = 0, n = 0; i < 7; i++) {
                const char c = texts[k][i];
                if (c == ' ') continue;
                MEM_B(n++, (gpr)(int32_t)win(to)) = (int8_t)0x82;
                MEM_B(n++, (gpr)(int32_t)win(to)) = (int8_t)(0x60 + c - 'A');
                MEM_H(n, (gpr)(int32_t)win(to)) = 0;
            }
            ctx->r5 = (gpr)(int32_t)win(to);
            return;
        }
        int count = 0;
        switch ((uint32_t)ctx->r4 & 0xFF) {
            case 6: case 7: case 0xA: count = 1; break;
            case 0x11: count = 2; break;
            case 0x15: count = 3; break;
            case 0x16: count = 4; break;
        }
        gpr* const reg[3] = { &ctx->r5, &ctx->r6, &ctx->r7 };
        for (int k = 0; k < 2; k++) {
            if (!both[k]) continue;
            named[k] = 0;
            for (int i = 0; i < count && named[k] < 3; i++) {
                if ((i < 3 ? (int32_t)*reg[i] : (int32_t)MEM_W(0x10, ctx->r29)) != k + 1) continue;
                const int n = name_at(k, named[k]++);
                if (i < 3) *reg[i] = (gpr)n; else MEM_W(0x10, ctx->r29) = n;
            }
            if (named[k] > 0) settle(rdram, k);
        }
    }

    // Places in its code where that is said: an instruction no such processor has stands there (31, what to do and the
    // place's number), and the one it stands for is run after it. (engines/mp2/us.toml's hooks of the same names.)
    enum What { NAMES, DRAWN, PLAYER_B2, DANCE, PLAYER_16, PLAYER_4C, PLAYER_17, VOICE_17, VOICE_18, VOICE_START, BAND_FILE, BAND_ICON, BAND_FACE };
    struct Place { uint32_t at; int overlay; What what; uint32_t was = 0; };
    Place places[] = {
        { 0x800691FC, -1, NAMES }, { 0x8006BEE8, -1, DRAWN }, { 0x8006C3F4, -1, DRAWN }, { 0x8006F10C, -1, DRAWN },
        { 0x8006FCE4, -1, DRAWN }, { 0x800708AC, -1, DRAWN },
        { 0x80104EF4, 0x11, PLAYER_B2 }, { 0x80106DBC, 0x11, DANCE }, // Move to the Music: its players, their steps
        { 0x80109A28, 7, PLAYER_16 },   // Grab Bag: the names in the corners
        { 0x80105F7C, 0x17, PLAYER_4C },  // Archer-ival: the wooden boards
        { 0x8010756C, 11, PLAYER_17 },  // Day at the Races: the bubble over a runner
        { 0x80105510, 0x18, BAND_FILE }, { 0x8010569C, 0x18, BAND_ICON }, { 0x801056D0, 0x18, BAND_ICON }, // Toad Bandstand
        { 0x80105704, 0x18, BAND_ICON }, { 0x80105784, 0x18, BAND_ICON }, { 0x80109690, 0x18, BAND_ICON },
    };
    int dance_button = -1; // Move to the Music's step whose sound starts: A, B, Z, up, down, left, right
    // Toad Bandstand has one icon a character, six, so of two players with one number (Luigi and Waluigi) the first had none:
    // the second has one of a character's who doesn't play. Player `slot`'s icon:
    int band_icon(uint8_t* rdram, int slot) {
        int own[4], used = 0;
        for (int p = 0; p < 4; p++) used |= 1 << (own[p] = MEM_B(p * 0x34 + 4, (gpr)(int32_t)win(0x800FD2C0u)) & 7);
        for (int p = 0; p <= slot; p++) {
            bool again = false;
            for (int q = 0; q < p; q++) again = again || own[q] == own[p];
            if (!again) continue;
            int spare = 0;
            while (used >> spare & 1) spare++;
            used |= 1 << spare;
            if (p == slot) return spare;
        }
        return own[slot];
    }
    int band_player(uint8_t* rdram, int order) { return MEM_BU(order, (gpr)(int32_t)win(0x8010DAA2u)) & 3; } // (the staves' order)
    void put(uint8_t* rdram, int overlay) {
        duel = overlay >= 0x40 && overlay <= 0x4A && !(overlay & 1);
        for (size_t n = 0; n < std::size(places); n++) {
            Place& p = places[n];
            if (p.overlay != overlay) continue;
            const uint32_t now = rd32(rdram, win(p.at));
            if (now >> 26 != 31) p.was = now;
            wr32(rdram, win(p.at), 31u << 26 | (uint32_t)n);
        }
    }
    uint32_t at_place(uint8_t* rdram, recomp_context* ctx, uint32_t n) {
        const Place& p = places[n % std::size(places)];
        switch (p.what) {
            case NAMES: big_names(rdram, ctx); break;
            case DRAWN: big_names_drawn(rdram); break;
            case PLAYER_B2: for_player(rdram, (int)MEM_B(1, ctx->r2)); break;
            case DANCE: {
                const int slot = (int)MEM_B(1, ctx->r19);
                for_player(rdram, slot);
                if (slot >= 0 && slot < 4) dance_button = MEM_H(0, (gpr)(int32_t)win(0x8010D7ACu + 2 * slot));
                break;
            }
            case PLAYER_16: for_player(rdram, (int16_t)ctx->r16); break;
            case PLAYER_4C: for_player(rdram, (int)MEM_BU(0x4C, ctx->r18)); break;
            case PLAYER_17: for_player(rdram, (int)ctx->r17); break;
            case BAND_FILE: { // the files' loop: 9 others, then the six icons
                const int icon = (int16_t)ctx->r18 - 9;
                for (int q = 0; icon >= 0 && q < 4; q++) {
                    if (band_icon(rdram, q) != icon) continue;
                    const int chr = MEM_B(q * 0x34 + 4, (gpr)(int32_t)win(0x800FD2C0u)) & 7;
                    MEM_W(0x10 + (9 + icon) * 4, ctx->r29) = (int32_t)rd32(rdram, win(0x8010D140u) + (9 + chr) * 4);
                    for_player(rdram, q);
                }
                break;
            }
            case BAND_ICON:
                ctx->r2 = band_icon(rdram, band_player(rdram, (int)ctx->r16));
                break;
            default: break;
        }
        return p.was;
    }

    // --- MP1's: the names in its data (8 bytes each, backwards: .. PEACH, LUIGI, MARIO: in capitals, as written and with a
    // space after), its own again unless only Waluigi or only Daisy of a pair plays; two scenes have capitals of their own.
    void names1(uint8_t* rdram, uint32_t from, uint32_t to) {
        static const char own[3][2][9] = { { "PEACH\0\0", "LUIGI\0\0" }, { "Peach\0\0", "Luigi\0\0" }, { "Peach \0", "Luigi \0" } };
        static const char mine[3][2][9] = { { "DAISY\0\0", "WALUIGI" }, { "Daisy\0\0", "Waluigi" }, { "Daisy \0", "Waluigi" } };
        const auto is = [&](uint32_t a, const char* s) { for (int i = 0; i < 8; i++) if (MEM_B(i, (gpr)(int32_t)a) != s[i]) return false; return true; };
        const auto put = [&](uint32_t a, const char* s) { for (int i = 0; i < 8; i++) MEM_B(i, (gpr)(int32_t)a) = s[i]; };
        for (uint32_t a = win(from); a < win(to); a += 4) for (int t = 0; t < 3; t++) {
            if (!is(a, own[t][0]) && !is(a, mine[t][0])) continue;
            if (!is(a + 8, own[t][1]) && !is(a + 8, mine[t][1])) continue;
            for (int k = 0; k < 2; k++) {
                const mpu_pick::Pair& p = mpu_pick::pairs[k];
                bool real = false;
                for (bool swapped : p.swapped) real = real || !swapped;
                put(a + (k == 0 ? 8 : 0), any[k] && !real ? mine[t][1 - k] : own[t][1 - k]);
            }
        }
    }

    // The names in MP1's big letters ("LUIGI WINS!") are looked up by character too, in six pointers at 0x800C624C (Mario,
    // Luigi, Peach, Yoshi, Wario, DK), as GMesCreate's kinds 4 and 5 (one name), 15 (two) and 19 (three) say. With both of a
    // pair playing, whose each is is settled as MP2's is; a second of the pair's gets the place of a character who doesn't play.
    constexpr uint32_t Names1 = 0x800C624Cu;
    constexpr uint32_t Own1[6] = { 0x800CBA68u, 0x800CBA60u, 0x800CBA58u, 0x800CBA50u, 0x800CBA48u, 0x800CBA44u };
    bool open1[2] = {};
    uint32_t winners1(uint8_t* rdram, const mpu_pick::Pair& p) {
        uint32_t won = 0;
        for (size_t i = 0; i < p.players.size(); i++) if (MEM_HU(0, (gpr)(int32_t)win(0x800F32B0u + p.players[i] * 0x30 + 0xA)) != 0) won |= 1u << i;
        return won;
    }
    void name1(uint8_t* rdram, int chr, int text) { wr32(rdram, win(Names1 + 4 * chr), win(Own + 16 * text)); }
    int named1[2] = {}, name1_at[2][3] = {}; // how many of the pair's the text has, and their numbers
    void settle1(uint8_t* rdram, int k) {
        const mpu_pick::Pair& p = mpu_pick::pairs[k];
        int of[4];
        open1[k] = !whose_names(p, named1[k], winners1(rdram, p), of);
        for (int i = 0; i < named1[k]; i++) name1(rdram, name1_at[k][i], p.swapped[of[i]] ? k : 2 + k);
    }
    void big_names1_drawn(uint8_t* rdram) {
        for (int k = 0; k < 2; k++) if (open1[k] && mixed(k)) settle1(rdram, k);
    }
    void big_names1(uint8_t* rdram, recomp_context* ctx) {
        static const char texts[4][8] = { "WALUIGI", "DAISY\0", "LUIGI\0", "PEACH\0" };
        const int kind = (int)ctx->r4 & 0xFF, count = kind == 4 || kind == 5 ? 1 : kind == 15 ? 2 : kind == 19 ? 3 : 0;
        if (count == 0) return;
        for (int n = 0; n < 4; n++) for (int i = 0; i < 8; i++) MEM_B(i, (gpr)(int32_t)win(Own + 16 * n)) = texts[n][i];
        for (int n = 0; n < 6; n++) wr32(rdram, win(Names1 + 4 * n), win(Own1[n]));
        gpr* const reg[3] = { &ctx->r5, &ctx->r6, &ctx->r7 };
        int used = 0;
        for (int p = 0; p < 4; p++) used |= 1 << (MEM_B(0, (gpr)(int32_t)win(0x800F32B0u + p * 0x30 + 4)) & 7);
        for (int k = 0; k < 2; k++) {
            open1[k] = false;
            named1[k] = 0;
            if (!mixed(k)) continue; // (names1 has written them)
            for (int i = 0; i < count; i++) {
                if ((int32_t)*reg[i] != k + 1) continue;
                int n = k + 1;
                if (named1[k] > 0) { // (another of the pair's: the place of a character who doesn't play)
                    for (n = 0; used >> n & 1;) n++;
                    used |= 1 << n;
                    *reg[i] = n;
                }
                name1_at[k][named1[k]++] = n;
            }
            if (named1[k] > 0) settle1(rdram, k);
        }
    }

    // MP1's effects are its own driver's: its voices are five blocks of 7 effects, a character each (0x443 a star got, 0x44A sad, 0x451 glad,
    // 0x458 the superstar, 0x45F the cry). Luigi's and Peach's become MP3's recordings of Waluigi and Daisy as they are
    // looked up, by records made in the memory the patches keep for it (engines/mp1/include/mpu_voices.h's way).
    constexpr uint32_t Bank = 0x1A56870u, Sounds = Bank + 0x74, VoiceArea = 0x802F0060u; // (where the records' address is)
    uint32_t rom32(uint32_t at) {
        const auto rom = recomp::get_rom();
        return at + 4 <= rom.size() ? (uint32_t)rom[at] << 24 | rom[at + 1] << 16 | rom[at + 2] << 8 | rom[at + 3] : 0;
    }
    uint32_t voice(uint8_t* rdram, int k, int block) { // its record: the envelope, the wave at 0x10, its book at 0x30, the sound at 0xE0
        static const uint16_t ids[2][5] = { { 0x108, 0x109, 0x12F, 0x10B, 0x10C }, { 0x10F, 0x110, 0x130, 0x112, 0x113 } };
        const uint32_t area = rd32(rdram, win(VoiceArea));
        if (area - K0 >= 0x20000000u || rom32(Bank) != 0x53424630) return 0;
        const uint32_t to = area + (k * 5 + block) * 0x100;
        const uint32_t s = Sounds + ids[k][block] * 16, env = Sounds + rom32(s), wave = Sounds + rom32(s + 8), book = Sounds + rom32(wave + 16);
        const uint32_t order = rom32(book), predictors = rom32(book + 4);
        if (order != 2 || predictors == 0 || predictors > 4) return 0;
        for (int i = 0; i < 16; i += 4) wr32(rdram, to + i, rom32(env + i));
        wr32(rdram, to + 0x10, Bank + rom32(Bank + 0x54) + rom32(wave));
        wr32(rdram, to + 0x14, rom32(wave + 4));
        wr32(rdram, to + 0x18, 0x00010000); // ADPCM, its places already the ROM's
        wr32(rdram, to + 0x1C, 0);
        wr32(rdram, to + 0x20, to + 0x30);
        for (uint32_t i = 0; i < 8 + order * predictors * 16; i += 4) wr32(rdram, to + 0x30 + i, rom32(book + i));
        return to;
    }
    uint32_t pitched(uint32_t bits) { // (MP1's voices are at 16000, MP3's at 12500)
        float pitch;
        memcpy(&pitch, &bits, 4);
        pitch *= 12500.0f / 16000.0f;
        memcpy(&bits, &pitch, 4);
        return bits;
    }
    // Effect `id` was looked up into `out`: the sound at 0, its pitch at 4. again: as its driver starts it, the pitch kept
    // with it (at `kept`) says whose it was.
    void voice1(uint8_t* rdram, uint32_t id, uint32_t out, uint32_t kept) {
        static const bool all = getenv("MPU_LOG_SOUNDS") != nullptr;
        if (all && !kept) fprintf(stderr, "[ultimate-vm] effect %X\n", id);
        if (id < 0x443 || id >= 0x443 + 35) return;
        const int k = (int)((id - 0x443) % 7) - 1, block = (int)(id - 0x443) / 7;
        if (k < 0 || k > 1 || (kept ? rd32(rdram, kept) != pitched(rd32(rdram, out + 4)) : !(mini ? speaks(k) : told(rdram, k)))) return;
        const uint32_t own = rd32(rdram, out), to = own - K0 < 0x20000000u ? voice(rdram, k, block) : 0;
        if (to == 0) return;
        wr32(rdram, to + 0xE0, to);
        wr32(rdram, to + 0xE4, rd32(rdram, own + 4));
        wr32(rdram, to + 0xE8, to + 0x10);
        wr32(rdram, to + 0xEC, rd32(rdram, own + 12));
        wr32(rdram, out, to + 0xE0);
        if (!kept) wr32(rdram, out + 4, pitched(rd32(rdram, out + 4)));
        if (all) fprintf(stderr, "[ultimate-vm] effect %X: %s's\n", id, k == 0 ? "waluigi" : "daisy");
    }
    Place places1[] = { { 0x80010CE4, -1, VOICE_17 }, { 0x80010F40, -1, VOICE_18 }, { 0x8000DECC, -1, VOICE_START },
        { 0x80075CCC, -1, NAMES }, { 0x80077838, -1, DRAWN }, { 0x80077FC4, -1, DRAWN }, { 0x8007A0FC, -1, DRAWN }, { 0x8007A978, -1, DRAWN },
        { 0x800FBC54, 0x26, BAND_FACE } }; // Mario Bandstand: the faces by the staves and the conductor's
    void put1(uint8_t* rdram, int overlay) {
        for (size_t n = 0; n < std::size(places1); n++) {
            Place& p = places1[n];
            if (p.overlay != overlay) continue;
            const uint32_t now = rd32(rdram, win(p.at));
            if (now >> 26 != 31) p.was = now;
            wr32(rdram, win(p.at), 31u << 26 | 0x100u | (uint32_t)n);
        }
    }
    void begin1(uint8_t* rdram) {
        put1(rdram, -1);
        names1(rdram, 0x800C0000u, 0x800E0000u);
    }
    uint32_t at_place1(uint8_t* rdram, recomp_context* ctx, uint32_t n) {
        const Place& p = places1[n % std::size(places1)];
        const uint32_t out = (uint32_t)ctx->r29 + 0x10;
        switch (p.what) {
            case VOICE_17: voice1(rdram, (uint32_t)ctx->r17 & 0xFFFF, out, 0); break;
            case VOICE_18: voice1(rdram, (uint32_t)ctx->r18 & 0xFFFF, out, 0); break;
            case NAMES: big_names1(rdram, ctx); break;
            case DRAWN: big_names1_drawn(rdram); break;
            case BAND_FACE: // (whose part it is, for each player: 0x800FD532)
                for (int q = 0; q < 4; q++) if (MEM_BU(q, (gpr)(int32_t)win(0x800FD532u)) == (uint8_t)ctx->r18) for_player(rdram, q);
                break;
            default: voice1(rdram, rd32(rdram, (uint32_t)ctx->r16 + 0x14) >> 16, out, (uint32_t)ctx->r16 + 4); break;
        }
        return p.was;
    }
}
