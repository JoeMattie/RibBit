#include "TwoCopies.h"
#include "files/HomeNews.h"
#include "files/SongList.h"

namespace iconsequence::test {

namespace {
const juce::String askedForBus = juce::String{"Bring over "} + questions::quoted("Bus") + "?";
const juce::String besideTheApp = "the folder Songs beside the app";

AppFolders with(AppFolders folders, const HomeFolder& found)
{
    folders.found = found;
    folders.homeTakesFiles = found.canWrite;
    return folders;
}
} // namespace

TEST_CASE("bringing over: a new copy of the app has the songs of the last one, and says where they are")
{
    TwoCopies copies;
    copies.putIntoDocuments("Songs/Bus.rib", "bus");
    copies.putIntoDocuments("Songs/Band/Tram.rib", "tram");
    {
        Started rig{copies, copies.older};
        CHECK(rig.asked() == "Brought over 2 songs.");
        CHECK(rig.askedText().contains(copies.in(copies.older).homeInDocuments.getFullPathName() + ","));
        CHECK(rig.askedText().contains("Now they are in " + besideTheApp));
        CHECK(rig.app.songFinder.songs().size() == 2); // The list shows them at once.
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
        rig.saveSound("Bass");
    }
    Started rig{copies};
    CHECK(rig.asked() == "Brought over 2 songs and 1 sound.");
    CHECK(rig.askedText().contains(copies.older.getFullPathName() + ","));
    CHECK(rig.sounds() == "Bass");
    rig.answer("OK");
    CHECK(rig.asked().isEmpty());
    CHECK(copies.songInNewer("Bus") == "bus");
    CHECK(copies.songInNewer("Band/Tram") == "tram");
    CHECK(copies.older.getChildFile("Songs/Bus.rib").loadFileAsString() == "bus");
}

TEST_CASE("bringing over: the app asks when there are songs already")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Car.rib"), "car");
    {
        Started rig{copies};
        REQUIRE(rig.asked() == askedForBus);
        CHECK(rig.askedText().startsWith("This song is in " + copies.older.getFullPathName() + " and not here.\n"));
        CHECK(rig.askedText().contains(besideTheApp + ". No other song is replaced"));
        const auto& question = *rig.desk.question();
        REQUIRE(question.answers.size() == 3);
        CHECK(question.answers[static_cast<size_t>(question.escape)].label == "Later");
        CHECK(std::ranges::none_of(question.answers, &Question::Answer::losesSomething));
    }
    SUBCASE("somebody wants them")
    {
        Started rig{copies};
        rig.answer("Bring over");
        CHECK(rig.asked().isEmpty());
        CHECK(copies.songInNewer("Bus") == "bus");
        CHECK(rig.app.songFinder.songs().size() == 2);
    }
    SUBCASE("there is another one with the name")
    {
        DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Bus.rib"), "another bus");
        Started rig{copies};
        rig.answer("Bring over");
        CHECK(rig.asked() == questions::quoted("Bus") + " is here as " + questions::quoted("Bus 2") + ".");
        CHECK(rig.askedText().contains(copies.newer.getChildFile("Songs").getFullPathName()));
        CHECK(copies.songInNewer("Bus") == "another bus");
        CHECK(copies.songInNewer("Bus 2") == "bus");
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
    }
    SUBCASE("another one comes into that folder meanwhile, and the app asks about it, too")
    {
        Started rig{copies};
        copies.saveInOlder("Boat", "boat");
        rig.answer("Bring over");
        CHECK(rig.asked() == "Bring over " + questions::quoted("Boat") + "?");
        CHECK(copies.songInNewer("Bus") == "bus");
        CHECK(copies.songInNewer("Boat").isEmpty());
        rig.answer("Bring over");
        CHECK(rig.asked().isEmpty());
        CHECK(copies.songInNewer("Boat") == "boat");
    }
    SUBCASE("somebody does not want them, and hears once where they are")
    {
        {
            Started rig{copies};
            rig.answer("Leave it there");
            CHECK(rig.asked() == "The songs stay where they are.");
            CHECK(rig.askedText().contains(copies.older.getFullPathName()));
            CHECK(rig.askedText().contains("Open other"));
            rig.answer("OK");
            CHECK(rig.asked().isEmpty());
        }
        const Started next{copies};
        CHECK(next.asked().isEmpty());
        CHECK(copies.songInNewer("Bus").isEmpty());
    }
    SUBCASE("somebody does not want it, and another one comes into that folder meanwhile")
    {
        Started rig{copies};
        copies.saveInOlder("Boat", "boat");
        rig.answer("Leave it there");
        rig.answer("OK");
        CHECK(rig.asked() == "Bring over " + questions::quoted("Boat") + "?");
        rig.answer("Bring over");
        CHECK(rig.asked().isEmpty());
        CHECK(copies.songInNewer("Boat") == "boat");
        CHECK(copies.songInNewer("Bus").isEmpty());
    }
    SUBCASE("somebody decides later")
    {
        {
            Started rig{copies};
            rig.answer("Later");
            CHECK(rig.asked().isEmpty());
        }
        const Started next{copies};
        CHECK(next.asked() == askedForBus);
    }
}

TEST_CASE("bringing over: what cannot come is told, and comes later")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    const auto inPlaceOfTheFolder = copies.newer.getChildFile("Songs");
    DeskRig::putOnDisk(inPlaceOfTheFolder, "a file");
    Started rig{copies};
    if (rig.asked() == askedForBus) // A file in that place is no empty folder.
        rig.answer("Bring over");
    REQUIRE(rig.asked() == "The song " + questions::quoted("Bus") + " could not be brought over.");
    CHECK(rig.askedText().contains("It stays in " + copies.older.getFullPathName()));
    CHECK(rig.askedText().contains("tries again next time"));
    REQUIRE(inPlaceOfTheFolder.deleteFile());
    SUBCASE("at once")
    {
        rig.answer("Try again");
        CHECK(rig.asked() == "Brought over 1 song.");
    }
    SUBCASE("at the next start, without asking")
    {
        rig.answer("Later");
        CHECK(rig.asked().isEmpty());
        const Started next{copies};
        CHECK(next.asked() == "Brought over 1 song.");
    }
    SUBCASE("never, because somebody does not want it any more")
    {
        rig.answer("Leave them there");
        CHECK(rig.asked() == "The songs stay where they are.");
        const Started next{copies};
        CHECK(next.asked().isEmpty());
        CHECK(copies.songInNewer("Bus").isEmpty());
        return;
    }
    CHECK(copies.songInNewer("Bus") == "bus");
}

#if !JUCE_WINDOWS
TEST_CASE("bringing over: the app says so when nobody can look into the last folder")
{
    TwoCopies copies;
    copies.older = copies.disk.folder.getChildFile("Stick/App 1");
    copies.saveInOlder("Bus", "bus");
    copies.putIntoDocuments("Songs/Tram.rib", "tram");
    const auto stick = pathTo(copies.older.getParentDirectory());
    std::filesystem::permissions(stick, std::filesystem::perms::none);
    {
        Started rig{copies};
        CHECK(rig.asked() == "A folder with songs cannot be read.");
        CHECK(rig.askedText().contains(copies.older.getFullPathName()));
        CHECK(rig.askedText().contains("Its drive may have been taken out."));
        rig.answer("Later");
        CHECK(rig.asked().isEmpty()); // Nothing of the older ones.

        Started next{copies};
        next.answer("Leave them there");
        next.answer("OK");
        CHECK(next.asked() == juce::String{"Bring over "} + questions::quoted("Tram") + "?");
        CHECK(next.askedText().contains("The app cannot look into " + copies.older.getFullPathName()));
    }
    std::filesystem::permissions(stick, std::filesystem::perms::owner_all);
}

TEST_CASE("bringing over: a folder that cannot be read is told also after somebody does not want the other songs")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.saveInOlder("Band/Tram", "tram");
    DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Car.rib"), "car");
    const auto band = copies.older.getChildFile("Songs/Band");
    std::filesystem::permissions(pathTo(band), std::filesystem::perms::none);
    {
        Started rig{copies};
        REQUIRE(rig.asked() == askedForBus);
        CHECK_FALSE(rig.askedText().contains("Band"));
        rig.answer("Leave it there");
        rig.answer("OK");
        REQUIRE(rig.desk.question() != nullptr);
        CHECK(rig.desk.question()->lines == juce::StringArray{"Songs/Band"});
        rig.answer("Leave them there");
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
    }
    std::filesystem::permissions(pathTo(band), std::filesystem::perms::owner_all);
    const Started next{copies};
    CHECK(next.asked() == "Bring over " + questions::quoted("Band/Tram") + "?");
}
#endif

TEST_CASE("bringing over: the app cannot note that somebody does not want the songs, and tries again until it closes")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Car.rib"), "car");
    const auto list = copies.in(copies.newer).usedHomes;
    const auto content = list.loadFileAsString();
    {
        Started rig{copies};
        REQUIRE(rig.asked() == askedForBus);
        REQUIRE(list.deleteFile());
        REQUIRE(list.createDirectory()); // So nobody can write into it.
        rig.answer("Leave it there");
        CHECK(rig.asked() == "The app could not note your answer.");
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
        REQUIRE(list.deleteRecursively());
        REQUIRE(list.replaceWithText(content));
    }
    const auto used = UsedFolders{realDisk(), pathTo(list)}.newestFirst().value();
    REQUIRE(used.size() == 2);
    CHECK(used.front().home.folder == pathTo(copies.newer)); // The next copy of the app hears of the answer there.
    const Started next{copies};
    CHECK(next.asked().isEmpty());
}

TEST_CASE("bringing over: nothing comes at a start that is not the usual one, and the questions wait")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.putIntoDocuments("Songs/Tram.rib", "tram");
    const auto documents = copies.in(copies.newer).homeInDocuments;
    for (const auto why : {WhyDocuments::insideZip, WhyDocuments::asAdministrator}) {
        const HomeFolder found{.folder = pathTo(documents), .whyDocuments = why, .app = pathTo(copies.newer)};
        for (int start = 0; start < 2; ++start) { // It says so each time.
            DeskRig rig{std::make_unique<juce::PropertySet>(), with(copies.in(documents), found)};
            rig.desk.start();
            rig.settle();
            CHECK(rig.asked().startsWith("The app was started "));
            CHECK(rig.askedText().contains(documents.getFullPathName()));
            rig.answer("OK");
            CHECK(rig.asked().isEmpty());
        }
    }
    CHECK_FALSE(documents.getChildFile("Songs/Bus.rib").exists());
    // But where the app will always use Documents, it asks.
    const HomeFolder found{
        .folder = pathTo(documents), .whyDocuments = WhyDocuments::amongPrograms, .app = pathTo(copies.newer)};
    Started rig{copies, with(copies.in(documents), found)};
    CHECK(rig.asked() == "The app is in a folder for programs.");
    rig.answer("OK");
    CHECK(rig.asked() == askedForBus);
    CHECK(rig.askedText().contains("the folder " + documents.getChildFile("Songs").getFullPathName()));
}

TEST_CASE("bringing over: the list shows the songs beside the app and the new ones that cannot go there")
{
    TwoCopies copies;
    DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Bus.rib"), "bus");
    copies.putIntoDocuments("Songs/Tram.rib", "tram");
    copies.saveInOlder("Car", "car");
    const HomeFolder found{.folder = pathTo(copies.newer), .whyDocuments = {}, .canWrite = false};
    Started rig{copies, with(copies.in(copies.newer), found)};
    CHECK(rig.asked() == "The app cannot write in its own folder.");
    CHECK(rig.askedText().contains(copies.in(copies.newer).homeInDocuments.getFullPathName()));
    rig.answer("OK");
    CHECK(rig.asked().isEmpty()); // No song of another copy of the app gets in between.
    rig.desk.lookForSongs();      // As when somebody opens the window.
    rig.settle();
    CHECK(rig.app.songFinder.songs().size() == 2);
}

TEST_CASE("bringing over: the empty list says where songs go, and whether anybody can look there")
{
    TwoCopies copies;
    const auto textOfList = [](DeskRig& rig) {
        rig.desk.lookForSongs(); // As when somebody opens the window.
        rig.settle();
        return SongList{rig.desk, rig.app.songFinder}.textWithoutSongs();
    };
    {
        Started rig{copies};
        CHECK(textOfList(rig).startsWith("No songs here yet."));
        CHECK(textOfList(rig).endsWith(besideTheApp));
        REQUIRE_FALSE(copies.newer.getChildFile("Songs").exists());
        rig.desk.lookForSongs(); // As when somebody opens the window.
        rig.settle();
        CHECK(textOfList(rig).startsWith("No songs here yet."));
    }
    {
        const auto documents = copies.in(copies.newer).homeInDocuments;
        Started rig{copies, documents};
        CHECK(textOfList(rig).endsWith(documents.getChildFile("Songs").getRelativePathFrom(copies.disk.folder)));
    }
#if !JUCE_WINDOWS
    const auto songs = copies.newer.getChildFile("Songs");
    REQUIRE(songs.createDirectory());
    std::filesystem::permissions(pathTo(songs), std::filesystem::perms::none);
    {
        DeskRig rig{std::make_unique<juce::PropertySet>(), copies.in(copies.newer)};
        rig.desk.lookForSongs();
        rig.settle();
        CHECK(textOfList(rig).startsWith("The folder with your songs cannot be read:"));
        CHECK(textOfList(rig).endsWith(songs.getFullPathName()));
    }
    std::filesystem::permissions(pathTo(songs), std::filesystem::perms::owner_all);
    // The list shows the songs of two folders then, and only the other one cannot be read.
    auto folders = copies.in(copies.newer);
    folders.homeTakesFiles = false;
    const auto inDocuments = folders.homeInDocuments.getChildFile("Songs");
    REQUIRE(inDocuments.createDirectory());
    std::filesystem::permissions(pathTo(inDocuments), std::filesystem::perms::none);
    {
        DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
        rig.desk.lookForSongs();
        rig.settle();
        CHECK(textOfList(rig).endsWith(inDocuments.getFullPathName()));
    }
    std::filesystem::permissions(pathTo(inDocuments), std::filesystem::perms::owner_all);
#endif
}

TEST_CASE("bringing over: the folder in Documents gets nothing without a question, because other copies use it, too")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    const auto documents = copies.in(copies.newer).homeInDocuments;
    const auto bus = documents.getChildFile("Songs/Bus.rib");
    Started rig{copies, documents};
    CHECK(rig.asked() == askedForBus);
    CHECK_FALSE(bus.exists());
    rig.answer("Bring over");
    CHECK(bus.loadFileAsString() == "bus");
}

#if !JUCE_WINDOWS
TEST_CASE("bringing over: two names of one folder show each song once")
{
    TwoCopies copies;
    auto folders = copies.in(copies.newer);
    folders.homeTakesFiles = false; // The list shows the songs beside the app and those in Documents.
    const auto inDocuments = folders.homeInDocuments.getChildFile("Songs");
    DeskRig::putOnDisk(inDocuments.getChildFile("Bus.rib"), "bus");
    SUBCASE("a link")
    {
        REQUIRE(copies.newer.createDirectory());
        std::filesystem::create_directory_symlink(pathTo(inDocuments), pathTo(folders.songs));
    }
    SUBCASE("the same folder")
    {
        folders.home = folders.homeInDocuments;
        folders.songs = inDocuments;
    }
    DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
    rig.desk.lookForSongs();
    rig.settle();
    CHECK(rig.app.songFinder.songs().size() == 1);
}
#endif

TEST_CASE("bringing over: while the app waits for a slow drive, the empty list says that it still looks")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    const auto textOfList = [](DeskRig& rig) { return SongList{rig.desk, rig.app.songFinder}.textWithoutSongs(); };
    DeskRig rig{std::make_unique<juce::PropertySet>(), copies.in(copies.newer)};
    HeldFile bus{rig.spareDisk, pathTo(copies.older.getChildFile("Songs/Bus.rib"))};
    const auto waitUntil = [&](const auto& isSo) {
        const auto end = juce::Time::getMillisecondCounter() + 20'000;
        while (!isSo()) {
            REQUIRE(juce::Time::getMillisecondCounter() < end);
            deliverMessages();
            rig.keeper->deliver();
            juce::Thread::sleep(1);
        }
    };
    rig.desk.start();
    rig.desk.lookForSongs(); // As when somebody opens the window. The Songs folder itself answers at once.
    waitUntil([&] { return bus.isHeld() && rig.app.songFinder.haveSongsFoldersAnswered(); });
    CHECK(textOfList(rig).startsWith("No songs here yet.")); // Most starts are faster, and nothing flashes up.
    waitUntil([&] { return rig.desk.isLookingForOldSongs(); });
    CHECK(textOfList(rig).startsWith("Looking for your songs"));
    CHECK(textOfList(rig).endsWith("You can work meanwhile."));
    CHECK(rig.asked().isEmpty());
    rig.edit();

    SUBCASE("then the songs come")
    {
        bus.letGo();
        rig.settle();
        CHECK(rig.asked() == "Brought over 1 song.");
        CHECK(rig.app.songFinder.songs().size() == 1);
    }
    SUBCASE("then it cannot be read")
    {
        bus.fail();
        rig.settle();
        CHECK(rig.asked().isNotEmpty());
    }
    waitUntil([&] { return !rig.desk.isLookingForOldSongs(); });
    CHECK(textOfList(rig).startsWith("No songs here yet."));
}

TEST_CASE("bringing over: somebody closes the app while a song is fetched, and starts it again at once")
{
    struct App {
        App(const AppFolders& folders, Disk& disk) : spare(folders, disk)
        {
            spare.ask = [this](const Question& question, const std::vector<std::function<void()>>& then) {
                asked.add(question.title);
                if (!then.empty() && then.front())
                    then.front()();
            };
            spare.say = [](const juce::String&) {};
            spare.songsHaveCome = [] {};
            spare.start();
            spare.lookForSongsElsewhere();
        }
        void wait()
        {
            while (spare.isWorking()) {
                deliverMessages();
                juce::Thread::sleep(1);
            }
        }
        juce::StringArray asked;
        SpareSongs spare;
    };
    TwoCopies copies;
    const juce::StringArray all{"Bus", "Car", "Tram"};
    for (const auto& name : all)
        copies.saveInOlder(name, name);
    const auto folders = copies.in(copies.newer);
    DiskWithOthers slowDisk;
    std::optional<HeldFile> song;
    SUBCASE("while it looks")
    {
        song.emplace(slowDisk, pathTo(copies.older.getChildFile("Songs/Car.rib")));
    }
    SUBCASE("while it copies")
    {
        song.emplace(slowDisk, pathTo(copies.older.getChildFile("Songs/Car.rib")), 2);
    }
    auto first = std::make_unique<App>(folders, slowDisk);
    while (!song->isHeld()) {
        REQUIRE(first->spare.isWorking());
        deliverMessages();
        juce::Thread::sleep(1);
    }
    App second{folders, realDisk()};
    second.wait();
    juce::Thread::launch([&] {
        juce::Thread::sleep(50); // The first one is closing by then.
        song->letGo();
    });
    first.reset();
    second.spare.tryAgain();
    second.wait();

    App third{folders, realDisk()};
    third.wait();
    CHECK(third.asked.isEmpty());
    juce::StringArray here;
    for (const auto& file : folders.songs.findChildFiles(juce::File::findFiles, true)) {
        here.add(file.getFileNameWithoutExtension());
        CHECK(file.loadFileAsString() == here.strings.getLast());
    }
    here.sort(false);
    CHECK(here == all);
}

TEST_CASE("bringing over: the words name the songs and where they are or were")
{
    const TwoCopies copies;
    const auto folders = copies.in(copies.newer);
    const HomeOfSongs from{pathTo(copies.older)};
    const auto old = copies.older.getFullPathName();

    const auto one = questions::songsWereNeverRead({from, {from.at("Songs/Bus.rib")}});
    CHECK(one.title == "The song " + questions::quoted("Bus") + " could not be brought over.");
    CHECK(one.text ==
          "It was in " + old + ". The app could not read it at an earlier start, and now it is not there any more.");
    CHECK(one.lines.isEmpty());

    const auto two = questions::songsWereNeverRead({from, {from.at("Songs/Bus.rib"), from.at("Sounds/Bass.bit")}});
    CHECK(two.title == "1 song and 1 sound could not be brought over.");
    CHECK(two.text.startsWith("They were in " + old + "."));
    CHECK(two.lines == juce::StringArray{"Bus", "Bass (sound)"});

    const auto folder = questions::songsNotOver(from, {{from.at("Songs/Tour 1.2"), DiskResult::notAllowed, {}}}, {});
    CHECK(folder.title == "Some songs could not be brought over.");
    CHECK(folder.text.endsWith("They stay in " + old + ", and the app tries again next time."));
    CHECK(folder.lines == juce::StringArray{"Songs/Tour 1.2"});

    const auto all = questions::songsNotOver(from, {{from.folder, DiskResult::unreachable, {}}}, {});
    CHECK(all.title == "A folder with songs cannot be read.");
    CHECK(all.text.endsWith("So the app cannot tell whether a song is missing here."));

    SongsElsewhere found;
    found.from = from;
    found.files = {"Songs/Bus.rib"};
    found.givenUpUnread = {pathTo(copies.newer)};
    const auto start = "The app cannot look into " + copies.newer.getFullPathName() + ", so ";
    CHECK(
        questions::bringOverSongs(found, folders).text.endsWith(start + "this can be a song that you deleted there."));
    found.files.push_back("Songs/Tram.rib");
    const auto question = questions::bringOverSongs(found, folders);
    CHECK(question.text.endsWith(start + "songs that you deleted there can be among these."));
    CHECK(question.lines == juce::StringArray{"Bus", "Tram"});
}

TEST_CASE("bringing over: a message has no fingerprint in a path and no word that only the note uses")
{
    const auto placeIn = [](const std::filesystem::path& folder) {
        const auto text = questions::songsStayThere({folder}).text;
        return text.fromFirstOccurrenceOf("They are in ", false, false)
            .upToFirstOccurrenceOf(". To open", false, false);
    };
    TwoCopies copies;
    const auto around = copies.newer.getParentDirectory();
    const std::string fingerprint = "{0123456789abcdef}";
    CHECK(placeIn(pathTo(copies.newer)) == copies.newer.getFullPathName());
    CHECK(placeIn(pathTo(around) / fingerprint / "App") ==
          "a folder in " + around.getFullPathName() + " that cannot be listed");
    CHECK(placeIn(pathOf("{Documents}/App")) == "Documents/App of another user or computer");
    CHECK(placeIn(pathOf("{User}/Downloads/App")) == "Downloads/App of another user or computer");
    CHECK(placeIn(pathOf("{User}/" + fingerprint + "/App")) ==
          "a folder that cannot be listed of another user or computer");

    const HomeOfSongs from{pathTo(around) / fingerprint / "App"};
    const auto question = questions::songsNotOver(from, {{from.folder, DiskResult::unreachable, {}}}, {});
    CHECK(question.text.contains("a folder in " + around.getFullPathName() + " that cannot be listed"));
    CHECK_FALSE((question.text + question.lines.joinIntoString(" ")).contains("{"));
}

TEST_CASE("where the songs are: each reason has its words, and those that last are told once for each folder")
{
    TwoCopies copies;
    const auto documents = copies.in(copies.newer).homeInDocuments;
    juce::PropertySet settings;
    const auto newsOf = [&](const HomeFolder& found) {
        const auto home = found.whyDocuments ? documents : copies.newer;
        juce::StringArray titles;
        for (const auto& news : newsAboutHome(with(copies.in(home), found), settings)) {
            CHECK(news.message.answers.size() == 1);
            CHECK(news.message.text.isNotEmpty());
            rememberTold(settings, news);
            titles.add(news.message.title);
        }
        return titles;
    };
    const auto app = pathTo(copies.newer);
    CHECK(newsOf({.folder = app, .whyDocuments = {}, .app = app}).isEmpty());

    juce::StringArray all;
    for (const auto why : {WhyDocuments::maybeInsideZip, WhyDocuments::withoutItsFiles, WhyDocuments::amongPrograms,
                           WhyDocuments::pathTooLong, WhyDocuments::cannotWrite}) {
        const auto first = newsOf({.folder = pathTo(documents), .whyDocuments = why, .app = app});
        REQUIRE(first.size() == 1);
        CHECK(all.addIfNotAlreadyThere(first[0]));
        CHECK(newsOf({.folder = pathTo(documents), .whyDocuments = why, .app = app}).isEmpty());
        CHECK(newsOf({.folder = pathTo(documents), .whyDocuments = why, .app = app / "moved"}) == first);
    }

    // Somebody has to do something about these.
    for (int start = 0; start < 2; ++start) {
        CHECK(newsOf({.folder = pathTo(documents), .whyDocuments = WhyDocuments::insideZip, .app = app}) ==
              juce::StringArray{"The app was started inside its zip."});
        CHECK(newsOf({.folder = pathTo(documents), .whyDocuments = WhyDocuments::asAdministrator, .app = app}) ==
              juce::StringArray{"The app was started as administrator."});
        CHECK(newsOf({.folder = app, .whyDocuments = {}, .canWrite = false, .app = app}) ==
              juce::StringArray{"The app cannot write in its own folder."});
        CHECK(newsOf({.folder = app, .whyDocuments = {}, .canWrite = false, .isOfOtherPerson = true, .app = app}) ==
              juce::StringArray{"The app cannot write in its own folder.", "The app was started as administrator."});
    }
    CHECK(questions::startedInsideZip(with(copies.in(documents), {.leavesSongs = true}))
              .text.contains("The songs in the zip are not in the list until then."));

    AppFolders onMac = copies.in(copies.newer);
    onMac.home = juce::File{};
    onMac.found = {.folder = pathTo(documents), .whyDocuments = WhyDocuments::notOnWindows};
    CHECK(newsAboutHome(onMac, settings).empty());
}

} // namespace iconsequence::test
