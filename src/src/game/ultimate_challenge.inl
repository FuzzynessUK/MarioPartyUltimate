// Challenges (part of ultimate_ui.cpp): a page of the title's for one player and a score to beat. Mario's Puzzle Party Pro
// for one, two or three minutes, Driver's Ed's five tracks for the time, and Hot Rope Jump for a thousand swings (this one with
// no leaderboard; patches/ultimate_vm.c, rope_watch); this PC's ten best scores for each are kept in ultimate_menu.txt, and everyone's best are on
// the speedrun's online leaderboard as lists of its own. The server keeps a name's shortest time: a score goes there as
// one that is the shorter the more points there are.
namespace chal {
    constexpr int kAll = 9, kLists = 8, kTrack = 3, kRope = 8; // three times of Puzzle Party Pro, five tracks, the rope
    constexpr int kSecs[kAll] = { 60, 120, 180, 1, 2, 3, 4, 5, 1002 }; // (which it is, in the file; Puzzle Party Pro's: its seconds)
    constexpr int kGames = 4, kFirstList = 391, kNone = 100000000; // (its lists: MP3's, more minigames than there are; up to 400)
    constexpr int kNothing = -2000000000, kMissed = kNothing + 1; // no score; a drive that wasn't finished
    struct Score { int secs, points, date, chr; }; // (points: the more the better; a drive's are its milliseconds below 0)
    std::vector<Score> best;
    std::atomic<bool> going{ false };
    std::atomic<int> secs{ 60 };      // the one played
    std::atomic<int> scored{ kNothing }; // its points, once it is over (or it was left)
    int which = 0, place = 0, last = kNothing, before = kNothing; // the version looked at; the last game's place, points and the best there was
    bool boards = false;
    int choosing = -1; // the game a version is chosen of: 0 Puzzle Party Pro, 1 Driver's Ed

    Element *chal_page = nullptr, *play_side = nullptr, *board_side = nullptr, *net_card = nullptr, *name_row = nullptr, *lengths[2] = {}, *game_row[2] = {}, *tab_row[2] = {};
    Label *result = nullptr, *net_line = nullptr, *about = nullptr, *length_best[kLists] = {}, *cell[2][run::kKept][5] = {};
    Button *swap = nullptr, *puzzle = nullptr, *drive = nullptr, *rope = nullptr, *face = nullptr, *outfit = nullptr, *send = nullptr, *back = nullptr, *length[kLists] = {}, *tab[kLists] = {}, *game_tab[2] = {};
    Image* face_picture = nullptr;
    TextInput* name_in = nullptr;

    bool a_drive(int k) { return k >= kTrack && k < kRope; }
    std::string points_text(int k, int n) { return a_drive(k) ? run::clock(-n, true) : std::to_string(n) + (n == 1 ? " point" : " points"); }
    std::string secs_text(int k) { return a_drive(k) ? "Track " + std::to_string(kSecs[k]) : std::to_string(kSecs[k]) + " Seconds"; }
    int as_ms(int k, int points) { return a_drive(k) ? kNone - points : kNone - points * 1000; }
    int as_points(int k, int ms) { return a_drive(k) ? std::min(0, kNone - ms) : std::max(0, (kNone - ms) / 1000); }
    bool any_good(int k, int points) { return a_drive(k) ? points < 0 : points > 0; } // (nothing is no score to send)
    std::vector<Score> list(int s) {
        std::vector<Score> l;
        for (const Score& t : best) if (t.secs == s) l.push_back(t);
        return l;
    }
    std::string kept() {
        std::string s;
        for (const Score& t : best) s += "challenge " + std::to_string(t.secs) + " " + std::to_string(std::abs(t.points)) + " " + std::to_string(t.date) + " " + std::to_string(t.chr) + "\n";
        return s;
    }
    void add(const Score& t) { // in its place; past ten of a list the last goes
        size_t k = 0;
        while (k < best.size() && best[k].points >= t.points) k++;
        best.insert(best.begin() + k, t);
        if (list(t.secs).size() <= run::kKept) return;
        for (size_t i = best.size(); i-- > 0;) if (best[i].secs == t.secs) { best.erase(best.begin() + i); break; }
    }
    void read(const std::vector<int>& v) {
        if (v.size() != 4 || v[1] < 0 || v[1] >= 90000 || best.size() >= 200) return;
        for (int k = 0; k < kAll; k++) if (kSecs[k] == v[0]) add({ v[0], a_drive(k) ? -v[1] : v[1], v[2], v[3] & 7 });
    }

    std::string net_text(const mpu_times::View& v) {
        switch (v.state) {
            case mpu_times::View::Asking: return "One moment...";
            case mpu_times::View::Failed: return "The online leaderboard can't be reached.";
            case mpu_times::View::Busy: return "Too many scores sent. Try again in a minute.";
            case mpu_times::View::Here:
                if (v.place > 0) return "Online you are " + run::nth(v.place) + " of " + std::to_string(v.all) + " with " + points_text(which, as_points(which, v.ms));
                return v.all == 0 ? "Nobody is on it yet." : std::to_string(v.all) + (v.all == 1 ? " player" : " players");
            default: return " ";
        }
    }
    void put(int side, size_t k, bool there, bool me, int points, const std::string& name, int chr, int d) {
        const std::string s[5] = { run::nth(int(k) + 1), there ? points_text(which, points) : "-", there ? name : " ", there ? std::string(kChrNames[chr & 7]) : " ", there ? run::day(d) : " " };
        for (int c = 0; c < 5; c++) if (cell[side][k][c] != nullptr) {
            cell[side][k][c]->set_text(s[c]);
            cell[side][k][c]->set_color(me ? Color{ 255, 232, 80, 255 } : Color{ 255, 255, 255, there ? uint8_t(255) : uint8_t(110) });
        }
    }
    void redraw() {
        swap->set_text(boards ? "Play " + secs_text(which) : "Leaderboards");
        play_side->set_display(boards ? Display::None : Display::Flex);
        board_side->set_display(boards ? Display::Flex : Display::None);
        puzzle->set_display(choosing == 1 ? Display::None : Display::Flex);
        drive->set_display(choosing == 0 ? Display::None : Display::Flex);
        game_row[1]->set_display(choosing == -1 ? Display::Flex : Display::None);
        for (int g = 0; g < 2; g++) {
            lengths[g]->set_display(choosing == g ? Display::Flex : Display::None);
            tab_row[g]->set_display((which >= kTrack) == (g == 1) ? Display::Flex : Display::None);
            game_tab[g]->apply_button_style((which >= kTrack) == (g == 1) ? ButtonStyle::Warning : ButtonStyle::Secondary);
        }
        const std::vector<Score> r = list(kSecs[kRope]);
        const std::string rope_best = r.empty() ? "" : " Your best: " + std::to_string(r.front().points) + " of 1000.";
        about->set_text(choosing == 0 ? std::string("Score as many points as you can before the time is up. New to it? Free Play shows its rules first.") :
            choosing == 1 ? std::string("Clear the course as fast as you can. New to it? Free Play shows its rules first.") :
            which == kRope && last != kNothing ? (last >= 1000 ? std::string("All 1000 swings! You did it!") : "You made it to " + std::to_string(last) + " of 1000 swings." + (last > before && before != kNothing ? " New personal best! It was " + std::to_string(before) + "." : rope_best)) :
            "Hot Rope Jump: 1000 swings, and the speed keeps changing." + rope_best);
        face_picture->set_src(face_name(party_players[0].load()));
        outfit->set_text(costume_name(party_players[0].load() & 7, party_costumes[0].load()));
        for (int k = 0; k < kLists; k++) {
            const std::vector<Score> l = list(kSecs[k]);
            length_best[k]->set_text(l.empty() ? (a_drive(k) ? "No time yet" : "No score yet") : "Best: " + points_text(k, l.front().points));
            tab[k]->apply_button_style(k == which ? ButtonStyle::Success : ButtonStyle::Secondary);
        }
        if (which >= kLists) return;
        const std::vector<Score> l = list(kSecs[which]);
        const mpu_times::View v = mpu_times::view();
        const bool ours = v.games == kGames && v.count == kFirstList + which, played = last != kNothing && secs == kSecs[which];
        const bool d = a_drive(which);
        result->set_text(!played ? std::string(d ? "Driver's Ed, " : "Mario's Puzzle Party Pro, ") + secs_text(which) : last == kMissed ? std::string("Not finished this time. Have another go!") :
            (d ? "Your time: " + points_text(which, last) + "   " : "You scored " + points_text(which, last) + "!   ") +
            (last > before ? (before == kNothing ? std::string(d ? "Your first time." : "Your first score.") : "New personal best! It was " + (d ? points_text(which, before) : std::to_string(before)) + ".") :
                place <= int(run::kKept) ? run::nth(place) + " on this PC." : "Personal best: " + points_text(which, before) + "."));
        for (size_t k = 0; k < run::kKept; k++) {
            const bool mine = k < l.size();
            put(0, k, mine, mine && played && int(k) + 1 == place, mine ? l[k].points : 0, "", mine ? l[k].chr : 0, mine ? l[k].date : 0);
            const bool there = ours && k < v.times.size();
            put(1, k, there, there && v.place > 0 && v.times[k].ms == v.ms && v.times[k].name == online::name, there ? as_points(which, v.times[k].ms) : 0,
                there ? v.times[k].name : "", there ? v.times[k].chr : 0, there ? v.times[k].day : 0);
        }
        const bool fine = mpu_times::name_ok(online::name);
        net_line->set_text(!fine ? "That name can't go on the leaderboard. Please type another." : ours ? net_text(v) : " ");
        send->set_enabled(fine && !l.empty() && any_good(which, l.front().points) && !online::name.empty() && v.state != mpu_times::View::Asking && !(ours && v.place > 0 && v.ms <= as_ms(which, l.front().points)));
    }
    void look_up(int k) {
        which = k;
        if (boards) mpu_times::ask(kGames, kFirstList + which, online::name);
        redraw();
    }
    void open() {
        name_in->set_text(online::name);
        boards = false;
        choosing = -1;
        if (which >= kLists) which = 0;
        last = kNothing;
        redraw();
        show_page(20);
    }
    void start(int k) {
        if (answer.load() != -1) return;
        which = k;
        secs = kSecs[k];
        scored = kNothing;
        last = kNothing;
        going = true;
        answer_title(7000 + std::max(0, k - kTrack + 1)); // (patches/ultimate_menu.c, start_challenge)
        if (answer.load() == -1) going = false;
    }
    void over(int points) { // (the game's thread: the minigame is left)
        scored = points;
        fprintf(stderr, "[ultimate-ui] challenge %d: %d\n", secs.load(), points);
    }
    void told(int what, int value) { // (the game's thread: mpu_challenge_told)
        if (!going) return;
        if (what == 1) over(value); // (the rope's swings)
        else over(value < 0 ? kMissed : -(value * 1000 / 30)); // (its clock's thirtieths of a second)
    }
    void come_back() { // the title is opened again
        if (!going) return;
        going = false;
        const int points = scored;
        choosing = -1;
        if (points == kMissed) {
            last = kMissed;
            boards = true;
            name_in->set_text(online::name);
            look_up(which);
            show_page(20);
            title_ctx.set_autofocus_element(swap);
        } else if (points != kNothing) {
            const std::vector<Score> was = list(secs);
            before = was.empty() ? kNothing : was.front().points;
            place = 1;
            for (const Score& o : was) place += o.points >= points;
            const std::time_t t = std::time(nullptr);
            std::tm d{};
#ifdef _WIN32
            localtime_s(&d, &t);
#else
            localtime_r(&t, &d);
#endif
            last = points;
            add({ secs, points, (d.tm_year + 1900) * 10000 + (d.tm_mon + 1) * 100 + d.tm_mday, party_players[0].load() & 7 });
            menu_keep();
            boards = which < kLists;
            name_in->set_text(online::name);
            if (boards) look_up(which);
            else redraw();
            show_page(20);
            title_ctx.set_autofocus_element(boards ? swap : rope); // (another go)
        } else {
            boards = false;
            redraw();
        }
    }
    void follow() { // (each frame: the answer has come)
        static int was = 0;
        if (page_now != 20 || was == mpu_times::changed()) return;
        was = mpu_times::changed();
        edit_title([]() { redraw(); });
    }
    void build(Element* root) {
        chal_page = page(root);
        chal_page->set_display(Display::None);
        heading(title_ctx, chal_page, "CHALLENGES");
        swap = title_ctx.create_element<Button>(chal_page, "", ButtonStyle::Success);
        swap->set_width(340, Unit::Dp);
        swap->add_pressed_callback([]() { 
            if (boards) start(which); // (the version whose scores are seen)
            else edit_title([]() { boards = true; last = kNothing; look_up(which >= kLists ? 0 : which); });
        });

        play_side = flex(chal_page, FlexDirection::Column, 18, NavigationType::Vertical);
        play_side->set_align_items(AlignItems::Center);
        for (Element*& r : game_row) {
            r = flex(play_side, FlexDirection::Row, 28, NavigationType::GridRow);
            r->set_justify_content(JustifyContent::Center);
        }
        const auto choose = [](int g) { choosing = g; redraw(); Button* first = length[g ? kTrack : 0]; title_ctx.set_autofocus_element(first); first->focus(); };
        static const auto pick = choose;
        puzzle = modes::button(title_ctx, game_row[0], 5, "puzzle", "", []() { edit_title([]() { pick(0); }); });
        drive = modes::button(title_ctx, game_row[0], 6, "drive", "", []() { edit_title([]() { pick(1); }); });
        rope = modes::button(title_ctx, game_row[1], 7, "rope", "", []() { start(kRope); });
        for (int g = 0; g < 2; g++) lengths[g] = flex(play_side, FlexDirection::Row, 18, NavigationType::GridRow);
        for (int k = 0; k < kLists; k++) {
            Element* one = title_ctx.create_element<Element>(lengths[k >= kTrack]);
            one->set_display(Display::Flex);
            one->set_flex_direction(FlexDirection::Column);
            one->set_align_items(AlignItems::Center);
            one->set_gap(8, Unit::Dp);
            length[k] = title_ctx.create_element<Button>(one, secs_text(k), ButtonStyle::Warning);
            length[k]->set_width(k >= kTrack ? 200 : 260, Unit::Dp);
            length[k]->add_pressed_callback([k]() { start(k); });
            length_best[k] = title_ctx.create_element<Label>(one, " ", LabelStyle::Small);
        }
        Element* who = flex(play_side, FlexDirection::Row, 14, NavigationType::Horizontal);
        who->set_align_items(AlignItems::Center);
        title_ctx.create_element<Label>(who, "Your character", LabelStyle::Normal);
        face = face_button(title_ctx, who, party_players[0].load(), face_picture);
        face->add_pressed_callback([]() { choose_party_character(0, 20); });
        outfit = title_ctx.create_element<Button>(who, "", ButtonStyle::Tertiary);
        outfit->set_width(300, Unit::Dp);
        outfit->add_pressed_callback([]() {
            if (dressed(party_players[0].load())) pick_costume(outfit, 0, party_costumes[0].load(), [](int v) { party_costumes[0] = v; },
                [](int k) { return free_outfit(0, party_players[0].load() & 7, k) == k; });
        });
        about = title_ctx.create_element<Label>(play_side, " ", LabelStyle::Small);
        about->set_text_align(TextAlign::Center);

        board_side = flex(chal_page, FlexDirection::Column, 14, NavigationType::Vertical);
        board_side->set_align_items(AlignItems::Center);
        result = title_ctx.create_element<Label>(board_side, " ", LabelStyle::Normal);
        Element* tabs = flex(board_side, FlexDirection::Row, 12, NavigationType::Horizontal);
        for (int g = 0; g < 2; g++) {
            game_tab[g] = title_ctx.create_element<Button>(tabs, g ? "Driver's Ed" : "Puzzle Party Pro", ButtonStyle::Secondary);
            game_tab[g]->set_width(330, Unit::Dp);
            game_tab[g]->add_pressed_callback([g]() { edit_title([g]() { if ((which >= kTrack) != (g == 1)) last = kNothing, look_up(g ? kTrack : 0); }); });
        }
        for (Element*& r : tab_row) r = flex(board_side, FlexDirection::Row, 12, NavigationType::Horizontal);
        for (int k = 0; k < kLists; k++) {
            tab[k] = title_ctx.create_element<Button>(tab_row[k >= kTrack], secs_text(k), ButtonStyle::Success);
            tab[k]->set_width(k >= kTrack ? 180 : 230, Unit::Dp);
            tab[k]->add_pressed_callback([k]() { edit_title([k]() { if (which != k) look_up(k); }); });
        }
        Element* both = flex(board_side, FlexDirection::Row, 24, NavigationType::Horizontal);
        for (int side : { 1, 0 }) {
            Element* card = title_ctx.create_element<Element>(both);
            card->set_display(Display::Flex);
            card->set_flex_direction(FlexDirection::Column);
            card->set_align_items(AlignItems::Center);
            card->set_padding(16, Unit::Dp);
            card->set_gap(7, Unit::Dp);
            card->set_class("mpu-card");
            if (side == 1) net_card = card;
            title_ctx.create_element<Label>(card, side ? "Everyone" : "This PC", LabelStyle::Normal)->set_margin_bottom(6, Unit::Dp);
            for (size_t k = 0; k < run::kKept; k++) {
                Element* r = title_ctx.create_element<Element>(card);
                r->set_display(Display::Flex);
                r->set_flex_direction(FlexDirection::Row);
                static const float wide[5] = { 78, 190, 220, 180, 190 };
                for (int c = 0; c < 5; c++) {
                    if (c == 2 && side == 0) continue; // (whoever plays here)
                    cell[side][k][c] = title_ctx.create_element<Label>(r, " ", LabelStyle::Small);
                    cell[side][k][c]->set_width(wide[c], Unit::Dp);
                }
            }
        }
        net_line = title_ctx.create_element<Label>(board_side, " ", LabelStyle::Small);
        name_row = flex(board_side, FlexDirection::Row, 14, NavigationType::Horizontal);
        name_row->set_align_items(AlignItems::Center);
        title_ctx.create_element<Label>(name_row, "Your name", LabelStyle::Small);
        name_in = title_ctx.create_element<TextInput>(name_row, true);
        name_in->set_width(360, Unit::Dp);
        name_in->add_text_changed_callback([](const std::string& t) {
            online::set_name(t);
            edit_title([]() { redraw(); });
        });

        Element* row = flex(chal_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        send = title_ctx.create_element<Button>(name_row, "Send My Best Score", ButtonStyle::Success);
        send->add_pressed_callback([]() {
            const std::vector<Score> l = list(kSecs[which]);
            if (l.empty() || !any_good(which, l.front().points) || online::name.empty() || !mpu_times::name_ok(online::name)) return;
            mpu_times::send(kGames, kFirstList + which, online::name, as_ms(which, l.front().points), l.front().chr);
        });
        back = title_ctx.create_element<Button>(row, "Back", ButtonStyle::Tertiary);
        back->add_pressed_callback([]() { edit_title([]() {
            menu_keep();
            last = kNothing;
            if (boards) { boards = false; redraw(); }
            else if (choosing >= 0) {
                Button* b = choosing ? drive : puzzle;
                choosing = -1;
                redraw();
                title_ctx.set_autofocus_element(b);
                b->focus();
            }
            else show_page(11);
        }); });
        for (Element* e : { net_card, (Element*)net_line, name_row }) if (!mpu_times::can()) e->set_display(Display::None);
    }
}
