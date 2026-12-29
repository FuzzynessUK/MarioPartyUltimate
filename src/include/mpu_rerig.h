// Mario Party Ultimate: Waluigi and Daisy on Luigi's and Peach's own skeletons.
//
// MP3 built Waluigi on Luigi's bones and Daisy on Peach's, bone for bone, but each bone rests turned another way (and MP3
// numbers them in another order than MP1). A motion of MP1's or MP2's says how each of Luigi's bones is turned in its
// parent, so played on Waluigi's it folds him up. So his models are made over once, as the helper starts: every bone
// rests as Luigi's does and has Luigi's number, and the turn between the two is put into the bone's mesh and into the
// places of the bones it carries. Every rotation of any motion of Luigi's is then right on him as it is.
//
// The turn comes from a pose both strike, their idle: a bone's turn in the world there is Waluigi's, and (`along`) limbs
// are laid along Luigi's, or his crouch would be carried into everything. In the row form the games use (point * bone *
// parent ..), with W a bone's turn in the world: A = W(his) * W(Luigi's)^-1, corner' = corner * A, place' = place * A of
// the parent. What motions still have to be told is where his bones sit: Carry::shift, which the helper adds to
// their translation tracks (Luigi's bones' places).
//
// The same file is in engines/mp1/include and engines/mp2/include. tools/rerig.py draws what it does.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mpu_rerig {
    using Bytes = std::vector<uint8_t>;
    using V = std::array<double, 3>;
    using M = std::array<std::array<double, 3>, 3>;
    constexpr double DEG = 3.14159265358979323846 / 180.0;
    constexpr M ONE = { { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };

    inline uint32_t u16(const Bytes& b, size_t i) { return i + 2 <= b.size() ? ((uint32_t)b[i] << 8) | b[i + 1] : 0; }
    inline uint32_t u32(const Bytes& b, size_t i) { return (u16(b, i) << 16) | u16(b, i + 2); }
    inline float f32(const Bytes& b, size_t i) { uint32_t v = u32(b, i); float f; memcpy(&f, &v, 4); return f; }
    inline void set16(Bytes& b, size_t i, uint32_t v) { b[i] = (uint8_t)(v >> 8); b[i + 1] = (uint8_t)v; }
    inline void set32(Bytes& b, size_t i, uint32_t v) { set16(b, i, v >> 16); set16(b, i + 2, v & 0xFFFF); }
    inline void setf(Bytes& b, size_t i, double d) { float f = (float)d; uint32_t v; memcpy(&v, &f, 4); set32(b, i, v); }

    inline M turned(const double* a) { // the games' MtxRotate, degrees
        const double sx = sin(a[0] * DEG), cx = cos(a[0] * DEG), sy = sin(a[1] * DEG), cy = cos(a[1] * DEG), sz = sin(a[2] * DEG), cz = cos(a[2] * DEG);
        return { { { cy * cz, cy * sz, -sy }, { sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy }, { cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy } } };
    }
    inline M operator*(const M& a, const M& b) {
        M c{};
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) c[i][j] += a[i][k] * b[k][j];
        return c;
    }
    inline V operator*(const V& v, const M& m) {
        V r{};
        for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) r[j] += v[k] * m[k][j];
        return r;
    }
    inline V operator+(const V& a, const V& b) { return { a[0] + b[0], a[1] + b[1], a[2] + b[2] }; }
    inline V operator-(const V& a, const V& b) { return { a[0] - b[0], a[1] - b[1], a[2] - b[2] }; }
    inline M flipped(const M& a) { M c; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) c[i][j] = a[j][i]; return c; }
    // The least turn that takes direction a to direction b.
    inline M between(V a, V b) {
        const double la = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]), lb = sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
        if (la < 1e-6 || lb < 1e-6) return ONE;
        for (int i = 0; i < 3; i++) { a[i] /= la; b[i] /= lb; }
        const double c = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        if (c < -0.9999) return ONE;
        const V v = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
        const M k = { { { 0, v[2], -v[1] }, { -v[2], 0, v[0] }, { v[1], -v[0], 0 } } };
        const M kk = k * k;
        M r = ONE;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i][j] += k[i][j] + kk[i][j] / (1 + c);
        return r;
    }

    using Pose = std::vector<std::array<double, 9>>; // by bone: translation, rotation (degrees), scale
    struct Bone { size_t at; int id, parent = -1; std::vector<int> meshes; }; // at: the bone's floats in the file
    struct Mesh { int id; uint32_t first, count; };
    struct Rig {
        std::vector<Bone> bones; // by number: their order in the file
        std::vector<int> walk;   // numbers down the tree, children as listed
        std::vector<Mesh> meshes;
        std::vector<std::pair<size_t, size_t>> records; // the bones' records, by number: place and length
        Pose rest;
        size_t obj = 0, vtx = 0, fac = 0;
        bool ok = false;
    };

    inline Rig read(const Bytes& b) {
        Rig r;
        if (b.size() < 12 || u32(b, 0) != 0x464F524D) return r; // "FORM"
        size_t obj_end = 0;
        for (size_t at = 12; at + 8 <= b.size();) {
            const uint32_t id = u32(b, at), n = u32(b, at + 4);
            if (n > b.size() || at + 8 + n > b.size()) return r;
            if (id == 0x4F424A31) { r.obj = at + 8; obj_end = at + 8 + n; }
            if (id == 0x56545831) r.vtx = at + 8;
            if (id == 0x46414331) r.fac = at + 8;
            at += 8 + n + (n & 1);
        }
        if (!r.obj || !r.vtx || !r.fac) return r;
        std::vector<std::vector<int>> kids;
        const uint32_t count = u16(b, r.obj);
        size_t p = r.obj + 4;
        for (uint32_t k = 0; k < count && p + 5 <= obj_end; k++) {
            const size_t size = u16(b, p) + 2;
            const int id = (int)u16(b, p + 3);
            if (b[p + 2] == 0x3D) {
                const uint32_t n = u16(b, p + 5);
                Bone bone{ p + 7 + 2 * n, id };
                if (bone.at + 36 > obj_end) return r;
                kids.emplace_back();
                for (uint32_t c = 0; c < n; c++) kids.back().push_back((int)u16(b, p + 7 + 2 * c));
                std::array<double, 9> t;
                for (int v = 0; v < 9; v++) t[v] = f32(b, bone.at + 4 * v);
                r.rest.push_back(t);
                r.records.push_back({ p, size });
                r.bones.push_back(bone);
            } else if (b[p + 2] == 0x3A) {
                r.meshes.push_back({ id, u16(b, p + 6), u16(b, p + 8) });
            }
            p += size;
        }
        if (r.bones.empty()) return r;
        std::vector<std::pair<int, int>> todo = { { 0, -1 } };
        while (!todo.empty() && r.walk.size() <= r.bones.size()) {
            const auto [n, parent] = todo.back();
            todo.pop_back();
            r.walk.push_back(n);
            r.bones[n].parent = parent;
            for (size_t i = kids[n].size(); i-- > 0;) {
                for (size_t k = 0; k < r.bones.size(); k++) if (r.bones[k].id == kids[n][i]) todo.push_back({ (int)k, n });
                for (size_t k = 0; k < r.meshes.size(); k++) if (r.meshes[k].id == kids[n][i]) r.bones[n].meshes.push_back((int)k);
            }
        }
        r.ok = r.walk.size() == r.bones.size();
        return r;
    }

    // A motion's (MTNX) first keys over the rest pose.
    inline Pose first_pose(const Bytes& m, Pose p) {
        if (m.size() < 24 || u32(m, 0) != 0x4D544E58) return {};
        const uint32_t tracks = u16(m, 8), values = u32(m, 20);
        for (uint32_t t = 0; t < tracks; t++) {
            const uint32_t rec = u32(m, 24 + 4 * t);
            if (rec + 16 > m.size()) return {};
            const int group = m[rec] == 0x17 ? 0 : m[rec] == 0x4C ? 1 : m[rec] == 0x1B ? 2 : -1, axis = m[rec + 1] - 0x45;
            const uint32_t node = u16(m, rec + 8), bone = node & 0x7FFF;
            if (!(node & 0x8000) || group < 0 || axis < 0 || axis > 2 || bone >= p.size()) continue;
            p[bone][group * 3 + axis] = f32(m, values + 4 * u16(m, rec + 12));
        }
        return p;
    }

    inline void world(const Rig& r, const Pose& p, std::vector<M>& turn, std::vector<V>& place) {
        turn.assign(p.size(), ONE);
        place.assign(p.size(), V{});
        for (int b : r.walk) {
            const int q = r.bones[b].parent;
            const M own = turned(&p[b][3]);
            const V at = { p[b][0], p[b][1], p[b][2] };
            turn[b] = q < 0 ? own : own * turn[q];
            place[b] = q < 0 ? at : at * turn[q] + place[q];
        }
    }

    inline std::vector<uint32_t> corners(const Bytes& b, const Rig& r, const std::vector<std::vector<uint32_t>>& faces, int bone) {
        std::vector<uint32_t> out;
        for (int k : r.bones[bone].meshes)
            for (uint32_t f = r.meshes[k].first; f < r.meshes[k].first + r.meshes[k].count && f < faces.size(); f++)
                out.insert(out.end(), faces[f].begin(), faces[f].end());
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }
    inline std::vector<std::vector<uint32_t>> faces(const Bytes& b, const Rig& r) {
        std::vector<std::vector<uint32_t>> out;
        size_t at = r.fac + 8;
        for (uint32_t n = u16(b, r.fac), i = 0; i < n && at < b.size(); i++) {
            const uint8_t type = b[at++];
            const int c = type == 0x35 ? 4 : type == 0x16 || type == 0x30 ? 3 : 0;
            if (c == 0) return {};
            out.emplace_back();
            for (int k = 0; k < c; k++, at += 12) out.back().push_back(u16(b, at));
            at += 5;
        }
        return out;
    }
    // The lowest corner of a model posed.
    inline double lowest(const Bytes& b, const Rig& r, const Pose& p) {
        std::vector<M> turn;
        std::vector<V> place;
        world(r, p, turn, place);
        const auto f = faces(b, r);
        const double unit = f32(b, r.vtx + 4);
        double low = 1e9;
        for (size_t n = 0; n < r.bones.size(); n++) for (uint32_t c : corners(b, r, f, (int)n)) {
            const size_t at = r.vtx + 8 + 9 * (size_t)c;
            V v;
            for (int k = 0; k < 3; k++) v[k] = (int16_t)u16(b, at + 2 * k) * unit * p[n][6 + k];
            low = std::min(low, (v * turn[n] + place[n])[1]);
        }
        return low;
    }

    // A motion's (MTNX) pose at a frame, over the rest pose: its keys' values, joined by cubics (tangents a frame).
    inline Pose pose_at(const Bytes& m, Pose p, double frame) {
        const uint32_t tracks = u16(m, 8), times = u32(m, 16), values = u32(m, 20);
        for (uint32_t t = 0; t < tracks; t++) {
            const uint32_t rec = u32(m, 24 + 4 * t);
            if (rec + 16 > m.size()) return p;
            const int group = m[rec] == 0x17 ? 0 : m[rec] == 0x4C ? 1 : m[rec] == 0x1B ? 2 : -1, axis = m[rec + 1] - 0x45;
            const uint32_t node = u16(m, rec + 8), bone = node & 0x7FFF, ft = u16(m, rec + 10), fv = u16(m, rec + 12), keys = u16(m, rec + 14);
            if (!(node & 0x8000) || group < 0 || axis < 0 || axis > 2 || bone >= p.size() || keys == 0) continue;
            const auto time = [&](uint32_t k) { return (double)u16(m, times + 2 * (ft + k)); };
            const auto value = [&](uint32_t k, int w) { return (double)f32(m, values + 4 * (fv + 3 * k + w)); };
            uint32_t k = 0;
            while (k + 1 < keys && time(k + 1) <= frame) k++;
            double v = value(k, 0);
            if (k + 1 < keys && frame > time(k)) {
                const double d = time(k + 1) - time(k), u = (frame - time(k)) / d, uu = u * u, uuu = uu * u;
                v = v * (2 * uuu - 3 * uu + 1) + value(k + 1, 0) * (3 * uu - 2 * uuu) + d * (value(k, 2) * (uuu - 2 * uu + u) + value(k + 1, 1) * (uuu - uu));
            }
            p[bone][group * 3 + axis] = v;
        }
        return p;
    }
    // A model's corners by the bone that carries them, to find its lowest in many poses.
    struct Corners {
        Rig rig;
        std::vector<std::vector<V>> at;
        explicit Corners(const Bytes& b) : rig(read(b)) {
            if (!rig.ok) return;
            const auto f = faces(b, rig);
            const double unit = f32(b, rig.vtx + 4);
            at.resize(rig.bones.size());
            for (size_t n = 0; n < at.size(); n++) for (uint32_t c : corners(b, rig, f, (int)n)) {
                const size_t q = rig.vtx + 8 + 9 * (size_t)c;
                at[n].push_back({ (int16_t)u16(b, q) * unit, (int16_t)u16(b, q + 2) * unit, (int16_t)u16(b, q + 4) * unit });
            }
        }
        double lowest(const Pose& p) const {
            std::vector<M> turn;
            std::vector<V> place;
            world(rig, p, turn, place);
            double low = 1e9;
            for (size_t n = 0; n < at.size(); n++) for (const V& v : at[n])
                low = std::min(low, (V{ v[0] * p[n][6], v[1] * p[n][7], v[2] * p[n][8] } * turn[n] + place[n])[1]);
            return low;
        }
    };
    // A motion moved to him, `b` (from `own`, the stand-in's), with his height put right wherever his longer limbs go through
    // the floor the stand-in rests on (a crouch, a leg thrown out, a seat): his lowest corner where the stand-in's is. Up in
    // the air he is only ever lifted; far under the floor (hung from a bar, in water) he is left as he was moved.
    inline void planted(Bytes& b, const Bytes& own, const Corners& stand, const Corners& his, double floor) {
        if (!stand.rig.ok || !his.rig.ok || stand.rig.bones.size() != his.rig.bones.size()) return;
        const uint32_t tracks = u16(b, 8), times = u32(b, 16), values = u32(b, 20);
        uint32_t last = 0, y = 0;
        for (uint32_t t = 0; t < tracks; t++) {
            const uint32_t rec = u32(b, 24 + 4 * t);
            if (rec + 16 > b.size()) return;
            const uint32_t keys = u16(b, rec + 14);
            if (keys > 0) last = std::max(last, u16(b, times + 2 * (u16(b, rec + 10) + keys - 1)));
            if (b[rec] == 0x17 && b[rec + 1] == 0x46 && u16(b, rec + 8) == 0x8000) y = rec;
        }
        if (y == 0 || last > 600) return;
        std::vector<double> at(last + 1);
        double most = 0;
        for (uint32_t f = 0; f <= last; f++) {
            const Pose p = pose_at(b, his.rig.rest, f);
            const double theirs = stand.lowest(pose_at(own, stand.rig.rest, f));
            double by = theirs - his.lowest(p);
            if (by < 0) by *= std::clamp(1.0 - (theirs - floor - 6) / 20, 0.0, 1.0);
            by *= std::clamp(1.0 - (floor - 10 - theirs) / 20, 0.0, 1.0);
            at[f] = p[0][1] + by;
            most = std::max(most, fabs(by));
        }
        if (most < 1.5) return;
        while (b.size() & 3) b.push_back(0);
        const size_t first_time = b.size();
        for (uint32_t f = 0; f <= last; f++) { b.push_back((uint8_t)(f >> 8)); b.push_back((uint8_t)f); }
        while (b.size() & 3) b.push_back(0);
        const size_t first_value = b.size();
        if ((first_time - times) / 2 > 0xFFFF || (first_value - values) / 4 + 3 * at.size() > 0xFFFF) return;
        b.resize(first_value + 12 * at.size());
        for (uint32_t f = 0; f <= last; f++) {
            const double slope = (at[std::min(f + 1, last)] - at[f == 0 ? 0 : f - 1]) / (f == 0 || f == last ? 1 : 2);
            setf(b, first_value + 12 * f, at[f]);
            setf(b, first_value + 12 * f + 4, last == 0 ? 0 : slope);
            setf(b, first_value + 12 * f + 8, last == 0 ? 0 : slope);
        }
        set16(b, y + 10, (uint32_t)(first_time - times) / 2);
        set16(b, y + 12, (uint32_t)(first_value - values) / 4);
        set16(b, y + 14, last + 1);
        set32(b, 4, (uint32_t)b.size() - 4);
    }

    // How a motion's translation tracks are carried over: by the stand-in's bone number, what to add. The body's height
    // below its rest (a crouch, a seat) is in his longer legs' measure.
    struct Carry {
        std::vector<V> shift;
        double rest_y = 0, legs = 1;
        std::vector<M> turn;   // (made: what his mesh was turned by, by the stand-in's bones,
        std::vector<int> to;   // whose of his each is,
        double size = 1;       // and how big he was made: for `brought`)
        double value(int bone, int axis, double v) const {
            if (bone < 0 || bone >= (int)shift.size()) return v;
            if (bone == 0 && axis == 1 && v < rest_y) return rest_y + shift[0][1] + (v - rest_y) * legs;
            return v + shift[bone][axis];
        }
        double slope(int bone, int axis, double v, double s) const { return bone == 0 && axis == 1 && v < rest_y ? s * legs : s; }
        bool ok() const { return !shift.empty(); }
    };

    // A model's own motion, its idle, played where a scene gives it none (MP1's rules screens): the stand-in's in place of
    // his. MTN1, one a bone: u16 object, u8 tracks, u16 last frame, then each track: u16 size, u8, u8 kind, u16, u16 last
    // frame, u8 axis, two bytes, u8 keys, and the keys: u16 frame, value, tangents.
    inline Bytes with_motions(const Bytes& own, const Bytes& stand, const Rig& o, const Rig& s, const std::vector<int>& to, const Carry& carry) {
        Bytes motions;
        const auto chunk = [](Bytes& out, const Bytes& b, size_t at, size_t whole) {
            out.insert(out.end(), b.begin() + at, b.begin() + at + whole);
            if (whole & 1) out.push_back(0);
        };
        for (size_t at = 12; at + 8 <= stand.size();) {
            const size_t n = u32(stand, at + 4);
            if (at + 8 + n > stand.size()) return own;
            if (u32(stand, at) == 0x4D544E31) { // "MTN1"
                Bytes c(stand.begin() + at, stand.begin() + at + 8 + n);
                for (size_t b = 0; b < s.bones.size(); b++) if (s.bones[b].id == (int)u16(c, 8)) {
                    set16(c, 8, (uint32_t)o.bones[to[b]].id);
                    size_t t = 13;
                    for (int k = 0; k < c[10] && t + 12 <= c.size(); k++) {
                        const size_t size = u16(c, t);
                        const int axis = c[t + 8] - 0x45, keys = c[t + 11];
                        if (size != 10 + 14 * (size_t)keys || t + 2 + size > c.size()) return own;
                        for (int j = 0; c[t + 3] == 0x17 && axis >= 0 && axis <= 2 && j < keys; j++) {
                            const size_t v = t + 12 + 14 * (size_t)j + 2;
                            const double old = f32(c, v), in = f32(c, v + 4), go = f32(c, v + 8);
                            setf(c, v, carry.value((int)b, axis, old));
                            setf(c, v + 4, carry.slope((int)b, axis, old, in));
                            setf(c, v + 8, carry.slope((int)b, axis, old, go));
                        }
                        t += 2 + size;
                    }
                    chunk(motions, c, 0, c.size());
                    break;
                }
            }
            at += 8 + n + (n & 1);
        }
        if (motions.empty()) return own;
        Bytes out(own.begin(), own.begin() + 12);
        bool put = false;
        for (size_t at = 12; at + 8 <= own.size();) {
            const size_t n = u32(own, at + 4);
            if (u32(own, at) == 0x4D544E31) {
                if (!put) out.insert(out.end(), motions.begin(), motions.end());
                put = true;
            } else {
                chunk(out, own, at, 8 + n);
            }
            at += 8 + n + (n & 1);
        }
        set32(out, 4, (uint32_t)out.size() - 8);
        return put ? out : own;
    }

    // A model on the stand-in's own bones (the same rest), its movement carried over to his; empty if it is another's.
    inline Bytes moved(const Bytes& b, const Bytes& stand, const Carry& carry) {
        const Rig r = read(b), s = read(stand);
        if (!r.ok || !s.ok || !carry.ok() || r.bones.size() != s.bones.size()) return {};
        for (size_t n = 0; n < s.bones.size(); n++) {
            if (r.bones[n].parent != s.bones[n].parent) return {};
            for (int c = 0; n > 0 && c < 3; c++) if (fabs(r.rest[n][c] - s.rest[n][c]) > 0.01) return {};
        }
        std::vector<int> to(s.bones.size());
        for (size_t n = 0; n < to.size(); n++) to[n] = (int)n;
        return with_motions(b, b, r, r, to, carry);
    }

    // A turn as angles (degrees), the nearer of its two names to `was`, the frame before's, without a jump round.
    inline std::array<double, 3> angles(const M& m, const double* was) {
        std::array<double, 3> e;
        e[1] = asin(std::clamp(-m[0][2], -1.0, 1.0));
        if (fabs(cos(e[1])) > 1e-5) { e[0] = atan2(m[1][2], m[2][2]); e[2] = atan2(m[0][1], m[0][0]); }
        else { e[0] = 0; e[2] = atan2(-m[1][0], m[1][1]); }
        for (double& v : e) v /= DEG;
        if (was == nullptr) return e;
        std::array<double, 3> other = { e[0] + 180, 180 - e[1], e[2] + 180 };
        double off[2] = { 0, 0 };
        for (int k = 0; k < 3; k++) {
            e[k] -= 360 * round((e[k] - was[k]) / 360);
            other[k] -= 360 * round((other[k] - was[k]) / 360);
            off[0] += fabs(e[k] - was[k]);
            off[1] += fabs(other[k] - was[k]);
        }
        return off[1] < off[0] ? other : e;
    }

    // A motion (its name and marks `motion`'s) of the body's place and each bone's turn, frame by frame.
    inline Bytes written(const Bytes& motion, const std::vector<std::vector<double>>& track, uint32_t last) {
        // Each track's keys: every 12th frame, or as many as it takes to be within half a degree of it.
        std::vector<uint32_t> times;
        std::vector<double> values;
        struct Track { uint32_t time, value, keys; };
        std::vector<Track> done;
        for (const std::vector<double>& t : track) {
            std::vector<uint32_t> at;
            const auto slope = [&](uint32_t f) { return (t[std::min(f + 1, last)] - t[f == 0 ? 0 : f - 1]) / (f == 0 || f == last ? 1 : 2); };
            if (*std::max_element(t.begin(), t.end()) - *std::min_element(t.begin(), t.end()) < 0.05) at = { 0 };
            for (uint32_t step : { 12u, 8u, 6u, 4u, 3u, 2u, 1u }) {
                if (!at.empty()) break;
                for (uint32_t f = 0; f < last; f += step) at.push_back(f);
                at.push_back(last);
                double most = 0;
                for (size_t k = 0; k + 1 < at.size(); k++) for (uint32_t f = at[k]; f < at[k + 1]; f++) {
                    const double d = at[k + 1] - at[k], u = (f - at[k]) / d, uu = u * u, uuu = uu * u;
                    most = std::max(most, fabs(t[at[k]] * (2 * uuu - 3 * uu + 1) + t[at[k + 1]] * (3 * uu - 2 * uuu) + d * (slope(at[k]) * (uuu - 2 * uu + u) + slope(at[k + 1]) * (uuu - uu)) - t[f]));
                }
                if (most > 0.5 && step > 1) at.clear();
            }
            done.push_back({ (uint32_t)times.size(), (uint32_t)values.size(), (uint32_t)at.size() });
            for (uint32_t f : at) {
                times.push_back(f);
                values.push_back(t[f]);
                values.push_back(at.size() == 1 ? 0 : slope(f));
                values.push_back(at.size() == 1 ? 0 : slope(f));
            }
        }
        if (values.size() > 0xFFFF) return {};
        const auto even = [](size_t v) { return (v + 3) & ~(size_t)3; };
        const size_t count = done.size(), kinds = 24 + 4 * count, first_time = even(kinds + count), first_value = even(first_time + 2 * times.size()), records = first_value + 4 * values.size();
        Bytes b(records + 16 * count);
        std::copy(motion.begin(), motion.begin() + 4, b.begin());
        set32(b, 4, (uint32_t)b.size() - 4);
        set16(b, 8, (uint32_t)count);
        set16(b, 10, last);
        set32(b, 12, (uint32_t)kinds);
        set32(b, 16, (uint32_t)first_time);
        set32(b, 20, (uint32_t)first_value);
        for (size_t k = 0; k < count; k++) {
            const size_t r = records + 16 * k;
            set32(b, 24 + 4 * k, (uint32_t)r);
            b[kinds + k] = 0x0D;
            b[r] = k < 3 ? 0x17 : 0x4C;
            b[r + 1] = (uint8_t)(0x45 + k % 3);
            b[r + 2] = 0x23;
            set32(b, r + 4, last);
            set16(b, r + 8, 0x8000 | (k < 3 ? 0 : (uint32_t)(k / 3 - 1)));
            set16(b, r + 10, done[k].time);
            set16(b, r + 12, done[k].value);
            set16(b, r + 14, done[k].keys);
        }
        for (size_t k = 0; k < times.size(); k++) set16(b, first_time + 2 * k, times[k]);
        for (size_t k = 0; k < values.size(); k++) setf(b, first_value + 4 * k, values[k]);
        return b;
    }

    // A motion moved to him, `b` (from `own`, the stand-in's), in which the hands hold something that stands by itself (the
    // drill of Crazy Cutter, the violin and the drums of Mario Bandstand): his arms bent anew, frame by frame, for his hands to
    // be where the stand-in's are (the left one `left` from there). (His shoulders are higher and his arms longer: they flew round the handle.)
    inline void held(Bytes& b, const Bytes& own, const Corners& stand, const Corners& his, const V& left) {
        const size_t n = his.rig.bones.size();
        if (!stand.rig.ok || !his.rig.ok || stand.rig.bones.size() != n || b.size() < 24) return;
        const uint32_t last = u16(b, 10);
        if (last == 0 || last > 600) return;
        struct Arm { int upper, fore, hook; V his, theirs; }; // (the glove is the forearm's own: what the right one carries
        std::vector<Arm> arms;                                // hangs at its end, and the left one is the same turned round)
        const auto kid = [&](int of) { for (size_t k = 0; k < n; k++) if (his.rig.bones[k].parent == of) return (int)k; return -1; };
        for (size_t k = 1; k < n; k++) if (his.rig.bones[k].parent == 0 && stand.rig.rest[k][1] > 8 && fabs(stand.rig.rest[k][0]) > 6) {
            const int fore = kid((int)k);
            if (fore >= 0) arms.push_back({ (int)k, fore, kid(fore), {}, {} });
        }
        if (arms.size() != 2 || (arms[0].hook < 0) == (arms[1].hook < 0)) return;
        const int hook = std::max(arms[0].hook, arms[1].hook);
        for (Arm& arm : arms) for (int k = 0; k < 3; k++) {
            const double round = arm.hook < 0 && k == 0 ? -1 : 1;
            arm.his[k] = his.rig.rest[hook][k] * round;
            arm.theirs[k] = stand.rig.rest[hook][k] * round;
        }
        const auto length = [](const V& v) { return sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); };
        std::vector<std::vector<double>> track(3 + 3 * n, std::vector<double>(last + 1));
        for (uint32_t f = 0; f <= last; f++) {
            const Pose p = pose_at(b, his.rig.rest, f);
            std::vector<M> turn, theirs;
            std::vector<V> place, goal;
            world(his.rig, p, turn, place);
            world(stand.rig, pose_at(own, stand.rig.rest, f), theirs, goal);
            std::vector<M> now = turn;
            for (const auto& [upper, fore, carries, tip, tip_theirs] : arms) {
                const V a = place[fore] - place[upper], c = tip * turn[fore], to = tip_theirs * theirs[fore] + goal[fore] - place[upper] + (carries < 0 ? left : V{});
                const double la = length(a), lc = length(c), whole = length(to);
                if (la < 1e-3 || lc < 1e-3 || whole < 1e-3) return;
                const double d = std::clamp(whole, fabs(la - lc) + 0.01, la + lc - 0.01), x = (la * la - lc * lc + d * d) / (2 * d);
                V dir = to, out = a;
                for (double& v : dir) v /= whole;
                double along = 0;
                for (int k = 0; k < 3; k++) along += a[k] * dir[k];
                for (int k = 0; k < 3; k++) out[k] -= along * dir[k];
                const double side = std::max(length(out), 1e-6), high = sqrt(std::max(0.0, la * la - x * x));
                V elbow, rest;
                for (int k = 0; k < 3; k++) { elbow[k] = dir[k] * x + out[k] / side * high; rest[k] = dir[k] * d - elbow[k]; }
                now[upper] = turn[upper] * between(a, elbow);
                now[fore] = turn[fore] * between(c, rest);
            }
            for (int k = 0; k < 3; k++) track[k][f] = p[0][k];
            for (size_t k = 0; k < n; k++) {
                const int parent = his.rig.bones[k].parent;
                const double was[3] = { track[3 + 3 * k][f == 0 ? 0 : f - 1], track[4 + 3 * k][f == 0 ? 0 : f - 1], track[5 + 3 * k][f == 0 ? 0 : f - 1] };
                const auto e = angles(parent < 0 ? now[k] : now[k] * flipped(now[parent]), f == 0 ? nullptr : was);
                for (int j = 0; j < 3; j++) track[3 + 3 * k + j][f] = e[j];
            }
        }
        Bytes made = written(b, track, last);
        if (!made.empty()) b = std::move(made);
    }

    // A motion of his own (`motion`, for the bones of `own`) as one for him made over (`his`, by the same `carry`): the pose
    // itself, bone by bone, and as high over `floor` as he is over his own (where `own_idle` rests).
    inline Bytes brought(const Bytes& motion, const Corners& own, const Bytes& own_idle, const Corners& his, const Carry& carry, double floor) {
        const size_t n = his.rig.bones.size();
        if (!own.rig.ok || !his.rig.ok || carry.turn.size() != n || carry.to.size() != n || motion.size() < 24 || u32(motion, 0) != 0x4D544E58) return {};
        const uint32_t last = u16(motion, 10);
        if (last == 0 || last > 600) return {};
        const double ground = own.lowest(pose_at(own_idle, own.rig.rest, 0));
        const V from = { own.rig.rest[0][0], 0, own.rig.rest[0][2] };
        std::vector<std::vector<double>> track(3 + 3 * n, std::vector<double>(last + 1)); // the body's place, then each bone's turn
        for (uint32_t f = 0; f <= last; f++) {
            const Pose p = pose_at(motion, own.rig.rest, f);
            std::vector<M> turn, mine(n);
            std::vector<V> place;
            world(own.rig, p, turn, place);
            Pose q = his.rig.rest;
            for (int b : his.rig.walk) {
                const int parent = his.rig.bones[b].parent;
                mine[b] = flipped(carry.turn[b]) * turn[carry.to[b]];
                const M m = parent < 0 ? mine[b] : mine[b] * flipped(mine[parent]);
                double e[3];
                e[1] = asin(std::clamp(-m[0][2], -1.0, 1.0));
                if (fabs(cos(e[1])) > 1e-5) { e[0] = atan2(m[1][2], m[2][2]); e[2] = atan2(m[0][1], m[0][0]); }
                else { e[0] = 0; e[2] = atan2(-m[1][0], m[1][1]); }
                for (int k = 0; k < 3; k++) e[k] /= DEG;
                // (the same turn has two names: the nearer to the frame before, without a jump round)
                double other[3] = { e[0] + 180, 180 - e[1], e[2] + 180 }, off[2] = { 0, 0 };
                for (int k = 0; f > 0 && k < 3; k++) {
                    const double was = track[3 + 3 * b + k][f - 1];
                    e[k] -= 360 * round((e[k] - was) / 360);
                    other[k] -= 360 * round((other[k] - was) / 360);
                    off[0] += fabs(e[k] - was);
                    off[1] += fabs(other[k] - was);
                }
                for (int k = 0; k < 3; k++) q[b][3 + k] = track[3 + 3 * b + k][f] = f > 0 && off[1] < off[0] ? other[k] : e[k];
            }
            q[0][0] = his.rig.rest[0][0] + (p[0][0] - from[0]) * carry.size;
            q[0][2] = his.rig.rest[0][2] + (p[0][2] - from[2]) * carry.size;
            q[0][1] += floor + (own.lowest(p) - ground) * carry.size - his.lowest(q);
            for (int k = 0; k < 3; k++) track[k][f] = q[0][k];
        }
        return written(motion, track, last);
    }

    // `own` made over on `stand`'s skeleton, `size` times as big; empty if it can't be.
    inline Bytes made(const Bytes& own, const Bytes& stand, const Bytes& own_idle, const Bytes& stand_idle, bool along, double size, Carry& carry) {
        const Rig o = read(own), s = read(stand);
        if (!o.ok || !s.ok || o.bones.size() != s.bones.size()) return {};
        const size_t n = s.bones.size();
        std::vector<int> to(n); // the stand-in's bone -> own's
        for (size_t i = 0; i < n; i++) to[s.walk[i]] = o.walk[i];
        const Pose po = first_pose(own_idle, o.rest), ps = first_pose(stand_idle, s.rest);
        if (po.empty() || ps.empty()) return {};
        for (size_t b = 0; b < n; b++) if (s.bones[b].parent >= 0 && to[s.bones[b].parent] != o.bones[to[b]].parent) return {};
        std::vector<M> wo, ws, a(n);
        std::vector<V> to_at, ts;
        world(o, po, wo, to_at);
        world(s, ps, ws, ts);
        for (size_t b = 0; b < n; b++) {
            M lay = ONE;
            int kid = -1, kids = 0;
            for (size_t k = 0; k < n; k++) if (s.bones[k].parent == (int)b) { kid = (int)k; kids++; }
            if (along && kids == 1 && s.bones[b].parent >= 0) lay = between(to_at[to[kid]] - to_at[to[b]], ts[kid] - ts[b]);
            a[b] = wo[to[b]] * lay * flipped(ws[b]);
        }
        const auto f = faces(own, o);
        if (f.empty()) return {};
        const double whole = o.rest[0][6] * size; // the root's scale is the whole character's
        // The corners: his own bone's scale in, the turn, the stand-in's bone's scale out.
        const double unit = f32(own, o.vtx + 4);
        const uint32_t count = u16(own, o.vtx);
        std::vector<V> place(count), normal(count);
        for (uint32_t c = 0; c < count; c++) for (int k = 0; k < 3; k++) {
            place[c][k] = (int16_t)u16(own, o.vtx + 8 + 9 * (size_t)c + 2 * k) * unit;
            normal[c][k] = (int8_t)own[o.vtx + 8 + 9 * (size_t)c + 6 + k];
        }
        double most = 0;
        for (size_t b = 0; b < n; b++) for (uint32_t c : corners(own, o, f, to[b])) {
            if (c >= count) return {};
            for (int k = 0; k < 3; k++) place[c][k] *= whole * (b == 0 ? 1.0 : o.rest[to[b]][6 + k]);
            place[c] = place[c] * a[b];
            normal[c] = normal[c] * a[b];
            for (int k = 0; k < 3; k++) if (s.rest[b][6 + k] != 0) place[c][k] /= s.rest[b][6 + k];
            for (int k = 0; k < 3; k++) most = std::max(most, fabs(place[c][k]));
        }
        Bytes out = own;
        const double unit2 = std::max(unit, most / 32000.0);
        setf(out, o.vtx + 4, unit2);
        for (uint32_t c = 0; c < count; c++) for (int k = 0; k < 3; k++) {
            set16(out, o.vtx + 8 + 9 * (size_t)c + 2 * k, (uint16_t)(int16_t)std::clamp(lround(place[c][k] / unit2), -32767l, 32767l));
            out[o.vtx + 8 + 9 * (size_t)c + 6 + k] = (uint8_t)(int8_t)std::clamp(lround(normal[c][k]), -127l, 127l);
        }
        // The bones: the stand-in's rest turn and scale, his own places.
        Pose rest = s.rest;
        for (size_t b = 1; b < n; b++) {
            const auto& t = o.rest[to[b]];
            const V at = V{ t[0] * whole, t[1] * whole, t[2] * whole } * a[s.bones[b].parent];
            for (int k = 0; k < 3; k++) rest[b][k] = at[k];
            // (Waluigi's shoulders stand wide of him, for arms held out; hung down as Luigi's, they left a gap)
            if (along && s.bones[b].parent == 0 && at[1] > 15 && fabs(at[0]) > 8) {
                rest[b][0] -= at[0] > 0 ? 5.5 : -5.5;
                rest[b][1] -= 4;
            }
        }
        // ... in the stand-in's order.
        const auto write = [&](Bytes& file) {
            Bytes objects;
            size_t from = o.obj + 4;
            for (size_t b = 0; b < n; b++) {
                const auto [at, len] = o.records[b];
                objects.insert(objects.end(), own.begin() + from, own.begin() + at);
                Bytes rec(own.begin() + o.records[to[b]].first, own.begin() + o.records[to[b]].first + o.records[to[b]].second);
                const size_t q = o.bones[to[b]].at - o.records[to[b]].first;
                for (int k = 0; k < 9; k++) setf(rec, q + 4 * k, rest[b][k]);
                objects.insert(objects.end(), rec.begin(), rec.end());
                from = at + len;
            }
            std::copy(objects.begin(), objects.end(), file.begin() + o.obj + 4); // the same bytes in all
        };
        write(out);
        // The feet where the stand-in's are, idle.
        carry.shift.assign(n, V{});
        carry.turn = a;
        carry.to = to;
        carry.size = size;
        for (size_t b = 1; b < n; b++) for (int k = 0; k < 3; k++) carry.shift[b][k] = rest[b][k] - s.rest[b][k];
        Pose idle = ps;
        for (size_t b = 1; b < n; b++) for (int k = 0; k < 3; k++) idle[b][k] += carry.shift[b][k];
        const double up = lowest(stand, s, ps) - lowest(out, read(out), idle);
        carry.shift[0] = { 0, up, 0 };
        carry.rest_y = ps[0][1];
        carry.legs = ps[0][1] > 1 ? (ps[0][1] + up) / ps[0][1] : 1;
        rest[0][1] += up;
        write(out);
        return with_motions(out, stand, o, s, to, carry);
    }
}
