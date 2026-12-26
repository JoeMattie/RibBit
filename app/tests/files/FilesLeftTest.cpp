#include "DeskRig.h"
#include "DiskWithOthers.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "files/SynthRules.h"
#include "songfile/storage/SafeSave.h"

using namespace iconsequence;
using test::DeskRig;

// Files that a save had to leave next to the song or the sound, because another program took the name in the middle
// of it, or because the app cannot tell whose they are.

namespace {
struct FilesLeftRig : DeskRig {
    FilesLeftRig()
    {
        saveOpenSongAs("Bus");
        edit(133);
        keeper->holdsSavesBack = true;
    }

    SaveEnd endWithFiles(const juce::File& file, bool isSaved) const
    {
        SaveEnd end;
        end.saved = isSaved;
        end.file = pathTo(file);
        end.trouble = isSaved ? SaveTrouble::none : SaveTrouble::nameIsTaken;
        end.error = {ErrorKind::cannotWrite, "Another program was faster."};
        end.leftThere = {pathTo(backup)};
        return end;
    }

    void checkThatItIsShown(const juce::File& file)
    {
        CHECK(asked().contains(file.getFileName()));
        CHECK(asked().contains("are still there"));
        REQUIRE(desk.question() != nullptr);
        CHECK(desk.question()->lines == juce::StringArray{backup.getFullPathName()});
        CHECK(keeper->shown.empty()); // If the app stops now, the next start has to tell it.
        answer("OK");
        CHECK(keeper->shown == std::vector{pathTo(file)});
    }

    juce::File backup = song("Bus backup");
};
} // namespace

TEST_CASE("the person hears which files a save has left, and only then the app forgets them")
{
    FilesLeftRig rig;
    const auto bus = rig.song("Bus");
    SUBCASE("Save fails")
    {
        rig.desk.save();
        rig.settle();
        rig.keeper->endSave(rig.endWithFiles(bus, false));
        rig.settle();
        rig.checkThatItIsShown(bus);
        CHECK(rig.asked().contains("was changed somewhere else")); // What to do about the save comes next.
    }
    SUBCASE("Save works")
    {
        rig.desk.save();
        rig.settle();
        rig.keeper->endSave(rig.endWithFiles(bus, true));
        rig.settle();
        CHECK(rig.ear.message == "Saved Bus.rib.");
        rig.checkThatItIsShown(bus);
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("Save fails while the person has gone on to New")
    {
        rig.desk.save();
        rig.settle();
        rig.desk.newSong();
        rig.settle();
        rig.keeper->endSave(rig.endWithFiles(bus, false));
        rig.settle();
        rig.checkThatItIsShown(bus);
        CHECK(rig.asked().contains("Save changes"));
    }
    SUBCASE("an export fails")
    {
        const auto copy = rig.folders.exports.getChildFile("For the band.rib");
        rig.desk.exportProjectFile();
        rig.settle();
        rig.windows->choose(copy);
        rig.settle();
        rig.keeper->endSave(rig.endWithFiles(copy, false));
        rig.settle();
        rig.checkThatItIsShown(copy);
        CHECK(rig.asked().contains("There already is a file"));
    }
    SUBCASE("a save that is over, or that the person gave up")
    {
        const auto end = rig.endWithFiles(bus, false);
        rig.keeper->onTrouble({.kind = KeeperTrouble::Kind::filesLeft, .error = end.error, .save = end, .number = 0});
        rig.settle();
        rig.checkThatItIsShown(bus);
        CHECK(rig.desk.question() == nullptr);
    }
}

TEST_CASE("the app does not close before the person has seen which files the last save has left")
{
    FilesLeftRig rig;
    bool hasClosed = false;
    rig.desk.close([&] { hasClosed = true; });
    rig.settle();
    rig.answer("Save");
    rig.keeper->endSave(rig.endWithFiles(rig.song("Bus"), true));
    rig.settle();
    CHECK_FALSE(hasClosed);
    rig.checkThatItIsShown(rig.song("Bus"));
    CHECK(hasClosed);
}

TEST_CASE("the app says where the file with 8 tracks is after what else it has to say, and then it closes")
{
    FilesLeftRig rig;
    const auto bus = rig.song("Bus");
    auto end = rig.endWithFiles(bus, true);
    end.oldSong = pathTo(rig.song("Bus (8 tracks)"));
    bool hasClosed = false;
    rig.desk.close([&] { hasClosed = true; });
    rig.settle();
    rig.answer("Save");
    rig.settle();
    rig.keeper->endSave(end);
    rig.settle();
    rig.checkThatItIsShown(bus);
    CHECK(rig.askedText().contains("Bus (8 tracks).rib"));
    CHECK_FALSE(hasClosed);
    rig.answer("OK");
    rig.settle();
    CHECK(hasClosed);
}

TEST_CASE("a save that is not finished shows its files through the keeper only")
{
    FilesLeftRig rig;
    rig.desk.save();
    rig.settle();
    auto end = rig.endWithFiles(rig.song("Bus"), false);
    end.trouble = SaveTrouble::other;
    end.finished = false;
    rig.keeper->endSave(end);
    rig.settle();
    CHECK(rig.desk.question() == nullptr); // The keeper sends its own trouble about this.
}

namespace {
// Own sounds on a disk where the test decides what other programs do.
struct SoundsWithOthers {
    SoundsWithOthers()
    {
        start();
        REQUIRE(own->save({{.name = "Air"}}));
        settle();
        REQUIRE(asked.empty());
        before = air.loadFileAsString();
        REQUIRE(before.isNotEmpty());
    }

    void start()
    {
        own.reset(); // Finishes its work first.
        own = std::make_unique<OwnPresetsOnDisk>(
            folders, soundRulesOf(controlTable()), settings,
            [this](Question question, auto then) { asked.emplace_back(std::move(question), std::move(then)); },
            theDisk);
        settle();
    }

    void settle()
    {
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        do {
            test::deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (own->isWorking());
    }

    // The sound "Air" gets other settings, and its file has to be replaced.
    void replaceAir()
    {
        const auto& control = controlTable().front();
        REQUIRE(own->replace(own->all()[0].number,
                             {{.name = "Air",
                               .isDrum = false,
                               .controls = {{std::string{control.id}, toStore(control, control.highest)}}}}));
        settle();
    }

    // The oldest question that is still open.
    Question answer(int index)
    {
        REQUIRE_FALSE(asked.empty());
        const auto [question, then] = std::move(asked.front());
        asked.pop_front();
        if (static_cast<size_t>(index) < then.size() && then[static_cast<size_t>(index)])
            then[static_cast<size_t>(index)]();
        settle();
        return question;
    }

    test::TemporaryFolder temporary;
    AppFolders folders = temporary.appFolders();
    juce::File air = folders.sounds.getChildFile("Air" + toText(soundFile.ending));
    juce::String before;
    juce::PropertySet settings;
    std::deque<std::pair<Question, std::vector<std::function<void()>>>> asked;
    test::DiskWithOthers theDisk;
    std::unique_ptr<OwnPresetsOnDisk> own;
};
} // namespace

TEST_CASE(
    "when another program takes the name of an own sound while it is saved, the person hears where the old one is")
{
    SoundsWithOthers rig;
    auto isFirst = true;
    rig.theDisk.beforeRename = [&](const auto&, const auto& to) -> std::optional<DiskResult> {
        if (to == pathTo(rig.air) && std::exchange(isFirst, false))
            juce::ignoreUnused(rig.air.replaceWithText("Somebody else's work")); // Its content is checked below.
        return std::nullopt;
    };
    rig.replaceAir();
    CHECK(rig.air.loadFileAsString() == "Somebody else's work");

    const auto isAboutFiles = [](const auto& one) { return one.first.title.contains("are still there"); };
    REQUIRE(std::ranges::count_if(rig.asked, isAboutFiles) == 1);
    const auto shown = std::ranges::find_if(rig.asked, isAboutFiles)->first;
    REQUIRE(shown.lines.size() == 1);
    CHECK(juce::File{shown.lines[0]}.loadFileAsString() == rig.before);

    SUBCASE("nobody has read it, so the next start says it again")
    {
        rig.asked.clear();
        rig.start();
        REQUIRE(std::ranges::count_if(rig.asked, isAboutFiles) == 1);
        CHECK(std::ranges::find_if(rig.asked, isAboutFiles)->first.lines == shown.lines);
    }
    SUBCASE("after OK it is not said again")
    {
        while (!rig.asked.empty())
            rig.answer(0);
        rig.start();
        CHECK(std::ranges::none_of(rig.asked, isAboutFiles));
        for (const auto& one : rig.asked) // What the other program wrote is no sound.
            CHECK(one.first.title == questions::soundsNotOpened({"Air"}).title);
        CHECK(juce::File{shown.lines[0]}.loadFileAsString() == rig.before); // Nobody deletes it.
    }
}

TEST_CASE("the person hears once of an own sound that cannot be opened, also when it was away in between")
{
    SoundsWithOthers rig;
    const auto put = [&](const juce::String& name) {
        REQUIRE(rig.folders.sounds.getChildFile(name).replaceWithText("not a sound"));
    };
    const auto toldAtStart = [&] {
        rig.asked.clear();
        rig.start();
        juce::StringArray names;
        for (const auto& [question, then] : rig.asked)
            for (const auto& line : question.lines)
                names.add(line.upToFirstOccurrenceOf(":", false, false));
        return names;
    };
    put("Horn.bit");
    CHECK(toldAtStart() == juce::StringArray{"Horn.bit"});
    CHECK(toldAtStart().isEmpty());
    REQUIRE(rig.folders.sounds.getChildFile("Horn.bit").deleteFile()); // Such as one on a stick.
    CHECK(toldAtStart().isEmpty());
    put("Horn.bit");
    CHECK(toldAtStart().isEmpty());
    put("Tuba.bit");
    CHECK(toldAtStart() == juce::StringArray{"Tuba.bit"});
    CHECK(toldAtStart().isEmpty());

    // Another one with the same name.
    REQUIRE(rig.folders.sounds.getChildFile("Band").createDirectory().wasOk());
    put("Band/Horn.bit");
    CHECK(toldAtStart() == juce::StringArray{"Band/Horn.bit"});
    CHECK(toldAtStart().isEmpty());
}

TEST_CASE("the person hears again of an own sound that breaks a second time, if it was there for a whole start")
{
    SoundsWithOthers rig;
    REQUIRE(rig.folders.sounds.getChildFile("Band").createDirectory().wasOk());
    const auto horn = rig.folders.sounds.getChildFile("Band/Horn.bit");
    const auto other = rig.folders.sounds.getChildFile("Horn.bit");
    for (const auto& file : {horn, other})
        REQUIRE(file.replaceWithText("not a sound"));
    const auto linesAtStart = [&] {
        rig.asked.clear();
        rig.start();
        return rig.asked.empty() ? 0 : rig.asked.front().first.lines.size();
    };
    const auto repair = [&] {
        REQUIRE(horn.deleteFile());
        REQUIRE(rig.air.copyFileTo(horn));
    };
    const auto damage = [&] { REQUIRE(horn.replaceWithText("not a sound")); };
    CHECK(linesAtStart() == 2);
    SUBCASE("two starts in a row can open it")
    {
        repair();
        CHECK(linesAtStart() == 0);
        CHECK(linesAtStart() == 0);
        damage();
        CHECK(linesAtStart() == 1);
        REQUIRE(rig.asked.front().first.lines[0].startsWith("Band/Horn.bit: "));
        CHECK(linesAtStart() == 0);
    }
    SUBCASE("it is back at every second start, such as on a stick")
    {
        for (auto time = 0; time < 3; ++time) {
            repair();
            CHECK(linesAtStart() == 0);
            damage();
            CHECK(linesAtStart() == 0);
        }
    }
    SUBCASE("only the list finds it while the app runs")
    {
        repair();
        rig.own->lookForNew();
        rig.settle();
        damage();
        CHECK(linesAtStart() == 0);
    }
}

TEST_CASE("the person hears of each own sound that cannot be opened, also when others have the same name")
{
    SoundsWithOthers rig;
    rig.folders.homeInDocuments = rig.temporary.folder.getChildFile("Documents/App");
    const auto newsAfterDamageTo = [&](const juce::File& sound) {
        REQUIRE(sound.getParentDirectory().createDirectory().wasOk());
        REQUIRE(sound.replaceWithText("not a sound"));
        rig.asked.clear();
        rig.start();
        return rig.asked.empty() ? juce::StringArray{} : rig.asked.front().first.lines;
    };
    const auto isOnly = [](const juce::StringArray& lines, const juce::String& name) {
        return lines.size() == 1 && lines[0].startsWith(name + ": ");
    };
    const auto& sounds = rig.folders.sounds;
    CHECK(isOnly(newsAfterDamageTo(sounds.getChildFile("Horn.bit")), "Horn.bit"));
    CHECK(isOnly(newsAfterDamageTo(sounds.getChildFile("Band/Horn.bit")), "Band/Horn.bit"));
    CHECK(isOnly(newsAfterDamageTo(sounds.getChildFile("Drums/Horn.bit")), "Drums/Horn.bit"));

    rig.folders.homeTakesFiles = false; // So those in Documents count, too.
    const auto inDocuments = rig.folders.homeInDocuments.getChildFile("Sounds/Horn.bit");
    CHECK(isOnly(newsAfterDamageTo(inDocuments), inDocuments.getFullPathName()));
    CHECK(newsAfterDamageTo(inDocuments).isEmpty());
}

TEST_CASE("an update does not tell again of an own sound that the last release told without its folder")
{
    SoundsWithOthers rig;
    const auto newsAtStart = [&] {
        rig.asked.clear();
        rig.start();
        return rig.asked.empty() ? juce::StringArray{} : rig.asked.front().first.lines;
    };
    const auto put = [&](const juce::String& name) {
        const auto sound = rig.folders.sounds.getChildFile(name);
        REQUIRE(sound.getParentDirectory().createDirectory().wasOk());
        REQUIRE(sound.replaceWithText("not a sound"));
    };
    put("Band/Horn.bit");
    const auto told = newsAtStart();
    REQUIRE(told.size() == 1);
    REQUIRE(told[0].startsWith("Band/Horn.bit: "));
    rig.settings.clear();
    rig.settings.setValue("files.unreadableSounds", told[0].fromFirstOccurrenceOf("/", false, false));
    CHECK(newsAtStart().isEmpty());

    // The old line does not stand for any other sound with this name.
    put("Horn.bit");
    put("Drums/Horn.bit");
    CHECK(newsAtStart().size() == 2);
    CHECK(newsAtStart().isEmpty());
}

TEST_CASE("the person hears again of a folder with own sounds that closes a second time")
{
    SoundsWithOthers rig;
    const auto band = rig.folders.sounds.getChildFile("Band");
    REQUIRE(band.createDirectory().wasOk());
    REQUIRE(rig.air.copyFileTo(band.getChildFile("Horn.bit")));
    auto isClosed = true;
    rig.theDisk.insteadOfList = [&](const std::filesystem::path& folder) {
        return isClosed && folder == pathTo(band) ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    const auto toldAtStart = [&] {
        rig.asked.clear();
        rig.start();
        return rig.asked.empty() ? juce::String{} : rig.asked.front().first.lines[0];
    };
    CHECK(toldAtStart().startsWith("Band: "));
    CHECK(toldAtStart().isEmpty());
    isClosed = false;
    CHECK(toldAtStart().isEmpty());
    CHECK(toldAtStart().isEmpty());
    isClosed = true;
    CHECK(toldAtStart().startsWith("Band: "));
}

TEST_CASE("giving up on an own sound says which files stay")
{
    SoundsWithOthers rig;
    auto renames = 0;
    rig.theDisk.beforeRename = [&](const auto&, const auto&) -> std::optional<DiskResult> {
        // The old file has made room, and then the drive stops working.
        return renames++ == 0 ? std::nullopt : std::optional{DiskResult::unreachable};
    };
    rig.replaceAir();
    CHECK_FALSE(rig.air.exists());
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.front().first.title.contains("is not finished"));
    const auto files = rig.asked.front().first.lines;
    REQUIRE(files.size() == 2); // The old one and the new one.

    rig.answer(1); // Give up.
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.front().first.title.contains("are still there"));
    CHECK(rig.asked.front().first.lines == files);
    rig.answer(0);

    rig.theDisk.beforeRename = nullptr;
    rig.start();
    CHECK(rig.asked.empty());
    for (const auto& file : files)
        CHECK(juce::File{file}.existsAsFile());
}

TEST_CASE("giving up on an own sound that was saved meanwhile asks nothing again")
{
    SoundsWithOthers rig;
    auto works = true;
    rig.theDisk.beforeRename = [&](const auto&, const auto&) {
        // The old file has made room, and then the drive stops working.
        return std::exchange(works, false) ? std::nullopt : std::optional{DiskResult::unreachable};
    };
    rig.replaceAir();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.front().first.title.contains("is not finished"));

    rig.theDisk.beforeRename = nullptr;
    REQUIRE(rig.own->save({{.name = "Bass"}})); // The app looks at the other one again.
    rig.settle();
    CHECK(rig.air.existsAsFile());
    REQUIRE(rig.asked.size() == 2);
    rig.answer(1); // Give up.
    rig.answer(0);
    CHECK(rig.asked.empty());
}

TEST_CASE("a message about an own sound never offers a folder or a place, because nobody can choose one for it")
{
    SoundsWithOthers rig;
    juce::String whatHelps;
    SUBCASE("saving there is not allowed")
    {
        rig.theDisk.beforeRename = [](const auto&, const auto&) { return std::optional{DiskResult::notAllowed}; };
        whatHelps = "Make the folder writable again";
    }
    SUBCASE("the drive is not safe")
    {
        rig.theDisk.isSafe = false;
        whatHelps = "saved with the song";
    }
    REQUIRE(rig.own->save({{.name = "Bass"}}));
    rig.settle();
    REQUIRE(rig.own->rename({"Air"}, "Water"));
    rig.settle();
    rig.own->finish([](bool) {}); // Asks about Bass, which would be lost.
    rig.settle();
    REQUIRE(rig.asked.size() == 3);
    CHECK(rig.asked[0].first.title.contains("was not saved"));
    CHECK(rig.asked[1].first.title.contains("was not renamed"));
    CHECK(rig.asked[2].first.title.contains("is not saved as a file"));
    for (const auto& [question, answers] : rig.asked) {
        CAPTURE(question.text);
        CHECK(question.text.contains("your Sounds folder"));
        CHECK(question.text.contains(whatHelps));
        CHECK_FALSE(question.text.containsIgnoreCase("another folder"));
        CHECK_FALSE(question.text.containsIgnoreCase("somewhere else"));
    }
}

TEST_CASE("only messages about own sounds leave out that another folder can help")
{
    SaveEnd end;
    end.error = cannotSave(DiskResult::notAllowed);
    end.error.message = "It is not known yet. " + end.error.message;
    end.leftThere = {pathOf("/Somewhere/Bass backup")};
    for (const auto* file : {"/Songs/Bass.rib", "/Sounds/Bass.bit"}) {
        CAPTURE(file);
        end.file = pathOf(file);
        const auto notFinished =
            questions::trouble({.kind = KeeperTrouble::Kind::saveNotFinished, .error = end.error, .save = end});
        for (const auto& question : {notFinished, questions::filesLeft(end), questions::saveEndedLater(end)}) {
            CHECK(question.text.startsWith("It is not known yet. "));
            CHECK(question.text.contains("another folder") == juce::String{file}.startsWith("/Songs"));
        }
    }
}
