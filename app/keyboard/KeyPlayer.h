#pragma once

#include "../controls/Workspace.h"

namespace iconsequence {

/// Sounds the keys that are pressed on the cursor's track, and writes them while writing is on.
///
/// A track plays one note at a time, so the last key pressed counts. It sounds until that key is let go.
class KeyPlayer {
public:
    KeyPlayer(LiveEngine&, Workspace&);
    ~KeyPlayer() { silence(); }

    void press(Pitch);
    void release(Pitch);
    void silence();

private:
    struct Sounding {
        int track;
        Pitch pitch;
    };

    LiveEngine& engine;
    Workspace& workspace;
    std::optional<Sounding> sounding;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyPlayer)
};

} // namespace iconsequence
