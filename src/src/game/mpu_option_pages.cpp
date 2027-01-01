// What the pages inside Mario Party 3's party setup ask of the options (patches/mpu_option_page.c, Fase 2d, docs/fase2):
// which tabs there are, the rows of each, their names and choices in MP3's own text, and a row's value turned. The rows
// are the options of the tab's group in mpu_options.def, in Board Changes' order, and everything said of them is
// mpu_option_catalog.cpp's, so the mouse menu and these pages name them alike; a value is set in the options' store,
// where the mouse menu reads it too.

#include "recomp.h"
#include "librecomp/helpers.hpp"

#include <string>
#include <vector>

#include "mpu_option_catalog.h"
#include "mpu_options.h"

bool mpu_setup_active(); // ultimate_ui.cpp: MP3's setup opened by the title's Party (in game)

namespace {
    using mpu_opts::Group;
    using mpu_opts::Id;

    // The groups, a tab each, in the mouse menu's Board Changes' order (D7: all six, three shown at a time).
    const Group kTabs[] = { Group::MINIGAMES, Group::ITEMS, Group::SPACES, Group::MP1_BOARDS, Group::MP2_BOARDS, Group::MP3_BOARDS };

    const char* tab_name(Group g) {
        switch (g) {
            case Group::MINIGAMES: return "Minigames";
            case Group::ITEMS: return "Items";
            case Group::SPACES: return "Spaces";
            case Group::MP1_BOARDS: return "MP1 Boards";
            case Group::MP2_BOARDS: return "MP2 Boards";
            case Group::MP3_BOARDS: return "MP3 Boards";
            default: return "";
        }
    }

    std::vector<Id> rows(Group g) {
        std::vector<Id> out;
        for (const mpu_catalog::Entry& e : mpu_catalog::all()) {
            const mpu_opts::Info& i = mpu_opts::info(e.id);
            if (i.group == g && i.where == mpu_opts::Where::IN_GAME) out.push_back(e.id);
        }
        return out;
    }

    int mp3_text(uint8_t* rdram, gpr out, int size, const std::string& text);

    // What a row does, for the line at the bottom: its text's first sentence (the whole text is the mouse menu's).
    std::string first_sentence(const char* about) {
        const std::string s = about;
        const size_t end = s.find(". ");
        return end == std::string::npos ? s : s.substr(0, end + 1);
    }

    // A row's name where its whole name doesn't fit beside Trinity's ON or OFF switch (the line at the bottom still says
    // what it does); its name where it has none shorter.
    std::string short_name(Id id, const std::string& name) {
        switch (id) {
            case mpu_opts::ITEM_ONEP: return "MP1 1-Player on Item Wheel";
            default: return name;
        }
    }

    bool valid_id(int id) { return id >= 0 && id < mpu_opts::COUNT && mpu_catalog::find(Id(id)) != nullptr; }
}

// A character's code in MP3's font, where it isn't its ASCII one (the same places online_room.cpp's letters are read
// from). ASCII '+' (0x2B) is one of the font's pictures, not a plus.
static char mp3_code(char c) {
    switch (c) {
    case '+': return '\x3C';
    case '-': return '\x3D';
    case '"': return '\x5B';
    case '\'': return '\x5C';
    case '(': return '\x5D';
    case ')': return '\x5E';
    case '/': return '\x5F';
    case ':': return '\x7B';
    case '%': return '\x7C';
    case '&': return '\x7E';
    case ',': return '\x82';
    case '.': return '\x85';
    case '_': return '\x86';
    case '!': return '\xC2';
    case '?': return '\xC3';
    default: return c;
    }
}

// A text as MP3 writes one: its start (0x0B), the letters, the characters with a code of their own in the font at it
// (mp3_code), then 0, at out in RDRAM. What doesn't fit `size` is left out. Its length. (ultimate_ui.cpp's board select
// names its boards with it too.)
int mpu_mp3_text(uint8_t* rdram, gpr out, int size, const std::string& text) {
    std::string s = "\x0B";
    for (char c : text) s += mp3_code(c);
    if ((int)s.size() >= size) s.resize(size > 0 ? size - 1 : 0);
    for (size_t i = 0; i < s.size(); i++) MEM_B(i, out) = (int8_t)s[i];
    if (size > 0) MEM_B(s.size(), out) = 0;
    return (int)s.size();
}

namespace {
    int mp3_text(uint8_t* rdram, gpr out, int size, const std::string& text) { return mpu_mp3_text(rdram, out, size, text); }
}

// mpu_page_open(): 1 when the pages are to be shown after Bonus (the setup is the title's Party (in game)), else 0.
extern "C" void mpu_page_open(uint8_t* rdram, recomp_context* ctx) {
    ctx->r2 = mpu_setup_active() ? 1 : 0;
}

// mpu_page_tabs(s32* out, s32 most): the tabs' groups, how many.
extern "C" void mpu_page_tabs(uint8_t* rdram, recomp_context* ctx) {
    const gpr out = ctx->r4;
    const int most = (int32_t)ctx->r5;
    int n = 0;
    for (Group g : kTabs) if (n < most) MEM_W(4 * n++, out) = (int32_t)g;
    ctx->r2 = n;
}

// mpu_page_tab_name(s32 group, char* out, s32 size): the tab's name, in MP3's text.
extern "C" void mpu_page_tab_name(uint8_t* rdram, recomp_context* ctx) {
    ctx->r2 = mp3_text(rdram, ctx->r5, (int32_t)ctx->r6, tab_name(Group((int32_t)ctx->r4)));
}

// mpu_page_rows(s32 group, s32* out, s32 most): the rows' options, how many.
extern "C" void mpu_page_rows(uint8_t* rdram, recomp_context* ctx) {
    const std::vector<Id> r = rows(Group((int32_t)ctx->r4));
    const gpr out = ctx->r5;
    const int most = (int32_t)ctx->r6;
    int n = 0;
    for (Id id : r) if (n < most) MEM_W(4 * n++, out) = (int32_t)id;
    ctx->r2 = n;
}

// mpu_page_text(s32 id, s32 what, char* out, s32 size): a row's name (what 0), its value's text (1), what it does (2), or
// its shorter name, beside a switch (3),
// in MP3's text; its length.
extern "C" void mpu_page_text(uint8_t* rdram, recomp_context* ctx) {
    const int id = (int32_t)ctx->r4, what = (int32_t)ctx->r5;
    const gpr out = ctx->r6;
    const int size = (int32_t)ctx->r7;
    std::string text;
    if (valid_id(id)) {
        const mpu_catalog::Entry& e = *mpu_catalog::find(Id(id));
        text = what == 3 ? short_name(Id(id), e.name) : what == 0 ? e.name : what == 1 ? mpu_catalog::choice_text(Id(id), mpu_opts::ref(Id(id)).load()) : first_sentence(e.about);
    }
    ctx->r2 = mp3_text(rdram, out, size, text);
}

// mpu_page_step(s32 id, s32 step): the row's choice before (step -1) or after (1) the one it has, around the ends, in the
// order the screens show them; set in the store. The value it has now.
extern "C" void mpu_page_step(uint8_t* rdram, recomp_context* ctx) {
    const int id = (int32_t)ctx->r4, step = (int32_t)ctx->r5 < 0 ? -1 : 1;
    if (!valid_id(id)) { ctx->r2 = 0; return; }
    const mpu_catalog::Choices& c = mpu_catalog::find(Id(id))->choices;
    std::atomic<int>& value = mpu_opts::ref(Id(id));
    int at = 0;
    for (size_t i = 0; i < c.size(); i++) if (c[i].first == value.load()) at = (int)i;
    if (Id(id) == mpu_opts::DUELS && value.load() == 1) at = 0; // (1 was "all", in parties from before)
    const int next = c[(at + step + (int)c.size()) % (int)c.size()].first;
    if (mpu_opts::allows(Id(id), next)) value = next;
    ctx->r2 = value.load();
}

// mpu_page_has_list(s32 id): 1 where A on the row opens a list (the Item Pool's Custom items, Fase 3), else 0.
extern "C" void mpu_page_has_list(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = (int32_t)ctx->r4 == (int32_t)mpu_opts::POOL ? 1 : 0;
}

// mpu_page_toggle(s32 id): whether the row is turned on or off alone (its choices "Off" and "On", shown as Trinity's ON
// and OFF switch, D7): 1 on, 0 off; -1 for a row of other choices (shown as its choice's text between arrows).
extern "C" void mpu_page_toggle(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    const int id = (int32_t)ctx->r4;
    ctx->r2 = (gpr)(int64_t)-1;
    if (!valid_id(id)) return;
    const mpu_catalog::Choices& c = mpu_catalog::find(Id(id))->choices;
    if (c.size() != 2) return;
    int off = -1, on = -1;
    for (const auto& [value, text] : c) {
        if (std::string(text) == "Off") off = value;
        else if (std::string(text) == "On") on = value;
    }
    if (off < 0 || on < 0) return;
    ctx->r2 = mpu_opts::ref(Id(id)).load() == on ? 1 : 0;
}
