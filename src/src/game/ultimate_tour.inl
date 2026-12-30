// Minigame Mode's tournament (part of ultimate_ui.cpp): its settings on the party page, the pool of minigames, and the
// table the players look at while it is played (patches/ultimate_tour.h plays it and says what to show).

namespace tour {
    constexpr int kCount = int(sizeof(mpu_data::sMpuMinigames) / sizeof(mpu_data::sMpuMinigames[0])) - 1; // (the last is the speedrun's alone)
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
    // Tests: MPU_LAB_POOL="1:15 1:18" only those minigames in a tournament.
    bool lab_pool(int i) {
        static const char* const only = std::getenv("MPU_LAB_POOL");
        return only == nullptr || (" " + std::string(only) + " ").find(" " + std::to_string(mpu_data::sMpuMinigames[i].game) + ":" + std::to_string(mpu_data::sMpuMinigames[i].id) + " ") != std::string::npos;
    }
    // Play All Minigames (4) and its speedrun (5): every minigame of the games chosen, those only one plays with one person on player 1.
    // The speedrun has no item minigames: nobody wins or loses those.
    std::atomic<bool> testing{ false }; // Debug Tests' Speedrun Mode: these and no others (kCount: the Millennium Star)
    std::vector<bool> tested;
    bool in_all(int i, bool alone, bool race) {
        if (testing) return tested[i] && there(i);
        static const int only = std::getenv("MPU_LAB_ALLTYPE") ? std::atoi(std::getenv("MPU_LAB_ALLTYPE")) : -1; // tests: those of one kind
        return (only < 0 || type_of(i) == only) && lab_pool(i) && there(i) && (games.load() >> (mpu_data::sMpuMinigames[i].game - 1) & 1) && (type_of(i) < 5 || alone) && !(race && type_of(i) == 5) &&
            (race || !is_puzzle_pro(i)); }
    // The speedrun with Mario Party 3 in ends with the battle against the Millennium Star (MPU_STAR_BATTLE).
    bool star_last(bool race) { if (testing) return tested[kCount]; return race && (games.load() & 4) && lab_pool(kCount); }
    int all_size(bool alone, bool race) {
        int n = star_last(race);
        for (int i = 0; i < kCount; i++) n += in_all(i, alone, race);
        return n;
    }
    // A speedrun's list of times, by the games and how many minigames. Up to 1.0.4 MP2's and MP3's item minigames were in, and
    // those lists are not these: 20 more than there are, which no older list has. Easy and Normal computers have lists of
    // their own the same way, 80 and 40 more again (the server tells lists apart by these two numbers alone; how many
    // minigames a choice of games has is always the same, so none is another's).
    const char* const kLevels[3] = { "Easy", "Normal", "Hard" };
    std::atomic<int> level{ 2 }; // the speedrun's computers
    int list_count(int g, int n, int lv) { return n + (g & 6 ? 20 : 0) + (2 - lv) * 40; }
    std::atomic<int> running{ 0 }; // the mode being played (0 none)
    bool listed(int i) { return can(i) && lab_pool(i) && (games.load() >> (mpu_data::sMpuMinigames[i].game - 1) & 1) && (types.load() >> type_of(i) & 1); }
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
        const bool all = mode == 4 || mode == 5;
        bool alone = v[6] == 0;
        for (int p = 1; p < 4; p++) alone = alone && v[6 + p] != 0;
        static const int few = std::getenv("MPU_LAB_ALLMAX") ? std::atoi(std::getenv("MPU_LAB_ALLMAX")) : kCount; // tests: so many of them
        const int step = all ? std::max(1, all_size(alone, mode == 5) / std::max(1, few)) : 1;
        if (all) v[kFirst + 1] = all_size(alone, mode == 5), v[kFirst + 2] = 3, v[kFirst + 3] = 1 | (mode == 5 ? level.load() << 8 | (star_last(true) ? 1 << 16 : 0) : 0); // (and how good its computers are)
        int n = 0;
        for (int i = 0; mode != 0 && i < kCount; i++) {
            if (mode == 1 ? there(i) : all ? in_all(i, alone, mode == 5) && n++ % step == 0 && n / step < few : listed(i) && !off[i]) v[kFirst + 5 + i / 32] |= int32_t(1u << (i % 32));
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
    Button *game_button[3] = {}, *type_button[5] = {}, *level_button[3] = {};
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
    Button* board_button = nullptr;
    Button* looked_at = nullptr; // of the ones that are switched on or off
    void refresh(int mode) {
        for (Element* r : row) r->set_display(mode == 2 || (mode >= 4 && r == row[1]) ? Display::Flex : Display::None);
        for (Button* b : type_button) b->set_display(mode == 2 ? Display::Flex : Display::None);
        for (int k = 0; k < 3; k++) {
            level_button[k]->set_display(mode == 5 ? Display::Flex : Display::None);
            show_on(level_button[k], level.load() == k, looked_at == level_button[k]);
        }
        rounds_button->set_text("Rounds: " + std::to_string(rounds.load()));
        who_button->set_text(std::string("Picks: ") + kWho[who.load()]);
        points_button->set_text(points.load() ? "Points: Placings" : "Points: 1st Only");
        for (int g = 0; g < 3; g++) show_on(game_button[g], games.load() >> g & 1, looked_at == game_button[g]);
        for (int t = 0; t < 5; t++) show_on(type_button[t], types.load() >> t & 1, looked_at == type_button[t]);
        points_hint->set_display(mode == 2 || mode >= 4 ? Display::Block : Display::None);
        hint();
        board_button->set_display(mode == 5 ? Display::Flex : Display::None);
        if (mode >= 4) {
            const int n = all_size(mode == 5, mode == 5);
            const std::vector<run::Time> l = run::list(games.load(), list_count(games.load(), n, level.load()));
            points_hint->set_text(mode == 4 ? "Every minigame once, in a random order, one after the other. Placings: 3, 2, 1 and 0 points."
                : std::to_string(n) + " minigames against the clock, all computers on " + kLevels[level.load()] + ".   " + (l.empty() ? "No best time yet." : "Best time: " + run::clock(l.front().ms, true)));
        }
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
        for (int k = 0; k < 3; k++) {
            level_button[k] = option(row[1], 130, [](int n) { level = n; }, k);
            level_button[k]->set_text(kLevels[k]);
            level_button[k]->set_looked_at_callback([k](bool l) { look(level_button[k], l, level.load() == k); });
        }
        level_button[0]->set_margin_left(48, Unit::Dp);
        pool_button = title_ctx.create_element<Button>(row[2], "", ButtonStyle::Secondary);
        pool_button->set_min_width(560, Unit::Dp);
        pool_button->add_pressed_callback([]() { edit_title([]() { open_pool(); }); });

        board_button = title_ctx.create_element<Button>(party, "Leaderboard", ButtonStyle::Secondary);
        board_button->set_width(360, Unit::Dp);
        board_button->set_flex_shrink(0);
        board_button->add_pressed_callback([]() { edit_title([]() { board::open(); }); });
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
        pool_grid->set_gap(12, Unit::Dp);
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
        return s + "\nrunlevel " + std::to_string(level.load()) + "\n";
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
    Element *grid = nullptr, *cards_row = nullptr, *run_page = nullptr, *lost_row = nullptr;
    Element* end_row = nullptr;
    Button* end_button[2] = {}; // the speedrun's end: its leaderboard, or the menu
    std::atomic<int> ending{ 0 }; // which of them was looked at last (1, 2), for the title when it opens again (board::come_back)
    Button* lost_button[3] = {}; // the speedrun's, after a minigame lost
    std::atomic<int> clicked{ 0 }; // ... and what the mouse did there (mpu_tour_click)
    Label *run_time = nullptr, *run_best = nullptr, *run_place = nullptr, *run_net = nullptr, *run_cell[run::kKept][4] = {};
    Button* tile[kCols * kRows] = {};
    struct Seat { Element* card; Image* face; Label *name, *score, *gain; } seat[4];
    std::vector<int32_t> shown;
    std::vector<int> pool;
    std::vector<int32_t> table; // mpu_online_party's words of the tournament played
    class NetHand : public Element { // (what the online leaderboard answers comes when it comes)
    public:
        NetHand(ResourceId rid, Element* parent) : Element(rid, parent, Events(EventType::Update)) {}
    protected:
        void process_event(const Event& e) override {
            if (e.type != EventType::Update) return;
            static std::string was;
            const std::string now = board::end_line() + "|" + board::foot();
            if (now != was) { was = now; run_net->set_text(board::end_line()); if (running == 5 && !shown.empty() && shown[0] == 4) foot->set_text(board::foot()); }
            queue_update();
        }
        std::string_view get_type_name() override { return "MpuNetHand"; }
    };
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
        run_page = ctx.create_element<Element>(root); // the speedrun's end
        run_page->set_display(Display::None);
        run_page->set_flex_direction(FlexDirection::Column);
        run_page->set_align_items(AlignItems::Center);
        run_page->set_gap(8, Unit::Dp);
        run_time = ctx.create_element<Label>(run_page, "", LabelStyle::Large);
        run_time->set_font_size(96, Unit::Dp);
        run_time->set_line_height(104, Unit::Dp);
        run_best = ctx.create_element<Label>(run_page, "", LabelStyle::Normal);
        run_place = ctx.create_element<Label>(run_page, "", LabelStyle::Normal);
        run_net = ctx.create_element<Label>(run_page, " ", LabelStyle::Small);
        ctx.create_element<NetHand>(run_page)->queue_update();
        Element* list = ctx.create_element<Element>(run_page);
        list->set_display(Display::Flex);
        list->set_flex_direction(FlexDirection::Column);
        list->set_margin_top(14, Unit::Dp);
        list->set_padding(16, Unit::Dp);
        list->set_gap(9, Unit::Dp);
        list->set_class("mpu-card");
        for (auto& cells : run_cell) {
            Element* r = ctx.create_element<Element>(list);
            r->set_display(Display::Flex);
            r->set_flex_direction(FlexDirection::Row);
            static const float wide[4] = { 90, 220, 200, 220 };
            for (int c = 0; c < 4; c++) {
                cells[c] = ctx.create_element<Label>(r, " ", LabelStyle::Small);
                cells[c]->set_width(wide[c], Unit::Dp);
            }
        }
        lost_row = ctx.create_element<Element>(root);
        lost_row->set_display(Display::None);
        lost_row->set_flex_direction(FlexDirection::Row);
        lost_row->set_gap(16, Unit::Dp);
        lost_row->set_margin_top(20, Unit::Dp);
        lost_row->set_margin_bottom(12, Unit::Dp);
        static const char* const lost_words[3] = { "Try Again", "Start Over", "Main Menu" };
        for (int k = 0; k < 3; k++) {
            lost_button[k] = ctx.create_element<Button>(lost_row, lost_words[k], k ? ButtonStyle::Tertiary : ButtonStyle::Success);
            lost_button[k]->set_width(360, Unit::Dp);
            lost_button[k]->add_pressed_callback([k]() { clicked = 1 + k; });
            lost_button[k]->set_looked_at_callback([k](bool on) { int none = 0; if (on) clicked.compare_exchange_strong(none, 4 + k); });
        }
        end_row = ctx.create_element<Element>(root);
        end_row->set_display(Display::None);
        end_row->set_flex_direction(FlexDirection::Row);
        end_row->set_gap(16, Unit::Dp);
        end_row->set_margin_top(10, Unit::Dp);
        for (int k = 0; k < 2; k++) {
            end_button[k] = ctx.create_element<Button>(end_row, k ? "Return to Menu" : "Check Leaderboard", k ? ButtonStyle::Tertiary : ButtonStyle::Success);
            end_button[k]->set_width(400, Unit::Dp);
            end_button[k]->add_pressed_callback([k]() { clicked = 1 + k; });
            end_button[k]->set_looked_at_callback([k](bool on) { int none = 0; if (on) clicked.compare_exchange_strong(none, 4 + k); });
        }
        Element* cards = cards_row = ctx.create_element<Element>(root);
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
        grid->set_gap(12, Unit::Dp);
        grid->set_width(1416, Unit::Dp); // (three of 460 and two gaps, and some: at 720p they are rounded up, and the third went to the next row)
        grid->set_min_height(7 * 60, Unit::Dp);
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
        running = state == 0 ? 0 : mode;
        if (mode == 5) {
            run::follow(state, v[2], v[3], games.load(), v[8], v[4], v[28] <= kCount ? v[28] : -1);
            if (state != 4 && state != 6) {
                if (ctx != ContextId::null() && is_context_shown(ctx)) hide_context(ctx);
                shown.clear();
                return;
            }
        }
        if (state == 0 || state == 2) { // not on, or the minigame plays
            if (ctx != ContextId::null() && is_context_shown(ctx)) hide_context(ctx);
            shown.clear();
            return;
        }
        if (ctx == ContextId::null()) build_table();
        if (v == shown) return;
        shown = v;
        Skin skin;
        const bool opened = ctx.open_if_not_already();
        ctx.set_captures_mouse(state == 6 || (state == 4 && mode == 5)); // (a minigame lost, and the speedrun's end: their buttons)
        pool.clear(); // (what is left of it, in a tournament)
        for (int i = 0; i < kCount; i++) if (uint32_t(v[29 + i / 32]) >> (i % 32) & 1) pool.push_back(i);
        std::string names[4];
        for (int p = 0; p < 4; p++) {
            names[p] = name_in(table, mpu_online() ? mpu_online_port(p) : p);
            if (names[p].empty()) names[p] = v[12 + p] ? kChrNames[v[8 + p] & 7] : "Player " + std::to_string(p + 1);
        }
        const std::string game = v[28] >= 0 && v[28] <= kCount ? std::string(mpu_data::sMpuMinigames[v[28]].title) : "";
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
        } else if (state == 7) {
            top = "TIE BREAKER";
            for (int p = 0; p < 4; p++) if (v[16 + p] == best) text += (text.empty() ? "" : " and ") + names[p];
            text += " are level";
            under = "The duel for first place: " + game;
        } else if (state == 6) {
            top = "MINIGAME LOST";
            text = game;
            under = "A Choose";
            for (int k = 0; k < 3; k++) lost_button[k]->set_class("mpb-on", k == v[5]);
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
        if (mode == 4) {
            if (state == 1) {
                top = "MINIGAME " + std::to_string(v[2]) + " OF " + std::to_string(v[3]);
                text = std::string("Next: ") + game;
                under = " ";
            } else if (state == 3) {
                top = "MINIGAME " + std::to_string(v[2]) + " OF " + std::to_string(v[3]);
                under = " ";
            } else if (state == 4) {
                text.replace(text.find(" wins the tournament!") == std::string::npos ? text.size() : text.find(" wins the tournament!"), std::string::npos, winners > 1 ? "" : " wins!");
            }
        }
        lost_row->set_display(state == 6 ? Display::Flex : Display::None);
        const bool timed = mode == 5 && state == 4; // the speedrun's end: the time, the best, the place, the list
        cards_row->set_display(mode == 5 ? Display::None : Display::Flex);
        run_page->set_display(timed ? Display::Flex : Display::None);
        end_row->set_display(timed ? Display::Flex : Display::None);
        if (timed) {
            ending = 1 + (v[5] & 1);
            for (int k = 0; k < 2; k++) end_button[k]->set_class("mpb-on", k == (v[5] & 1));
            const std::vector<run::Time> l = run::list(run::mine.games, run::mine.count);
            const bool first = run::before == 0 || run::last < run::before;
            top = "SPEEDRUN COMPLETE";
            text = std::string(testing ? "Test run: " : "") + std::to_string(v[3]) + " minigames, " + kLevels[run::level] + " computers";
            under = board::foot();
            run_time->set_text(run::clock(run::last, true));
            run_best->set_text(first ? (run::before == 0 ? std::string("Your first time: a new personal best!") : "New personal best!   It was " + run::clock(run::before, true)) : "Personal best: " + run::clock(run::before, true));
            run_place->set_text(run::place <= int(run::kKept) ? run::nth(run::place) + " on this PC" : "Not in the best " + std::to_string(run::kKept));
            if (testing) { run_best->set_text("A test: this time is not kept."); run_place->set_text(" "); }
            for (size_t k = 0; k < run::kKept; k++) {
                const bool there = !testing && k < l.size(), me = int(k) + 1 == run::place;
                const std::string cells[4] = { run::nth(int(k) + 1), there ? run::clock(l[k].ms, true) : "-", there ? std::string(kChrNames[l[k].chr & 7]) : " ", there ? run::day(l[k].date) : " " };
                for (int c = 0; c < 4; c++) {
                    run_cell[k][c]->set_text(cells[c]);
                    run_cell[k][c]->set_color(me ? Color{ 255, 232, 80, 255 } : Color{ 255, 255, 255, there ? uint8_t(255) : uint8_t(110) });
                }
            }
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
            s.card->set_class("mpu-now", state == 1 ? p == v[4] && mode != 4 : final && v[16 + p] == best);
        }
        grid->set_display(state == 1 && mode != 4 ? Display::Flex : Display::None);
        if (state == 1 && mode != 4) {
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
                const int type = shown_type(pool[v[5]]);
                std::string kind = type == 5 ? "Item" : type == 6 ? "Game Guy" : type == 8 ? "1 Player" : kTypeWords[type == 7 ? 0 : type];
                text += "     " + kind;
                const mpu_data::MpuMinigame& at = mpu_data::sMpuMinigames[pool[v[5]]];
                if (at.game == 3 && at.id == 71 && (mode == 1 || (v[4] >= 0 && !v[12 + (v[4] & 3)]))) {
                    text += "     Course " + std::to_string((v[7] >> 8 & 15) + 1) + "     Boat: " + kBoats[(v[7] >> 12 & 15) % 3];
                    under = "A Choose     Z Course     C Left / Right Boat     L R Page";
                }
                line->set_text(text);
            }
            if (pages > 1) under += "     Page " + std::to_string(from / (kCols * kRows) + 1) + " of " + std::to_string(pages);
        }
        foot->set_text(under);
        if (opened) ctx.close();
        if (!is_context_shown(ctx)) {
            show_context(ctx, "");
            if (state == 6) { run::show_clock(false); run::show_clock(true); } // (the time stays in front)
        }
    }
}
