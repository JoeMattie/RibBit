#pragma once

#include "core/model/Instrument.h"
#include "songfile/format/SoundRules.h"

#include <string>

namespace iconsequence {

/// A short text that tells one state of a sound from another, by its settings and its drawn waves as they are meant.
///
/// The name, the colour and the form of the file do not count. Neither does a setting with the value that a file means
/// when it leaves it out, so a later app that knows more settings finds the same text for the same sound. Songs have
/// this text, so never change what it is made of: Save would ask once more in each of them.
std::string stateOf(const Instrument& sound, const SoundRules& rules);

} // namespace iconsequence
