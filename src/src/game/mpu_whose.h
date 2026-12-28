// The players' costumes by player (mpu_whose.cpp).
#pragma once
#include <cstdint>
#include <functional>
extern int mpu_costumes[8]; // by character, for what only shows a character
// The party's, by its places (character -1: nobody), and the controller each holds: the game puts its players in turn
// order at the start of a party, and the controller is what goes with them.
void mpu_wear(const int (&chrs)[4], const int (&costumes)[4], const int (&pads)[4] = { 0, 1, 2, 3 });
int mpu_costume_of(int pad, int chr); // of the player with that controller
// The costume the model `file` of this character is to have; read: it is read now (not only asked about).
int mpu_worn_by(int chr, uint32_t file, int scene, bool read);
extern "C" void mpu_character_read(uint8_t* rdram, uint32_t player); // the game looked this player's character up
void mpu_whose_scene(); // a new scene of MP1's or MP2's
void mpu_whose_state(const std::function<void(void*, size_t)>& add);
