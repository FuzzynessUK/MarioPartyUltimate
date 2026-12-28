#pragma once
#include <string>
// The Switch 2's Pro Controller and GameCube controller on a USB cable (ultimate_switch2.cpp).
namespace mpu_switch2 {
    void start();               // begins to look for them
    void update();              // on the main thread, before SDL's events: shows SDL what was plugged in or pulled out
    void stop();
    bool gamecube(int player);  // whether that player has the GameCube one
    std::string status();       // a line for the Controller Menu; empty without one
}
