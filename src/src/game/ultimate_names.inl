// The players' names on the boards' panels (part of ultimate_ui.cpp): a match's own, as its room has them, drawn as
// sprites for patches/ultimate_items.c. Every copy of a match draws the same ones: they are of the game's memory.
#include "ultimate_name_font.h"
namespace board_names {
    std::string name_of(int pad) {
        static const char* const test = std::getenv("MPU_LAB_NAMES"); // tests: four names, with commas
        if (test != nullptr) {
            std::string all = test;
            for (int k = 0; k < pad; k++) all.erase(0, std::min(all.size(), all.find(',') == std::string::npos ? all.size() : all.find(',') + 1));
            return all.substr(0, all.find(',')).substr(0, 12);
        }
        const auto& t = mpu_online_given();
        return mpu_online() && t.size() == kOnlineWords && !mpu_online_computer(pad) ? tour::name_in(t, mpu_online_port(pad)) : std::string();
    }
    constexpr int kMost = 304; // (four to one of the game's own dots; a longer name is drawn narrower)
    std::vector<uint8_t> picture(const std::string& name) {
        std::vector<std::pair<int, int>> letters; // which, where
        int step = 0;
        for (const char c : name) {
            const char* at = c ? std::strchr(kNameLetters, c) : nullptr;
            if (at == nullptr) continue;
            letters.push_back({ int(at - kNameLetters), (step + 8) / 16 });
            step += kNameAt[letters.back().first].step;
        }
        if (letters.empty()) return {};
        const int full = step / 16 + 2 + 2 * kNamePad, W = std::min(kMost, (full + 7) / 8 * 8), H = kNameH;
        std::vector<int> fill(size_t(full) * H), dark(size_t(full) * H);
        for (const auto& [l, x0] : letters) {
            const NameLetter& n = kNameAt[l];
            for (int y = 0; y < H; y++) for (int x = 0; x < n.w && x0 + x < full; x++) {
                int &f = fill[size_t(y) * full + x0 + x], &d = dark[size_t(y) * full + x0 + x];
                f = std::max<int>(f, kNameFill[n.at + y * n.w + x]);
                d = std::max<int>(d, kNameDark[n.at + y * n.w + x]);
            }
        }
        std::vector<uint8_t> out(0x2C + size_t(W) * H * 4);
        const auto put = [&](size_t at, uint32_t v) { for (int k = 0; k < 4; k++) out[at + k] = uint8_t(v >> (24 - k * 8)); };
        put(0, 0x20); put(4, 0x2C); put(8, 0x2C); put(0xC, uint32_t(out.size()));
        put(0x10, 0x10000); put(0x14, W << 16 | H); put(0x18, 0x200000);
        put(0x20, 0x2C); put(0x24, W << 16 | H); put(0x28, W / 2 << 16 | H / 2);
        const int by = std::max(256, full * 256 / W), left = (W * 256 - full * 256 * 256 / by) / 512; // (in the middle)
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            const int at = (x - left) * by;
            if (at < 0 || (at >> 8) >= full) continue;
            const int i = at >> 8, part = at & 255, n = std::min(i + 1, full - 1);
            const int f = (fill[size_t(y) * full + i] * (256 - part) + fill[size_t(y) * full + n] * part) >> 8;
            const int d = (dark[size_t(y) * full + i] * (256 - part) + dark[size_t(y) * full + n] * part) >> 8;
            uint8_t* o = &out[0x2C + (size_t(y) * W + x) * 4];
            const int c = d > 0 ? std::min(255, 255 * f / d) : 0;
            o[0] = uint8_t(20 + 235 * c / 255); o[1] = uint8_t(24 + 231 * c / 255); o[2] = uint8_t(48 + 207 * c / 255); o[3] = uint8_t(d);
        }
        return out;
    }
}
// s32 mpu_name_key(s32 pad): whose name the game's controller has now, -1 nobody's (a computer's, or no match).
extern "C" void mpu_name_key(uint8_t* rdram, recomp_context* ctx) {
    const int pad = (int32_t)ctx->r4 & 3;
    ctx->r2 = board_names::name_of(pad).empty() ? -1 : mpu_online_port(pad);
}
// s32 mpu_name_picture(s32 pad, u8* out): the name's sprite file; its size (out 0: only that).
extern "C" void mpu_name_picture(uint8_t* rdram, recomp_context* ctx) {
    const std::vector<uint8_t> file = board_names::picture(board_names::name_of((int32_t)ctx->r4 & 3));
    const gpr out = (gpr)(int32_t)ctx->r5;
    if ((int32_t)ctx->r5 != 0) for (size_t i = 0; i < file.size(); i++) MEM_B(i, out) = (int8_t)file[i];
    ctx->r2 = (int32_t)file.size();
}
