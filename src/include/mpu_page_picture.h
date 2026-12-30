// Mario Party Ultimate: the pictures on the instruction pages of Same Game and Yoshi's Tongue Meeting, the two minigames
// MP1 never opens and so has no pictures for. They are drawn here as the page opens, from the models, motions and textures
// in the player's own ROM: 160 by 128, RGBA5551. mpu_rerig.h and mpu_target.h before it.
#pragma once
#include <functional>

namespace mpu_page_picture {
    using mpu_target::Texture;
    using mpu_rerig::Bytes, mpu_rerig::u16, mpu_rerig::u32, mpu_rerig::f32;
    using Files = std::function<Bytes(uint32_t dir, uint32_t file)>;
    using V3 = std::array<double, 3>;
    struct M4 { double r[3][3]; V3 t; };

    inline M4 pose(const std::array<double, 9>& p) { // move, turn (degrees: x, then y, then z), size
        const double k = 3.14159265358979 / 180, cx = std::cos(p[3] * k), sx = std::sin(p[3] * k), cy = std::cos(p[4] * k), sy = std::sin(p[4] * k),
            cz = std::cos(p[5] * k), sz = std::sin(p[5] * k);
        const double t[3][3] = { { cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx }, { sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx }, { -sy, cy * sx, cy * cx } };
        M4 m{};
        for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) m.r[i][j] = t[i][j] * p[6 + j]; m.t[i] = p[i]; }
        return m;
    }
    inline V3 turned(const M4& m, const V3& v) { V3 o; for (int i = 0; i < 3; i++) o[i] = m.r[i][0] * v[0] + m.r[i][1] * v[1] + m.r[i][2] * v[2]; return o; }
    inline V3 put(const M4& m, const V3& v) { V3 o = turned(m, v); for (int i = 0; i < 3; i++) o[i] += m.t[i]; return o; }
    inline M4 times(const M4& a, const M4& b) {
        M4 o{};
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) o.r[i][j] += a.r[i][k] * b.r[k][j];
        o.t = put(a, b.t);
        return o;
    }

    // A piece of a picture file in 256 colours: its place at 32 (12 bytes each), its size at 36, the palette's place at 12.
    inline Texture sprite(const Bytes& b, uint32_t piece = 0) {
        const size_t head = 0x20 + 12 * (size_t)piece;
        if (b.size() < head + 12 || u32(b, 0) != 0x20 || b[0x19] != 8 || head + 12 > u32(b, 4)) return {};
        Texture t{ (int)u16(b, head + 4), (int)u16(b, head + 6), {} };
        const size_t from = u32(b, head), pal = u32(b, 12), count = (size_t)t.w * t.h;
        if (count == 0 || from + count > b.size()) return {};
        for (size_t i = 0; i < count; i++) {
            const uint32_t c = u16(b, pal + 2 * (size_t)b[from + i]);
            t.p.push_back({ (uint8_t)((c >> 11) * 255 / 31), (uint8_t)((c >> 6 & 31) * 255 / 31), (uint8_t)((c >> 1 & 31) * 255 / 31), (uint8_t)(c & 1 ? 255 : 0) });
        }
        return t;
    }

    constexpr int W = 160, H = 128, MANY = 4, WW = W * MANY, HH = H * MANY;
    struct Point { V3 at; double u = 0, v = 0, light = 1; };
    struct Canvas {
        V3 eye{}, right{}, up{}, ahead{}; // looks from eye along ahead
        double zoom = 1;
        std::vector<std::array<float, 3>> colour = std::vector<std::array<float, 3>>((size_t)WW * HH, { 0, 0, 0 });
        std::vector<double> depth = std::vector<double>((size_t)WW * HH, 0.0); // one over how far off
        Canvas(V3 centre, double down, double away, double angle) {
            const double k = 3.14159265358979 / 180, c = std::cos(down * k), s = std::sin(down * k);
            right = { 1, 0, 0 }; up = { 0, c, -s }; ahead = { 0, -s, -c };
            for (int i = 0; i < 3; i++) eye[i] = centre[i] - ahead[i] * away;
            zoom = HH / 2.0 / std::tan(angle * k / 2);
        }
        // look(u, v, colour) gives a point's colour and how solid it is (0: nothing there).
        template <typename Look> void triangle(const Point* p, Look look, bool keep = true) {
            struct Seen { double x, y, w, u, v, light; } q[4], n[3];
            int count = 0;
            for (int k = 0; k < 3; k++) {
                V3 d{};
                for (int i = 0; i < 3; i++) d[i] = p[k].at[i] - eye[i];
                auto dot = [&](const V3& a) { return d[0] * a[0] + d[1] * a[1] + d[2] * a[2]; };
                n[k] = { dot(right), dot(up), dot(ahead), p[k].u, p[k].v, p[k].light };
            }
            const double close = 40;
            for (int k = 0; k < 3; k++) { // (cut at what is too near)
                const Seen &a = n[k], &b = n[(k + 1) % 3];
                if (a.w >= close) q[count++] = a;
                if ((a.w >= close) != (b.w >= close)) {
                    const double t = (close - a.w) / (b.w - a.w);
                    q[count++] = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, close, a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t, a.light + (b.light - a.light) * t };
                }
            }
            for (int k = 2; k < count; k++) {
                const Seen* t[3] = { &q[0], &q[k - 1], &q[k] };
                double X[3], Y[3], I[3];
                for (int i = 0; i < 3; i++) { I[i] = 1 / t[i]->w; X[i] = WW / 2.0 + zoom * t[i]->x * I[i]; Y[i] = HH / 2.0 - zoom * t[i]->y * I[i]; }
                const double area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
                if (std::fabs(area) < 1e-9) continue;
                const int xa = (int)std::clamp(std::min({ X[0], X[1], X[2] }), 0.0, (double)WW), xb = (int)std::clamp(std::max({ X[0], X[1], X[2] }) + 1, -1.0, WW - 1.0);
                const int ya = (int)std::clamp(std::min({ Y[0], Y[1], Y[2] }), 0.0, (double)HH), yb = (int)std::clamp(std::max({ Y[0], Y[1], Y[2] }) + 1, -1.0, HH - 1.0);
                for (int y = ya; y <= yb; y++) for (int x = xa; x <= xb; x++) {
                    const double px = x + 0.5, py = y + 0.5;
                    const double e1 = ((px - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (py - Y[0])) / area, e2 = ((X[1] - X[0]) * (py - Y[0]) - (px - X[0]) * (Y[1] - Y[0])) / area, e0 = 1 - e1 - e2;
                    if (e0 < 0 || e1 < 0 || e2 < 0) continue;
                    const double i = e0 * I[0] + e1 * I[1] + e2 * I[2];
                    const size_t at = (size_t)y * WW + x;
                    if (i <= depth[at]) continue;
                    auto mix = [&](double Seen::*m) { return (e0 * I[0] * t[0]->*m + e1 * I[1] * t[1]->*m + e2 * I[2] * t[2]->*m) / i; };
                    std::array<double, 3> c{};
                    const double solid = look(mix(&Seen::u), mix(&Seen::v), c);
                    if (solid <= 0) continue;
                    const double light = mix(&Seen::light);
                    for (int j = 0; j < 3; j++) colour[at][j] = (float)(colour[at][j] * (1 - solid) + std::min(255.0, c[j] * light) * solid);
                    if (keep) depth[at] = i;
                }
            }
        }
        void picture(uint16_t* out) const {
            for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
                double c[3] = {};
                for (int b = 0; b < MANY; b++) for (int a = 0; a < MANY; a++) for (int j = 0; j < 3; j++) c[j] += colour[(size_t)(y * MANY + b) * WW + x * MANY + a][j];
                auto five = [&](int j) { return (uint32_t)std::clamp(c[j] / (MANY * MANY) * 31 / 255 + 0.5, 0.0, 31.0); };
                out[y * W + x] = (uint16_t)(five(0) << 11 | five(1) << 6 | five(2) << 1 | 1);
            }
        }
    };

    using Skins = std::map<int, Texture>; // other textures, by the numbers the model has them under
    // A model at a place, in a motion's pose; false if the file isn't one.
    inline bool model(Canvas& to, const Bytes& b, const M4& where, const Bytes& motion = {}, double time = 0, const Skins& skins = {}, double solid = 1) {
        struct Node { int type = 0; std::vector<int> kids; bool moved = false; std::array<double, 9> pose{}; uint32_t first = 0, count = 0; int bone = -1; };
        std::map<int, Node> nodes;
        std::vector<int> order;
        mpu_rerig::Pose bones;
        if (b.size() < 12 || u32(b, 0) != 0x464F524D) return false;
        for (const auto& part : mpu_target::parts(b, 0x4F424A31)) for (size_t at = part.at + 4; at + 5 <= part.at + part.size;) { // OBJ1
            const uint32_t size = u16(b, at);
            const size_t end = std::min(at + 2 + size, part.at + part.size), r = at + 5;
            const int id = (int)u16(b, at + 3);
            Node n;
            n.type = b[at + 2];
            size_t f = 0;
            if (n.type == 0x3D) {
                const uint32_t c = u16(b, r);
                if (r + 2 + 2 * (size_t)c + 36 > end) return false;
                for (uint32_t k = 0; k < c; k++) n.kids.push_back((int)u16(b, r + 2 + 2 * k));
                f = r + 2 + 2 * (size_t)c;
            }
            else if (n.type == 0x10) n.kids.push_back(1);
            else if (n.type == 0x3A) { n.first = u16(b, r + 1); n.count = u16(b, r + 3); if (end - r >= 41) f = r + 5; }
            if (f != 0) { n.moved = true; for (int k = 0; k < 9; k++) n.pose[k] = f32(b, f + 4 * k); }
            if (n.type == 0x3D) { n.bone = (int)bones.size(); bones.push_back(n.pose); }
            nodes[id] = n;
            order.push_back(id);
            if (size == 0) return false;
            at += 2 + size;
        }
        if (!motion.empty()) {
            const auto posed = mpu_target::posed(motion, bones, time);
            if (posed.size() == bones.size()) bones = posed;
        }
        std::vector<const Texture*> textures;
        std::map<int, Texture> own;
        for (const auto& a : mpu_target::parts(b, mpu_target::ATR1)) for (uint32_t i = 0; i < u16(b, a.at); i++) {
            const int n = (int)u16(b, a.at + 2 + 13 * i + 10);
            const auto skin = skins.find(n);
            if (skin == skins.end() && !own.contains(n)) own[n] = mpu_target::texture(b, n);
            textures.push_back(skin != skins.end() ? &skin->second : &own[n]);
        }
        std::vector<std::array<uint8_t, 4>> colours, materials;
        for (const auto& c : mpu_target::parts(b, mpu_target::COL1)) for (uint32_t i = 0; i < u16(b, c.at); i++) { const size_t at = c.at + 2 + 4 * i; if (at + 4 <= b.size()) colours.push_back({ b[at], b[at + 1], b[at + 2], b[at + 3] }); }
        for (const auto& c : mpu_target::parts(b, mpu_target::MAT1)) for (uint32_t i = 0; i < u16(b, c.at); i++) { const uint32_t n = u16(b, c.at + 2 + 12 * i + 2); materials.push_back(n < colours.size() ? colours[n] : std::array<uint8_t, 4>{ 178, 178, 178, 255 }); }
        const auto vtx = mpu_target::parts(b, 0x56545831), fac = mpu_target::parts(b, 0x46414331); // VTX1, FAC1
        if (vtx.empty() || fac.empty()) return false;
        const double unit = f32(b, vtx[0].at + 4);
        const uint32_t points = u16(b, vtx[0].at);
        std::vector<size_t> faces;
        for (size_t at = fac[0].at + 8, end = fac[0].at + fac[0].size; faces.size() < u16(b, fac[0].at) && at < end;) {
            const int c = b[at] == 0x35 ? 4 : b[at] == 0x16 || b[at] == 0x30 ? 3 : 0;
            if (c == 0 || at + 6 + 12 * c > end) return false;
            faces.push_back(at);
            at += 6 + 12 * c;
        }
        std::function<void(int, M4, int)> walk = [&](int id, M4 m, int deep) {
            const auto it = nodes.find(id);
            if (it == nodes.end() || deep > 40) return;
            const Node& n = it->second;
            if (n.moved) m = times(m, pose(n.bone >= 0 ? bones[n.bone] : n.pose));
            for (uint32_t f = n.first; n.type == 0x3A && f < n.first + n.count && f < faces.size(); f++) {
                const size_t at = faces[f];
                const int c = b[at] == 0x35 ? 4 : 3;
                Point q[4];
                for (int k = 0; k < c; k++) {
                    const size_t w = at + 1 + 12 * k;
                    const uint32_t v = u16(b, w);
                    if (v >= points) return;
                    const size_t p = vtx[0].at + 8 + 9 * (size_t)v;
                    V3 x, z;
                    for (int j = 0; j < 3; j++) { x[j] = (int16_t)u16(b, p + 2 * j) * unit; z[j] = (int8_t)b[p + 6 + j]; }
                    q[k].at = put(m, x);
                    z = turned(m, z);
                    const double len = std::sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
                    q[k].light = len < 1e-6 ? 1 : 0.66 + 0.46 * std::max(0.0, (-0.35 * z[0] + 0.75 * z[1] + 0.56 * z[2]) / len);
                    q[k].u = f32(b, w + 4);
                    q[k].v = f32(b, w + 8);
                }
                int mat = (int16_t)u16(b, at + 1 + 2);
                const int whole = (int16_t)u16(b, at + 1 + 12 * c), tex = (int16_t)u16(b, at + 3 + 12 * c);
                if (mat < 0) mat = whole;
                const Texture* tx = tex >= 0 && tex < (int)textures.size() ? textures[tex] : nullptr;
                if (tx != nullptr && tx->p.empty()) continue; // (one in grey, for tears and glints)
                const std::array<uint8_t, 4> flat = mat >= 0 && mat < (int)materials.size() ? materials[mat] : std::array<uint8_t, 4>{ 178, 178, 178, 255 };
                const double full = flat[0] == 178 && flat[1] == 178 && flat[2] == 178 ? 255 / 178.0 : 1;
                auto look = [&](double u, double v, std::array<double, 3>& o) {
                    if (tx == nullptr) { for (int j = 0; j < 3; j++) o[j] = flat[j] * full; return solid; }
                    auto wrap = [](double a, int size) { a -= std::floor(a); return std::min(size - 1, (int)(a * size)); };
                    const auto& p = tx->p[(size_t)wrap(v, tx->h) * tx->w + wrap(u, tx->w)];
                    for (int j = 0; j < 3; j++) o[j] = p[j];
                    return p[3] < 128 ? 0.0 : solid;
                };
                to.triangle(q, look);
                if (c == 4) { const Point r[3] = { q[0], q[2], q[3] }; to.triangle(r, look); }
            }
            for (int k : n.kids) walk(k, m, deep + 1);
        };
        // Scenery has its parts' places in a list of its own (SKL1): the part, its place, how far on the next beside it and its
        // first one under it are.
        if (const auto tree = mpu_target::parts(b, 0x534B4C31); !tree.empty()) {
            const size_t from = tree[0].at + 3, count = std::min<size_t>(b[tree[0].at + 2], (tree[0].size - 3) / 56);
            std::vector<char> done(count, 0);
            std::function<void(size_t, M4)> along = [&](size_t n, M4 m) {
                while (n < count && !done[n]) {
                    done[n] = 1;
                    const size_t at = from + 56 * n;
                    std::array<double, 9> p;
                    for (int k = 0; k < 9; k++) p[k] = f32(b, at + 3 + 4 * k);
                    const M4 own = times(m, pose(p));
                    walk((int)u16(b, at + 1), own, 0);
                    const uint32_t next = u16(b, at + 51), child = u16(b, at + 53);
                    if (child != 0) along(n + child, own);
                    if (next == 0) return;
                    n += next;
                }
            };
            along(0, where);
            return true;
        }
        std::vector<int> under;
        for (const auto& [id, n] : nodes) under.insert(under.end(), n.kids.begin(), n.kids.end());
        for (int id : order) {
            const int type = nodes[id].type;
            if ((type == 0x3D || type == 0x10 || type == 0x3A) && std::find(under.begin(), under.end(), id) == under.end()) walk(id, where, 0);
        }
        return true;
    }
    inline M4 at(double x, double y, double z, double turn = 0, double size = 1) { return pose({ x, y, z, 0, turn, 0, size, size, size }); }
    inline void shadow(Canvas& to, double x, double y, double z, double r) {
        const Point q[4] = { { { x - r, y, z - r }, -1, -1 }, { { x + r, y, z - r }, 1, -1 }, { { x + r, y, z + r }, 1, 1 }, { { x - r, y, z + r }, -1, 1 } };
        const Point s[3] = { q[0], q[2], q[3] };
        auto look = [](double u, double v, std::array<double, 3>&) { return u * u + v * v < 1 ? 0.42 : 0.0; };
        to.triangle(q, look, false);
        to.triangle(s, look, false);
    }

    // Same Game: the room from above with the whole puzzle, the chest under it.
    inline bool same_game(const Files& file, uint16_t* out) {
        static const char* const blocks[6] = { "GGRRRGBG", "GBBRBRRB", "BGRBRBBB", "RGRBBBRG", "RRGRRRBB", "RGGGRBRB" };
        Canvas to({ 0, 0, 0 }, 90, 1010, 45);
        if (!model(to, file(0x18, 0), at(0, 0, 0))) return false;
        for (int k = 1; k <= 5; k++) model(to, file(0x18, (uint32_t)k), at(0, 0, 0));
        model(to, file(0x18, 6), at(-350, 0, 250, 180));
        const double high = 100;
        auto of = [&](int c, int r) { return c < 0 || c > 7 || r < 0 || r > 5 ? ' ' : blocks[r][c]; };
        auto paint = [](char g, std::array<double, 3>& o) { o = g == 'R' ? std::array<double, 3>{ 232, 16, 16 } : g == 'G' ? std::array<double, 3>{ 10, 200, 20 } : std::array<double, 3>{ 20, 60, 235 }; };
        for (int r = 0; r < 6; r++) for (int c = 0; c < 8; c++) {
            const char g = blocks[r][c];
            const double x = -400 + 100 * c, z = -300 + 100 * r;
            const Point q[4] = { { { x, high, z }, 0, 0 }, { { x + 100, high, z }, 1, 0 }, { { x + 100, high, z + 100 }, 1, 1 }, { { x, high, z + 100 }, 0, 1 } };
            const Point s[3] = { q[0], q[2], q[3] };
            const bool left = of(c - 1, r) != g, right = of(c + 1, r) != g, top = of(c, r - 1) != g, low = of(c, r + 1) != g;
            auto look = [&](double u, double v, std::array<double, 3>& o) {
                const double a = left ? u : 1, b = right ? 1 - u : 1, d = top ? v : 1, e = low ? 1 - v : 1;
                for (const double corner : { a + d, a + e, b + d, b + e }) if (corner < 0.17) return 0.0;
                paint(g, o);
                double edge = std::min({ a, b, d, e });
                for (const double corner : { a + d, a + e, b + d, b + e }) if (corner < 0.9) edge = std::min(edge, (corner - 0.17) * 0.7);
                if (edge < 0.09) { for (double& k : o) k = k * 0.55 + 115; return 0.9; }
                return r == 5 && c == 0 ? 0.3 : 0.56; // (the chest shows)
            };
            to.triangle(q, look, false);
            to.triangle(s, look, false);
        }
        shadow(to, 220, high, -170, 48);
        model(to, file(1, 0x9F), at(220, high, -170, 200), file(1, 0), 0);
        to.picture(out);
        return true;
    }

    // Yoshi's Tongue Meeting: four players with their Yoshis, the tongues all the way across the canal.
    inline bool tongues(const Files& file, uint16_t* out) {
        static constexpr struct { uint32_t dir; double size, tongue; int skin; } who[4] = { { 1, 1, 9.9, 0 }, { 2, 1, 6.4, 1 }, { 6, 1, 9.9, 2 }, { 5, 0.7, 8.2, 4 } };
        static constexpr uint32_t skins[5][4] = { { 0x27, 0x28, 0x15, 0x29 }, { 0x10, 0x11, 0x15, 0x12 }, { 0x21, 0x22, 0x26, 0x23 }, { 0x16, 0x17, 0x15, 0x18 }, { 0x1B, 0x1C, 0x20, 0x1D } };
        const uint32_t dir = 0x1A;
        Canvas to({ 30, 308, 215 }, 42, 4098, 13.2);
        const Bytes ground = file(dir, 0), water = file(dir, 1), yoshi = file(dir, 4), coats = file(dir, 5), tongue = file(dir, 3), mother = file(dir, 6), baby = file(dir, 0xA), babies = file(dir, 0xC);
        static constexpr uint32_t set[5] = { 2, 1, 0, 3, 4 }; // the babies' colours, nine pictures each
        for (const double z : { 0.0, 1534.0 }) for (const double x : { 0.0, 1292.6, -1292.6 }) if (!model(to, ground, at(x, 0, z))) return false;
        for (const double z : { 0.0, 1675.0, -1675.0 }) model(to, water, at(0, 0, z), {}, 0, {}, 0.72);
        for (int k = 0; k < 4; k++) {
            const double z = -45 + 200 * k, x = -406.5, y = 298.7, s = who[k].tongue, far_end = x + 60 + 70 * s;
            const Texture coat = mpu_target::texture(coats, 13 + who[k].skin);
            const Texture little = sprite(babies, 9 * set[who[k].skin]);
            Texture skin[4];
            for (int n = 0; n < 4; n++) skin[n] = sprite(file(dir, skins[who[k].skin][n]));
            shadow(to, x, y + 2, z, 60);
            shadow(to, 422.5, y + 2, z, 80);
            model(to, file(who[k].dir, 0x9F), at(x, y + 20, z, 0, who[k].size), file(who[k].dir, 0x6B), 0);
            model(to, yoshi, at(x, y, z), {}, 0, coat.p.empty() ? Skins{} : Skins{ { 13, coat } });
            model(to, tongue, pose({ x + 60, y + 40, z, 0, 0, 0, s, 1.7, 1.7 }));
            // (The Wigglers are flat pictures that face whoever looks.)
            model(to, baby, pose({ far_end + 10, y + 85, z, -42, 0, 0, 1, 1, 1 }), file(dir, 0xB), 0, little.p.empty() ? Skins{} : Skins{ { 9, little } });
            Skins hers;
            static constexpr int number[4] = { 21, 22, 25, 23 };
            for (int n = 0; n < 4; n++) if (!skin[n].p.empty()) hers[number[n]] = skin[n];
            model(to, mother, pose({ 422.5, y, z, -42, 0, 0, 1.5, 1.5, 1.5 }), file(dir, 7), 0, hers);
        }
        to.picture(out);
        return true;
    }
}
