#pragma once

namespace iconsequence {

/// For a button that a key of the computer presses too. The guide beside Cut finds all of them on the page.
class HasKey {
public:
    virtual ~HasKey() = default;

    /// What the key says, such as F1. Empty while it does something else. It is asked anew each time, because somebody
    /// can choose another keyboard while the app runs.
    std::function<juce::String()> keyNow = [] { return juce::String{}; };
};

/// How this system writes a letter with Cmd or Ctrl.
inline juce::String withCommandKey(const juce::String& letter)
{
#if JUCE_MAC
    return "Cmd+" + letter;
#else
    return "Ctrl+" + letter;
#endif
}

/// Whether a click on the middle of this part would get there, and not to something that lies over it. The pause after
/// a click that has closed something does not count.
bool isInReach(const juce::Component&);

/// Whether a number, a text or a list takes every key now, also those that it has no use for.
bool isTypingOrChoosing();

} // namespace iconsequence
