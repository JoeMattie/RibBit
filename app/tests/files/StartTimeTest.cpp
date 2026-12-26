#include "TwoCopies.h"
#include "files/HomeFolder.h"

#include <iostream>

namespace iconsequence::test {

namespace {
double milliseconds()
{
    return juce::Time::getMillisecondCounterHiRes();
}

struct Start {
    double untilPage; // From then on, the person can use the app.
    double untilDone; // Every song in all folders was looked at.
};

Start start(const TwoCopies& copies, const juce::String& what)
{
    const auto before = milliseconds();
    DeskRig rig{std::make_unique<juce::PropertySet>(), copies.in(copies.newer)};
    rig.desk.start();
    const auto untilPage = milliseconds() - before;
    while (rig.desk.isLookingAtDisk()) {
        deliverMessages();
        rig.keeper->deliver();
        juce::Thread::sleep(1);
        REQUIRE(milliseconds() - before < 60'000);
    }
    const auto untilDone = milliseconds() - before;
    std::cout << "Found out: " << what << ": the page after " << juce::roundToInt(untilPage) << " ms, all done after "
              << juce::roundToInt(untilDone) << " ms" << std::endl;
    return {untilPage, untilDone};
}

// 100 kB each, which is a long song.
void put200Songs(const juce::File& home)
{
    const auto song = juce::String::repeatedString("0123456789", 10'000);
    for (int number = 0; number < 200; ++number)
        DeskRig::putOnDisk(home.getChildFile("Songs/Song " + juce::String{number} + ".rib"),
                           juce::String{number} + song);
}
} // namespace

TEST_CASE("start time: 200 songs do not make anybody wait")
{
    const auto withoutSongs = start(TwoCopies{}, "a start without songs");
    TwoCopies copies;
    put200Songs(copies.in(copies.newer).homeInDocuments);
    const auto first = start(copies, "the first start, which brings 200 songs over");
    CHECK(copies.newer.getChildFile("Songs").getNumberOfChildFiles(juce::File::findFiles) == 200);
    const auto next = start(copies, "the next start, with 200 songs in each of two folders");
    constexpr double mostMore = 200; // Nobody notices that, and the computer may be busy with other things as well.
    CHECK(first.untilPage < withoutSongs.untilPage + mostMore);
    CHECK(next.untilPage < withoutSongs.untilPage + mostMore);
}

TEST_CASE("start time: to look for the home folder takes no longer with 200 songs beside the app")
{
    const TemporaryFolder computer;
    const auto app = computer.folder.getChildFile("App");
    for (const auto* name : {"LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt"})
        DeskRig::putOnDisk(app.getChildFile(name), "a licence");
    const PlaceOfApp place{.isOnWindows = true,
                           .app = pathTo(app),
                           .temporary = pathTo(computer.folder.getChildFile("not there")),
                           .documents = pathTo(computer.folder.getChildFile("Documents/App"))};
    for (const auto* what : {"without songs", "with 200 songs"}) {
        const auto before = milliseconds();
        const auto found = homeFolderFor(realDisk(), place);
        const auto time = milliseconds() - before;
        std::cout << "Found out: to look for the home folder " << what << ": " << juce::String{time, 1} << " ms"
                  << std::endl;
        CHECK(found.folder == place.app);
        CHECK(time < 500);
        put200Songs(app);
    }
}

} // namespace iconsequence::test
