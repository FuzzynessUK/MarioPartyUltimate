// The menu's music, shuffled (Options, Menu Music): the songs left in play one after another in a random order, each once
// before any comes again. Nearly all of them go round for ever, so how long one lasts is read from its own file: once
// through, and round again while that is less than a minute.
namespace shuffle {
    std::vector<int> bag;         // still to come
    int timed = -1;               // the song being timed, since when, how long it lasts (ms)
    std::chrono::steady_clock::time_point since, asked;
    int64_t lasts = 0;

    bool there(int id) { // its game's ROM is
        return id > 0 && (id < 131 || !mpu_rom_path(id < 229 ? 2 : 1).empty());
    }
    int count() {
        int n = 0;
        for (const SongList& l : song_lists()) for (const Song& s : l.songs) n += there(s.id) && !out.contains(s.id);
        return n;
    }
    int next(int now) {
        static std::mt19937 dice{ std::random_device{}() };
        std::erase_if(bag, [](int id) { return !there(id) || out.contains(id); });
        if (bag.empty()) {
            std::set<int> all;
            for (const SongList& l : song_lists()) for (const Song& s : l.songs) if (there(s.id) && !out.contains(s.id)) all.insert(s.id);
            bag.assign(all.begin(), all.end());
            std::shuffle(bag.begin(), bag.end(), dice);
            if (bag.size() > 1 && bag.back() == now) std::swap(bag.front(), bag.back()); // (not the same one twice)
        }
        if (bag.empty()) return now;
        const int id = bag.back();
        bag.pop_back();
        return id;
    }

    // As the game starts: any of the songs in the shuffle, but not the one it was left on.
    void begin() {
        if (!on) return;
        if (count() > 0) menu_song = next(menu_song);
        else quiet = true;
    }

    // A song's file (the library's compressed MIDI): sixteen tracks' places and the ticks of a beat, then for each track how
    // long to wait and what comes; 0xFE goes back over bytes there have been.
    int64_t length_ms(std::span<const uint8_t> f, bool shortest = true) {
        const auto w = [&f](size_t at) { return uint32_t(f[at]) << 24 | f[at + 1] << 16 | f[at + 2] << 8 | f[at + 3]; };
        if (f.size() < 72) return 0;
        const uint32_t beat = w(64);
        if (beat == 0 || beat > 0x4000) return 0;
        std::map<uint64_t, uint32_t> tempi; // from which tick, how many microseconds a beat has
        uint64_t end = 0, from = 0, to = 0;  // the last tick; the longest round there is
        for (int k = 0; k < 16; k++) {
            const uint32_t at = w(size_t(k) * 4);
            if (at < 68 || at >= f.size()) continue;
            size_t p = at, back = 0;
            int left = 0;
            bool bad = false;
            const auto raw = [&]() -> uint8_t { if (p >= f.size()) { bad = true; return 0; } return f[p++]; };
            const auto byte = [&]() -> uint8_t {
                if (left > 0) { left--; return back < f.size() ? f[back++] : 0; }
                const uint8_t v = raw();
                if (v != 0xFE) return v;
                const uint8_t a = raw();
                if (a == 0xFE) return v;
                const uint8_t b = raw(), n = raw();
                const size_t far_back = size_t(a) << 8 | b;
                if (far_back + 4 > p || n == 0) { bad = true; return 0; }
                back = p - 4 - far_back;
                left = n - 1;
                return f[back++];
            };
            const auto number = [&]() { uint32_t v = 0; uint8_t b; do { b = byte(); v = v << 7 | (b & 0x7F); } while ((b & 0x80) && !bad); return v; };
            uint64_t tick = 0;
            uint8_t status = 0;
            std::map<size_t, uint64_t> places; // where the track stood at which tick (its rounds go back to one)
            std::map<size_t, int> rounds;      // rounds with an end, how many are still to go
            for (int events = 0; events < 200000 && !bad; events++) {
                if (left == 0) places.emplace(p, tick);
                tick += number();
                uint8_t a = byte();
                if (a == 0xFF) {
                    a = byte();
                    if (a == 0x51) { uint32_t t = byte() << 16; t |= byte() << 8; t |= byte(); if (t != 0) tempi[tick] = t; continue; }
                    if (a == 0x2E) { byte(); byte(); continue; } // a round begins
                    if (a == 0x2D) {                             // and ends: so many times, 0xFF for ever; back by so many bytes
                        const size_t here = p;
                        const uint8_t times = raw();
                        raw();
                        uint32_t by = uint32_t(raw()) << 24; by |= raw() << 16; by |= raw() << 8; by |= raw();
                        if (bad || by > p) break;
                        const size_t start = p - by;
                        if (times == 0xFF || times == 0) {
                            if (times == 0) continue;
                            const auto was = places.lower_bound(start);
                            if (was != places.end() && tick - was->second > to - from) from = was->second, to = tick;
                            break;
                        }
                        auto [it, first] = rounds.emplace(here, times);
                        if (it->second-- > 0) p = start; else rounds.erase(it);
                        continue;
                    }
                    break; // the track's end
                }
                if (a & 0x80) status = a, a = byte();
                const int kind = status & 0xF0;
                if (kind == 0xC0 || kind == 0xD0) continue;
                byte();
                if (kind == 0x90) number(); // (how long the note is)
            }
            end = std::max(end, tick);
        }
        const auto when = [&](uint64_t tick) { // in ms
            double us = 0, tempo = 500000;
            uint64_t at = 0;
            for (const auto& [t, v] : tempi) {
                if (t >= tick) break;
                us += double(t - at) * tempo / beat;
                at = t;
                tempo = v;
            }
            return int64_t((us + double(tick - at) * tempo / beat) / 1000);
        };
        int64_t ms = when(end);
        const int64_t round = to > from ? when(to) - when(from) : 0;
        while (shortest && round > 500 && ms < 60000) ms += round;
        return ms;
    }

    // The song `id` is playing (ended: it has come to its end by itself), its file `size` bytes at `rom`. Whether it is
    // to fade out now: the next one is chosen then.
    bool over(int id, uint32_t rom, uint32_t size, bool ended) {
        const auto now = std::chrono::steady_clock::now();
        if (timed != id || now - asked > std::chrono::seconds(2)) { // (begun, or begun again after a minigame)
            timed = id;
            since = now;
            const std::span<const uint8_t> all = recomp::get_rom();
            lasts = size > 0 && uint64_t(rom) + size <= all.size() ? length_ms(all.subspan(rom, size)) : 0;
            static const char* const lab = std::getenv("MPU_LAB_SHUFFLE"); // tests: no song longer than so many ms
            fprintf(stderr, "[ultimate-ui] shuffle: song %d, %lld ms\n", id, (long long)lasts);
            if (lab) lasts = std::min<int64_t>(lasts, std::atoi(lab));
        }
        asked = now;
        if (count() < 2) return false; // (one alone goes on as without the shuffle)
        const int64_t played = std::chrono::duration_cast<std::chrono::milliseconds>(now - since).count();
        if (ended ? played < 1000 : lasts > 0 ? played < lasts : played < 180000) return false;
        menu_song = next(id);
        timed = -1;
        return true;
    }
}
