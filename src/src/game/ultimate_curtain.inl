// The stage curtains beside Game Guy's Roulette, Lucky 7 and Magic Boxes in a window wider than 4:3 (part of ultimate_ui.cpp):
// their picture is held whole at 4:3 (patches/widescreen.c's held_scenes), and what it shows can't go on past its sides without
// the same lamps and stars twice. Over the picture and under the clock and the counters; it takes no input.
namespace curtain {
    ContextId ctx = ContextId::null();
    Image* side[2] = {};
    int shown = 0; // the scene it is there for
    void build() {
        load_menu_art();
        ContextId prev = try_close_current_context();
        ctx = create_context();
        ctx.open();
        ctx.set_captures_input(false);
        ctx.set_captures_mouse(false);
        for (int k = 0; k < 2; k++) {
            Element* box = ctx.create_element<Element>(ctx.get_root_element());
            box->set_position(Position::Absolute);
            box->set_top(0);
            box->set_bottom(0);
            // From the window's side to 719 of 1080ths of its height from its middle: 4:3's side, a line over it.
            if (k == 0) box->set_left(0), box->set_right(50, Unit::Percent), box->set_margin_right(719, Unit::Dp);
            else box->set_right(0), box->set_left(50, Unit::Percent), box->set_margin_left(719, Unit::Dp);
            box->set_overflow(Overflow::Hidden);
            box->set_pointer_events(PointerEvents::None);
            side[k] = ctx.create_element<Image>(box, k == 0 ? "?/mpu_curtain_red" : "?/mpu_curtain_red_r");
            side[k]->set_width(100, Unit::Percent);
            side[k]->set_height(100, Unit::Percent);
        }
        ctx.close();
        if (prev != ContextId::null()) prev.open();
    }
    // Each game frame, on the game's thread.
    void frame(uint8_t* rdram) {
        const int32_t ov = MEM_W(0, (gpr)(int32_t)0x800CE200); // omovl
        const int now = ov >= 0x42 && ov <= 0x44 && ultramodern::renderer::get_graphics_config().ar_option != ultramodern::renderer::AspectRatio::Original ? ov : 0;
        if (now == shown) return;
        shown = now;
        if (now == 0) { if (is_context_shown(ctx)) hide_context(ctx); return; }
        if (ctx == ContextId::null()) build();
        ContextId prev = try_close_current_context();
        ctx.open();
        side[0]->set_src(now == 0x44 ? "?/mpu_curtain_purple" : "?/mpu_curtain_red");
        side[1]->set_src(now == 0x44 ? "?/mpu_curtain_purple_r" : "?/mpu_curtain_red_r");
        ctx.close();
        if (prev != ContextId::null()) prev.open();
        if (!is_context_shown(ctx)) show_context(ctx, "");
        if (run::ctx != ContextId::null() && is_context_shown(run::ctx)) hide_context(run::ctx), show_context(run::ctx, ""); // (the clock, over them)
        stats_line::follow();
    }
}
