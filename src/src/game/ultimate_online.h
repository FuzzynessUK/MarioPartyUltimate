// Ultimate's part of a match online (ultimate_online.cpp): what the title screen, the escape menu and the saves answer
// while every player's copy plays in step. Each copy's own menus are its own; in a match they say what the host's said.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

// The party in one piece: mpu_ui_party's 28 words, the four players' costumes, then the Debug Tests' four (on, space,
// flags, event), then a tournament's 23 (ultimate_tour.inl: mode, rounds, who picks, points, the host's places, the pool of
// minigames, the players' names).
constexpr int kOnlineWords = 61; // (the last: the board's speeds, mpu_speeds)
constexpr int kExtrasWord = 59;  // 1 no bonus stars, 2 | 4 how many Game Guy spaces MP1's and MP2's boards get, from 8 on the number their places are drawn by
bool mpu_online_sane(const std::vector<int32_t>& words); // numbers of a party a menu could have made
bool mpu_online();                                  // in a match, and it has not ended
bool mpu_online_host();                             // this copy is the match's host
void mpu_online_party(int32_t v[kOnlineWords]);     // ultimate_ui.cpp: this copy's own party, as its room or page has it
std::vector<uint8_t> mpu_online_own_save();         // ultimate_ui.cpp: the saved party this host's room goes on with
const std::vector<int32_t>& mpu_online_given();     // the host's (empty: none came)
const std::vector<uint8_t>& mpu_online_save();      // the host's saved party (empty: a new one)
void mpu_online_playing();                          // the match's party starts
bool mpu_online_played();                           // ... has started: the next title is its end
void mpu_online_leave(bool over);                   // the game's thread: this copy leaves (over: the party was played out)
void mpu_online_left(bool over);                    // ultimate_ui.cpp
void mpu_online_lost(const std::string& why);       // the game's thread: the match can't go on
void mpu_match_helpers_start();                     // ultimate_handoff.cpp: MP1's and MP2's programs for the match
void mpu_match_helpers_stop();
bool mpu_online_ended(std::string& why);            // the match is over; why ("" nothing to say)
int mpu_online_port(int place);                      // the match's port that plays the game's player now (Change Ports)
int mpu_online_who(int place);                       // who plays it: 1 + 4 * their computer's seat + which of its controllers; 0 the computer
bool mpu_online_computer(int place);                // nobody's place, or its player has gone
bool mpu_online_places_changed();                   // since the last call (the game's thread)
void mpu_online_swap(int a, int b);                 // the host's escape menu: two players change places
void mpu_online_take_out(int place);                // ... and a guest is sent away
std::vector<uint32_t> mpu_online_taken_out();       // the addresses of those, once
void mpu_online_register();                         // before the game starts
