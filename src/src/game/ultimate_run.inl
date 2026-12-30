// Play All Minigames' speedrun (part of ultimate_ui.cpp): the time in the corner while it is on, and at its end the time,
// this PC's best and the place among the best ten. patches/ultimate_tour.h plays the minigames (mode 5) and says when the
// first begins and the last is over; the time is this program's own clock, so nothing of it is in the game's memory.
// It goes only while a minigame is there to be played (frame): not while one is loaded, on its page of rules, between two
// or after one lost, so a slow PC's time is as fair as a fast one's.
// The best times are kept in ultimate_menu.txt, a list for each choice of games.
namespace tour { int list_count(int g, int n, int lv); extern std::atomic<int> level; extern std::atomic<bool> testing; }
namespace run {
    struct Time { int games, count, ms, date, chr; }; // (games: a bit each; count: how many minigames there were)
    constexpr size_t kKept = 10;
    std::vector<Time> best;
    std::atomic<bool> going{ false };
    std::atomic<int64_t> played{ 0 }; // the time so far, in microseconds
    std::atomic<int> at{ 0 }, of{ 0 }; // the minigame it is at
    std::atomic<int> which{ -1 };      // (of the list)
    std::atomic<int64_t> goal_from{ 0 }; // since when its goal is shown (ms), at the top for 3.5 seconds
    constexpr int64_t kGoalMs = 3500;
    int64_t ms_now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    constexpr int kPuzzlePoints[3] = { 80, 100, 120 }; // Mario's Puzzle Party Pro: Easy, Normal, Hard
    int level = 2; // (its computers: tour::kLevels)
    std::string goal() {
        const int k = which;
        if (k < 0) return "";
        const auto& m = mpu_data::sMpuMinigames[k];
        if (m.game == 3 && m.id == 65) return "Goal: Beat the Millennium Star";
        if (m.game == 3 && m.id == 72) return "Goal: Score " + std::to_string(kPuzzlePoints[std::clamp(level, 0, 2)]) + " points in 60 seconds";
        if (m.game == 2 && m.id == 57) return "Goal: Finish in under " + std::to_string(int(mpu_data::sMpuDrivers[std::clamp(level, 0, 2)][1])) + " seconds";
        if (m.game == 3 && m.id == 71) return "Goal: Reach the finish in under " + std::to_string(int(mpu_data::sMpuDinghies[std::clamp(level, 0, 2)][1])) + " seconds";
        const mpu_data::MpuGoal* g = mpu_data::mpu_goal(m.game, m.id);
        return std::string("Goal: ") + (g ? g->text : m.type == 8 ? "Clear the minigame" : "Win the minigame");
    }
    int last = 0, place = -1, before = 0; // the run just over: its time, its place in its list, the best there was (0 none)
    Time mine{};

    std::string clock(int ms, bool fine) {
        char s[32];
        const int h = ms / 3600000, m = ms / 60000 % 60, sec = ms / 1000 % 60;
        if (h) snprintf(s, sizeof(s), "%d:%02d:%02d", h, m, sec);
        else snprintf(s, sizeof(s), "%d:%02d", m, sec);
        std::string t = s;
        if (fine) { snprintf(s, sizeof(s), ".%02d", ms / 10 % 100); t += s; }
        return t;
    }
    std::vector<Time> list(int games, int count) { // (of the same minigames only)
        std::vector<Time> l;
        for (const Time& t : best) if (t.games == games && t.count == count) l.push_back(t);
        return l;
    }
    std::string nth(int n) { return std::to_string(n) + (n % 10 == 1 && n % 100 != 11 ? "st" : n % 10 == 2 && n % 100 != 12 ? "nd" : n % 10 == 3 && n % 100 != 13 ? "rd" : "th"); }
    std::string day(int d) {
        static const char* const months[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
        return std::to_string(d % 100) + " " + months[std::clamp(d / 100 % 100, 1, 12) - 1] + " " + std::to_string(d / 10000);
    }
    std::string kept() {
        std::string s;
        for (const Time& t : best) s += "speedrun " + std::to_string(t.games) + " " + std::to_string(t.count) + " " + std::to_string(t.ms) + " " + std::to_string(t.date) + " " + std::to_string(t.chr) + "\n";
        return s;
    }
    void add(const Time& t) { // in its place; past ten of a list the slowest goes
        size_t k = 0;
        while (k < best.size() && best[k].ms <= t.ms) k++;
        best.insert(best.begin() + k, t);
        std::vector<Time> l = list(t.games, t.count);
        if (l.size() > kKept) {
            const int slow = l.back().ms;
            for (size_t i = best.size(); i-- > 0;) if (best[i].games == t.games && best[i].count == t.count && best[i].ms == slow) { best.erase(best.begin() + i); break; }
        }
    }
    void read(const std::vector<int>& v) {
        if (v.size() == 5 && v[0] > 0 && v[0] < 8 && v[1] > 0 && v[2] > 0 && best.size() < 200) add({ v[0], v[1], v[2], v[3], v[4] & 7 });
    }

    // --- the time in the corner ---
    ContextId ctx = ContextId::null();
    Label *label = nullptr, *count = nullptr, *goal_text = nullptr;
    Element* goal_box = nullptr;
    int now() { return int(played / 1000); }
    // Each game frame (patches/frame_facts.c), on the game's thread. A minigame's clock starts as its picture first comes in
    // (a scene is loaded by then), and a frame counts for a tenth of a second at the most: what a PC stops for is no time.
    void frame(uint8_t* rdram) {
        static std::chrono::steady_clock::time_point last;
        static int32_t scene = -1;
        static int frames = 0;
        static bool open = false;
        const auto t = std::chrono::steady_clock::now();
        const int64_t step = std::min<int64_t>(std::chrono::duration_cast<std::chrono::microseconds>(t - last).count(), 100000);
        last = t;
        if (!going) { scene = -1; return; }
        const int32_t ov = MEM_W(0, (gpr)(int32_t)0x800CE200); // omovl
        const int theirs = mpu_vm_program(), s = theirs & 0xFF;
        const bool rules = theirs >> 8 == 1 ? s == 0x6F : s == 0x5F || s == 0x60;
        const int32_t here = ov >= 0x01 && ov <= 0x46 ? ov : ov == 0x48 && mpu_vm_minigame_played() && !rules ? 0x10000 | theirs : -1;
        if (here != scene) {
            if (open || here >= 0) fprintf(stderr, "[ultimate-ui] speedrun: scene %X, the clock at %d ms\n", here, now());
            scene = here;
            frames = 0;
            open = false;
        }
        if (here < 0) return;
        if (!open && (MEM_BU(0, (gpr)(int32_t)0x800CC0BA) == 1 || ++frames > 120)) { // (the fade: 1 in, 2 out)
            open = true;
            goal_from = ms_now();
            return;
        }
        if (open) played += step;
    }
    class Hand : public Element {
    public:
        Hand(ResourceId rid, Element* parent) : Element(rid, parent, Events(EventType::Update)) {}
    protected:
        void process_event(const Event& e) override {
            if (e.type != EventType::Update) return;
            if (going) {
                label->set_text(clock(now(), true));
                count->set_text(std::to_string(at.load()) + "/" + std::to_string(of.load()));
            }
            const bool tell = going && ms_now() - goal_from < kGoalMs;
            if (tell) goal_text->set_text(goal());
            goal_box->set_display(tell ? Display::Flex : Display::None);
            queue_update();
        }
        std::string_view get_type_name() override { return "MpuRunClock"; }
    };
    void build() {
        load_menu_art();
        ContextId prev = try_close_current_context();
        ctx = create_context();
        ctx.open();
        ctx.set_captures_input(false);
        ctx.set_captures_mouse(false);
        Element* box = ctx.create_element<Element>(ctx.get_root_element());
        box->set_position(Position::Absolute);
        box->set_top(6, Unit::Dp);
        box->set_right(8, Unit::Dp);
        box->set_display(Display::Flex);
        box->set_flex_direction(FlexDirection::Row);
        box->set_align_items(AlignItems::Center);
        box->set_gap(22, Unit::Dp);
        box->set_padding(4, Unit::Dp);
        box->set_padding_left(14, Unit::Dp);
        box->set_padding_right(14, Unit::Dp);
        box->set_border_radius(8, Unit::Dp);
        box->set_background_color(Color{ 0, 0, 0, 130 });
        box->set_pointer_events(PointerEvents::None);
        count = ctx.create_element<Label>(box, " ", LabelStyle::Small);
        label = ctx.create_element<Label>(box, "0:00.00", LabelStyle::Small);
        for (Label* l : { count, label }) {
            l->set_font_family("Lilita One");
            l->set_font_size(32, Unit::Dp);
            l->set_line_height(36, Unit::Dp);
        }
        label->set_min_width(150, Unit::Dp); // (its box keeps its width as the digits change)
        label->set_text_align(TextAlign::Right);
        // The goal: in the middle at the top, over a strip as wide as the window that takes no presses.
        goal_box = ctx.create_element<Element>(ctx.get_root_element());
        goal_box->set_position(Position::Absolute);
        goal_box->set_top(70, Unit::Dp);
        goal_box->set_left(0);
        goal_box->set_right(0);
        goal_box->set_display(Display::None);
        goal_box->set_flex_direction(FlexDirection::Row);
        goal_box->set_justify_content(JustifyContent::Center);
        goal_box->set_pointer_events(PointerEvents::None);
        Element* plate = ctx.create_element<Element>(goal_box);
        plate->set_padding(8, Unit::Dp);
        plate->set_padding_left(22, Unit::Dp);
        plate->set_padding_right(22, Unit::Dp);
        plate->set_border_radius(12, Unit::Dp);
        plate->set_background_color(Color{ 0, 0, 0, 150 });
        goal_text = ctx.create_element<Label>(plate, " ", LabelStyle::Normal);
        goal_text->set_font_family("Lilita One");
        goal_text->set_font_size(38, Unit::Dp);
        goal_text->set_line_height(43, Unit::Dp);
        ctx.create_element<Hand>(box)->queue_update();
        ctx.close();
        if (prev != ContextId::null()) prev.open();
    }
    void show_clock(bool on) {
        if (on && ctx == ContextId::null()) build();
        if (ctx == ContextId::null() || on == is_context_shown(ctx)) return;
        if (on) show_context(ctx, "");
        else hide_context(ctx);
    }

    // What the game says (tour_show's words), each time they change: 1 the minigames begin or go on, 4 it is over, 0 it was left.
    void follow(int state, int round, int rounds, int games, int chr, int tries, int index) {
        which = index;
        goal_from = 0; // (till its picture is there)
        static int tried = 0;
        if (state == 0) {
            going = false;
            show_clock(false);
            return;
        }
        at = round;
        of = rounds;
        if (state == 4) {
            if (!going) return;
            last = std::max(1, now());
            going = false;
            board::gone = false;
            show_clock(false);
            const std::vector<Time> was = list(games, tour::list_count(games, rounds, level));
            before = was.empty() ? 0 : was.front().ms;
            const std::time_t t = std::time(nullptr);
            std::tm d{};
#ifdef _WIN32
            localtime_s(&d, &t);
#else
            localtime_r(&t, &d);
#endif
            mine = { games, tour::list_count(games, rounds, level), last, (d.tm_year + 1900) * 10000 + (d.tm_mon + 1) * 100 + d.tm_mday, chr & 7 };
            place = 1;
            for (const Time& o : was) place += o.ms <= last;
            if (!tour::testing) add(mine);
            fprintf(stderr, "[ultimate-ui] speedrun: %d minigames in %d ms, place %d, best before %d, level %d, list %d\n", rounds, last, place, before, level, mine.count);
            return;
        }
        if (!going || tries != tried) { // (begun, or begun again)
            tried = tries;
            level = tour::level;
            played = 0;
            going = true;
        }
        show_clock(true);
    }
}
