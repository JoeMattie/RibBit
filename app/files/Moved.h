#pragma once

#include "songfile/storage/SaveEnd.h"

namespace iconsequence {

// How it went when somebody moved something into a folder.
struct Moved {
    juce::String name, folder; // As people see them.
    RenameEnd end;
};

} // namespace iconsequence
