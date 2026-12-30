// The speedrun's leaderboard (part of ultimate_ui.cpp): a page of the title's with everyone's best ten beside this PC's,
// and what the end of a run says of it. The server's part is ultimate_times.cpp's; without one only this PC's are there.
namespace board {
    Element *board_page = nullptr, *net_card = nullptr, *name_row = nullptr;
    Label *sum = nullptr, *net_line = nullptr, *cell[2][run::kKept][5] = {};
    TextInput* name_in = nullptr;
    Button *send = nullptr, *back = nullptr;
    Button* level_button[3] = {};
    int games = 0, count = 0, level = 2;

    std::string games_text(int g) {
        std::string s;
        for (int k = 0; k < 3; k++) if (g >> k & 1) s += (s.empty() ? "MP" : " + MP") + std::to_string(k + 1);
        return s;
    }
    std::string net_text(const mpu_times::View& v) {
        switch (v.state) {
            case mpu_times::View::Asking: return "One moment...";
            case mpu_times::View::Failed: return "The online leaderboard can't be reached.";
            case mpu_times::View::Busy: return "Too many times sent. Try again in a minute.";
            case mpu_times::View::Here:
                if (v.place > 0) return "Online you are " + run::nth(v.place) + " of " + std::to_string(v.all) + " with " + run::clock(v.ms, true);
                return v.all == 0 ? "Nobody is on it yet." : std::to_string(v.all) + (v.all == 1 ? " player" : " players");
            default: return " ";
        }
    }
    void put(int side, size_t k, bool there, bool me, const std::string& ms, const std::string& name, int chr, int d) {
        const std::string s[5] = { run::nth(int(k) + 1), there ? ms : "-", there ? name : " ", there ? std::string(kChrNames[chr & 7]) : " ", there ? run::day(d) : " " };
        for (int c = 0; c < 5; c++) if (cell[side][k][c] != nullptr) {
            cell[side][k][c]->set_text(s[c]);
            cell[side][k][c]->set_color(me ? Color{ 255, 232, 80, 255 } : Color{ 255, 255, 255, there ? uint8_t(255) : uint8_t(110) });
        }
    }
    void redraw() {
        const std::vector<run::Time> l = run::list(games, count);
        const mpu_times::View v = mpu_times::view();
        const bool ours = v.games == games && v.count == count;
        sum->set_text(games_text(games) + ": " + std::to_string(tour::all_size(true, true)) + " minigames");
        for (int k = 0; k < 3; k++) tour::show_on(level_button[k], k == level, tour::looked_at == level_button[k]);
        for (size_t k = 0; k < run::kKept; k++) {
            put(0, k, k < l.size(), false, k < l.size() ? run::clock(l[k].ms, true) : "", "", k < l.size() ? l[k].chr : 0, k < l.size() ? l[k].date : 0);
            const bool there = ours && k < v.times.size();
            put(1, k, there, there && v.place > 0 && v.times[k].ms == v.ms && v.times[k].name == online::name, there ? run::clock(v.times[k].ms, true) : "",
                there ? v.times[k].name : "", there ? v.times[k].chr : 0, there ? v.times[k].day : 0);
        }
        const bool fine = mpu_times::name_ok(online::name);
        net_line->set_text(!fine ? "That name can't go on the leaderboard. Please type another." : ours ? net_text(v) : " ");
        send->set_enabled(fine && !l.empty() && !online::name.empty() && v.state != mpu_times::View::Asking && !(ours && v.place > 0 && v.ms <= l.front().ms));
    }
    void look_up(int lv) { // the list of those computers
        level = lv;
        games = tour::games.load();
        count = tour::list_count(games, tour::all_size(true, true), level);
        mpu_times::ask(games, count, online::name);
        redraw();
    }
    void open() {
        name_in->set_text(online::name);
        look_up(tour::level);
        show_page(19);
    }
    void come_back() { // the title is opened again: from a speedrun's end, with its leaderboard chosen?
        if (tour::ending.exchange(0) != 1) return;
        name_in->set_text(online::name);
        look_up(run::level);
        show_page(19);
        title_ctx.set_autofocus_element(back);
    }
    void follow() { // (each frame: the answer has come)
        static int was = 0;
        if (page_now != 19 || was == mpu_times::changed()) return;
        was = mpu_times::changed();
        edit_title([]() { redraw(); });
    }
    void build(Element* root) {
        board_page = page(root);
        board_page->set_display(Display::None);
        heading(title_ctx, board_page, "LEADERBOARD");
        sum = title_ctx.create_element<Label>(board_page, " ", LabelStyle::Small);
        Element* levels = flex(board_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        for (int k = 0; k < 3; k++) {
            level_button[k] = title_ctx.create_element<Button>(levels, tour::kLevels[k], ButtonStyle::Success);
            level_button[k]->set_min_width(150, Unit::Dp);
            level_button[k]->add_pressed_callback([k]() { edit_title([k]() { if (level != k) look_up(k); }); });
            level_button[k]->set_looked_at_callback([k](bool l) { tour::look(level_button[k], l, level == k); });
        }
        Element* both = flex(board_page, FlexDirection::Row, 24, NavigationType::Horizontal);
        for (int side : { 1, 0 }) {
            Element* card = title_ctx.create_element<Element>(both);
            card->set_display(Display::Flex);
            card->set_flex_direction(FlexDirection::Column);
            card->set_align_items(AlignItems::Center);
            card->set_padding(18, Unit::Dp);
            card->set_gap(10, Unit::Dp);
            card->set_class("mpu-card");
            if (side == 1) net_card = card;
            title_ctx.create_element<Label>(card, side ? "Everyone" : "This PC", LabelStyle::Normal)->set_margin_bottom(8, Unit::Dp);
            for (size_t k = 0; k < run::kKept; k++) {
                Element* r = title_ctx.create_element<Element>(card);
                r->set_display(Display::Flex);
                r->set_flex_direction(FlexDirection::Row);
                static const float wide[5] = { 78, 170, 220, 180, 190 };
                for (int c = 0; c < 5; c++) {
                    if (c == 2 && side == 0) continue; // (whoever plays here)
                    cell[side][k][c] = title_ctx.create_element<Label>(r, " ", LabelStyle::Small);
                    cell[side][k][c]->set_width(wide[c], Unit::Dp);
                }
            }
        }
        net_line = title_ctx.create_element<Label>(board_page, " ", LabelStyle::Small);
        name_row = flex(board_page, FlexDirection::Row, 14, NavigationType::Horizontal);
        name_row->set_align_items(AlignItems::Center);
        title_ctx.create_element<Label>(name_row, "Your name", LabelStyle::Small);
        name_in = title_ctx.create_element<TextInput>(name_row, true);
        name_in->set_width(360, Unit::Dp);
        name_in->add_text_changed_callback([](const std::string& t) {
            online::set_name(t);
            edit_title([]() { redraw(); });
        });
        Element* last = flex(board_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        send = title_ctx.create_element<Button>(last, "Send My Best Time", ButtonStyle::Success);
        send->add_pressed_callback([]() {
            const std::vector<run::Time> l = run::list(games, count);
            if (l.empty() || online::name.empty() || !mpu_times::name_ok(online::name)) return;
            mpu_times::send(games, count, online::name, l.front().ms, l.front().chr);
        });
        back = title_ctx.create_element<Button>(last, "Back", ButtonStyle::Tertiary);
        back->add_pressed_callback([]() { edit_title([]() { menu_keep(); show_page(1); refresh_party(); }); });
        for (Element* e : { net_card, (Element*)net_line, name_row, (Element*)send }) if (!mpu_times::can()) e->set_display(Display::None);
    }

    // The end of a run (tour::show's table): B sends its time, and the answer comes under it.
    bool gone = false;
    std::string foot() {
        if (!mpu_times::can() || tour::testing) return "A Choose";
        if (!online::name.empty() && !mpu_times::name_ok(online::name)) return "A Choose     (The name typed can't go on the leaderboard)";
        if (online::name.empty()) return "A Choose     (To put it online: Speedrun, Leaderboard, and type a name)";
        return gone ? "A Choose" : "A Choose     B Send my time to the online leaderboard as " + online::name;
    }
    std::string end_line() { return gone ? net_text(mpu_times::view()) : " "; }
    void send_last() {
        if (gone || tour::testing || !mpu_times::can() || online::name.empty() || !mpu_times::name_ok(online::name)) return;
        gone = true;
        mpu_times::send(run::mine.games, run::mine.count, online::name, run::last, run::mine.chr);
    }
}
