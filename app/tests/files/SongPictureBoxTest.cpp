#include "PageRig.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::PageRig;

namespace {
constexpr int side = 468, frameAndSpace = 4;

struct BoxRig {
    BoxRig() { box.setSize(side + 2 * frameAndSpace, side + 2 * frameAndSpace); }

    // Like the screen, it paints once more when a picture is there.
    juce::Image shown(float pixelsInUnit = 1)
    {
        for (;;) {
            const auto image = box.createComponentSnapshot(box.getLocalBounds(), true, pixelsInUnit);
            if (!box.isDrawing())
                return image;
            waitForPicture();
        }
    }

    void waitForPicture()
    {
        const auto start = juce::Time::getMillisecondCounter();
        while (box.isDrawing()) {
            juce::Thread::sleep(1);
            test::deliverMessages();
            REQUIRE(juce::Time::getMillisecondCounter() - start < 20000);
        }
    }

    SongPictureBox box;
};

Song songWithNote(int columns, Pitch pitch)
{
    auto song = makeNewSong();
    slotIn(song, 0, {0, 0}) = Note{.pitch = pitch};
    while (static_cast<int>(song.order.size()) < columns)
        song.order.push_back({.patterns = song.order.front().patterns});
    return song;
}

bool shows(const juce::Image& image, const Song& song, float pixelsInUnit = 1)
{
    const auto pixels = juce::roundToInt(side * pixelsInUnit);
    const auto layout = songs::songPictureLayout(static_cast<int>(song.order.size()), pixels, pixelsInUnit);
    const auto expected = songs::songPicture(song, layout, songs::digitShapes(), *look::palette());
    const auto corner = juce::roundToInt(frameAndSpace * pixelsInUnit);
    for (int y = 0; y < pixels; ++y)
        for (int x = 0; x < pixels; ++x)
            if (image.getPixelAt(corner + x, corner + y).withAlpha(1.0f) != expected.getPixelAt(x, y))
                return false;
    return true;
}
} // namespace

TEST_CASE("the box shows the picture of the song, sharp on a usual and on a sharp screen")
{
    BoxRig rig;
    const auto song = songWithNote(7, Pitch{60});
    rig.box.show(song);
    CHECK(shows(rig.shown(), song));
    CHECK(shows(rig.shown(2), song, 2));
}

TEST_CASE("the picture follows each change, and the last of several counts")
{
    BoxRig rig;
    rig.box.show(songWithNote(1, Pitch{40}));
    rig.shown();
    const auto last = songWithNote(3, Pitch{70});
    rig.box.show(songWithNote(2, Pitch{50}));
    rig.box.createComponentSnapshot(rig.box.getLocalBounds()); // Asks for the picture of two columns.
    REQUIRE(rig.box.isDrawing());
    rig.box.show(last);
    CHECK(shows(rig.shown(), last));
}

TEST_CASE("the last picture stays until the new one is there")
{
    BoxRig rig;
    const auto before = songWithNote(2, Pitch{40});
    rig.box.show(before);
    rig.shown();
    rig.box.show(songWithNote(5, Pitch{70}));
    CHECK(shows(rig.box.createComponentSnapshot(rig.box.getLocalBounds()), before));
    CHECK(rig.box.isDrawing());
}

TEST_CASE("typing a title or an author draws no new picture")
{
    BoxRig rig;
    auto song = songWithNote(2, Pitch{40});
    rig.box.show(song);
    rig.shown();
    song.name = "Night bus";
    song.author = "Somebody";
    rig.box.show(song);
    rig.box.createComponentSnapshot(rig.box.getLocalBounds());
    CHECK_FALSE(rig.box.isDrawing());
}

TEST_CASE("the SONG window shows the open song as a square under its buttons, and the comment of an old song stays")
{
    PageRig rig;
    auto song = songWithNote(4, Pitch{60});
    song.comment = "The bass comes in too early.";
    REQUIRE(rig.app.workspace.openSong(song));
    auto& window = rig.openSongWindow();
    auto& box = *test::partOf<SongPictureBox>(window);
    CHECK(box.getBounds() == juce::Rectangle{0, 192, 476, 476});
    CHECK(window.getLocalBounds().contains(box.getBounds()));

    REQUIRE(rig.app.workspace.change(renameSong("Night bus")));
    rig.settle();
    CHECK(rig.app.editor.song().comment == song.comment);
}
