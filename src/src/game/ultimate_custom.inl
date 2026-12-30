// Board Changes' Custom list of minigames (part of ultimate_ui.cpp): what a wheel set to Custom may show, a kind of
// minigame at a time. A kind with everything taken out is played as if nothing was (ultimate_menu.c draw_kind).
namespace custom {
    constexpr int kKinds = 7;
    const char* const kKindWords[kKinds] = { "4 Player", "1 vs 3", "2 vs 2", "Battle", "Duel", "Item", "1 Player" };
    Button *button = nullptr, *done = nullptr;
    Element *list_page = nullptr, *grid = nullptr;
    Label* line = nullptr;
    Button* tabs[kKinds] = {};
    std::vector<Button*> every_button; // All In, All Out
    int kind = 0;
    std::vector<std::pair<Button*, int>> tiles;

    int kind_of(int i) { // -1: not on any wheel (Game Guy's)
        const int t = mpu_data::sMpuMinigames[i].type;
        if (is_puzzle_pro(i)) return -1;
        return t == 7 ? 0 : t == 8 ? 6 : t <= 5 ? t : -1;
    }
    bool there(int i, int k) { return kind_of(i) >= 0 && (k < 0 || kind_of(i) == k) && (mpu_data::sMpuMinigames[i].game != 1 || mpu_mp1_boards_ready()); }
    int all(int k) { int n = 0; for (int i = 0; i < custom_count; i++) n += there(i, k); return n; }
    int count(int k) { int n = 0; for (int i = 0; i < custom_count; i++) n += there(i, k) && !custom_out(i); return n; }
    // A list changed is a list to play by: Board Changes' own line (whose minigames, whose duels) goes to Custom with it. Not for
    // the 1-player ones, whose spaces' Custom has every other kind in it too.
    void used() {
        if (kind == 4) party_duels = 4;
        else if (kind != 6) party_wheel = 4;
    }
    void say() {
        const int n = count(kind);
        const std::string by = looking || kind == 6 || (kind == 4 ? party_duels : party_wheel).load() != 4 ? "" : kind == 4 ? " Duels From is Custom." : " Minigames From is Custom.";
        line->set_text(n ? words(std::to_string(n) + " of " + std::to_string(all(kind)) + (looking ? " in. The host picks them." : " in. Press one to take it out or put it back." + by))
                         : words("None in: all of this kind are played."));
        for (int k = 0; k < kKinds; k++) tabs[k]->set_text(words(kKindWords[k]));
    }
    void show_on(Button* b, bool in) {
        b->apply_button_style(in ? ButtonStyle::Success : ButtonStyle::Tertiary);
        b->set_opacity(in ? 1.0f : 0.5f);
    }
    void show_kind() {
        for (int k = 0; k < kKinds; k++) tabs[k]->apply_button_style(k == kind ? ButtonStyle::Primary : ButtonStyle::Tertiary);
        grid->clear_children();
        tiles.clear();
        for (int game = 1; game <= 3; game++) for (int i : mg_shown()) {
            const mpu_data::MpuMinigame& m = mpu_data::sMpuMinigames[i];
            if (m.game != game || !there(i, kind)) continue;
            Button* b = title_ctx.create_element<Button>(grid, words("MP" + std::to_string(m.game) + "  " + m.title), ButtonStyle::Success, ButtonSize::Medium);
            b->set_width(32, Unit::Percent);
            show_on(b, !custom_out(i));
            b->add_pressed_callback([b, i]() { edit_title([b, i]() {
                if (looking) return;
                custom_off[i] = !custom_off[i];
                used();
                show_on(b, !custom_off[i]);
                say();
            }); });
            tiles.push_back({ b, i });
        }
        say();
    }
    void open() {
        show_kind();
        for (Button* b : every_button) b->set_display(looking ? Display::None : Display::Flex);
        show_page(16);
    }
    void refresh_after();
    bool from_room = false; // opened from the online room, where Done goes back to
    void back_to_room();
    void build(Element* root) {
        list_page = page(root);
        list_page->set_display(Display::None);
        list_page->set_height(100, Unit::Percent);
        heading(title_ctx, list_page, "CUSTOM MINIGAMES");
        Element* top = flex(list_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        top->set_flex_shrink(0);
        for (int k = 0; k < kKinds; k++) {
            tabs[k] = title_ctx.create_element<Button>(top, "", ButtonStyle::Tertiary, ButtonSize::Medium);
            tabs[k]->set_width(190, Unit::Dp);
            tabs[k]->add_pressed_callback([k]() { edit_title([k]() { kind = k; show_kind(); }); });
        }
        line = title_ctx.create_element<Label>(list_page, "", LabelStyle::Small);
        line->set_flex_shrink(0);
        ScrollContainer* scroll = title_ctx.create_element<ScrollContainer>(list_page, ScrollDirection::Vertical);
        scroll->set_flex(1.0f, 1.0f, 0.0f);
        scroll->set_width(100, Unit::Percent);
        scroll->set_max_width(1400, Unit::Dp);
        grid = title_ctx.create_element<Element>(scroll);
        grid->set_display(Display::Flex);
        grid->set_flex_direction(FlexDirection::Row);
        grid->set_flex_wrap(FlexWrap::Wrap);
        grid->set_justify_content(JustifyContent::Center);
        grid->set_gap(12, Unit::Dp);
        grid->set_as_navigation_container(NavigationType::Auto);
        Element* last = flex(list_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        last->set_flex_shrink(0);
        const auto every = [last](const char* text, bool out) {
            Button* b = title_ctx.create_element<Button>(last, text, ButtonStyle::Secondary, ButtonSize::Medium);
            every_button.push_back(b);
            b->add_pressed_callback([out]() { edit_title([out]() {
                for (const auto& t : tiles) { custom_off[t.second] = out; show_on(t.first, !out); }
                used();
                say();
            }); });
        };
        every("All In", false);
        every("All Out", true);
        done = title_ctx.create_element<Button>(last, "Done", ButtonStyle::Primary, ButtonSize::Medium);
        done->add_pressed_callback([]() { edit_title([]() {
            if (from_room) { back_to_room(); return; }
            refresh_after();
            show_page(15);
        }); });
    }
}
