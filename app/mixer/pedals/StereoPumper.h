#pragma once

#include "PedalDesign.h"
#include "../../grid/LineMotion.h"

namespace iconsequence::mixer {

// "Dolphin Jumper": a car stereo with dolphins on its screen. Seven keys choose a setting, and one dial changes it.
inline constexpr int stereoPumperWidth = 452;
std::shared_ptr<const PedalDesign> stereoPumper();

// How many steps of its bars are lit, up to 10, while it takes away so many decibels.
int stereoLevel(float decibels);

// How far the song has come in its pattern, for the dolphins. Each step has two pictures of the same length. A step so
// short that the mixer could miss one of them keeps the first, because a picture that is missing now and then looks
// worse than one that never comes.
int halfStepsAt(const LineMotion::Step&);

} // namespace iconsequence::mixer
