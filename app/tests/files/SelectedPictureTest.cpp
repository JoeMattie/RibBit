#include "OtherSongRig.h"
#include "SavedPicture.h"
#include "songfile/format/SongText.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::SongWindowRig, test::TwoSongs;

namespace {
constexpr int frameAndSpace = 4;

// "Bus" and "Tram" with music that looks different. Bus is open.
struct TwoPictures : TwoSongs {
    TwoPictures()
    {
        write(bus, busSong, 2);
        write(tram, tramSong, 1);
    }

    static Song songOf(int columns, int pitch)
    {
        auto song = makeNewSong();
        slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{pitch}};
        while (static_cast<int>(song.order.size()) < columns)
            song.order.push_back({.patterns = song.order.front().patterns});
        return song;
    }
    static void write(const juce::File& file, const Song& song, int days)
    {
        const auto text = songToText(song, soundRulesOf(controlTable()));
        REQUIRE(text);
        REQUIRE(file.replaceWithText(juce::String{text.value()}, false, false, nullptr));
        setDaysOld(file, days);
    }

    const Song busSong = songOf(5, 48), tramSong = songOf(12, 72);
};

struct PictureRig : SongWindowRig {
    explicit PictureRig(const TwoPictures& songs) : SongWindowRig(songs.folders, songs.bus) {}

    const SongPictureBox& box() { return songWindow()->songPicture(); }
    // Like the screen, it paints again when a picture has come.
    juce::Image shown()
    {
        for (;;) {
            auto& part = const_cast<SongPictureBox&>(box());
            const auto image = part.createComponentSnapshot(part.getLocalBounds());
            if (!box().isDrawing())
                return image;
            REQUIRE(waitUntil([this] { return !box().isDrawing(); }));
        }
    }
    bool shows(const Song& song)
    {
        const auto image = shown();
        const auto side = image.getWidth() - 2 * frameAndSpace;
        const auto layout = songs::songPictureLayout(static_cast<int>(song.order.size()), side, 1);
        const auto expected = songs::songPicture(song, layout, songs::digitShapes(), *look::palette());
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x)
                if (image.getPixelAt(x + frameAndSpace, y + frameAndSpace).withAlpha(1.0f) != expected.getPixelAt(x, y))
                    return false;
        return true;
    }
    bool isEmpty()
    {
        const auto image = shown();
        for (int y = 1; y < image.getHeight() - 1; ++y)
            for (int x = 1; x < image.getWidth() - 1; ++x)
                if (image.getPixelAt(x, y) != juce::Colours::black)
                    return false;
        return true;
    }
    juce::Label& message() { return *test::partOf<juce::Label>(*songWindow()); }
};
} // namespace

TEST_CASE("the SONG window shows the picture of the song that is selected, and then again that of the open one")
{
    const TwoPictures songs;
    PictureRig rig{songs};
    CHECK(rig.shows(songs.busSong));
    rig.choose(0);
    CHECK(rig.shows(songs.tramSong));
    CHECK(rig.box().getWidth() == 476);

    REQUIRE(rig.app.workspace.change(setSlot(0, {0, 0}, Note{.pitch = Pitch{60}})));
    rig.settle();
    CHECK(rig.shows(songs.tramSong)); // A change of the open song has nothing to do with it.
    rig.choose(1);
    CHECK(rig.shows(rig.app.editor.song()));
    CHECK_FALSE(rig.shows(songs.busSong));
}

TEST_CASE("no old picture stands beside a new name")
{
    const TwoPictures songs;
    PictureRig rig{songs};
    REQUIRE(rig.shows(songs.busSong));
    SUBCASE("while the other song is being read")
    {
        rig.songWindow()->songBrowser().choose(pathTo(songs.tram));
        test::deliverMessages();
        REQUIRE(test::find<juce::TextEditor>(*rig.songWindow(), "Title").getText() != "Bus");
        if (rig.songWindow()->isWorking()) {
            CHECK(rig.isEmpty());
            CHECK(rig.button("Save picture").isEnabled()); // It does not flicker for everyone who walks by.
            rig.button("Save picture").onClick();
            CHECK_FALSE(songs.bus.withFileExtension(".png").exists());
            CHECK_FALSE(songs.tram.withFileExtension(".png").exists());
        }
    }
    SUBCASE("when the other song cannot be shown")
    {
        REQUIRE(songs.tram.replaceWithText("A song"));
        rig.songWindow()->songBrowser().refresh();
        rig.settle();
        rig.choose(0);
        CHECK(rig.isEmpty());
        CHECK(rig.message().isVisible());
        CHECK(rig.box().getBounds().contains(rig.message().getBounds()));
        CHECK_FALSE(rig.button("Save picture").isEnabled());
        CHECK(rig.button("Save picture").getTooltip().contains("no picture"));
        rig.choose(1);
        CHECK(rig.button("Save picture").isEnabled());
    }
}

TEST_CASE("Save picture beside a selected song saves the picture of that song, beside its own file")
{
    const TwoPictures songs;
    PictureRig rig{songs};
    const auto tramBefore = test::contentOf(songs.tram);
    rig.choose(0);
    REQUIRE(rig.button("Save picture").isEnabled());
    rig.button("Save picture").onClick();
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title.contains("Tram.png"));
    CHECK(test::isPictureOf(songs.tramSong, songs.tram.withFileExtension(".png")));
    CHECK_FALSE(songs.bus.withFileExtension(".png").exists());
    CHECK(test::contentOf(songs.tram) == tramBefore);
    CHECK(rig.desk.file() == songs.bus);
    rig.answer("OK");
}

TEST_CASE("what there is to say about a song stands below its picture, which is smaller then and still whole")
{
    const TwoPictures songs;
    REQUIRE(juce::File{SONGFILE_FORMAT_TESTS}.getChildFile("later/FourOscillators.rib").copyFileTo(songs.tram));
    TwoSongs::setDaysOld(songs.tram, 1);
    PictureRig rig{songs};
    rig.choose(0);
    CHECK(rig.message().isVisible());
    CHECK(rig.box().getWidth() == rig.box().getHeight());
    CHECK(rig.box().getWidth() > 380);
    CHECK_FALSE(rig.box().getBounds().intersects(rig.message().getBounds()));
    CHECK_FALSE(rig.isEmpty());
    rig.choose(1);
    CHECK_FALSE(rig.message().isVisible());
    CHECK(rig.box().getWidth() == 476);
}
