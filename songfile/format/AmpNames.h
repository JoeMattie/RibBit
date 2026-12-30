#pragma once

#include "core/model/Amp.h"

#include <string_view>

namespace iconsequence {

/// What the model of an amp is called in a file.
constexpr std::string_view nameInFile(Amp::Model model)
{
    switch (model) {
    case Amp::Model::britishCrunch: return "british_crunch";
    case Amp::Model::acoustic: return "acoustic";
    case Amp::Model::metal: return "metal";
    case Amp::Model::bass: return "bass";
    case Amp::Model::tinyRadio: return "tiny_radio";
    case Amp::Model::americanClean: return "american_clean";
    case Amp::Model::americanTweed: return "american_tweed";
    case Amp::Model::britishChime: return "british_chime";
    }
    return {};
}

/// What the speaker box of an amp is called in a file.
constexpr std::string_view nameInFile(Amp::Box box)
{
    switch (box) {
    case Amp::Box::standard: return "standard";
    case Amp::Box::smallBox: return "small";
    case Amp::Box::open: return "open";
    case Amp::Box::wall: return "wall";
    case Amp::Box::direct: return "direct";
    }
    return {};
}

/// What the microphone position of an amp is called in a file.
constexpr std::string_view nameInFile(Amp::Mic mic)
{
    switch (mic) {
    case Amp::Mic::nearCenter: return "near_center";
    case Amp::Mic::nearRim: return "near_rim";
    case Amp::Mic::farCenter: return "far_center";
    case Amp::Mic::farRim: return "far_rim";
    }
    return {};
}

} // namespace iconsequence
