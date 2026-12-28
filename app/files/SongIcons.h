#pragma once

#include "../songs/SongPicture.h"
#include "LatestAnswer.h"
#include "SongBrowser.h"
#include "songfile/format/SoundRules.h"

namespace iconsequence {

// The pictures of songs as their files were last saved. A thread of its own reads one song after the other and draws
// it, because a drive can take as long as it likes. Nothing of this is kept on the disk.
class SongIcons {
public:
    explicit SongIcons(Disk&); // Has to be there until the app ends, because nobody waits for the thread.

    std::function<void()> onNewIcon;

    // Which songs to draw, those that are needed first at the front. What it has of others may go. Each picture is a
    // square with this side, in pixels of the screen.
    void want(std::vector<SongBrowser::Row> songs, int side, float pixelsInUnit);
    // Null until there is an answer. The picture is an invalid one if the song cannot be read, or not without fetching
    // it from the cloud. While a new one is on its way, this gives the old one.
    const juce::Image* find(const SongBrowser::Row&) const;
    // Call it when somebody goes to another folder. Nobody waits any longer for the last answer, and what could not be
    // read gets another try.
    void startAgain();

    // For tests, which have to wait for it.
    bool isWorking() const { return reading.isWaiting(); }

private:
    struct Icon {
        std::optional<std::filesystem::file_time_type> changed; // The file that was drawn.
        int side;
        std::shared_ptr<const look::Palette> palette; // Only compared: a picture of another skin has to be drawn again.
        juce::Image picture;
    };
    // What the thread uses. It can still go on when this is gone.
    struct Tools {
        Disk& disk;
        SoundRules rules;
        songs::DigitShapes digits;
    };

    static juce::Image draw(const Tools&, const look::Palette&, const std::filesystem::path& song, int side,
                            float pixelsInUnit);
    bool isThere(const SongBrowser::Row&) const;
    void drawNext();

    const std::shared_ptr<const Tools> tools;
    std::vector<SongBrowser::Row> wanted;
    int side = 0;
    float pixelsInUnit = 1;
    std::map<std::filesystem::path, Icon> icons;
    LatestAnswer reading;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongIcons)
};

} // namespace iconsequence
