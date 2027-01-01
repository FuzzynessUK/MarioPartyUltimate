// Online on Ultimate's title screen (part of ultimate_ui.cpp): the page with the player's name, Host and Join, and the
// room itself. The room is the engine's (lib/mario-party-engine/src/netplay/lobby.h), found by its code
// (room_code.h: no list of rooms, no address to type, no port of the router opened). The host has everything but the
// guests' own characters, costumes and Ready; what the host has set goes to every guest as Lobby's info, what a guest
// picks to the host as its extra. A player's place on the board is the game port they play.
//
// All of it is touched under the UI's lock: by the buttons, and by room_frame, which the title calls each frame.

void lab_party(int pick);
namespace online {
    std::string name;            // the player's, kept in ultimate_menu.txt
    int streamer = -1;           // Streamer Mode: -1 never asked, 0 off, 1 on

    netplay::RoomOpener opener;
    bool opening = false, hosting = false, again = false;
    std::unique_ptr<netplay::Lobby> lobby;
    netplay::LobbyView view;
    std::string code;
    bool code_shown = false;     // Streamer Mode: the host asked to see it here
    std::string why;             // the Online page's line
    std::vector<int32_t> words;  // the party as it starts (mpu_online_party), of the room that started a match
    std::vector<uint8_t> save;   // and the saved party it goes on with
    int load = -1;               // the host: which of `saved`
    // The characters and costumes a loaded party goes on with: the save's until somebody picks another. The place on the
    // board, its coins, stars and items stay as they were saved.
    std::atomic<int> load_chr[4], load_costume[4];
    std::atomic<int>& chr_of(int p) { return load >= 0 ? load_chr[p] : party_players[p]; }
    std::atomic<int>& costume_of(int p) { return load >= 0 ? load_costume[p] : party_costumes[p]; }
    constexpr size_t kSavedPlayers = kSaveHead + 32 + 0x68; // 0x38 bytes each: at 2 the controller, at 3 the character
    // A guest's picks for each controller of their computer (several may play on one), and how many times each was made (0:
    // never); applied: the ones the host has taken up.
    struct Wish { int count = 0, chr = 0, costume = 0; } wish[4];
    int applied[netplay::MAX_SEATS][4] = {};
    // A guest's word that someone beside them plays a computer's place (on), or plays it no longer; counted the same way.
    struct Place { int count = 0, port = 0, on = 0; } place;
    int placed[netplay::MAX_SEATS] = {};
    void add_player(int p, int seat);
    std::atomic<int> chrs[12], costumes[4]; // what the cards show (a guest's: the host's words)
    int board = 0, turns = 0, turn = 0, wheel = 0;
    int64_t drawn_at = 0;
    std::string back_code;       // after a match: the room everyone goes back to
    bool back_host = false;
    std::vector<uint32_t> removed; // the host's: the addresses sent away from this room and its matches
    int back_tries = 0;
    int64_t back_at = 0;

    Element *home_page = nullptr, *ask_page = nullptr, *room_page = nullptr;
    TextInput *name_in = nullptr, *code_in[2] = {};
    Element* code_row = nullptr;
    Element* code_box[2] = {};
    Button *home_first = nullptr, *home_streamer = nullptr, *ask_first = nullptr, *join_button = nullptr;
    Label *home_line = nullptr, *room_code = nullptr, *room_line = nullptr, *room_sum = nullptr;
    Button *copy_button = nullptr, *show_button = nullptr;
    struct Card {
        Element* card = nullptr;
        Label *head = nullptr, *who = nullptr, *state = nullptr;
        Button *chr = nullptr, *costume = nullptr, *seat = nullptr, *level = nullptr, *left = nullptr, *right = nullptr, *kick = nullptr, *shown = nullptr;
        Image* face = nullptr;
        Element* moves = nullptr;
        Element* had = nullptr; // a saved party's: what this place had
        Label *had_place = nullptr, *had_stars = nullptr, *had_coins = nullptr;
        std::string said; // what `state` shows
    } cards[4];
    struct Waiting { Element* row = nullptr; Label* text = nullptr; Button* accept = nullptr; } waiting[netplay::MAX_SEATS];
    Element *mode_row = nullptr, *mini_row = nullptr; // the host's: a party or minigames; then Free Play or a tournament
    Button *mode_buttons[3] = {}, *mini_buttons[3] = {};
    Element* duel_row = nullptr; // Duel Mode's: its board
    Button* duel_button = nullptr;
    int mini_mode = 1; // the one of the two chosen last
    Element* room_end = nullptr;
    bool showing = false; // the room's page is up
    Button *start = nullptr, *look_button = nullptr, *games_button = nullptr, *options_button = nullptr, *load_button = nullptr, *streamer_button = nullptr, *ready = nullptr, *leave = nullptr;

    bool in_room() { return lobby != nullptr; }
    bool host() { return in_room() && view.host; }

    // "seat.controller" -> both; false for nobody.
    bool who_at(int port, int& seat, int& pad) {
        return std::sscanf(view.ports[port].c_str(), "%d.%d", &seat, &pad) == 2;
    }
    const netplay::LobbyPlayer* player(int seat) {
        for (const auto& p : view.players) if (p.seat == seat) return &p;
        return nullptr;
    }
    int my_port() {
        for (int p = 0; p < 4; p++) {
            int s = -1, k = 0;
            const netplay::LobbyPlayer* who = who_at(p, s, k) ? player(s) : nullptr;
            if (who != nullptr && who->you && k == 0) return p;
        }
        return -1;
    }
    std::string plain(const std::string& in, size_t most) {
        std::string out;
        for (unsigned char c : in) {
            if ((std::isalnum(c) && c < 0x80) || c == ' ' || c == '-' || c == '_') out += char(c);
            if (out.size() == most) break;
        }
        return out;
    }

    // --- the host's words to every guest: the party, a number after another, each in 7-bit pieces ---
    // (After the match's own words and a saved party's turn: what each place of that party had, coins | stars << 16.)
    constexpr int kHadWord = kOnlineWords + 1, kRoomWords = kHadWord + 4;
    std::string packed(const std::vector<int32_t>& v) {
        std::string out(1, '\1');
        for (int32_t n : v) {
            uint32_t u = (uint32_t(n) << 1) ^ uint32_t(n >> 31);
            while (u >= 0x80) { out += char(u | 0x80); u >>= 7; }
            out += char(u);
        }
        return out;
    }
    bool unpacked(const std::string& in, std::vector<int32_t>& v) { // (it comes over the network)
        v.clear();
        if (in.empty() || in[0] != '\1') return false;
        for (size_t i = 1; i < in.size() && v.size() < size_t(kRoomWords);) {
            uint32_t u = 0;
            for (int k = 0; k < 35; k += 7) {
                if (i >= in.size()) return false;
                const uint8_t b = uint8_t(in[i++]);
                u |= uint32_t(b & 0x7F) << k;
                if (!(b & 0x80)) break;
            }
            v.push_back(int32_t(u >> 1) ^ -int32_t(u & 1));
        }
        return v.size() == size_t(kRoomWords);
    }

    // The party as the host has set it up, by the ports: mpu_online_party's words, then the turn a saved one is at (0: a
    // new party).
    std::vector<int32_t> party() {
        std::vector<int32_t> v(kRoomWords, 0);
        v[0] = all_boards()[party_board_index.load()].choice;
        v[1] = party_turns.load();
        for (int i = 0; i < 12; i++) v[2 + i] = party_players[i].load();
        v[15] = mpu_opts::pack_word(mpu_opts::Word::Duels, {}); v[16] = wheel_word(); v[17] = mushrooms_word(); v[18] = mpu_opts::pack_word(mpu_opts::Word::OneP, {});
        for (int i = 0; i < 4; i++) v[19 + i] = stars_given(i);
        for (int i = 0; i < 5; i++) v[23 + i] = game_opts[i].load();
        for (int i = 0; i < 4; i++) v[28 + i] = worn(party_players[i].load(), party_costumes[i].load());
        v[kExtrasWord] = extras_word(false);
        v[kOnlineWords - 1] = speeds_word();
        if (load >= 0 && load < int(saved.size())) {
            const uint8_t* system = save_block(saved[load]) + 32;
            v[0] = save_board(saved[load]);
            v[1] = system[2];
            v[kOnlineWords] = std::max<int>(1, system[3]);
            for (int i = 0; i < 4; i++) {
                v[2 + i] = load_chr[i].load() & 7;
                v[28 + i] = worn(load_chr[i].load(), load_costume[i].load());
                const uint8_t* had = saved[load].data.data() + kSavedPlayers + i * 0x38;
                v[kHadWord + i] = std::clamp<int>(int16_t(had[10] << 8 | had[11]), 0, 999) | std::clamp<int>(int8_t(had[14]), 0, 99) << 16;
            }
        }
        for (int i = 0; i < 4; i++) v[6 + i] = view.ports[i] == "-" ? 1 : 0;
        std::string names[4];
        int hosts = 0;
        for (int i = 0; i < 4; i++) {
            int s = -1, k = 0;
            const netplay::LobbyPlayer* who = who_at(i, s, k) ? player(s) : nullptr;
            if (who == nullptr) continue;
            if (s == 0) hosts |= 1 << i;
            names[i] = k > 0 ? plain(who->name, 10) + " " + std::to_string(k + 1) : plain(who->name, 12);
        }
        tour::write_words(v.data(), v[kOnlineWords] ? 0 : party_mode.load(), hosts, names);
        if (v[tour::kFirst] == 3) v[tour::kFirst + 1] = duel_map.load();
        if (v[kOnlineWords] != 0 || party_mode.load() == 0) custom_words(v.data());
        return v;
    }

    void take_up_places() { // the host: the guests' friends beside them
        for (int s = 1; s < netplay::MAX_SEATS; s++) {
            const netplay::LobbyPlayer* who = player(s);
            if (who == nullptr) { // (whoever comes to this seat next starts anew)
                placed[s] = 0;
                for (int& n : applied[s]) n = 0;
                continue;
            }
            if (who->asking || who->extra.size() != 15) continue;
            const char* e = who->extra.data() + 12;
            const int p = uint8_t(e[1]) & 3;
            if (e[0] == 0 || uint8_t(e[0]) == placed[s]) continue;
            placed[s] = uint8_t(e[0]);
            int of = -1, k = 0;
            const bool taken = who_at(p, of, k);
            if (e[2] && !taken) add_player(p, s);
            else if (!e[2] && taken && of == s && k > 0) lobby->set_port(p, "-");
            else continue;
            view = lobby->view();
        }
    }
    int chrs_now(int p) { return (host() ? chr_of(p) : chrs[p]).load() & 7; }
    int costume_now(int p) { return (host() ? costume_of(p) : costumes[p]).load(); }
    // A computer whose character player p takes: it has theirs instead, or where somebody else is that one too, one nobody has.
    void give_way(int o, int p) {
        auto had = [o, p](int chr) {
            for (int q = 0; q < 4; q++) if (q != o && q != p && chrs_now(q) == chr) return true;
            return chr == chrs_now(o);
        };
        int chr = chrs_now(p);
        for (int k = 0; k < 8 && had(chr); k++) chr = k;
        chr_of(o) = chr;
        costume_of(o) = worn(chr, costume_of(o).load());
    }
    // The costume nearest `want` nobody else in that character wears (two people may be the same one in different costumes);
    // -1: none is left.
    int free_costume(int p, int chr, int want) {
        for (int k = 0; k < 6; k++) {
            const int c = (want + k) % 6;
            if (worn(chr, c) != c) continue;
            bool free = true;
            for (int o = 0; o < 4; o++) free = free && (o == p || view.ports[o] == "-" || chrs_now(o) != (chr & 7) || worn(chr, costume_now(o)) != c);
            if (free) return c;
        }
        return -1;
    }
    void take_up_picks() { // the host: the guests' new picks (nobody gets the character and costume another person has)
        bool changed = false;
        for (int p = 0; p < 4; p++) {
            int s = -1, k = 0;
            if (!who_at(p, s, k) || s <= 0 || s >= netplay::MAX_SEATS || k < 0 || k > 3) continue;
            const netplay::LobbyPlayer* who = player(s);
            if (who == nullptr || who->extra.size() != 15) continue;
            const char* e = who->extra.data() + k * 3;
            if (e[0] == 0 || uint8_t(e[0]) == applied[s][k]) continue;
            applied[s][k] = uint8_t(e[0]);
            if (load >= 0 && e[0] == 1) continue; // (what they came into the room with, not a pick)
            const int chr = uint8_t(e[1]) & 7, costume = uint8_t(e[2]) % 6;
            const int wears = free_costume(p, chr, worn(chr, costume));
            if (wears < 0) continue;
            for (int o = 0; o < 4; o++) if (o != p && view.ports[o] == "-" && (chr_of(o).load() & 7) == chr) give_way(o, p);
            chr_of(p) = chr;
            costume_of(p) = wears;
            changed = true;
        }
        if (changed) refresh_party();
    }
    std::string wishes_sent() {
        std::string e;
        for (const Wish& w : wish) e += char(w.count), e += char(w.chr), e += char(w.costume);
        e += char(place.count), e += char(place.port), e += char(place.on);
        return e;
    }
    void send_wish(int pad, int chr, int costume) {
        wish[pad] = { wish[pad].count % 255 + 1, chr, costume };
        if (lobby) lobby->set_extra(wishes_sent());
    }
    // Which of this computer's controllers plays the place; -1: none of them.
    int my_pad(int p) {
        int s = -1, k = 0;
        const netplay::LobbyPlayer* who = who_at(p, s, k) ? player(s) : nullptr;
        return who != nullptr && who->you && k >= 0 && k < 4 ? k : -1;
    }

    void set_name(const std::string& t);
    void keep_name() {
        if (name_in == nullptr) return;
        set_name(name_in->get_text());
    }
    void set_name(const std::string& t) {
        name = plain(t, 12);
        while (!name.empty() && name.back() == ' ') name.pop_back();
        while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    }
    netplay::LobbyOptions options() {
        netplay::LobbyOptions o;
        o.name = name.empty() ? "Player" : name;
        o.streamer = streamer == 1;
        o.extra = wishes_sent();
        o.removed = removed;
        return o;
    }
    void say(const std::string& line) {
        why = line;
        if (home_line != nullptr) home_line->set_text(line.empty() ? " " : line);
    }
    // Hosts a room (`same`: with this code, the one after the last match) or joins the one with this code.
    void open_room(bool as_host, const std::string& with_code) {
        if (opening) return;
        if (with_code.empty()) removed.clear(); // (a new room)
        keep_name();
        opening = true;
        hosting = as_host;
        for (Wish& w : wish) w = {};
        wish[0] = { 1, party_players[0].load() & 7, party_costumes[0].load() };
        place = {};
        for (auto& a : applied) for (int& n : a) n = 0;
        for (int& n : placed) n = 0;
        code_shown = false;
        load = -1;
        words.clear();
        save.clear();
        say(as_host ? "Opening a room..." : "Joining the room...");
        opener.start([as_host, with_code, o = options(), mods = recomp::current_mod_game_id()]() mutable {
            netplay::OpenedRoom room;
            o.set = mp_netplay::identity_before_start(mods); // (reads the whole program: not on the game's thread)
            if (as_host) {
                netplay::RoomCodeOptions rc = netplay::room_code_options();
                if (!with_code.empty()) netplay::read_room_code(with_code, rc.secret), rc.same = true;
                room.lobby = netplay::host_by_code(std::move(o), room.code, room.why, rc);
            } else {
                room.lobby = netplay::join_by_code(with_code, std::move(o), room.why);
            }
            const std::string by = " Host or join by address and port instead."; // (Ultimate has room codes only)
            if (size_t at = room.why.find(by); at != std::string::npos) room.why.erase(at, by.size());
            return room;
        });
    }
    void go_home(const std::string& line) {
        lobby.reset();
        view = netplay::LobbyView{};
        code.clear();
        load = -1;
        say(line);
        refresh_party();
        show_page(9);
    }
    void leave_room() {
        back_code.clear();
        if (lobby) lobby->leave();
        go_home("");
    }

    std::string card_state(int p) {
        int s = -1, k = 0;
        const netplay::LobbyPlayer* who = who_at(p, s, k) ? player(s) : nullptr;
        if (who == nullptr) return " ";
        if (s <= 0) return words_of("Host");
        std::string st = who->check == netplay::Check::Waiting ? "Checking the game" : who->check == netplay::Check::Different ? "Different game files" : who->ready ? "Ready" : "Not ready";
        return words_of(st + ", " + std::to_string(who->ping_ms) + " ms");
    }
    // All that the room's page shows, but the pings: the page is written anew only when this is another one (writing it
    // lays the whole menu out again, which took long enough to be seen ten times a second).
    std::string drawn; // the page as it was last written ("": write it anew)
    int64_t pinged_at = 0;
    Label* room_delay = nullptr;
    std::string delay_said;
    void refresh_delay() { // rollback's delay, as a match started now would pick it (the worst ping's)
        uint32_t worst = 0;
        for (const auto& q : view.players) if (!q.asking) worst = std::max<uint32_t>(worst, uint32_t(std::max<int>(0, int(q.ping_ms))));
        const uint32_t n = netplay::roll_delay_for(worst, 30.0); // (netplay.cpp's frame rate)
        const std::string t = "Rollback Delay: " + std::to_string(n) + (n == 1 ? " frame" : " frames");
        if (t != delay_said) room_delay->set_text(delay_said = t);
    }
    std::string page_words(const std::vector<int32_t>& v) {
        std::string w = packed(v);
        const auto add = [&w](const std::string& t) { w += t; w += '\n'; };
        add(code + (code_shown ? "s" : "") + std::to_string(streamer) + ' ' + std::to_string(load) + ' ' + std::to_string(int(view.stage)) + (view.host ? "h" : "") + (view.can_start ? "c" : ""));
        add(view.not_yet);
        for (const auto& d : view.differences) add(d);
        for (const auto& t : view.ports) add(t);
        for (const auto& q : view.via_host) add(std::to_string(q.first) + ' ' + std::to_string(q.second));
        for (const auto& q : view.players) add(q.name + '\t' + std::to_string(q.seat) + ' ' + std::to_string(int(q.check)) + (q.ready ? "r" : "") + (q.you ? "y" : "") + (q.asking ? "a" : "") + (q.hidden ? "h" : ""));
        add(std::to_string(party_mode.load()) + ' ' + std::to_string(mini_mode) + ' ' + std::to_string(duel_map.load()) + ' ' + std::to_string(tour::pool_size()));
        return w;
    }
    void refresh_room() {
        const bool h = view.host;
        std::vector<int32_t> v;
        if (h) v = party();
        else if (!unpacked(view.info, v)) v.assign(kRoomWords, 0);
        for (int i = 0; i < 12; i++) chrs[i] = i < 4 ? v[2 + i] & 7 : v[2 + i];
        for (int i = 0; i < 4; i++) costumes[i] = std::clamp<int>(v[28 + i], 0, 5);
        board = v[0]; turns = v[1]; turn = v[kOnlineWords]; wheel = v[16] & 0xFF;
        const bool loaded = turn > 0;
        if (looking && !h && (page_now == 6 || (page_now >= 15 && page_now <= 17)) && v != looked) { // (the host has changed something)
            looked = v;
            refresh_game_options();
            refresh_changes();
            if (page_now == 16) custom::show_kind();
            if (page_now == 17) itempool::show_all();
        }
        if (!showing) { drawn.clear(); return; } // (another page is up: Board Changes, the characters, ...)
        std::string now_shown = page_words(v);
        if (now_shown == drawn) {
            const int64_t now = netplay::now_ms();
            if (now - pinged_at < 1000) return;
            pinged_at = now;
            refresh_delay();
            for (int p = 0; p < 4; p++) {
                const std::string st = card_state(p);
                if (st != cards[p].said) cards[p].state->set_text(cards[p].said = st);
            }
            return;
        }
        drawn = std::move(now_shown);
        refresh_delay();
        const bool hide = streamer == 1 && !code_shown;
        room_code->set_text(!h ? std::string("ONLINE ROOM") : hide ? std::string("ROOM CODE HIDDEN") : "ROOM CODE  " + code);
        copy_button->set_display(h ? Display::Flex : Display::None);
        show_button->set_display(h && streamer == 1 ? Display::Flex : Display::None);
        show_button->set_text(hide ? "Show Code" : "Hide Code");
        const int mine = my_port();
        const bool two = !loaded && v[tour::kFirst] == 3; // Duel Mode: two play
        std::string watching;
        for (int p = 0; p < 4; p++) {
            Card& c = cards[p];
            int s = -1, k = 0;
            c.card->set_display(two && p > 1 ? Display::None : Display::Flex);
            if (two && p > 1 && who_at(p, s, k) && player(s) != nullptr) watching += (watching.empty() ? "" : " and ") + player(s)->name + (k == 0 ? "" : k == 1 ? " (2nd)" : k == 2 ? " (3rd)" : " (4th)");
            const netplay::LobbyPlayer* who = who_at(p, s, k) ? player(s) : nullptr;
            c.head->set_text("Player " + std::to_string(p + 1));
            c.who->set_text(who == nullptr ? std::string("Computer") : words_of(who->name + (k > 0 ? (k == 1 ? " (2nd)" : k == 2 ? " (3rd)" : " (4th)") : who->you ? " (you)" : "")));
            c.state->set_text(c.said = card_state(p));
            c.state->set_color(who != nullptr && (s == 0 || who->ready) ? Color{ 120, 255, 140, 255 } : Color{ 220, 220, 220, 255 });
            c.face->set_src(face_name(chrs[p].load() & 7));
            c.had->set_display(loaded ? Display::Flex : Display::None);
            if (loaded) {
                const auto worth = [&v](int o) { return v[kHadWord + o] >> 16 & 0x7F ? (v[kHadWord + o] >> 16 & 0x7F) * 1000 + (v[kHadWord + o] & 0x3FF) : v[kHadWord + o] & 0x3FF; };
                int place = 0;
                for (int o = 0; o < 4; o++) place += worth(o) > worth(p);
                static const char* const kth[4] = { "1st", "2nd", "3rd", "4th" };
                static const Color tint[4] = { { 255, 222, 70, 255 }, { 215, 225, 240, 255 }, { 240, 170, 110, 255 }, { 170, 190, 235, 255 } };
                c.had_place->set_text(kth[place]);
                c.had_place->set_color(tint[place]);
                c.had_stars->set_text("x" + std::to_string(v[kHadWord + p] >> 16 & 0x7F));
                c.had_coins->set_text("x" + std::to_string(v[kHadWord + p] & 0x3FF));
            }
            const bool can = (h ? (s <= 0) : my_pad(p) >= 0);
            c.chr->set_enabled(can);
            c.costume->set_text(costume_name(chrs[p].load() & 7, costumes[p].load()));
            c.costume->set_enabled(can);
            c.level->set_text(kLevels[std::clamp<int>(v[10 + p], 0, 2)]);
            c.level->set_display(who == nullptr && !loaded ? Display::Flex : Display::None);
            c.level->set_enabled(h);
            c.moves->set_display(h ? Display::Flex : Display::None);
            c.left->set_enabled(p > 0);
            c.right->set_enabled(p < (two ? 1 : 3));
            c.seat->set_display((h || mine >= 0) && (who == nullptr || (k > 0 && (h || who->you))) ? Display::Flex : Display::None);
            c.seat->set_text(words_of(who == nullptr ? "Add a Player" : "Computer"));
            c.kick->set_display(h && s > 0 && k == 0 ? Display::Flex : Display::None); // (their whole computer goes)
            c.shown->set_display(h && s > 0 && streamer == 1 ? Display::Flex : Display::None);
            if (who != nullptr) c.shown->set_text(words_of(who->hidden ? "Show Name" : "Hide Name"));
        }
        bool asking_me = false;
        for (int s = 1; s < netplay::MAX_SEATS; s++) {
            const netplay::LobbyPlayer* who = player(s);
            if (who != nullptr && who->asking && who->you) asking_me = true;
            const bool on = h && who != nullptr && who->asking;
            waiting[s].row->set_display(on ? Display::Flex : Display::None);
            if (on) waiting[s].text->set_text(who->hidden ? std::string("Someone wants to join") : who->name + " wants to join");
        }
        const int mode = std::clamp<int>(v[tour::kFirst], 0, 4);
        mode_row->set_display(h && !loaded ? Display::Flex : Display::None);
        mini_row->set_display(h && !loaded && (mode == 1 || mode == 2 || mode == 4) ? Display::Flex : Display::None);
        // The lines at the top in the middle (the frame rate, the delay) stay clear of the room's code with the Minigames'
        // rows on the page; with somebody asking to join there as well, their row has the delay's place.
        const bool long_page = h && !loaded && (mode == 1 || mode == 2 || mode == 4);
        bool asking = false;
        for (const auto& q : view.players) asking = asking || q.asking;
        const bool longest = long_page && mode == 2; // (the tournament's)
        room_page->set_margin_top(long_page ? (asking ? 20.0f : longest ? 66.0f : 50.0f) : 0.0f, Unit::Dp);
        room_page->set_margin_bottom(longest ? 8.0f : long_page ? 12.0f : 0.0f, Unit::Dp); // (the next row is the party page's own)
        room_end->set_margin_top(longest ? 0.0f : 12.0f, Unit::Dp);
        room_delay->set_display(showing && !(long_page && asking) ? Display::Block : Display::None);
        duel_row->set_display(h && !loaded && mode == 3 ? Display::Flex : Display::None);
        duel_button->set_text(words_of(std::string("Duel Board: ") + kDuelMaps[duel_map.load()]));
        if (mode == 1 || mode == 2 || mode == 4) mini_mode = mode;
        for (int k = 0; k < 3; k++) mode_buttons[k]->apply_button_style((mode == 0 ? 0 : mode == 3 ? 2 : 1) == k ? ButtonStyle::Primary : ButtonStyle::Secondary);
        for (int k = 0; k < 3; k++) {
            mini_buttons[k]->apply_button_style(mode == (k < 2 ? k + 1 : 4) ? ButtonStyle::Primary : ButtonStyle::Secondary);
        }
        std::string sum = mode == 1 ? "Free Play: every minigame, anyone picks" : mode == 2 ? "Tournament: " + std::to_string(v[tour::kFirst + 1]) + " rounds   " + tour::kWho[v[tour::kFirst + 2] & 3] + (v[tour::kFirst + 3] ? "   Placings" : "   1st only") : mode == 3 ? std::string("Duel Mode: ") + kDuelMaps[std::clamp<int>(v[tour::kFirst + 1], 0, 5)] + "   Players 1 and 2 play" : mode == 4 ? "Play All Minigames: " + std::to_string(v[tour::kFirst + 1]) + " minigames in a random order" : "Board: ";
        for (const auto& b : all_boards()) if (mode == 0 && b.choice == board) sum += b.name;
        if (mode == 0) sum += loaded ? "   Saved party, turn " + std::to_string(turn) + " of " + std::to_string(turns) : "   " + std::to_string(turns) + " turns";
        if (mode == 0) sum += wheel == 0 ? "   All minigames" : wheel == 4 ? "   Custom minigames" : "   MP" + std::to_string(wheel) + " minigames";
        room_sum->set_text(sum);
        std::string line;
        if (h) line = view.can_start ? "Everyone is ready." : view.not_yet;
        else if (view.stage == netplay::LobbyStage::Connecting) line = "Waiting for the host to answer...";
        else if (asking_me) line = "Waiting for the host to let you in.";
        else if (!view.differences.empty()) line = "Your game differs from the host's: " + view.differences[0];
        for (const auto& pr : view.via_host) {
            const netplay::LobbyPlayer *a = player(pr.first), *b = player(pr.second);
            if (a && b) line += "  " + a->name + " and " + b->name + " play through the host: more input delay.";
        }
        const netplay::LobbyPlayer* me = nullptr;
        for (const auto& p : view.players) if (p.you) me = &p;
        const bool am_ready = me != nullptr && me->ready;
        if (line.empty()) line = am_ready ? "Waiting for the host to start." : "Pick your character, then press Ready.";
        if (!watching.empty()) line += "  Duel Mode is for two: " + watching + " will watch.";
        room_line->set_text(line);
        start->set_display(h ? Display::Flex : Display::None);
        const bool none = mode == 2 && !loaded && tour::pool_size() == 0;
        if (h && none) room_line->set_text("There are no minigames in the tournament: put some in.");
        start->set_enabled(view.can_start && !none);
        party_page->set_display(showing && h && !loaded && mode != 1 && mode != 3 ? Display::Flex : Display::None); // (the host's options, in the room)
        room_sum->set_display(h && !loaded && mode != 1 && mode != 3 ? Display::None : Display::Block); // (a label as Flex shows no text)
        options_button->set_display(!loaded && mode == 0 && (h || (view.stage == netplay::LobbyStage::InRoom && !asking_me)) ? Display::Flex : Display::None);
        games_button->set_display(!loaded && mode == 0 && (h || (view.stage == netplay::LobbyStage::InRoom && !asking_me)) ? Display::Flex : Display::None);
        load_button->set_display(h ? Display::Flex : Display::None);
        load_button->set_text(words_of(loaded ? "New Party" : "Load Game"));
        streamer_button->set_display(h ? Display::Flex : Display::None);
        streamer_button->set_text(words_of(streamer == 1 ? "Streamer Mode: On" : "Streamer Mode: Off"));
        ready->set_display(h ? Display::None : Display::Flex);
        look_button->set_display(!h && !loaded && mode == 0 && view.stage == netplay::LobbyStage::InRoom && !asking_me ? Display::Flex : Display::None);
        ready->set_text(words_of(am_ready ? "Not Ready" : "Ready"));
        ready->set_enabled(view.differences.empty() && mine >= 0);
        leave->set_text(words_of(h ? "Close Room" : "Leave Room"));
    }
    void redraw() { drawn_at = 0; drawn.clear(); }

    // Two places at the table change players (and, in a new party, the characters go with them).
    void swap_places(int a, int b) {
        if (!host() || a < 0 || b < 0 || a > 3 || b > 3) return;
        const std::string pa = view.ports[a], pb = view.ports[b];
        lobby->set_port(a, pb);
        lobby->set_port(b, pa);
        if (load < 0) {
            auto swap = [](std::atomic<int>& x, std::atomic<int>& y) { const int t = x.load(); x = y.load(); y = t; };
            swap(party_players[a], party_players[b]);
            swap(party_players[8 + a], party_players[8 + b]);
            swap(party_costumes[a], party_costumes[b]);
            swap(party_stars[a], party_stars[b]);
        }
        view = lobby->view();
        refresh_party();
        redraw();
    }
    // A computer's place becomes the next controller's of one of the computers in the room (friends who sit together), and
    // back.
    void add_player(int p, int seat) {
        if (!host() || view.ports[p] != "-" || player(seat) == nullptr) return;
        for (int k = 1; k < 4; k++) {
            const std::string who = std::to_string(seat) + "." + std::to_string(k);
            bool used = false;
            for (const auto& port : view.ports) used = used || port == who;
            if (used) continue;
            applied[seat][k] = 0; // (what they picked for it before, if they did, counts again)
            lobby->set_port(p, who);
            break;
        }
        view = lobby->view();
        redraw();
    }
    void seat_pressed(int p) {
        if (!in_room()) return;
        int s = -1, k = 0;
        if (!host()) { // the host is asked, and does it by itself (take_up_places)
            place = { place.count % 255 + 1, p, who_at(p, s, k) ? 0 : 1 };
            lobby->set_extra(wishes_sent());
            return;
        }
        if (who_at(p, s, k)) {
            if (k > 0) lobby->set_port(p, "-");
            view = lobby->view();
            redraw();
            return;
        }
        Choices all;
        for (const auto& q : view.players) {
            bool plays = false;
            for (int o = 0; o < 4; o++) plays = plays || (who_at(o, s, k) && s == q.seat);
            if (plays && !q.asking) all.push_back({ q.seat, q.you ? std::string("On this computer") : "With " + (q.hidden ? "Player " + std::to_string(q.seat + 1) : q.name) });
        }
        if (all.size() < 2) return add_player(p, 0);
        pick_one(cards[p].seat, "WHERE DO THEY PLAY?", all, -1, [p](int seat) { add_player(p, seat); });
    }

    // Party Mode, Minigames (-1: the last of its kinds), Duel Mode.
    void to_mode(int m) {
        party_mode = m < 0 ? mini_mode : m;
        int s = -1, k = 0;
        for (int p = 2; m == 3 && p < 4; p++) { // (the first two places play: a computer's there is given up for a player)
            for (int to = 0; to < 2 && who_at(p, s, k); to++) if (!who_at(to, s, k)) { swap_places(p, to); break; }
        }
        refresh_party();
        redraw();
    }

    std::atomic<bool> going{ false }; // the room has started a match: the game starts over into it
    void begin() {
        if (view.host) {
            words = party();
            words.resize(kOnlineWords + 1); // (what the places had is the room's only)
            words[kExtrasWord] = extras_word(true);
            save.clear();
            if (load >= 0 && load < int(saved.size())) {
                save = saved[load].data;
                for (int p = 0; p < 4; p++) { // (who they are now)
                    save[kSavedPlayers + p * 0x38 + 3] = uint8_t(load_chr[p].load() & 7);
                    save[8 + p] = uint8_t(worn(load_chr[p].load(), load_costume[p].load()));
                }
                save_now = saved[load].file.filename().string(); // (the host's own file goes on)
            } else save_now.clear();
        }
        back_code.clear();
        if (netplay::RoomSecret s; netplay::read_room_code(code, s) == netplay::CodeRead::Ok) back_code = netplay::room_code_text(netplay::next_room_secret(s));
        back_host = view.host;
        if (view.host) removed = lobby->removed();
        back_tries = 0;
        std::string line;
        netplay::Lobby::Match match = lobby->take_match();
        lobby.reset();
        opening = false;
        if (!mp_netplay::restart_into_match(std::move(match), line)) { go_home("The match couldn't start: " + line); return; }
        fprintf(stderr, "[ultimate-online] the room starts a match\n");
        going = true;
        hide_context(title_ctx);
    }

    // The title's every frame, the UI's lock held.
    void frame() {
        if (going) return;
        const int64_t now = netplay::now_ms();
        netplay::OpenedRoom room;
        if (opening && opener.take(room)) {
            opening = false;
            if (room.lobby) {
                lobby = std::move(room.lobby);
                if (!room.code.empty()) code = room.code; // (a guest's is the one it typed)
                view = lobby->view();
                back_code.clear();
                edit_title([]() { show_page(8); });
                redraw();
            } else if (!back_code.empty() && ++back_tries < 5) {
                back_at = now + 2000; // the others are not back yet
            } else {
                back_code.clear();
                edit_title([&]() { go_home(room.why); });
            }
        }
        if (!opening && !lobby && !back_code.empty() && now >= back_at) { // after a match: everyone back into a room
            if (!back_host) code = back_code;
            edit_title([]() { open_room(back_host, back_code); say("The match is over. Going back to the room..."); show_page(9); });
        }
        if (!lobby || now - drawn_at < 100) return;
        drawn_at = now;
        view = lobby->view();
        if (view.stage == netplay::LobbyStage::Started) { begin(); return; }
        if (view.stage == netplay::LobbyStage::Closed) {
            const std::string line = view.why;
            edit_title([&]() { go_home(line); });
            return;
        }
        edit_title([]() {
            if (view.host) {
                take_up_places();
                take_up_picks();
                lobby->set_info(packed(party()));
            }
            refresh_room();
        });
    }

    // A saved party is taken up: everyone back in the place they had (a party saved before it knew who played: by their
    // controllers), whoever is new in what is left. The host can still move people, and everyone pick another character.
    void take_load(int i) {
        if (i < 0 || i >= int(saved.size())) return;
        load = i;
        const std::vector<uint8_t>& d = saved[i].data;
        const std::vector<std::string> was(std::begin(view.ports), std::end(view.ports));
        std::string now[4];
        bool used[4] = {};
        const bool known = d[12] | d[13] | d[14] | d[15];
        for (int p = 0; p < 4; p++) {
            load_chr[p] = d[kSavedPlayers + p * 0x38 + 3] & 7;
            load_costume[p] = d[8 + p] % 6;
            const int who = d[12 + p] - 1, pad = d[kSavedPlayers + p * 0x38 + 2] & 3;
            for (int o = 0; o < 4; o++) {
                if (used[o] || was[o] == "-" || (known ? who < 0 || was[o] != std::to_string(who / 4) + "." + std::to_string(who % 4) : o != pad)) continue;
                now[p] = was[o];
                used[o] = true;
                break;
            }
        }
        for (int people = 1; people >= 0; people--) {
            for (int o = 0; o < 4; o++) {
                if (used[o] || (was[o] != "-") != (people == 1)) continue;
                for (int p = 0; p < 4; p++) if (now[p].empty()) { now[p] = was[o]; used[o] = true; break; }
            }
        }
        for (int p = 0; p < 4; p++) if (lobby) lobby->set_port(p, now[p]);
        if (lobby) view = lobby->view();
        redraw();
    }
    void pick_save(int i) { edit_title([i]() { take_load(i); show_page(8); }); }

    void choose_character(int p) {
        party_chooser_player = p;
        party_chooser_from = 8;
        show_page(3);
        show_chooser(title_ctx, party_chooser, p, chrs);
    }
    // The chooser's answer in a room.
    // Another person has that character: the next costume they don't wear. False: there is none, and the chooser says who.
    bool character_chosen(int chr) {
        const int p = party_chooser_player;
        for (int o = 0; o < 4; o++) {
            if (o == p || (chrs[o].load() & 7) != chr) continue;
            if (view.ports[o] != "-") {
                if (free_costume(p, chr, 0) >= 0) continue;
                std::string n = kChrNames[chr & 7];
                for (char& ch : n) ch = char(std::toupper((unsigned char)ch));
                party_chooser.head->set_text(n + " IS TAKEN BY PLAYER " + std::to_string(o + 1));
                return false;
            }
            if (host()) give_way(o, p);
        }
        if (host()) {
            chr_of(p) = chr;
            costume_of(p) = std::max(0, free_costume(p, chr, worn(chr, costume_of(p).load())));
        } else {
            const int k = my_pad(p);
            if (k >= 0) send_wish(k, chr, dressed(chr) ? costumes[p].load() : 0);
        }
        redraw();
        return true;
    }

    Button* btn(Element* parent, const char* text, void (*pressed)(int), int n, ButtonStyle style = ButtonStyle::Tertiary) {
        Button* b = title_ctx.create_element<Button>(parent, words_of(text), style, ButtonSize::Medium);
        b->add_pressed_callback([pressed, n]() { edit_title([pressed, n]() { pressed(n); }); });
        return b;
    }

    void build(Element* root) {
        home_page = page(root);
        home_page->set_display(Display::None);
        home_page->set_gap(16, Unit::Dp);
        heading(title_ctx, home_page, "ONLINE");
        title_ctx.create_element<Label>(home_page, "Play with friends on other computers. Everyone needs this same version.", LabelStyle::Small);
        auto field = [](Element* parent, const char* label, const std::string& text, bool visible) {
            Element* row = flex(parent, FlexDirection::Row, 14, NavigationType::Horizontal);
            row->set_align_items(AlignItems::Center);
            title_ctx.create_element<Label>(row, label, LabelStyle::Small);
            TextInput* t = title_ctx.create_element<TextInput>(row, visible);
            t->set_width(360, Unit::Dp);
            t->set_text(text);
            return std::pair<Element*, TextInput*>{ row, t };
        };
        name_in = field(home_page, "Your name", name, true).second;
        name_in->add_text_changed_callback([](const std::string&) { keep_name(); });
        home_first = btn(home_page, "Host a Room", [](int) {
            if (streamer < 0) { show_page(10); return; }
            back_code.clear();
            open_room(true, "");
        }, 0, ButtonStyle::Primary);
        home_first->set_width(420, Unit::Dp);
        code_row = flex(home_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        code_row->set_align_items(AlignItems::Center);
        for (int k = 0; k < 2; k++) std::tie(code_box[k], code_in[k]) = field(code_row, "Room code", "", k == 0); // (Streamer Mode's shows dots)
        btn(code_row, "Paste", [](int) {
            if (char* t = SDL_GetClipboardText()) {
                std::string text = online::plain(t, 24);
                SDL_free(t);
                for (TextInput* in : code_in) in->set_text(text);
            }
        }, 0, ButtonStyle::Secondary);
        join_button = btn(code_row, "Join", [](int) {
            const std::string typed = code_in[streamer == 1]->get_text();
            netplay::RoomSecret s;
            const netplay::CodeRead r = netplay::read_room_code(typed, s);
            if (r != netplay::CodeRead::Ok) {
                say(typed.empty() ? "Type or paste the room code the host gives you." : r == netplay::CodeRead::Typo ? "There is a mistake in that code: check it with the host." : "A room code is 12 letters and numbers, like K7PM-4XQ2-HT9C.");
                return;
            }
            back_code.clear();
            code = netplay::room_code_text(s);
            open_room(false, code);
        }, 0, ButtonStyle::Primary);
        home_streamer = btn(home_page, "", [](int) { streamer = streamer == 1 ? 0 : 1; show_page(9); }, 0);
        home_line = title_ctx.create_element<Label>(home_page, " ", LabelStyle::Small);
        btn(home_page, "Back", [](int) {
            opener.drop();
            opening = false;
            back_code.clear();
            say("");
            show_page(0);
        }, 0);

        ask_page = page(root);
        ask_page->set_display(Display::None);
        ask_page->set_gap(16, Unit::Dp);
        heading(title_ctx, ask_page, "STREAMER MODE");
        title_ctx.create_element<Label>(ask_page, "Are you streaming? With Streamer Mode on, the room code stays hidden until you show it, and nobody", LabelStyle::Small);
        title_ctx.create_element<Label>(ask_page, "gets in before you accept them: you see their name first. It can be changed at any time.", LabelStyle::Small);
        ask_first = btn(ask_page, "Streamer Mode On", [](int) { streamer = 1; show_page(9); open_room(true, ""); }, 0, ButtonStyle::Primary);
        btn(ask_page, "Streamer Mode Off", [](int) { streamer = 0; show_page(9); open_room(true, ""); }, 0, ButtonStyle::Secondary);
        btn(ask_page, "Back", [](int) { show_page(9); }, 0);

        room_page = page(root);
        room_page->set_display(Display::None);
        Element* top = flex(room_page, FlexDirection::Row, 14, NavigationType::Horizontal);
        top->set_align_items(AlignItems::Center);
        room_code = title_ctx.create_element<Label>(top, "", LabelStyle::Normal);
        copy_button = btn(top, "Copy Code", [](int) { SDL_SetClipboardText(code.c_str()); copy_button->set_text(words_of("Copied!")); }, 0, ButtonStyle::Secondary);
        show_button = btn(top, "Show Code", [](int) { code_shown = !code_shown; redraw(); }, 0);
        room_delay = title_ctx.create_element<Label>(root, "", LabelStyle::Normal); // (at the top in the middle, under the frame rate's line)
        room_delay->set_position(Position::Absolute);
        room_delay->set_top(50, Unit::Dp);
        room_delay->set_left(0);
        room_delay->set_right(0);
        room_delay->set_text_align(TextAlign::Center);
        room_delay->set_display(Display::None);
        delay_said.clear();
        for (int s = 1; s < netplay::MAX_SEATS; s++) {
            Element* row = waiting[s].row = flex(room_page, FlexDirection::Row, 12, NavigationType::Horizontal);
            row->set_align_items(AlignItems::Center);
            row->set_display(Display::None);
            waiting[s].text = title_ctx.create_element<Label>(row, "", LabelStyle::Small);
            waiting[s].accept = btn(row, "Accept", [](int n) { if (lobby) lobby->let_in(n); redraw(); }, s, ButtonStyle::Success);
            btn(row, "Decline", [](int n) { if (lobby) lobby->remove(n); redraw(); }, s, ButtonStyle::Danger);
        }
        Element* row = flex(room_page, FlexDirection::Row, 20, NavigationType::Horizontal);
        for (int p = 0; p < 4; p++) {
            Card& c = cards[p];
            Element* card = c.card = flex(row, FlexDirection::Column, 8, NavigationType::Vertical);
            card->set_align_items(AlignItems::Center);
            card->set_width(400, Unit::Dp);
            card->set_padding(12, Unit::Dp);
            card->set_class("mpu-card");
            card->set_class("mpu-p" + std::to_string(p + 1));
            c.head = title_ctx.create_element<Label>(card, "", LabelStyle::Small);
            c.who = title_ctx.create_element<Label>(card, "", LabelStyle::Normal);
            c.state = title_ctx.create_element<Label>(card, "", LabelStyle::Small);
            c.state->set_min_height(21, Unit::Dp); // (a computer's has no words: the four stay level)
            c.chr = face_button(title_ctx, card, p, c.face);
            c.chr->add_pressed_callback([p]() { edit_title([p]() { choose_character(p); }); });
            c.had = flex(card, FlexDirection::Row, 6, NavigationType::None);
            c.had->set_align_items(AlignItems::Center);
            c.had->set_class("mpu-had");
            c.had_place = title_ctx.create_element<Label>(c.had, "", LabelStyle::Small);
            c.had_place->set_width(58, Unit::Dp);
            const auto count = [&c](const char* picture, float w, float h) {
                Image* i = title_ctx.create_element<Image>(c.had, picture);
                i->set_width(w, Unit::Dp);
                i->set_height(h, Unit::Dp);
                return title_ctx.create_element<Label>(c.had, "", LabelStyle::Small);
            };
            c.had_stars = count("?/mpu_star", 36, 36);
            c.had_stars->set_width(44, Unit::Dp);
            c.had_coins = count("?/mpu_coin", 27, 31);
            c.had_coins->set_width(56, Unit::Dp);
            c.costume = btn(card, "", [](int n) {
                if (!dressed(chrs[n].load())) return;
                pick_costume(cards[n].costume, n, costumes[n].load(), [n](int next) {
                    if (host()) costume_of(n) = std::max(0, free_costume(n, chr_of(n).load() & 7, next));
                    else if (const int k = my_pad(n); k >= 0) send_wish(k, chrs[n].load() & 7, next);
                }, [n](int k) { return free_costume(n, chrs_now(n), k) == k; });
            }, p);
            c.level = btn(card, "", [](int n) { pick_level(cards[n].level, n); }, p);
            c.seat = btn(card, "", seat_pressed, p);
            c.shown = btn(card, "Show Name", [](int n) {
                int s = -1, k = 0;
                const netplay::LobbyPlayer* who = who_at(n, s, k) ? player(s) : nullptr;
                if (lobby && who != nullptr) lobby->show_name(s, who->hidden);
                redraw();
            }, p);
            c.kick = btn(card, "Kick", [](int n) {
                int s = -1, k = 0;
                if (lobby && who_at(n, s, k) && s > 0) lobby->remove(s);
                redraw();
            }, p, ButtonStyle::Danger);
            c.moves = flex(card, FlexDirection::Row, 8, NavigationType::Horizontal);
            c.left = btn(c.moves, "<", [](int n) { swap_places(n, n - 1); }, p, ButtonStyle::Secondary);
            c.right = btn(c.moves, ">", [](int n) { swap_places(n, n + 1); }, p, ButtonStyle::Secondary);
            c.moves->set_class("mpu-low"); // (at the bottom of the card, level on all four)
        }
        mode_row = flex(room_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        mode_buttons[0] = btn(mode_row, "Party Mode", to_mode, 0, ButtonStyle::Secondary);
        mode_buttons[1] = btn(mode_row, "Minigames", to_mode, -1, ButtonStyle::Secondary);
        mode_buttons[2] = btn(mode_row, "Duel Mode", to_mode, 3, ButtonStyle::Secondary);
        duel_row = flex(room_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        duel_button = btn(duel_row, "", [](int) {
            Choices all;
            for (int i = 0; i < 6; i++) all.push_back({ i, kDuelMaps[i] });
            pick_one(duel_button, "DUEL BOARD", all, duel_map.load(), [](int m) { duel_map = m; redraw(); });
        }, 0, ButtonStyle::Secondary);
        duel_button->set_min_width(532, Unit::Dp);
        mini_row = flex(room_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        mini_buttons[0] = btn(mini_row, "Free Play", to_mode, 1, ButtonStyle::Secondary);
        mini_buttons[1] = btn(mini_row, "Tournament", to_mode, 2, ButtonStyle::Secondary);
        mini_buttons[2] = btn(mini_row, "Play All", to_mode, 4, ButtonStyle::Secondary);
        for (Button* b : { mode_buttons[0], mode_buttons[1], mode_buttons[2], mini_buttons[0], mini_buttons[1], mini_buttons[2] }) b->set_min_width(260, Unit::Dp);
    }
    void open_options();
    void open_games();
    void look() { // a guest: the host's Board Changes
        std::vector<int32_t> v;
        if (host() || !unpacked(view.info, v)) return;
        looked = v;
        looking = true;
        refresh_changes();
        show_page(15);
    }
    // Under the party's options (the party page, which the room shows as its own): what the others read, and the buttons.
    void build_end(Element* root) {
        room_end = page(root);
        room_end->set_display(Display::None);
        room_end->set_margin_top(12, Unit::Dp);
        room_sum = title_ctx.create_element<Label>(room_end, "", LabelStyle::Normal);
        room_line = title_ctx.create_element<Label>(room_end, "", LabelStyle::Normal);
        Element* last = flex(room_end, FlexDirection::Row, 12, NavigationType::Horizontal);
        start = btn(last, "Start", [](int) { if (lobby) lobby->start(); redraw(); }, 0, ButtonStyle::Primary);
        ready = btn(last, "Ready", [](int) {
            bool now = false;
            for (const auto& p : view.players) if (p.you) now = p.ready;
            if (lobby) lobby->set_ready(!now);
            redraw();
        }, 0, ButtonStyle::Primary);
        look_button = btn(last, "Board Changes", [](int) { look(); }, 0, ButtonStyle::Secondary);
        games_button = btn(last, "Custom Minigames", [](int) { open_games(); }, 0, ButtonStyle::Secondary);
        options_button = btn(last, "Game Options", [](int) { open_options(); }, 0, ButtonStyle::Secondary);
        load_button = btn(last, "Load Game", [](int) {
            if (load >= 0) { load = -1; redraw(); return; }
            build_load_list();
            show_page(7);
        }, 0, ButtonStyle::Secondary);
        streamer_button = btn(last, "", [](int) {
            streamer = streamer == 1 ? 0 : 1;
            if (lobby) lobby->set_streamer(streamer == 1);
            redraw();
        }, 0);
        leave = btn(last, "Leave Room", [](int) { leave_room(); }, 0);
        say("");
    }
    void looked_enough() {
        looking = false;
        refresh_changes();
        show_page(8);
        title_ctx.set_autofocus_element(look_button);
        look_button->focus();
    }
    // The party's Game Options: the host's own, which a guest looks at.
    void open_options() {
        if (!host()) {
            std::vector<int32_t> v;
            if (!unpacked(view.info, v)) return;
            looked = v;
            looking = true;
        }
        refresh_game_options();
        show_page(6);
    }
    // The Custom list of minigames, straight from the room: the host's to change, a guest's to look at.
    void open_games() {
        if (!host()) {
            std::vector<int32_t> v;
            if (!unpacked(view.info, v)) return;
            looked = v;
            looking = true;
        }
        custom::from_room = true;
        custom::open();
    }
    void games_left() {
        looking = false;
        refresh_changes();
        show_page(8);
        title_ctx.set_autofocus_element(games_button);
        games_button->focus();
    }
    void options_left() {
        show_page(8);
        title_ctx.set_autofocus_element(options_button);
        options_button->focus();
    }
    // Which page shows (show_page).
    Button* shown(int which) {
        home_page->set_display(which == 9 ? Display::Flex : Display::None);
        ask_page->set_display(which == 10 ? Display::Flex : Display::None);
        showing = which == 8;
        if (looking && which != 6 && (which < 15 || which > 17)) { looking = false; refresh_changes(); refresh_game_options(); } // (the room closed meanwhile, say)
        room_page->set_display(showing ? Display::Flex : Display::None);
        room_delay->set_display(showing ? Display::Block : Display::None);
        room_end->set_display(showing ? Display::Flex : Display::None);
        if (which == 9) {
            home_streamer->set_text(words_of(streamer == 1 ? "Streamer Mode: On" : "Streamer Mode: Off"));
            for (int k = 0; k < 2; k++) code_box[k]->set_display(k == (streamer == 1) ? Display::Flex : Display::None);
        }
        if (which == 8) { refresh_party(); if (in_room() && copy_button) copy_button->set_text(words_of("Copy Code")); redraw(); }
        return which == 9 ? home_first : which == 10 ? ask_first : which == 8 ? (host() ? start : ready) : nullptr;
    }
    // Tests: MPU_LAB_ROOM=check: every choice of every option goes through a room's words as it does to the guests, and
    // has to come out the same there and be a party the match takes.
    void check_words() {
        int tried = 0, bad = 0; size_t most = 0;
        const auto one = [&](const std::string& what, const std::atomic<int>* p) {
            std::vector<int32_t> v = party(), got;
            v[kExtrasWord] = extras_word(true);
            const bool whole = unpacked(packed(v), got) && got == v, takes = mpu_online_sane(v);
            int there = 0;
            if (p != nullptr) { looked = v; looking = true; there = change_value(p); looking = false; }
            const bool same = p == nullptr || there == change_value(p);
            tried++; most = std::max(most, packed(v).size());
            if (whole && takes && same) return;
            bad++;
            fprintf(stderr, "[check] %s: %s%s%s\n", what.c_str(), whole ? "" : "lost on the way ", takes ? "" : "NOT TAKEN ", same ? "" : ("a guest sees " + std::to_string(there)).c_str());
        };
        const int board_was = party_board_index.load(), mode_was = party_mode.load();
        const int n = int(all_boards().size());
        for (int mode : { 0, 1, 2, 3, 4 }) {
            party_mode = mode;
            for (int b = 0; b < (mode == 0 ? n : 1); b++) {
                party_board_index = b;
                const std::string where = "mode " + std::to_string(mode) + " board " + std::to_string(all_boards()[b].choice) + " ";
                for (size_t c = 0; c < changes.size(); c++) {
                    const int was = changes[c]->value->load();
                    // (spaces that only another game's boards get have no word of their own there)
                    const std::atomic<int>* p = changes[c]->value;
                    const int game = game_picked();
                    const bool other = p == &party_guys ? game != 0 : p == &party_guys2 ? game == 0 : p == &party_new_mushrooms || p == &party_new_minis ? game == 2 : (p == &party_new_mushrooms3 || p == &party_new_minis3) && game != 2;
                    for (const auto& o : changes[c]->all) { *changes[c]->value = o.first; one(where + "option " + std::to_string(c) + " " + o.second, other ? nullptr : p); }
                    *changes[c]->value = was;
                }
                for (int i = 0; i < 5; i++) { const int was = game_opts[i]; for (int k = 0; k < 3; k++) { if (k == 2 && i != 2 && i != 3 && i != 4) continue; game_opts[i] = k; one(where + "game option " + std::to_string(i) + " " + std::to_string(k), nullptr); } game_opts[i] = was; }
                for (int f = 0; f < 2; f++) for (int m = 0; m < 3; m++) { const int a = walk_fastest, d = map_speed; walk_fastest = f; map_speed = m; one(where + "speeds", nullptr); walk_fastest = a; map_speed = d; }
                { const int was = party_turns; for (int t : kTurns) { party_turns = t; one(where + "turns " + std::to_string(t), nullptr); } party_turns = was; }
                for (int k = 0; k < 6; k++) { const int was = duel_map; duel_map = k; one(where + "duel map", nullptr); duel_map = was; }
                for (int k = 0; k < 8 * 6; k++) { const int a = party_players[1], d = party_costumes[1]; party_players[1] = k % 8; party_costumes[1] = k / 8; one(where + "character " + std::to_string(k % 8) + " costume " + std::to_string(k / 8), nullptr); party_players[1] = a; party_costumes[1] = d; }
                { const int was = bonus_helper, m = map_speed; bonus_helper = 1; for (int k = 0; k < 3; k++) { map_speed = k; one(where + "bonus helper", nullptr); } bonus_helper = was; map_speed = m; }
                { const bool was = skip_rules; skip_rules = !was; one(where + "skip", nullptr); skip_rules = was; }
                { const bool was = party_stars_open; const int s = party_stars[0]; party_stars_open = true; for (int k = 0; k < 10; k++) { party_stars[0] = k; one(where + "handicap", nullptr); } party_stars_open = was; party_stars[0] = s; }
                { const int was = party_bonus_off; party_bonus_off = !was; one(where + "bonus stars", nullptr); party_bonus_off = was; }
            }
        }
        party_mode = mode_was;
        party_board_index = board_was;
        fprintf(stderr, "[check] %d tried, %d wrong, the longest %zu of %zu\n", tried, bad, most, netplay::MAX_INFO);
    }
    // Tests: MPU_LAB_ROOM=host|join, the code by way of MPU_LAB_ROOM_FILE; the guest picks MPU_LAB_ROOM_CHR and is ready;
    // the host starts MPU_LAB_ROOM_GO matches (0: the room stays as it is), with MPU_LAB_ROOM_LOAD the newest saved party.
    void lab() {
        static const char* const role = std::getenv("MPU_LAB_ROOM");
        if (role == nullptr || going) return;
        if (std::strcmp(role, "check") == 0) {
            static bool done = false;
            if (!done && !changes.empty()) { done = true; check_words(); }
            return;
        }
        static const char* const file = std::getenv("MPU_LAB_ROOM_FILE");
        static int go = std::getenv("MPU_LAB_ROOM_GO") ? std::atoi(std::getenv("MPU_LAB_ROOM_GO")) : 0;
        static const bool streams = std::getenv("MPU_LAB_ROOM_STREAM") != nullptr;
        static bool asked = false, picked = false, written = false;
        static int64_t good = 0;
        const int64_t now = netplay::now_ms();
        const bool as_host = std::strcmp(role, "host") == 0;
        if (!asked) {
            std::string with;
            if (!as_host) {
                std::ifstream f(file);
                if (!(f >> with)) return;
            }
            asked = true;
            if (as_host && std::getenv("MPU_LAB_TOUR")) lab_party(0);
            streamer = as_host && streams;
            name = as_host ? "Hosty" : "Guest-1";
            edit_title([&]() {
                name_in->set_text(name);
                show_page(9);
                code = with;
                open_room(as_host, with);
            });
            return;
        }
        if (!lobby) { good = 0; picked = false; return; }
        // MPU_LAB_ROOM_LEAVE=<seconds>: leaves the room again (its socket is to be closed then).
        static const int leaves = std::getenv("MPU_LAB_ROOM_LEAVE") ? std::atoi(std::getenv("MPU_LAB_ROOM_LEAVE")) : 0;
        static int64_t in_since = now;
        if (leaves > 0 && now - in_since > leaves * 1000) {
            fprintf(stderr, "[ultimate-online] test: leaving the room\n");
            edit_title([]() { leave_room(); });
            return;
        }
        if (as_host) {
            if (!written && !code.empty()) { std::ofstream(file) << code; written = true; fprintf(stderr, "[ultimate-online] test: room %s\n", code.c_str()); }
            for (const auto& p : view.players) if (p.asking && now - drawn_at < 50 && good++ > 60) lobby->let_in(p.seat);
            if (std::getenv("MPU_LAB_ROOM_LOAD") && load < 0) { saved = saves_found(); take_load(0); }
            // MPU_LAB_ROOM_SHARE=<seat>,<seat>: a second player at that computer in places 3 and 4 (-1: none).
            static bool shared = false;
            int a = -1, b = -1;
            if (const char* e = std::getenv("MPU_LAB_ROOM_SHARE"); e && !shared && player(1) != nullptr && std::sscanf(e, "%d,%d", &a, &b) == 2) {
                shared = true;
                if (a >= 0) add_player(2, a);
                if (b == 0) add_player(3, b); // (1: the guest asks for it)
                if (std::getenv("MPU_LAB_ROOM_ASK")) seat_pressed(2); // (the chooser)
            }
            static bool duel = std::getenv("MPU_LAB_ROOM_DUEL") != nullptr; // tests: Duel Mode, once everybody is there
            if (duel && now - in_since > 14000) { duel = false; edit_title([]() { to_mode(3); }); }
            static int64_t since = 0;
            if (!view.can_start) since = 0;
            else if (since == 0) since = now;
            else if (now - since > 4000 && go > 0) { go--; since = 0; lobby->start(); }
        } else if (!picked && my_port() >= 0) {
            picked = true;
            const char* e = std::getenv("MPU_LAB_ROOM_CHR");
            send_wish(0, e ? std::atoi(e) & 7 : 6, 0);
            int a = -1, b = -1;
            if (const char* share = std::getenv("MPU_LAB_ROOM_SHARE"); share && std::sscanf(share, "%d,%d", &a, &b) == 2 && b == 1) seat_pressed(3);
            lobby->set_ready(true);
        }
        // MPU_LAB_ROOM_LOOK=<page>: the guest looks at the Board Changes (15), the minigames (16), the items (17).
        static const int look_at = std::getenv("MPU_LAB_ROOM_LOOK") ? std::atoi(std::getenv("MPU_LAB_ROOM_LOOK")) : 0;
        static bool has_looked = false;
        if (!as_host && look_at && picked && !has_looked && !view.info.empty()) {
            has_looked = true;
            edit_title([]() { look(); if (look_at == 16) custom::open(); if (look_at == 17) itempool::open(); });
        }
        static bool second = false; // (and Daisy for the one beside them)
        if (!as_host && !second && my_pad(3) > 0) { second = true; send_wish(my_pad(3), 7, 0); }
    }

    // The title is up again after a match (`why` it ended, "" played to its end): back into a room with the same people.
    void match_over(const std::string& line) {
        if (!going) return;
        going = false;
        words.clear();
        save.clear();
        back_at = netplay::now_ms() + (back_host ? 0 : 1500);
        if (line.find("removed you") != std::string::npos) back_code.clear(); // (no way back into this room)
        for (uint32_t ip : mpu_online_taken_out()) removed.push_back(ip);
        say(line);
        fprintf(stderr, "[ultimate-online] back to the room (%s)\n", line.c_str());
    }
}
