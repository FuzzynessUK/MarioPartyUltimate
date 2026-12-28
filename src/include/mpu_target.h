// Mario Party Ultimate: Archer-ival's targets with Waluigi and Daisy. A character's target (file 0x27/1 .. 5, picture 6 of
// two, 32 by 48, 256 colours) is a picture of the character running, seen from the side, on wood. For Waluigi and Daisy
// one is drawn here from MP3's models of them in their run, on the wood of the stand-in's own target, as the helper starts:
// everything from the player's ROMs. mpu_rerig.h before it.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace mpu_target {
    using namespace mpu_rerig;
    struct Texture { int w = 0, h = 0; std::vector<std::array<uint8_t, 4>> p; };
    struct Part { size_t at = 0, size = 0; };

    inline std::vector<Part> parts(const Bytes& b, uint32_t want) {
        std::vector<Part> out;
        for (size_t at = 12; at + 8 <= b.size();) {
            const uint32_t id = u32(b, at), n = u32(b, at + 4);
            if (at + 8 + (size_t)n > b.size()) break;
            if (id == want) out.push_back({ at + 8, n });
            at += 8 + (size_t)n + (n & 1);
        }
        return out;
    }
    constexpr uint32_t BMP1 = 0x424D5031, PAL1 = 0x50414C31, ATR1 = 0x41545231, MAT1 = 0x4D415431, COL1 = 0x434F4C31;

    inline Texture texture(const Bytes& b, int number) {
        for (const Part& c : parts(b, BMP1)) {
            if (c.size < 17 || (int)u16(b, c.at) != number) continue;
            Texture t{ (int)u16(b, c.at + 5), (int)u16(b, c.at + 7), {} };
            const uint32_t pal = u16(b, c.at + 9);
            const size_t count = (size_t)t.w * t.h, bytes = c.size - 17;
            for (const Part& q : parts(b, PAL1)) {
                if (u16(b, q.at) != pal) continue;
                const bool four = bytes < count;
                if (count == 0 || bytes < count / (four ? 2 : 1)) return {};
                for (size_t i = 0; i < count; i++) {
                    const uint8_t x = b[c.at + 17 + (four ? i / 2 : i)];
                    const size_t at = q.at + 4 + 4 * (size_t)(four ? (i & 1 ? x & 15 : x >> 4) : x);
                    t.p.push_back(at + 4 <= q.at + q.size ? std::array<uint8_t, 4>{ b[at], b[at + 1], b[at + 2], b[at + 3] } : std::array<uint8_t, 4>{});
                }
                return t;
            }
        }
        return {};
    }

    // A motion's (MTNX) pose at `time` (its keys' frames from the offset at 16), between two keys in a straight line.
    inline Pose posed(const Bytes& m, Pose p, double time) {
        if (m.size() < 24 || u32(m, 0) != 0x4D544E58) return {};
        const uint32_t tracks = u16(m, 8), times = u32(m, 16), values = u32(m, 20);
        for (uint32_t t = 0; t < tracks; t++) {
            const uint32_t rec = u32(m, 24 + 4 * t);
            if (rec + 16 > m.size()) return {};
            const int group = m[rec] == 0x17 ? 0 : m[rec] == 0x4C ? 1 : m[rec] == 0x1B ? 2 : -1, axis = m[rec + 1] - 0x45;
            const uint32_t node = u16(m, rec + 8), bone = node & 0x7FFF, when = u16(m, rec + 10), first = u16(m, rec + 12), keys = u16(m, rec + 14);
            if (!(node & 0x8000) || group < 0 || axis < 0 || axis > 2 || bone >= p.size() || keys == 0) continue;
            if (times + 2 * (when + keys) > m.size() || values + 4 * (first + 3 * keys) > m.size()) return {};
            auto frame = [&](uint32_t k) { return (double)u16(m, times + 2 * (when + k)); };
            auto value = [&](uint32_t k) { return (double)f32(m, values + 4 * (first + 3 * k)); };
            uint32_t k = 0;
            while (k + 1 < keys && frame(k + 1) <= time) k++;
            double v = value(k);
            if (k + 1 < keys && time > frame(k) && frame(k + 1) > frame(k)) v += (value(k + 1) - v) * (time - frame(k)) / (frame(k + 1) - frame(k));
            p[bone][group * 3 + axis] = v;
        }
        return p;
    }

    constexpr int W = 32, H = 48, MANY = 8; // MANY by MANY points a pixel
    // The model in the motion at `time`, turned `yaw` degrees from the side: 32 by 48, colour and how much is covered.
    inline std::vector<std::array<double, 4>> drawn(const Bytes& b, const Bytes& motion, double time, double yaw) {
        const Rig r = mpu_rerig::read(b);
        if (!r.ok) return {};
        const Pose p = posed(motion, r.rest, time);
        if (p.size() != r.bones.size()) return {};
        std::vector<M> turn;
        std::vector<V> place;
        world(r, p, turn, place);
        // The files' textures, materials' colours.
        std::vector<Texture> textures;
        for (const Part& a : parts(b, ATR1)) for (uint32_t i = 0; i < u16(b, a.at); i++) textures.push_back(texture(b, (int)u16(b, a.at + 2 + 13 * i + 10)));
        std::vector<std::array<uint8_t, 4>> colours, materials;
        for (const Part& c : parts(b, COL1)) for (uint32_t i = 0; i < u16(b, c.at); i++) { const size_t at = c.at + 2 + 4 * i; colours.push_back({ b[at], b[at + 1], b[at + 2], b[at + 3] }); }
        for (const Part& c : parts(b, MAT1)) for (uint32_t i = 0; i < u16(b, c.at); i++) { const uint32_t n = u16(b, c.at + 2 + 12 * i + 2); materials.push_back(n < colours.size() ? colours[n] : std::array<uint8_t, 4>{ 178, 178, 178, 255 }); }
        const double unit = f32(b, r.vtx + 4), side = yaw * 3.14159265358979 / 180, s = std::sin(side), c = std::cos(side);
        struct Point { double x, y, z, u, v, light; };
        struct Tri { Point p[3]; int tex, mat; };
        std::vector<Tri> tris;
        std::vector<int> bone_of; // by face
        for (size_t n = 0; n < r.bones.size(); n++) for (int k : r.bones[n].meshes) for (uint32_t f = 0; f < r.meshes[k].count; f++) {
            const size_t at = r.meshes[k].first + f;
            if (bone_of.size() <= at) bone_of.resize(at + 1, -1);
            bone_of[at] = (int)n;
        }
        size_t at = r.fac + 8;
        double lo[2] = { 1e9, 1e9 }, hi[2] = { -1e9, -1e9 };
        for (uint32_t n = u16(b, r.fac), i = 0; i < n && at < b.size(); i++) {
            const uint8_t type = b[at++];
            const int count = type == 0x35 ? 4 : type == 0x16 || type == 0x30 ? 3 : 0;
            if (count == 0) return {};
            Point q[4];
            const int bone = i < bone_of.size() ? bone_of[i] : -1;
            int mat = -1;
            for (int k = 0; k < count; k++, at += 12) {
                const size_t v = r.vtx + 8 + 9 * (size_t)u16(b, at);
                if (k == 0) mat = (int16_t)u16(b, at + 2);
                if (bone < 0) continue;
                V x, nrm;
                for (int j = 0; j < 3; j++) { x[j] = (int16_t)u16(b, v + 2 * j) * unit * p[bone][6 + j]; nrm[j] = (int8_t)b[v + 6 + j] / 127.0; }
                x = x * turn[bone] + place[bone];
                nrm = nrm * turn[bone];
                // Seen from his left... facing right in the picture: across z and x, nearer as they come together.
                q[k] = { x[2] * c + x[0] * s, x[1], -x[2] * s + x[0] * c, f32(b, at + 4), f32(b, at + 8), 0 };
                const double nx = nrm[2] * c + nrm[0] * s, nz = -nrm[2] * s + nrm[0] * c;
                q[k].light = std::clamp(0.62 + 0.55 * std::max(0.0, -0.25 * nx + 0.6 * nrm[1] + 0.75 * nz), 0.0, 1.12);
                lo[0] = std::min(lo[0], q[k].x); hi[0] = std::max(hi[0], q[k].x);
                lo[1] = std::min(lo[1], q[k].y); hi[1] = std::max(hi[1], q[k].y);
            }
            const int face_mat = (int16_t)u16(b, at), tex = (int16_t)u16(b, at + 2);
            at += 5;
            if (bone < 0) continue;
            if (mat < 0) mat = face_mat;
            tris.push_back({ { q[0], q[1], q[2] }, tex, mat });
            if (count == 4) tris.push_back({ { q[0], q[2], q[3] }, tex, mat });
        }
        if (tris.empty()) return {};
        const int w = W * MANY, h = H * MANY;
        // As large as the others: 32 across or 43 high.
        const double zoom = std::min(32.0 * MANY / (hi[0] - lo[0]), 43.0 * MANY / (hi[1] - lo[1]));
        const double x0 = w / 2.0 - zoom * (lo[0] + hi[0]) / 2, y0 = h / 2.0 - 0.5 * MANY + zoom * (lo[1] + hi[1]) / 2;
        std::vector<double> depth((size_t)w * h, -1e18);
        std::vector<std::array<float, 3>> seen((size_t)w * h);
        std::vector<char> hit((size_t)w * h, 0);
        for (const Tri& t : tris) {
            double X[3], Y[3];
            for (int k = 0; k < 3; k++) { X[k] = x0 + zoom * t.p[k].x; Y[k] = y0 - zoom * t.p[k].y; }
            const double area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
            if (std::fabs(area) < 1e-9) continue;
            const int xa = std::max(0, (int)std::min({ X[0], X[1], X[2] })), xb = std::min(w - 1, (int)std::max({ X[0], X[1], X[2] }) + 1);
            const int ya = std::max(0, (int)std::min({ Y[0], Y[1], Y[2] })), yb = std::min(h - 1, (int)std::max({ Y[0], Y[1], Y[2] }) + 1);
            const Texture* tx = t.tex >= 0 && t.tex < (int)textures.size() && textures[t.tex].w > 0 ? &textures[t.tex] : nullptr;
            const std::array<uint8_t, 4> flat = t.mat >= 0 && t.mat < (int)materials.size() ? materials[t.mat] : std::array<uint8_t, 4>{ 178, 178, 178, 255 };
            for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) {
                const double px = x + 0.5, py = y + 0.5;
                const double e1 = ((px - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (py - Y[0])) / area;
                const double e2 = ((X[1] - X[0]) * (py - Y[0]) - (px - X[0]) * (Y[1] - Y[0])) / area, e0 = 1 - e1 - e2;
                if (e0 < 0 || e1 < 0 || e2 < 0) continue;
                const size_t i = (size_t)y * w + x;
                auto mix = [&](double Point::*m) { return e0 * t.p[0].*m + e1 * t.p[1].*m + e2 * t.p[2].*m; };
                const double z = mix(&Point::z);
                if (z <= depth[i]) continue;
                const double full = flat[0] == 178 && flat[1] == 178 && flat[2] == 178 ? 255 / 178.0 : 1; // 178 grey is a texture's or white's
                std::array<double, 3> colour = { flat[0] * full, flat[1] * full, flat[2] * full };
                if (tx != nullptr) {
                    auto wrap = [](double v, int size) { v -= std::floor(v); return std::min(size - 1, (int)(v * size)); };
                    const auto& p4 = tx->p[(size_t)wrap(mix(&Point::v), tx->h) * tx->w + wrap(mix(&Point::u), tx->w)];
                    if (p4[3] < 128) continue;
                    colour = { (double)p4[0], (double)p4[1], (double)p4[2] };
                }
                depth[i] = z;
                hit[i] = 1;
                const double light = mix(&Point::light);
                for (int k = 0; k < 3; k++) seen[i][k] = (float)std::min(255.0, colour[k] * light);
            }
        }
        std::vector<std::array<double, 4>> out((size_t)W * H, { 0, 0, 0, 0 });
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            const size_t i = (size_t)y * w + x;
            if (!hit[i]) continue;
            auto& o = out[(size_t)(y / MANY) * W + x / MANY];
            for (int k = 0; k < 3; k++) o[k] += seen[i][k];
            o[3] += 1;
        }
        for (auto& o : out) { if (o[3] > 0) for (int k = 0; k < 3; k++) o[k] /= o[3]; o[3] /= MANY * MANY; }
        return out;
    }

    // The stand-in's target with the character's own picture; empty where anything isn't as expected.
    inline Bytes made(const Bytes& target, const Bytes& model, const Bytes& motion, double time, double yaw) {
        const auto pic = drawn(model, motion, time, yaw);
        Bytes b = target;
        if (pic.empty() || b.size() < 12) return {};
        // Models share pictures by name: mato_l (Luigi's board), mato_p (Peach's) become mato_L, mato_P.
        for (size_t i = 0; i + 6 <= b.size(); i++) {
            if (memcmp(&b[i], "mato_l", 6) == 0 || memcmp(&b[i], "mato_p", 6) == 0) b[i + 5] -= 'a' - 'A';
        }
        for (const Part& c : parts(b, BMP1)) {
            if (u16(b, c.at) != 6) continue;
            const Texture old = texture(b, 6);
            if (old.w != W || old.h != H || c.size != 17 + (size_t)W * H) return {};
            for (const Part& q : parts(b, PAL1)) {
                if (u16(b, q.at) != u16(b, c.at + 9) || q.size != 1028) continue;
                // The wood's grain is upright: a column's colour is its top and bottom pixels'. As the
                // others are: his edge hard, a thin dark line round it, and what is inside sharpened.
                std::vector<std::array<uint8_t, 3>> now((size_t)W * H);
                for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                    const auto &up = old.p[x], &down = old.p[(size_t)(H - 1) * W + x];
                    const auto& f = pic[(size_t)y * W + x];
                    const bool in = f[3] >= 0.5;
                    double near[3] = {}, count = 0;
                    bool edge = false;
                    for (int k = 0; k < 9; k++) {
                        const int i = x + k % 3 - 1, j = y + k / 3 - 1;
                        if (i < 0 || j < 0 || i >= W || j >= H || pic[(size_t)j * W + i][3] < 0.5) continue;
                        if (k % 2 == 1) edge = true; // beside, not at a corner
                        for (int l = 0; l < 3; l++) near[l] += pic[(size_t)j * W + i][l];
                        count++;
                    }
                    for (int k = 0; k < 3; k++) {
                        double wood = up[k] + (down[k] - (double)up[k]) * y / (H - 1);
                        const double own = in ? f[k] + 0.7 * (f[k] - near[k] / count) : edge ? wood * (0.75 - 0.8 * f[3]) : wood;
                        now[(size_t)y * W + x][k] = (uint8_t)std::clamp(std::lround(own), 0L, 255L);
                    }
                }
                // 256 colours: the box of them widest, halved, again and again.
                std::vector<std::vector<int>> boxes(1);
                for (int i = 0; i < W * H; i++) boxes[0].push_back(i);
                while (boxes.size() < 256) {
                    size_t best = 0;
                    int most = 0, axis = 0;
                    for (size_t n = 0; n < boxes.size(); n++) for (int k = 0; k < 3; k++) {
                        int l = 255, m = 0;
                        for (int i : boxes[n]) { l = std::min<int>(l, now[i][k]); m = std::max<int>(m, now[i][k]); }
                        if (m - l > most) { most = m - l; best = n; axis = k; }
                    }
                    if (most == 0) break;
                    std::vector<int>& v = boxes[best];
                    std::sort(v.begin(), v.end(), [&](int i, int j) { return now[i][axis] < now[j][axis]; });
                    size_t cut = v.size() / 2;
                    while (cut > 0 && now[v[cut]][axis] == now[v[cut - 1]][axis]) cut--;
                    if (cut == 0) { cut = v.size() / 2; while (cut < v.size() && now[v[cut]][axis] == now[v[cut - 1]][axis]) cut++; }
                    std::vector<int> rest(v.begin() + cut, v.end());
                    v.resize(cut);
                    boxes.push_back(std::move(rest));
                }
                for (size_t n = 0; n < 256; n++) {
                    double sum[3] = {};
                    if (n < boxes.size()) for (int i : boxes[n]) { for (int k = 0; k < 3; k++) sum[k] += now[i][k]; b[c.at + 17 + i] = (uint8_t)n; }
                    for (int k = 0; k < 3; k++) b[q.at + 4 + 4 * n + k] = n < boxes.size() ? (uint8_t)std::lround(sum[k] / boxes[n].size()) : 0;
                    b[q.at + 4 + 4 * n + 3] = 255;
                }
                return b;
            }
        }
        return {};
    }
}
