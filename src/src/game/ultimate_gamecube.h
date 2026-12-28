#pragma once
#include <string>
// GameCube controllers through the Wii U / Switch adapter (ultimate_gamecube.cpp).
namespace mpu_gamecube {
    void start();           // begins to look for the adapter
    void update();          // on the main thread, before SDL's events: shows SDL what was plugged in or pulled out
    void stop();            // lets the adapter go, its motors still
    bool plays(int player); // whether that player has a GameCube controller
    std::string status();   // a line for the Controller Menu; empty without an adapter
}
