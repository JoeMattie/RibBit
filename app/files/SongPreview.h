#pragma once

#include "DriveWait.h"
#include "LatestAnswer.h"
#include "SongBrowser.h"
#include "songfile/format/SoundRules.h"

namespace iconsequence {

// A song file as somebody sees it who has not opened it.
struct SeenSong {
    SongState song;       // Null when it cannot be shown.
    juce::String message; // Why not, or that not all of it is as it was.
    bool isDamaged = false; // It was read, but it is no song that this app can show.
};

// Only reads. A song that is only in the cloud stays there. Use another thread than the screen's.
SeenSong lookAtSong(Disk&, const std::filesystem::path&, const SoundRules&);

// What the SONG window shows of a song that is selected but not open. It never touches the open one.
//
// The drive can take as long as it likes. Only the newest request counts, and until its answer is there, there is
// nothing, so nobody sees an old song beside a new name.
class SongPreview final : private juce::Timer {
public:
    explicit SongPreview(const BrowsedDisk&);

    std::function<void()> changed = [] {}; // Something has arrived.

    void show(const SongBrowser::Row& song); // Does nothing for the song that it has, unless its file has changed.
    void showNothing();

    bool isOn() const { return shown.has_value(); }
    const SongState& song() const { return seen.song; } // Null until it was read, and when it cannot be shown.
    juce::String title() const; // The name of its file. In Version mode, this is the newest version.
    juce::String message() const;

    // For tests, which have to wait for it.
    bool isWorking() const { return isTimerRunning() || reading.isWaiting(); }

private:
    void read();
    void timerCallback() override;

    const BrowsedDisk disk;
    const std::shared_ptr<const SoundRules> rules; // Threads that still wait for a drive share them.
    std::optional<SongBrowser::Row> shown;
    SeenSong seen;
    juce::uint32 askedAt = 0;
    DriveWait forSong;
    LatestAnswer reading;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongPreview)
};

} // namespace iconsequence
