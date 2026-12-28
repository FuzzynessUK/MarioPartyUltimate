// The escape menu's Players page, there while this copy hosts a match: the four places at the table and whose controller
// plays each (two people change places: they take each other's character, coins and stars over), and a guest sent away.
namespace places {
    void settings_ask(const std::string& head, const std::string& text, const std::string& yes, std::function<void()> act);
    const std::string kTab = "players";
    Label *row_name[4] = {};
    Button *up[4] = {}, *down[4] = {}, *out[4] = {};
    std::string person(int place) {
        const auto& t = mpu_online_given();
        std::string n = t.size() == kOnlineWords ? tour::name_in(t, mpu_online_port(place)) : std::string();
        if (mpu_online_computer(place)) return n.empty() ? "Computer" : n + " (left: the computer plays)";
        return n.empty() ? "Player " + std::to_string(mpu_online_port(place) + 1) : n;
    }
    class Live : public Element {
    public:
        Live(ResourceId rid, Element* parent) : Element(rid, parent, Events(EventType::Update)) {}
    protected:
        void process_event(const Event& e) override {
            if (e.type != EventType::Update) return;
            const auto& t = mpu_online_given();
            const bool on = mpu_online_host() && t.size() == kOnlineWords;
            for (int p = 0; p < 4; p++) {
                row_name[p]->set_text(on ? std::string("P") + std::to_string(p + 1) + "   " + kChrNames[t[2 + p] & 7] + ":  " + person(p) : "");
                up[p]->set_enabled(on && p > 0);
                down[p]->set_enabled(on && p < 3);
                out[p]->set_enabled(on && !mpu_online_computer(p) && mpu_online_port(p) != 0);
            }
            queue_update();
        }
        std::string_view get_type_name() override { return "MpuPlaces"; }
    };
    void build(ContextId ctx, Element* parent) {
        Element* page = ctx.create_element<Element>(parent);
        page->set_display(Display::Flex);
        page->set_flex_direction(FlexDirection::Column);
        page->set_gap(20, Unit::Dp);
        page->set_padding(32, Unit::Dp);
        page->set_as_navigation_container(NavigationType::Vertical);
        ctx.create_element<Label>(page, "Change who plays which character. Anyone you remove is replaced by the computer.", LabelStyle::Normal);
        for (int p = 0; p < 4; p++) {
            Element* row = ctx.create_element<Element>(page);
            row->set_display(Display::Flex);
            row->set_flex_direction(FlexDirection::Row);
            row->set_align_items(AlignItems::Center);
            row->set_gap(16, Unit::Dp);
            row->set_as_navigation_container(NavigationType::Horizontal);
            row_name[p] = ctx.create_element<Label>(row, "", LabelStyle::Normal);
            row_name[p]->set_width(760, Unit::Dp);
            up[p] = ctx.create_element<Button>(row, "Swap Up", ButtonStyle::Secondary);
            up[p]->add_pressed_callback([p]() { mpu_online_swap(p, p - 1); });
            down[p] = ctx.create_element<Button>(row, "Swap Down", ButtonStyle::Secondary);
            down[p]->add_pressed_callback([p]() { mpu_online_swap(p, p + 1); });
            out[p] = ctx.create_element<Button>(row, "Remove", ButtonStyle::Danger);
            out[p]->add_pressed_callback([p]() {
                settings_ask("REMOVE " + person(p) + "?", "The computer plays on for them. They can't come back into this match.", "Remove", [p]() { mpu_online_take_out(p); });
            });
        }
        ctx.create_element<Live>(page)->queue_update();
    }
}
#include "ultimate_settings.inl"
void places::settings_ask(const std::string& head, const std::string& text, const std::string& yes, std::function<void()> act) { settings::ask(head, text, yes, std::move(act)); }
void mpu_settings_menu() { // config.cpp: Escape and everything else that opens the settings opens these
    recompui::config::set_open_instead([]() { settings::open(settings::Pause); }, []() { return settings::shown(); });
    recompui::set_quit_game_prompt([]() { settings::ask_exit(); });
}
bool mpu_menu_shown() { return settings::shown(); }           // ultimate_handoff.cpp: a helper's Escape
void mpu_menu_open(bool exit) { if (exit) settings::ask_exit(); else settings::open(settings::Pause); }
void mpu_menu_close() { settings::close(); }
void mpu_settings_open(const std::string& tab) { settings::open_tab(tab); }
void mpu_title_options(int which) { title_options(which); }
void mpu_settings_lab(int page) {
    if (page == 3) return settings::ask_exit();
    settings::open(page == 0 ? settings::Pause : page == 1 ? settings::Mods : settings::Assign);
    if (page == 2) recompinput::playerassignment::start();
}
void mpu_players_open() { // a test's
    settings::open(settings::Players);
}
