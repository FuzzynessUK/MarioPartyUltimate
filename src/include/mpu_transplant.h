// Mario Party Ultimate: Waluigi and Daisy in the models a minigame has of its own, a character already in or on something
// (a car, a tank, a penguin's suit, a hand with a flag). The games made them of the characters' own parts: Luigi's (or
// Peach's) head in the car is his model's head, the same faces with the same texture places, moved. So each part of the
// stand-in's own models is looked for in the minigame's model, how it was moved is worked out from its corners, and the
// same part of Waluigi's (Daisy's) model is put there, moved the same way. What is left in Luigi's green (Peach's pink)
// is made purple (orange-yellow). Made from the player's own ROMs as the helper starts.
//
// A model ("FORM", "HBIN"): chunks of id, size, data, padded to even. OBJ1: objects by number (0x3A a mesh: its first
// face and their count); VTX1: corners (place, normal); FAC1: faces (corners, material, texture); MAT1/COL1 colours;
// ATR1 textures by picture number; BMP1/PAL1 pictures; STRG names by number, of objects and pictures alike.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace mpu_transplant {
    using Bytes = std::vector<uint8_t>;
    using V3 = std::array<float, 3>;

    inline uint16_t g16(const Bytes& b, size_t i) { return i + 2 <= b.size() ? (uint16_t)((b[i] << 8) | b[i + 1]) : 0; }
    inline uint32_t g32(const Bytes& b, size_t i) { return ((uint32_t)g16(b, i) << 16) | g16(b, i + 2); }
    inline float gf(const Bytes& b, size_t i) { uint32_t v = g32(b, i); float f; memcpy(&f, &v, 4); return f; }
    inline void p16(Bytes& b, uint32_t v) { b.push_back((uint8_t)(v >> 8)); b.push_back((uint8_t)v); }
    inline void p32(Bytes& b, uint32_t v) { p16(b, v >> 16); p16(b, v & 0xFFFF); }
    inline void pf(Bytes& b, float f) { uint32_t v; memcpy(&v, &f, 4); p32(b, v); }
    inline void s16(Bytes& b, size_t i, uint32_t v) { b[i] = (uint8_t)(v >> 8); b[i + 1] = (uint8_t)v; }

    struct Corner { uint16_t v; int16_t mat; float s, t; };
    struct Face { uint8_t type; std::vector<Corner> c; int16_t mat, tex; uint8_t end; };
    struct Vertex { V3 p; std::array<int8_t, 3> n; };
    struct Mesh { std::string name; size_t at; int first, count, number; }; // at: of `first` in OBJ1's data, 0 for one put together
    struct Joint { int number; std::vector<int> kids; std::array<float, 9> pose; };
    struct Chunk { uint32_t id; Bytes d; };
    struct Model {
        Bytes head; // "FORM", size, "HBIN"
        std::vector<Chunk> chunks;
        std::vector<std::string> names;
        std::vector<Vertex> v;
        std::vector<Face> f;
        std::vector<Mesh> meshes;
        std::vector<Joint> joints;
        uint16_t v_word = 1, f_word = 3;
        uint32_t f_long = 0;
        float scale = 1;
        bool ok = false;
        Chunk* find(uint32_t id, int number = -1) {
            for (Chunk& c : chunks) if (c.id == id && (number < 0 || g16(c.d, 0) == number)) return &c;
            return nullptr;
        }
        const Chunk* find(uint32_t id, int number = -1) const { return const_cast<Model*>(this)->find(id, number); }
        std::string name(int number) const { return number >= 0 && number < (int)names.size() ? names[number] : std::string(); }
        // The picture number of a texture of ATR1's.
        int picture(int tex) const {
            const Chunk* a = find(0x41545231);
            return a && tex >= 0 && tex < g16(a->d, 0) ? g16(a->d, 2 + 13 * tex + 10) : -1;
        }
    };
    constexpr uint32_t OBJ1 = 0x4F424A31, VTX1 = 0x56545831, FAC1 = 0x46414331, COL1 = 0x434F4C31, MAT1 = 0x4D415431,
                       ATR1 = 0x41545231, BMP1 = 0x424D5031, PAL1 = 0x50414C31, STRG = 0x53545247;

    // A part's name as the games' models have it, without the numbers an artist's copy of it was given:
    // "c001_000-atama_2" and "kyara-atama_4" are atama, "c002_000-bmerge10_3_1" bmerge10.
    inline std::string part_name(std::string n) {
        if (n.compare(0, 7, "pengin-") == 0 && n.compare(7, 5, "atama") != 0) return n; // a suit's body is not the character's
        const size_t dash = n.find('-');
        if (dash != std::string::npos) n = n.substr(dash + 1);
        static const char* const known[] = { "atama", "karada", "migi_ude2_2", "migi_ude2_3", "migi-te2_2", "migi-te2_3", "hidari_asi1",
            "hidari_asi2", "hidari_sune1", "hidari_sune2", "cube2", "cube3", "cone7_1", "cone7_2", "cone7_3", "bmerge10", "bmerge13",
            "bmerge14", "bmerge15", "bmerge16", "skirt", "octa2", "octa3", "cyl1_5" };
        for (const char* k : known) {
            const size_t len = strlen(k);
            if (n.compare(0, len, k) == 0 && (n.size() == len || n[len] == '_')) return k;
        }
        return n;
    }

    inline Model read(const Bytes& b) {
        Model m;
        if (b.size() < 12 || g32(b, 0) != 0x464F524D) return m;
        m.head.assign(b.begin(), b.begin() + 12);
        for (size_t at = 12; at + 8 <= b.size();) {
            uint32_t id = g32(b, at), n = g32(b, at + 4);
            if (n > b.size() || at + 8 + n > b.size()) return m;
            m.chunks.push_back({ id, Bytes(b.begin() + at + 8, b.begin() + at + 8 + n) });
            at += 8 + n + (n & 1);
        }
        const Chunk *o = m.find(OBJ1), *v = m.find(VTX1), *f = m.find(FAC1), *s = m.find(STRG);
        if (!o || !v || !f || !s) return m;
        {
            int n = g16(s->d, 0);
            size_t at = 2 + (size_t)n;
            for (int i = 0; i < n; i++) {
                size_t len = s->d[2 + i];
                if (at + len > s->d.size()) return m;
                m.names.emplace_back(s->d.begin() + at, s->d.begin() + at + len);
                at += len;
            }
        }
        for (size_t at = 4; at + 5 <= o->d.size();) {
            size_t size = g16(o->d, at);
            if (o->d[at + 2] == 0x3D) {
                Joint j{ g16(o->d, at + 3), {}, {} };
                const int kids = g16(o->d, at + 5);
                for (int k = 0; k < kids; k++) j.kids.push_back(g16(o->d, at + 7 + 2 * k));
                for (int k = 0; k < 9; k++) j.pose[k] = gf(o->d, at + 7 + 2 * kids + 4 * k);
                m.joints.push_back(j);
            }
            if (o->d[at + 2] == 0x3A && size >= 8) m.meshes.push_back({ part_name(m.name(g16(o->d, at + 3))), at + 6, g16(o->d, at + 6), g16(o->d, at + 8), g16(o->d, at + 3) });
            at += 2 + size;
        }
        int n = g16(v->d, 0);
        m.v_word = g16(v->d, 2);
        m.scale = gf(v->d, 4);
        if (v->d.size() < 8 + 9 * (size_t)n) return m;
        for (int i = 0; i < n; i++) {
            size_t at = 8 + 9 * (size_t)i;
            Vertex x;
            for (int k = 0; k < 3; k++) { x.p[k] = (int16_t)g16(v->d, at + 2 * k) * m.scale; x.n[k] = (int8_t)v->d[at + 6 + k]; }
            m.v.push_back(x);
        }
        n = g16(f->d, 0);
        m.f_word = g16(f->d, 2);
        m.f_long = g32(f->d, 4);
        size_t at = 8;
        for (int i = 0; i < n; i++) {
            if (at >= f->d.size()) return m;
            Face x;
            x.type = f->d[at++];
            const int corners = x.type == 0x35 ? 4 : x.type == 0x16 || x.type == 0x30 ? 3 : 0;
            if (corners == 0 || at + 12 * corners + 5 > f->d.size()) return m;
            for (int k = 0; k < corners; k++, at += 12) x.c.push_back({ g16(f->d, at), (int16_t)g16(f->d, at + 2), gf(f->d, at + 4), gf(f->d, at + 8) });
            x.mat = (int16_t)g16(f->d, at);
            x.tex = (int16_t)g16(f->d, at + 2);
            x.end = f->d[at + 4];
            at += 5;
            m.f.push_back(x);
        }
        for (const Mesh& q : m.meshes) if (q.first + q.count > (int)m.f.size()) return m;
        for (const Face& x : m.f) for (const Corner& c : x.c) if (c.v >= m.v.size()) return m;
        m.ok = true;
        return m;
    }

    inline Bytes write(Model& m) {
        for (Chunk& c : m.chunks) {
            if (c.id == OBJ1) {
                for (const Mesh& q : m.meshes) if (q.at != 0) { s16(c.d, q.at, q.first); s16(c.d, q.at + 2, q.count); }
            } else if (c.id == VTX1) {
                float most = 0;
                for (const Vertex& x : m.v) for (float p : x.p) most = std::max(most, std::fabs(p));
                float scale = most > m.scale * 32000 ? most / 32000 : m.scale;
                c.d.clear();
                p16(c.d, (uint32_t)m.v.size()); p16(c.d, m.v_word); pf(c.d, scale);
                for (const Vertex& x : m.v) {
                    for (float p : x.p) p16(c.d, (uint16_t)(int16_t)std::lround(p / scale));
                    for (int8_t n : x.n) c.d.push_back((uint8_t)n);
                }
            } else if (c.id == FAC1) {
                c.d.clear();
                p16(c.d, (uint32_t)m.f.size()); p16(c.d, m.f_word); p32(c.d, m.f_long);
                for (const Face& x : m.f) {
                    c.d.push_back(x.type);
                    for (const Corner& k : x.c) { p16(c.d, k.v); p16(c.d, (uint16_t)k.mat); pf(c.d, k.s); pf(c.d, k.t); }
                    p16(c.d, (uint16_t)x.mat); p16(c.d, (uint16_t)x.tex); c.d.push_back(x.end);
                }
            } else if (c.id == STRG) {
                c.d.clear();
                p16(c.d, (uint32_t)m.names.size());
                for (const std::string& s : m.names) c.d.push_back((uint8_t)s.size());
                for (const std::string& s : m.names) c.d.insert(c.d.end(), s.begin(), s.end());
            }
        }
        Bytes out = m.head;
        for (const Chunk& c : m.chunks) {
            p32(out, c.id); p32(out, (uint32_t)c.d.size());
            out.insert(out.end(), c.d.begin(), c.d.end());
            if (c.d.size() & 1) out.push_back(0);
        }
        const uint32_t size = (uint32_t)out.size() - 8;
        for (int i = 0; i < 4; i++) out[4 + i] = (uint8_t)(size >> (24 - 8 * i));
        return out;
    }

    // How a part was moved: place = a * old + b, from its corners before and after (least squares); false if they do not
    // fit it, or lie in a plane.
    struct Move { float a[3][3], b[3]; };
    inline bool moved(const std::vector<std::pair<V3, V3>>& pairs, Move& out) {
        if (pairs.size() < 4) return false;
        double c0[3] = {}, c1[3] = {}, xx[3][3] = {}, yx[3][3] = {};
        for (auto& [p, q] : pairs) for (int i = 0; i < 3; i++) { c0[i] += p[i] / pairs.size(); c1[i] += q[i] / pairs.size(); }
        for (auto& [p, q] : pairs) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
            xx[i][j] += (p[i] - c0[i]) * (p[j] - c0[j]);
            yx[i][j] += (q[i] - c1[i]) * (p[j] - c0[j]);
        }
        auto& m = xx;
        double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
                     m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        double size = (m[0][0] + m[1][1] + m[2][2]) / 3;
        if (size <= 0 || det < size * size * size * 1e-5) return false;
        double inv[3][3];
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
            int a = (j + 1) % 3, b = (j + 2) % 3, c = (i + 1) % 3, d = (i + 2) % 3;
            inv[i][j] = (m[a][c] * m[b][d] - m[a][d] * m[b][c]) / det;
        }
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) { double s = 0; for (int k = 0; k < 3; k++) s += yx[i][k] * inv[k][j]; out.a[i][j] = (float)s; }
            out.b[i] = (float)(c1[i] - out.a[i][0] * c0[0] - out.a[i][1] * c0[1] - out.a[i][2] * c0[2]);
        }
        double off = 0, all = 0;
        for (auto& [p, q] : pairs) for (int i = 0; i < 3; i++) {
            double e = out.a[i][0] * p[0] + out.a[i][1] * p[1] + out.a[i][2] * p[2] + out.b[i] - q[i];
            off += e * e;
            all += (q[i] - c1[i]) * (q[i] - c1[i]);
        }
        return all > 0 && off < all * 0.002;
    }

    using M4 = std::array<std::array<float, 4>, 3>;
    inline M4 of_pose(const std::array<float, 9>& t) {
        const float d = 3.14159265f / 180;
        const float cx = std::cos(t[3] * d), sx = std::sin(t[3] * d), cy = std::cos(t[4] * d), sy = std::sin(t[4] * d), cz = std::cos(t[5] * d), sz = std::sin(t[5] * d);
        return { { { cz * cy * t[6], (cz * sy * sx - sz * cx) * t[7], (cz * sy * cx + sz * sx) * t[8], t[0] },
                   { sz * cy * t[6], (sz * sy * sx + cz * cx) * t[7], (sz * sy * cx - cz * sx) * t[8], t[1] },
                   { -sy * t[6], cy * sx * t[7], cy * cx * t[8], t[2] } } };
    }
    inline M4 times(const M4& a, const M4& b) {
        M4 o{};
        for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) {
            for (int k = 0; k < 3; k++) o[i][j] += a[i][k] * b[k][j];
            if (j == 3) o[i][j] += a[i][3];
        }
        return o;
    }
    inline M4 inverse(const M4& m) {
        M4 o{};
        const float det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
            const int a = (j + 1) % 3, b = (j + 2) % 3, c = (i + 1) % 3, d = (i + 2) % 3;
            o[i][j] = (m[a][c] * m[b][d] - m[a][d] * m[b][c]) / det;
        }
        for (int i = 0; i < 3; i++) o[i][3] = -(o[i][0] * m[0][3] + o[i][1] * m[1][3] + o[i][2] * m[2][3]);
        return o;
    }
    // Several parts as one mesh `name`, as they stand in the model's own pose, seen from the first one's joint.
    inline void together(Model& m, const char* name, const std::vector<const char*>& parts) {
        if (!m.ok) return;
        auto place = [&](int mesh, M4& out) {
            M4 at = of_pose({ 0, 0, 0, 0, 0, 0, 1, 1, 1 });
            bool any = false;
            for (int n = mesh, turns = 0; turns < 40; turns++) {
                const Joint* up = nullptr;
                for (const Joint& j : m.joints) if (std::find(j.kids.begin(), j.kids.end(), n) != j.kids.end()) up = &j;
                if (!up) break;
                at = times(of_pose(up->pose), at);
                n = up->number;
                any = true;
            }
            out = at;
            return any;
        };
        M4 home{};
        bool first = true;
        Mesh whole{ name, 0, (int)m.f.size(), 0, -1 };
        const std::vector<Mesh> old = m.meshes;
        for (const char* part : parts) for (const Mesh& q : old) {
            if (q.name != part) continue;
            M4 at;
            if (!place(q.number, at)) return;
            if (first) home = inverse(at);
            first = false;
            const M4 to = times(home, at);
            std::vector<int> vertex(m.v.size(), -1);
            for (int i = 0; i < q.count; i++) {
                Face x = m.f[q.first + i];
                for (Corner& c : x.c) {
                    if (vertex[c.v] < 0) {
                        Vertex y = m.v[c.v], z = y;
                        float len = 0, d[3];
                        for (int a = 0; a < 3; a++) {
                            z.p[a] = to[a][0] * y.p[0] + to[a][1] * y.p[1] + to[a][2] * y.p[2] + to[a][3];
                            d[a] = to[a][0] * y.n[0] + to[a][1] * y.n[1] + to[a][2] * y.n[2];
                            len += d[a] * d[a];
                        }
                        len = std::sqrt(len);
                        for (int a = 0; a < 3 && len > 0; a++) z.n[a] = (int8_t)std::lround(d[a] / len * 126);
                        vertex[c.v] = (int)m.v.size();
                        m.v.push_back(z);
                    }
                    c.v = (uint16_t)vertex[c.v];
                }
                m.f.push_back(x);
                whole.count++;
            }
        }
        if (whole.count > 0) m.meshes.push_back(whole);
    }
    inline void wholes(Model& m) {
        together(m, "+head", { "bmerge10", "cone7_2", "cone7_3" });
        together(m, "+head", { "atama" });
        together(m, "+body", { "karada", "hidari_asi1", "hidari_sune1", "cube2", "hidari_asi2", "hidari_sune2", "cube3" });
        together(m, "+arm2", { "migi_ude2_2", "migi-te2_2" });
        together(m, "+arm3", { "migi_ude2_3", "migi-te2_3" });
        together(m, "+body", { "cone7_1", "skirt" });
        together(m, "+arm2", { "bmerge13", "bmerge14" });
        together(m, "+arm3", { "bmerge15", "bmerge16" });
    }

    // The stand-in's models and the character's, each a level of detail (high, medium, low).
    struct Source { Model stand_in, own; };
    struct Found { int level, part, first, count; Move move; };

    // `part` of a stand-in's model at face `at` of the minigame's.
    inline bool here(const Model& t, int at, const Model& s, const Mesh& part, Move& move) {
        std::vector<std::pair<V3, V3>> pairs;
        for (int i = 0; i < part.count; i++) {
            const Face &a = s.f[part.first + i], &b = t.f[at + i];
            if (a.c.size() != b.c.size() || (a.tex >= 0) != (b.tex >= 0)) return false;
            for (size_t k = 0; k < a.c.size(); k++) {
                if (a.tex >= 0 && (std::fabs(a.c[k].s - b.c[k].s) > 0.02f || std::fabs(a.c[k].t - b.c[k].t) > 0.02f)) return false;
                pairs.push_back({ s.v[a.c[k].v].p, t.v[b.c[k].v].p });
            }
        }
        return moved(pairs, move);
    }

    inline void bounds(const Model& m, const Mesh& q, V3& lo, V3& hi) {
        lo = { 1e9f, 1e9f, 1e9f }; hi = { -1e9f, -1e9f, -1e9f };
        for (int i = 0; i < q.count; i++) for (const Corner& c : m.f[q.first + i].c) for (int k = 0; k < 3; k++) {
            lo[k] = std::min(lo[k], m.v[c.v].p[k]); hi[k] = std::max(hi[k], m.v[c.v].p[k]);
        }
    }

    // Luigi's green made purple, Peach's pink orange-yellow, as light as it was.
    inline void recolour(uint8_t* c, bool waluigi) {
        float r = c[0] / 255.0f, g = c[1] / 255.0f, b = c[2] / 255.0f;
        const float hi = std::max({ r, g, b }), lo = std::min({ r, g, b }), d = hi - lo;
        if (hi <= 0 || d < 0.15f * hi) return;
        float h = hi == r ? std::fmod((g - b) / d + 6, 6.0f) : hi == g ? (b - r) / d + 2 : (r - g) / d + 4;
        h *= 60;
        if (waluigi ? (h < 80 || h > 190) : (h < 285 || h > 350)) return;
        const float s = waluigi ? std::min(1.0f, d / hi) : std::min(1.0f, d / hi * 1.6f);
        const float v = waluigi ? std::min(1.0f, hi * 0.95f) : std::min(1.0f, hi * 1.02f);
        h = (waluigi ? 268 : 44) / 60.0f;
        const float x = v * (1 - s), f = h - std::floor(h), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
        if (waluigi) { r = t; g = x; b = v; } else { r = v; g = t; b = x; }
        c[0] = (uint8_t)(r * 255 + 0.5f); c[1] = (uint8_t)(g * 255 + 0.5f); c[2] = (uint8_t)(b * 255 + 0.5f);
    }

    // The minigame's model with every part of the stand-in's the character's; empty if it has none.
    inline Bytes made(const Bytes& file, const std::vector<Source>& sources, bool waluigi, std::string* said = nullptr, bool colours = true) {
        Model t = read(file);
        if (!t.ok) { if (said) *said = "not read"; return {}; }
        if (!t.find(ATR1)) { // no pictures of its own (MP1's Shy Guy Says): the character's come with theirs
            size_t at = 0;
            for (size_t i = 0; i < t.chunks.size(); i++) if (t.chunks[i].id == MAT1) at = i + 1;
            t.chunks.insert(t.chunks.begin() + at, { ATR1, { 0, 0 } });
        }
        std::vector<std::pair<int, Bytes>> palettes; // its own, by number
        for (const Chunk& c : t.chunks) if (c.id == PAL1) palettes.push_back({ g16(c.d, 0), c.d });
        std::vector<char> taken(t.f.size(), 0);
        std::vector<Found> found;
        for (int level = 0; level < (int)sources.size(); level++) {
            const Model& s = sources[level].stand_in;
            for (int p = 0; p < (int)s.meshes.size(); p++) {
                if (s.meshes[p].count < 2 || s.meshes[p].at == 0 || s.meshes[p].name == "item_hook") continue;
                for (const Mesh& q : t.meshes) for (int at = q.first; at + s.meshes[p].count <= q.first + q.count; at++) {
                    bool open = true;
                    for (int i = 0; open && i < s.meshes[p].count; i++) open = !taken[at + i];
                    Move move;
                    if (s.meshes[p].count < 10 && q.name != s.meshes[p].name) continue; // too few faces to be sure
                    if (!open || !here(t, at, s, s.meshes[p], move)) continue;
                    found.push_back({ level, p, at, s.meshes[p].count, move });
                    for (int i = 0; i < s.meshes[p].count; i++) taken[at + i] = 1;
                }
            }
        }
        // A mesh none was found in (or a scrap), of a part's name: another cut of it, or it with the parts on it. It is
        // where the stand-in's own is, box for box.
        // Whether a picture is of the character: by its name (c001l_0_DEF; from Mario Party 1, luigi_kao_DEF, peach_3_DEF).
        auto of_it = [&](const std::string& n) {
            for (const char* w : waluigi ? std::vector<const char*>{ "c001", "lu_", "luigi_", "ng0" } : std::vector<const char*>{ "c002", "peach_", "pe_lod", "ng0" }) {
                if (n.compare(0, strlen(w), w) == 0) return true;
            }
            return false;
        };
        for (Mesh q : t.meshes) {
            int got = 0;
            for (int i = 0; i < q.count; i++) got += taken[q.first + i];
            if (q.count < 4 || got * 5 > q.count) continue;
            // What it carries (a quiver on the back) stays: the faces of other pictures, put after the character's.
            const auto from = t.f.begin() + q.first;
            // A driver in one piece with the car (Bumper Balloon Cars; Slot Car Derby's is "head"): only the faces of the
            // character's pictures.
            int its_own = 0, others = 0;
            bool part = false;
            for (int i = 0; i < q.count; i++) if (const int x = t.f[q.first + i].tex; x >= 0) (of_it(t.name(t.picture(x))) ? its_own : others)++;
            for (const Source& x : sources) for (const Mesh& y : x.stand_in.meshes) part = part || y.name == q.name;
            const bool driver = !part && its_own >= 20 && (others >= 20 || q.name == "head");
            q.count = (int)(std::stable_partition(from, from + q.count, [&](const Face& x) { return x.tex < 0 ? !driver : of_it(t.name(t.picture(x.tex))); }) - from);
            if (q.count < 4) continue;
            std::string want = driver ? "+head" : q.name;
            // The detail whose part is nearest in faces.
            int level = (int)sources.size() - 1, nearest = 1 << 20;
            for (int l = (int)sources.size() - 1; l >= 0; l--) for (const Mesh& x : sources[l].stand_in.meshes) {
                if (x.name == want && std::abs(x.count - q.count) < nearest) { nearest = std::abs(x.count - q.count); level = l; }
            }
            const Model& s = sources[level].stand_in;
            auto count = [&](const std::string& n) { for (const Mesh& x : s.meshes) if (x.name == n) return x.count; return 0; };
            auto has = [&](const char* n) { for (const Mesh& x : t.meshes) if (x.name == n) return true; return false; };
            const bool eyes = [&] { // its face, whatever the mesh is called
                for (int i = 0; i < q.count; i++) {
                    const std::string n = t.name(t.picture(t.f[q.first + i].tex));
                    if (n.find(waluigi ? "001" : "002") != std::string::npos && n.size() > 7 && n[n.size() - 5] == '0') return true;
                }
                return false;
            }();
            if (driver) {}
            else if (want == "atama" || (count(want) == 0 && eyes) || (want == "bmerge10" && q.count > count(want) * 1.4f && !has("cone7_2"))) want = "+head";
            else if ((want == "karada" || (want == "cone7_1" && !has("skirt"))) && count(want) > 0 && q.count > count(want) * 1.6f) want = "+body";
            else if ((want == "migi_ude2_2" || want == "bmerge13") && q.count > count(want) * 1.6f) want = "+arm2";
            else if ((want == "migi_ude2_3" || want == "bmerge15") && q.count > count(want) * 1.6f) want = "+arm3";
            for (int p = 0; p < (int)s.meshes.size(); p++) {
                if (s.meshes[p].name != want || want == "item_hook") continue;
                V3 l0, h0, l1, h1;
                bounds(s, s.meshes[p], l0, h0);
                bounds(t, q, l1, h1);
                Move move{};
                bool fits = true;
                float least = 1e9f, most = 0;
                for (int i = 0; i < 3; i++) {
                    const float k = (h1[i] - l1[i]) / std::max(1e-3f, h0[i] - l0[i]);
                    least = std::min(least, k); most = std::max(most, k);
                    move.a[i][i] = k;
                    move.b[i] = l1[i] - l0[i] * k;
                }
                fits = least > 0 && most < least * 2.5f;
                // Daisy's crane doll: Peach's hair falls to her seat and Daisy's doesn't, so box for box her face would
                // be in her lap. Up to where Peach's is.
                if (!waluigi && (want == "+head" || want == "bmerge10") && std::any_of(t.f.begin() + q.first, t.f.begin() + q.first + q.count, [&](const Face& x) { return t.name(t.picture(x.tex)).compare(0, 3, "ng0") == 0; })) {
                    move.a[1][1] *= 0.8f;
                    move.b[1] = h1[1] - h0[1] * move.a[1][1];
                }
                if (driver && !waluigi) { // her hair hangs lower than Peach's: as wide, from the crown down, into the car
                    const float k = move.a[0][0];
                    move.a[1][1] = move.a[2][2] = k;
                    move.b[1] = h1[1] - h0[1] * k;
                    move.b[2] = (l1[2] + h1[2]) / 2 - (l0[2] + h0[2]) / 2 * k;
                }
                if (!fits) { if (said) *said += "(" + want + " no fit) "; break; }
                found.erase(std::remove_if(found.begin(), found.end(), [&](const Found& w) { return w.first >= q.first && w.first < q.first + q.count; }), found.end());
                for (int i = 0; i < q.count; i++) taken[q.first + i] = 1;
                found.push_back({ level, p, q.first, q.count, move });
                break;
            }
        }
        struct New { Found from; std::vector<Face> faces; };
        std::vector<New> put;
        // Textures and materials brought over, by level and number.
        std::vector<std::array<int, 3>> textures, materials;
        for (const Found& w : found) {
            const Model &s = sources[w.level].stand_in, &o = sources[w.level].own;
            const Mesh& was = s.meshes[w.part];
            const Mesh* now = nullptr;
            for (const Mesh& q : o.meshes) if (q.name == was.name) now = &q;
            if (said) *said += was.name + (now ? " " : "(none) ");
            if (!now) continue;
            // Limbs fit where the stand-in's were (Waluigi's are longer, and the model's joints are Luigi's).
            float k[3] = { 1, 1, 1 }, to[3] = { 0, 0, 0 };
            if (was.name.find("_ude") != std::string::npos || was.name.find("_asi") != std::string::npos ||
                was.name.find("_sune") != std::string::npos || was.name.find("cube") != std::string::npos || was.name == "+body" || was.name.find("+arm") == 0) {
                V3 l0, h0, l1, h1;
                bounds(s, was, l0, h0);
                bounds(o, *now, l1, h1);
                for (int i = 0; i < 3; i++) if (h1[i] - l1[i] > 1e-3f) { k[i] = (h0[i] - l0[i]) / (h1[i] - l1[i]); to[i] = l0[i] - l1[i] * k[i]; }
            }
            // Waluigi's crane doll: his trunk narrows where Luigi's widens into the hips, and the thighs began in the air.
            const bool seated = waluigi && was.name == "karada" && std::any_of(t.names.begin(), t.names.end(), [](const std::string& x) { return x.compare(0, 3, "ng0") == 0; });
            float seat[2] = { 0, 0 }; // where he begins to widen, and his middle
            if (seated) {
                V3 lo, hi;
                bounds(s, was, lo, hi);
                for (int c = 0; c < 2; c++) for (int a = 0; a < 3; a++) {
                    const int axis = c == 0 ? 1 : 2;
                    seat[c] += w.move.a[axis][a] * (lo[a] + hi[a]) / 2 + (a == 0 ? w.move.b[axis] : 0);
                }
            }
            New n{ w, {} };
            std::vector<int> vertex(o.v.size(), -1);
            for (int i = 0; i < now->count; i++) {
                Face x = o.f[now->first + i];
                for (Corner& c : x.c) {
                    if (vertex[c.v] < 0) {
                        Vertex y = o.v[c.v];
                        V3 p, d;
                        for (int a = 0; a < 3; a++) y.p[a] = y.p[a] * k[a] + to[a];
                        for (int a = 0; a < 3; a++) {
                            p[a] = w.move.a[a][0] * y.p[0] + w.move.a[a][1] * y.p[1] + w.move.a[a][2] * y.p[2] + w.move.b[a];
                            d[a] = w.move.a[a][0] * y.n[0] + w.move.a[a][1] * y.n[1] + w.move.a[a][2] * y.n[2];
                        }
                        if (seated && p[1] < seat[0]) { // out to the thighs
                            const float down = std::min(1.0f, (seat[0] - p[1]) / 60);
                            p[0] *= 1 + 0.35f * down;
                            p[2] += (p[2] > seat[1] ? 34.0f : 8.0f) * down;
                            p[1] -= 16 * down;
                        }
                        const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                        y.p = p;
                        for (int a = 0; a < 3 && len > 0; a++) y.n[a] = (int8_t)std::lround(d[a] / len * 126);
                        vertex[c.v] = (int)t.v.size();
                        t.v.push_back(y);
                    }
                    c.v = (uint16_t)vertex[c.v];
                }
                auto number = [&](std::vector<std::array<int, 3>>& list, int which) {
                    if (which < 0) return which;
                    for (size_t j = 0; j < list.size(); j++) if (list[j][0] == w.level && list[j][1] == which) return (int)j + 0x4000;
                    list.push_back({ w.level, which, -1 });
                    return (int)list.size() - 1 + 0x4000;
                };
                x.tex = (int16_t)number(textures, x.tex);
                x.mat = (int16_t)number(materials, x.mat);
                for (Corner& c : x.c) c.mat = (int16_t)number(materials, c.mat);
                n.faces.push_back(x);
            }
            put.push_back(std::move(n));
        }
        if (put.empty() && !colours) { if (said) *said += "no parts"; return {}; } // else only its colours change
        std::sort(put.begin(), put.end(), [](const New& a, const New& b) { return a.from.first > b.from.first; });
        for (const New& n : put) { // from the last back, so the places before stay
            t.f.erase(t.f.begin() + n.from.first, t.f.begin() + n.from.first + n.from.count);
            t.f.insert(t.f.begin() + n.from.first, n.faces.begin(), n.faces.end());
            const int more = (int)n.faces.size() - n.from.count;
            for (Mesh& q : t.meshes) {
                if (q.first > n.from.first) q.first += more;
                else if (q.first + q.count > n.from.first) q.count += more;
            }
        }
        Chunk *mats = t.find(MAT1), *cols = t.find(COL1), *atrs = t.find(ATR1);
        if (!mats || !cols) return {};
        if (!atrs) return {};
        std::vector<char> tex_used(g16(atrs->d, 0), 0);
        for (const Face& x : t.f) if (x.tex >= 0 && x.tex < (int)tex_used.size()) tex_used[x.tex] = 1;
        // The colours and pictures that stay, before the character's own come.
        for (size_t i = 2; i + 4 <= cols->d.size(); i += 4) {
            uint8_t* c = &cols->d[i];
            if (waluigi && c[2] > 90 && c[0] < c[2] / 3 && c[1] < c[2] / 3) { c[0] = 22; c[1] = 20; c[2] = 30; } // overalls
            recolour(c, waluigi);
        }
        // (Textures are shared by name between models: a recoloured one gets a name of its own, its first letter changed.)
        std::vector<int> changed;
        for (Chunk& c : t.chunks) if (c.id == PAL1) {
            const Bytes was = c.d;
            bool its = false;
            for (const Chunk& b : t.chunks) if (b.id == BMP1 && b.d.size() > 17 && g16(b.d, 9) == g16(c.d, 0)) its = its || of_it(t.name(g16(b.d, 0)));
            for (size_t i = 4; i + 4 <= c.d.size(); i += 4) {
                uint8_t* p = &c.d[i];
                if (waluigi && its && p[2] > 60 && p[0] < p[2] / 3 && p[1] < p[2] / 3) { p[0] = p[2] / 10; p[1] = p[2] / 12; p[2] = p[2] / 8; } // overalls
                recolour(p, waluigi);
            }
            if (c.d != was) changed.push_back(g16(c.d, 0));
        }
        for (Chunk& c : t.chunks) if (c.id == BMP1 && c.d.size() > 17 && std::find(changed.begin(), changed.end(), (int)g16(c.d, 9)) != changed.end()) {
            const int n = g16(c.d, 0);
            if (n < (int)t.names.size() && !t.names[n].empty()) t.names[n][0] = waluigi ? 'w' : 'd';
        }
        for (auto& m : materials) {
            const Model& o = sources[m[0]].own;
            const Chunk *om = o.find(MAT1), *oc = o.find(COL1);
            const size_t at = 2 + 12 * (size_t)m[1];
            if (!om || !oc || at + 12 > om->d.size()) { m[2] = 0; continue; }
            Bytes x(om->d.begin() + at, om->d.begin() + at + 12);
            for (int k : { 0, 2, 4, 10 }) {
                const size_t from = 2 + 4 * (size_t)g16(x, k);
                const int n = g16(cols->d, 0);
                for (int i = 0; i < 4; i++) cols->d.push_back(from + i < oc->d.size() ? oc->d[from + i] : 0xFF);
                s16(cols->d, 0, n + 1);
                s16(x, k, n);
            }
            m[2] = g16(mats->d, 0);
            mats->d.insert(mats->d.end(), x.begin(), x.end());
            s16(mats->d, 0, m[2] + 1);
        }
        const std::string its = waluigi ? "001" : "002";
        for (auto& x : textures) {
            const Model& o = sources[x[0]].own;
            const int picture = o.picture(x[1]);
            const Chunk *bmp = o.find(BMP1, picture), *pal = bmp && bmp->d.size() > 17 ? o.find(PAL1, g16(bmp->d, 9)) : nullptr;
            const Chunk* oa = o.find(ATR1);
            if (!bmp || !oa) return {};
            // Its place: one of the stand-in's own that no face has now.
            int slot = -1;
            for (int i = 0; i < (int)tex_used.size() && slot < 0; i++) {
                const std::string n = t.name(t.picture(i));
                if (!tex_used[i] && n.size() > 5 && n.compare(1, 3, its) == 0) slot = i;
            }
            const int at = slot >= 0 ? slot : g16(atrs->d, 0);
            Bytes entry(oa->d.begin() + 2 + 13 * x[1], oa->d.begin() + 2 + 13 * x[1] + 13);
            int bmp_number = -1, pal_number = -1;
            Chunk *bmp_at = nullptr, *pal_at = nullptr;
            if (slot >= 0) {
                bmp_number = t.picture(slot);
                bmp_at = t.find(BMP1, bmp_number);
                if (!bmp_at) return {};
                pal_number = g16(bmp_at->d, 9);
                pal_at = t.find(PAL1, pal_number);
                tex_used[slot] = 1;
                if (bmp_number < (int)t.names.size()) t.names[bmp_number] = o.name(picture);
            } else {
                const std::string n = o.name(picture), p = pal ? o.name(g16(pal->d, 0)) : std::string();
                bmp_number = (int)t.names.size();
                t.names.push_back(n);
                if (pal) { pal_number = (int)t.names.size(); t.names.push_back(p); }
            }
            Bytes nb = bmp->d;
            s16(nb, 0, bmp_number);
            if (pal && pal_number >= 0) s16(nb, 9, pal_number);
            auto place = [&](Chunk* old, uint32_t id, const Bytes& d) {
                if (old) { old->d = d; return; }
                size_t last = 0;
                for (size_t i = 0; i < t.chunks.size(); i++) if (t.chunks[i].id == id || (last == 0 && t.chunks[i].id == FAC1)) last = i + 1;
                t.chunks.insert(t.chunks.begin() + last, { id, d });
            };
            place(bmp_at, BMP1, nb);
            if (pal) {
                Bytes np = pal->d;
                s16(np, 0, pal_number);
                pal_at = slot >= 0 ? t.find(PAL1, pal_number) : nullptr;
                place(pal_at, PAL1, np);
            }
            atrs = t.find(ATR1);
            s16(entry, 10, bmp_number);
            if (slot >= 0) std::copy(entry.begin(), entry.end(), atrs->d.begin() + 2 + 13 * slot);
            else {
                atrs->d.insert(atrs->d.end(), entry.begin(), entry.end());
                s16(atrs->d, 0, at + 1);
            }
            x[2] = at;
        }
        auto real = [](const std::vector<std::array<int, 3>>& list, int16_t v) { return v >= 0x4000 ? (int16_t)list[v - 0x4000][2] : v; };
        for (Face& x : t.f) {
            x.tex = real(textures, x.tex);
            x.mat = real(materials, x.mat);
            for (Corner& c : x.c) c.mat = real(materials, c.mat);
        }
        // Corners no face has any more left out.
        std::vector<int> keep(t.v.size(), -1);
        std::vector<Vertex> left;
        const bool skinned = t.find(0x534B4C31) != nullptr; // SKL1 may name them
        if (!skinned) {
            for (Face& x : t.f) for (Corner& c : x.c) {
                if (keep[c.v] < 0) { keep[c.v] = (int)left.size(); left.push_back(t.v[c.v]); }
                c.v = (uint16_t)keep[c.v];
            }
            t.v = std::move(left);
        }
        // The game shares palettes between models by name, as it does pictures (Shell Shocked: Luigi's cap drawn with
        // Waluigi's palette): a changed one gets a name of its own.
        for (const Chunk& c : t.chunks) if (c.id == PAL1) {
            const int n = g16(c.d, 0);
            if (n < 0 || n >= (int)t.names.size() || t.names[n].empty()) continue;
            for (const auto& p : palettes) if (p.first == n && p.second != c.d) t.names[n][0] = waluigi ? 'w' : 'd';
        }
        return write(t);
    }

    // Faces of plain colour (Daisy's hair) given pictures of that colour: in MP1's scenes with fog (Paddle Battle) plain
    // ones come out white, where its own characters are pictured all over. The file as it was if it has none or isn't read.
    inline Bytes pictured(const Bytes& file) {
        Model m = read(file);
        const Chunk *cols = m.find(COL1), *mats = m.find(MAT1);
        Chunk* atrs = m.find(ATR1);
        if (!m.ok || !cols || !mats || !atrs || g16(atrs->d, 0) == 0) return file;
        auto colour = [&](int mat) { // its diffuse, RGBA; MAT1's entries: 12 bytes from 2, COL1's: 4 from 2
            const int n = g16(mats->d, 2 + 12 * mat + 2);
            return mat >= 0 && mat < g16(mats->d, 0) && n < g16(cols->d, 0) ? g32(cols->d, 2 + 4 * n) : 0xFFFFFFFFu;
        };
        const uint32_t white = 0xB2B2B2FF; // a pictured face's
        int plain = -1;
        for (int i = 0; i < g16(mats->d, 0) && plain < 0; i++) if (colour(i) == white) plain = i;
        if (plain < 0) return file;
        std::vector<std::pair<int, int>> made; // material, picture
        std::vector<Chunk> added;
        for (Face& x : m.f) {
            if (x.tex >= 0 || x.mat == plain) continue;
            int at = -1;
            for (const auto& q : made) if (q.first == x.mat) at = q.second;
            if (at < 0) {
                const uint32_t c = colour(x.mat);
                if ((c & 0xFF) != 0xFF) continue;
                // As a pictured face of it looks: the picture's colour times the white's.
                uint8_t rgb[3];
                for (int k = 0; k < 3; k++) rgb[k] = (uint8_t)std::min(255u, ((c >> (24 - 8 * k)) & 0xFF) * 255 / 0xB2);
                char name[24];
                snprintf(name, sizeof(name), "p%02X%02X%02X_DEF", rgb[0], rgb[1], rgb[2]);
                const int bmp = (int)m.names.size(), pal = bmp + 1;
                m.names.push_back(name);
                name[0] = 'q';
                m.names.push_back(name);
                Bytes b;
                p16(b, bmp); p16(b, 0x0128); b.push_back(2); p16(b, 16); p16(b, 16); p16(b, pal); p16(b, 0); p32(b, 128);
                b.insert(b.end(), 128, 0);
                Bytes p;
                p16(p, pal); p16(p, 2);
                for (int i = 0; i < 2; i++) { p.insert(p.end(), rgb, rgb + 3); p.push_back(0xFF); }
                added.push_back({ BMP1, b });
                added.push_back({ PAL1, p });
                at = g16(atrs->d, 0);
                Bytes entry(atrs->d.begin() + 2, atrs->d.begin() + 2 + 13);
                s16(entry, 10, bmp);
                atrs->d.insert(atrs->d.end(), entry.begin(), entry.end());
                s16(atrs->d, 0, at + 1);
                made.push_back({ x.mat, at });
            }
            x.tex = (int16_t)at;
            x.mat = (int16_t)plain;
            for (Corner& c : x.c) { c.mat = (int16_t)plain; c.s = c.t = 0; }
        }
        if (made.empty()) return file;
        for (const Chunk& c : added) {
            size_t last = 0;
            for (size_t i = 0; i < m.chunks.size(); i++) if (m.chunks[i].id == c.id) last = i + 1;
            if (last == 0) return file;
            m.chunks.insert(m.chunks.begin() + last, c);
        }
        return write(m);
    }

    // MP2's files: a minigame's six models, one a character; here Luigi's (0) and Peach's (1).
    struct File { uint16_t dir, file; uint8_t of; };
    inline const std::vector<File>& mp1_files() {
        static const std::vector<File> files = {
            { 0xA, 0x63, 0 },  { 0xA, 0x64, 1 },  { 0x30, 0xD, 0 },  { 0x30, 0xE, 1 },  { 0x36, 3, 0 },    { 0x36, 4, 1 },    // heads; Bowser's shoulders; dolls
            { 0x39, 1, 0 },    { 0x39, 2, 1 },    { 0x3C, 0xC, 0 },  { 0x3C, 0xD, 1 },  { 0x3C, 0x12, 0 }, { 0x3C, 0x13, 1 }, // cars; flags
            { 0xE, 0x12, 0 },  { 0xE, 0x13, 0 },  { 0xE, 0x14, 0 },  { 0xE, 0x15, 0 },  { 0xE, 0x16, 0 },  { 0xE, 0x17, 0 },
            { 0xE, 0x18, 0 },  { 0xE, 0x19, 0 },  { 0xE, 0x1A, 0 },  { 0xE, 0x1B, 0 },  { 0xE, 0x1C, 1 },  { 0xE, 0x1D, 1 },
            { 0xE, 0x1E, 1 },  { 0xE, 0x1F, 1 },  { 0xE, 0x20, 1 },  { 0xE, 0x21, 1 },
        };
        return files;
    }
    inline const std::vector<File>& mp2_files() {
        static const std::vector<File> files = {
            { 0x27, 1, 0 },    { 0x27, 2, 1 },                                       // targets (mpu_target.h)
            { 0x19, 1, 0 },    { 0x19, 2, 1 },                                                                               // balloon cars
            { 0x23, 0xE, 0 },  { 0x23, 0xF, 1 },  { 0x26, 0xE, 0 },  { 0x26, 0xF, 1 },                                       // heads; penguins
            { 0x27, 0x10, 0 }, { 0x27, 0x11, 0 }, { 0x27, 0x12, 1 }, { 0x27, 0x13, 1 },                                      // bow, quiver
            { 0x29, 0x18, 0 }, { 0x29, 0x19, 1 }, { 0x2C, 0x19, 0 }, { 0x2C, 0x1A, 1 }, { 0x2C, 0x1F, 0 }, { 0x2C, 0x20, 1 },
            { 0x2D, 0x1C, 0 }, { 0x2D, 0x1D, 1 }, { 0x30, 0xE, 0 },  { 0x30, 0xF, 1 },  { 0x32, 6, 0 },    { 0x32, 7, 1 },    // ... tanks
            { 0x35, 0x23, 0 }, { 0x35, 0x24, 1 }, { 0x41, 4, 0 },    { 0x41, 5, 0 },    { 0x41, 6, 0 },    { 0x41, 7, 0 },    // ... flags
            { 0x41, 8, 1 },    { 0x41, 9, 1 },    { 0x41, 0xA, 1 },  { 0x41, 0xB, 1 },  { 0x42, 7, 0 },    { 0x42, 8, 1 },
            { 0x43, 0x18, 0 }, { 0x43, 0x19, 1 }, { 0x46, 6, 0 },    { 0x46, 7, 1 },                                         // cars
            { 0x4A, 0x19, 0 }, { 0x4A, 0x1A, 1 }, { 0x4A, 0x25, 0 }, { 0x4A, 0x26, 1 },
            { 0x20, 3, 0 },    { 0x20, 4, 1 },    { 0xA, 0x62, 0 },  { 0xA, 0x63, 1 },                                       // dolls; big heads
        };
        return files;
    }
}
