// The click of the metronome must never get into a file.

#include "ExportRig.h"
#include "PageRig.h"

using namespace iconsequence;
using test::PageRig;

namespace {
using ExportPageRig = test::Exporting<PageRig>;

// About twelve seconds. The first pattern has no notes, so that nothing but the click can be heard in it.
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
    float loudestClick = 0; // While the export ran.
};

Exported exportWhilePlayingOn(ExportPageRig& rig, const ExportChoices& choices)
{
    Exported result;
    rig.askForName(choices);
    rig.windows->choose(rig.wav);
    rig.waitUntil([&] { return rig.desk.runningExport() != nullptr; });
    rig.waitUntil([&] {
        const bool isRunning = rig.desk.runningExport() != nullptr;
        const float loudest = rig.hear(0.02);
        if (isRunning && rig.app.engine.playhead().position.place == 0)
            result.loudestClick = std::max(result.loudestClick, loudest);
        return rig.asked().contains("Exported");
    });
    rig.settle();
    result.file = test::bytesOf(rig.wav);
    return result;
}
} // namespace

TEST_CASE("an exported file is the same, byte for byte, with the metronome off, on, and clicking during the export")
{
    for (const auto& choices :
         {ExportChoices{.wavQuality = WavQuality::bits16}, ExportChoices{.wavQuality = WavQuality::bits24},
          ExportChoices{.format = SoundFormat::mp3}}) {
        const auto exportedWith = [&choices](bool isOn, bool isPlaying) {
            ExportPageRig rig{beginningWithoutNotes()};
            if (isOn)
                rig.press(rig.page(), "Metro");
            CHECK(rig.app.workspace.isMetronomeOn() == isOn);
            if (isPlaying)
                rig.app.workspace.togglePlay();
            const auto result = exportWhilePlayingOn(rig, choices);
            CHECK((result.loudestClick > 0.1f) == (isOn && isPlaying));
            return result.file;
        };
        const auto without = exportedWith(false, false);
        CHECK(without.size() > 1'000'000);
        CHECK(exportedWith(true, false) == without);
        CHECK(exportedWith(true, true) == without);
    }
}
