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
            for (const auto& t : j["times"]) if (v.times.size() < 10) v.times.push_back({ plain(t.value("name", std::string())), t.value("ms", 0), t.value("chr", 0) & 7, t.value("day", 0) });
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
    int changed() { return number; }
    bool can() { return !server().empty(); }
    void ask(int games, int count, const std::string& name) { start(games, count, name, 0, 0); }
    void send(int games, int count, const std::string& name, int ms, int chr) { if (ms > 0 && !name.empty()) start(games, count, name, ms, chr); }
}
