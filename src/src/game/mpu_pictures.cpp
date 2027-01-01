// The pictures MP3's party setup pages draw (patches/mpu_setup_box.c, mpu_option_page.c): the box's nine pieces, made
// from MP3's own caption (its file 0x87), a tab, the L and R badges, one plain colour, and the selector's arrows, each
// as an MP3 sprite file that func_80055810_main makes a picture of.
//
// From Mario Party Trinity's src/logos.cpp and src/mainfs.h (GPL-3.0, github.com/n64hub/mario-party-trinity-recomp), by
// its authors: tab_box, page_tab's badge, toggle_arrow, toggle_box, the strokes' letters L and R, paint and sprite_file,
// with std::hypot in place of its engine's same_math (nothing here is part of an online match's state).

#include "recomp.h"
#include "librecomp/helpers.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace {
    struct Image {
        int w = 0, h = 0;
        std::vector<uint8_t> rgba; // straight alpha, rows from the top
        bool empty() const { return w <= 0 || h <= 0; }
    };

    struct Box { int x0 = 0, y0 = 0, x1 = 1 << 30, y1 = 1 << 30; };

    // colour painted where outside(x, y), the distance past the shape's edge, is 0 or less, half a pixel antialiased.
    void paint(Image& image, const std::function<float(float, float)>& outside, const uint8_t colour[4], Box box = {}) {
        for (int y = std::max(box.y0, 0); y < std::min(box.y1, image.h); y++) {
            for (int x = std::max(box.x0, 0); x < std::min(box.x1, image.w); x++) {
                const float cover = std::clamp(0.5f - outside(x + 0.5f, y + 0.5f), 0.0f, 1.0f);
                if (cover <= 0) continue;
                uint8_t* p = &image.rgba[((size_t)y * image.w + x) * 4];
                const float a = cover * colour[3] / 255.0f, under = p[3] / 255.0f * (1 - a), out = a + under;
                for (int c = 0; c < 3; c++) p[c] = (uint8_t)std::lround((colour[c] * a + p[c] * under) / out);
                p[3] = (uint8_t)std::lround(out * 255);
            }
        }
    }

    float box_outside(float x, float y, float cx, float cy, float hw, float hh, float r) {
        const float qx = std::abs(x - cx) - hw + r, qy = std::abs(y - cy) - hh + r;
        return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
    }

    // A rounded box w x h game pixels (detail times as fine) of fill, inside a border `line` wide.
    Image tab_box(float w, float h, float r, float line, const uint8_t fill[4], const uint8_t border[4], int detail) {
        const float d = (float)detail;
        int iw = (int)std::lround(w * d);
        iw += (4 - iw % 4) % 4;
        const int ih = (int)std::lround(h * d);
        Image image{ iw, ih, std::vector<uint8_t>((size_t)iw * ih * 4) };
        const float cx = iw / 2.0f, cy = ih / 2.0f, hw = w * d / 2 - 0.5f, hh = h * d / 2 - 0.5f;
        paint(image, [&](float x, float y) { return box_outside(x, y, cx, cy, hw, hh, r * d); }, border);
        Image inside{ iw, ih, std::vector<uint8_t>((size_t)iw * ih * 4) };
        paint(inside, [&](float x, float y) {
            return box_outside(x, y, cx, cy, hw - line * d, hh - line * d, std::max(0.0f, (r - line) * d));
        }, fill);
        for (size_t i = 0; i < (size_t)iw * ih; i++) { // the fill in place of the border's colour there, not over it
            const float a = inside.rgba[i * 4 + 3] / 255.0f;
            for (int c = 0; c < 4; c++) image.rgba[i * 4 + c] = (uint8_t)std::lround(inside.rgba[i * 4 + c] * a + image.rgba[i * 4 + c] * (1 - a));
        }
        return image;
    }

    struct Segment { float x0, y0, x1, y1; };

    float distance(const Segment& s, float x, float y) {
        const float dx = s.x1 - s.x0, dy = s.y1 - s.y0, len = dx * dx + dy * dy;
        const float t = len > 0 ? std::clamp(((x - s.x0) * dx + (y - s.y0) * dy) / len, 0.0f, 1.0f) : 0.0f;
        return std::hypot(x - (s.x0 + t * dx), y - (s.y0 + t * dy));
    }

    // The badges' letters, as strokes in a box 1 high (Trinity's glyphs L and R), from (x, y) their top left.
    std::vector<Segment> letter(char c, float x, float y, float height) {
        using Line = std::vector<std::pair<float, float>>;
        const std::vector<Line> l = { { { 0.04f, 0.0f }, { 0.04f, 1.0f }, { 0.52f, 1.0f } } };
        const std::vector<Line> r = {
            { { 0.0f, 1.0f }, { 0.0f, 0.0f }, { 0.38f, 0.0f }, { 0.54f, 0.12f }, { 0.54f, 0.36f }, { 0.38f, 0.5f }, { 0.0f, 0.5f } },
            { { 0.3f, 0.5f }, { 0.58f, 1.0f } } };
        std::vector<Segment> out;
        for (const Line& line : c == 'L' ? l : r)
            for (size_t i = 0; i + 1 < line.size(); i++)
                out.push_back({ x + line[i].first * height, y + line[i].second * height,
                                x + line[i + 1].first * height, y + line[i + 1].second * height });
        return out;
    }

    Image badge(bool right, int detail) {
        static const uint8_t fill[4] = { 60, 60, 70, 255 }, border[4] = { 230, 230, 230, 255 }, white[4] = { 255, 255, 255, 255 };
        const float d = (float)detail;
        Image image = tab_box(16, 15, 4, 1, fill, border, detail);
        const float height = 8 * d, width = (right ? 0.58f : 0.52f) * height;
        const std::vector<Segment> strokes = letter(right ? 'R' : 'L', (image.w - width) / 2, (image.h - height) / 2, height);
        paint(image, [&](float x, float y) {
            float best = 1e9f;
            for (const Segment& s : strokes) best = std::min(best, distance(s, x, y));
            return best - 0.85f * d;
        }, white);
        return image;
    }

    // The selector's arrow: a triangle, orange with a yellow middle (Trinity's list arrow).
    Image arrow(bool right, int detail) {
        static const uint8_t rim[4] = { 206, 92, 20, 255 }, orange[4] = { 255, 150, 32, 255 }, yellow[4] = { 255, 222, 74, 255 };
        const float d = (float)detail, middle = 8 * d, slope = 0.85f; // half its height over its length
        Image image{ 12 * detail, 16 * detail, std::vector<uint8_t>((size_t)12 * detail * 16 * detail * 4) };
        const auto triangle = [&](float inset) {
            return [=](float x, float y) {
                const float along = right ? x : 12 * d - x, across = std::abs(y - middle);
                const float side = (across - (10.5f * d - along) * slope) / std::sqrt(1 + slope * slope);
                return std::max(1.5f * d - along, side) + inset * d;
            };
        };
        paint(image, triangle(0), rim);
        paint(image, triangle(1), orange);
        paint(image, triangle(2.2f), yellow);
        return image;
    }

    // One of the nine pieces of the box, 0 to 8 by rows, from MP3's caption picture (file 0x87, read at `file`: one image
    // of 8 bits a pixel, its body 1 to 214 across and 1 to 45 down, the right side the left mirrored).
    Image box_piece(uint8_t* rdram, gpr file, int piece) {
        constexpr int LEFT = 1, TOP = 1, BOTTOM = 45, CORNER = 16, SIDE = 4;
        const int w = MEM_HU(0x14, file), h = MEM_HU(0x16, file);
        const gpr pixels = file + MEM_W(8, file), palette = file + MEM_W(0xC, file);
        if (w < 64 || w > 1024 || h <= BOTTOM || h > 256) return {};
        const int col = piece % 3, row = piece / 3;
        const int pw = col == 1 ? SIDE : CORNER, ph = row == 1 ? SIDE : CORNER;
        Image image{ pw, ph, std::vector<uint8_t>((size_t)pw * ph * 4) };
        for (int y = 0; y < ph; y++) {
            for (int x = 0; x < pw; x++) {
                const int from_x = LEFT + (col == 0 ? x : col == 1 ? 64 + x : CORNER - 1 - x);
                const int from_y = row == 0 ? TOP + y : row == 1 ? TOP + 20 + y : BOTTOM - (CORNER - 1) + y;
                const int at = MEM_BU(from_y * w + from_x, pixels) * 2; // the palette lies at an odd address
                const int c = MEM_BU(at, palette) << 8 | MEM_BU(at + 1, palette);
                uint8_t* p = &image.rgba[((size_t)y * pw + x) * 4];
                for (int i = 0; i < 3; i++) { const int five = c >> (11 - i * 5) & 31; p[i] = (uint8_t)(five << 3 | five >> 2); }
                p[3] = c & 1 ? 255 : 0;
            }
        }
        return image;
    }

    // An MP3 sprite file of one RGBA32 image, as MP3's own logo's (Trinity's mainfs::sprite_file).
    std::vector<uint8_t> sprite_file(const Image& image) {
        const uint32_t pixels = 0x2C, size = pixels + (uint32_t)image.w * image.h * 4;
        std::vector<uint8_t> file(size);
        auto u32 = [&](size_t at, uint32_t v) { file[at] = v >> 24; file[at + 1] = v >> 16; file[at + 2] = v >> 8; file[at + 3] = (uint8_t)v; };
        auto u16 = [&](size_t at, uint16_t v) { file[at] = v >> 8; file[at + 1] = (uint8_t)v; };
        u32(0x00, 0x20); u32(0x04, pixels); u32(0x08, pixels); u32(0x0C, size);
        u16(0x10, 1); u16(0x14, (uint16_t)image.w); u16(0x16, (uint16_t)image.h); u16(0x18, 0x20); // RGBA32
        u32(0x20, pixels); u16(0x24, (uint16_t)image.w); u16(0x26, (uint16_t)image.h);
        u16(0x28, (uint16_t)(image.w / 2)); u16(0x2A, (uint16_t)(image.h / 2));
        std::copy(image.rgba.begin(), image.rgba.end(), file.begin() + pixels);
        return file;
    }

    enum { PICTURE_ARROW = 6, PICTURE_BADGE = 8, PICTURE_BOX = 10, PICTURE_PLAIN = 20, PICTURE_TAB = 21 };
}

// For ultimate_ui.cpp's board select pictures: an RGBA32 image (w x h, rows from the top) as an MP3 sprite file, its
// width made a multiple of 4 with clear columns at the right.
std::vector<uint8_t> mpu_sprite_file(int w, int h, const std::vector<uint8_t>& rgba) {
    Image image{ (w + 3) & ~3, h, {} };
    image.rgba.assign((size_t)image.w * h * 4, 0);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w * 4 && (size_t)(y * w * 4 + x) < rgba.size(); x++) image.rgba[((size_t)y * image.w) * 4 + x] = rgba[(size_t)y * w * 4 + x];
    return sprite_file(image);
}

// mpu_picture(kind, dst, look, detail) (patches/mpu_setup_box.h): one of the pictures above as an MP3 sprite file at dst;
// its size in bytes, 0 if it can't be made; dst 0: the size alone. Kinds: 6 an arrow (look 1 right), 8 a badge (look 1
// R), 5 Trinity's ON or OFF switch and 22 its slash (mpu_logos.cpp's), 10 to 18 the box's pieces (look: the caption's file, read), 20 one plain colour (look as RGBA), 21 a tab (look's
// bit 0 the one open, its width from bit 8 up).
extern "C" void mpu_toggle_picture(uint8_t* rdram, recomp_context* ctx); // mpu_logos.cpp (Trinity's pictures)

extern "C" void mpu_picture(uint8_t* rdram, recomp_context* ctx) {
    const int kind = (int32_t)ctx->r4;
    if (kind == 5 || kind == 22) { // Trinity's ON or OFF switch (look's bit 0 on, bit 1 the row chosen, bit 2 greyed) and
        mpu_toggle_picture(rdram, ctx); // the slash over a locked one (look 1 the row chosen), as Trinity draws them (D7)
        return;
    }
    const gpr dst = ctx->r5;
    const uint32_t look = (uint32_t)ctx->r6;
    const int detail = std::clamp((int)(int32_t)ctx->r7, 1, 4);
    Image image;
    if (kind == PICTURE_ARROW) image = arrow(look & 1, detail);
    else if (kind == PICTURE_BADGE) image = badge(look & 1, detail);
    else if (kind >= PICTURE_BOX && kind < PICTURE_BOX + 9) image = box_piece(rdram, ctx->r6, kind - PICTURE_BOX);
    else if (kind == PICTURE_PLAIN) {
        image = { 4, 4, std::vector<uint8_t>(4 * 4 * 4) };
        for (size_t i = 0; i < image.rgba.size(); i++) image.rgba[i] = (uint8_t)(look >> (24 - i % 4 * 8));
    } else if (kind == PICTURE_TAB) { // the caption's frame's colour when open, a little darker than inside it when not
        static const uint8_t open[4] = { 255, 165, 107, 255 }, shut[4] = { 234, 220, 210, 255 };
        const uint8_t* fill = look & 1 ? open : shut;
        image = tab_box((float)std::clamp(look >> 8, 16u, 200u), 16, 5, 0, fill, fill, detail);
    }
    if (image.empty()) { ctx->r2 = 0; return; }
    const std::vector<uint8_t> file = sprite_file(image);
    const uint32_t size = (uint32_t)file.size();
    ctx->r2 = (gpr)(int32_t)size;
    for (uint32_t i = 0; (uint32_t)dst != 0 && i < size; i++) MEM_B(i, dst) = (int8_t)file[i];
}
