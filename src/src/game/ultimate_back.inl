// The menus' moving background: stars, rings and MP3's dice (from the player's ROM) keep coming out of the middle of the rays,
// growing on their way, and the rays turn slowly. The pictures are tools/art/back_art.py's. Every frame changes nothing but
// each piece's transform and opacity, so nothing is laid out again.
namespace moving {
    constexpr int kPieces = 60;
    struct Piece { Element* e; float size, angle, start, turn, bright, lit; };
    float part(float v) { return v - std::floor(v); }
    class Hand : public Element {
    public:
        Hand(ResourceId rid, Element* parent) : Element(rid, parent, Events(EventType::Update)) {}
        std::vector<Piece> pieces;
        Element* rays = nullptr;
        Element* root = nullptr;
    protected:
        void process_event(const Event& e) override {
            if (e.type != EventType::Update) return;
            queue_update();
            const float ch = root->get_client_height(), cw = root->get_client_width();
            if (ch <= 0.0f || cw <= 0.0f) return;
            static const auto from = std::chrono::steady_clock::now(); // (every screen's the same: going from one to another doesn't jump)
            const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
            const float H = 1080.0f, W = H * cw / ch; // (dp)
            rays->set_rotation(float(std::fmod(t * 3.0, 360.0)));
            for (Piece& p : pieces) {
                const float u = float(std::fmod(p.start + t * 0.060, 1.0)), away = 180.0f + u * std::max(W, H) * 0.62f, scale = 0.35f + 0.85f * u;
                p.e->set_translate_2D(W * 0.5f + std::cos(p.angle) * away - p.size / 2, H * 0.42f + std::sin(p.angle) * away - p.size / 2);
                p.e->set_rotation(float(std::fmod((p.turn - 0.5) * 70.0 + (p.turn < 0.5f ? -18.0 : 18.0) * t, 360.0)));
                p.e->set_scale_2D(scale, scale);
                const float lit = std::min(1.0f, u * 4.0f);
                if (lit != p.lit) p.e->set_opacity((p.lit = lit) * p.bright);
            }
        }
        std::string_view get_type_name() override { return "MpuMovingBack"; }
    };
    void build(ContextId& ctx, Element* root) {
        Hand* hand = ctx.create_element<Hand>(root);
        hand->root = root;
        hand->set_position(Position::Absolute);
        const auto picture = [&](const std::string& name, float size) {
            Image* i = ctx.create_element<Image>(root, name);
            i->set_class("mpu-moving");
            i->set_position(Position::Absolute);
            i->set_left(0, Unit::Dp);
            i->set_top(0, Unit::Dp);
            i->set_width(size, Unit::Dp);
            i->set_height(size, Unit::Dp);
            i->set_pointer_events(PointerEvents::None);
            return i;
        };
        Image* r = picture("?/mpu_rays", 2600);
        r->set_left(50, Unit::Percent);
        r->set_top(42, Unit::Percent);
        r->set_margin_left(-1300, Unit::Dp);
        r->set_margin_top(-1300, Unit::Dp);
        hand->rays = r;
        for (int k = 0; k < kPieces; k++) {
            const bool die = k % 3 == 0 && dice_there; // (none before the ROM is there)
            const float d = part(0.29f + k * 0.4142136f), big = d * d; // (many small ones, a few large)
            const float size = die ? 54.0f + 116.0f * big : k % 3 == 1 ? 46.0f + 124.0f * big : 32.0f + 88.0f * big;
            Image* i = picture(die ? "?/mpu_dice_" + std::to_string(k / 3 % 4) : k % 3 == 1 ? "?/mpu_shape_star" : "?/mpu_shape_ring", size);
            hand->pieces.push_back({ i, size, part(0.13f + k * 0.7548777f) * 6.2831853f, part(0.37f + k * 0.5698403f), part(0.71f + k * 0.6180340f), die ? 0.30f : 0.21f, -1.0f });
        }
        hand->queue_update();
    }
}
