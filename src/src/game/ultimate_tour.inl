// Minigame Mode's tournament (part of ultimate_ui.cpp): its settings on the party page, the pool of minigames, and the
// table the players look at while it is played (patches/ultimate_tour.h plays it and says what to show).

namespace tour {
    constexpr int kCount = int(sizeof(mpu_data::sMpuMinigames) / sizeof(mpu_data::sMpuMinigames[0]));
    constexpr int kPoolWords = 6;
    static_assert(kCount <= kPoolWords * 32);
    constexpr int kTypesIn[5] = { 0, 1, 2, 3, 4 };
    const char* const kTypeWords[5] = { "4 Player", "1 vs 3", "2 vs 2", "Battle", "Duel" };
    const char* const kWho[4] = { "Take Turns", "Loser Picks", "Winner Picks", "Random" };
    const int kRounds[] = { 3, 5, 7, 10, 15, 20, 30 };

    std::atomic<int> rounds{ 10 }, who{ 0 }, points{ 0 }, games{ 7 }, types{ 31 }; // (games: a bit each, MP1 the first)
    std::array<std::atomic<bool>, kCount> off{}; // taken out one by one on the pool's page

    bool there(int i) { return mpu_data::sMpuMinigames[i].game != 1 || mpu_mp1_boards_ready(); }
    int type_of(int i) { return mpu_data::sMpuMinigames[i].type == 7 ? 0 : mpu_data::sMpuMinigames[i].type; }
    bool can(int i) { return there(i) && type_of(i) < 5; } // (more than one plays)
    bool listed(int i) { return can(i) && (games.load() >> (mpu_data::sMpuMinigames[i].game - 1) & 1) && (types.load() >> type_of(i) & 1); }
    int pool_size() {
        int n = 0;
        for (int i = 0; i < kCount; i++) n += listed(i) && !off[i];
        return n;
    }

    // The table's words in mpu_online_party: mode, rounds, who picks, points, the host's places, the pool, then the
    // players' names (12 letters each).
    constexpr int kFirst = 36;
    void write_words(int32_t* v, int mode, int hosts, const std::string* names) {
        v[kFirst] = mode;
        v[kFirst + 1] = rounds;
        v[kFirst + 2] = who;
        v[kFirst + 3] = points;
        v[kFirst + 4] = hosts;
        for (int k = 0; k < kPoolWords; k++) v[kFirst + 5 + k] = 0;
        for (int i = 0; mode != 0 && i < kCount; i++) {
            if (mode == 1 ? there(i) : listed(i) && !off[i]) v[kFirst + 5 + i / 32] |= int32_t(1u << (i % 32));
        }
        for (int p = 0; p < 4; p++) for (int k = 0; k < 3; k++) {
            uint32_t w = 0;
            for (int c = 0; names != nullptr && c < 4; c++) {
                const size_t at = size_t(k * 4 + c);
                if (at < names[p].size()) w |= uint32_t(uint8_t(names[p][at]) & 0x7F) << (c * 7);
            }
            v[kFirst + 5 + kPoolWords + p * 3 + k] = int32_t(w);
        }
    }
    std::string name_in(const std::vector<int32_t>& v, int p) {
        std::string out;
        for (int k = 0; k < 12; k++) {
            const size_t at = size_t(kFirst + 5 + kPoolWords + p * 3 + k / 4);
            const char c = at < v.size() ? char(uint32_t(v[at]) >> (k % 4 * 7) & 0x7F) : 0;
            if (!std::isalnum(uint8_t(c)) && c != ' ' && c != '-' && c != '_') break;
            out += c;
        }
        return out;
    }

    // --- the settings, two rows of the party page, and the pool's page ---
    Element *row[3] = {}, *pool_page = nullptr, *pool_grid = nullptr;
    Button *rounds_button = nullptr, *who_button = nullptr, *points_button = nullptr, *pool_button = nullptr, *pool_back = nullptr;
    Button *game_button[3] = {}, *type_button[5] = {};
    Label *pool_line = nullptr, *points_hint = nullptr;
    // A button that is switched on or off: green, and nearly see-through while it is off (less so while it is looked at).
    void show_on(Button* b, bool on, bool looked = false) {
        b->apply_button_style(ButtonStyle::Success);
        b->set_opacity(on ? 1.0f : looked ? 0.6f : 0.25f);
    }
    // What the points button's setting means, under the rows while the button is looked at.
    bool points_looked = false;
    void hint() {
        points_hint->set_text(!points_looked ? " " : points.load()
            ? "Placings: 1st gets 3 points, 2nd gets 2, 3rd gets 1 and 4th gets 0. In team games and duels each winner gets 2. Players who tie get none."
            : "1st Only: only the winner gets a point (in team games, each player on the winning side). A tie for 1st gives none.");
    }
    std::vector<std::pair<Button*, int>> pool_tiles;
    Button* looked_at = nullptr; // of the ones that are switched on or off
    void refresh(int mode) {
        for (Element* r : row) r->set_display(mode == 2 ? Display::Flex : Display::None);
        rounds_button->set_text("Rounds: " + std::to_string(rounds.load()));
        who_button->set_text(std::string("Picks: ") + kWho[who.load()]);
        points_button->set_text(points.load() ? "Points: Placings" : "Points: 1st Only");
        for (int g = 0; g < 3; g++) show_on(game_button[g], games.load() >> g & 1, looked_at == game_button[g]);
        for (int t = 0; t < 5; t++) show_on(type_button[t], types.load() >> t & 1, looked_at == type_button[t]);
        points_hint->set_display(mode == 2 ? Display::Block : Display::None);
        hint();
        pool_button->set_text("Choose Minigames: " + std::to_string(pool_size()));
    }
    void pool_text() { pool_line->set_text(std::to_string(pool_size()) + " minigames in. Press one to take it out or put it back."); }
    void open_pool();
    void look(Button* b, bool l, bool on) {
        looked_at = l ? b : looked_at == b ? nullptr : looked_at;
        edit_title([b, l, on]() { show_on(b, on, l); });
    }
    void build(Element* party, Element* root) {
        const auto option = [](Element* r, float w, void (*press)(int), int n) {
            Button* b = title_ctx.create_element<Button>(r, "", ButtonStyle::Secondary);
            if (w > 0) b->set_min_width(w, Unit::Dp);
            b->add_pressed_callback([press, n]() { press(n); edit_title([]() { refresh_party(); }); });
            return b;
        };
        for (Element*& r : row) r = flex(party, FlexDirection::Row, 12, NavigationType::Horizontal);
        rounds_button = option(row[0], 230, [](int) {
            Choices c;
            for (int r : kRounds) c.push_back({ r, std::to_string(r) + " Rounds" });
            pick_one(rounds_button, "ROUNDS", c, rounds.load(), [](int v) { rounds = v; });
        }, 0);
        who_button = option(row[0], 370, [](int) {
            pick_one(who_button, "WHO PICKS THE MINIGAME", { { 0, kWho[0] }, { 1, kWho[1] }, { 2, kWho[2] }, { 3, kWho[3] } }, who.load(), [](int v) { who = v; });
        }, 0);
        points_button = option(row[0], 370, [](int) {
            pick_one(points_button, "POINTS", { { 0, "1st Only: the winner gets 1" }, { 1, "Placings: 3, 2, 1 and 0" } }, points.load(), [](int v) { points = v; });
        }, 0);
        points_button->set_looked_at_callback([](bool l) { points_looked = l; edit_title([]() { hint(); }); });
        static const char* const names[3] = { "MP1", "MP2", "MP3" };
        for (int g = 0; g < 3; g++) {
            game_button[g] = option(row[1], 110, [](int n) { if (games.load() != 1 << n) games = games.load() ^ 1 << n; }, g);
            game_button[g]->set_text(names[g]);
            game_button[g]->set_looked_at_callback([g](bool l) { look(game_button[g], l, games.load() >> g & 1); });
        }
        for (int t = 0; t < 5; t++) {
            type_button[t] = option(row[1], 130, [](int n) { if (types.load() != 1 << n) types = types.load() ^ 1 << n; }, t);
            type_button[t]->set_text(kTypeWords[t]);
            type_button[t]->set_looked_at_callback([t](bool l) { look(type_button[t], l, types.load() >> t & 1); });
        }
        pool_button = title_ctx.create_element<Button>(row[2], "", ButtonStyle::Secondary);
        pool_button->set_min_width(560, Unit::Dp);
        pool_button->add_pressed_callback([]() { edit_title([]() { open_pool(); }); });

        points_hint = title_ctx.create_element<Label>(party, " ", LabelStyle::Small);
        points_hint->set_height(36, Unit::Dp); // (its place is kept while it says nothing: else the rows move from under the mouse)
        points_hint->set_flex_shrink(0);

        pool_page = page(root);
        pool_page->set_display(Display::None);
        pool_page->set_height(100, Unit::Percent);
        heading(title_ctx, pool_page, "CHOOSE MINIGAMES");
        pool_line = title_ctx.create_element<Label>(pool_page, "", LabelStyle::Small);
        pool_line->set_flex_shrink(0);
        ScrollContainer* scroll = title_ctx.create_element<ScrollContainer>(pool_page, ScrollDirection::Vertical);
        scroll->set_flex(1.0f, 1.0f, 0.0f);
        scroll->set_width(100, Unit::Percent);
        scroll->set_max_width(1400, Unit::Dp);
        pool_grid = title_ctx.create_element<Element>(scroll);
        pool_grid->set_display(Display::Flex);
        pool_grid->set_flex_direction(FlexDirection::Row);
        pool_grid->set_flex_wrap(FlexWrap::Wrap);
        pool_grid->set_justify_content(JustifyContent::Center);
        pool_grid->set_gap(6, Unit::Dp);
        pool_grid->set_as_navigation_container(NavigationType::Auto);
        Element* last = flex(pool_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        last->set_flex_shrink(0);
        const auto all = [last](const char* text, bool out) {
            Button* b = title_ctx.create_element<Button>(last, text, ButtonStyle::Secondary, ButtonSize::Medium);
            b->add_pressed_callback([out]() { edit_title([out]() {
                for (const auto& t : pool_tiles) { off[t.second] = out; show_on(t.first, !out); }
                pool_text();
            }); });
        };
        all("All In", false);
        all("All Out", true);
        pool_back = title_ctx.create_element<Button>(last, "Done", ButtonStyle::Primary, ButtonSize::Medium);
        pool_back->add_pressed_callback([]() { edit_title([]() { refresh_party(); show_page(1); }); });
    }
    void open_pool() {
        pool_grid->clear_children();
        pool_tiles.clear();
        for (int i = 0; i < kCount; i++) {
            if (!listed(i)) continue;
            const mpu_data::MpuMinigame& m = mpu_data::sMpuMinigames[i];
            Button* b = title_ctx.create_element<Button>(pool_grid, std::string(kGameTag[m.game]) + "  " + std::string(m.title), ButtonStyle::Success, ButtonSize::Medium);
            show_on(b, !off[i]);
            b->set_looked_at_callback([b, i](bool l) { look(b, l, !off[i]); });
            b->set_width(32, Unit::Percent);
            b->add_pressed_callback([b, i]() { edit_title([b, i]() {
                off[i] = !off[i];
                show_on(b, !off[i], true);
                pool_text();
            }); });
            pool_tiles.push_back({ b, i });
        }
        pool_text();
        show_page(12);
    }

    std::string kept() { // for ultimate_menu.txt
        std::string s = "tour " + std::to_string(rounds.load()) + " " + std::to_string(who.load()) + " " + std::to_string(points.load()) + " " + std::to_string(games.load()) + " " + std::to_string(types.load()) + "\ntourout";
        for (int i = 0; i < kCount; i++) if (off[i]) s += " " + std::to_string(mpu_data::sMpuMinigames[i].game * 1000 + mpu_data::sMpuMinigames[i].id);
        return s + "\n";
    }
    void read(const std::string& key, const std::vector<int>& v) {
        if (key == "tourout") {
            for (int i = 0; i < kCount; i++) for (int n : v) if (n == mpu_data::sMpuMinigames[i].game * 1000 + mpu_data::sMpuMinigames[i].id) off[i] = true;
        } else if (v.size() == 5 && v[0] > 0 && v[0] <= 50 && v[1] >= 0 && v[1] < 4 && v[2] >= 0 && v[2] < 2 && v[3] > 0 && v[3] < 8 && v[4] > 0 && v[4] < 32) {
            rounds = v[0]; who = v[1]; points = v[2]; games = v[3]; types = v[4];
        }
    }

    // --- the table: what every copy shows while it is played; nothing on it is pressed (the game reads the pads) ---
    constexpr int kCols = 3, kRows = 7;
    ContextId ctx = ContextId::null();
    Label *head = nullptr, *line = nullptr, *foot = nullptr;
    Element* grid = nullptr;
    Button* tile[kCols * kRows] = {};
    struct Seat { Element* card; Image* face; Label *name, *score, *gain; } seat[4];
    std::vector<int32_t> shown;
    std::vector<int> pool;
    std::vector<int32_t> table; // mpu_online_party's words of the tournament played
    void build_table() {
        Skin skin;
        ContextId prev = try_close_current_context();
        ctx = create_context();
        ctx.open();
        ctx.set_captures_input(false);
        ctx.set_captures_mouse(false);
        load_faces();
        Element* root = ctx.create_element<Element>(ctx.get_root_element());
        root->set_display(Display::Flex);
        root->set_position(Position::Absolute);
        root->set_top(0); root->set_left(0); root->set_right(0); root->set_bottom(0);
        root->set_flex_direction(FlexDirection::Column);
        root->set_align_items(AlignItems::Center);
        root->set_justify_content(JustifyContent::Center);
        root->set_gap(14, Unit::Dp);
        root->set_background_color(Color{ 12, 60, 70, 255 });
        dress(root, 1);
        head = heading(ctx, root, "");
        line = ctx.create_element<Label>(root, "", LabelStyle::Normal);
        Element* cards = ctx.create_element<Element>(root);
        cards->set_display(Display::Flex);
        cards->set_flex_direction(FlexDirection::Row);
        cards->set_gap(14, Unit::Dp);
        for (int p = 0; p < 4; p++) {
            Element* c = seat[p].card = ctx.create_element<Element>(cards);
            c->set_display(Display::Flex);
            c->set_flex_direction(FlexDirection::Column);
            c->set_align_items(AlignItems::Center);
            c->set_width(270, Unit::Dp);
            c->set_padding(12, Unit::Dp);
            c->set_gap(4, Unit::Dp);
            c->set_class("mpu-card");
            c->set_class("mpu-p" + std::to_string(p + 1));
            seat[p].name = ctx.create_element<Label>(c, "", LabelStyle::Small);
            seat[p].face = ctx.create_element<Image>(c, face_name(p));
            seat[p].face->set_width(96, Unit::Dp);
            seat[p].face->set_height(96, Unit::Dp);
            seat[p].score = ctx.create_element<Label>(c, "", LabelStyle::Normal);
            seat[p].gain = ctx.create_element<Label>(c, "", LabelStyle::Normal);
            seat[p].gain->set_color(Color{ 255, 232, 80, 255 });
        }
        grid = ctx.create_element<Element>(root);
        grid->set_display(Display::Flex);
        grid->set_flex_direction(FlexDirection::Row);
        grid->set_flex_wrap(FlexWrap::Wrap);
        grid->set_justify_content(JustifyContent::FlexStart);
        grid->set_gap(8, Unit::Dp);
        grid->set_width(1396, Unit::Dp);
        grid->set_min_height(7 * 56, Unit::Dp);
        for (Button*& b : tile) {
            b = ctx.create_element<Button>(grid, " ", ButtonStyle::Secondary, ButtonSize::Medium);
            b->set_width(460, Unit::Dp);
        }
        foot = ctx.create_element<Label>(root, "", LabelStyle::Small);
        ctx.close();
        if (prev != ContextId::null()) prev.open();
    }
    // v: patches/ultimate_tour.h tour_show.
    void show(const std::vector<int32_t>& v) {
        const int state = v[0], mode = v[1];
        if (state == 0 || state == 2) { // not on, or the minigame plays
            if (ctx != ContextId::null() && is_context_shown(ctx)) hide_context(ctx);
            shown.clear();
            return;
        }
        if (ctx == ContextId::null()) build_table();
        if (v == shown) return;
        const bool anew = shown.empty();
        shown = v;
        Skin skin;
        const bool opened = ctx.open_if_not_already();
        if (anew) {
            pool.clear();
            for (int i = 0; i < kCount; i++) if (size_t(kFirst + 5 + i / 32) < table.size() && (uint32_t(table[kFirst + 5 + i / 32]) >> (i % 32) & 1)) pool.push_back(i);
        }
        std::string names[4];
        for (int p = 0; p < 4; p++) {
            names[p] = name_in(table, mpu_online() ? mpu_online_port(p) : p);
            if (names[p].empty()) names[p] = v[12 + p] ? kChrNames[v[8 + p] & 7] : "Player " + std::to_string(p + 1);
        }
        const std::string game = v[28] >= 0 && v[28] < kCount ? std::string(mpu_data::sMpuMinigames[v[28]].title) : "";
        const bool final = state == 4;
        int best = 0, winners = 0;
        for (int p = 0; p < 4; p++) best = std::max(best, v[16 + p]);
        for (int p = 0; p < 4; p++) winners += v[16 + p] == best;
        std::string top, text, under = " ";
        if (state == 1) {
            top = mode == 1 ? "FREE PLAY" : "ROUND " + std::to_string(v[2]) + " OF " + std::to_string(v[3]);
            text = mode == 1 ? std::string("Pick a minigame") : v[4] < 0 ? std::string("The next minigame is...") : names[v[4] & 3] + " picks the next minigame";
            if (v[4] >= 0 && !v[12 + (v[4] & 3)]) under = "A Choose     L R Page";
            if (mode == 1) under = "A Choose     L R Page     B Back to the room (host)";
        } else if (state == 5) {
            top = "SECOND DUEL";
            text = game;
        } else if (state == 3) {
            top = "ROUND " + std::to_string(v[2]) + " OF " + std::to_string(v[3]);
            bool any = false;
            for (int p = 0; p < 4; p++) any = any || v[20 + p] > 0;
            text = any ? game : game + ": a tie, no points";
            under = "A Next";
        } else {
            top = winners > 1 ? "IT'S A DRAW" : "";
            for (int p = 0; p < 4; p++) if (v[16 + p] == best) { text += (text.empty() ? "" : " and ") + names[p]; if (winners == 1) top = "WE HAVE A WINNER"; }
            text += winners > 1 ? " share first place" : " wins the tournament!";
            under = "A Finish";
        }
        head->set_text(top);
        line->set_text(text);
        for (int p = 0; p < 4; p++) {
            Seat& s = seat[p];
            int ahead = 0;
            for (int o = 0; o < 4; o++) ahead += v[16 + o] > v[16 + p];
            static const char* const place[4] = { "1st", "2nd", "3rd", "4th" };
            s.name->set_text(names[p]);
            s.face->set_src(face_name(v[8 + p]));
            s.score->set_text(mode == 1 ? (v[12 + p] ? "COM" : " ") : std::to_string(v[16 + p]) + (v[16 + p] == 1 ? " point" : " points"));
            s.gain->set_text(final ? place[ahead] : v[20 + p] > 0 && state != 1 ? "+" + std::to_string(v[20 + p]) : " ");
            s.gain->set_display(state == 1 ? Display::None : Display::Block);
            s.card->set_class("mpu-now", state == 1 ? p == v[4] : final && v[16 + p] == best);
        }
        grid->set_display(state == 1 ? Display::Flex : Display::None);
        if (state == 1) {
            const int from = std::max(0, v[5]) / (kCols * kRows) * (kCols * kRows);
            for (int k = 0; k < kCols * kRows; k++) {
                const int n = from + k;
                tile[k]->set_opacity(n < int(pool.size()) ? 1.0f : 0.0f);
                if (n >= int(pool.size())) { tile[k]->set_class("mpb-on", false); continue; }
                const mpu_data::MpuMinigame& m = mpu_data::sMpuMinigames[pool[n]];
                tile[k]->set_text(std::string(kGameTag[m.game]) + "  " + std::string(m.title));
                tile[k]->apply_button_style(m.game == 1 ? ButtonStyle::Primary : m.game == 2 ? ButtonStyle::Success : ButtonStyle::Secondary);
                tile[k]->set_class("mpb-on", n == v[5]);
            }
            const int pages = (int(pool.size()) + kCols * kRows - 1) / (kCols * kRows);
            if (v[5] >= 0 && v[5] < int(pool.size())) {
                const int type = mpu_data::sMpuMinigames[pool[v[5]]].type;
                std::string kind = type == 5 ? "Item" : type == 6 ? "Game Guy" : type == 8 ? "1 Player" : kTypeWords[type == 7 ? 0 : type];
                text += "     " + kind;
                line->set_text(text);
            }
            if (pages > 1) under += "     Page " + std::to_string(from / (kCols * kRows) + 1) + " of " + std::to_string(pages);
        }
        foot->set_text(under);
        if (opened) ctx.close();
        if (!is_context_shown(ctx)) show_context(ctx, "");
    }
}
