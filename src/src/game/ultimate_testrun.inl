// Debug Tests' second page, Speedrun Mode (part of ultimate_ui.cpp): a speedrun of the minigames that are won in a way of
// their own (the goals', Game Guy's four, Dizzy Dinghies, Driver's Ed, Mario's Puzzle Party Pro, the Millennium Star), or of some of
// them. It is the speedrun itself: a win goes on to the next, a loss asks what to do. Its time is neither kept nor sent.
namespace testrun {
    Element* test_page = nullptr;
    Button *start_button = nullptr, *level_button = nullptr;
    std::vector<std::pair<Button*, int>> tiles;
    int games_were = 7, mode_was = 0;

    bool one_of(int i) {
        const auto& m = mpu_data::sMpuMinigames[i];
        return i == tour::kCount || m.type == 6 || is_puzzle_pro(i) || is_drivers_ed(i) || mpu_data::mpu_goal(m.game, m.id) != nullptr ||
            (m.game == 1 && m.id == 46) || // (Running of the Bulb, Hot Bob-omb, Day at the Races, Sky Pilots: the person's part, ultimate_vm.c's run_seat and bomb_watch)
            (m.game == 2 && (m.id == 14 || m.id == 11 || m.id == 31 || m.id == 51)); // (51: Hexagon Heat, to look for what is wrong with it)
    }
    int chosen() {
        int n = 0;
        for (const auto& [b, i] : tiles) n += tour::tested[i] && (i == tour::kCount || tour::there(i));
        return n;
    }
    void redraw() {
        for (const auto& [b, i] : tiles) tour::show_on(b, tour::tested[i], tour::looked_at == b);
        level_button->set_text(std::string("Difficulty: ") + tour::kLevels[tour::level.load()]);
        start_button->set_text("Start Test Run (" + std::to_string(chosen()) + ")");
        start_button->set_enabled(chosen() > 0);
    }
    void start() {
        if (answer.load() != -1 || chosen() == 0) return;
        games_were = tour::games;
        mode_was = party_mode;
        tour::games = 7;
        party_mode = 5;
        tour::testing = true;
        answer_title(6000);
        if (answer.load() == -1) { tour::testing = false; tour::games = games_were; party_mode = mode_was; }
    }
    void come_back() { // the title is opened again
        if (!tour::testing) return;
        tour::testing = false;
        tour::games = games_were;
        party_mode = mode_was;
        redraw();
        show_page(21);
    }
    void tabs(Element* to, int now) {
        Element* row = flex(to, FlexDirection::Row, 12, NavigationType::Horizontal);
        Button* boards = title_ctx.create_element<Button>(row, "Boards", now == 0 ? ButtonStyle::Warning : ButtonStyle::Secondary);
        boards->add_pressed_callback([]() { edit_title([]() { show_page(2); }); });
        Button* runs = title_ctx.create_element<Button>(row, "Speedrun Mode", now == 1 ? ButtonStyle::Warning : ButtonStyle::Secondary);
        runs->add_pressed_callback([]() { edit_title([]() { redraw(); show_page(21); }); });
    }
    void build(Element* root) {
        test_page = page(root);
        test_page->set_display(Display::None);
        heading(title_ctx, test_page, "DEBUG TESTS");
        tabs(test_page, 1);
        title_ctx.create_element<Label>(test_page, "A real speedrun of the minigames with a win rule of their own. Press one to take it out or put it back. No time is kept.", LabelStyle::Small);
        Element* grid = title_ctx.create_element<Element>(test_page);
        grid->set_display(Display::Flex);
        grid->set_flex_direction(FlexDirection::Row);
        grid->set_flex_wrap(FlexWrap::Wrap);
        grid->set_justify_content(JustifyContent::Center);
        grid->set_flex_shrink(0);
        grid->set_gap(10, Unit::Dp);
        grid->set_width(1640, Unit::Dp);
        grid->set_as_navigation_container(NavigationType::Auto);
        tour::tested.assign(tour::kCount + 1, false);
        for (int i = 0; i <= tour::kCount; i++) {
            if (!one_of(i)) continue;
            const auto& m = mpu_data::sMpuMinigames[i];
            tour::tested[i] = true;
            Button* b = title_ctx.create_element<Button>(grid, std::string(kGameTag[m.game]) + "  " + (i == tour::kCount ? std::string("Millennium Star (Boss)") : std::string(m.title)), m.game == 1 ? ButtonStyle::Primary : m.game == 2 ? ButtonStyle::Success : ButtonStyle::Secondary);
            b->set_width(400, Unit::Dp);
            b->set_label_size(24);
            b->add_pressed_callback([i]() { edit_title([i]() { tour::tested[i] = !tour::tested[i]; redraw(); }); });
            b->set_looked_at_callback([b, i](bool l) { tour::look(b, l, tour::tested[i]); });
            tiles.push_back({ b, i });
        }
        Element* row = flex(test_page, FlexDirection::Row, 12, NavigationType::Horizontal);
        for (const bool all : { true, false }) {
            Button* b = title_ctx.create_element<Button>(row, all ? "All" : "None", ButtonStyle::Secondary);
            b->add_pressed_callback([all]() { edit_title([all]() { for (const auto& [t, i] : tiles) tour::tested[i] = all; redraw(); }); });
        }
        level_button = title_ctx.create_element<Button>(row, "", ButtonStyle::Secondary);
        level_button->set_width(360, Unit::Dp);
        level_button->add_pressed_callback([]() { edit_title([]() { tour::level = (tour::level + 1) % 3; redraw(); }); });
        start_button = title_ctx.create_element<Button>(row, "", ButtonStyle::Primary);
        start_button->set_width(400, Unit::Dp);
        start_button->add_pressed_callback([]() { start(); });
        Button* back = title_ctx.create_element<Button>(row, "Back", ButtonStyle::Tertiary);
        back->add_pressed_callback([]() { edit_title([]() { show_page(0); }); });
        redraw();
    }
}
