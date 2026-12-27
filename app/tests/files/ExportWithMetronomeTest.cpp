// The click of the metronome must never get into a file.

#include "ExportRig.h"
#include "PageRig.h"

using namespace iconsequence;
using test::PageRig;

namespace {
using ExportPageRig = test::Exporting<PageRig>;

// About ten seconds, so that a few clicks come while the file is made.
Song tenSeconds()
{
    auto song = test::tune();
    for (int i = 0; i < 8; ++i)
        song.order.push_back({.patterns = song.order[0].patterns});
    return song;
}

std::vector<char> exported(ExportPageRig& rig, const ExportChoices& choices)
{
    rig.askForName(choices);
    rig.windows->choose(rig.wav);
    rig.waitUntil([&] {
        rig.hear(0.02); // What plays, plays on.
        return rig.asked().contains("Exported");
    });
    rig.settle();
    return test::bytesOf(rig.wav);
}
} // namespace

TEST_CASE("an exported file is the same, byte for byte, with the metronome off, on, and clicking during the export")
{
    for (const auto& choices :
         {ExportChoices{.wavQuality = WavQuality::bits16}, ExportChoices{.wavQuality = WavQuality::bits24},
          ExportChoices{.format = SoundFormat::mp3}}) {
        const auto exportedWith = [&choices](bool isOn, bool isPlaying) {
            ExportPageRig rig{tenSeconds()};
            if (isOn)
                rig.press(rig.page(), "Metro");
            CHECK(rig.app.workspace.isMetronomeOn() == isOn);
            if (isPlaying)
                rig.app.workspace.togglePlay();
            return exported(rig, choices);
        };
        const auto without = exportedWith(false, false);
        CHECK(without.size() > 1'000'000);
        CHECK(exportedWith(true, false) == without);
        CHECK(exportedWith(true, true) == without);
    }
}
