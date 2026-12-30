// The speedrun's online leaderboard: ultimate_times.cpp (its server: leaderboard/worker.js).
#pragma once
#include <string>
#include <vector>
namespace mpu_times {
    struct Time { std::string name; int ms, chr, day; };
    struct View {
        enum State { None, Asking, Here, Failed, Busy } state = None;
        int games = 0, count = 0;  // whose list it is
        std::vector<Time> times;   // the best ten
        int all = 0;               // how many there are
        int place = 0, ms = 0;     // the name's own (0: none)
        bool sent = false;         // a time was just put in
    };
    bool can();                    // there is a server
    bool name_ok(const std::string& name); // no bad word in it: only such a name is sent, any other on a list is shown as "Player"
    // Both on a thread of their own; the answer comes into view(). Nothing is ever sent but by send().
    void ask(int games, int count, const std::string& name);
    void send(int games, int count, const std::string& name, int ms, int chr);
    View view();
    int changed();                 // another number each time view() is another
}
