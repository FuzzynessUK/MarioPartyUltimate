// At the top of the picture in the middle, one under the other (part of ultimate_ui.cpp): the frames shown a second and, in a
// match, rollback's delay (the title's "Show FPS and Delay" box); on a board the turn (Game Options' Turn Counter), at the very
// top if the first is off. It takes no input, and nothing of it is in the game's memory.
namespace stats_line {
    std::atomic<int> on{ 0 };                                            // the box is ticked (ultimate_menu.txt)
    std::atomic<int>& turns_on = [] () -> std::atomic<int>& { // the turn counter, too (Game Options' option; tests: MPU_LAB_TURNCOUNT)
        std::atomic<int>& kept = mpu_opts::ref(mpu_opts::TURN_COUNTER);
        if (std::getenv("MPU_LAB_TURNCOUNT") != nullptr) kept = 1;
        return kept;
    }();
    std::atomic<int> turn{ 0 };                                          // the board's turn << 8 | of how many; 0 no board
    ContextId ctx = ContextId::null();
    Label *label = nullptr, *turn_label = nullptr;
    Element *box = nullptr, *turn_box = nullptr;
    Element* tick = nullptr;
    bool begun = false; // a player's turn has on this board (its opening is over): the game's own routine of a turn is run (MBMain,
                        // us.toml). The mode alone said it only at the first dice, long after, and again after each minigame
    // Each game frame (patches/frame_facts.c), on the game's thread.
    void frame(uint8_t* rdram) {
        const int32_t ov = MEM_W(0, (gpr)(int32_t)0x800CE200);   // omovl
        const int32_t mode = MEM_W(0, (gpr)(int32_t)0x800D1240); // mbGameMode: 0 before the first turn
        const bool duel = ov >= 0x5B && ov <= 0x60;
        const bool here = ov >= 0x47 && ov <= 0x4D;
        if (!here) begun = false;
        else if (mode >= 1 && mode <= 0x13) begun = true;
        static const bool say = std::getenv("MPU_LAB_TURNCOUNT") != nullptr; // tests: when it shows
        static int was = -1;
        const int is = ov << 8 | (mode & 0x7F) << 1 | (begun ? 1 : 0);
        if (say && is != was) fprintf(stderr, "[turns] %lld ms: scene %X mode %d begun %d\n", (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count() % 10000000, ov, mode, begun);
        was = is;
        const bool board = here && begun;
        const int now = (int8_t)MEM_B(0, (gpr)(int32_t)0x800CD05B), of = (int8_t)MEM_B(0, (gpr)(int32_t)0x800CD05A);
        turn = (duel || board) && !mpu_vm_minigame_played() && now > 0 ? now << 8 | (of > 0 ? of : 0) : 0;
    }
    class Counter : public Element {
    public:
        Counter(ResourceId rid, Element* parent) : Element(rid, parent, Events(EventType::Update)) {}
    protected:
        std::chrono::steady_clock::time_point from = std::chrono::steady_clock::now();
        uint32_t had = mpu_pictures_shown.load();
        int told = -1, shown = -1;
        void process_event(const Event& e) override {
            if (e.type != EventType::Update) return;
            const auto now = std::chrono::steady_clock::now();
            const double s = std::chrono::duration<double>(now - from).count();
            const int t = turns_on.load() ? turn.load() : 0, what = (on.load() ? 1 : 0) | (t != 0 ? 2 : 0);
            if (what != shown) {
                shown = what;
                box->set_display(what & 1 ? Display::Flex : Display::None);
                turn_box->set_display(what & 2 ? Display::Flex : Display::None);
            }
            if (t != told && t != 0) turn_label->set_text("Turn " + std::to_string(t >> 8) + ((t & 0xFF) != 0 ? " / " + std::to_string(t & 0xFF) : std::string()));
            told = t;
            if (s >= 0.5) {
                const uint32_t n = mpu_pictures_shown.load(), delay = mp_netplay::rollback_delay();
                std::string text = std::to_string(int((n - had) / s + 0.5)) + " FPS";
                if (delay > 0) text += "  |  Rollback Delay " + std::to_string(delay);
                label->set_text(text);
                from = now;
                had = n;
            }
            queue_update();
        }
        std::string_view get_type_name() override { return "MpuCounter"; }
    };
    Element* line(Element* parent, const char* text, Label*& to) {
        Element* b = ctx.create_element<Element>(parent);
        b->set_display(Display::None);
        b->set_padding(4, Unit::Dp);
        b->set_padding_left(14, Unit::Dp);
        b->set_padding_right(14, Unit::Dp);
        b->set_border_radius(8, Unit::Dp);
        b->set_background_color(Color{ 0, 0, 0, 130 });
        b->set_pointer_events(PointerEvents::None);
        to = ctx.create_element<Label>(b, text, LabelStyle::Small);
        to->set_font_size(26, Unit::Dp);
        to->set_font_family("Lilita One");
        to->set_line_height(30, Unit::Dp);
        return b;
    }
    void build() {
        load_menu_art(); // (the menus' letters)
        ContextId prev = try_close_current_context();
        ctx = create_context();
        ctx.open();
        ctx.set_captures_input(false);
        ctx.set_captures_mouse(false);
        Element* all = ctx.create_element<Element>(ctx.get_root_element());
        all->set_position(Position::Absolute);
        all->set_top(6, Unit::Dp);
        all->set_left(50, Unit::Percent);
        all->set_translate_2D(-50, 0, Unit::Percent);
        all->set_display(Display::Flex);
        all->set_flex_direction(FlexDirection::Column);
        all->set_align_items(AlignItems::Center);
        all->set_gap(4, Unit::Dp);
        all->set_pointer_events(PointerEvents::None);
        box = line(all, "FPS", label);
        turn_box = line(all, "1", turn_label);
        turn_label->set_width(180, Unit::Dp); // (its box keeps its size as the number grows)
        turn_label->set_text_align(TextAlign::Center);
        ctx.create_element<Counter>(all)->queue_update();
        ctx.close();
        if (prev != ContextId::null()) prev.open();
    }
    // As the options say; over the menu opened last.
    void follow() {
        const bool any = on.load() || turns_on.load();
        if (any && ctx == ContextId::null()) build();
        if (ctx == ContextId::null()) return;
        if (is_context_shown(ctx)) hide_context(ctx);
        if (any) show_context(ctx, "");
    }
    void refresh_tick() { tick->set_background_color(on.load() ? Color{ 255, 206, 60, 255 } : Color{ 0, 0, 0, 90 }); }
}
