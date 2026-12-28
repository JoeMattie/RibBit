#pragma once

namespace iconsequence {

/// Catches two releases that JUCE does not hear of on Windows when several fingers can touch a window. Without them, a
/// key would sound on.
///
/// - Windows can take a finger away, for one of its own gestures or for another window, and does not say that it went
///   up. The mouse would do nothing after that, because JUCE waits for the finger. Now it goes up where it was last.
/// - While a finger is down, JUCE leaves out whatever the mouse does, also when its button goes up.
///
/// Does nothing on other systems. The window is the one of the system, and may be the same as in an earlier call.
void catchLostReleases(void* window);

/// The mouse has no button down any more. Does nothing if JUCE has heard of that.
void releaseMouse(juce::ComponentPeer& window);

} // namespace iconsequence
