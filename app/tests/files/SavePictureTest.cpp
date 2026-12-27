#include "ExportRig.h"

using namespace iconsequence;
using test::PageRig;

namespace {
struct PicturePage : PageRig {
    PicturePage()
    {
        REQUIRE(folders.songs.createDirectory().wasOk());
        REQUIRE(app.workspace.openSong(test::longTune()));
        settle();
        openSongWindow();
    }
    juce::Button& saveButton() { return button(*songWindow(), "Save picture"); }
    void savePicture()
    {
        press(*songWindow(), "Save picture");
        settle();
    }

    // The whole open song, as the window shows it on a sharp screen.
    bool isPictureOfTheSong(const juce::File& file)
    {
        constexpr int side = 936;
        const auto& song = app.editor.song();
        const auto layout = songs::songPictureLayout(static_cast<int>(song.order.size()), side, 2);
        const auto expected = songs::songPicture(song, layout, songs::digitShapes());
        const auto saved = juce::PNGImageFormat::loadFrom(file);
        if (saved.getBounds() != expected.getBounds())
            return false;
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x)
                if (saved.getPixelAt(x, y) != expected.getPixelAt(x, y))
                    return false;
        return true;
    }
    int filesInSongs() const { return folders.songs.getNumberOfChildFiles(juce::File::findFiles); }

    const juce::File png = folders.songs.getChildFile("Bus.png");
};
} // namespace

TEST_CASE("Save picture writes the picture of the song beside its file, with the same name")
{
    PicturePage rig;
    rig.saveOpenSongAs("Bus");
    rig.edit();
    rig.settle();
    rig.savePicture();
    CHECK(rig.isPictureOfTheSong(rig.png));
    CHECK(rig.filesInSongs() == 1);
    CHECK(rig.windows->isOpen() == false);
    CHECK(rig.asked().contains("Saved"));
    CHECK(rig.asked().contains("Bus.png"));
    CHECK(rig.askedText().contains(rig.folders.songs.getFileName()));
    CHECK(rig.desk.hasUnsavedChanges()); // It is no save of the song.
    rig.answer("Show in folder");
    CHECK(rig.shownInFolder == std::vector{rig.png});
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.songWindow() != nullptr);
}

TEST_CASE("Save picture is grey while the song has no file, and says why")
{
    PicturePage rig;
    CHECK_FALSE(rig.saveButton().isEnabled());
    CHECK(rig.saveButton().getTooltip().contains("Save the song first"));
    rig.saveOpenSongAs("Bus");
    CHECK(rig.saveButton().isEnabled());
    CHECK_FALSE(rig.saveButton().getTooltip().contains("Save the song first"));
    rig.desk.newSong();
    rig.settle();
    CHECK_FALSE(rig.saveButton().isEnabled());
}

TEST_CASE("Save picture asks before it replaces a file")
{
    PicturePage rig;
    rig.saveOpenSongAs("Bus");
    rig.putOnDisk(rig.png, "My own drawing");
    rig.savePicture();
    CHECK(rig.asked().contains("There already is a file"));
    CHECK(rig.png.loadFileAsString() == "My own drawing");
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.png.loadFileAsString() == "My own drawing");
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.asked().contains("Saved"));
        CHECK(rig.isPictureOfTheSong(rig.png));
    }
    SUBCASE("Other name")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        CHECK(rig.windows->heading == "Save picture");
        CHECK(rig.windows->startedAt == rig.png.getSiblingFile("Bus 2.png"));
        const auto other = rig.disk.folder.getChildFile("Bus on the wall.png");
        rig.windows->choose(other);
        rig.settle();
        CHECK(rig.isPictureOfTheSong(other));
        CHECK(rig.png.loadFileAsString() == "My own drawing");
        rig.answer("OK");

        rig.desk.exportProjectFile(); // The exports go on where they were.
        rig.settle();
        CHECK(rig.windows->startedAt.getParentDirectory() == rig.folders.exports);
    }
    CHECK(rig.filesInSongs() == 1);
}

TEST_CASE("a picture that does not fit on the drive leaves nothing behind, and can be tried again")
{
    PicturePage rig;
    rig.saveOpenSongAs("Bus");
    rig.spareDisk.writesUntilFull = 0;
    rig.savePicture();
    CHECK(rig.asked().contains("Bus.png"));
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.filesInSongs() == 0);
    rig.spareDisk.writesUntilFull = std::nullopt;
    rig.answer("Try again");
    CHECK(rig.asked().contains("Saved"));
    CHECK(rig.isPictureOfTheSong(rig.png));
}

TEST_CASE("closing the app waits for a picture that is being saved")
{
    PicturePage rig;
    rig.saveOpenSongAs("Bus");
    rig.desk.savePicture(rig.song("Bus"), [] {
        juce::Thread::sleep(100);
        return juce::Image{juce::Image::RGB, 8, 8, true, juce::SoftwareImageType{}};
    });
    bool hasClosed = false;
    rig.desk.close([&] {
        CHECK(juce::PNGImageFormat::loadFrom(rig.png).getWidth() == 8);
        hasClosed = true;
    });
    rig.settle();
    if (rig.desk.question() != nullptr)
        rig.answer("OK");
    rig.settle();
    CHECK(hasClosed);
}
