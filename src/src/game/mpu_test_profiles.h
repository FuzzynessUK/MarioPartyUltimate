#pragma once
// The tests' parties (docs/fase1, "TestProfiles"): the MPU_LAB_* environment variables that set a party's options, in
// one table instead of one if each across ultimate_ui.cpp. The tests themselves (tools/, the lab scripts) are unchanged:
// the same variable, with the same number, sets the same option to the same value.
//
// Only the options' hooks are here. The ones that drive the screens or the game (MPU_LAB_DEBUG, MPU_LAB_TOUR, the
// title's picks...) stay where they act.

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace mpu_test {

using Env = std::function<const char*(const char*)>; // std::getenv, or a test's own

// lab_party's: the options a test's party is set up with (MPU_LAB_WHEEL, MPU_LAB_TURNS, MPU_LAB_PARTY, ...).
void apply_party_env(const Env& env = std::getenv);

// mpu_online_party's: MPU_LAB_EXTRAS, the extras' options by the bits of one number.
void apply_extras_env(const Env& env = std::getenv);

// A test that gives a word itself instead of the options it is made from.
enum class Override { Speeds, ItemsOut }; // MPU_LAB_SPEEDS (word 60), MPU_LAB_ITEMS_OUT (the 20 bits of the items taken out)
std::optional<int32_t> word_override(Override which, const Env& env = std::getenv);

// What each variable does, for the documentation and the test of this file.
struct HookInfo { std::string env; std::string sets; };
std::vector<HookInfo> hooks();

} // namespace mpu_test
