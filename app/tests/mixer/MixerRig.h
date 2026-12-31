#pragma once

#include "../ListsInside.h"
#include "../Messages.h"
#include "../TimeGoesBy.h"
#include "../controls/Rig.h"
#include "core/playback/SilentTracks.h"
#include "look/SilentTrackText.h"
#include "mixer/MixerPanel.h"

namespace iconsequence::test {

inline const int startVolume = TrackSettings{}.volume.value(); // Of every track in a new song.

// The mixer without a window, as large as in the app.
struct MixerRig : Rig {
    MixerRig()
    {
        panel->setSize(1248, 165); // What a large panel gives its content.
        board().setSize(1248, 381);
        board().setVisible(true);
        panel->rowOverControls().setSize(1100, 44);
        panel->rowOverControls().setVisible(true);
        panel->showsLessMovement = [] { return false; }; // Whatever this computer is set to.
    }

    juce::Component& board() { return panel->partOverGrid(); }

    mixer::VolumeFader& fader(const juce::String& name) { return find<mixer::VolumeFader>(board(), name + " volume"); }
    juce::Label& number(const juce::String& name) { return find<juce::Label>(board(), name + " volume number"); }

    // The button of a place in the column of its rack, such as "FX 2" and "Master 1", whatever stands there.
    juce::Button& inColumn(const juce::String& place)
    {
        juce::Button* found = nullptr;
        const std::function<void(juce::Component&)> search = [&](juce::Component& part) {
            for (auto* child : part.getChildren()) {
                if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getName() == place)
                    found = button;
                search(*child);
            }
        };
        search(board());
        REQUIRE_MESSAGE(found, "No column has ", place);
        return *found;
    }

    // The track counts from 1, as on screen. The name is "mute" or "solo".
    juce::TextButton& button(int number, const juce::String& name)
    {
        return button("Track " + juce::String(number), name);
    }
    // The strip is one of a track or of four tracks together, such as "Tracks 5-8".
    juce::TextButton& button(const juce::String& strip, const juce::String& name)
    {
        return find<juce::TextButton>(board(), strip + " " + name);
    }

    // The sign for a silent track, whether or not it can be seen. The track counts from 1.
    mixer::SilentSign& sign(int number)
    {
        for (auto* child : fader("Track " + juce::String(number)).getParentComponent()->getChildren())
            if (auto* sign = dynamic_cast<mixer::SilentSign*>(child))
                return *sign;
        FAIL("Track ", number, " has no sign");
        std::abort();
    }

    // Both numbers count from 1, as on screen.
    mixer::SliderBox& send(int track, int place)
    {
        return find<mixer::SliderBox>(board(), "Track " + juce::String(track) + " send to FX " + juce::String(place));
    }
    mixer::SliderBox& setting(int place, const juce::String& name, const juce::String& kind = "Delay")
    {
        const bool output = name == "Volume" && kind != "Delay" && kind != "Reverb";
        auto& parent = output ? panel->rowOverControls() : *panel;
        return find<mixer::SliderBox>(parent, "FX " + juce::String(place) + " " + kind + " " + name);
    }

    // Such as "FX 1 on" and "FX 2 Filter Low".
    juce::TextButton& effectButton(const juce::String& name) { return find<juce::TextButton>(*panel, name); }

    // Chooses it from the list that the plus of an empty place opens.
    void add(const juce::String& kind, int place)
    {
        ListsInside lists{*panel};
        find(*panel, "Add an effect to FX " + juce::String(place)).onClick();
        lists.choose(kind);
        deliverMessages();
        deliverChanges();
    }

    // Whether a setting or a button of an effect can be seen.
    static bool isShown(const juce::Component& control)
    {
        return control.isVisible() && control.getParentComponent()->isVisible();
    }

    const TrackSettings& settings(int index) const { return app.editor.song().tracks[static_cast<std::size_t>(index)]; }
    const TrackGroupSettings& group(int row) const
    {
        return app.editor.song().trackGroups[static_cast<std::size_t>(row)];
    }
    int track(int index) const { return settings(index).volume.value(); }
    int master() const { return app.editor.song().masterVolume.value(); }

    std::vector<float> record(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left.size());
        app.engine.process(left.data(), right.data(), frames);
        return left;
    }

    // Lets the sound go on until this is so. False when it is not after ten seconds of the song.
    // Looks often: on a busy computer, silence runs into the pictures between two blocks of sound.
    template <typename Condition>
    bool playUntil(const Condition& isSo)
    {
        constexpr int mostBlocks = 100, framesOfBlock = 4800, looksPerBlock = 5; // A block is 100 ms.
        for (int block = 0; block < mostBlocks; ++block) {
            run(framesOfBlock);
            for (int look = 0; look < looksPerBlock; ++look) {
                letTimeGoBy(100 / looksPerBlock);
                if (isSo())
                    return true;
            }
        }
        return false;
    }

    // Each control shows what the song says, in both places.
    void checkThatThePanelShowsTheSong()
    {
        deliverChanges();
        for (int index = 0; index < trackCount; ++index) {
            const auto name = "Track " + juce::String(index + 1);
            CAPTURE(name);
            CHECK(fader(name).volume().value() == track(index));
            CHECK(number(name).getText() == juce::String(track(index)));
            CHECK(button(index + 1, "mute").getToggleState() == settings(index).mute);
            CHECK(button(index + 1, "solo").getToggleState() == settings(index).solo);
            CHECK(sign(index + 1).isVisible() ==
                  silentTracks(app.editor.song())[static_cast<std::size_t>(index)]);
        }
        for (int row = 0; row < rowCount; ++row) {
            const auto name = "Tracks " + look::tracksInRow(row);
            CAPTURE(name);
            CHECK(fader(name).volume() == group(row).volume);
            CHECK(number(name).getText() == juce::String(group(row).volume.value()));
            CHECK(button(name, "mute").getToggleState() == group(row).mute);
            CHECK(button(name, "solo").getToggleState() == group(row).solo);
        }
        CHECK(fader("Master").volume().value() == master());
        CHECK(number("Master").getText() == juce::String(master()));
    }

    mixer::ShelfPositions positions;
    std::unique_ptr<MixerPanel> panel = std::make_unique<MixerPanel>(app, positions);
};

// Edges are drawn a little differently on each system.
inline bool isNear(juce::Colour drawn, juce::Colour expected)
{
    const auto areNear = [](int one, int other) {
        constexpr int mostApart = 40; // Of 255.
        return std::abs(one - other) <= mostApart;
    };
    return areNear(drawn.getAlpha(), expected.getAlpha()) && areNear(drawn.getRed(), expected.getRed()) &&
           areNear(drawn.getGreen(), expected.getGreen()) && areNear(drawn.getBlue(), expected.getBlue());
}

// For a setting such as the Gap of a reverb. There are two of the same name, one for a time and one for steps, and only
// one of them can be seen.
inline mixer::SliderBox& shownOf(mixer::SliderBox& either)
{
    mixer::SliderBox* found = nullptr;
    for (auto* child : either.getParentComponent()->getChildren())
        if (child->isVisible() && child->getTitle() == either.getTitle()) {
            CHECK(found == nullptr);
            found = dynamic_cast<mixer::SliderBox*>(child);
        }
    REQUIRE(found != nullptr);
    return *found;
}

inline mixer::SliderBox& shownOf(MixerRig& rig, int place, const juce::String& name, const juce::String& kind)
{
    return shownOf(rig.setting(place, name, kind));
}

inline mixer::SliderBox& gapOf(MixerRig& rig, int place)
{
    return shownOf(rig, place, "Gap", "Reverb");
}

} // namespace iconsequence::test
