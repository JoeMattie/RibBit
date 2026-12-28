// The SONG window while two songs are open. The files are real.

#include "OtherSongRig.h"
#include "shell/Picture.h"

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
    // What stands between Cancel and Delete, from the top. None of it covers another one, and all of it can be read.
    juce::StringArray notes()
    {
        std::map<int, const juce::Component*> found;
        const auto place = button("Cancel").getBounds().getUnion(button("Delete").getBounds());
        for (const auto* child : songWindow()->getChildren())
            if (child->isVisible() && place.contains(child->getBounds()) &&
                dynamic_cast<const juce::Button*>(child) == nullptr)
                REQUIRE(found.emplace(child->getY(), child).second);
        juce::StringArray all;
        auto end = button("Cancel").getY();
        for (const auto& [top, note] : found) {
            const auto* label = dynamic_cast<const juce::Label*>(note);
            const auto text = label != nullptr ? label->getText() : note->getTitle();
            CAPTURE(text);
            constexpr int spaceForDot = 18;
            const auto width = juce::GlyphArrangement::getStringWidthInt(look::font::body(), text);
            CHECK(width + (label != nullptr ? 0 : spaceForDot) <= note->getWidth());
            CHECK(static_cast<float>(note->getHeight()) >= look::font::body().getHeight());
            CHECK(note->getX() >= button("Cancel").getRight());
            CHECK(note->getRight() <= button("Delete").getX());
            CHECK(top >= end);
            end = note->getBottom();
            all.add(text);
        }
        return all;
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

TEST_CASE("the reason why Overwrite is grey can be read beside the note about unsaved changes")
{
    const juce::String reason = "This song is open in A.", unsaved = "Your open song has unsaved changes.";
    const test::TwoSongs songs;
    BothRig rig{songs};
    rig.show(WhichSong::b);
    CHECK(rig.notes().isEmpty());
    rig.choose(1);
    REQUIRE(rig.names() == "Tram, [Bus]");
    CHECK(rig.notes() == juce::StringArray{reason});
    rig.edit(150);
    rig.settle();
    CHECK(rig.notes() == juce::StringArray{reason, unsaved});
    rig.choose(0);
    CHECK(rig.notes() == juce::StringArray{unsaved});
    rig.choose(1);
    CHECK(rig.notes() == juce::StringArray{reason, unsaved});
}

// Draws the window when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of the SONG window with both songs"
TEST_CASE("pictures of the SONG window with both songs")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        const test::TwoSongs songs;
        BothRig rig{songs};
        const auto save = [&](const juce::String& name) {
            for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.window.setSize(size.x, size.y); // Or a click could land beside it.
                rig.page.setSize(size.x, size.y);
                rig.settle();
                CHECK(rig.waitUntil([&rig] { return !rig.songWindow()->songPicture().isDrawing(); }));
                const auto file = juce::File{folder}.getChildFile(name + "-" + juce::String{size.x} + ".png");
                CHECK(savePicture(rig.page, file).wasOk());
            }
        };
        rig.show(WhichSong::b);
        rig.choose(1);
        save("song-both");
        rig.edit(150);
        rig.settle();
        save("song-both-unsaved");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
