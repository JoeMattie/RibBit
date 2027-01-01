#include "app.h"
#include "grid/GridArea.h"
#include "tests/support/Songs.h"
#include <array>

namespace {
using namespace iconsequence;
Song initialSong()
{
    auto song = songWithFourPatterns();
    slotIn(song, 0, {0, 4}) = Note{.pitch = Pitch{60}};
    return song;
}

struct Trial {
    juce::ScopedJuceInitialiser_GUI gui;
    juce::PropertySet settings;
    Toggles toggles{settings};
    Editor editor{initialSong()};
    LiveEngine engine;
    HeardPlayhead heard;
    juce::ChangeBroadcaster heardChanges, songChanges;
    Workspace workspace{editor, engine, heard, heardChanges, songChanges, toggles};
    GridArea grid{GridContext{editor, engine, heard, songChanges, workspace, toggles}};

    Trial()
    {
        engine.prepare(48000, 512);
        editor.onChange = [this] {
            engine.setSong(editor.snapshot());
            songChanges.sendChangeMessage();
        };
        engine.setSong(editor.snapshot());
    }
};
Trial& trial()
{
    static Trial instance;
    return instance;
}
constexpr int frames = 32768;
std::array<float, 2 * frames> samples;
} // namespace
juce::Component& rootComponent()
{
    return trial().grid;
}
extern "C" [[clang::export_name("noteStep")]] int noteStep()
{
    const auto slots = trial().workspace.shownSlots();
    int found = -1;
    for (int step = 0; step < stepCount; ++step)
        if (const auto* note = std::get_if<Note>(&slots.at({0, step}))) {
            if (note->pitch.value() != 60 || found != -1)
                return -2;
            found = step;
        }
    return found;
}
extern "C" [[clang::export_name("renderSong")]] float* renderSong(int rate)
{
    auto song = trial().editor.snapshot();
    auto engine = std::make_unique<LiveEngine>();
    engine->prepare(rate, 512);
    engine->setSong(song);
    if (!engine->play(startOfSong(*song)))
        return nullptr;
    for (int i = 0; i < frames; i += 512) {
        const auto t = std::chrono::duration<double>(double(i) / rate);
        engine->process(samples.data() + i, samples.data() + frames + i, 512,
                        LiveEngine::Clock::time_point{std::chrono::duration_cast<LiveEngine::Clock::duration>(t)});
    }
    return samples.data();
}
