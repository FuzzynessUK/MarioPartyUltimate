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

// The Bonus Star helper's rows (patches/ultimate_items.c): each a picture of the game's own icons and small numbers, three to
// one of the game's dots. Whole numbers only: every copy of a match has the same ones in the game's memory.
namespace bonus_row {
    struct Art { int w = 0, h = 0; std::vector<uint8_t> px; }; // RGBA
    Art icon[3], digit[10];
    int digit_h = 1;
    Art cut(const Art& a, int x0, int y0, int x1, int y1) {
        Art o;
        o.w = std::max(1, x1 - x0); o.h = std::max(1, y1 - y0); o.px.assign(size_t(o.w) * o.h * 4, 0);
        for (int y = y0; y < y1; y++) std::copy_n(&a.px[(size_t(y) * a.w + x0) * 4], size_t(x1 - x0) * 4, &o.px[size_t(y - y0) * o.w * 4]);
        return o;
    }
    void bounds(const Art& a, int& x0, int& y0, int& x1, int& y1) {
        x0 = a.w; y0 = a.h; x1 = y1 = 0;
        for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) if (a.px[(size_t(y) * a.w + x) * 4 + 3]) {
            x0 = std::min(x0, x); x1 = std::max(x1, x + 1); y0 = std::min(y0, y); y1 = std::max(y1, y + 1);
        }
        if (x1 <= x0) { x0 = y0 = 0; x1 = y1 = 1; }
    }
    // Picture k of a sprite file in the game's memory.
    Art read(uint8_t* rdram, gpr f, int k) {
        Art a;
        const uint32_t pix = MEM_W(8, f), pal = MEM_W(12, f), bpp = MEM_BU(0x19, f), rec = 0x20 + k * 12, at = MEM_W(rec, f);
        a.w = MEM_HU(rec + 4, f); a.h = MEM_HU(rec + 6, f);
        (void)pix;
        if ((bpp != 4 && bpp != 8) || a.w <= 0 || a.h <= 0 || a.w > 128 || a.h > 128) return Art{ 1, 1, std::vector<uint8_t>(4, 0) };
        a.px.resize(size_t(a.w) * a.h * 4);
        const int stride = bpp == 4 ? (a.w + 1) / 2 : a.w;
        for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++) {
            const int b = MEM_BU(at + y * stride + (bpp == 4 ? x / 2 : x), f), v = bpp == 8 ? b : x & 1 ? b & 15 : b >> 4;
            const int c = MEM_BU(pal + v * 2, f) << 8 | MEM_BU(pal + v * 2 + 1, f); // (at odd places too)
            uint8_t* o = &a.px[(size_t(y) * a.w + x) * 4];
            o[0] = uint8_t((c >> 11) * 8); o[1] = uint8_t((c >> 6 & 31) * 8); o[2] = uint8_t((c >> 1 & 31) * 8); o[3] = c & 1 ? 255 : 0;
        }
        return a;
    }
    void corners_out(Art& a) { // (the "?" space's picture is a whole square, white around)
        const std::pair<int, int> from[4] = { { 0, 0 }, { a.w - 1, 0 }, { 0, a.h - 1 }, { a.w - 1, a.h - 1 } };
        for (const auto& c : from) {
            const uint8_t* s = &a.px[(size_t(c.second) * a.w + c.first) * 4];
            if (s[3] == 0) continue;
            const int r = s[0], g = s[1], b = s[2];
            std::vector<std::pair<int, int>> todo{ c };
            while (!todo.empty()) {
                const auto [x, y] = todo.back();
                todo.pop_back();
                if (x < 0 || y < 0 || x >= a.w || y >= a.h) continue;
                uint8_t* p = &a.px[(size_t(y) * a.w + x) * 4];
                if (p[3] == 0 || std::abs(p[0] - r) + std::abs(p[1] - g) + std::abs(p[2] - b) > 60) continue;
                p[3] = 0;
                todo.insert(todo.end(), { { x + 1, y }, { x - 1, y }, { x, y + 1 }, { x, y - 1 } });
            }
        }
    }
    // The art at a place, made that size: 4 x 4 looks a dot, each between the four dots around.
    void put(std::vector<uint8_t>& to, int W, int H, const Art& a, int x0, int y0, int w, int h, bool gold) {
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            if (x0 + x < 0 || x0 + x >= W || y0 + y < 0 || y0 + y >= H) continue;
            int64_t sum[4] = {};
            for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
                const int u = ((x * 8 + i * 2 + 1) * a.w * 32) / w - 128, v = ((y * 8 + j * 2 + 1) * a.h * 32) / h - 128;
                const int iu = u >> 8, iv = v >> 8, fu = u & 255, fv = v & 255;
                for (int k = 0; k < 4; k++) {
                    const int px = iu + (k & 1), py = iv + (k >> 1);
                    if (px < 0 || py < 0 || px >= a.w || py >= a.h) continue;
                    const uint8_t* p = &a.px[(size_t(py) * a.w + px) * 4];
                    if (p[3] == 0) continue;
                    const int part = (k & 1 ? fu : 256 - fu) * (k >> 1 ? fv : 256 - fv);
                    for (int c = 0; c < 3; c++) sum[c] += int64_t(part) * p[c];
                    sum[3] += part;
                }
            }
            if (sum[3] == 0) continue;
            int rgb[3] = { int(sum[0] / sum[3]), int(sum[1] / sum[3]), int(sum[2] / sum[3]) };
            if (gold) { rgb[1] = rgb[1] * 215 / 255; rgb[2] = rgb[2] * 40 / 255; }
            const int al = int(sum[3] * 255 / (16 * 65536));
            uint8_t* o = &to[(size_t(y0 + y) * W + x0 + x) * 4];
            const int had = o[3] * (255 - al) / 255, all = al + had;
            if (all == 0) continue;
            for (int c = 0; c < 3; c++) o[c] = uint8_t((rgb[c] * al + o[c] * had) / all);
            o[3] = uint8_t(all);
        }
    }
    std::vector<uint8_t> picture(int key) {
        const bool slim = key >> 30 & 1;
        const int W = slim ? 240 : 288, H = slim ? 26 : 36, left = slim ? 0 : 6, I = slim ? 21 : 30, N = slim ? 16 : 22;
        const int value[3] = { key >> 20 & 127, key >> 10 & 1023, key & 1023 };
        const int slot[3] = { slim ? 62 : 74, slim ? 81 : 95, slim ? 89 : 105 };
        std::vector<uint8_t> px(size_t(W) * H * 4);
        for (int y = 0; y < H; y++) for (int x = left; x < W; x++) {
            const bool edge = x < left + 2 || x >= W - 2 || y < 2 || y >= H - 2;
            const uint8_t c[4] = { uint8_t(edge ? 255 : 20), uint8_t(edge ? 255 : 20), uint8_t(edge ? 255 : 40), uint8_t(edge ? 255 : 175) };
            std::copy_n(c, 4, &px[(size_t(y) * W + x) * 4]);
        }
        int at = left + 4;
        for (int k = 0; k < 3; k++) {
            const std::string n = std::to_string(value[k]);
            const int iw = std::min(icon[k].w * I / icon[k].h, I * 4 / 3), count = int(n.size());
            int dw = digit[0].w * N / digit_h, step = dw * 9 / 10; // (they stand close)
            const int room = slot[k] - iw - 6;
            if (step * (count - 1) + dw > room) { step = room / count; dw = step * 10 / 9; }
            const int w = iw + 4 + step * (count - 1) + dw;
            int x = at + (slot[k] - w) / 2;
            put(px, W, H, icon[k], x, (H - I) / 2, iw, I, false);
            x += iw + 4;
            for (const char c : n) { put(px, W, H, digit[c - '0'], x, (H - N) / 2, dw, N, key >> (27 + k) & 1); x += step; }
            at += slot[k];
        }
        std::vector<uint8_t> out(0x2C + px.size());
        const auto word = [&](size_t to, uint32_t v) { for (int k = 0; k < 4; k++) out[to + k] = uint8_t(v >> (24 - k * 8)); };
        word(0, 0x20); word(4, 0x2C); word(8, 0x2C); word(0xC, uint32_t(out.size()));
        word(0x10, 0x10000); word(0x14, W << 16 | H); word(0x18, 0x200000);
        word(0x20, 0x2C); word(0x24, W << 16 | H); word(0x28, W / 2 << 16 | H / 2);
        std::copy(px.begin(), px.end(), out.begin() + 0x2C);
        return out;
    }
}
// void mpu_bonus_art(s32 which, void* file): the sprite file of an icon (0 to 2) or the small numbers (3), kept as pictures.
extern "C" void mpu_bonus_art(uint8_t* rdram, recomp_context* ctx) {
    using namespace bonus_row;
    const int which = (int32_t)ctx->r4 & 3;
    const gpr file = (gpr)(int32_t)ctx->r5;
    int x0, y0, x1, y1;
    if (which < 3) {
        Art a = read(rdram, file, 0);
        if (which == 0) corners_out(a);
        bounds(a, x0, y0, x1, y1);
        icon[which] = cut(a, x0, y0, x1, y1);
        return;
    }
    Art a[10];
    int left = 99, right = 0, top = 99, bottom = 0;
    for (int k = 0; k < 10; k++) {
        a[k] = read(rdram, file, k);
        bounds(a[k], x0, y0, x1, y1);
        left = std::min(left, x0); right = std::max(right, x1); top = std::min(top, y0); bottom = std::max(bottom, y1);
    }
    for (int k = 0; k < 10; k++) digit[k] = cut(a[k], std::min(left, a[k].w - 1), std::min(top, a[k].h - 1), std::min(right, a[k].w), std::min(bottom, a[k].h));
    digit_h = std::max(1, bottom - top);
}
// s32 mpu_bonus_picture(s32 key, u8* out): a row's sprite file; its size (out 0: only that).
extern "C" void mpu_bonus_picture(uint8_t* rdram, recomp_context* ctx) {
    static const bool big = [] { const char* e = std::getenv("MPU_LAB_BONUS"); return e != nullptr && std::atoi(e) == 3; }(); // tests: long numbers
    const std::vector<uint8_t> file = bonus_row::picture(big ? ((int32_t)ctx->r4 & 0x78000000) | 23 << 20 | 187 << 10 | 145 : (int32_t)ctx->r4);
    const gpr out = (gpr)(int32_t)ctx->r5;
    if ((int32_t)ctx->r5 != 0) for (size_t i = 0; i < file.size(); i++) MEM_B(i, out) = (int8_t)file[i];
    ctx->r2 = (int32_t)file.size();
}
