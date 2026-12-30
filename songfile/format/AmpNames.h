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

} // namespace iconsequence
