#include "../synth/HiddenWindow.h"
#include "PageRig.h"
#include "RealRig.h"

using namespace iconsequence;

namespace {
juce::MemoryBlock contentOf(const juce::File& file)
{
    juce::MemoryBlock content;
    REQUIRE(file.loadFileAsData(content));
    return content;
}

// Two real songs. "Bus" is the older one.
struct TwoSongs {
    TwoSongs()
    {
        test::RealRig rig{folders};
        rig.edit(120);
        rig.saveIn(tram);
        rig.edit(133);
        rig.saveIn(bus);
        const auto now = juce::Time::getCurrentTime();
        REQUIRE(tram.setLastModificationTime(now - juce::RelativeTime::days(1)));
        REQUIRE(bus.setLastModificationTime(now - juce::RelativeTime::days(2)));
    }

    const test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    const juce::File bus = folders.songs.getChildFile("Bus.rib");
    const juce::File tram = folders.songs.getChildFile("Tram.rib");
};

// "Bus" is open and has a change that is not saved. In the list, "Tram" is chosen.
struct OtherChosen : test::RealRig {
    explicit OtherChosen(const TwoSongs& songs) : RealRig(songs.folders)
    {
        open(songs.bus);
        test::PageRig::button(filesArea(), "Song").onClick();
        REQUIRE(waitUntil([this] { return names() == "Tram, [Bus]*"; }));
        click(placeOfRow(0));
        REQUIRE(waitUntil([this] { return names() == "[Tram], Bus*"; }));
        edit(150);
    }

    FilesArea& filesArea() { return *test::partOf<FilesArea>(page); }
    SongWindow& songWindow() { return *test::partOf<SongWindow>(page); }

    // The rows as the list has them. The chosen one is in brackets, and the open one has a star.
    juce::String names()
    {
        auto& list = *test::partOf<juce::ListBox>(songWindow());
        juce::StringArray all;
        for (int row = 0; row < list.getListBoxModel()->getNumRows(); ++row) {
            const auto text = list.getListBoxModel()->getNameForRow(row);
            const auto name = text.upToFirstOccurrenceOf(",", false, false);
            all.add((list.isRowSelected(row) ? "[" + name + "]" : name) + (text.endsWith("open now") ? "*" : ""));
        }
        return all.joinIntoString(", ");
    }
    juce::Point<int> placeOfRow(int row)
    {
        auto& list = *test::partOf<juce::ListBox>(songWindow());
        return page.getLocalPoint(&list, list.getRowPosition(row, true).getCentre());
    }
    void click(juce::Point<int> place)
    {
        time += 5000;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        test::deliverMessages();
    }

    juce::int64 time = 1'000'000;
    PageView page{model};
    test::HiddenWindow window{page};
};
} // namespace

TEST_CASE("while another song is chosen, each way to save writes only the file of the open song")
{
    const TwoSongs songs;
    const auto busBefore = contentOf(songs.bus);
    const auto tramBefore = contentOf(songs.tram);
    const auto tramSaved = songs.tram.getLastModificationTime();
    OtherChosen rig{songs};
    CHECK(contentOf(songs.bus) == busBefore); // The click in the list has written nothing.
    CHECK(contentOf(songs.tram) == tramBefore);

    SUBCASE("Save in the window")
    {
        auto& save = test::PageRig::button(rig.songWindow(), "Save");
        rig.click(rig.page.getLocalPoint(&save, save.getLocalBounds().getCentre()));
    }
    SUBCASE("Save at the top left of the page")
    {
        test::PageRig::button(rig.filesArea(), "Save").onClick();
    }
    SUBCASE("the shortcut")
    {
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{'s', test::command, 0});
        rig.window.getPeer()->handleKeyUpOrDown(false);
    }
    // The row of the open song goes to the top with its new time, and the other one stays chosen.
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges() && rig.names() == "Bus*, [Tram]"; }));
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == songs.bus);
    CHECK(rig.tempo() == Tempo{150});

    CHECK(contentOf(songs.tram) == tramBefore);
    CHECK(songs.tram.getLastModificationTime() == tramSaved);
    CHECK(contentOf(songs.bus) != busBefore);
    CHECK(songs.bus.getLastModificationTime() > tramSaved);
    CHECK(songs.folders.songs.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 2);

    test::RealRig next{songs.folders};
    next.open(songs.bus);
    CHECK(next.tempo() == Tempo{150});
    next.open(songs.tram);
    CHECK(next.tempo() == Tempo{120});
}
