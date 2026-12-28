// Board Changes' Custom list of items (part of ultimate_ui.cpp): what the shops, item spaces, hidden blocks and item
// minigames of a party may give when its Item Pool is Custom.
namespace itempool {
    Button *button = nullptr, *done = nullptr;
    Element *list_page = nullptr;
    Label* line = nullptr;
    std::vector<std::pair<Button*, int>> tiles;
    std::vector<Button*> every_button; // All In, All Out

    int count() { int n = 0; for (int i = 0; i < item_count; i++) n += !item_out(i); return n; }
    void say() {
        const int n = count();
        line->set_text(n ? words(std::to_string(n) + " of " + std::to_string(item_count) + (looking ? " in. The host picks them." : " in. Press one to take it out or put it back."))
                         : words("None in: every item is played."));
    }
    void show_all() {
        for (const auto& t : tiles) custom::show_on(t.first, !item_out(t.second));
        say();
    }
    void open() {
        show_all();
        for (Button* b : every_button) b->set_display(looking ? Display::None : Display::Flex);
        show_page(17);
    }
    void refresh_after();
    void build(Element* root) {
        list_page = page(root);
        list_page->set_display(Display::None);
        list_page->set_gap(16, Unit::Dp);
        heading(title_ctx, list_page, "CUSTOM ITEMS");
        line = title_ctx.create_element<Label>(list_page, "", LabelStyle::Small);
        Element* grid = title_ctx.create_element<Element>(list_page);
        grid->set_display(Display::Flex);
        grid->set_flex_direction(FlexDirection::Row);
        grid->set_flex_wrap(FlexWrap::Wrap);
        grid->set_justify_content(JustifyContent::Center);
        grid->set_gap(12, Unit::Dp);
        grid->set_width(100, Unit::Percent);
        grid->set_max_width(1500, Unit::Dp);
        grid->set_as_navigation_container(NavigationType::Auto);
        for (const PoolItem& item : kPoolItems) {
            const char* games = item.two && item.three ? "MP2 + MP3  " : item.two ? "MP2  " : "MP3  ";
            Button* b = title_ctx.create_element<Button>(grid, words(std::string(games) + item.name), ButtonStyle::Success, ButtonSize::Medium);
            b->set_width(32, Unit::Percent);
            const int bit = item.bit;
            b->add_pressed_callback([b, bit]() { edit_title([b, bit]() {
                if (looking) return;
                item_off[bit] = !item_off[bit];
                custom::show_on(b, !item_off[bit]);
                say();
            }); });
            tiles.push_back({ b, bit });
        }
        Element* last = flex(list_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        const auto every = [last](const char* text, bool out) {
            Button* b = title_ctx.create_element<Button>(last, text, ButtonStyle::Secondary, ButtonSize::Medium);
            every_button.push_back(b);
            b->add_pressed_callback([out]() { edit_title([out]() {
                for (auto& o : item_off) o = out;
                show_all();
            }); });
        };
        every("All In", false);
        every("All Out", true);
        done = title_ctx.create_element<Button>(last, "Done", ButtonStyle::Primary, ButtonSize::Medium);
        done->add_pressed_callback([]() { edit_title([]() { refresh_after(); show_page(15); }); });
    }
}
