// What belongs to playing and not to the song must never get into a file: the click of the metronome and half speed.

#include "ExportRig.h"
#include "PageRig.h"

#include <atomic>
#include <memory>

using namespace iconsequence;
using test::PageRig;

namespace {
using ExportPageRig = test::Exporting<PageRig>;

// The first pattern has no notes, so that nothing but the click can be heard in it.
Song beginningWithoutNotes()
{
    auto song = test::tune();
    for (int i = 0; i < 8; ++i)
        song.order.push_back({.patterns = song.order[0].patterns});
    const auto empty = patternWithNumber(rowCount);
    song.patterns.push_back({.id = empty});
    song.order.insert(song.order.begin(), Column::with(empty));
    return song;
}

struct Exported {
    std::vector<char> file;
    float loudestClick = 0;
};

// An export stops the song, but Play works while it runs. So the export waits before it works out its sound, until the
// first part of the song has been played. Then a click sounds during it, however fast the computer is.
Exported exportWith(ExportPageRig& rig, const ExportChoices& choices, bool playsMeanwhile)
{
    struct Gate {
        std::atomic<bool> isReached = false;
        juce::WaitableEvent mayGo{true};
    };
    const auto gate = std::make_shared<Gate>(); // The export's thread can need it for longer than this.
    rig.exportDisk.bytesFree = [gate](const auto&) {
        gate->isReached = true;
        gate->mayGo.wait(20'000);
        return std::uint64_t{1'000'000'000};
    };
    rig.askForName(choices);
    rig.windows->choose(rig.wav);
    rig.waitUntil([&] { return gate->isReached.load(); });

    REQUIRE(rig.desk.runningExport() != nullptr);
    if (playsMeanwhile)
        rig.app.workspace.togglePlay();
    CHECK(rig.app.workspace.isPlaying() == playsMeanwhile);
    Exported result;
    constexpr double partOfAClick = 0.02;
    result.loudestClick = rig.hear(partOfAClick);
    gate->mayGo.signal();
    rig.waitUntil([&] {
        rig.hear(partOfAClick);
        return rig.asked().contains("Exported");
    });
    rig.settle();
    result.file = test::bytesOf(rig.wav);
    return result;
}
} // namespace

TEST_CASE("an exported file is the same, byte for byte, with Metro and half speed off, on, and heard during the export")
{
    for (const auto& choices :
         {ExportChoices{.wavQuality = WavQuality::bits16}, ExportChoices{.wavQuality = WavQuality::bits24},
          ExportChoices{.format = ExportFormat::mp3}}) {
        const auto exportedWith = [&choices](const juce::StringArray& buttons, bool playsMeanwhile) {
            ExportPageRig rig{beginningWithoutNotes()};
            for (const auto& button : buttons)
                rig.press(rig.page(), button);
            CHECK(rig.app.workspace.isMetronomeOn() == buttons.contains("Metro"));
            CHECK(rig.app.workspace.isAtHalfSpeed() == buttons.contains("Speed"));
            const auto result = exportWith(rig, choices, playsMeanwhile);
            CHECK((result.loudestClick > 0.1f) == (playsMeanwhile && buttons.contains("Metro")));
            return result.file;
        };
        const auto without = exportedWith({}, false);
        CHECK(without.size() > 1'000'000);
        for (const char* button : {"Metro", "Speed"}) {
            CHECK(exportedWith({button}, false) == without);
            CHECK(exportedWith({button}, true) == without);
        }
        CHECK(exportedWith({"Metro", "Speed"}, true) == without);
    }
}
