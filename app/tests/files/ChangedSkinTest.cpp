// The app gets other colours while it runs. The page then looks like one that had them from the start.

#include "../OtherSkin.h"
#include "ExportRig.h"
#include "files/SynthRules.h"
#include "look/Skins.h"
#include "songfile/format/SongText.h"
#include "synth/SynthPage.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::click;
using test::find;
using test::partOf;

namespace {
using Look = std::function<void(const juce::String& state)>;

struct AppStyle {
    AppStyle() { juce::LookAndFeel::setDefaultLookAndFeel(&style); }
    ~AppStyle() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }

    look::AppLookAndFeel style;
};

bool areSame(const juce::Image& one, const juce::Image& other)
{
    REQUIRE(one.getBounds() == other.getBounds());
    const juce::Image::BitmapData first{one, juce::Image::BitmapData::readOnly};
    const juce::Image::BitmapData second{other, juce::Image::BitmapData::readOnly};
    REQUIRE(first.pixelFormat == second.pixelFormat);
    const auto bytes = static_cast<size_t>(first.width * first.pixelStride);
    for (int y = 0; y < first.height; ++y)
        if (std::memcmp(first.getLinePointer(y), second.getLinePointer(y), bytes) != 0)
            return false;
    return true;
}

// Notes of two instruments, one of which has a colour of its own, a stop, and more than one pattern.
Song colouredSong()
{
    auto song = test::tune();
    song.instruments.push_back(song.instruments.front());
    song.instruments.back().sound = Identity{};
    song.instruments.back().colour = OwnColour{200, 40, 90};
    for (int step = 1; step < stepCount; step += 5)
        slotIn(song, 0, {5, step}) = Note{.pitch = Pitch{40 + 2 * step}, .instrument = InstrumentNumber{2}};
    song.tracks[1].mute = song.tracks[2].solo = true;
    song.tracks[3].sends[0] = Volume{40};
    const auto next = patternWithNumber(rowCount);
    song.patterns.push_back({.id = next, .slots = song.patterns.front().slots});
    song.order.push_back(Column::with(next));
    return song;
}

// Both pages of a test have the same folders, so that they show the same paths.
struct SongsOnDisk {
    SongsOnDisk()
    {
        for (const auto* name : {"Night bus", "Tram"}) {
            const auto text = songToText(colouredSong(), soundRulesOf(controlTable()));
            REQUIRE(text);
            test::DeskRig::putOnDisk(folders.songs.getChildFile(juce::String{name} + ".rib"),
                                     juce::String{text.value()});
        }
    }

    const test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
};

struct Page : test::PageRig {
    explicit Page(const SongsOnDisk& songs) : PageRig(songs.folders)
    {
        page().setSize(layout::pageWidth, layout::pageHeight);
        for (const auto* name : {"Night bus", "Tram"})
            addSong(name);
        REQUIRE(app.workspace.openSong(colouredSong()));
        app.workspace.tapSlot({3, 8});
        settle();
    }

    // With all that is drawn on other threads.
    juce::Image picture()
    {
        const auto start = juce::Time::getMillisecondCounter();
        for (;;) {
            settle();
            const auto image = page().createComponentSnapshot(page().getLocalBounds());
            if (!isDrawing())
                return image;
            while (isDrawing()) {
                juce::Thread::sleep(1);
                test::deliverMessages();
                REQUIRE(juce::Time::getMillisecondCounter() - start < 20'000);
            }
        }
    }

    // Leads through the app, and stops wherever there is something to see.
    void walk(const Look& look)
    {
        walkThroughPage(look);
        walkThroughSynth(look);
        walkThroughOptions(look);
        walkThroughSongs(look);
    }

private:
    bool isDrawing()
    {
        auto* gallery = partOf<SongGallery>(page());
        return songWindow() != nullptr &&
               (songWindow()->songPicture().isDrawing() || (gallery != nullptr && gallery->isWorking()));
    }

    void walkThroughPage(const Look& look)
    {
        look("page");
        app.toggles.set(Toggle::twoRowKeyboard, true);
        look("keyboard with two rows");
        app.toggles.set(Toggle::twoRowKeyboard, false);
        press(page(), "Mixer");
        look("mixer");
        press(page(), "Mixer");
        app.workspace.tapSlot({5, 6}); // A note
        settle();
        click(page(), "Clone notes");
        REQUIRE(app.workspace.isCloning());
        look("clone that waits for its place");
        app.workspace.cancelHalfDone();
        app.workspace.tapSlot({3, 8});
        const juce::String message = "This sound was made with a newer version.";
        app.workspace.say(message);
        look("message");
        app.workspace.takeBack(message);
        click(page(), "Automation");
        app.workspace.putAutomationNote({3, 8});
        look("back of a pattern");
        app.workspace.setArmed(true);
        look("armed automation note");
        app.workspace.setArmed(false);
        click(page(), "Automation");
    }

    void walkThroughSynth(const Look& look)
    {
        press(page(), "Edit");
        look("synth");
        press(page(), "Save as");
        find<juce::TextEditor>(page(), "Name of the sound").setText("Deep bass");
        look("name of a sound");
        find<SynthPage>(page(), "Edit instrument").show(SynthPage::Shows::sounds);
        look("list of sounds");
        press(page(), "Close");
    }

    void walkThroughOptions(const Look& look)
    {
        click(page(), "Options");
        look("options");
        press(page(), "Settings");
        for (const auto* section : {"MIDI", "Folders", "Skins", "Sound"}) {
            press(page(), section);
            look(juce::String{"settings: "} + section);
        }
        click(page(), "Options");
        press(page(), "About");
        look("about");
        press(page(), "Close");
    }

    void walkThroughSongs(const Look& look)
    {
        desk.ask(questions::saveChanges("Night bus"), {});
        look("question");
        answer("Cancel");
        desk.exportSound();
        look("export");
        answer("Cancel");
        openSongWindow();
        look("songs as a list");
        auto& title = find<juce::TextEditor>(*songWindow(), "Title");
        title.selectAll();
        title.insertTextAtCaret("Tram");
        look("title that another song has");
        press(*songWindow(), "Close");
        app.settings.setValue(SongWindow::asListSetting, false);
        openSongWindow();
        look("songs with pictures");
    }
};
} // namespace

TEST_CASE("wherever somebody is in the app, a page with new colours looks like one that had them from the start")
{
    const auto other = look::withInstrumentInNotes(test::otherSkin(), true);
    const SongsOnDisk songs;
    std::map<juce::String, juce::Image> expected;
    {
        const test::SkinForATest skin{other};
        const AppStyle style;
        Page page{songs};
        page.walk([&](const juce::String& state) { expected[state] = page.picture(); });
    }

    const test::SkinForATest usual{{}};
    const AppStyle style;
    Page page{songs};
    page.walk([&](const juce::String& state) {
        CAPTURE(state);
        const auto before = page.picture();
        look::changeSkin(other, page.window);
        const auto changed = page.picture();
        CHECK_FALSE(areSame(changed, before));
        CHECK(areSame(changed, expected.at(state)));
        look::changeSkin({}, page.window);
        CHECK(areSame(page.picture(), before));
    });
    CHECK(expected.size() == 21);
}
