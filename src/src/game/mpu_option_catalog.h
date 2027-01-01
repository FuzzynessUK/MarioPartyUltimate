#pragma once
// The names of Board Changes' options, kept in one place (docs/fase2, part 2a): what each is called, its choices in the
// order the screens show them (not the order of their numbers: Boo shows Mario Party (1) before Mario Party 2 and 3 (0)),
// and what it does. The mouse menu (ultimate_ui.cpp) builds its lines from this, and so will the pages inside MP3's party
// setup (Fase 2d): one list of names, as mpu_options.def is one list of values.

#include <string>
#include <utility>
#include <vector>

#include "mpu_options.h"

namespace mpu_catalog {

using Choices = std::vector<std::pair<int, std::string>>;

struct Entry {
    mpu_opts::Id id;
    const char* name;  // "Chaos Mode"
    const char* title; // "CHAOS MODE", over its choices
    Choices choices;   // (value, text), in the order shown
    const char* about; // what it does, shown with its choices
};

// The entry of an option; nullptr for one that has none (Board Changes doesn't show it).
const Entry* find(mpu_opts::Id id);
// All of them, in Board Changes' order.
const std::vector<Entry>& all();
// The text of a value, "" if it isn't one of its choices.
std::string choice_text(mpu_opts::Id id, int value);

} // namespace mpu_catalog
