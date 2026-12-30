// Whose voices Mario, Luigi, Peach and Wario have (the Sound settings, each player's own): the ones each minigame and board came
// with, Mario Party 1's and 2's (the same recordings in both), or Mario Party 3's. The other set's clips are made from the
// player's own ROMs as the game starts, at the rate of the one each stands for and coded by its book, and put after the ROMs:
// for everybody, whatever they chose, as the ROMs have to be the same in a match. The choice is made where the sound's thread
// starts a wave (us.toml, func_8006B268_main), in memory no match compares: two players may well hear different ones.
// Waluigi's and Daisy's voices are waves of their own and not in here.
#include <future>
namespace voices {
    enum Say { Got, Lost, Glad, Super, Hurt, Says };
    // (by character: Mario, Luigi, Peach, Wario)
    constexpr uint16_t New[4][Says] = { { 0xE4, 0xE5, 0xE6, 0xE7, 0xE8 }, { 0xEB, 0xEC, 0xED, 0xEE, 0xEF }, { 0xF2, 0xF3, 0xF4, 0xF5, 0xF6 }, { 0x101, 0x102, 0x103, 0x104, 0x105 } };
    constexpr uint16_t Old[4][Says] = { { 0x5F, 0x60, 0x61, 0x62, 0x63 }, { 0x64, 0x65, 0x64, 0x66, 0x67 }, { 0x6A, 0x69, 0x68, 0x6A, 0x6B }, { 0x73, 0x74, 0x73, 0x75, 0x76 } };
    struct Slot { uint8_t bank; uint16_t wave; uint8_t who, say; }; // bank 0 MP3's, 1 MP2's, 2 and 3 MP1's two
    constexpr Slot Slots[] = {
        { 0, 0xE4, 0, Got }, { 0, 0xE5, 0, Lost }, { 0, 0xE6, 0, Glad }, { 0, 0xE7, 0, Super }, { 0, 0xE8, 0, Hurt }, { 0, 0xE9, 0, Super }, { 0, 0xEA, 0, Hurt },
        { 0, 0xEB, 1, Got }, { 0, 0xEC, 1, Lost }, { 0, 0xED, 1, Glad }, { 0, 0xEE, 1, Super }, { 0, 0xEF, 1, Hurt }, { 0, 0xF0, 1, Super }, { 0, 0xF1, 1, Hurt },
        { 0, 0xF2, 2, Got }, { 0, 0xF3, 2, Lost }, { 0, 0xF4, 2, Glad }, { 0, 0xF5, 2, Super }, { 0, 0xF6, 2, Hurt }, { 0, 0xF7, 2, Super }, { 0, 0xF8, 2, Hurt },
        { 0, 0x101, 3, Got }, { 0, 0x102, 3, Lost }, { 0, 0x103, 3, Glad }, { 0, 0x104, 3, Super }, { 0, 0x105, 3, Hurt }, { 0, 0x106, 3, Super }, { 0, 0x107, 3, Hurt },
        { 0, 0x125, 0, Glad }, { 0, 0x126, 1, Glad }, { 0, 0x127, 2, Glad }, { 0, 0x128, 3, Glad },
        { 0, 0x12B, 0, Glad }, { 0, 0x12C, 1, Glad }, { 0, 0x12D, 2, Glad }, { 0, 0x12E, 3, Glad },
        { 1, 0x5F, 0, Got }, { 1, 0x60, 0, Lost }, { 1, 0x61, 0, Glad }, { 1, 0x62, 0, Super }, { 1, 0x63, 0, Hurt }, { 1, 0x77, 0, Got },
        { 1, 0x64, 1, Got }, { 1, 0x65, 1, Lost }, { 1, 0x66, 1, Super }, { 1, 0x67, 1, Hurt }, { 1, 0x78, 1, Got },
        { 1, 0x68, 2, Glad }, { 1, 0x69, 2, Lost }, { 1, 0x6A, 2, Got }, { 1, 0x6B, 2, Hurt }, { 1, 0x79, 2, Glad },
        { 1, 0x73, 3, Got }, { 1, 0x74, 3, Lost }, { 1, 0x75, 3, Super }, { 1, 0x76, 3, Hurt }, { 1, 0x7B, 3, Got },
        { 2, 0x16F, 0, Got }, { 2, 0x170, 0, Lost }, { 2, 0x171, 0, Glad }, { 2, 0x172, 0, Super }, { 2, 0x173, 0, Hurt }, { 2, 0x190, 0, Got },
        { 2, 0x174, 1, Got }, { 2, 0x175, 1, Lost }, { 2, 0x176, 1, Glad }, { 2, 0x177, 1, Super }, { 2, 0x178, 1, Hurt }, { 2, 0x191, 1, Got },
        { 2, 0x179, 2, Glad }, { 2, 0x17A, 2, Lost }, { 2, 0x17B, 2, Got }, { 2, 0x17C, 2, Hurt }, { 2, 0x192, 2, Glad },
        { 2, 0x184, 3, Got }, { 2, 0x185, 3, Lost }, { 2, 0x186, 3, Super }, { 2, 0x187, 3, Hurt }, { 2, 0x194, 3, Got },
        { 3, 0x27, 0, Got }, { 3, 0x2D, 0, Lost }, { 3, 0x35, 0, Super }, { 3, 0x28, 1, Got }, { 3, 0x2E, 1, Lost }, { 3, 0x36, 1, Super },
        { 3, 0x29, 2, Glad }, { 3, 0x2F, 2, Lost }, { 3, 0x37, 2, Super }, { 3, 0x2B, 3, Got }, { 3, 0x31, 3, Lost }, { 3, 0x3A, 3, Super },
    };
    struct Clip { uint32_t at = 0, size = 0; uint8_t who = 0, set = 0; int record = 0; };
    static std::map<uint32_t, Clip> clips; // by where the wave it stands for begins in the ROM (made once, before the game runs)
    std::atomic<int> chosen[4]{};          // 0 each game's own, 1 Mario Party 1's and 2's, 2 Mario Party 3's
    static std::atomic<uint32_t> memory{ 0 };

    struct Wave { uint32_t at = 0, size = 0, rate = 0; std::vector<int16_t> book; };
    static uint32_t word(const std::vector<uint8_t>& r, size_t at) { return at + 4 <= r.size() ? (uint32_t)(r[at] << 24 | r[at + 1] << 16 | r[at + 2] << 8 | r[at + 3]) : 0u; }
    static Wave wave_of(const std::vector<uint8_t>& r, int bank, uint32_t n) {
        const uint32_t b = bank == 0 ? 0x1A56870u : bank == 1 ? (uint32_t)Mp2Offset + 0x190A090u : (uint32_t)Mp1Offset + (bank == 2 ? 0x1832AE0u : 0x1BB8460u);
        const uint32_t head = b + 4 + (word(r, b) & 0xFFFF) * 8 + 4; // (Mario Party's)
        const uint32_t table = bank == 0 ? b + 0x74 : bank == 1 ? b + word(r, b + 0x48) : b + word(r, head + 4);
        const uint32_t samples = b + (bank < 2 ? word(r, b + 0x54) : word(r, head + 12));
        const uint32_t w = table + word(r, table + n * 16 + 8), book = table + word(r, w + 16), predictors = word(r, book + 4);
        Wave o;
        if (word(r, book) != 2 || predictors == 0 || predictors > 4 || word(r, w + 4) > 0x20000 || (size_t)samples + word(r, w) + word(r, w + 4) > r.size()) return o;
        o.at = samples + word(r, w);
        o.size = word(r, w + 4) / 9 * 9;
        o.rate = word(r, table + n * 16 + 4);
        if (o.rate < 4000 || o.rate > 32000) o.rate = 16000; // (Mario Party's have none told)
        for (uint32_t i = 0; i < 16 * predictors; i++) o.book.push_back((int16_t)(word(r, book + 8 + 2 * i) >> 16));
        return o;
    }
    // Where somebody last speaks (a fiftieth of a second at a time, a sixteenth as loud as the loudest).
    static size_t spoken(const std::vector<int16_t>& v, uint32_t rate) {
        const size_t n = rate / 50;
        std::vector<int64_t> e;
        for (size_t i = 0; i + n <= v.size(); i += n) {
            int64_t sum = 0;
            for (size_t k = 0; k < n; k++) sum += (int64_t)v[i + k] * v[i + k];
            e.push_back(sum);
        }
        const int64_t most = e.empty() ? 0 : *std::max_element(e.begin(), e.end());
        size_t end = 0;
        for (size_t i = 0; i < e.size(); i++) if (e[i] > most / 256) end = (i + 1) * n;
        return end;
    }
    // The same said faster, by num / den, as high as before: pieces of it laid over each other where they fit best. Whole
    // numbers only: it has to come out the same on every computer.
    static std::vector<int16_t> faster(const std::vector<int16_t>& in, uint32_t rate, size_t num, size_t den) {
        const size_t hop = rate / 64, look = rate / 100; // (a piece is two hops)
        std::vector<int16_t> out(in.begin(), in.begin() + std::min(hop, in.size()));
        size_t at = 0; // (where the piece before was taken)
        for (size_t n = 1;; n++) {
            const size_t want = n * hop * num / den, next = at + hop; // (next: what would go on from it)
            if (want + look + 2 * hop > in.size() || next + hop > in.size()) break;
            size_t best = want;
            int64_t most = INT64_MIN;
            for (size_t c = want > look ? want - look : 0; c <= want + look; c++) {
                int64_t sum = 0, own = 1;
                for (size_t k = 0; k < hop; k += 2) sum += (int64_t)in[next + k] * in[c + k], own += (int64_t)in[c + k] * in[c + k];
                const int64_t score = sum / 64 * 1024 / (int64_t)(std::sqrt((double)own) + 1);
                if (score > most) most = score, best = c;
            }
            for (size_t k = 0; k < hop; k++) out.push_back((int16_t)(((int64_t)in[next + k] * (int64_t)(hop - k) + (int64_t)in[best + k] * (int64_t)k) / (int64_t)hop));
            at = best;
        }
        for (size_t k = at + hop; k < in.size(); k++) out.push_back(in[k]);
        return out;
    }
    static std::vector<uint8_t> made(const std::vector<uint8_t>& rom, const Wave& slot, const Wave& from) {
        const std::vector<int16_t> was = mpu_pcm::decoded(&rom[slot.at], slot.size, slot.book), in = mpu_pcm::decoded(&rom[from.at], from.size, from.book);
        auto loud = [](const std::vector<int16_t>& v) { // (where somebody speaks)
            int64_t sum = 0, n = 0;
            for (int s : v) if (s > 400 || s < -400) sum += (int64_t)s * s, n++;
            return n > 0 ? std::sqrt((double)sum / (double)n) : 1.0;
        };
        int most = 1;
        for (int s : in) most = std::max(most, std::abs(s));
        const double by = std::min(std::clamp(loud(was) / loud(in), 0.4, 2.5), 32000.0 / most);
        std::vector<int16_t> out;
        for (uint64_t i = 0;; i++) {
            const uint64_t pos = i * from.rate * 256 / slot.rate, k = pos >> 8;
            if (k + 1 >= in.size()) break;
            const double fade = std::min(1.0, (double)(in.size() - k) / 200);
            // (made slower, what lies between two is their middle: enough against the whistle of plain steps)
            double v = (in[k] * (double)(256 - (pos & 255)) + in[k + 1] * (double)(pos & 255)) / 256;
            if (from.rate > slot.rate && k > 0) v = v / 2 + (in[k - 1] + in[k + 1]) / 4.0;
            out.push_back((int16_t)std::clamp(v * by * fade, -32768.0, 32767.0));
        }
        // The game holds a voice for as long as its own clip takes and a little more, and that has to stay as it is (a match):
        // a longer one is said faster, by a third at most, and what is still too long fades out.
        const size_t room = spoken(was, slot.rate) + slot.rate / 4;
        if (const size_t end = spoken(out, slot.rate); end > room) {
            out.resize(end);
            out = faster(out, slot.rate, std::min(end * 100 / room + 1, (size_t)135), 100);
            const size_t tail = slot.rate / 5;
            if (out.size() > room) {
                out.resize(room);
                for (size_t k = 0; k < tail && k < room; k++) out[room - 1 - k] = (int16_t)((int64_t)out[room - 1 - k] * (int64_t)k / (int64_t)tail);
            }
        }
        return mpu_pcm::coded(out, slot.book, (int)slot.book.size() / 16);
    }
    void make(std::vector<uint8_t>& rom, bool one, bool two) {
        if (!two) return; // (their voices are taken from Mario Party 2's)
        struct Job { uint32_t for_wave; Clip clip; std::future<std::vector<uint8_t>> data; };
        std::vector<Job> jobs;
        for (const Slot& s : Slots) {
            if (s.bank >= 2 && !one) continue;
            const Wave slot = wave_of(rom, s.bank, s.wave), from = s.bank == 0 ? wave_of(rom, 1, Old[s.who][s.say]) : wave_of(rom, 0, New[s.who][s.say]);
            if (slot.book.empty() || from.book.empty() || std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) { return j.for_wave == slot.at; })) continue;
            jobs.push_back({ slot.at, { 0, 0, s.who, (uint8_t)(s.bank == 0 ? 1 : 2), 0 }, std::async(std::launch::async, [&rom, slot, from]() { return made(rom, slot, from); }) });
        }
        const auto began = std::chrono::steady_clock::now();
        std::vector<std::vector<uint8_t>> data;
        for (Job& j : jobs) data.push_back(j.data.get()); // (all read the ROMs before anything is added to them)
        for (size_t i = 0; i < jobs.size(); i++) {
            rom.resize((rom.size() + 15) & ~(size_t)15, 0);
            Clip c = jobs[i].clip;
            c.at = (uint32_t)rom.size();
            c.size = (uint32_t)data[i].size();
            c.record = (int)i;
            rom.insert(rom.end(), data[i].begin(), data[i].end());
            rom.resize(rom.size() + 0x400, 0); // (the driver reads a little past)
            clips[jobs[i].for_wave] = c;
            if (std::getenv("MPU_LOG_VOICES")) fprintf(stderr, "[ultimate] clip %08X %08X %X %d\n", jobs[i].for_wave, c.at, c.size, (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count());
        }
        rom.resize((rom.size() + 0x1FFF) & ~(size_t)0xFFF, 0);
    }
}
int mpu_voice_setting(int who); // config.cpp
// mpu_voice_memory(to, bytes): each frame, from patches/frame_facts.c: where the records of the waves may go.
extern "C" void mpu_voice_memory(uint8_t* rdram, recomp_context* ctx) {
    static const char* const lab = std::getenv("MPU_LAB_VOICES"); // tests: the same for all four
    for (int k = 0; k < 4; k++) voices::chosen[k] = lab != nullptr ? atoi(lab) : mpu_voice_setting(k);
    if ((uint32_t)ctx->r5 >= voices::clips.size() * 24) voices::memory = (uint32_t)ctx->r4;
}
// The sound's thread is given a wave, a record of { where, bytes, kind, loop, book }: the one it is to play.
extern "C" uint32_t mpu_voice_wave(uint8_t* rdram, uint32_t record) {
    const uint32_t to = voices::memory;
    if (to == 0 || record - 0x80000000u >= 0x20000000u) return record;
    const auto it = voices::clips.find((uint32_t)MEM_W(0, (gpr)(int32_t)record));
    static const bool log = std::getenv("MPU_LOG_VOICES") != nullptr; // tests
    if (it == voices::clips.end()) return record;
    const voices::Clip& c = it->second;
    if (log) fprintf(stderr, "[ultimate] voice of %d: %s, chosen %d\n", c.who, c.set == 1 ? "MP3's" : "MP1's or MP2's", voices::chosen[c.who].load());
    if (voices::chosen[c.who] != c.set) return record;
    const uint32_t mine = to + c.record * 24;
    const gpr m = (gpr)(int32_t)mine;
    MEM_W(0, m) = (int32_t)c.at;
    MEM_W(4, m) = (int32_t)c.size;
    MEM_W(8, m) = 0;
    MEM_W(12, m) = 0;
    MEM_W(16, m) = MEM_W(16, (gpr)(int32_t)record);
    return mine;
}
