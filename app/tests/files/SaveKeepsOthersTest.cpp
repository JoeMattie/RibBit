#include "OtherSongRig.h"

using namespace iconsequence;
using test::contentOf, test::OtherChosen, test::TwoSongs;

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
        rig.click(rig.button("Save (Current)"));
    }
    SUBCASE("Save at the top left of the page")
    {
        test::PageRig::button(rig.filesArea(), "Save").onClick();
    }
    SUBCASE("the shortcut")
    {
        rig.type(juce::KeyPress{'s', test::command, 0});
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
