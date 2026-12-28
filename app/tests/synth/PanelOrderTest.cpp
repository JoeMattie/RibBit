// The order of the sections on the Synth panel, on the whole page.

#include "SynthRig.h"

using namespace iconsequence;

namespace {

const juce::StringArray fromLeft{"All four", "Arpeggiator", "Oscillator", "Output", "Wave", "Display",
                                 "Envelope", "Sound",       "Filter",     "Sweep",  "LFO"};

struct PanelOnPage : test::Rig {
    explicit PanelOnPage(juce::Point<int> size)
    {
        page.setSize(size.x, size.y);
        test::press(page, "Edit");
        test::press(page, "Arp"); // Or its pitches are grey, and Tab leaves them out.
        deliverChanges();
        test::deliverMessages();
    }

    juce::Component& controls() { return test::find<juce::Component>(page, "Controls"); }

    /// Empty for a part that belongs to no section, such as the scroll bar of the waves.
    static juce::String sectionOf(const juce::Component& part)
    {
        if (const auto* tile = dynamic_cast<const ControlTile*>(&part))
            return juce::String{tile->control().group.data(), tile->control().group.size()};
        if (dynamic_cast<const SynthDisplay*>(&part) != nullptr)
            return "Display";
        for (const auto* parent = &part; parent != nullptr; parent = parent->getParentComponent()) {
            if (dynamic_cast<const OscillatorChoice*>(parent) != nullptr)
                return "Oscillator";
            if (dynamic_cast<const ChoiceButtons*>(parent) != nullptr)
                return "Wave";
        }
        return {};
    }

    /// Without those that repeat the section before them.
    static juce::StringArray sectionsOf(const std::vector<juce::Component*>& parts)
    {
        juce::StringArray found;
        for (const auto* part : parts)
            if (const auto section = sectionOf(*part);
                section.isNotEmpty() && (found.isEmpty() || found.strings.getLast() != section))
                found.add(section);
        return found;
    }

    /// Of all that a section has, on the page.
    juce::Rectangle<int> placeOf(const juce::String& section)
    {
        juce::Rectangle<int> place;
        for (const auto* part : controls().getChildren()) {
            const bool isWaveList = section == "Wave" && dynamic_cast<const juce::Viewport*>(part) != nullptr;
            if (part->isVisible() && (isWaveList || sectionOf(*part) == section))
                place = place.getUnion(page.getLocalArea(part, part->getLocalBounds()));
        }
        return place;
    }

    PageView page{model};
};

} // namespace

TEST_CASE("the sections of the panel stand side by side in their order, and Tab and screen readers follow it")
{
    for (const auto size : {juce::Point{1280, 800}, juce::Point{960, 600}}) {
        CAPTURE(size.x);
        PanelOnPage rig{size};
        int left = 0;
        for (const auto& section : fromLeft) {
            CAPTURE(section);
            const auto place = rig.placeOf(section);
            CHECK_FALSE(place.isEmpty());
            CHECK(place.getX() > left);
            left = place.getRight();
        }
        CHECK(left < size.x);

        auto withoutDisplay = fromLeft; // It takes the keyboard only while somebody draws a wave.
        withoutDisplay.removeString("Display");
        CHECK(rig.sectionsOf(juce::KeyboardFocusTraverser{}.getAllComponents(&rig.controls())) == withoutDisplay);
        CHECK(rig.sectionsOf(juce::FocusTraverser{}.getAllComponents(&rig.controls())) == fromLeft);
    }
}
