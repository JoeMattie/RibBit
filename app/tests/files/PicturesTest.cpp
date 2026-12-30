#include "../ButtonLook.h"
#include "../DoubleClickTime.h"
#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "DrivesInMemory.h"
#include "PageRig.h"
#include "files/Card.h"
#include "files/Paths.h"
#include "shell/Picture.h"
#include "songfile/storage/SafeSave.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::PageRig;

namespace {
juce::File pictureFolder()
{
    const auto path = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    return path.isEmpty() ? juce::File{} : juce::File{path};
}

struct AppStyle {
    AppStyle() { juce::LookAndFeel::setDefaultLookAndFeel(&style); }
    ~AppStyle() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }

    look::AppLookAndFeel style;
};

// Looks like a person's own folder, and holds nothing.
AppFolders exampleFolders()
{
    const juce::File documents{
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("no such folder/Documents")};
    return {.songs = documents.getChildFile(ICONSEQUENCE_PRODUCT_NAME "/Songs"),
            .exports = documents.getChildFile(ICONSEQUENCE_PRODUCT_NAME "/Exports"),
            .sounds = {},
            .recovery = {},
            .saves = {}};
}

struct PictureRig : PageRig {
    using PageRig::PageRig;

    void save(const juce::String& name, juce::Point<int> size = {1280, 800})
    {
        page().setSize(size.x, size.y);
        settle();
        const auto file = pictureFolder().getChildFile(name + "-" + juce::String(size.x) + ".png");
        CHECK(savePicture(page(), file).wasOk());
        if (songWindow() == nullptr || !songWindow()->songPicture().isDrawing())
            return;
        while (songWindow()->songPicture().isDrawing())
            settle();
        CHECK(savePicture(page(), file).wasOk()); // Once more, with the picture of the song
    }

    void saveBothSizes(const juce::String& name)
    {
        save(name, {960, 600});
        save(name);
    }

    // The page as it is right now, with an export that still runs.
    void saveWithoutWaiting(const juce::String& name)
    {
        for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            page().setSize(size.x, size.y);
            const auto picture = pictureFolder().getChildFile(name + "-" + juce::String(size.x) + ".png");
            CHECK(savePicture(page(), picture).wasOk());
        }
    }
};

// Only one track is heard, and every other one plays notes too.
const LeftOutTracks mostLeftOut{.muted = {0, 2, 4, 6, 8, 10, 12, 14}, .throughSolo = {1, 3, 5, 7, 9, 11, 13}};

constexpr auto manual = "https://github.com/JoeMattie/RibBit/blob/main/docs/manual.md";

const Error becauseFull{ErrorKind::cannotWrite, "The disk is full."};

std::vector<std::pair<std::string, ExportOffer>> exportOffers()
{
    const auto without = [](const std::string& why) {
        return ExportOffer{{}, Error{ErrorKind::encoderMissing, why}};
    };
    auto onWindows = without("This edition of Windows has no MP3 encoder. WAV works. To add MP3, install Microsoft's "
                             "free Media Feature Pack and restart the computer.");
    onWindows.mp3Help = juce::URL{"https://support.microsoft.com/"};
    return {{"mp3", ExportOffer{{.format = ExportFormat::mp3}, std::nullopt}},
            {"midi", ExportOffer{{.format = ExportFormat::midi}, std::nullopt}},
            {"midi-on-mac",
             ExportOffer{{.format = ExportFormat::midi},
                         Error{ErrorKind::encoderMissing, "This computer cannot make MP3 files yet. WAV works."}}},
            {"no-mp3", without("This computer cannot make MP3 files yet. WAV works.")},
            {"no-mp3-on-windows", onWindows}};
}

SongsToBringBack lostSongs()
{
    SongsToBringBack lost;
    lost.lost.home.folder = pathOf("/Old/App");
    for (const auto* name : {"Songs/Night bus.rib", "Songs/Day tram.rib", "Sounds/Deep bass.bit"})
        lost.songs.push_back({name, std::filesystem::file_time_type::clock::now()});
    return lost;
}

std::vector<std::pair<std::string, Question>> everyQuestion()
{
    ReadReport repaired;
    repaired.repairs.add("Track 3, volume: 140 is too high. It is 100 now.");
    repaired.repairs.add("Pattern 2, step 7: a note was unreadable and was left out.");
    ReadReport newer;
    newer.newer = true;
    newer.newerParts.add("Instrument 2: \"sparkle\"");
    ReadReport withRoll;
    withRoll.differentSounds.add("Instrument 3: Old game");
    LeftCopy copy;
    copy.title = "Night bus";
    copy.secondsSince1970 = juce::Time::currentTimeMillis() / 1000 - 600;
    copy.original = pathOf("/Songs/Night bus.rib");
    copy.originalSaved = std::filesystem::file_time_type::clock::now() - std::chrono::hours{30};
    LeftCopy unknownCopy;
    unknownCopy.originalUnknown = true;
    SaveEnd end;
    end.file = pathOf("/Songs/Night bus.rib");
    end.leftThere = {pathOf("/Songs/Night bus backup 4f2a.rib")};
    auto endedWell = end;
    endedWell.saved = true;
    auto withOldSong = endedWell;
    withOldSong.oldSong = pathOf("/Songs/Night bus (8 tracks).rib");
    auto beforeTrackLock = withOldSong;
    beforeTrackLock.oldSong = pathOf("/Songs/Night bus (before lock mode).rib");
    beforeTrackLock.oldSongReason = OldSongReason::beforeTrackLock;
    const auto trouble = [&](KeeperTrouble::Kind kind) {
        return questions::trouble({.kind = kind, .error = becauseFull, .save = end});
    };
    const juce::String file = "Night bus.rib";
    BroughtOver notBack;
    notBack.missing = {{pathOf("/Spare/Songs/Night bus.rib"), DiskResult::unreachable, {}}};
    SongsElsewhere elsewhere;
    elsewhere.from.folder = pathOf("/Old/App");
    elsewhere.files = lostSongs().names();
    elsewhere.givenUpUnread = {pathOf("/Stick/App")};
    BroughtOver over;
    over.files = 3;
    const std::vector<NotBrought> notOver{{pathOf("/Old/App/Songs/Night bus.rib"), DiskResult::notAllowed, {}}};
    const std::vector<NotBrought> noFolder{{elsewhere.from.folder, DiskResult::unreachable, {}}};
    return {{"bring-over-songs", questions::bringOverSongs(elsewhere, exampleFolders())},
            {"songs-are-over", questions::songsAreOver(elsewhere, over, exampleFolders())},
            {"songs-not-over", questions::songsNotOver(elsewhere.from, notOver, {})},
            {"folder-not-readable", questions::songsNotOver(elsewhere.from, noFolder, {})},
            {"songs-stay-there", questions::songsStayThere(elsewhere.from)},
            {"answer-not-noted", questions::answerNotNoted(DiskResult::full)},
            {"songs-were-never-read", questions::songsWereNeverRead({elsewhere.from, {notOver.front().file}})},
            {"started-inside-zip", questions::startedInsideZip(exampleFolders())},
            {"started-as-administrator", questions::startedAsAdministrator(exampleFolders())},
            {"among-programs", questions::songsAreInDocuments(WhyDocuments::amongPrograms, exampleFolders())},
            {"path-too-long", questions::songsAreInDocuments(WhyDocuments::pathTooLong, exampleFolders())},
            {"cannot-write", questions::cannotWriteBesideTheApp(exampleFolders())},
            {"bring-back-songs", questions::bringBackSongs(lostSongs(), exampleFolders())},
            {"songs-not-back", questions::songsNotBack(notBack)},
            {"save-changes", questions::saveChanges("Night bus")},
            {"open-loses-changes", questions::losesChangesByOpening("Night bus", "Rain on the tram")},
            {"copy-stays-behind", questions::copyStaysBehind()},
            {"came-back-without-file",
             questions::cameBackWithoutFile("Night bus (B)",
                                            questions::isOpenIn(questions::quoted(file), WhichSong::a, true))},
            {"file-changed-on-disk", questions::fileChangedOnDisk(file)},
            {"name-is-taken", questions::nameIsTaken(file)},
            {"file-is-read-only", questions::fileIsReadOnly(file)},
            {"cannot-save-there",
             questions::cannotSaveThere(
                 {ErrorKind::refused, "Files cannot be saved safely on this drive. Save somewhere else, then copy the "
                                      "finished file here in Finder."})},
            {"could-not-save", questions::couldNotSave(file, becauseFull)},
            {"could-not-save-one-of-two", questions::about("Night bus (B)", questions::couldNotSave(file, becauseFull))},
            {"could-not-replace", questions::couldNotReplace(file)},
            {"overwrite-song", questions::overwriteSong("Rain on the tram", "Night bus", {})},
            {"replace-with-recovered", questions::replaceWithRecovered(file)},
            {"saving-loses-parts", questions::savingLosesParts()},
            {"nothing-to-export", questions::nothingToExport({ErrorKind::refused, "There are no notes to export."})},
            {"exported", questions::exported(juce::File{"/Exports/Night bus.wav"}, {},
                                             ExportLoudness{.integratedLufs = -14.1, .samplePeakDbfs = -1.0})},
            {"exported-without-tracks",
             questions::exported(juce::File{"/Exports/Night bus.wav"}, questions::leftOut(mostLeftOut),
                                 ExportLoudness{.integratedLufs = -14.1, .samplePeakDbfs = -1.0})},
            {"exported-as-midi", questions::midiExported(juce::File{"/Exports/Night bus 120 BPM.mid"},
                                                         questions::leftOut(mostLeftOut), 17)},
            {"export-still-runs", questions::exportStillRuns("Night bus.wav")},
            {"could-not-open", questions::couldNotOpen(file, {ErrorKind::damagedFile, "This is not a song file."})},
            {"opened-repaired", questions::openedWithReport(file, repaired)},
            {"opened-from-unsafe-drive", questions::openedFromUnsafeDrive(file)},
            {"opened-newer", questions::openedWithReport(file, newer)},
            {"opened-with-roll", questions::openedWithReport(file, withRoll)},
            {"delete-song", questions::deleteSong(file, false)},
            {"delete-song-with-spare-copy", questions::deleteSong(file, true)},
            {"could-not-delete", questions::couldNotDelete(file)},
            {"song-with-two-names",
             questions::notMoved(file, {ErrorKind::cannotWrite,
                                        "The drive was taken out in the middle of a save, and now two names on it lead "
                                        "to the same data. The file is still whole, but deleting, moving or renaming "
                                        "one of them would damage it. Save or copy it to your computer first, and then "
                                        "let Disk Utility check the drive."})},
            {"song-is-gone", questions::songIsGone(file)},
            {"changed-since-asked", questions::changedSinceAsked(file, true)},
            {"recover", questions::recoverSong(copy)},
            {"recover-unknown", questions::recoverSong(unknownCopy)},
            {"could-not-recover",
             questions::couldNotRecover("Night bus", {ErrorKind::damagedFile, "The file is damaged."})},
            {"copy-not-deleted", questions::copyNotDeleted()},
            {"no-recovery-copies", trouble(KeeperTrouble::Kind::noCopies)},
            {"save-not-finished", trouble(KeeperTrouble::Kind::saveNotFinished)},
            {"files-left-after-saving", questions::filesLeft(endedWell)},
            {"kept-old-song", questions::keptOldSong(withOldSong)},
            {"kept-song-before-track-lock", questions::keptOldSong(beforeTrackLock)},
            {"switch-track-lock-on", questions::switchTrackLockOn(214)},
            {"switch-track-lock-on-without-a-change", questions::switchTrackLockOn(0)},
            {"no-room-for-copies", questions::noRoomForCopies()},
            {"sound-would-be-lost", questions::soundsWouldBeLost({"Night air"}, becauseFull)},
            {"sounds-would-be-lost", questions::soundsWouldBeLost({"Night air", "Night bass"}, becauseFull)},
            {"files-left", trouble(KeeperTrouble::Kind::filesLeft)},
            {"work-not-readable",
             questions::trouble(
                 {.kind = KeeperTrouble::Kind::workNotReadable,
                  .error = {ErrorKind::cannotRead,
                            "There may be unsaved work from before, but the app cannot read it just now. Nothing was "
                            "deleted, and the app looks again at its next start."},
                  .save = end})},
            {"save-ended-later", questions::saveEndedLater(endedWell)},
            {"sounds-not-read",
             questions::soundsNotRead({ErrorKind::cannotRead, "The folder with your own sounds could not be read."})},
            {"sounds-not-opened", questions::soundsNotOpened({"Bass.bit: The file is damaged."})},
            {"sound-not-saved", questions::soundNotSaved("Deep bass", becauseFull)},
            {"sound-got-other-name", questions::soundGotOtherName("Deep bass", "Deep bass 2")},
            {"sound-not-renamed", questions::soundNotRenamed({"Deep bass"}, becauseFull)},
            {"sound-not-allowed", questions::soundNotSaved("Deep bass", cannotSave(DiskResult::notAllowed))},
            {"folder-not-made",
             questions::folderNotMade(
                 "Drums", {ErrorKind::cannotWrite, "There may be a file with this name. Choose another name."})},
            {"sound-not-deleted",
             questions::soundNotDeleted(
                 {"Deep bass", "Drums"},
                 {ErrorKind::cannotWrite, "This sound is in use by another program. Close it there and try again."})},
            {"old-sound-stays", questions::oldSoundStays("Deep bass", "Deeper bass")},
            {"manual-without-browser", questions::manualNotOpened(manual, true)},
            {"manual-without-internet", questions::manualNotOpened(manual, false)}};
}

// No text goes on to the right of the box. A few letters there would be enough to see it.
bool isEmptyBeside(juce::Component& question, juce::Rectangle<int> box)
{
    // All of it, because JUCE draws no text into a part of the picture that lies beside the place for the text.
    const auto image = question.createComponentSnapshot(question.getLocalBounds());
    const auto beside = box.withX(box.getRight() + 1).withWidth(24);
    for (int y = beside.getY(); y < beside.getBottom(); ++y)
        for (int x = beside.getX(); x < beside.getRight(); ++x)
            if (image.getPixelAt(x, y) != image.getPixelAt(0, 0))
                return false;
    return true;
}

const juce::StringArray answersThatLose{"Replace",       "Don't save",        "Give up",      "Close anyway", "Delete",
                                        "Cancel export", "Delete the copies", "Lose changes", "Switch on",
                                        "Overwrite"};

bool losesSomething(const juce::String& question, const juce::String& answer)
{
    return answersThatLose.contains(answer) && question != "switch-track-lock-on-without-a-change";
}
} // namespace

TEST_CASE("no question makes it easy to lose something")
{
    for (const auto& [name, question] : everyQuestion()) {
        CAPTURE(name);
        CHECK(question.title.isNotEmpty());
        CHECK(question.text.isNotEmpty());
        REQUIRE_FALSE(question.answers.empty());
        CHECK(question.answers.size() <= 3);
        REQUIRE(juce::isPositiveAndBelow(question.escape, static_cast<int>(question.answers.size())));
        CHECK_FALSE(question.answers[static_cast<size_t>(question.escape)].losesSomething);
    }
}

TEST_CASE("Return and Escape never pick an answer that loses something")
{
    struct Asked {
        Asked(const juce::String& itsName, const Question& toAsk)
            : name(itsName), question(toAsk), box(toAsk), window(sized(box))
        {
            box.onAnswer = [this](int answer) { given = answer; };
        }
        static QuestionBox& sized(QuestionBox& toSize)
        {
            toSize.setSize(layout::pageWidth, layout::pageHeight);
            return toSize;
        }

        const juce::String name;
        const Question question;
        QuestionBox box;
        std::optional<int> given;
        test::HiddenWindow window;
    };
    const auto questions = everyQuestion();
    for (const auto key : {juce::KeyPress::returnKey, juce::KeyPress::escapeKey}) {
        CAPTURE(key);
        std::vector<std::unique_ptr<Asked>> asked;
        for (const auto& [name, question] : questions)
            asked.push_back(std::make_unique<Asked>(name, question));
        test::letTimeGoBy(600); // They have to have been there for half a second.
        for (const auto& one : asked) {
            CAPTURE(one->question.title);
            one->box.visibilityChanged(); // As if it had just come, because the last one has the focus.
            REQUIRE(one->box.hasKeyboardFocus(true));
            one->window.getPeer()->handleKeyPress(juce::KeyPress{key});
            test::deliverMessages();
            REQUIRE(one->given);
            CHECK_FALSE(losesSomething(one->name, one->question.answers[static_cast<size_t>(*one->given)].label));
            if (key == juce::KeyPress::escapeKey)
                CHECK(*one->given == one->question.escape);
        }
    }
}

TEST_CASE("the half second begins when the question is drawn for the first time")
{
    const test::DoubleClickTime time{500};
    QuestionBox box{questions::saveChanges("Night bus")};
    box.setSize(layout::pageWidth, layout::pageHeight);
    bool isAnswered = false;
    box.onAnswer = [&](int) { isAnswered = true; };
    const auto draw = [&] { box.createComponentSnapshot(box.getLocalBounds()); };
    const auto pressSave = [&] {
        auto handler = static_cast<juce::Component&>(PageRig::button(box, "Save")).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
        test::deliverMessages();
    };
    test::letTimeGoBy(600);
    draw();
    pressSave();
    CHECK_FALSE(isAnswered);
    test::waitInRealTime(600); // The one test of this beginning on a real clock.
    draw();                    // Such as for the ring around another answer.
    pressSave();
    CHECK(isAnswered);
}

TEST_CASE("only the answer that changes nothing counts before its question has been there for half a second")
{
    const test::DoubleClickTime time{500};
    struct Asked {
        explicit Asked(const Question& question, const juce::String& label) : box(question), answer(label)
        {
            box.onAnswer = [this](int) { isAnswered = true; };
        }
        void pressByScreenReader()
        {
            auto handler = static_cast<juce::Component&>(PageRig::button(box, answer)).createAccessibilityHandler();
            REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
        }

        QuestionBox box;
        juce::String answer;
        bool isAnswered = false;
    };
    const auto questions = everyQuestion();
    std::vector<std::unique_ptr<Asked>> asked;
    for (const auto& [name, question] : questions)
        for (const auto& answer : question.answers) {
            CAPTURE(name);
            CAPTURE(answer.label);
            auto& one = *asked.emplace_back(std::make_unique<Asked>(question, answer.label));
            one.pressByScreenReader();
            test::deliverMessages();
            const auto changesNothing = answer.label == question.answers[static_cast<size_t>(question.escape)].label;
            CHECK(one.isAnswered == changesNothing);
        }

    test::letTimeGoBy(600);
    for (const auto& one : asked) {
        CAPTURE(one->box.getTitle());
        CAPTURE(one->answer);
        if (!one->isAnswered)
            one->pressByScreenReader();
        test::deliverMessages();
        CHECK(one->isAnswered == (one->answer != "Delete the copies")); // That one asks again.
    }
}

TEST_CASE("the copies of songs go only after two presses that are both meant")
{
    const auto timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    juce::MouseEvent::setDoubleClickTimeout(0); // So that half a second is enough.
    QuestionBox box{questions::bringBackSongs(lostSongs(), exampleFolders())};
    box.setSize(layout::pageWidth, layout::pageHeight);
    std::optional<int> given;
    box.onAnswer = [&](int answer) { given = answer; };
    test::HiddenWindow window{box};
    auto& remove = dynamic_cast<juce::TextButton&>(PageRig::button(box, "Delete the copies"));
    const auto placeBefore = remove.getBounds();
    const auto click = [&](juce::int64 time) {
        window.click(remove, time);
        test::deliverMessages();
    };
    const auto type = [&](int key) {
        window.getPeer()->handleKeyPress(juce::KeyPress{key});
        test::deliverMessages();
    };

    click(1000); // Meant for what was there before the question.
    CHECK(remove.getButtonText() == "Delete the copies");
    test::letTimeGoBy(600);
    click(2000);
    REQUIRE(remove.getButtonText() == "Really delete?");
    CHECK(remove.getBounds() == placeBefore);
    CHECK(test::pointsUnlikeUsual(remove) > 100);
    CHECK_FALSE(given);

    std::optional<int> expected;
    SUBCASE("a second click at once does not count")
    {
        click(2100);
    }
    SUBCASE("a press that began too early does not count, however long it is held")
    {
        window.press(remove, 2100);
        test::letTimeGoBy(600);
        window.release(remove, 2700);
        test::deliverMessages();
    }
    SUBCASE("a second click later deletes")
    {
        test::letTimeGoBy(600);
        click(3000);
        expected = 1;
    }
    SUBCASE("Return is for Later now")
    {
        REQUIRE(PageRig::button(box, "Later").hasKeyboardFocus(false));
        type(juce::KeyPress::returnKey);
        type(juce::KeyPress::returnKey);
        expected = 2;
    }
    SUBCASE("Escape keeps them")
    {
        type(juce::KeyPress::escapeKey);
        expected = 2;
    }
    CHECK(given == expected);
    CHECK(remove.getButtonText() == "Really delete?");
    juce::MouseEvent::setDoubleClickTimeout(timeBefore);
}

TEST_CASE("every answer that loses something has a warning, no other has one, and nobody has to see its colour")
{
    juce::StringArray found;
    for (const auto& [name, question] : everyQuestion()) {
        CAPTURE(name);
        QuestionBox box{question};
        box.setSize(layout::pageWidth, layout::pageHeight);
        for (const auto& answer : question.answers) {
            CAPTURE(answer.label);
            auto& button = dynamic_cast<juce::TextButton&>(PageRig::button(box, answer.label));
            const auto points = test::pointsUnlikeUsual(button);
            if (losesSomething(name, answer.label)) {
                CHECK(points > 100);
                found.addIfNotAlreadyThere(answer.label);
            } else
                CHECK(points == 0);
        }
    }
    CHECK(found.size() == answersThatLose.size());
}

TEST_CASE("every question fits in its box")
{
    const AppStyle style;
    CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::body(), questions::closingWaits()) <
          card::width - 2 * card::padding);
    for (const auto& [name, question] : everyQuestion()) {
        CAPTURE(name);
        QuestionBox box{question};
        box.setSize(layout::pageWidth, layout::pageHeight);
        const auto shown = box.getLocalBounds().withSizeKeepingCentre(card::width, box.getHeight());
        CHECK(isEmptyBeside(box, shown));
        for (const auto& answer : question.answers) {
            auto& button = dynamic_cast<juce::TextButton&>(PageRig::button(box, answer.label));
            CHECK(button.getHeight() >= look::size::touchTarget);
            CHECK(shown.contains(button.getBounds()));
            const auto font = button.getLookAndFeel().getTextButtonFont(button, button.getHeight());
            const auto sign = answer.losesSomething ? look::size::warningSign + look::size::gap : 0;
            for (const auto& words : {answer.label, answer.askAgain})
                CHECK(sign + juce::GlyphArrangement::getStringWidthInt(font, words) < button.getWidth());
        }
    }
}

TEST_CASE("the tracks that a running export leaves out fit in the two lines that it has for them")
{
    const AppStyle style;
    juce::AttributedString text{questions::leftOut(mostLeftOut)};
    text.setFont(look::font::body());
    juce::TextLayout lines;
    lines.createLayout(text, card::width - 2 * card::padding);
    CHECK(lines.getNumLines() <= 2);
}

namespace {
// Everything that the SONG window can show of a disk. These folders and songs are nowhere but in memory.
void savePicturesOfFolders()
{
#if JUCE_WINDOWS
    const std::filesystem::path computer{"C:\\"}, stick{"E:\\"}, dead{"N:\\"}, home{"C:\\Users\\Somebody"};
#else
    const std::filesystem::path computer{"/"}, stick{"/Volumes/Stick"}, dead{"/Volumes/Studio"};
    const std::filesystem::path home{"/Users/Somebody"};
#endif
    auto& disk = test::DrivesInMemory::make();
    for (const auto& drive : {computer, stick, dead})
        disk.addDrive(drive);
    const auto documents = home / "Documents" / ICONSEQUENCE_PRODUCT_NAME;
    const auto songs = documents / "Songs";
    for (const auto* folder : {"Band", "Loops and sketches", "With the new singer, spring 2026"})
        disk.addFolder(songs / folder);
    int age = 0;
    for (const auto* name :
         {"Night bus", "Rain on the tram", "Kitchen radio", "First try",
          "A long name that a person gave to a song because it was late, and because it had no other", "Slow one",
          "Old idea", "Test", "Morning", "Drums only"})
        disk.addSong(songs / (std::string{name} + ".rib"), 3 * age++);

    const AppFolders folders{.songs = fileOf(songs), .exports = fileOf(documents / "Exports")};
    PictureRig rig{folders,
                   {.disk = disk,
                    .nameOfDrive =
                        [=](const auto& drive) {
                            return drive == stick ? "Blue stick" : drive == dead ? "Studio" : "Computer";
                        },
                    .millisecondsUntilReading = 1,
                    .millisecondsUntilNoAnswer = 2}};
    rig.addSong("Night bus");
    rig.desk.open(rig.song("Night bus"));
    rig.settle();
    REQUIRE(rig.app.workspace.change(setAuthor("Somebody")));
    rig.openSongWindow();
    auto& browser = *rig.songBrowser();
    rig.saveBothSizes("window-songs");
    auto& title = test::find<juce::TextEditor>(*rig.songWindow(), "Title");
    const auto type = [&](const juce::String& text) {
        title.selectAll();
        title.insertTextAtCaret(text);
    };
    type("Night bus v2");
    rig.saveBothSizes("window-rename");
    type("Rain on the tram");
    rig.saveBothSizes("window-title-taken");
    type("Night bus");
    browser.choose(songs / "Rain on the tram.rib");
    rig.saveBothSizes("window-another-song-chosen");
    browser.choose(songs / "Band");
    rig.saveBothSizes("window-folder-chosen");
    browser.goTo(songs / "Band");
    rig.saveBothSizes("window-empty-folder");
    browser.goToTyped("Nowhere");
    rig.saveBothSizes("window-folder-gone");
    browser.goTo(computer);
    rig.settle();
    browser.goUp();
    rig.saveBothSizes("window-drives");

    disk.stopAnswering(dead);
    browser.goTo(dead / "Songs");
    while (!browser.message().startsWith("This drive does not answer")) {
        juce::Thread::sleep(1);
        test::deliverMessages();
    }
    test::deliverMessages();
    rig.saveWithoutWaiting("window-drive-without-answer");
    disk.letAnswer(dead);
    rig.settle();
}
} // namespace

// Draws the files area, the SONG window and every question when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures*"
TEST_CASE("pictures of the files area")
{
    if (pictureFolder() == juce::File{})
        return;
    const AppStyle style;

    PictureRig empty{exampleFolders()};
    empty.saveBothSizes("page");
    empty.openSongWindow();
    empty.saveBothSizes("window-empty");
    savePicturesOfFolders();

    PictureRig rig;
    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    const auto now = juce::Time::getCurrentTime();
    int age = 0;
    for (const auto* name : {"Night bus", "Rain on the tram", "Kitchen radio", "First try", "Untitled song",
                             "A long name that a person gave to a song because it was late", "Slow one", "Old idea",
                             "Test", "Loops", "Morning", "Drums only"}) {
        rig.addSong(name);
        REQUIRE(rig.song(name).create().wasOk());
        REQUIRE(rig.song(name).setLastModificationTime(now - juce::RelativeTime::hours(31 * age++)));
    }
    rig.desk.open(rig.song("Night bus"));
    rig.settle();
    REQUIRE(rig.app.workspace.change(setAuthor("Somebody")));
    rig.openSongWindow();

    auto longSong = rig.app.editor.song();
    slotIn(longSong, 0, {2, 0}) = Note{};
    slotIn(longSong, 0, {4, 0}) = Note{};
    slotIn(longSong, 0, {5, 0}) = Note{};
    longSong.tracks[4].mute = longSong.tracks[5].mute = true;
    while (longSong.order.size() < 100)
        longSong.order.push_back({.patterns = longSong.order[0].patterns});
    REQUIRE(rig.app.workspace.openSong(longSong));
    rig.desk.exportSound();
    rig.saveBothSizes("export-choices");
    rig.desk.close([] { FAIL("The app must not close now."); });
    rig.saveBothSizes("export-choices-while-closing");
    rig.answer("Cancel");
    for (const auto& [name, offer] : exportOffers()) {
        rig.desk.ask(questions::exportSong(offer), {});
        rig.saveBothSizes(juce::String{"export-choices-"} + name);
        rig.answer("Cancel");
    }
    const auto wav = rig.folders.exports.getChildFile("Night bus.wav");
    const auto startExport = [&] {
        rig.desk.exportSound();
        rig.answer("Export");
        rig.windows->choose(wav, false);
        REQUIRE(rig.desk.runningExport() != nullptr);
    };
    startExport();
    while (rig.desk.runningExport()->fractionDone() < 0.45)
        juce::Thread::sleep(1);
    test::deliverMessages(); // Only now the page hears of it.
    rig.saveWithoutWaiting("export-runs");
    rig.desk.runningExport()->cancel();
    rig.settle();
    longSong.order.erase(longSong.order.begin() + 1, longSong.order.end());
    REQUIRE(rig.app.workspace.openSong(longSong));
    startExport();
    rig.saveBothSizes("export-finished");
    rig.answer("OK");

    rig.desk.ask(questions::saveChanges("Night bus"), {});
    rig.desk.close([] { FAIL("The app must not close now."); });
    rig.save("question-while-closing");
    rig.answer("Cancel");

    for (const auto& [name, question] : everyQuestion()) {
        rig.desk.ask(question, {});
        rig.settle();
        if (std::ranges::any_of(question.answers, &Question::Answer::losesSomething) || question.answers.size() == 3)
            rig.saveBothSizes(juce::String{"question-"} + name);
        else
            rig.save(juce::String{"question-"} + name);
        rig.desk.answer(question.escape, rig.desk.questionNumber());
        rig.settle();
    }
}
