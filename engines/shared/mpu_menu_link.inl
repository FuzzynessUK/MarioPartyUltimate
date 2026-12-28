// The end of engines/*/src/game/ultimate_helper.cpp: Mario Party Ultimate's own menu and settings, for its helpers too.
// Escape (or a pad's menu button) here writes <handoff>/menu_open.txt and the game stands still: Mario Party Ultimate shows
// its menu in this window's place, then writes menu_done.txt. Its settings (settings.txt, and its controls.json) are taken
// then, and with each request: its src/game/ultimate_handoff.cpp, settings_out.
#include "SDL.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include <atomic>
#include <thread>
#include "recompui/config.h"
#include "recompinput/recompinput.h"
#include "recompinput/players.h"
#include "recompinput/profiles.h"

static std::atomic<bool> menu_there{ false };

void mpu_settings_in() {
    namespace c = recompui::config;
    static std::string last;
    static fs::file_time_type last_controls{};
    std::ifstream f(fs::path(mpu_helper_dir) / "settings.txt", std::ios::binary);
    if (!f) return;
    std::stringstream all;
    all << f.rdbuf();
    std::string line, controls;
    std::vector<std::string> players;
    std::istringstream in(all.str());
    while (std::getline(in, line)) {
        std::istringstream w(line);
        std::string what, option;
        std::getline(w, what, '\t');
        if (what == "controls") { std::getline(w, controls); continue; }
        if (what == "player") { std::getline(w, option); players.push_back(option); continue; }
        double value = 0;
        std::getline(w, option, '\t');
        if (!(w >> value)) continue;
        if (what == c::graphics::id && option == "2d") { // (each game's own name for it)
            for (auto [id, v] : { std::pair<const char*, double>{ "zoom_2d_backgrounds", value }, { "bg_zoom_2d", 1 - value } })
                if (c::get_config(what).has_option(id)) c::get_config(what).set_option_value(id, uint32_t(v));
            continue;
        }
        recomp::config::Config& of = c::get_config(what);
        if (!of.has_option(option)) continue;
        const auto now = of.get_option_value(option);
        if (std::holds_alternative<double>(now)) { if (std::get<double>(now) != value) of.set_option_value(option, value); }
        else if (std::holds_alternative<bool>(now)) { if (std::get<bool>(now) != (value != 0)) of.set_option_value(option, value != 0); }
        else if (std::holds_alternative<uint32_t>(now)) { if (std::get<uint32_t>(now) != uint32_t(value)) of.set_option_value(option, uint32_t(value)); }
    }
    std::error_code ec;
    const fs::path controls_file(std::u8string(controls.begin(), controls.end()));
    const auto stamp = controls.empty() ? fs::file_time_type{} : fs::last_write_time(controls_file, ec);
    if (all.str() == last && stamp == last_controls) return;
    last = all.str();
    last_controls = stamp;
    if (!controls.empty() && !ec) recompinput::profiles::load_controls_config(controls_file);
    // Who holds what: as assigned there, by each controller's place.
    namespace a = recompinput::playerassignment;
    if (!players.empty() || recompinput::players::get_number_of_assigned_players() > 0) {
        a::start();
        for (const std::string& p : players) {
            if (p == "keyboard") { a::add_keyboard_player(); continue; }
            for (int i = 0; i < SDL_NumJoysticks(); i++) {
                SDL_GameController* g = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
                const char* path = g != nullptr ? SDL_GameControllerPath(g) : nullptr;
                if (path == nullptr || p != path) continue;
                SDL_Event e{};
                e.type = SDL_CONTROLLERBUTTONDOWN;
                e.cbutton.which = SDL_JoystickGetDeviceInstanceID(i);
                a::process_sdl_event(&e);
                break;
            }
        }
        a::commit_player_assignment();
    }
    fprintf(stderr, "[ultimate] settings taken: volume %g, rumble %g, %zu players assigned\n", c::sound::get_main_volume(), c::general::get_rumble_strength(), recompinput::players::get_number_of_assigned_players());
}

// Each time the game reads a controller (its thread): while the menu is up there it stands still. (In a match nobody's
// game may wait: it goes on, with nothing pressed here.) Returns whether the menu is up.
bool mpu_menu_wait() {
    if (!menu_there) return false;
    const fs::path done = fs::path(mpu_helper_dir) / "menu_done.txt";
    std::error_code ec;
    do {
        if (fs::exists(done, ec)) {
            fs::remove(done, ec);
            mpu_settings_in();
            menu_there = false;
            return false;
        }
        if (!mpu_in_match()) std::this_thread::sleep_for(std::chrono::milliseconds(8));
    } while (!mpu_in_match());
    return true;
}

void mpu_menu_link() { // config.cpp
    if (mpu_helper_dir.empty()) return;
    recompui::config::set_open_instead([]() {
        if (menu_there || current_id < 0) return;
        std::error_code ec;
        fs::remove(fs::path(mpu_helper_dir) / "menu_done.txt", ec);
        menu_there = true;
#ifdef _WIN32
        AllowSetForegroundWindow(ASFW_ANY);
#endif
        std::ofstream(fs::path(mpu_helper_dir) / "menu_open.txt", std::ios::trunc) << current_id << "\n";
    }, []() { return menu_there.load(); });
}
