// The frames shown a second, and in a match rollback's delay, at the top of the picture in the middle (part of
// ultimate_ui.cpp): the title's "Show FPS and Delay" box. It takes no input, and nothing of it is in the game's memory.
namespace stats_line {
    std::atomic<int> on{ 0 }; // the box is ticked (ultimate_menu.txt)
    ContextId ctx = ContextId::null();
    Label* label = nullptr;
    Element* tick = nullptr;
    class Counter : public Element {
    public:
        Counter(ResourceId rid, Element* parent) : Element(rid, parent, Events(EventType::Update)) {}
    protected:
        std::chrono::steady_clock::time_point from = std::chrono::steady_clock::now();
        uint32_t had = mpu_pictures_shown.load();
        uint32_t gaps[8] = {}; // the longest wait for a picture in each of the last half seconds: "low", so that a short hitch can be read
        int at = 0;
        void process_event(const Event& e) override {
            if (e.type != EventType::Update) return;
            const auto now = std::chrono::steady_clock::now();
            const double s = std::chrono::duration<double>(now - from).count();
            if (s >= 0.5) {
                const uint32_t n = mpu_pictures_shown.load(), delay = mp_netplay::rollback_delay();
                gaps[at++ & 7] = mpu_picture_gap.exchange(0);
                const uint32_t gap = std::max(1u, *std::max_element(gaps, gaps + 8));
                const int fps = int((n - had) / s + 0.5), low = std::min(fps, int(1000000.0 / gap + 0.5));
                std::string t = std::to_string(fps) + " FPS";
                if (debug_on.load()) t += " (low " + std::to_string(low) + ")"; // (for tests: goes with the release)
                if (delay > 0) t += "  |  Rollback Delay " + std::to_string(delay);
                label->set_text(t);
                from = now;
                had = n;
            }
            queue_update();
        }
        std::string_view get_type_name() override { return "MpuCounter"; }
    };
    void build() {
        load_menu_art(); // (the menus' letters)
        ContextId prev = try_close_current_context();
        ctx = create_context();
        ctx.open();
        ctx.set_captures_input(false);
        ctx.set_captures_mouse(false);
        Element* box = ctx.create_element<Element>(ctx.get_root_element());
        box->set_position(Position::Absolute);
        box->set_top(6, Unit::Dp);
        box->set_left(50, Unit::Percent);
        box->set_translate_2D(-50, 0, Unit::Percent);
        box->set_padding(4, Unit::Dp);
        box->set_padding_left(14, Unit::Dp);
        box->set_padding_right(14, Unit::Dp);
        box->set_border_radius(8, Unit::Dp);
        box->set_background_color(Color{ 0, 0, 0, 130 });
        box->set_pointer_events(PointerEvents::None);
        label = ctx.create_element<Label>(box, "FPS", LabelStyle::Small);
        label->set_font_size(26, Unit::Dp);
        label->set_font_family("Lilita One");
        label->set_line_height(30, Unit::Dp);
        ctx.create_element<Counter>(box)->queue_update();
        ctx.close();
        if (prev != ContextId::null()) prev.open();
    }
    // As the box says; over the menu opened last.
    void follow() {
        if (on.load() && ctx == ContextId::null()) build();
        if (ctx == ContextId::null()) return;
        if (is_context_shown(ctx)) hide_context(ctx);
        if (on.load()) show_context(ctx, "");
    }
    void refresh_tick() { tick->set_background_color(on.load() ? Color{ 255, 206, 60, 255 } : Color{ 0, 0, 0, 90 }); }
}
