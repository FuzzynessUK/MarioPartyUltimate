// Mario Party Ultimate: GameCube controllers through the Wii U / Switch adapter in its own (GameCube) mode, USB 057E:0337.
//
// How the adapter is spoken to (the start command, what a packet holds, the call Nyko's adapters need, the rumble command)
// is from Dolphin's Source/Core/InputCommon/GCAdapter.cpp:
//   Copyright 2014 Dolphin Emulator Project
//   SPDX-License-Identifier: GPL-2.0-or-later
// Dolphin goes through libusb; this uses Windows' own WinUSB, which needs nothing shipped with the game. The adapter needs
// the driver Dolphin asks for (WinUSB, put on with Zadig). Elsewhere SDL reads the adapter by itself.
//
// Each controller plugged into the adapter becomes an SDL controller, so ports, Assign Players, the buttons chosen in the
// Controller Menu, rumble and online play work with it as with any other. By the buttons a controller comes with, the
// GameCube's A, B, Z, L, R, START, D-pad and C-stick are the Nintendo 64's of the same names; X and Y are C Right and C Left.
#include "ultimate_gamecube.h"

#ifndef _WIN32
void mpu_gamecube::start() {}
void mpu_gamecube::update() {}
void mpu_gamecube::stop() {}
bool mpu_gamecube::plays(int) { return false; }
std::string mpu_gamecube::status() { return {}; }
#else
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cfgmgr32.h>
#include <winusb.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>
#include "SDL.h"
#include "recompinput/players.h"
#include "recompui/config.h"

namespace {
    constexpr int kPorts = 4, kPacket = 37;
    constexpr wchar_t kDevice[] = L"USB\\VID_057E&PID_0337";
    using Clock = std::chrono::steady_clock;

    struct Pad {
        uint8_t type = 0;            // 0 nothing plugged in, 1 with a wire, 2 a WaveBird
        uint8_t b1 = 0, b2 = 0;
        std::array<uint8_t, 6> axes{};  // stick, C-stick (x, y), L, R
        std::array<uint8_t, 6> rest{};  // the same as it was plugged in: untouched
    };
    std::mutex pads_mutex;
    Pad pads[kPorts];

    enum class State { None, Works, NoDriver, InUse };
    std::atomic<State> state = State::None;
    std::atomic<bool> running = false;
    std::atomic<uint32_t> rumble = 0; // a byte a port
    std::thread reader;

    // What this program shows SDL (the main thread's alone).
    SDL_JoystickID ids[kPorts] = { -1, -1, -1, -1 };

    void take_packet(const uint8_t* data) {
        std::lock_guard lock{ pads_mutex };
        for (int p = 0; p < kPorts; p++) {
            const uint8_t* d = data + 1 + 9 * p;
            Pad& pad = pads[p];
            const uint8_t type = d[0] & 0x10 ? 1 : d[0] & 0x20 ? 2 : 0;
            pad.b1 = type ? d[1] : 0;
            pad.b2 = type ? d[2] : 0;
            std::copy(d + 3, d + 9, pad.axes.begin());
            if (type && !pad.type) {
                pad.rest = pad.axes;
                // One held as it was plugged in has no true rest: the middle (a GameCube asks for X+Y+START then).
                for (int k = 0; k < 4; k++) if (std::abs(pad.rest[k] - 128) > 40) pad.rest[k] = 128;
                for (int k = 4; k < 6; k++) if (pad.rest[k] > 80) pad.rest[k] = 32;
            }
            pad.type = type;
        }
    }
    void nothing_plugged_in() {
        std::lock_guard lock{ pads_mutex };
        for (Pad& pad : pads) pad = {};
    }

    // --- The adapter ---
    struct Adapter {
        HANDLE file = INVALID_HANDLE_VALUE;
        WINUSB_INTERFACE_HANDLE usb = nullptr;
        UCHAR in = 0, out = 0;

        bool send(const uint8_t* what, ULONG size) {
            ULONG sent = 0;
            return WinUsb_WritePipe(usb, out, const_cast<uint8_t*>(what), size, &sent, nullptr) && sent == size;
        }
        void close() {
            if (usb) WinUsb_Free(usb);
            if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
            *this = {};
        }
        bool open(const wchar_t* path) {
            file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
            if (file == INVALID_HANDLE_VALUE) {
                state = GetLastError() == ERROR_ACCESS_DENIED || GetLastError() == ERROR_SHARING_VIOLATION ? State::InUse : State::None;
                return false;
            }
            if (!WinUsb_Initialize(file, &usb)) {
                usb = nullptr;
                state = State::InUse;
                close();
                return false;
            }
            USB_INTERFACE_DESCRIPTOR about{};
            if (WinUsb_QueryInterfaceSettings(usb, 0, &about)) {
                for (UCHAR k = 0; k < about.bNumEndpoints; k++) {
                    WINUSB_PIPE_INFORMATION pipe{};
                    if (!WinUsb_QueryPipe(usb, 0, k, &pipe)) continue;
                    (USB_ENDPOINT_DIRECTION_IN(pipe.PipeId) ? in : out) = pipe.PipeId;
                }
            }
            if (!in || !out) {
                close();
                state = State::None;
                return false;
            }
            ULONG wait = 100;
            WinUsb_SetPipePolicy(usb, in, PIPE_TRANSFER_TIMEOUT, sizeof(wait), &wait);
            WinUsb_SetPipePolicy(usb, out, PIPE_TRANSFER_TIMEOUT, sizeof(wait), &wait);
            // Nyko's adapters (and maybe others) need this; Mayflash's refuse it, which does no harm.
            WINUSB_SETUP_PACKET setup{ 0x21, 11, 0x0001, 0, 0 };
            ULONG done = 0;
            WinUsb_ControlTransfer(usb, setup, nullptr, 0, &done, nullptr);
            const uint8_t begin = 0x13;
            send(&begin, 1);
            return true;
        }
        // The adapter plugged in, if one is. (As libusb finds a WinUSB device: by the interface its driver was given.)
        bool find() {
            ULONG size = 0;
            const ULONG only = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
            if (CM_Get_Device_ID_List_SizeW(&size, kDevice, only) != CR_SUCCESS || size < 2) { state = State::None; return false; }
            std::vector<wchar_t> list(size + 2);
            if (CM_Get_Device_ID_ListW(kDevice, list.data(), size, only) != CR_SUCCESS || list[0] == 0) { state = State::None; return false; }
            State why = State::NoDriver;
            for (wchar_t* id = list.data(); *id; id += wcslen(id) + 1) {
                const std::wstring key = std::wstring(L"SYSTEM\\CurrentControlSet\\Enum\\") + id + L"\\Device Parameters";
                wchar_t guids[512] = {};
                DWORD bytes = sizeof(guids) - 2 * sizeof(wchar_t);
                if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"DeviceInterfaceGUIDs", RRF_RT_REG_MULTI_SZ | RRF_RT_REG_SZ, nullptr, guids, &bytes) != ERROR_SUCCESS) {
                    bytes = sizeof(guids) - 2 * sizeof(wchar_t);
                    if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"DeviceInterfaceGUID", RRF_RT_REG_SZ, nullptr, guids, &bytes) != ERROR_SUCCESS) continue;
                }
                for (wchar_t* g = guids; *g; g += wcslen(g) + 1) {
                    GUID guid;
                    if (!read_guid(g, guid)) continue;
                    ULONG n = 0;
                    if (CM_Get_Device_Interface_List_SizeW(&n, &guid, id, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || n < 2) continue;
                    std::vector<wchar_t> paths(n + 2);
                    if (CM_Get_Device_Interface_ListW(&guid, id, paths.data(), n, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || paths[0] == 0) continue;
                    if (open(paths.data())) return true;
                    why = state;
                }
            }
            state = why;
            return false;
        }
        static bool read_guid(const wchar_t* s, GUID& g) {
            unsigned v[11];
            if (swscanf_s(s, L"{%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x}", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10]) != 11) return false;
            g.Data1 = v[0];
            g.Data2 = (unsigned short)v[1];
            g.Data3 = (unsigned short)v[2];
            for (int k = 0; k < 8; k++) g.Data4[k] = (unsigned char)v[3 + k];
            return true;
        }
    };

    void nap(int ms) {
        for (; ms > 0 && running; ms -= 50) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    // One thread reads and, between two reads, sends the rumble that changed. The adapter answers a read as soon as it has
    // something new (every 8 ms, or 1 ms on one set faster), so this waits rather than spins.
    void read_adapter() {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
        while (running) {
            Adapter adapter;
            if (!adapter.find()) { nap(1000); continue; }
            state = State::Works;
            fprintf(stderr, "[gamecube] adapter opened\n");
            uint32_t shaken = ~0u; // (not known: all are told to stop first)
            int failed = 0;
            while (running && failed < 3) {
                uint8_t data[64];
                ULONG got = 0;
                if (WinUsb_ReadPipe(adapter.usb, adapter.in, data, kPacket, &got, nullptr)) {
                    failed = 0;
                    if (got == kPacket && data[0] == 0x21) take_packet(data); // (a few others come as it starts)
                }
                else if (GetLastError() != ERROR_SEM_TIMEOUT) failed++;
                const uint32_t want = rumble;
                if (want != shaken) {
                    const uint8_t tell[5] = { 0x11, uint8_t(want & 1), uint8_t(want >> 8 & 1), uint8_t(want >> 16 & 1), uint8_t(want >> 24 & 1) };
                    if (adapter.send(tell, 5)) shaken = want;
                }
            }
            const uint8_t still[5] = { 0x11, 0, 0, 0, 0 };
            adapter.send(still, 5);
            adapter.close();
            nothing_plugged_in();
            state = State::None;
            fprintf(stderr, "[gamecube] adapter closed\n");
        }
    }

    // MPU_GC_FAKE=<file>: a stand-in for the adapter, for tests. Each line: milliseconds, then the 36 bytes of the four ports.
    void read_fake(std::string path) {
        FILE* f = fopen(path.c_str(), "r");
        if (!f) return;
        state = State::Works;
        const auto from = Clock::now();
        uint32_t shaken = 0;
        for (long at; running && fscanf(f, "%ld", &at) == 1;) {
            uint8_t data[kPacket] = { 0x21 };
            unsigned v;
            for (int k = 1; k < kPacket; k++) if (fscanf(f, "%x", &v) == 1) data[k] = (uint8_t)v;
            while (running && Clock::now() - from < std::chrono::milliseconds(at)) {
                if (rumble != shaken) { shaken = rumble; fprintf(stderr, "[gamecube] rumble %08x\n", shaken); }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            take_packet(data);
        }
        fclose(f);
        while (running) nap(200);
    }

    // --- As SDL controllers ---
    Sint16 stick(uint8_t now, uint8_t rest, int reach) {
        return (Sint16)std::clamp((now - rest) * 32767 / reach, -32767, 32767);
    }
    void SDLCALL give(void* who) {
        const int p = (int)(intptr_t)who;
        SDL_Joystick* j = SDL_JoystickFromInstanceID(ids[p]);
        if (!j) return;
        Pad pad;
        { std::lock_guard lock{ pads_mutex }; pad = pads[p]; }
        // A trigger from where it rests to where it clicks.
        const auto pulled = [&](int axis) { return std::clamp((pad.axes[axis] - pad.rest[axis]) / std::max(1.0f, 200.0f - pad.rest[axis]), 0.0f, 1.0f); };
        const float r = pad.b2 & 4 ? 1.0f : pulled(5);
        const auto button = [&](int b, bool on) { SDL_JoystickSetVirtualButton(j, b, on); };
        const auto axis = [&](int a, Sint16 v) { SDL_JoystickSetVirtualAxis(j, a, v); };
        button(SDL_CONTROLLER_BUTTON_A, pad.b1 & 1);
        button(SDL_CONTROLLER_BUTTON_X, pad.b1 & 2); // (SDL's names are places on the pad: the GameCube's B)
        button(SDL_CONTROLLER_BUTTON_B, pad.b1 & 4);
        button(SDL_CONTROLLER_BUTTON_Y, pad.b1 & 8);
        button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, pad.b1 & 0x10);
        button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, pad.b1 & 0x20);
        button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, pad.b1 & 0x40);
        button(SDL_CONTROLLER_BUTTON_DPAD_UP, pad.b1 & 0x80);
        button(SDL_CONTROLLER_BUTTON_START, pad.b2 & 1);
        button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, (pad.b2 & 8) || pulled(4) > 0.5f);
        // A GameCube stick goes some 100 each way, not all of the byte.
        axis(SDL_CONTROLLER_AXIS_LEFTX, stick(pad.axes[0], pad.rest[0], 100));
        axis(SDL_CONTROLLER_AXIS_LEFTY, (Sint16)-stick(pad.axes[1], pad.rest[1], 100));
        axis(SDL_CONTROLLER_AXIS_RIGHTX, stick(pad.axes[2], pad.rest[2], 95));
        axis(SDL_CONTROLLER_AXIS_RIGHTY, (Sint16)-stick(pad.axes[3], pad.rest[3], 95));
        axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, pad.b2 & 2 ? 32767 : -32768); // Z
        axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, (Sint16)(r * 65535 - 32768));
    }
    // Its motor only turns or stands: it turns for the upper half of what the Controller Menu's strength allows.
    int SDLCALL shake(void* who, Uint16, Uint16 high) {
        const int p = (int)(intptr_t)who;
        const int most = recompui::config::general::get_rumble_strength() * 0xFFFF / 100;
        const uint32_t bit = 1u << (8 * p);
        if (most > 0 && high >= most / 2) rumble |= bit; else rumble &= ~bit;
        return 0;
    }
    void plug_in(int p) {
        static const char* names[kPorts] = { "GameCube Controller 1", "GameCube Controller 2", "GameCube Controller 3", "GameCube Controller 4" };
        SDL_VirtualJoystickDesc d;
        SDL_zero(d);
        d.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        d.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        d.naxes = SDL_CONTROLLER_AXIS_MAX;
        d.nbuttons = SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1;
        d.vendor_id = 0x057E;
        d.product_id = 0x0337;
        d.button_mask = (1u << d.nbuttons) - 1;
        d.axis_mask = (1u << d.naxes) - 1;
        d.name = names[p];
        d.userdata = (void*)(intptr_t)p;
        d.Update = give;
        d.Rumble = shake;
        const int at = SDL_JoystickAttachVirtualEx(&d);
        ids[p] = at < 0 ? -2 : SDL_JoystickGetDeviceInstanceID(at); // (-2: it can't be; not tried again)
        fprintf(stderr, "[gamecube] port %d plugged in\n", p + 1);
    }
    void pull_out(int p) {
        for (int k = 0; ids[p] >= 0 && k < SDL_NumJoysticks(); k++) {
            if (SDL_JoystickGetDeviceInstanceID(k) == ids[p]) { SDL_JoystickDetachVirtual(k); break; }
        }
        ids[p] = -1;
        rumble &= ~(1u << (8 * p));
        fprintf(stderr, "[gamecube] port %d pulled out\n", p + 1);
    }
}

void mpu_gamecube::start() {
    if (running) return;
    const char* fake = getenv("MPU_GC_FAKE");
    if (!fake && getenv("SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT")) return; // (a test run, or one told to leave controllers alone)
    running = true;
    reader = fake ? std::thread(read_fake, std::string(fake)) : std::thread(read_adapter);
}

void mpu_gamecube::update() {
    if (!running) return;
    for (int p = 0; p < kPorts; p++) {
        bool in;
        { std::lock_guard lock{ pads_mutex }; in = pads[p].type != 0; }
        if (in && ids[p] == -1) plug_in(p);
        else if (!in && ids[p] != -1) pull_out(p);
    }
}

void mpu_gamecube::stop() {
    if (!running) return;
    running = false;
    reader.join(); // (which stops the rumble and lets the adapter go)
}

bool mpu_gamecube::plays(int player) {
    for (SDL_JoystickID id : ids) if (id >= 0 && recompinput::players::get_player_of_joystick(id) == player) return true;
    return false;
}

std::string mpu_gamecube::status() {
    switch (state) {
        case State::NoDriver: return "GameCube adapter: it needs the WinUSB driver, the one Dolphin uses.";
        case State::InUse: return "GameCube adapter: another program is using it.";
        case State::Works: {
            const int n = (int)std::count_if(std::begin(ids), std::end(ids), [](SDL_JoystickID id) { return id >= 0; });
            return n == 0 ? "GameCube adapter: no controllers plugged in." : "GameCube adapter: " + std::to_string(n) + (n == 1 ? " controller." : " controllers.");
        }
        default: return {};
    }
}
#endif
