#pragma once

#include "core/model/Eq.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace iconsequence {

// Before eqTypesVersion, there were three types. A "shelf" and a "pass" stood only on the first band, for the tones
// below it, and on the last one, for those above it. Files still say so there, and older apps open them without a
// message. Every other type has a name of its own. The bands count from 0 here.

/// What a file calls the type of this band.
std::string_view nameInFile(EqBand::Type type, std::size_t band);

/// The way back. Empty for a name that this app does not know, and for an old one where no old app had it.
std::optional<EqBand::Type> typeFromFile(std::string_view name, std::size_t band);

/// Whether an app from before eqTypesVersion does not have this type on this band.
bool isLaterType(EqBand::Type type, std::size_t band);

/// The same three for a word that an automation note gives to a control. ControlChanges have the new names, and a word
/// for another control stays as it is.
std::string_view wordInFile(std::string_view control, std::string_view word);
std::string_view wordFromFile(std::string_view control, std::string_view word);
bool isLaterWord(std::string_view control, std::string_view word);

} // namespace iconsequence
