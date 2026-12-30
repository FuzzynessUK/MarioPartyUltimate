// The Minigames page's five large buttons (and Challenges' own): pictures of the minigames behind the words, changing one after the other.
// The pictures are the ones of the games' own rules' pages, read out of the player's ROMs (mpu_minigame_pictures); the
// frames, words and icons are ours (assets/ultimate/b_m_*.png: tools/art/button_art.py).
namespace modes {
    constexpr int W = 520, H = 236;              // a button, dp
    constexpr int Inset = 7, Round = 21;         // its picture's place in it (its edge lies under the frame) and corners
    constexpr int FaceW = (W - 2 * Inset) * 3 / 2, FaceH = (H - 2 * Inset) * 3 / 2; // pixels
    struct Set { int button; std::vector<int> pics; }; // (a game's number * 1000 + the picture's file)
    const std::vector<Set>& sets() { // three beside each other; many: the wall
        static const std::vector<Set> all = {
            { 0, { 3079, 2086, 3143 } }, { 1, { 2076, 3155, 3165 } }, { 3, { 2162, 3163, 2106 } },
            { 2, { 2094, 3113, 2084, 3207, 2158, 3097, 3105, 2148, 3143, 2198, 3183, 2086, 3093, 2104, 3139, 2114, 3119, 3201, 2054, 3109 } },
            { 0, { 2100, 3151, 2050 } }, { 1, { 3121, 2052, 3157 } }, { 3, { 3177, 2132, 3089 } },
            { 2, { 2044, 3075, 2096, 3115, 2166, 3081, 2108, 3153, 2046, 3199, 2130, 3165, 2168, 3087, 2142, 3137, 2126, 3111, 2202, 3203 } },
            { 0, { 3109, 2148, 3119 } }, { 1, { 2158, 3167, 2118 } }, { 3, { 2206, 3085, 2124 } },
            { 4, { 3227, 2126, 2122 } }, { 4, { 2132, 3227, 2162 } }, { 4, { 2124, 3145, 3227 } }, { 5, { 3227, 3137, 3227 } },
            { 6, { 2172, 2176, 2180 } }, { 6, { 2174, 2178, 2172 } }, { 7, { 2122 } },
            { 0, { 3205, 2168, 3169 } }, { 1, { 2090, 3091, 2198 } }, { 3, { 3145, 2098, 3173 } },
        };
        return all;
    }
    using Picture = std::vector<uint8_t>; // 128 x 96, RGB
    // A picture at (x, y) of a place of w x h it covers, smooth.
    std::array<float, 3> at(const Picture& p, float x, float y, float w, float h) {
        constexpr float L = 2, T = 2, PW = 124, PH = 92; // (without the edge it has)
        const float k = std::max(w / PW, h / PH);
        const float u = std::clamp(L + PW / 2 + (x - w / 2) / k - 0.5f, L, L + PW - 1), v = std::clamp(T + PH / 2 + (y - h / 2) / k - 0.5f, T, T + PH - 1);
        const auto weights = [](float t) { // (Catmull-Rom)
            return std::array<float, 4>{ -0.5f * t + t * t - 0.5f * t * t * t, 1 - 2.5f * t * t + 1.5f * t * t * t, 0.5f * t + 2 * t * t - 1.5f * t * t * t, -0.5f * t * t + 0.5f * t * t * t };
        };
        const int iu = (int)u, iv = (int)v;
        const auto a = weights(u - iu), b = weights(v - iv);
        std::array<float, 3> out{};
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
            const uint8_t* q = &p[(std::clamp(iv + j - 1, 2, 93) * 128 + std::clamp(iu + i - 1, 2, 125)) * 3];
            for (int c = 0; c < 3; c++) out[c] += a[i] * b[j] * q[c];
        }
        for (float& c : out) c = std::clamp(c, 0.0f, 255.0f);
        return out;
    }
    std::vector<char> face(const std::vector<Picture>& pics) {
        std::vector<char> out(size_t(FaceW) * FaceH * 4);
        const float w = FaceW, h = FaceH, n = (float)pics.size(), lean = h * 0.28f, part = (w + lean) / n;
        const bool wall = pics.size() > 6;
        const float turn = 0.122f, c = std::cos(turn), s = std::sin(turn), cw = w * 0.25f, ch = h * 0.34f, gap = 2.2f; // (the wall: 5 by 4)
        for (int y = 0; y < FaceH; y++) for (int x = 0; x < FaceW; x++) {
            float sum[4] = {};
            for (int k = 0; k < 4; k++) { // (each pixel in four)
                const float px = x + 0.25f + 0.5f * (k & 1), py = y + 0.25f + 0.5f * (k >> 1);
                const float r = Round * 1.5f, dx = std::max({ r - px, px - (w - r), 0.0f }), dy = std::max({ r - py, py - (h - r), 0.0f });
                if (dx * dx + dy * dy > r * r) continue;
                std::array<float, 3> rgb;
                if (wall) {
                    const float qx = px - w / 2, qy = py - h / 2, ux = qx * c - qy * s + cw * 2.5f, uy = qx * s + qy * c + ch * 2;
                    const int i = std::clamp((int)std::floor(ux / cw), 0, 4), j = std::clamp((int)std::floor(uy / ch), 0, 3);
                    const float ix = ux - i * cw, iy = uy - j * ch;
                    if (ix < gap || iy < gap || ix > cw - gap || iy > ch - gap) rgb = { 110, 50, 170 };
                    else rgb = at(pics[j * 5 + i], ix, iy, cw, ch);
                } else {
                    const float ux = px + lean * py / h;
                    const int i = std::clamp((int)(ux / part), 0, (int)pics.size() - 1);
                    if (i > 0 && ux - i * part < 3.6f) rgb = { 255, 255, 255 };
                    else rgb = at(pics[i], px - (i * part - lean), py, part + lean, h);
                }
                for (int q = 0; q < 3; q++) sum[q] += rgb[q];
                sum[3] += 1;
            }
            char* o = &out[(size_t(y) * FaceW + x) * 4];
            for (int q = 0; q < 3; q++) o[q] = (char)(uint8_t)(sum[3] > 0 ? sum[q] / sum[3] + 0.5f : 0);
            o[3] = (char)(uint8_t)(sum[3] * 63.75f);
        }
        return out;
    }

    // Made in the background, given to the page as they come.
    std::mutex made_mutex;
    std::vector<std::pair<int, std::vector<char>>> made; // (a set's number)
    bool begun = false;
    void load() {
        if (begun || recomp::get_rom().empty()) return;
        begun = true;
        std::thread([]() {
            std::vector<int> want;
            for (const Set& s : sets()) for (const int p : s.pics) if (std::find(want.begin(), want.end(), p) == want.end()) want.push_back(p);
            const auto t0 = std::chrono::steady_clock::now();
            const std::vector<Picture> got = mpu_minigame_pictures(want);
            for (size_t k = 0; k < sets().size(); k++) {
                std::vector<Picture> pics;
                for (const int p : sets()[k].pics) {
                    const Picture& one = got[std::find(want.begin(), want.end(), p) - want.begin()];
                    if (!one.empty()) pics.push_back(one);
                }
                if (pics.size() != sets()[k].pics.size()) continue; // (a game's ROM not here)
                std::vector<char> done = face(pics);
                std::lock_guard lock{ made_mutex };
                made.push_back({ (int)k, std::move(done) });
            }
            fprintf(stderr, "[ultimate-ui] the Minigames page's pictures: %d ms\n", (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        }).detach();
    }

    struct Show {
        Image* layer[2] = {};   // the one seen, and over it the one that comes
        std::vector<int> there; // its sets that are ready
        int now = -1;           // which of them is seen
        double since = 0;       // when the next one began to come, or 0
    } shows[8];
    Label* about = nullptr;
    double last_change = 0;
    int next_button = 0;
    std::string name(int set) { return "?/mpu_mg_face_" + std::to_string(set); }
    // Each frame while the title is up: every two seconds one of the five has its next picture come in.
    void update(bool shown) {
        {
            std::lock_guard lock{ made_mutex };
            for (auto& [k, pixels] : made) {
                queue_image_from_bytes_rgba32(name(k), pixels, FaceW, FaceH);
                Show& s = shows[sets()[k].button];
                s.there.push_back(k);
                if (s.now < 0 && s.layer[0] != nullptr) { s.now = 0; s.layer[0]->set_src(name(k)); s.layer[0]->set_opacity(1); }
            }
            made.clear();
        }
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (!shown) { last_change = t; return; }
        for (Show& s : shows) {
            if (s.since == 0) continue;
            const float k = std::min((float)(t - s.since) / 0.7f, 1.0f);
            s.layer[1]->set_opacity(k * k * (3 - 2 * k));
            if (k < 1) continue;
            s.layer[0]->set_src(name(s.there[s.now]));
            s.since = 0;
        }
        if (t - last_change < 2) return;
        last_change = t;
        Show& s = shows[next_button];
        next_button = (next_button + 1) % 5;
        if (s.there.size() < 2 || s.since != 0) return;
        s.now = (s.now + 1) % (int)s.there.size();
        s.layer[1]->set_opacity(0);
        s.layer[1]->set_src(name(s.there[s.now]));
        s.since = t;
    }

    Button* button(ContextId& ctx, Element* row, int which, const char* picture, const char* words, void (*press)()) {
        static const Color plain[8] = { { 30, 160, 74, 255 }, { 34, 122, 232, 255 }, { 128, 84, 226, 255 }, { 240, 134, 24, 255 }, { 226, 66, 110, 255 }, { 34, 122, 232, 255 }, { 92, 104, 142, 255 }, { 200, 60, 20, 255 } };
        Button* b = ctx.create_element<Button>(row, "", ButtonStyle::Basic);
        for (const char* c : { "mpb", "mpb-large", "mpb-basic" }) b->set_class(c, false);
        b->set_class("mpu-art");
        b->set_padding(0, Unit::Dp);
        b->set_flex_shrink(0);
        b->set_width(W, Unit::Dp);
        b->set_height(H, Unit::Dp);
        b->set_min_height(H, Unit::Dp);
        b->set_max_height(H, Unit::Dp);
        const auto place = [](Element* e, float in) {
            e->set_position(Position::Absolute);
            e->set_left(in, Unit::Dp);
            e->set_top(in, Unit::Dp);
            e->set_width(W - 2 * in, Unit::Dp);
            e->set_height(H - 2 * in, Unit::Dp);
            e->set_pointer_events(PointerEvents::None);
        };
        Element* under = ctx.create_element<Element>(b); // (until the pictures are there, or without them)
        place(under, Inset);
        under->set_background_color(plain[which]);
        under->set_border_radius(Round, Unit::Dp);
        for (Image*& i : shows[which].layer) {
            i = ctx.create_element<Image>(b, "");
            place(i, Inset);
            i->set_opacity(0);
        }
        for (int lit = 0; lit < 2; lit++) {
            Image* i = ctx.create_element<Image>(b, std::string("?/mpu_b_m_") + picture + (lit ? "_on" : ""));
            place(i, -12);
            i->set_class(lit ? "mpu-lit" : "mpu-unlit");
        }
        b->set_looked_at_callback([words](bool on) { if (on && about != nullptr && words[0] != 0) about->set_text(words); });
        b->add_pressed_callback(press);
        return b;
    }
}
