#pragma once

namespace iconsequence {

// One line for the person's reading: what is playing the sound and how well, or what is wrong.
juce::String describe(const SoundStatus&);

// What to tell the person about the computer keeping up with the sound, or nothing while it does.
juce::String describeOverload(const SoundStatus&);

} // namespace iconsequence
