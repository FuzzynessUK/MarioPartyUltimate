// The settings and the escape menu in Ultimate's look (part of ultimate_ui.cpp), over the start page, the title or a game:
// the escape menu itself, Controls (the N64 controller's picture: a button pressed there or in the lists is set to the next
// one pressed), Graphics, Sound, Other and Mods, the host's Players, Assign Players, and a yes-or-no question.
// RecompFrontend's own settings menu keeps the values and stays unseen (config::set_open_instead): each choice here is
// taken and written down at once.

#include "recompinput/profiles.h"
#include "recompinput/players.h"
#include "recompinput/input_binding.h"
#include "ultimate_gamecube.h"
#include "ultimate_switch2.h"

namespace settings {
    enum Page { Pause, Controls, Graphics, Sound, Mods, Players, Assign, Ask, PageCount };
    using recompinput::GameInput;
    using recompinput::InputDevice;
    namespace rp = recompinput::players;
    namespace rf = recompinput::profiles;
    namespace ra = recompinput::playerassignment;

    ContextId ctx = ContextId::null();
    Element* root = nullptr;
    Element* pages[PageCount] = {};
    Element* tab_row = nullptr;
    Button* tabs[PageCount] = {};
    Button* title_tabs[2] = {}; // Game ROMs, Menu Music: over the title, from its Options
    bool from_options = false;
    Button* first[PageCount] = {};
    Button* leave_b = nullptr;
    int now = Pause, came_from = -1, asked_from = Pause; // came_from: the page it was opened at (its Back closes)
    void show(int which);
    void close();
    bool shown() { return ctx != ContextId::null() && is_context_shown(ctx); }
    template <typename F> void edit(F f) {
        Skin skin;
        const ContextId was = try_close_current_context(); // (another page's, open: one at a time; from the window's X none is)
        in_context(ctx, f);
        if (was != ContextId::null()) ContextId(was).open();
    }

    Element* box(Element* parent, FlexDirection way, float gap, NavigationType nav) {
        Element* e = ctx.create_element<Element>(parent);
        e->set_display(Display::Flex);
        e->set_flex_direction(way);
        e->set_align_items(AlignItems::Center);
        e->set_gap(gap, Unit::Dp);
        e->set_as_navigation_container(nav);
        return e;
    }
    Element* new_page(int which, float gap) {
        Element* e = pages[which] = box(root, FlexDirection::Column, gap, NavigationType::Vertical);
        e->set_width(100, Unit::Percent);
        e->set_display(Display::None);
        return e;
    }
    // One of a row of choices: the one it stands on is lit.
    void lit(Button* b, bool on) {
        b->apply_button_style(on ? ButtonStyle::Warning : ButtonStyle::Tertiary);
        b->set_opacity(on ? 1.0f : 0.6f);
    }

    // --- a question ---
    Label *ask_head = nullptr, *ask_text = nullptr;
    Button *ask_yes = nullptr, *ask_no = nullptr;
    std::function<void()> ask_do;
    void ask(const std::string& head, const std::string& text, const std::string& yes, std::function<void()> act) {
        const int from = shown() ? now : -1; // (not asked with the context open: off the UI's thread that locks both ways round)
        edit([&]() {
            ask_head->set_text(head);
            ask_text->set_text(text);
            ask_yes->set_text(words(yes));
            ask_do = act;
            asked_from = from;
            show(Ask);
        });
    }
    void ask_over() { if (asked_from < 0) close(); else edit([]() { show(asked_from); }); }
    void build_ask() {
        Element* p = new_page(Ask, 26);
        ask_head = heading(ctx, p, "");
        ask_text = ctx.create_element<Label>(p, "", LabelStyle::Normal);
        Element* r = box(p, FlexDirection::Row, 18, NavigationType::Horizontal);
        ask_yes = ctx.create_element<Button>(r, "", ButtonStyle::Danger);
        ask_yes->set_width(330, Unit::Dp);
        ask_yes->add_pressed_callback([]() { ask_over(); if (ask_do) ask_do(); });
        ask_no = first[Ask] = ctx.create_element<Button>(r, "Cancel", ButtonStyle::Tertiary);
        ask_no->set_width(330, Unit::Dp);
        ask_no->add_pressed_callback([]() { ask_over(); });
    }

    // --- a page of a Config's options, each with all its choices to be seen ---
    struct Row { recomp::config::Config* of; size_t index; Element* row; bool fill; std::vector<Button*> b; std::vector<recomp::config::ConfigValueVariant> v; };
    std::vector<Row> rows;
    bool waiting = false; // for a button to be pressed (Controls)
    Label* told[PageCount] = {};
    std::string plain(const std::string& s) { // a description without its marks
        std::string o;
        bool in = false;
        for (char c : s) {
            if (c == '<') { in = true; if (!o.empty() && o.back() != ' ') o += ' '; }
            else if (c == '>') in = false;
            else if (!in && !(c == ' ' && !o.empty() && o.back() == ' ')) o += c;
        }
        for (size_t i; (i = o.find(" .")) != std::string::npos;) o.erase(i, 1);
        for (size_t i; (i = o.find(" ,")) != std::string::npos;) o.erase(i, 1);
        return o;
    }
    void refresh_rows() {
        for (Row& r : rows) {
            const auto& o = r.of->get_option(r.index);
            const bool gone = r.of->is_config_option_hidden(r.index);
            r.row->set_display(gone ? Display::None : Display::Flex);
            const auto value = r.of->get_option_value(o.id);
            int at = 0;
            for (int k = 0; k < int(r.v.size()); k++) {
                if (std::holds_alternative<double>(value)) {
                    if (std::abs(std::get<double>(r.v[k]) - std::get<double>(value)) < std::abs(std::get<double>(r.v[at]) - std::get<double>(value))) at = k;
                } else if (r.v[k] == value) at = k;
            }
            const bool off = gone || r.of->is_config_option_disabled(r.index);
            for (int k = 0; k < int(r.b.size()); k++) {
                r.b[k]->set_enabled(!off && !(std::holds_alternative<uint32_t>(r.v[k]) && r.of->get_enum_option_disabled(r.index, std::get<uint32_t>(r.v[k]))));
                if (r.fill && k < at) { r.b[k]->apply_button_style(ButtonStyle::Warning); r.b[k]->set_opacity(1.0f); }
                else if (r.fill && k == at) { r.b[k]->apply_button_style(ButtonStyle::Primary); r.b[k]->set_opacity(1.0f); }
                else lit(r.b[k], k == at);
            }
        }
    }
    // Options of a Config, `across` in a line; all of them but `without`, or `only` those.
    using Ids = std::vector<std::string>;
    void add_options(int which, Element* p, const std::string& id, const Ids& only, const Ids& without, int across, float label_w, float track_w) {
        recomp::config::Config* of = &recompui::config::get_config(id);
        const auto& options = of->get_config_schema().options;
        static Element* rows_of = nullptr;
        static Element* line_now = nullptr; // (the next one's beside the last, also another Config's)
        static int in_line = 0;
        if (rows_of != p) { rows_of = p; in_line = 0; }
        for (size_t i = 0; i < options.size(); i++) {
            const auto& o = options[i];
            if (o.hidden || std::find(without.begin(), without.end(), o.id) != without.end()) continue;
            if (!only.empty() && std::find(only.begin(), only.end(), o.id) == only.end()) continue;
            if (in_line++ % across == 0) line_now = box(p, FlexDirection::Row, 26, NavigationType::GridRow);
            Row r{ of, i, box(line_now, FlexDirection::Row, 14, NavigationType::GridRow), false, {}, {} };
            std::vector<std::string> names;
            if (o.type == recomp::config::ConfigOptionType::Enum) {
                for (const auto& e : std::get<recomp::config::ConfigOptionEnum>(o.variant).options) { r.v.push_back(e.value); names.push_back(e.name); }
            } else if (o.type == recomp::config::ConfigOptionType::Bool) {
                r.v = { false, true }; names = { "Off", "On" };
            } else if (o.type == recomp::config::ConfigOptionType::Number) {
                const auto& n = std::get<recomp::config::ConfigOptionNumber>(o.variant);
                r.fill = true;
                if (n.percent) for (int k = 0; k <= 10; k++) { r.v.push_back(k * 10.0); names.push_back(k == 0 ? "Off" : std::to_string(k * 10)); }
                else for (int k : { 30, 60, 75, 90, 120, 144, 165, 240 }) if (k >= n.min && k <= n.max) { r.v.push_back(double(k)); names.push_back(std::to_string(k)); }
            } else continue;
            Label* l = ctx.create_element<Label>(r.row, o.name.empty() ? "Frames a Second" : o.name, LabelStyle::Small);
            l->set_width(label_w, Unit::Dp);
            l->set_text_align(TextAlign::Right);
            l->set_font_size(26, Unit::Dp);
            Element* track = box(r.row, FlexDirection::Row, 4, NavigationType::GridRow);
            track->set_width(track_w, Unit::Dp);
            track->set_padding(3, Unit::Dp);
            track->set_class("mpu-panel");
            for (int k = 0; k < int(names.size()); k++) {
                Button* b = ctx.create_element<Button>(track, words(names[k]), ButtonStyle::Tertiary, ButtonSize::Medium);
                b->set_flex(1.0f, 1.0f, 0.0f);
                b->set_padding_left(0);
                b->set_padding_right(0);
                const std::string oid = o.id;
                const auto value = r.v[k];
                b->add_pressed_callback([of, oid, value]() {
                    if (waiting) return;
                    of->set_option_value(oid, value);
                    of->save_config();
                    edit([]() { refresh_rows(); });
                });
                b->set_looked_at_callback([which, of, i](bool on) {
                    if (told[which]) edit([&]() { told[which]->set_text(on ? plain(of->get_option(i).description) : ""); });
                });
                if (first[which] == nullptr) first[which] = b;
                r.b.push_back(b);
            }
            rows.push_back(r);
        }
    }
    void add_told(int which, Element* p) {
        told[which] = ctx.create_element<Label>(p, "", LabelStyle::Small);
        told[which]->set_width(1400, Unit::Dp);
        told[which]->set_height(124, Unit::Dp);
        told[which]->set_line_height(31, Unit::Dp); // (its two lines touched)
        told[which]->set_text_align(TextAlign::Center);
    }

    // --- Controls ---
    constexpr float kPic = 0.43f; // the picture's size (1200x1162) on the page
    struct Spot { GameInput in; const char* name; float x, y, r; Button* callout; Element* glyph; Element* ring; };
    Spot spots[] = {
        { GameInput::Y_AXIS_POS, "Stick Up", 606, 556, 27 }, { GameInput::Y_AXIS_NEG, "Stick Down", 606, 692, 27 },
        { GameInput::X_AXIS_NEG, "Stick Left", 538, 624, 27 }, { GameInput::X_AXIS_POS, "Stick Right", 674, 624, 27 },
        { GameInput::DPAD_UP, "D-Pad Up", 240, 296, 27 }, { GameInput::DPAD_DOWN, "D-Pad Down", 240, 419, 27 },
        { GameInput::DPAD_LEFT, "D-Pad Left", 177, 357, 27 }, { GameInput::DPAD_RIGHT, "D-Pad Right", 303, 357, 27 },
        { GameInput::L, "L", 228, 145, 46 }, { GameInput::Z, "Z", 335, 695, 58 },
        { GameInput::R, "R", 974, 145, 46 }, { GameInput::START, "Start", 607, 390, 42 },
        { GameInput::B, "B", 828, 383, 45 }, { GameInput::A, "A", 912, 465, 45 },
        { GameInput::C_UP, "C Up", 997, 248, 34 }, { GameInput::C_DOWN, "C Down", 1000, 379, 34 },
        { GameInput::C_LEFT, "C Left", 929, 314, 34 }, { GameInput::C_RIGHT, "C Right", 1066, 315, 34 },
        { GameInput::TOGGLE_MENU, "Open Menu", 0, 0, 0 }, { GameInput::ACCEPT_MENU, "Menu: Choose", 0, 0, 0 }, { GameInput::BACK_MENU, "Menu: Back", 0, 0, 0 },
    };
    int player = 0, bind_index = 0;
    bool keyboard = false, clearing = false; // clearing: a button chosen is left with nothing (Clear a Button)
    Spot* over = nullptr; // the one looked at
    Button* clear_b = nullptr;
    Button *who[4] = {}, *device_b[2] = {}, *index_b[2] = {};
    Element *who_row = nullptr, *device_row = nullptr, *menu_row = nullptr;
    Label* line = nullptr;
    // Whose buttons: every player has their own, for a controller and for the keyboard (recompinput's use_own_profiles).
    InputDevice device() { return keyboard ? InputDevice::Keyboard : InputDevice::Controller; }
    int profile() { return rf::get_input_profile_for_player(player, device()); }
    void keep_controls() { rf::save_controls_config(recomp::get_config_path() / (recompui::config::controls::id + ".json")); }
    // What a button is called on a GameCube controller (ultimate_gamecube.cpp says which is which); empty: as it's shown.
    std::string on_gamecube(const recompinput::InputField& f) {
        using recompinput::InputType;
        if (f.input_type == InputType::ControllerDigital) {
            switch (f.input_id) {
                case SDL_CONTROLLER_BUTTON_A: return "A";
                case SDL_CONTROLLER_BUTTON_X: return "B";
                case SDL_CONTROLLER_BUTTON_B: return "X";
                case SDL_CONTROLLER_BUTTON_Y: return "Y";
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "L";
            }
        }
        if (f.input_type == InputType::ControllerAnalog) {
            if (f.input_id == SDL_CONTROLLER_AXIS_TRIGGERLEFT + 1) return "Z";
            if (f.input_id == SDL_CONTROLLER_AXIS_TRIGGERRIGHT + 1) return "R";
        }
        return {};
    }
    bool gamecube_shaped(int p) { return mpu_gamecube::plays(p) || mpu_switch2::gamecube(p); }
    std::string adapter_line() {
        const std::string a = mpu_gamecube::status(), b = mpu_switch2::status();
        return a.empty() || b.empty() ? a + b : a + "  " + b;
    }
    bool shown_gamecube = false;
    std::string shown_adapter;
    void refresh_controls() {
        const int from = profile();
        const bool gamecube = shown_gamecube = !keyboard && gamecube_shaped(player);
        shown_adapter = adapter_line();
        for (int p = 0; p < 4; p++) lit(who[p], p == player);
        for (int k = 0; k < 2; k++) { lit(device_b[k], keyboard == (k == 1)); lit(index_b[k], bind_index == k); }
        menu_row->set_opacity(keyboard ? 0.0f : 1.0f); // (its place kept, so that nothing moves)
        for (int i = 18; i < 21; i++) spots[i].callout->set_enabled(!keyboard);
        for (Spot& s : spots) {
            const bool asks = waiting && recompinput::binding::get_scanning_game_input() == s.in;
            std::string has = from < 0 ? "" : rf::get_input_binding(from, s.in, bind_index).to_string();
            if (gamecube && from >= 0) if (const std::string n = on_gamecube(rf::get_input_binding(from, s.in, bind_index)); !n.empty()) has = n;
            s.glyph->set_text(asks ? "..." : from >= 0 && has.empty() ? "-" : has);
            if (s.ring) s.ring->set_opacity(asks ? 1.0f : 0.0f);
        }
        lit(clear_b, clearing);
        line->set_text(clearing ? "Choose a button to clear it. Press Clear a Button again when done." : waiting ? std::string(device() == InputDevice::Keyboard ? "Press the key for " : "Press the button on your controller for ") + [] {
                for (Spot& s : spots) if (s.in == recompinput::binding::get_scanning_game_input()) return std::string(s.name);
                return std::string();
            }() + (device() == InputDevice::Keyboard ? "  (Escape or a click: leave it)" : "  (Backspace: clear it. Escape or a click: leave it)") :
            "Choose a button on the controller, then press the one you want for it. Backspace clears it." + (shown_adapter.empty() ? "" : "  " + shown_adapter));
    }
    void clear_input(GameInput in) {
        if (waiting || profile() < 0) return;
        rf::set_input_binding(profile(), in, bind_index, {});
        keep_controls();
        edit([]() { refresh_controls(); });
    }
    void set_input(GameInput in) {
        if (waiting || profile() < 0) return;
        if (clearing) return clear_input(in);
        recompinput::binding::start_scanning(player, in, bind_index, device());
        waiting = true;
        edit([]() { refresh_controls(); });
    }
    void look(Spot& s, bool on) {
        if (on) over = &s;
        else if (over == &s) over = nullptr;
        edit([&]() {
            if (s.ring && !waiting) s.ring->set_opacity(on ? 1.0f : 0.0f);
        });
    }
    void callout(Element* parent, Spot& s, float width) {
        s.callout = ctx.create_element<Button>(parent, words(s.name), ButtonStyle::Secondary, ButtonSize::Medium);
        s.callout->set_width(width, Unit::Dp);
        s.callout->set_justify_content(JustifyContent::SpaceBetween);
        s.callout->set_padding_left(18, Unit::Dp);
        s.callout->set_padding_right(18, Unit::Dp);
        s.glyph = ctx.create_element<Element>(s.callout, 0, "div", true);
        s.glyph->set_font_family("promptfont");
        s.glyph->set_font_size(32, Unit::Dp);
        s.glyph->set_line_height(32, Unit::Dp);
        s.glyph->set_pointer_events(PointerEvents::None);
        s.callout->add_pressed_callback([&s]() { set_input(s.in); });
        s.callout->set_looked_at_callback([&s](bool on) { look(s, on); });
    }
    // A button of the picture: the mouse's alone (a pad goes through the lists).
    class Hot : public Element {
    public:
        Spot* spot;
        Hot(ResourceId rid, Element* parent, Spot* s) : Element(rid, parent, Events(EventType::MouseButton, EventType::Hover)), spot(s) {}
    protected:
        void process_event(const Event& e) override {
            if (e.type == EventType::Hover) look(*spot, std::get<EventHover>(e.variant).active);
            else if (e.type == EventType::MouseButton) {
                const auto& m = std::get<EventMouseButton>(e.variant);
                if (m.pressed && m.button == MouseButton::Left) set_input(spot->in);
            }
        }
        std::string_view get_type_name() override { return "MpuHot"; }
    };
    std::vector<std::string> on_controls() { // the general tab's that are here (or, the aiming ones, nowhere: nothing aims)
        namespace g = recompui::config::general::options;
        return { g::rumble_strength, g::joystick_deadzone, g::background_input_mode, g::gyro_sensitivity, g::mouse_sensitivity };
    }
    void build_controls() {
        Element* p = new_page(Controls, 12);
        who_row = box(p, FlexDirection::Row, 10, NavigationType::Horizontal);
        Element* top = box(p, FlexDirection::Row, 26, NavigationType::Horizontal);
        const auto choice = [](Element* in, const char* text, std::function<void()> f) {
            Button* b = ctx.create_element<Button>(in, words(text), ButtonStyle::Tertiary, ButtonSize::Medium);
            b->add_pressed_callback([f]() { if (waiting) return; f(); edit([]() { refresh_controls(); }); });
            return b;
        };
        for (int k = 0; k < 4; k++) {
            who[k] = choice(who_row, ("Player " + std::to_string(k + 1)).c_str(), [k]() { player = k; });
            who[k]->set_width(230, Unit::Dp);
        }
        device_row = box(top, FlexDirection::Row, 6, NavigationType::Horizontal);
        for (int k = 0; k < 2; k++) device_b[k] = choice(device_row, k ? "Keyboard" : "Controller", [k]() { keyboard = k == 1; });
        Element* which = box(top, FlexDirection::Row, 6, NavigationType::Horizontal);
        for (int k = 0; k < 2; k++) index_b[k] = choice(which, k ? "Second Button" : "Main Button", [k]() { bind_index = k; });
        Button* give = ctx.create_element<Button>(top, "Assign Players", ButtonStyle::Success, ButtonSize::Medium);
        give->add_pressed_callback([]() { if (!waiting) edit([]() { ra::start(); show(Assign); }); });

        clear_b = choice(top, "Clear a Button", []() { clearing = !clearing; });
        Button* again = ctx.create_element<Button>(top, "Reset These Controls", ButtonStyle::Tertiary, ButtonSize::Medium);
        again->add_pressed_callback([]() {
            if (waiting || profile() < 0) return;
            ask("RESET THE CONTROLS?", "This player's buttons go back to how they came.", "Reset", []() {
                rf::reset_profile_bindings(profile(), device());
                keep_controls();
                edit([]() { refresh_controls(); });
            });
        });

        Element* body = box(p, FlexDirection::Row, 24, NavigationType::Horizontal);
        Element* left = box(body, FlexDirection::Column, 7, NavigationType::Vertical);
        Element* pic = ctx.create_element<Element>(body);
        pic->set_position(Position::Relative);
        pic->set_width(1200 * kPic, Unit::Dp);
        pic->set_height(1162 * kPic, Unit::Dp);
        pic->set_flex_shrink(0);
        Image* art = ctx.create_element<Image>(pic, "?/mpu_controller");
        art->set_width(1200 * kPic, Unit::Dp);
        art->set_height(1162 * kPic, Unit::Dp);
        Element* right = box(body, FlexDirection::Column, 7, NavigationType::Vertical);
        for (int i = 0; i < 18; i++) callout(i < 9 ? left : right, spots[i], 270);
        for (int i = 0; i < 18; i++) {
            Spot& s = spots[i];
            const float r = s.r * kPic + 4;
            s.ring = ctx.create_element<Element>(pic);
            s.ring->set_position(Position::Absolute);
            s.ring->set_left(s.x * kPic - r, Unit::Dp);
            s.ring->set_top(s.y * kPic - r, Unit::Dp);
            s.ring->set_width(2 * r, Unit::Dp);
            s.ring->set_height(2 * r, Unit::Dp);
            s.ring->set_border_width(6, Unit::Dp);
            s.ring->set_border_radius(r, Unit::Dp);
            s.ring->set_border_color(Color{ 255, 226, 60, 255 });
            s.ring->set_background_color(Color{ 255, 226, 60, 90 });
            s.ring->set_opacity(0);
            s.ring->set_pointer_events(PointerEvents::None);
            Hot* hot = ctx.create_element<Hot>(pic, &s);
            hot->set_position(Position::Absolute);
            hot->set_left(s.x * kPic - r, Unit::Dp);
            hot->set_top(s.y * kPic - r, Unit::Dp);
            hot->set_width(2 * r, Unit::Dp);
            hot->set_height(2 * r, Unit::Dp);
            hot->set_cursor(Cursor::Pointer);
        }
        menu_row = box(p, FlexDirection::Row, 12, NavigationType::Horizontal);
        for (int i = 18; i < 21; i++) callout(menu_row, spots[i], 300);
        line = ctx.create_element<Label>(p, "", LabelStyle::Small);
        namespace g = recompui::config::general::options;
        add_options(Controls, p, recompui::config::general::id, { g::rumble_strength, g::joystick_deadzone }, {}, 2, 230, 600);
        Element* last = box(p, FlexDirection::Row, 0, NavigationType::Horizontal);
        add_options(Controls, last, recompui::config::general::id, { g::background_input_mode }, {}, 1, 340, 300);
        first[Controls] = spots[13].callout;
    }

    // --- Assign Players: who presses first is player 1 ---
    Label *seat[4] = {}, *seat_name[4] = {};
    Element* seat_card[4] = {};
    Button *seat_done = nullptr, *seat_again = nullptr;
    Button* seat_rest = nullptr; // holds the focus, so that a player's first press presses nothing else
    std::string seat_text(int p, bool temp) {
        if (!rp::get_player_is_assigned(p, temp)) return temp && ra::is_player_currently_assigning(p) ? "Press a button!" : "-";
        const auto& who = rp::get_player(p, temp);
        if (who.controller == nullptr) return "Keyboard";
        const char* name = SDL_GameControllerName(who.controller);
        return name != nullptr ? name : "Controller";
    }
    void refresh_seats() {
        const bool on = ra::is_active();
        for (int p = 0; p < 4; p++) {
            seat_name[p]->set_text(seat_text(p, on));
            seat_card[p]->set_class("mpu-now", on && ra::is_player_currently_assigning(p));
        }
        seat_done->set_enabled(on && ra::met_assignment_requirements());
        seat_again->set_enabled(on && ra::met_assignment_requirements());
    }
    void build_assign() {
        Element* p = new_page(Assign, 22);
        heading(ctx, p, "ASSIGN PLAYERS");
        ctx.create_element<Label>(p, "One after another, each player presses a button on their controller (or a key).", LabelStyle::Normal);
        seat_rest = first[Assign] = ctx.create_element<Button>(p, "", ButtonStyle::Basic, ButtonSize::Small);
        seat_rest->set_opacity(0);
        Element* cards = box(p, FlexDirection::Row, 16, NavigationType::None);
        for (int k = 0; k < 4; k++) {
            Element* c = seat_card[k] = box(cards, FlexDirection::Column, 14, NavigationType::None);
            c->set_width(310, Unit::Dp);
            c->set_height(170, Unit::Dp);
            c->set_justify_content(JustifyContent::Center);
            c->set_padding(14, Unit::Dp);
            c->set_class("mpu-card");
            c->set_class("mpu-p" + std::to_string(k + 1));
            seat[k] = ctx.create_element<Label>(c, "Player " + std::to_string(k + 1), LabelStyle::Normal);
            seat_name[k] = ctx.create_element<Label>(c, "", LabelStyle::Small);
            seat_name[k]->set_text_align(TextAlign::Center);
        }
        Element* r = box(p, FlexDirection::Row, 16, NavigationType::Horizontal);
        seat_done = ctx.create_element<Button>(r, "Done", ButtonStyle::Primary);
        seat_done->set_width(300, Unit::Dp);
        seat_done->add_pressed_callback([]() { ra::commit_player_assignment(); keep_controls(); edit([]() { player = 0; keyboard = rp::get_player_input_device(0) == InputDevice::Keyboard; show(Controls); }); });
        seat_again = ctx.create_element<Button>(r, "Start Over", ButtonStyle::Secondary);
        seat_again->add_pressed_callback([]() { ra::start(); edit([]() { refresh_seats(); seat_rest->focus(); }); });
        Button* leave = ctx.create_element<Button>(r, "Keep as It Was", ButtonStyle::Tertiary);
        leave->add_pressed_callback([]() { ra::stop(); edit([]() { show(Controls); }); });
    }

    // --- Mods ---
    std::vector<std::pair<std::string, Button*>> mods;
    Button* costumes_b = nullptr; // Waluigi's and Daisy's costumes: part of Ultimate, but shown and switched as a mod
    void refresh_mods() {
        if (costumes_b != nullptr) {
            costumes_b->set_text(new_costumes ? "On" : "Off");
            costumes_b->apply_button_style(new_costumes ? ButtonStyle::Warning : ButtonStyle::Tertiary);
        }
        for (auto& [id, b] : mods) {
            const bool on = recomp::mods::is_mod_enabled(id) || recomp::mods::is_mod_auto_enabled(id);
            b->set_text(on ? "On" : "Off");
            b->apply_button_style(on ? ButtonStyle::Warning : ButtonStyle::Tertiary);
        }
    }
    void build_mods() {
        Element* p = new_page(Mods, 14);
        heading(ctx, p, "MODS");
        const bool playing = ultramodern::is_game_started();
        const auto list = recomp::mods::get_all_mod_details(recompui::get_game_mod_id());
        ctx.create_element<Label>(p, list.empty() ? "More mods go in the mods folder. Start the game again after adding one." :
            playing ? "Most mods can only be turned on or off before the game starts." : "Choose the mods to play with.", LabelStyle::Normal);
        if (mpu_costumes_ready() || !playing) { // (they are made as the game starts)
            Element* r = box(p, FlexDirection::Row, 18, NavigationType::GridRow);
            Label* l = ctx.create_element<Label>(r, "Waluigi and Daisy Costumes", LabelStyle::Normal);
            l->set_width(760, Unit::Dp);
            costumes_b = ctx.create_element<Button>(r, "", ButtonStyle::Tertiary, ButtonSize::Medium);
            costumes_b->set_width(150, Unit::Dp);
            costumes_b->add_pressed_callback([]() { menu_read(); new_costumes = !new_costumes; menu_keep(); edit([]() { refresh_mods(); }); });
        } else {
            ctx.create_element<Label>(p, "Waluigi and Daisy Costumes need Mario Party 2's ROM: choose it in Game ROMs.", LabelStyle::Normal);
        }
        int shown_count = 0;
        for (const auto& m : list) {
            if (++shown_count > 9) break;
            Element* r = box(p, FlexDirection::Row, 18, NavigationType::GridRow);
            Label* l = ctx.create_element<Label>(r, m.display_name.empty() ? m.mod_id : m.display_name, LabelStyle::Normal);
            l->set_width(760, Unit::Dp);
            Button* b = ctx.create_element<Button>(r, "", ButtonStyle::Tertiary, ButtonSize::Medium);
            b->set_width(150, Unit::Dp);
            b->set_enabled(!playing || m.runtime_toggleable);
            const std::string id = m.mod_id;
            b->add_pressed_callback([id]() { recomp::mods::enable_mod(id, !recomp::mods::is_mod_enabled(id)); edit([]() { refresh_mods(); }); });
            mods.push_back({ id, b });
        }
        Button* folder = first[Mods] = ctx.create_element<Button>(p, "Open Mods Folder", ButtonStyle::Secondary);
        folder->set_width(560, Unit::Dp);
        folder->add_pressed_callback([]() {
            const std::u8string at = recomp::mods::get_mods_directory().generic_u8string();
            SDL_OpenURL(("file:///" + std::string(at.begin(), at.end())).c_str());
        });
        if (playing) {
            Button* b = ctx.create_element<Button>(p, "Restart to Change Mods", ButtonStyle::Secondary);
            b->set_width(560, Unit::Dp);
            b->add_pressed_callback([]() {
                ask("RESTART?", "The game closes and opens again at its start page. A party in progress is lost.", "Restart", []() { mpu_restart(true); });
            });
        }
    }

    void open(int which);
    void ask_exit() { // (the window closed asks it too, over whatever is there)
        const bool over = !shown(), game = ultramodern::is_game_started() && !(title_ctx != ContextId::null() && is_context_shown(title_ctx));
        if (!over && now == Ask) return;
        if (over) open(Pause);
        ask("EXIT THE GAME?", game ? "The game in progress will be lost." : "", "Exit", []() { ultramodern::quit(); });
        if (over) asked_from = -1;
    }

    // --- the escape menu ---
    Label* pause_head = nullptr;
    Button *pause_back = nullptr, *pause_players = nullptr, *pause_title = nullptr;
    void build_pause() {
        Element* p = new_page(Pause, 16);
        pause_head = heading(ctx, p, "MENU");
        const auto item = [&](const char* text, ButtonStyle style, std::function<void()> f) {
            Button* b = ctx.create_element<Button>(p, words(text), style);
            b->set_width(520, Unit::Dp);
            b->add_pressed_callback(f);
            return b;
        };
        const auto to = [](int which) { return [which]() { edit([which]() { show(which); }); }; };
        first[Pause] = pause_back = item("Resume", ButtonStyle::Primary, []() { close(); });
        pause_players = item("Players", ButtonStyle::Success, to(Players));
        item("Controls", ButtonStyle::Secondary, to(Controls));
        item("Graphics", ButtonStyle::Secondary, to(Graphics));
        item("Sound", ButtonStyle::Secondary, to(Sound));
        pause_title = item("Return to Main Menu", ButtonStyle::Tertiary, []() {
            ask("BACK TO THE MAIN MENU?", "The game in progress will be lost.", "Main Menu", []() { close(); mpu_request_reset(); });
        });
        item("Exit Game", ButtonStyle::Tertiary, []() {
            ask_exit();
        });
    }
    void build_players() {
        Element* p = new_page(Players, 14);
        heading(ctx, p, "PLAYERS");
        places::build(ctx, p);
        first[Players] = places::down[0];
    }

    void back() {
        if (waiting) return;
        if (now == Assign) { ra::stop(); show(Controls); }
        else if (now == Ask) ask_over();
        else if (now == Pause || now == came_from || (from_options && now >= Controls && now <= Sound)) close();
        else show(Pause);
    }
    // Everything in it: the keys that go back, and what is looked at every frame.
    class Root : public Element {
    public:
        Root(ResourceId rid, Element* parent) : Element(rid, parent, Events(EventType::Update, EventType::MenuAction)) {}
    protected:
        void process_event(const Event& e) override {
            if (e.type == EventType::MenuAction) {
                const MenuAction a = std::get<EventMenuAction>(e.variant).action;
                if (waiting || (now == Assign && ra::is_blocking_input())) return;
                Skin skin;
                if (a == MenuAction::Back || a == MenuAction::Toggle) back();
                else if ((a == MenuAction::TabLeft || a == MenuAction::TabRight) && now >= Controls && now <= Sound) {
                    const int to = now + (a == MenuAction::TabLeft ? -1 : 1);
                    if (from_options && (to < Controls || to > Sound)) { close(); mpu_title_options(to < Controls ? 1 : 0); }
                    else show(Controls + (to - Controls + 3) % 3);
                }
            } else if (e.type == EventType::Update) {
                Skin skin;
                static bool held = false; // Backspace or Delete, over a button: it is cleared
                const Uint8* keys = SDL_GetKeyboardState(nullptr);
                const bool down = keys[SDL_SCANCODE_BACKSPACE] || keys[SDL_SCANCODE_DELETE];
                if (down && !held && now == Controls && !waiting && over != nullptr && shown()) clear_input(over->in);
                held = down;
                if (shown()) {
                    if (waiting && !recompinput::binding::is_binding()) {
                        waiting = false;
                        keep_controls();
                        refresh_controls();
                    }
                    static bool tried = std::getenv("MPU_LAB_CONTROLS") == nullptr; // tests: player 2's A made the left stick's click
                    if (!tried && now == Controls) {
                        tried = true;
                        player = 1;
                        rf::set_input_binding(profile(), GameInput::A, 0, recompinput::InputField::controller_digital(SDL_CONTROLLER_BUTTON_LEFTSTICK));
                        keep_controls();
                        refresh_controls();
                    }
                    if (now == Controls && !waiting && (shown_adapter != adapter_line() || shown_gamecube != (!keyboard && gamecube_shaped(player)))) refresh_controls(); // (plugged in or pulled out)
                    if (now == Assign) {
                        refresh_seats();
                        if (!ra::is_active()) show(Controls); // (Escape ended it)
                    }
                }
                queue_update();
            }
        }
        std::string_view get_type_name() override { return "MpuSettings"; }
    };

    void show(int which) {
        for (int k = 0; k < PageCount; k++) pages[k]->set_display(k == which ? Display::Flex : Display::None);
        const bool tabbed = which >= Controls && which <= Sound;
        tab_row->set_display(tabbed ? Display::Flex : Display::None);
        root->set_justify_content(tabbed ? JustifyContent::FlexStart : JustifyContent::Center); // (the tabs in one place, however tall the page)
        root->set_padding_top(tabbed ? 58.0f : 0.0f, Unit::Dp);
        for (int k = Controls; k <= Sound; k++) tabs[k]->apply_button_style(k == which ? ButtonStyle::Warning : ButtonStyle::Secondary);
        leave_b->set_display(which == Pause || which == Ask || which == Assign ? Display::None : Display::Flex);
        now = which;
        clearing = false;
        if (which == Controls) refresh_controls();
        if (which == Assign) refresh_seats();
        if (which == Mods) refresh_mods();
        refresh_rows();
        if (first[which] != nullptr) { ctx.set_autofocus_element(first[which]); first[which]->focus(); }
    }
    void make() {
        load_menu_art();
        ctx = create_context();
        ctx.open();
        ctx.set_captures_input(true);
        ctx.set_captures_mouse(true);
        Root* r = ctx.create_element<Root>(ctx.get_root_element());
        root = r;
        root->set_display(Display::Flex);
        root->set_position(Position::Absolute);
        root->set_top(0); root->set_left(0); root->set_right(0); root->set_bottom(0);
        root->set_flex_direction(FlexDirection::Column);
        root->set_align_items(AlignItems::Center);
        root->set_justify_content(JustifyContent::Center);
        root->set_gap(16, Unit::Dp);
        root->set_as_navigation_container(NavigationType::Vertical);
        dress(root, 0);
        r->queue_update();
        tab_row = box(root, FlexDirection::Row, 10, NavigationType::Horizontal);
        static const char* const names[] = { "", "Controls", "Graphics", "Sound" };
        for (int k = 0; k < 2; k++) {
            title_tabs[k] = ctx.create_element<Button>(tab_row, k ? "Menu Music" : "Game ROMs", ButtonStyle::Secondary);
            title_tabs[k]->set_width(230, Unit::Dp);
            title_tabs[k]->add_pressed_callback([k]() { if (!waiting) { close(); mpu_title_options(k); } });
        }
        for (int k = Controls; k <= Sound; k++) {
            tabs[k] = ctx.create_element<Button>(tab_row, names[k], ButtonStyle::Secondary);
            tabs[k]->set_width(230, Unit::Dp);
            tabs[k]->add_pressed_callback([k]() { if (!waiting) edit([k]() { show(k); }); });
        }
        build_pause();
        build_controls();
        namespace c = recompui::config;
        namespace g = recompui::config::graphics::options;
        Element* p = new_page(Graphics, 8);
        add_options(Graphics, p, c::graphics::id, {}, { g::rr_manual_value }, 2, 300, 540);
        add_options(Graphics, p, c::general::id, {}, on_controls(), 2, 300, 540); // (the looks: Character Models, Message Box Text)
        add_options(Graphics, p, c::graphics::id, { g::rr_manual_value }, {}, 2, 300, 540);
        add_told(Graphics, p);
        p = new_page(Sound, 8);
        add_options(Sound, p, c::sound::id, {}, {}, 1, 400, 860);
        add_told(Sound, p);
        for (int k = Controls; k <= Sound; k++) pages[k]->set_height(790, Unit::Dp); // (as tall as the tallest: Back in one place too)
        build_mods();
        build_players();
        build_assign();
        build_ask();
        leave_b = ctx.create_element<Button>(root, "Back", ButtonStyle::Tertiary);
        leave_b->add_pressed_callback([]() { edit([]() { back(); }); });
        ctx.close();
    }
    void open(int which) {
        ContextId was = try_close_current_context();
        const auto lock = lock_ui();
        if (shown()) {
            if (was != ContextId::null()) was.open();
            return;
        }
        Skin skin;
        if (ctx == ContextId::null()) make();
        const auto on = [](ContextId c) { return c != ContextId::null() && is_context_shown(c); };
        // The minigame list and the board select are menus too, with no game behind them to resume or to leave.
        const bool title = on(title_ctx), menus = title || on(mg_ctx) || on(board_ctx), playing = ultramodern::is_game_started() && !menus;
        came_from = which;
        from_options = title && which >= Controls && which <= Sound;
        for (Button* b : title_tabs) b->set_display(from_options ? Display::Flex : Display::None);
        ctx.open();
        back_of(root, playing ? -1 : 0); // (over a game: the game, darkened)
        root->set_background_color(playing ? Color{ 18, 10, 66, 226 } : Color{ 40, 24, 120, 255 });
        pause_head->set_text("MENU");
        pause_back->set_text(menus ? "Back" : "Resume");
        pause_title->set_display(menus ? Display::None : Display::Flex);
        pause_players->set_display(mpu_online_host() ? Display::Flex : Display::None);
        show(which);
        ctx.close();
        show_context(ctx, "");
        if (was != ContextId::null()) was.open();
    }
    void close() {
        if (waiting) recompinput::binding::stop_scanning();
        waiting = false;
        if (ra::is_active()) ra::stop();
        if (shown()) hide_context(ctx);
    }
    void open_tab(const std::string& id) {
        namespace c = recompui::config;
        open(id == c::controls::id ? Controls : id == c::graphics::id ? Graphics : id == c::sound::id ? Sound : id == c::mods::id ? Mods : Pause);
    }
}
