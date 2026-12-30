// The start page (part of ultimate_ui.cpp): Ultimate's look, the three games' ROMs with a tick or a button to choose the file,
// then Play. RecompFrontend's own launcher stays under it, unused. With Mario Party 3's ROM there it is only the picture while
// the game starts (main.cpp starts it at once; --start-page shows it all the same): the title screen's Game ROMs page has the
// other two then, which a new start joins on.

namespace launcher {
    std::u8string game_id;
    std::string mod_id;
    Element* page = nullptr;
    Button* play = nullptr;
    Label* line = nullptr;
    struct Rom { Element* card; Label* state; Button* choose; } roms[4] = {};
    const char* const kNames[4] = { "", "Mario Party", "Mario Party 2", "Mario Party 3" };
    bool has(int game) {
        static const bool none = std::getenv("MPU_LAB_NOROMS") != nullptr; // tests: a first start's page
        return !none && (game == 3 ? recomp::is_rom_valid(game_id) : mpu_has_rom(game));
    }
    bool wrong3 = false; // a file chosen for Mario Party 3 that wasn't it
    bool is_wrong(int game) { return game == 3 ? wrong3 && !has(3) : !mpu_rom_wrong(game).empty(); }
    void show_rom(Rom& r, bool on, bool bad = false) {
        r.state->set_text(on ? "Ready" : bad ? "Wrong ROM" : "Not found");
        r.state->set_color(on ? Color{ 130, 245, 130, 255 } : bad ? Color{ 255, 110, 100, 255 } : Color{ 255, 190, 90, 255 });
        if (r.choose == nullptr) return;
        r.choose->set_text(words(on ? "Change" : "Choose ROM"));
        r.choose->apply_button_style(on ? ButtonStyle::Tertiary : ButtonStyle::Warning);
    }
    // The three games' cards.
    void build_cards(ContextId& ctx, Element* parent, Rom* list, void (*press)(int)) {
        for (int g = 1; g < 4; g++) {
            Element* c = list[g].card = ctx.create_element<Element>(parent);
            c->set_display(Display::Flex);
            c->set_flex_direction(FlexDirection::Column);
            c->set_align_items(AlignItems::Center);
            c->set_width(310, Unit::Dp);
            c->set_padding(14, Unit::Dp);
            c->set_gap(8, Unit::Dp);
            c->set_class("mpu-card");
            c->set_class("mpu-p" + std::to_string(g == 1 ? 1 : g == 2 ? 4 : 2));
            ctx.create_element<Label>(c, kNames[g], LabelStyle::Normal);
            list[g].state = ctx.create_element<Label>(c, "", LabelStyle::Small);
            list[g].choose = ctx.create_element<Button>(c, "", ButtonStyle::Tertiary, ButtonSize::Medium);
            list[g].choose->set_width(230, Unit::Dp);
            list[g].choose->add_pressed_callback([g, press]() { press(g); });
        }
    }
    std::string not_that(int game, const std::filesystem::path& path) {
        const std::string why = mpu_rom_problem(game, path);
        return why.empty() ? std::string("That file isn't the USA version of ") + kNames[game] + "." : why;
    }
    void refresh(std::string said) {
        const bool stop = is_wrong(1) || is_wrong(2), can = has(3) && !stop, all = can && has(1) && has(2);
        for (int g = 1; g < 4; g++) show_rom(roms[g], has(g), is_wrong(g));
        if (said.empty() && stop) said = mpu_rom_wrong(is_wrong(1) ? 1 : 2);
        play->set_enabled(can);
        line->set_text(!said.empty() ? said : !can ? "Choose your Mario Party 3 (USA) ROM to start." :
            !all ? "You can play now. The missing game's boards and minigames are left out until you choose its ROM." : "All three games are ready.");
    }
    void start() {
        recompui::update_game_mod_id(mod_id);
        recomp::start_game(game_id, {});
        recompui::hide_all_contexts();
    }
    void chosen(int game, const std::filesystem::path& path) {
        const bool before = has(game);
        bool good = game == 3 ? recomp::select_rom(path, game_id) == recomp::RomValidationError::Good : mpu_choose_rom(game, path);
        if (good && game == 3) { // (it is stored: the list of valid ones is only made by looking again)
            recomp::check_all_stored_roms();
            good = has(3);
        }
        Skin skin;
        ContextId ctx = recompui::get_launcher_context_id();
        in_context(ctx, [&]() {
            if (game == 3) wrong3 = !good;
            refresh(good ? "" : not_that(game, path) + (before ? " The one you had is kept." : ""));
            if (good && has(3) && !is_wrong(1) && !is_wrong(2)) play->focus();
        });
        fprintf(stderr, "[ultimate] Mario Party %d's ROM chosen: %s; there now: %d%d%d\n", game, good ? "good" : "no", has(1), has(2), has(3));
        if (good && has(1) && has(2) && has(3)) start(); // (nothing more to ask)
    }
    void choose(int game) {
        static const char* const lab = std::getenv("MPU_LAB_CHOOSE"); // tests: a folder with mp1.z64, mp2.z64, mp3.z64 in place of the dialog
        if (lab != nullptr) return chosen(game, std::filesystem::path(lab) / ("mp" + std::to_string(game) + ".z64"));
        recompui::file::open_file_dialog([game](bool ok, const std::filesystem::path& path) { if (ok) chosen(game, path); });
    }

    // The title screen's Game ROMs page.
    Element* roms_page = nullptr;
    Button* roms_back = nullptr;
    Button* roms_add = nullptr;
    Label* roms_line = nullptr;
    Rom shown[4] = {};
    bool roms_new = false;
    void refresh_roms(const std::string& said) {
        show_rom(shown[1], has(1), is_wrong(1));
        show_rom(shown[2], has(2), is_wrong(2));
        show_rom(shown[3], true);
        roms_add->set_display(roms_new ? Display::Flex : Display::None);
        roms_line->set_text(!said.empty() ? said : roms_new ? "The game starts again to add it." :
            has(1) && has(2) ? "All three games are ready." : "Choose a missing game's ROM (USA) to add its boards and minigames.");
    }
    void chosen_there(int game, const std::filesystem::path& path) {
        // (Mario Party 3's is in use: the same one is stored again, nothing to start again for)
        const bool good = game == 3 ? recomp::select_rom(path, game_id) == recomp::RomValidationError::Good : mpu_choose_rom(game, path);
        roms_new |= good && game != 3;
        fprintf(stderr, "[ultimate] Game ROMs: Mario Party %d's chosen: %s\n", game, good ? "good" : "no");
        edit_title([&]() {
            refresh_roms(!good ? not_that(game, path) + (has(game) ? " The one you had is kept." : "") : game == 3 && !roms_new ? "Mario Party 3's ROM is ready." : "");
            if (good && roms_new) roms_add->focus();
        });
    }
    void choose_there(int game) {
        if (const char* lab = std::getenv("MPU_LAB_CHOOSE")) return chosen_there(game, std::filesystem::path(lab) / ("mp" + std::to_string(game) + ".z64")); // tests
        recompui::file::open_file_dialog([game](bool ok, const std::filesystem::path& path) { if (ok) chosen_there(game, path); });
    }
    void build_roms(Element* root) {
        roms_page = ::page(root);
        roms_page->set_display(Display::None);
        Element* in = option_box(roms_page, 20);
        build_cards(title_ctx, flex(in, FlexDirection::Row, 16, NavigationType::Horizontal), shown, choose_there);
        roms_line = title_ctx.create_element<Label>(in, "", LabelStyle::Small);
        roms_add = title_ctx.create_element<Button>(in, "Restart Now", ButtonStyle::Primary);
        roms_add->set_width(480, Unit::Dp);
        roms_add->add_pressed_callback([]() { mpu_restart(false); });
        roms_back = title_ctx.create_element<Button>(roms_page, "Back", ButtonStyle::Tertiary);
        roms_back->add_pressed_callback([]() { edit_title([]() { show_page(0); }); });
        refresh_roms("");
    }
    void settings(const std::string& tab) {
        recompui::update_game_mod_id(mod_id);
        mpu_settings_open(tab);
    }
    void build(LauncherMenu* menu, bool starting) {
        Skin skin;
        ContextId ctx = get_current_context();
        load_menu_art();
        menu->remove_default_title();
        page = ctx.create_element<Element>(menu);
        page->set_display(Display::Flex);
        page->set_position(Position::Absolute);
        page->set_top(0); page->set_left(0); page->set_right(0); page->set_bottom(0);
        page->set_flex_direction(FlexDirection::Column);
        page->set_align_items(AlignItems::Center);
        page->set_justify_content(JustifyContent::Center);
        page->set_gap(20, Unit::Dp);
        dress(page, 0);
        Image* logo = ctx.create_element<Image>(page, "?/mpu_logo");
        logo->set_width(753, Unit::Dp);
        logo->set_height(512, Unit::Dp);
        logo->set_flex_shrink(0);
        if (starting) return; // (the picture alone, for the moment before the game's first)
        const auto row = [&](float gap) {
            Element* e = ctx.create_element<Element>(page);
            e->set_display(Display::Flex);
            e->set_flex_direction(FlexDirection::Row);
            e->set_justify_content(JustifyContent::Center);
            e->set_gap(gap, Unit::Dp);
            e->set_as_navigation_container(NavigationType::Horizontal);
            return e;
        };
        build_cards(ctx, row(16), roms, choose);
        line = ctx.create_element<Label>(page, "", LabelStyle::Small);
        play = ctx.create_element<Button>(page, "Play!", ButtonStyle::Primary);
        play->set_width(480, Unit::Dp);
        play->add_pressed_callback(start);
        Element* last = row(12);
        if (std::getenv("MPU_LAB_CHOOSE") != nullptr) std::thread([]() { // tests: all three chosen, Mario Party 3's first
            for (const int g : { 3, 1, 2 }) std::this_thread::sleep_for(std::chrono::seconds(3)), choose(g);
        }).detach();
        const auto item = [&](const char* text, void (*press)()) {
            Button* b = ctx.create_element<Button>(last, text, ButtonStyle::Secondary, ButtonSize::Medium);
            b->set_min_width(150, Unit::Dp);
            b->add_pressed_callback(press);
            return b;
        };
        item("Controls", []() { settings(recompui::config::controls::id); });
        item("Graphics", []() { settings(recompui::config::graphics::id); });
        item("Sound", []() { settings(recompui::config::sound::id); });
        item("Mods", []() { settings(recompui::config::mods::id); });
        item("Exit", []() { ultramodern::quit(); });
        refresh("");
        ctx.set_autofocus_element(!has(3) ? roms[3].choose : is_wrong(1) ? roms[1].choose : is_wrong(2) ? roms[2].choose : play);
    }
}
