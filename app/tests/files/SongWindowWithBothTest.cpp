// The SONG window while two songs are open. The files are real.

#include "OtherSongRig.h"

using namespace iconsequence;

namespace {
// "Bus" by Bo is open in A.
struct BothRig : test::SongWindowRig {
    explicit BothRig(const test::TwoSongs& songs) : SongWindowRig(songs.folders, songs.bus) {}

    void show(WhichSong song)
    {
        REQUIRE(desk.canChangeSongs());
        desk.show(song);
        settle();
    }
    juce::TextEditor& field(const char* name) { return test::find<juce::TextEditor>(*songWindow(), name); }
    // As a screen reader says it, without the date.
    juce::String markOf(int row)
    {
        const auto text = list().getListBoxModel()->getNameForRow(row + 1);
        return text.fromLastOccurrenceOf(", ", false, false);
    }
};
} // namespace

TEST_CASE("the SONG window stays open when the other song comes into view, and shows that one")
{
    const test::TwoSongs songs;
    BothRig rig{songs};
    REQUIRE(rig.names() == "Tram, [Bus]*");
    CHECK(rig.field("Author").getText() == "Bo");

    rig.show(WhichSong::b);
    REQUIRE(rig.songWindow() != nullptr);
    CHECK(rig.names() == "Tram, Bus");
    CHECK(rig.markOf(1) == "open in A");
    CHECK(rig.field("Author").isEmpty());
    CHECK_FALSE(rig.field("Author").isReadOnly());
    CHECK(rig.button("Open").isEnabled() == false); // Nothing is chosen.

    rig.open(songs.tram);
    test::deliverMessages();
    REQUIRE(rig.songWindow() == nullptr); // As after every Open.
    rig.openSongWindow();
    CHECK(rig.names() == "[Tram]*, Bus");
    CHECK(rig.field("Author").getText() == "Ida");
    rig.show(WhichSong::a);
    REQUIRE(rig.songWindow() != nullptr);
    CHECK(rig.names() == "Tram, [Bus]*");
    CHECK(rig.markOf(0) == "open in B");
    CHECK(rig.field("Title").getText() == "Bus");
    CHECK(rig.field("Author").getText() == "Bo");
    CHECK(rig.tempo() == Tempo{133});
}

TEST_CASE("a title that was typed for one song is not there for the other, and is gone after the way back")
{
    const test::TwoSongs songs;
    BothRig rig{songs};
    rig.field("Title").selectAll();
    rig.field("Title").insertTextAtCaret("Late bus");
    rig.settle();
    REQUIRE(rig.button("Rename").isEnabled());
    rig.show(WhichSong::b);
    CHECK(rig.field("Title").getText() == "New song");
    rig.show(WhichSong::a);
    CHECK(rig.field("Title").getText() == "Bus");
    CHECK_FALSE(rig.button("Save").isEnabled()); // And not Rename. There is nothing to save.
    CHECK(songs.bus.existsAsFile());
}

TEST_CASE("the song of the other place cannot be deleted or overwritten in the SONG window")
{
    const test::TwoSongs songs;
    BothRig rig{songs};
    rig.choose(0);
    REQUIRE(rig.names() == "[Tram], Bus*");
    CHECK(rig.button("Delete").isEnabled());
    CHECK(rig.button("Overwrite").isEnabled());

    rig.show(WhichSong::b);
    rig.choose(1);
    REQUIRE(rig.names() == "Tram, [Bus]");
    CHECK(rig.markOf(1) == "open in A");
    CHECK_FALSE(rig.button("Delete").isEnabled());
    CHECK_FALSE(rig.button("Overwrite").isEnabled());
    CHECK(rig.button("Open").isEnabled()); // It leads to A.
    rig.choose(0);
    CHECK(rig.button("Delete").isEnabled());
    CHECK(rig.button("Overwrite").isEnabled());
}

TEST_CASE("Open on the song of the other place leads there, with the SONG window still open")
{
    const test::TwoSongs songs;
    BothRig rig{songs};
    rig.show(WhichSong::b);
    rig.choose(1);
    REQUIRE(rig.names() == "Tram, [Bus]");
    CHECK(rig.button("Open").isEnabled());
    rig.click(rig.button("Open"));
    rig.answer("Show A");
    rig.settle();
    CHECK(rig.desk.songInView() == WhichSong::a);
    REQUIRE(rig.songWindow() != nullptr);
    CHECK(rig.names() == "Tram, [Bus]*");
    CHECK(rig.desk.question() == nullptr);
}
