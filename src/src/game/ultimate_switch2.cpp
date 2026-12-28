// Mario Party Ultimate: the Switch 2's Pro Controller (USB 057E:2069) and GameCube controller (057E:2073), on a cable.
//
// SDL 2 doesn't know them: they say nothing until they are told to start, over a USB interface of their own beside the
// HID one their reports then come from. How that goes (the commands, the calibration, what a report holds, the rumble)
// is from SDL 3's src/joystick/hidapi/SDL_hidapi_switch2.c, altered here:
//   Simple DirectMedia Layer, Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>, zlib licence
//   Code and logic contributed by Valve Corporation under the SDL zlib license.
// SDL 3 goes through libusb; this uses Windows' own WinUSB. Without a cable (Bluetooth) they aren't supported there either.
//
// Each becomes an SDL controller, as ultimate_gamecube.cpp's do.
#include "ultimate_switch2.h"

#ifndef _WIN32
void mpu_switch2::start() {}
void mpu_switch2::update() {}
void mpu_switch2::stop() {}
bool mpu_switch2::gamecube(int) { return false; }
std::string mpu_switch2::status() { return {}; }
#else
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <initguid.h>
#include <devpkey.h>
#include <cfgmgr32.h>
#include <winusb.h>
#include <hidsdi.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "SDL.h"
#include "recompinput/players.h"
#include "recompui/config.h"

namespace {
    constexpr int kPads = 4;
    constexpr int kPro = 0x2069, kGameCube = 0x2073;
    using Clock = std::chrono::steady_clock;

    struct Axis { int rest = 0, up = 0, down = 0; }; // up, down: how far it goes from its rest
    struct Pad {
        std::atomic<bool> used = false;       // a thread has it
        std::atomic<bool> on = false;         // its reports come
        std::atomic<int> product = 0;
        std::atomic<int> shake = 0;           // 0-65535
        std::atomic<int> player = -1;         // for its lights
        std::wstring id;                      // the USB interface's (the looking thread's alone)
        std::thread thread;
        std::mutex mutex;                     // the rest
        std::array<uint8_t, 16> report{};
        Axis axes[4];                         // left x, y, right x, y
        int trigger_rest[2] = {};
    };
    Pad pads[kPads];
    // What went wrong with the last one that didn't start, for the line on the Controls page.
    enum class Trouble { None, NoDriver, InUse, NoAnswer, NoReports };
    std::atomic<Trouble> trouble = Trouble::None;
    std::atomic<int> detail = 0;          // with it: Windows' error, or what else is told below
    std::atomic<bool> by_steam = false;   // started through Steam Input, which shows SDL its own controller for it
    std::atomic<bool> running = false;
    std::thread looker;
    SDL_JoystickID ids[kPads] = { -1, -1, -1, -1 }; // (the main thread's alone)

    void nap(int ms) {
        for (; ms > 0 && running; ms -= 50) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    // --- Finding ---
    std::vector<std::wstring> split(const std::vector<wchar_t>& list) {
        std::vector<std::wstring> all;
        for (const wchar_t* s = list.data(); *s; s += wcslen(s) + 1) all.emplace_back(s);
        return all;
    }
    // The interfaces they are started over, that are plugged in.
    std::vector<std::wstring> plugged_in(int product, const wchar_t* part = L"&MI_01") {
        wchar_t name[64];
        swprintf_s(name, L"USB\\VID_057E&PID_%04X%s", product, part);
        ULONG size = 0;
        const ULONG only = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
        if (CM_Get_Device_ID_List_SizeW(&size, name, only) != CR_SUCCESS || size < 2) return {};
        std::vector<wchar_t> list(size + 2);
        if (CM_Get_Device_ID_ListW(name, list.data(), size, only) != CR_SUCCESS) return {};
        return split(list);
    }
    std::vector<std::wstring> interfaces(const GUID& kind, const wchar_t* id) {
        GUID guid = kind;
        ULONG n = 0;
        if (CM_Get_Device_Interface_List_SizeW(&n, &guid, const_cast<wchar_t*>(id), CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || n < 2) return {};
        std::vector<wchar_t> list(n + 2);
        if (CM_Get_Device_Interface_ListW(&guid, const_cast<wchar_t*>(id), list.data(), n, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) return {};
        return split(list);
    }
    // What WinUSB calls that interface: the GUIDs its driver was given (the controller asks Windows for one by itself, or Zadig does).
    std::vector<std::wstring> usb_paths(const std::wstring& id) {
        std::vector<std::wstring> paths;
        const std::wstring key = L"SYSTEM\\CurrentControlSet\\Enum\\" + id + L"\\Device Parameters";
        for (const wchar_t* value : { L"DeviceInterfaceGUIDs", L"DeviceInterfaceGUID" }) {
            wchar_t guids[512] = {};
            DWORD bytes = sizeof(guids) - 2 * sizeof(wchar_t);
            if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), value, RRF_RT_REG_MULTI_SZ | RRF_RT_REG_SZ, nullptr, guids, &bytes) != ERROR_SUCCESS) continue;
            for (const wchar_t* g = guids; *g; g += wcslen(g) + 1) {
                unsigned v[11];
                if (swscanf_s(g, L"{%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x}", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10]) != 11) continue;
                GUID guid{ v[0], (unsigned short)v[1], (unsigned short)v[2], {} };
                for (int k = 0; k < 8; k++) guid.Data4[k] = (unsigned char)v[3 + k];
                for (auto& p : interfaces(guid, id.c_str())) paths.push_back(p);
            }
        }
        if (!paths.empty()) return paths;
        // None named there: every class of interface Windows knows, for one of this device.
        HKEY classes;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\DeviceClasses", 0, KEY_READ, &classes) != ERROR_SUCCESS) return paths;
        wchar_t name[64];
        for (DWORD k = 0, size = 64; RegEnumKeyExW(classes, k, name, &size, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; k++, size = 64) {
            unsigned v[11];
            if (swscanf_s(name, L"{%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x}", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10]) != 11) continue;
            GUID guid{ v[0], (unsigned short)v[1], (unsigned short)v[2], {} };
            for (int b = 0; b < 8; b++) guid.Data4[b] = (unsigned char)v[3 + b];
            for (auto& p : interfaces(guid, id.c_str())) paths.push_back(p);
        }
        RegCloseKey(classes);
        return paths;
    }
    // Its HID half: the one with the same controller (the composite device) above it.
    std::wstring hid_path(const std::wstring& id, int product) {
        DEVINST usb = 0, whole = 0;
        if (CM_Locate_DevNodeW(&usb, const_cast<wchar_t*>(id.c_str()), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS || CM_Get_Parent(&whole, usb, 0) != CR_SUCCESS) return {};
        wchar_t name[32];
        swprintf_s(name, L"vid_057e&pid_%04x", product);
        GUID hid;
        HidD_GetHidGuid(&hid);
        for (const std::wstring& path : interfaces(hid, nullptr)) {
            std::wstring low = path;
            for (wchar_t& c : low) c = (wchar_t)towlower(c);
            if (low.find(name) == std::wstring::npos) continue;
            wchar_t of[MAX_DEVICE_ID_LEN] = {};
            DEVPROPTYPE type = 0;
            ULONG size = sizeof(of);
            if (CM_Get_Device_Interface_PropertyW(path.c_str(), &DEVPKEY_Device_InstanceId, &type, (PBYTE)of, &size, 0) != CR_SUCCESS) continue;
            DEVINST node = 0;
            if (CM_Locate_DevNodeW(&node, of, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) continue;
            for (int up = 0; up < 3; up++) {
                DEVINST above = 0;
                if (CM_Get_Parent(&above, node, 0) != CR_SUCCESS) break;
                if (above == whole) return path;
                node = above;
            }
        }
        return {};
    }

    // --- The USB interface it is started over ---
    struct Usb {
        HANDLE file = INVALID_HANDLE_VALUE;
        WINUSB_INTERFACE_HANDLE usb = nullptr;
        UCHAR in = 0, out = 0;
        ~Usb() {
            if (usb) WinUsb_Free(usb);
            if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        }
        Trouble open(const std::wstring& id) {
            const auto paths = usb_paths(id);
            if (paths.empty()) return Trouble::NoDriver;
            for (const auto& path : paths) {
                file = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
                if (file == INVALID_HANDLE_VALUE) { detail = (int)GetLastError(); continue; }
                if (WinUsb_Initialize(file, &usb)) break;
                detail = (int)GetLastError();
                usb = nullptr;
                CloseHandle(file);
                file = INVALID_HANDLE_VALUE;
            }
            if (!usb) return Trouble::InUse;
            USB_INTERFACE_DESCRIPTOR about{};
            if (WinUsb_QueryInterfaceSettings(usb, 0, &about)) {
                for (UCHAR k = 0; k < about.bNumEndpoints; k++) {
                    WINUSB_PIPE_INFORMATION pipe{};
                    if (!WinUsb_QueryPipe(usb, 0, k, &pipe) || pipe.PipeType != UsbdPipeTypeBulk) continue;
                    (USB_ENDPOINT_DIRECTION_IN(pipe.PipeId) ? in : out) = pipe.PipeId;
                }
            }
            if (!in || !out) { detail = 1; return Trouble::NoAnswer; }
            ULONG wait = 100, longer = 500;
            WinUsb_SetPipePolicy(usb, in, PIPE_TRANSFER_TIMEOUT, sizeof(wait), &wait);
            WinUsb_SetPipePolicy(usb, out, PIPE_TRANSFER_TIMEOUT, sizeof(longer), &longer);
            return Trouble::None;
        }
        bool send(const std::vector<uint8_t>& what) {
            ULONG sent = 0;
            return WinUsb_WritePipe(usb, out, const_cast<uint8_t*>(what.data()), (ULONG)what.size(), &sent, nullptr) && sent == what.size();
        }
        int read(uint8_t* to, ULONG size) {
            ULONG got = 0;
            return WinUsb_ReadPipe(usb, in, to, size, &got, nullptr) ? (int)got : -1;
        }
        bool tell(const std::vector<uint8_t>& what) { // a command and its answer, which may say anything
            uint8_t answer[64];
            if (!send(what)) return false;
            read(answer, sizeof(answer));
            return true;
        }
        bool memory(uint32_t at, uint8_t (&block)[0x40]) {
            uint8_t answer[0x50] = {};
            if (!send({ 2, 0x91, 0, 1, 0, 8, 0, 0, 0, 0, 0, 0, (uint8_t)at, (uint8_t)(at >> 8), (uint8_t)(at >> 16), (uint8_t)(at >> 24) })) return false;
            if (read(answer, sizeof(answer)) < (int)sizeof(answer)) return false;
            memcpy(block, answer + 0x10, sizeof(block));
            return true;
        }
        void lights(int player) {
            static const uint8_t shown[] = { 1, 3, 7, 15 };
            tell({ 9, 0x91, 0, 7, 0, 8, 0, 0, (uint8_t)(player >= 0 && player < 4 ? shown[player] : 0), 0, 0, 0, 0, 0, 0, 0 });
        }
    };
    void read_axes(const uint8_t* d, Axis& x, Axis& y) {
        x = { d[0] | (d[1] & 15) << 8, d[3] | (d[4] & 15) << 8, d[6] | (d[7] & 15) << 8 };
        y = { d[1] >> 4 | d[2] << 4, d[4] >> 4 | d[5] << 4, d[7] >> 4 | d[8] << 4 };
    }
    bool begin(Usb& usb, Pad& pad) {
        uint8_t block[0x40];
        Axis axes[4];
        int rest[2] = {};
        // Where its sticks rest and how far they go: as made, then as its owner set them on a Switch.
        if (usb.memory(0x13080, block)) read_axes(block + 0x28, axes[0], axes[1]);
        if (usb.memory(0x130C0, block)) read_axes(block + 0x28, axes[2], axes[3]);
        if (pad.product == kGameCube && usb.memory(0x13140, block)) { rest[0] = block[0]; rest[1] = block[1]; }
        if (usb.memory(0x1FC040, block) && block[0] == 0xB2 && block[1] == 0xA1) read_axes(block + 2, axes[0], axes[1]);
        if (usb.memory(0x1FC080, block) && block[0] == 0xB2 && block[1] == 0xA1) read_axes(block + 2, axes[2], axes[3]);
        {
            std::lock_guard lock{ pad.mutex };
            std::copy(axes, axes + 4, pad.axes);
            std::copy(rest, rest + 2, pad.trigger_rest);
        }
        const std::vector<uint8_t> all[] = {
            { 7, 0x91, 0, 1, 0, 0, 0, 0 },
            { 0x0C, 0x91, 0, 2, 0, 4, 0, 0, 0x27, 0, 0, 0 },                    // what its reports may hold
            { 0x11, 0x91, 0, 1, 0, 0, 0, 0 },
            { 0x0A, 0x91, 0, 8, 0, 0x14, 0, 0, 1, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x35, 0, 0x46, 0, 0, 0, 0, 0, 0, 0, 0 },
            { 0x0C, 0x91, 0, 4, 0, 4, 0, 0, 0x27, 0, 0, 0 },                    // and that they do
            { 1, 0x91, 0, 0x0C, 0, 0, 0, 0 },
            { 1, 0x91, 0, 1, 0, 0, 0, 0 },                                      // rumble
            { 8, 0x91, 0, 2, 0, 4, 0, 0, 1, 0, 0, 0 },
            { 3, 0x91, 0, 0x0A, 0, 4, 0, 0, (uint8_t)(pad.product == kGameCube ? 0x0A : 9), 0, 0, 0 }, // its own kind of report
            { 3, 0x91, 0, 0x0D, 0, 8, 0, 0, 1, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF },                // start
        };
        for (const auto& one : all) if (!running || !usb.tell(one)) { detail = (int)GetLastError(); return false; }
        return true;
    }

    // --- The HID half: reports in, rumble out ---
    struct Hid {
        HANDLE file = INVALID_HANDLE_VALUE;
        OVERLAPPED reading{}, writing{};
        bool pending = false;
        uint8_t in[256] = {};
        USHORT out_size = 64;
        ~Hid() {
            if (file != INVALID_HANDLE_VALUE) {
                if (pending) { DWORD got; CancelIoEx(file, &reading); GetOverlappedResult(file, &reading, &got, TRUE); }
                CloseHandle(file);
            }
            if (reading.hEvent) CloseHandle(reading.hEvent);
            if (writing.hEvent) CloseHandle(writing.hEvent);
        }
        bool open(const std::wstring& path) {
            if (path.empty()) { detail = 1; return false; }
            file = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
            if (file == INVALID_HANDLE_VALUE) { detail = (int)GetLastError(); return false; }
            reading.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            writing.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            PHIDP_PREPARSED_DATA about = nullptr;
            if (HidD_GetPreparsedData(file, &about)) {
                HIDP_CAPS caps{};
                if (HidP_GetCaps(about, &caps) == HIDP_STATUS_SUCCESS && caps.OutputReportByteLength) out_size = caps.OutputReportByteLength;
                HidD_FreePreparsedData(about);
            }
            return true;
        }
        int read(DWORD wait) { // a report's size, 0 none yet, -1 it is gone
            DWORD got = 0;
            if (!pending) {
                ResetEvent(reading.hEvent);
                if (!ReadFile(file, in, sizeof(in), nullptr, &reading) && GetLastError() != ERROR_IO_PENDING) return -1;
                pending = true;
            }
            if (WaitForSingleObject(reading.hEvent, wait) != WAIT_OBJECT_0) return 0;
            pending = false;
            return GetOverlappedResult(file, &reading, &got, FALSE) ? (int)got : -1;
        }
        void write(const uint8_t (&what)[64]) {
            std::vector<uint8_t> all(out_size, 0);
            memcpy(all.data(), what, std::min(all.size(), sizeof(what)));
            DWORD sent = 0;
            ResetEvent(writing.hEvent);
            if (!WriteFile(file, all.data(), out_size, nullptr, &writing) && GetLastError() != ERROR_IO_PENDING) return;
            if (WaitForSingleObject(writing.hEvent, 50) != WAIT_OBJECT_0) CancelIoEx(file, &writing);
            GetOverlappedResult(file, &writing, &sent, TRUE);
        }
    };
    struct Rumble {
        Clock::time_point next{};
        int count = 0, before = 0, error = 0;
        void send(Hid& hid, const Pad& pad) {
            const int now = pad.shake;
            if (!now && !before) return;
            if (now && before && Clock::now() < next) return;
            next = Clock::now() + std::chrono::milliseconds(12);
            before = now;
            uint8_t d[64] = {};
            d[1] = (uint8_t)(0x50 | (count++ & 15));
            if (pad.product == kGameCube) { // its motor only turns or stands: turned for part of the time
                d[0] = 3;
                if (!now) { d[2] = 2; error = 0; }
                else if (error < now) { d[2] = 1; error += 65535 - now; }
                else error -= now;
            }
            else {
                d[0] = 2;
                const int high = now * 29000 / 65535, high_freq = 0x187, low_freq = 0x112; // (29000: SDL's limit, for the controller's sake)
                d[2] = (uint8_t)high_freq;
                d[3] = (uint8_t)((high >> 4 & 0xFC) | (high_freq >> 8 & 3));
                d[4] = (uint8_t)(high >> 12 | low_freq << 4);
                d[5] = (uint8_t)(low_freq >> 4 & 0x3F);
                memcpy(d + 0x11, d + 1, 6);
            }
            hid.write(d);
        }
    };

    // Its other kind of report (5, the same for every Switch 2 controller) said as its own kind (9; 0x0A the GameCube one's).
    void as_its_own(const uint8_t* u, bool gamecube, uint8_t (&d)[16]) {
        const auto bit = [](int byte, int from, int to) { return (uint8_t)(byte & from ? to : 0); };
        d[3] = bit(u[5], 4, 1) | bit(u[5], 8, 2) | bit(u[5], 1, 4) | bit(u[5], 2, 8) | bit(u[5], 0x40, 0x10) | bit(u[5], 0x80, 0x20) | bit(u[6], 2, 0x40) | bit(u[6], 4, 0x80);
        d[4] = bit(u[7], 1, 1) | bit(u[7], 4, 2) | bit(u[7], 8, 4) | bit(u[7], 2, 8) | bit(u[7], 0x40, 0x10) | bit(u[7], 0x80, 0x20) | bit(u[6], 1, 0x40) | bit(u[6], 8, 0x80);
        d[5] = bit(u[6], 0x10, 1) | bit(u[6], 0x20, 2) | bit(u[6], 0x40, 0x10);
        memcpy(d + 6, u + 11, 6);
        if (gamecube) { d[13] = u[61]; d[14] = u[62]; }
    }
    void take_report(Pad& pad, const uint8_t* d) {
        std::lock_guard lock{ pad.mutex };
        std::copy(d, d + pad.report.size(), pad.report.begin());
    }
    void run(Pad& pad) {
        {
            Usb usb;
            Hid hid;
            detail = 0;
            Trouble why = usb.open(pad.id);
            if (why == Trouble::None && !begin(usb, pad)) why = Trouble::NoAnswer;
            if (why == Trouble::None && !hid.open(hid_path(pad.id, pad.product))) why = Trouble::NoReports;
            if (why == Trouble::None) {
                Rumble rumble;
                int lit = -2;
                auto last = Clock::now();
                while (running) {
                    const int got = hid.read(100);
                    if (got < 0) break;
                    const bool own = got >= 16 && hid.in[0] == (pad.product == kGameCube ? 0x0A : 9), shared = got >= 63 && hid.in[0] == 5;
                    if (got > 0 && !own && !shared) detail = 1000 + hid.in[0];
                    if (own || shared) {
                        uint8_t d[16] = {};
                        if (own) memcpy(d, hid.in, sizeof(d)); else as_its_own(hid.in, pad.product == kGameCube, d);
                        take_report(pad, d);
                        last = Clock::now();
                        pad.on = true;
                        trouble = Trouble::None;
                    }
                    if (Clock::now() - last > std::chrono::seconds(2)) { why = Trouble::NoReports; break; }
                    if (!pad.on) continue;
                    if (lit != pad.player) usb.lights(lit = pad.player);
                    rumble.send(hid, pad);
                }
                if (pad.on) { pad.shake = 0; rumble.send(hid, pad); }
            }
            if (why != Trouble::None) trouble = why;
            fprintf(stderr, "[switch2] %04x let go: %d (%d)\n", pad.product.load(), (int)why, detail.load());
        }
        pad.on = false;
        nap(1000); // (then it may be tried again)
        pad.used = false;
    }
    void look() {
        while (running) {
            bool any = false;
            for (int product : { kPro, kGameCube }) {
                for (const std::wstring& id : plugged_in(product)) {
                    any = true;
                    Pad* free = nullptr;
                    bool had = false;
                    for (Pad& pad : pads) {
                        if (pad.used && pad.id == id) had = true;
                        if (!pad.used && !free) free = &pad;
                    }
                    if (had || !free) continue;
                    if (free->thread.joinable()) free->thread.join();
                    free->id = id;
                    free->product = product;
                    free->used = true;
                    free->thread = std::thread([free] { run(*free); });
                }
            }
            if (!any) trouble = plugged_in(kPro, L"").empty() && plugged_in(kGameCube, L"").empty() ? Trouble::None : Trouble::NoDriver;
            nap(1000);
        }
        for (Pad& pad : pads) if (pad.thread.joinable()) pad.thread.join();
    }
    // MPU_SW2_FAKE=<file>: made-up ones, for tests. Each line: milliseconds, which (0-3), its product (0: pulled out), a report's 16 bytes.
    void look_fake(std::string path) {
        FILE* f = fopen(path.c_str(), "r");
        if (!f) return;
        const auto from = Clock::now();
        long at;
        unsigned n, product, v;
        while (running && fscanf(f, "%ld %u %x", &at, &n, &product) == 3) {
            uint8_t d[16] = {}, u[64] = {};
            for (uint8_t& b : d) if (fscanf(f, "%x", &v) == 1) b = (uint8_t)v;
            while (running && Clock::now() - from < std::chrono::milliseconds(at)) std::this_thread::sleep_for(std::chrono::milliseconds(5));
            Pad& pad = pads[n % kPads];
            if (d[0] == 5) { memcpy(u, d, 16); u[16] = 0x80; memset(d, 0, 16); as_its_own(u, product == kGameCube, d); }
            if (product) pad.product = (int)product;
            take_report(pad, d);
            pad.on = product != 0;
        }
        fclose(f);
    }

    // --- As SDL controllers ---
    Sint16 stick(int value, const Axis& a, bool turned) {
        float v = value - 2048.0f;
        const auto sound = [](int n) { return n >= 600 && n <= 2047; };
        if (a.rest >= 1448 && a.rest <= 2648 && sound(a.up) && sound(a.down)) { // (else what it said is no stick's: blank, or read wrong)
            v = (float)(value - a.rest); v /= v < 0 ? a.down : a.up; }
        else v /= 1500.0f; // (not known: about how far they go)
        const int all = (int)(std::clamp(v, -1.0f, 1.0f) * 32767);
        return (Sint16)(turned ? -all : all);
    }
    void SDLCALL give(void* who) {
        const int p = (int)(intptr_t)who;
        SDL_Joystick* j = SDL_JoystickFromInstanceID(ids[p]);
        if (!j) return;
        std::array<uint8_t, 16> d;
        Axis axes[4];
        int rest[2];
        {
            std::lock_guard lock{ pads[p].mutex };
            d = pads[p].report;
            std::copy(pads[p].axes, pads[p].axes + 4, axes);
            std::copy(pads[p].trigger_rest, pads[p].trigger_rest + 2, rest);
        }
        const auto button = [&](int b, bool on) { SDL_JoystickSetVirtualButton(j, b, on); };
        const auto axis = [&](int a, Sint16 v) { SDL_JoystickSetVirtualAxis(j, a, v); };
        button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, d[4] & 1);
        button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, d[4] & 2);
        button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, d[4] & 4);
        button(SDL_CONTROLLER_BUTTON_DPAD_UP, d[4] & 8);
        button(SDL_CONTROLLER_BUTTON_START, d[3] & 0x40);
        axis(SDL_CONTROLLER_AXIS_LEFTX, stick(d[6] | (d[7] & 15) << 8, axes[0], false));
        axis(SDL_CONTROLLER_AXIS_LEFTY, stick(d[7] >> 4 | d[8] << 4, axes[1], true));
        axis(SDL_CONTROLLER_AXIS_RIGHTX, stick(d[9] | (d[10] & 15) << 8, axes[2], false));
        axis(SDL_CONTROLLER_AXIS_RIGHTY, stick(d[10] >> 4 | d[11] << 4, axes[3], true));
        if (pads[p].product == kGameCube) { // as ultimate_gamecube.cpp has them: A, B, Z, L and R are the Nintendo 64's
            const auto pulled = [&](int k) { return std::clamp((d[13 + k] - rest[k]) / std::max(1.0f, 232.0f - rest[k]), 0.0f, 1.0f); };
            button(SDL_CONTROLLER_BUTTON_X, d[3] & 1);  // B
            button(SDL_CONTROLLER_BUTTON_A, d[3] & 2);  // A
            button(SDL_CONTROLLER_BUTTON_Y, d[3] & 4);  // Y
            button(SDL_CONTROLLER_BUTTON_B, d[3] & 8);  // X
            button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, (d[4] & 0x10) || pulled(0) > 0.5f);
            axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, (d[3] & 0x20) || (d[4] & 0x20) ? 32767 : -32768); // Z, and ZL
            axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, d[3] & 0x10 ? 32767 : (Sint16)(pulled(1) * 65535 - 32768));
            button(SDL_CONTROLLER_BUTTON_BACK, d[5] & 2); // the picture button: the game's menu
        }
        else { // by place, as SDL has the first Pro Controller here
            button(SDL_CONTROLLER_BUTTON_A, d[3] & 1);
            button(SDL_CONTROLLER_BUTTON_B, d[3] & 2);
            button(SDL_CONTROLLER_BUTTON_X, d[3] & 4);
            button(SDL_CONTROLLER_BUTTON_Y, d[3] & 8);
            button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, d[3] & 0x10);
            button(SDL_CONTROLLER_BUTTON_RIGHTSTICK, d[3] & 0x80);
            button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, d[4] & 0x10);
            button(SDL_CONTROLLER_BUTTON_BACK, d[4] & 0x40);
            button(SDL_CONTROLLER_BUTTON_LEFTSTICK, d[4] & 0x80);
            axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, d[4] & 0x20 ? 32767 : -32768);
            axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, d[3] & 0x20 ? 32767 : -32768);
        }
    }
    int SDLCALL shake(void* who, Uint16 low, Uint16 high) {
        pads[(int)(intptr_t)who].shake = std::max(low, high);
        return 0;
    }
    void plug_in(int p) {
        static const char* names[2][kPads] = {
            { "Pro Controller 2", "Pro Controller 2 (2)", "Pro Controller 2 (3)", "Pro Controller 2 (4)" },
            { "Switch 2 GameCube Controller", "Switch 2 GameCube Controller (2)", "Switch 2 GameCube Controller (3)", "Switch 2 GameCube Controller (4)" } };
        SDL_VirtualJoystickDesc d;
        SDL_zero(d);
        d.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        d.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        d.naxes = SDL_CONTROLLER_AXIS_MAX;
        d.nbuttons = SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1;
        d.vendor_id = 0x057E;
        d.product_id = 0x0337; // the adapter's: SDL is told to leave the real ones' alone (start)
        d.button_mask = (1u << d.nbuttons) - 1;
        d.axis_mask = (1u << d.naxes) - 1;
        d.name = names[pads[p].product == kGameCube][p];
        d.userdata = (void*)(intptr_t)p;
        d.Update = give;
        d.Rumble = shake;
        const int at = SDL_JoystickAttachVirtualEx(&d);
        ids[p] = at < 0 ? -2 : SDL_JoystickGetDeviceInstanceID(at);
        fprintf(stderr, "[switch2] %s plugged in\n", d.name);
    }
    void pull_out(int p) {
        for (int k = 0; ids[p] >= 0 && k < SDL_NumJoysticks(); k++) {
            if (SDL_JoystickGetDeviceInstanceID(k) == ids[p]) { SDL_JoystickDetachVirtual(k); break; }
        }
        ids[p] = -1;
        pads[p].shake = 0;
        pads[p].player = -1;
        fprintf(stderr, "[switch2] %d pulled out\n", p + 1);
    }
}

void mpu_switch2::start() {
    if (running) return;
    const char* fake = getenv("MPU_SW2_FAKE");
    if (!fake && getenv("SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT")) { by_steam = !getenv("MPU_TEST_INPUT"); return; } // (a test run, or one told to leave controllers alone)
    running = true;
    looker = fake ? std::thread(look_fake, std::string(fake)) : std::thread(look);
}

void mpu_switch2::update() {
    if (!running) return;
    for (int p = 0; p < kPads; p++) {
        const bool in = pads[p].on;
        if (in && ids[p] == -1) plug_in(p);
        else if (!in && ids[p] != -1) pull_out(p);
        if (ids[p] >= 0) pads[p].player = recompinput::players::get_player_of_joystick(ids[p]);
    }
}

void mpu_switch2::stop() {
    if (!running) return;
    running = false;
    looker.join();
}

bool mpu_switch2::gamecube(int player) {
    for (int p = 0; p < kPads; p++) if (ids[p] >= 0 && pads[p].product == kGameCube && recompinput::players::get_player_of_joystick(ids[p]) == player) return true;
    return false;
}

std::string mpu_switch2::status() {
    int n = 0;
    for (int p = 0; p < kPads; p++) n += ids[p] >= 0;
    if (n) return n == 1 ? "Switch 2 controller: works." : "Switch 2 controllers: " + std::to_string(n) + " work.";
    if (by_steam) return "Started through Steam: controllers come through Steam Input.";
    const std::string code = " (" + std::to_string(detail) + ")";
    switch (trouble) {
        case Trouble::NoDriver: return "Switch 2 controller: found, but Windows gave it no WinUSB driver.";
        case Trouble::InUse: return "Switch 2 controller: found, but it can't be opened; another program may be using it." + code;
        case Trouble::NoAnswer: return "Switch 2 controller: found, but it doesn't answer." + code;
        case Trouble::NoReports: return "Switch 2 controller: found and started, but no buttons come from it." + code;
        default: return {};
    }
}
#endif
