#pragma once

#include "songfile/storage/SaveEnd.h"

#include <optional>

namespace iconsequence {

// How it went when somebody moved something into a folder.
struct Moved {
    juce::String name, folder; // As people see them.
    int files = 1; // An entry of the list can stand for several.
    std::optional<SaveProblem> whyNot = {}; // Empty when it is there.
};

} // namespace iconsequence
