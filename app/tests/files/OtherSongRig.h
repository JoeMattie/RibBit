#pragma once

#include "../HiddenWindow.h"
#include "PageRig.h"
#include "RealRig.h"

namespace iconsequence::test {

inline juce::MemoryBlock contentOf(const juce::File& file)
{
    juce::MemoryBlock content;
    REQUIRE(file.loadFileAsData(content));
    return content;
}

// Two real songs. "Bus" is the older one.
struct TwoSongs {
    TwoSongs()
    {
        RealRig rig{folders};
        const auto describe = [&rig](const char* author, const char* comment, int tempo) {
            REQUIRE(rig.app.workspace.change(setAuthor(author)));
            REQUIRE(rig.app.workspace.change(setComment(comment)));
            rig.edit(tempo);
        };
        describe("Ida", "First line\nSecond line", 120);
        rig.saveIn(tram);
        describe("Bo", "Needs a bridge", 133);
        rig.saveIn(bus);
        setDaysOld(tram, 1);
        setDaysOld(bus, 2);
    }

    static void setDaysOld(const juce::File& file, int days)
    {
        REQUIRE(file.setLastModificationTime(juce::Time::getCurrentTime() - juce::RelativeTime::days(days)));
    }

    const TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    const juce::File bus = folders.songs.getChildFile("Bus.rib");
    const juce::File tram = folders.songs.getChildFile("Tram.rib");
};

// The whole page with real songs, and with the SONG window open.
struct SongWindowRig : RealRig {
    explicit SongWindowRig(const AppFolders& usedFolders, const juce::File& toOpen = {}) : RealRig(usedFolders)
    {
        REQUIRE(waitUntil([this] { return desk.canChangeSongs(); })); // First it looks for songs from a crash.
        if (toOpen != juce::File{})
            open(toOpen);
        openSongWindow();
    }

    void openSongWindow()
    {
        PageRig::button(filesArea(), "Song").onClick();
        REQUIRE(songWindow() != nullptr);
        settle();
    }
    void settle()
    {
        const auto isAtRest = [this] { return songWindow() == nullptr || !songWindow()->isWorking(); };
        deliverMessages();
        REQUIRE(waitUntil(isAtRest));
        deliverMessages();
        REQUIRE(waitUntil(isAtRest));
    }

    FilesArea& filesArea() { return *partOf<FilesArea>(page); }
    SongWindow* songWindow() { return partOf<SongWindow>(page); }
    juce::Button& button(const juce::String& text) { return PageRig::button(*songWindow(), text); }
    juce::ListBox& list() { return *partOf<juce::ListBox>(*songWindow()); }

    // The rows below the way up as the list has them. The chosen one is in brackets, and the open one has a star.
    juce::String names()
    {
        juce::StringArray all;
        for (int row = 1; row < list().getListBoxModel()->getNumRows(); ++row) {
            const auto text = list().getListBoxModel()->getNameForRow(row);
            const auto name = text.upToFirstOccurrenceOf(",", false, false);
            all.add((list().isRowSelected(row) ? "[" + name + "]" : name) + (text.endsWith("open now") ? "*" : ""));
        }
        return all.joinIntoString(", ");
    }
    void choose(int row) { click(page.getLocalPoint(&list(), list().getRowPosition(row + 1, true).getCentre())); }
    void click(const juce::Component& part) { click(page.getLocalPoint(&part, part.getLocalBounds().getCentre())); }
    void click(juce::Point<int> place)
    {
        time += 5000;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        settle();
    }
    void type(const juce::KeyPress& key)
    {
        window.getPeer()->handleKeyPress(key);
        window.getPeer()->handleKeyUpOrDown(false);
        settle();
    }

    juce::int64 time = 1'000'000;
    PageView page{model};
    HiddenWindow window{page};
};

// "Bus" is open and has a change that is not saved. In the list, "Tram" is chosen.
struct OtherChosen : SongWindowRig {
    explicit OtherChosen(const TwoSongs& songs) : SongWindowRig(songs.folders, songs.bus)
    {
        REQUIRE(names() == "Tram, [Bus]*");
        choose(0);
        REQUIRE(names() == "[Tram], Bus*");
        edit(150);
        settle();
    }
};

} // namespace iconsequence::test
