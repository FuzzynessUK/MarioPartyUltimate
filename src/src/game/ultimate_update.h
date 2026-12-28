// The title screen's updater: ultimate_update.cpp.
#pragma once
#include <string>
namespace mpu_update {
    enum State { None, Checking, Latest, Found, Getting, Ready, Failed };
    State state();
    std::string text();  // to show
    std::string page();  // where the releases are, for people
    bool can();          // there is a page of releases to look at
    void check(bool asked = true); // looks for a newer release (on a thread of its own); not asked for: says nothing if it can't
    void get();          // Found: downloads it, checks it, puts it in this one's place; then Ready: start again
    void clean();        // at the start: what the last update left
}
