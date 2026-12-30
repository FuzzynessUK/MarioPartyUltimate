// Waluigi's and Daisy's costumes, which Mario Party 2 never had (they are not in it): made as the game starts from the
// player's own ROMs, nothing of the games' is kept here. MP2's Luigi and Waluigi are built from parts of the same names,
// Peach and Daisy too, so MP2's clothes of the one, in other colours, are put on MP3's model of the other: each part
// fitted to the size of the part it takes the place of (Waluigi), the hat over the head, the L of Luigi's hats turned
// into Waluigi's own letter, and Daisy's Horror Land hat drawn from nothing (Lathe). tools/hmf.py reads and draws the
// same files, for looking at them outside of the game.
//
// A model (FORM HBIN): chunks of a four letter name, a size and data. STRG names, COL1 colours, MAT1 materials (a colour's
// number second), ATR1 pictures used (the picture's number at 10), VTX1 points (the scale at 4, 9 bytes each from 8:
// place and normal), FAC1 faces (0x16 three points, 0x35 four; a point: its number, a colour's, u, v; then the material
// and ATR1's), OBJ1 parts (0x3A with its first face and how many), BMP1 / PAL1 the pictures.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace mpu_costumes_made {
    using Bytes = std::vector<uint8_t>;
    using Vec = std::array<float, 3>;
    // The same to the last bit on Windows and Linux, whose own float ones round differently: the models are part of what two
    // copies of an online match must share.
    inline float sine(float a) { return float(std::sin(double(a))); }
    inline float cosine(float a) { return float(std::cos(double(a))); }
    inline float length(float x, float y, float z) { return float(std::sqrt(double(x) * x + double(y) * y + double(z) * z)); }
    using Rgb = std::array<int, 3>;
    struct Point { Vec at; std::array<int8_t, 3> n; float u, v; };
    struct Face { uint8_t kind; std::vector<Point> p; int mat, tex; }; // tex: ATR1's number, 0xFFFF none
    using Part = std::vector<Face>;

    inline uint32_t g16(const Bytes& d, size_t a) { return a + 1 < d.size() ? d[a] << 8 | d[a + 1] : 0; }
    inline uint32_t g32(const Bytes& d, size_t a) { return g16(d, a) << 16 | g16(d, a + 2); }
    inline float gf(const Bytes& d, size_t a) { const uint32_t v = g32(d, a); float f; memcpy(&f, &v, 4); return f; }
    inline void p16(Bytes& d, uint32_t v) { d.push_back(uint8_t(v >> 8)); d.push_back(uint8_t(v)); }
    inline void p32(Bytes& d, uint32_t v) { p16(d, v >> 16); p16(d, v & 0xFFFF); }
    inline void pf(Bytes& d, float f) { uint32_t v; memcpy(&v, &f, 4); p32(d, v); }
    inline void w16(Bytes& d, size_t a, uint32_t v) { if (a + 1 < d.size()) { d[a] = uint8_t(v >> 8); d[a + 1] = uint8_t(v); } }

    struct Model {
        Bytes d;
        std::vector<std::tuple<std::string, size_t, size_t>> chunks;
        std::vector<std::string> names;
        std::vector<std::array<uint8_t, 4>> colors;
        std::vector<Bytes> mats, atrs, objs;
        std::map<std::string, Part> parts;
        std::map<int, std::pair<Bytes, Bytes>> pics; // a picture and its colours (none: 32 bits a pixel)
        bool ok = false;
        std::string tag; // begins the new pictures' names

        explicit Model(Bytes file) : d(std::move(file)) {
            if (d.size() < 12 || memcmp(d.data(), "FORM", 4) != 0) return;
            const size_t end = std::min<size_t>(d.size(), g32(d, 4) + 8);
            for (size_t at = 12; at + 8 <= end;) {
                const size_t n = g32(d, at + 4);
                if (at + 8 + n > d.size()) return;
                chunks.push_back({ std::string(d.begin() + at, d.begin() + at + 4), at + 8, n });
                at += 8 + n + (n & 1);
            }
            struct Raw { uint8_t kind; std::vector<std::tuple<int, float, float>> p; int mat, tex; };
            std::vector<std::pair<Vec, std::array<int8_t, 3>>> points;
            std::vector<Raw> faces;
            std::map<int, Bytes> pals;
            for (auto& [name, a, n] : chunks) {
                if (name == "STRG") {
                    const size_t k = g16(d, a);
                    size_t at = a + 2 + k;
                    for (size_t i = 0; i < k; i++) { const size_t l = d[a + 2 + i]; if (at + l > d.size()) return; names.emplace_back(d.begin() + at, d.begin() + at + l); at += l; }
                } else if (name == "COL1") for (size_t i = 0; i < g16(d, a); i++) colors.push_back({ d[a + 2 + 4 * i], d[a + 3 + 4 * i], d[a + 4 + 4 * i], d[a + 5 + 4 * i] });
                else if (name == "MAT1") for (size_t i = 0; i < g16(d, a); i++) mats.emplace_back(d.begin() + a + 2 + 12 * i, d.begin() + a + 14 + 12 * i);
                else if (name == "ATR1" || name == "OBJ1") {
                    size_t at = a + (name == "ATR1" ? 2 : 4);
                    for (size_t i = 0; i < g16(d, a); i++) { const size_t z = g16(d, at) + 2; if (at + z > d.size()) return; (name == "ATR1" ? atrs : objs).emplace_back(d.begin() + at, d.begin() + at + z); at += z; }
                } else if (name == "VTX1") {
                    const float s = gf(d, a + 4);
                    for (size_t i = 0; i < g16(d, a); i++) {
                        const size_t o = a + 8 + 9 * i;
                        points.push_back({ { int16_t(g16(d, o)) * s, int16_t(g16(d, o + 2)) * s, int16_t(g16(d, o + 4)) * s }, { int8_t(d[o + 6]), int8_t(d[o + 7]), int8_t(d[o + 8]) } });
                    }
                } else if (name == "FAC1") {
                    size_t at = a + 8;
                    for (size_t i = 0; i < g16(d, a) && at < a + n; i++) {
                        Raw f{ d[at++], {}, 0, 0xFFFF };
                        const int k = f.kind == 0x16 ? 3 : f.kind == 0x35 ? 4 : 2;
                        for (int j = 0; j < k; j++) { f.p.push_back({ int(g16(d, at)), k > 2 ? gf(d, at + 4) : 0, k > 2 ? gf(d, at + 8) : 0 }); at += k > 2 ? 12 : 4; }
                        f.mat = g16(d, at); at += 2;
                        if (k > 2) { f.tex = g16(d, at); at += 2; }
                        at++;
                        faces.push_back(f);
                    }
                } else if (name == "BMP1") pics[g16(d, a)].first = Bytes(d.begin() + a, d.begin() + a + n);
                else if (name == "PAL1") pals[g16(d, a)] = Bytes(d.begin() + a, d.begin() + a + n);
            }
            for (auto& [id, pic] : pics) if (pic.first.size() > 17 && pic.first[3] != 0x27) pic.second = pals[g16(pic.first, 9)];
            for (const Bytes& o : objs) {
                if (o.size() < 10 || o[2] != 0x3A || g16(o, 3) >= names.size()) continue;
                Part& part = parts[names[g16(o, 3)]];
                for (size_t i = g16(o, 6), e = i + g16(o, 8); i < e; i++) {
                    if (i >= faces.size()) return;
                    Face f{ faces[i].kind, {}, faces[i].mat, faces[i].tex };
                    for (auto& [v, x, y] : faces[i].p) { if (size_t(v) >= points.size()) return; f.p.push_back({ points[v].first, points[v].second, x, y }); }
                    part.push_back(f);
                }
            }
            ok = !parts.empty() && !mats.empty();
        }
        int picture(const Face& f) const { return f.tex == 0xFFFF || size_t(f.tex) >= atrs.size() ? -1 : int(g16(atrs[f.tex], 10)); }
        int material(Rgb c) {
            colors.push_back({ uint8_t(c[0]), uint8_t(c[1]), uint8_t(c[2]), 255 });
            Bytes m = mats[0];
            w16(m, 0, 0); w16(m, 2, uint32_t(colors.size() - 1));
            mats.push_back(m);
            return int(mats.size() - 1);
        }
        // Another model's picture, its colours changed: its ATR1 here.
        int take(const Model& o, int pic, const std::function<Rgb(Rgb)>& recolor) {
            const auto from = o.pics.find(pic);
            const auto atr = std::find_if(o.atrs.begin(), o.atrs.end(), [pic](const Bytes& a) { return int(g16(a, 10)) == pic; });
            if (from == o.pics.end() || atr == o.atrs.end()) return 0xFFFF;
            // A picture's number, and its colours', is one of STRG's names, by which the game finds the pictures of every
            // model there is: new ones of their own.
            const int id = int(names.size());
            names.push_back(tag + std::to_string(id)); names.push_back(tag + std::to_string(id + 1));
            Bytes bmp = from->second.first, pal = from->second.second, a = *atr;
            w16(bmp, 0, id);
            if (!pal.empty()) {
                w16(bmp, 9, id + 1);
                w16(pal, 0, id + 1);
                if (recolor) for (size_t k = 0; k < g16(pal, 2) && 7 + 4 * k < pal.size(); k++) {
                    const Rgb c = recolor({ pal[4 + 4 * k], pal[5 + 4 * k], pal[6 + 4 * k] });
                    for (int i = 0; i < 3; i++) pal[4 + 4 * k + i] = uint8_t(std::clamp(c[i], 0, 255));
                }
            }
            pics[id] = { bmp, pal };
            w16(a, 10, id);
            atrs.push_back(a);
            return int(atrs.size() - 1);
        }
        Bytes write() const {
            float top = 1;
            for (auto& [n, part] : parts) for (const Face& f : part) for (const Point& p : f.p) for (float q : p.at) top = std::max(top, std::fabs(q));
            const float scale = top / 32000;
            Bytes points, faces, out;
            std::map<std::tuple<int, int, int, int, int, int, const Part*>, int> seen;
            std::map<std::string, std::pair<int, int>> range;
            int count = 0;
            for (const Bytes& o : objs) {
                if (o[2] != 0x3A) continue;
                const std::string& name = names[g16(o, 3)];
                const Part& part = parts.at(name);
                range[name] = { count, int(part.size()) };
                for (const Face& f : part) {
                    faces.push_back(f.kind);
                    for (const Point& p : f.p) {
                        const int q[3] = { int(std::lround(p.at[0] / scale)), int(std::lround(p.at[1] / scale)), int(std::lround(p.at[2] / scale)) };
                        const auto [it, fresh] = seen.insert({ { q[0], q[1], q[2], p.n[0], p.n[1], p.n[2], &part }, int(seen.size()) });
                        if (fresh) { for (int v : q) p16(points, uint32_t(v) & 0xFFFF); for (int8_t v : p.n) points.push_back(uint8_t(v)); }
                        p16(faces, it->second); p16(faces, 0xFFFF);
                        if (f.p.size() > 2) { pf(faces, p.u); pf(faces, p.v); }
                    }
                    p16(faces, f.mat);
                    if (f.p.size() > 2) p16(faces, f.tex);
                    faces.push_back(0);
                    count++;
                }
            }
            const auto chunk = [&out](const std::string& t, const Bytes& b) {
                out.insert(out.end(), t.begin(), t.end());
                p32(out, uint32_t(b.size()));
                out.insert(out.end(), b.begin(), b.end());
                if (b.size() & 1) out.push_back(0);
            };
            std::set<int> used; // (a picture nothing wears any more is left out, and its colours)
            for (auto& [n, part] : parts) for (const Face& f : part) if (picture(f) >= 0) used.insert(picture(f));
            bool pictured = false;
            for (auto& [name, a, n] : chunks) {
                Bytes b(d.begin() + a, d.begin() + a + n);
                if (name == "OBJ1") {
                    b.resize(4);
                    for (Bytes o : objs) {
                        if (o[2] == 0x3A) { const auto r = range[names[g16(o, 3)]]; w16(o, 6, r.first); w16(o, 8, r.second); }
                        b.insert(b.end(), o.begin(), o.end());
                    }
                } else if (name == "STRG") {
                    b.clear(); p16(b, uint32_t(names.size()));
                    for (auto& t : names) b.push_back(uint8_t(t.size()));
                    for (auto& t : names) b.insert(b.end(), t.begin(), t.end());
                } else if (name == "COL1") { b.clear(); p16(b, uint32_t(colors.size())); for (auto& c : colors) b.insert(b.end(), c.begin(), c.end()); }
                else if (name == "MAT1") { b.clear(); p16(b, uint32_t(mats.size())); for (auto& m : mats) b.insert(b.end(), m.begin(), m.end()); }
                else if (name == "ATR1") {
                    // (one whose picture is left out shows any other: no face has it)
                    b.clear(); p16(b, uint32_t(atrs.size()));
                    for (Bytes m : atrs) { if (!used.count(g16(m, 10)) && !used.empty()) w16(m, 10, *used.begin()); b.insert(b.end(), m.begin(), m.end()); }
                } else if (name == "VTX1") { b.resize(2); b.clear(); p16(b, uint32_t(seen.size())); p16(b, g16(d, a + 2)); pf(b, scale); b.insert(b.end(), points.begin(), points.end()); }
                else if (name == "FAC1") { b.resize(8); w16(b, 0, count); b.insert(b.end(), faces.begin(), faces.end()); }
                else if (name == "BMP1" || name == "PAL1") {
                    if (pictured) continue;
                    pictured = true;
                    for (auto& [id, pic] : pics) if (used.count(id)) chunk("BMP1", pic.first);
                    for (auto& [id, pic] : pics) if (used.count(id) && !pic.second.empty()) chunk("PAL1", pic.second);
                    continue;
                }
                chunk(name, b);
            }
            Bytes file(d.begin(), d.begin() + 12);
            const uint32_t size = uint32_t(out.size() + 4);
            for (int i = 0; i < 4; i++) file[4 + i] = uint8_t(size >> (24 - 8 * i));
            file.insert(file.end(), out.begin(), out.end());
            return file;
        }
    };

    inline void hls(Rgb c, float& h, float& l, float& s) {
        const float r = c[0] / 255.0f, g = c[1] / 255.0f, b = c[2] / 255.0f, hi = std::max({ r, g, b }), lo = std::min({ r, g, b }), q = hi - lo;
        l = (hi + lo) / 2; h = s = 0;
        if (q < 1e-6f) return;
        s = l <= 0.5f ? q / (hi + lo) : q / (2 - hi - lo);
        h = hi == r ? (g - b) / q : hi == g ? 2 + (b - r) / q : 4 + (r - g) / q;
        h /= 6; if (h < 0) h += 1;
    }
    inline Rgb times(Rgb c, float k) { return { int(c[0] * k), int(c[1] * k), int(c[2] * k) }; }
    inline float low(const Face& f, int k) { float v = f.p[0].at[k]; for (const Point& p : f.p) v = std::min(v, p.at[k]); return v; }
    inline float high(const Face& f, int k) { float v = f.p[0].at[k]; for (const Point& p : f.p) v = std::max(v, p.at[k]); return v; }

    // Another model's faces for this one: their pictures and colours come with them.
    struct Wardrobe {
        Model& m; const Model& o; std::function<Rgb(Rgb)> recolor;
        std::map<int, int> pics; std::map<Rgb, int> mats;
        Part bring(const Part& from, const std::function<Vec(Vec)>& place) {
            Part out;
            for (Face f : from) {
                for (Point& p : f.p) p.at = place(p.at);
                const int pic = o.picture(f);
                if (pic >= 0) {
                    if (!pics.count(pic)) pics[pic] = m.take(o, pic, recolor);
                    f.tex = pics[pic]; f.mat = 0;
                } else {
                    const auto& c = o.colors[g16(o.mats[f.mat], 2)];
                    const Rgb rgb{ c[0], c[1], c[2] };
                    if (!mats.count(rgb)) mats[rgb] = m.material(recolor(rgb));
                    f.mat = mats[rgb];
                }
                out.push_back(f);
            }
            return out;
        }
    };
    inline Vec same(Vec p) { return p; }

    // The way round a model's faces go: 1 or -1.
    inline Vec cross(const Vec& a, const Vec& b, const Vec& c) {
        const float x[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, y[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
        return { x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0] };
    }
    inline float side(const Face& f) {
        const Vec n = cross(f.p[0].at, f.p[1].at, f.p[2].at);
        float s = 0;
        for (const Point& p : f.p) for (int k = 0; k < 3; k++) s += n[k] * p.n[k];
        return s;
    }
    inline float winding(const Part& part) { int s = 0; for (const Face& f : part) if (f.p.size() > 2) s += side(f) > 0 ? 1 : -1; return s > 0 ? 1.0f : -1.0f; }

    struct Ring { float x, y, z, rx, rz, tilt; };
    // A turned shape through these rings, a material between each two.
    inline Part lathe(const std::vector<Ring>& rings, const std::vector<int>& mats, float way) {
        constexpr int N = 10;
        const auto at = [&](int i, int k) {
            const Ring& r = rings[i];
            const float a = 6.2831853f * (k % N) / N;
            return Vec{ r.x + r.rx * sine(a), r.y + r.tilt * cosine(a), r.z + r.rz * cosine(a) };
        };
        std::map<std::tuple<int, int, int>, Vec> normals;
        const auto each = [&](auto&& take) {
            for (int i = 0; i < int(mats.size()); i++) for (int k = 0; k < N; k++) {
                const std::array<std::pair<int, int>, 4> q{ { { i, k }, { i, (k + 1) % N }, { i + 1, (k + 1) % N }, { i + 1, k } } };
                take(mats[i], q);
            }
        };
        each([&](int mat, const auto& q) {
            const Vec a = at(q[0].first, q[0].second), b = at(q[1].first, q[1].second), c = at(q[2].first, q[2].second), e = at(q[3].first, q[3].second);
            const Vec n1 = cross(a, b, c), n2 = cross(a, c, e);
            Vec n{ n1[0] + n2[0], n1[1] + n2[1], n1[2] + n2[2] };
            const float len = length(n[0], n[1], n[2]) + 1e-9f;
            for (auto& [i, k] : q) for (int j = 0; j < 3; j++) normals[{ mat, i, k }][j] += n[j] / len;
        });
        Part out;
        each([&](int mat, const auto& q) {
            Face f{ 0x35, {}, mat, 0xFFFF };
            for (auto& [i, k] : q) {
                if (rings[i].rx < 0.1f && !f.p.empty() && f.p.back().at == at(i, k)) continue;
                const Vec n = normals[{ mat, i, k }];
                const float len = length(n[0], n[1], n[2]) + 1e-9f;
                f.p.push_back({ at(i, k), { int8_t(n[0] / len * 127), int8_t(n[1] / len * 127), int8_t(n[2] / len * 127) }, 0, 0 });
            }
            if (f.p.size() == 4 && length(f.p[2].at[0] - f.p[3].at[0], f.p[2].at[1] - f.p[3].at[1], f.p[2].at[2] - f.p[3].at[2]) < 0.05f) f.p.pop_back();
            if (f.p.size() == 3) f.kind = 0x16;
            if (side(f) * way < 0) std::reverse(f.p.begin(), f.p.end());
            out.push_back(f);
        });
        return out;
    }

    // (user) What closes a hat from below: MP2's are open there, where Luigi's hair fills them, and past Waluigi's head one
    // saw through. From the hat's rim (the edges only one face has, of its biggest piece) to a point inside the head.
    inline Part lining(const Part& hat, int mat) {
        std::map<Vec, Vec> up;
        const auto root = [&up](Vec v) { while (up.count(v) && up[v] != v) v = up[v]; return v; };
        for (const Face& f : hat) for (const Point& p : f.p) { const Vec a = root(p.at), b = root(f.p[0].at); up[a] = b; if (!up.count(b)) up[b] = b; }
        std::map<Vec, int> size;
        for (const Face& f : hat) size[root(f.p[0].at)]++;
        Vec most{}; int n = 0;
        for (const auto& [v, k] : size) if (k > n) { n = k; most = v; }
        std::set<std::pair<Vec, Vec>> edges;
        const auto each = [&](auto&& take) {
            for (const Face& f : hat) if (root(f.p[0].at) == most) for (size_t k = 0; k < f.p.size(); k++) {
                const Vec a = f.p[k].at, b = f.p[(k + 1) % f.p.size()].at;
                if (a != b) take(a, b);
            }
        };
        each([&](const Vec& a, const Vec& b) { edges.insert({ a, b }); });
        const Vec middle{ 0, 10, 0 };
        Part out;
        each([&](const Vec& a, const Vec& b) {
            if (edges.count({ b, a })) return;
            Vec c = cross(b, a, middle);
            const float len = length(c[0], c[1], c[2]) + 1e-9f, way = winding(hat);
            Face f{ 0x16, {}, mat, 0xFFFF };
            for (const Vec& v : { b, a, middle }) f.p.push_back({ v, { int8_t(way * c[0] / len * 127), int8_t(way * c[1] / len * 127), int8_t(way * c[2] / len * 127) }, 0, 0 });
            out.push_back(f);
        });
        return out;
    }

    enum { Western = 1, Pirate, Horror, Space, Mystery };

    // Daisy in Peach's: `m` MP3's Daisy (high or low), `own` her high one, `o` MP2's Peach in that costume.
    inline bool daisy(Model& m, const Model& own, const Model& o, int costume) {
        const std::string head = "C002_000b-bmerge10_1", torso = "C002_000b-cone7_1_1_1_1_1", skirt = "C002_000b-skirt_1", sleeves[2] = { "C002_000b-bmerge13_1", "C002_000b-bmerge15_1" };
        const Rgb yellow{ 240, 203, 18 }, orange{ 240, 122, 16 };
        for (const Model* x : { static_cast<const Model*>(&m), &own, &o }) for (const std::string& n : { head, torso, skirt, sleeves[0], sleeves[1] }) if (!x->parts.count(n)) return false;
        Wardrobe w{ m, o, [=](Rgb c) -> Rgb {
            const auto [r, g, b] = c;
            float h, l, s; hls(c, h, l, s);
            if (std::abs(r - 253) < 14 && g > 120 && g < 200 && std::abs(b - g) < 34 && r - g > 50) return times(g > 170 || r > 240 ? Rgb{ 254, 174, 130 } : Rgb{ 240, 160, 118 }, r / 253.0f); // skin
            if (s > 0.35f && h > 0.80f && h < 0.97f) return l > 0.62f ? times(yellow, std::min(1.0f, l / 0.72f)) : times(orange, std::min(1.0f, l / 0.5f)); // pinks
            if (costume == Space && s > 0.6f && (h < 0.03f || h > 0.97f)) return times(orange, std::min(1.0f, l / 0.5f)); // (the star's red)
            return c;
        }, {}, {} };
        for (const std::string& n : { torso, skirt, sleeves[0], sleeves[1] }) m.parts[n] = w.bring(o.parts.at(n), same);
        if (costume == Space) return true; // her crown stays on
        // (user) Bare elbows but in space: the arm below each sleeve has a band of the picture's white across it, skin now.
        Wardrobe bare{ m, o, [&w](Rgb c) -> Rgb { return std::min({ c[0], c[1], c[2] }) > 150 && std::max({ c[0], c[1], c[2] }) - std::min({ c[0], c[1], c[2] }) < 40 ? Rgb{ 251, 172, 128 } : w.recolor(c); }, {}, {} };
        for (const std::string& n : sleeves) {
            const Part& from = o.parts.at(n);
            const auto arm = [](const Face& f) { return low(f, 1) < -15; };
            Part sleeve, below;
            for (const Face& f : from) (arm(f) ? below : sleeve).push_back(f);
            m.parts[n] = w.bring(sleeve, same);
            const Part skin = bare.bring(below, same);
            m.parts[n].insert(m.parts[n].end(), skin.begin(), skin.end());
        }
        // (user) The hair down her back swings from the top of her head by itself, and its top corners came up through the
        // hats' brims: they are close to where it hangs from now, inside her head however it swings.
        if (m.parts.count("C002_000b-cone7_2_1")) for (Face& f : m.parts["C002_000b-cone7_2_1"]) for (Point& p : f.p) {
            auto& [x, y, z] = p.at;
            if (y > -8) { x *= 0.7f; y -= 8; z = std::max(z, -11.0f); }
            else if (y > -25 && z < -15) { y -= 6; z = -17; }
        }
        Part& hers = m.parts[head];
        // Off with the crown: whatever hangs together above her hair.
        std::map<std::array<int, 3>, int> set;
        std::vector<int> join;
        const std::function<int(int)> find = [&](int x) { return join[x] == x ? x : join[x] = find(join[x]); };
        const auto key = [&](const Vec& p) {
            const auto [it, fresh] = set.insert({ { int(std::lround(p[0] * 50)), int(std::lround(p[1] * 50)), int(std::lround(p[2] * 50)) }, int(join.size()) });
            if (fresh) join.push_back(int(join.size()));
            return it->second;
        };
        for (const Face& f : hers) { const int a = key(f.p[0].at); for (const Point& p : f.p) join[find(key(p.at))] = find(a); }
        std::map<int, float> lowest;
        for (const Face& f : hers) { const int g = find(key(f.p[0].at)); lowest[g] = std::min(lowest.count(g) ? lowest[g] : 1e9f, low(f, 1)); }
        hers.erase(std::remove_if(hers.begin(), hers.end(), [&](const Face& f) { return lowest[find(key(f.p[0].at))] > 24; }), hers.end());
        if (costume == Horror) {
            const float way = winding(hers);
            const int hat = m.material({ 74, 40, 128 }), under = m.material({ 44, 22, 84 }), band = m.material(orange);
            const Part made = lathe({ { 0, 24, 1, 20, 21, 0 }, { 0, 24, 1, 41, 42, -2.5f }, { 0, 26, 1, 41, 42, -2.5f }, { 0, 29, 0, 22, 23, 0 }, { 0, 37, -1, 18.5f, 19, 0 }, { 0, 38, -1, 17, 17.5f, 0 },
                { 1, 52, -4, 11.5f, 12, -1 }, { 4, 63, -9, 6.5f, 7, -2.5f }, { 11, 69, -15, 3.4f, 3.6f, -2.5f }, { 20, 68, -19, 0.01f, 0.01f, 0 } }, { under, hat, hat, band, band, hat, hat, hat, hat }, way);
            hers.insert(hers.end(), made.begin(), made.end());
            // Her flower on the band: half of it is drawn on her earring (two faces a side, a picture of 16 by 32).
            int flower = -1;
            for (const Face& f : own.parts.at(head)) {
                const int pic = own.picture(f);
                if (pic >= 0 && high(f, 1) < 9 && low(f, 1) < -4 && high(f, 0) < -7 && own.pics.at(pic).first.size() > 17 && g16(own.pics.at(pic).first, 5) == 16) flower = pic;
            }
            if (flower >= 0) {
                const int tex = m.take(own, flower, nullptr);
                const float S = 7.5f, a = 0.03f, b = 0.97f;
                for (int k : { -1, 1 }) {
                    Face f{ 0x35, {}, 0, tex };
                    f.p = { { { 0, 33.5f - S, 24.2f }, { 0, 10, 126 }, b, b }, { { k * S, 33.5f - S, 24.0f }, { 0, 10, 126 }, a, b }, { { k * S, 33.5f + S, 21.4f }, { 0, 10, 126 }, a, a }, { { 0, 33.5f + S, 21.6f }, { 0, 10, 126 }, b, a } };
                    if (side(f) * way < 0) std::reverse(f.p.begin(), f.p.end());
                    hers.push_back(f);
                }
            }
            return true;
        }
        std::map<int, int> seen; // the face's picture is the one most seen low on Peach's head
        for (const Face& f : o.parts.at(head)) if (o.picture(f) >= 0 && low(f, 1) < 8) seen[o.picture(f)]++;
        int face = -1;
        for (auto& [pic, n] : seen) if (face < 0 || n > seen[face]) face = pic;
        Part hat;
        for (const Face& f : o.parts.at(head)) if (o.picture(f) >= 0 && o.picture(f) != face && low(f, 1) > 14) hat.push_back(f); // (the safari hat's brim is lowest behind)
        const Part on = w.bring(hat, [costume](Vec p) -> Vec { return costume == Pirate ? Vec{ p[0] * 1.12f, p[1] + 5, p[2] * 1.14f } : costume == Mystery ? Vec{ p[0] * 1.07f, p[1] - 2, p[2] * 1.05f } : Vec{ p[0] * 1.04f, p[1], p[2] * 1.04f }; });
        // (user) Her hair is wider and higher than Peach's and came through: under the hat it lies flat, and under the safari
        // hat it fills it to the rim, as Peach's does, whose rim's corners these are.
        for (Face& f : hers) for (Point& p : f.p) {
            auto& [x, y, z] = p.at;
            if (y <= 25) continue;
            if (costume == Mystery) {
                const float side = x > 3 ? 1.0f : x < -3 ? -1.0f : 0.0f;
                if (side == 0) p.at = z > 10 ? Vec{ 0, 31.4f, 25.0f } : z < -5 ? Vec{ 0, 18, -15.5f } : Vec{ 0, 30, 5 };
                else p.at = z > 0 ? Vec{ side * 16.0f, 28.6f, 14.8f } : Vec{ side * 17.2f, 23.0f, -8.0f };
            } else if (z < 10) { y = 25 + (y - 25) * 0.4f; x *= 0.75f; if (z < 0) z *= 0.8f; }
        }
        const Part in = lining(on, m.material(costume == Western ? Rgb{ 70, 38, 20 } : costume == Pirate ? Rgb{ 8, 14, 84 } : Rgb{ 132, 128, 100 }));
        hers.insert(hers.end(), on.begin(), on.end());
        hers.insert(hers.end(), in.begin(), in.end());
        return true;
    }

    // Part of a picture upside down.
    inline void flip(Bytes& b, int x0, int x1, int y0, int y1) {
        const int w = g16(b, 5), h = g16(b, 7), bits = int(b.size()) - 17 < w * h ? 4 : 8, row = w * bits / 8;
        if (x1 > w || y1 > h || 17 + size_t(row) * h > b.size()) return;
        const Bytes from = b;
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
            const uint8_t q = from[17 + (y0 + y1 - 1 - y) * row + x * bits / 8];
            uint8_t& to = b[17 + y * row + x * bits / 8];
            const uint8_t v = bits == 8 ? q : x & 1 ? q & 15 : q >> 4;
            to = bits == 8 ? v : x & 1 ? uint8_t((to & 240) | v) : uint8_t((to & 15) | v << 4);
        }
    }

    // Waluigi in Luigi's: `m` MP3's Waluigi (high, medium or low), `o` MP2's Luigi (high) in that costume.
    inline bool waluigi(Model& m, Model& o, int costume) {
        const std::string P = "c001_000-", head = P + "atama_2";
        const Rgb purple{ 92, 30, 176 }, black{ 26, 24, 44 }, night{ 38, 26, 66 }, skin{ 225, 149, 86 };
        const char* clothes[7] = { "karada_1", "hidari_sune1", "hidari_asi1", "hidari_sune2", "hidari_asi2", "migi_ude2_2", "migi_ude2_3" };
        for (const char* n : clothes) if (!m.parts.count(P + n) || !o.parts.count(P + n)) return false;
        for (const char* n : { "atama_2", "cube2", "cube3", "migi-te2_2", "migi-te2_3" }) if (!m.parts.count(P + n)) return false;
        if (costume == Western && o.pics.count(29)) flip(o.pics[29].first, 43, 64, 46, 63);
        if (costume == Mystery && o.pics.count(32)) flip(o.pics[32].first, 0, 32, 0, 26);
        Wardrobe w{ m, o, [=](Rgb c) -> Rgb {
            const auto [r, g, b] = c;
            float h, l, s; hls(c, h, l, s);
            if (r > 245 && g > 170 && g < 205 && b > 115 && b < 150) return skin;
            if (r > g && g > b && h > 0.04f && h < 0.09f && l > 0.6f && s > 0.5f) return times(skin, r / 253.0f);
            if (s > 0.35f && h > 0.22f && h < 0.45f) return times(costume == Horror ? night : purple, std::min(1.25f, l / 0.29f)); // Luigi's green
            if (s > 0.35f && h > 0.55f && h < 0.72f && (costume == Western || costume == Pirate)) return times(black, std::min(1.6f, 0.5f + l)); // his blue
            return c;
        }, {}, {} };
        const auto box = [](const Part& part, Vec& a, Vec& b) {
            a = { 1e9f, 1e9f, 1e9f }; b = { -1e9f, -1e9f, -1e9f };
            for (const Face& f : part) for (int k = 0; k < 3; k++) { a[k] = std::min(a[k], low(f, k)); b[k] = std::max(b[k], high(f, k)); }
        };
        for (const char* n : clothes) {
            Vec a, b, c, e;
            box(m.parts[P + n], a, b); box(o.parts.at(P + n), c, e);
            m.parts[P + n] = w.bring(o.parts.at(P + n), [&](Vec p) -> Vec { for (int k = 0; k < 3; k++) p[k] = a[k] + (p[k] - c[k]) * (b[k] - a[k]) / std::max(0.01f, e[k] - c[k]); return p; });
        }
        // His clothes' picture is 64 by 64: the cap is from 46 down.
        const auto cloth = [&m](const Face& f) { const int pic = m.picture(f); return pic == 29; };
        const auto down = [](const Face& f) { float v = 0; for (const Point& p : f.p) v += p.v; return v / f.p.size() * 64; };
        // (the gloves' white is the same picture's: the badge on the cap)
        const auto white = [&m](const Face& f) {
            const auto& [bmp, pal] = m.pics.at(29);
            float u = 0, v = 0;
            for (const Point& p : f.p) { u += p.u / f.p.size(); v += p.v / f.p.size(); }
            const int w = g16(bmp, 5), h = g16(bmp, 7), x = std::clamp(int(u * w), 0, w - 1), y = std::clamp(int(v * h), 0, h - 1);
            const bool four = int(bmp.size()) - 17 < w * h;
            const size_t at = 17 + (four ? (size_t(y) * w + x) / 2 : size_t(y) * w + x);
            if (at >= bmp.size()) return false;
            const int c = !four ? bmp[at] : x & 1 ? bmp[at] & 15 : bmp[at] >> 4;
            return size_t(4 + 4 * c) < pal.size() && pal[4 + 4 * c] > 200;
        };
        const auto paint = [&](const char* n, Rgb c, bool all) {
            const int mat = m.material(c);
            for (Face& f : m.parts[P + n]) if (cloth(f) && (all || !white(f))) { f.tex = 0xFFFF; f.mat = mat; }
        };
        if (costume == Horror || costume == Space) for (const char* n : { "cube2", "cube3" }) paint(n, costume == Horror ? Rgb{ 66, 40, 170 } : Rgb{ 28, 26, 34 }, true);
        if (costume == Horror || costume == Space || costume == Mystery) for (const char* n : { "migi-te2_2", "migi-te2_3" }) paint(n, costume == Horror ? night : costume == Space ? Rgb{ 236, 236, 240 } : skin, false);
        if (costume == Space) return true; // his own cap
        // The cap becomes the top of his head, under the hat, and his ears' tips go below the brim.
        const int bare = m.material(skin), hair = m.material({ 93, 59, 0 });
        for (Face& f : m.parts[head]) {
            if (cloth(f) && down(f) >= 46) {
                float z = 0; for (const Point& p : f.p) z += p.at[2];
                f.tex = 0xFFFF; f.mat = z / f.p.size() > 6 ? bare : hair;
                for (Point& p : f.p) {
                    auto& [x, y, zz] = p.at;
                    x *= 0.93f; if (y > 23) y = zz > 0 ? 23 + (y - 23) * 0.25f : 22; zz = zz > 0 ? std::min(zz, 16.5f) : zz * 0.85f;
                }
            } else if (m.picture(f) == 30 && std::max(high(f, 0), -low(f, 0)) > 19) {
                for (Point& p : f.p) if (p.at[1] > 18 && std::fabs(p.at[0]) > 12) p.at[1] = 18 + (p.at[1] - 18) * 0.15f;
            }
        }
        const int face = costume == Western || costume == Horror ? 30 : 31;
        const float up = costume == Western ? -3.0f : costume == Horror ? -4.0f : costume == Mystery ? -2.0f : -1.0f;
        Part hat;
        for (const Face& f : o.parts.at(head)) if (o.picture(f) >= 0 && o.picture(f) != face) hat.push_back(f);
        const Part on = w.bring(hat, [up](Vec p) -> Vec { return { p[0] * 0.98f, p[1] + up, p[2] }; });
        Part& his = m.parts[head];
        his.insert(his.end(), on.begin(), on.end());
        const Part in = lining(on, m.material(costume == Western ? Rgb{ 70, 38, 20 } : costume == Pirate ? Rgb{ 20, 18, 34 } : costume == Horror ? Rgb{ 26, 18, 46 } : Rgb{ 132, 128, 100 }));
        his.insert(his.end(), in.begin(), in.end());
        return true;
    }

    // The model of Waluigi (6) or Daisy (7) in a costume (1..5), kind 0 high, 1 medium, 2 low; empty if it can't be made. read(game, dir, file).
    inline Bytes made(int chr, int costume, int kind, const std::function<Bytes(int, int, int)>& read) {
        Model m(chr == 6 ? read(3, 8, kind == 0 ? 0xA0 : kind == 1 ? 0xA1 : 0xA2) : read(3, 9, kind == 0 ? 0 : kind == 1 ? 1 : 3)), o(read(2, chr == 6 ? 3 : 7, 0xD5 + 2 * (costume - 1)));
        if (!m.ok || !o.ok) return {};
        m.tag = "mpu" + std::to_string(chr) + std::to_string(costume) + std::to_string(kind) + "_";
        if (chr == 6) return waluigi(m, o, costume) ? m.write() : Bytes{};
        const Model own(read(3, 9, 0));
        return own.ok && daisy(m, own, o, costume) ? m.write() : Bytes{};
    }

    // The Yoshi of MP1's Yoshi's Tongue Meeting (its file 0x1A, 4) with the hat of one of MP2's costumes, for a player who is
    // Yoshi in it: his head there and MP2's face the same way about the same point and are of a size. His boots too, and Space
    // Land's white suit, which has no hat.
    inline Bytes tongue_yoshi(int costume, const std::function<Bytes(int, int, int)>& read) {
        static const int first[6] = { 0, 109, 105, 0, 0, 0 }, count[6] = { 0, 11, 18, 26, 0, 30 }; // the hat's faces in the head
        if (costume < 1 || costume > 5) return {};
        Model m(read(1, 0x1A, 4)), o(read(2, 4, 0xD5 + 2 * (costume - 1)));
        const auto head = m.parts.find("c003_sita-head"), worn = o.parts.find("c003_000-head_1");
        if (!m.ok || !o.ok || head == m.parts.end() || worn == o.parts.end() || worn->second.size() < size_t(first[costume] + count[costume])) return {};
        m.tag = "mpuy" + std::to_string(costume) + "_";
        const auto paint = [&m](const char* part, float below, float above, Rgb c) { // the faces of a part between two heights
            const auto at = m.parts.find(part);
            const int mat = m.material(c);
            if (at != m.parts.end()) for (Face& f : at->second) if (high(f, 1) <= below && high(f, 1) > above) { f.tex = 0xFFFF; f.mat = mat; }
        };
        const char *legs = "c003_sita-obj4", *arms = "c003_sita-bmerge6";
        if (costume >= 3) paint(legs, -22, -100, costume == 3 ? Rgb{ 112, 72, 168 } : costume == 4 ? Rgb{ 28, 26, 34 } : Rgb{ 122, 46, 10 });
        if (costume == 4) { paint(legs, 100, -22, { 236, 236, 240 }); paint(arms, 100, -20, { 236, 236, 240 }); return m.write(); }
        Wardrobe w{ m, o, [](Rgb c) { return c; }, {}, {} };
        const auto from = worn->second.begin() + first[costume];
        // (his head there leans back: the hat is tipped forward to sit on top of it)
        const float c = cosine(0.7f), s = sine(0.7f);
        Part on = w.bring(Part(from, from + count[costume]), [c, s](Vec p) -> Vec { const float y = p[1] - 46; return { p[0], 49 + y * c - p[2] * s, 4 + y * s + p[2] * c }; });
        for (Face& f : on) for (Point& p : f.p) {
            const float y = p.n[1], z = p.n[2];
            p.n[1] = int8_t(std::clamp(std::lround(y * c - z * s), -127l, 127l)); p.n[2] = int8_t(std::clamp(std::lround(y * s + z * c), -127l, 127l));
        }
        head->second.insert(head->second.end(), on.begin(), on.end());
        return m.write();
    }
}
