#pragma once

namespace iconsequence {

// Files that have to be on the disk before the app closes, besides the song: the person's own sounds.
class OtherFiles {
public:
    virtual ~OtherFiles() = default;

    // Finishes every file, and asks about what would be lost. Then says whether the app may close.
    virtual void finish(std::function<void(bool mayClose)> then) = 0;
    // Whether nothing new has come since then.
    virtual bool areFinished() const = 0;
};

} // namespace iconsequence
