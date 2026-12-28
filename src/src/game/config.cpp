// The settings: RecompFrontend's General, Controls, Graphics, Sound and Mods tabs, with its default bindings. Its own
// Graphics options carry what a recomp needs: Resolution and MS Anti-Aliasing (high resolution), Framerate
// (interpolation to the display's rate) and Aspect Ratio and HUD Placement (widescreen). The General tab ends with the
// board's options, Board Movement and Map Scrolling, which lib/mario-party-engine's src/board_options.cpp words and
// us.toml hooks, then Character Models (src/character_models.cpp in the engine;
// src/game/character_models.cpp swaps the models) and Message Box Text (src/window_text.cpp in the engine;
// patches/window_text.c hides the text). The Graphics tab ends with Input Lag
// (src/input_lag.cpp in the engine), Console Grain (src/console_grain.cpp in the engine: the console's dither noise,
// off by default) and 2D Backgrounds.

#include <filesystem>

#include "recomp.h"
#include "recompui/config.h"
#include "util/file.h"
#include "../../lib/mario-party-engine/src/character_models.h"
#include "../../lib/mario-party-engine/src/console_grain.h"
#include "../../lib/mario-party-engine/src/input_lag.h"
#include "../../lib/mario-party-engine/src/texture_filter.h"
#include "../../lib/mario-party-engine/src/window_text.h"
#include "marioparty3.h"
#include "recompui/renderer.h"

void mpu_settings_menu(); // ultimate_places.inl: the settings in Ultimate's look, in the place of RecompFrontend's


namespace {
    enum class Bg2DMode {
        ZoomToFill,
        Original4x3,
        OptionCount
    };
    const std::vector<recomp::config::ConfigOptionEnumOption> bg_2d_options = {
        {Bg2DMode::ZoomToFill, "ZoomToFill", "Zoom to Fill"},
        {Bg2DMode::Original4x3, "Original4x3", "4:3"},
    };
    const std::string bg_2d_option = "bg_2d_mode";
}

bool mpu_online(); // (ultimate_online.cpp)
extern "C" void recomp_bg_zoom_2d(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    auto value = recompui::config::get_graphics_config().get_option_value(bg_2d_option);
    // (in a match everyone's pictures are zoomed: where the numbers over the players are is game memory)
    ctx->r2 = (mpu_online() || static_cast<Bg2DMode>(std::get<uint32_t>(value)) == Bg2DMode::ZoomToFill) ? 1 : 0;
}

// recomp_texture_filter_original(): whether Texture Filtering is Original rather than Nearest (the seas of MP1's and MP2's
// minigames, engines/mp1|mp2/patches/sea_filter.c).
extern "C" void recomp_texture_filter_original(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    auto value = recompui::config::get_graphics_config().get_option_value(recompui::config::graphics::options::tf_option);
    ctx->r2 = (static_cast<recompui::renderer::TextureFilter>(std::get<uint32_t>(value)) ==
               recompui::renderer::TextureFilter::Original) ? 1 : 0;
}

void marioparty::init_config() {
    std::filesystem::path app_dir = recompui::file::get_app_folder_path();
    if (!app_dir.empty()) {
        std::filesystem::create_directories(app_dir);
    }

    recompui::config::GeneralTabOptions general_options{};
    general_options.has_rumble_strength = true;
    general_options.has_gyro_sensitivity = true;
    general_options.has_mouse_sensitivity = true;
    recomp::config::Config& general = recompui::config::create_general_tab(general_options);
    // (Board Movement and Map Scrolling are among the title screen's Game Options: ultimate_ui.cpp's speeds)
    mp_character_models::add(general);
    mp_window_text::add(general);
    recompui::config::create_controls_tab();
    recomp::config::Config& graphics = recompui::config::create_graphics_tab();
    mp_texture_filter::default_nearest(graphics);
    mp_input_lag::add(graphics);
    mp_console_grain::add(graphics);
    graphics.add_enum_option(
        bg_2d_option,
        "2D Backgrounds",
        "How 320x240 2D backgrounds (board events and intros) are displayed in widescreen.<br/>"
        "<b>Zoom to Fill:</b> zooms 2D backgrounds to fill the widescreen viewport. "
        "<b>4:3:</b> keeps original 4:3 pillarboxing.",
        bg_2d_options,
        Bg2DMode::ZoomToFill
    );
    recompui::config::create_sound_tab();
    recompui::config::create_mods_tab();
    recompui::config::finalize();
    mpu_settings_menu();
}
