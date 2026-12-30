// The speedrun's online leaderboard (ultimate_times.h). Over https alone, through Windows' own WinHTTP. What is sent is
// what the list shows: the name typed, the time, the character and which minigames; and only when the player says so.
#include "ultimate_times.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
#include "json/json.hpp"
#include "ultimate_linux.h"
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#endif

namespace {
    // Where leaderboard/worker.js runs, "https://...". Empty: there is none, and nothing of it is shown.
    constexpr const char* kServer = "https://mpu-times.fuzzyness.workers.dev";
    std::string server() {
        const char* lab = std::getenv("MPU_LAB_TIMES"); // tests: http://127.0.0.1:<port>
        return lab ? lab : kServer;
    }
    std::mutex lock;
    mpu_times::View now;
    std::atomic<int> number{ 0 }, asked{ 0 };

    void show(int mine, mpu_times::View v) {
        std::lock_guard g(lock);
        if (mine != asked) return; // (something else was asked for since)
        now = std::move(v);
        number++;
    }
#ifdef _WIN32
    // The answer to a GET, or with `body` to a POST. False if there is none or it isn't a good one.
    bool web(const std::string& url, const std::string* body, std::string& out, bool* busy = nullptr) {
        const std::wstring w(url.begin(), url.end());
        URL_COMPONENTS u{ sizeof(u) };
        wchar_t host[256] = {}, path[1024] = {};
        u.lpszHostName = host; u.dwHostNameLength = 255;
        u.lpszUrlPath = path; u.dwUrlPathLength = 1023;
        if (!WinHttpCrackUrl(w.c_str(), 0, 0, &u)) return false;
        const bool here = u.nScheme == INTERNET_SCHEME_HTTP && wcscmp(host, L"127.0.0.1") == 0 && std::getenv("MPU_LAB_TIMES") != nullptr;
        if (u.nScheme != INTERNET_SCHEME_HTTPS && !here) return false;
        struct Handle { HINTERNET h; ~Handle() { if (h) WinHttpCloseHandle(h); } operator HINTERNET() const { return h; } };
        Handle s{ WinHttpOpen(L"MarioPartyUltimate", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0) };
        if (!s) return false;
        WinHttpSetTimeouts(s, 8000, 8000, 10000, 10000);
        Handle c{ WinHttpConnect(s, host, u.nPort, 0) };
        if (!c) return false;
        Handle r{ WinHttpOpenRequest(c, body ? L"POST" : L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, here ? 0 : WINHTTP_FLAG_SECURE) };
        if (!r || !WinHttpSendRequest(r, body ? L"Content-Type: application/json\r\n" : WINHTTP_NO_ADDITIONAL_HEADERS, body ? DWORD(-1) : 0,
                body ? (void*)body->data() : WINHTTP_NO_REQUEST_DATA, body ? DWORD(body->size()) : 0, body ? DWORD(body->size()) : 0, 0) ||
            !WinHttpReceiveResponse(r, nullptr)) return false;
        DWORD code = 0, size = sizeof(code);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &size, nullptr);
        char b[4096];
        for (DWORD n = 0; WinHttpReadData(r, b, sizeof(b), &n) && n > 0; ) {
            out.append(b, n);
            if (out.size() > (1u << 16)) return false;
        }
        if (busy) *busy = code == 429;
        if (code != 200) fprintf(stderr, "[times] answer %lu\n", code);
        return code == 200;
    }
#else
    bool web(const std::string& url, const std::string* body, std::string& out, bool* busy = nullptr) {
        const long code = mpu_linux::fetch(url, "MarioPartyUltimate", body, std::getenv("MPU_LAB_TIMES") != nullptr, 10,
            [&](const char* p, size_t n, uint64_t) { out.append(p, n); return out.size() <= (1u << 16); });
        if (busy) *busy = code == 429;
        if (code != 200) fprintf(stderr, "[times] answer %ld\n", code);
        return code == 200;
    }
#endif
    std::string list_url(int games, int count, const std::string& name) {
        std::string q = server() + "/times?g=" + std::to_string(games) + "&n=" + std::to_string(count) + "&name=";
        for (unsigned char c : name) { char x[4]; snprintf(x, sizeof(x), "%%%02X", c); q += x; }
        return q;
    }
    // (Whatever the server says is shown in the game's letters only, and never longer than its place.)
    std::string plain(const std::string& s) {
        std::string t;
        for (char c : s) if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ' || c == '_' || c == '.' || c == '-') t += c;
        return t.substr(0, 12);
    }
    // The name filter. Digits stand for the letters they look like, what stands between letters is nothing, and a letter may
    // be held ("f_u-uu.c k"). WORDS are bad anywhere in a name; ALONE only as a word of their own, as they are in good ones.
    // (leaderboard/worker.js has the same.)
    const char* const WORDS[] = { "fuck", "fck", "phuck", "shit", "cunt", "bitch", "biatch", "nigg", "nigr", "faggot", "fagot", "retard", "whore", "slut", "pussy", "penis", "vagina", "dildo", "wanker", "bastard",
        "asshole", "arsehole", "blowjob", "handjob", "jizz", "porn", "hitler", "nazi", "tranny", "bollock", "molest", "pedoph", "paedo", "cocksuck", "motherf", "jackass", "dumbass",
        "clitor", "ejacul", "masturb", "killyour", "kkk", "beaner", "wetback", "titties", "boobs", "bukkake", "hentai" };
    const char* const ALONE[] = { "ass", "arse", "cum", "fag", "fags", "fuk", "fuks", "tit", "tits", "cock", "cocks", "dick", "dicks", "rape", "raped", "rapes", "raping", "rapist", "anal", "anus", "sex", "sexy",
        "kys", "hoe", "spic", "gook", "coon", "dyke", "homo", "prick", "semen", "boob", "nig", "nigs", "nigga", "isis", "negro", "slag", "piss", "jap", "japs", "wog", "milf", "poon",
        "wank", "heil", "kike", "chink", "paki", "pakis", "pedo", "twat", "twats" };
    std::string letters(const std::string& s, char one) {
        std::string t;
        for (char c : s) {
            if (c >= 'A' && c <= 'Z') c += 32;
            if (c >= '0' && c <= '9') c = c == '1' ? one : "o?zeasgtbg"[c - '0'];
            if (c >= 'a' && c <= 'z') t += c;
        }
        return t;
    }
    // The word begins at this letter, each of its letters there as often as in it or more. whole: and the name ends with it.
    bool word_at(const std::string& s, size_t at, const char* w, bool whole) {
        while (*w) {
            const char c = *w;
            size_t need = 0, have = 0;
            while (*w == c) w++, need++;
            while (at < s.size() && s[at] == c) at++, have++;
            if (have < need) return false;
        }
        return !whole || at == s.size();
    }
    bool bad_alone(std::string s, char one) {
        if (one == 'l' && !s.empty() && s.back() == '1') return false; // ("Ana 1")
        const std::string t = letters(s, one);
        while (!s.empty() && s.back() >= '0' && s.back() <= '9') s.pop_back(); // (a number after it)
        const std::string bare = letters(s, one);
        for (const char* w : ALONE) if (word_at(t, 0, w, true) || word_at(bare, 0, w, true)) return true;
        return false;
    }
    std::string shown_name(const std::string& s) { return mpu_times::name_ok(s) ? s : "Player"; }
    void work(int mine, int games, int count, std::string name, int ms, int chr) {
        mpu_times::View v;
        v.games = games; v.count = count; v.state = mpu_times::View::Failed;
        std::string got;
        if (ms > 0) {
            const std::string body = nlohmann::json{ { "g", games }, { "n", count }, { "ms", ms }, { "name", name }, { "chr", chr } }.dump();
            bool busy = false;
            if (!web(server() + "/add", &body, got, &busy)) {
                if (busy) v.state = mpu_times::View::Busy;
                return show(mine, v);
            }
            v.sent = true;
            got.clear();
        }
        if (!web(list_url(games, count, name), nullptr, got)) return show(mine, v);
        const auto j = nlohmann::json::parse(got, nullptr, false);
        try {
            if (!j.is_object() || !j.contains("times")) return show(mine, v);
            for (const auto& t : j["times"]) if (v.times.size() < 10) v.times.push_back({ shown_name(plain(t.value("name", std::string()))), t.value("ms", 0), t.value("chr", 0) & 7, t.value("day", 0) });
            v.all = j.value("all", 0); v.place = j.value("place", 0); v.ms = j.value("ms", 0);
            v.state = mpu_times::View::Here;
        } catch (const nlohmann::json::exception&) {
            v.times.clear();
        }
        show(mine, v);
    }
    void start(int games, int count, const std::string& name, int ms, int chr) {
        if (!mpu_times::can()) return;
        const int mine = ++asked;
        mpu_times::View v;
        v.games = games; v.count = count; v.state = mpu_times::View::Asking;
        show(mine, v);
        std::thread(work, mine, games, count, name, ms, chr).detach();
    }
}

namespace mpu_times {
    View view() { std::lock_guard g(lock); return now; }
    bool name_ok(const std::string& name) {
        for (const char one : { 'i', 'l' }) {
            const std::string all = letters(name, one);
            for (size_t k = 0; k < all.size(); k++) for (const char* w : WORDS) {
                if (word_at(all, k, w, false) && !(k >= 2 && w == std::string("shit") && all.compare(k - 1, 1, "o") == 0)) return false; // ("Yoshi T")
            }
            if (bad_alone(name, one)) return false;
            std::string word;
            for (size_t k = 0; k <= name.size(); k++) { // (words: at spaces, marks and where a capital follows a small letter)
                const char c = k < name.size() ? name[k] : ' ';
                const bool mark = c == ' ' || c == '_' || c == '.' || c == '-';
                if (mark || (c >= 'A' && c <= 'Z' && !word.empty() && word.back() >= 'a' && word.back() <= 'z')) {
                    if (bad_alone(word, one)) return false;
                    word.clear();
                }
                if (!mark) word += c;
            }
        }
        return true;
    }
    int changed() { return number; }
    bool can() { return !server().empty(); }
    void ask(int games, int count, const std::string& name) { start(games, count, name, 0, 0); }
    void send(int games, int count, const std::string& name, int ms, int chr) { if (ms > 0 && !name.empty() && name_ok(name)) start(games, count, name, ms, chr); }
}
