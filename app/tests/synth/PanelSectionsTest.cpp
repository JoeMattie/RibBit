// The order of the sections on the Synth panel and the widths of what stands in them, on the whole page.

#include "SynthRig.h"
#include "synth/ControlLayout.h"
#include "synth/ControlsView.h"
#include "synth/ToText.h"
#include "synth/ValueText.h"

#include <set>

using namespace iconsequence;

namespace {

const juce::StringArray fromLeft{"All four", "Arpeggiator", "Oscillator", "Output", "Wave", "Display",
                                 "Envelope", "Sound",       "Filter",     "Sweep",  "LFO"};

struct PanelOnPage : test::Rig {
    explicit PanelOnPage(juce::Point<int> size)
    {
        page.setSize(size.x, size.y);
        test::press(page, "Instrument Edit");
        test::press(test::find<SoundList>(page, "Sounds"), "Edit");
        test::buttonNamed(page, "Arp").triggerClick(); // Or its pitches are grey, and Tab leaves them out.
        test::deliverMessages();
        deliverChanges();
        test::deliverMessages();
    }

    juce::Component& controls() { return test::find<ControlsView>(page, "Controls"); }

    /// Empty for a part that belongs to no section, such as the scroll bar of the waves.
    static juce::String sectionOf(const juce::Component& part)
    {
        if (const auto* tile = dynamic_cast<const ControlTile*>(&part))
            return toText(tile->control().group);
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

    /// Of all that a section has, on the panel.
    juce::Rectangle<int> placeOf(const juce::String& section)
    {
        juce::Rectangle<int> place;
        for (const auto* part : controls().getChildren()) {
            const bool isWaveList = section == "Wave" && dynamic_cast<const juce::Viewport*>(part) != nullptr;
            if (part->isVisible() && (isWaveList || sectionOf(*part) == section))
                place = place.getUnion(part->getBounds());
        }
        return place;
    }

    /// Whatever somebody can press or turn in the sections.
    static std::vector<const juce::Component*> buttonsAndControlsIn(const juce::Component& parent)
    {
        std::vector<const juce::Component*> found;
        for (const auto* part : parent.getChildren()) {
            if (!part->isVisible())
                continue;
            const bool isButton = dynamic_cast<const juce::Button*>(part) != nullptr && sectionOf(*part).isNotEmpty();
            if (isButton || dynamic_cast<const ControlTile*>(part) != nullptr)
                found.push_back(part);
            else
                std::ranges::copy(buttonsAndControlsIn(*part), std::back_inserter(found));
        }
        return found;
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
            const auto onPage = rig.page.getLocalArea(&rig.controls(), place);
            CHECK(onPage.getX() > left);
            left = onPage.getRight();
        }
        CHECK(left < size.x);

        auto withoutDisplay = fromLeft; // It takes the keyboard only while somebody draws a wave.
        withoutDisplay.removeString("Display");
        CHECK(rig.sectionsOf(juce::KeyboardFocusTraverser{}.getAllComponents(&rig.controls())) == withoutDisplay);
        CHECK(rig.sectionsOf(juce::FocusTraverser{}.getAllComponents(&rig.controls())) == fromLeft);
    }
}

TEST_CASE("every button and control of the panel is equally wide, and the display takes what is left")
{
    using namespace synthpage;
    PanelOnPage rig{{1280, 800}};
    constexpr int widthOfTwo = 2 * buttonWidth + gapInBlock;
    const auto parts = PanelOnPage::buttonsAndControlsIn(rig.controls());
    CHECK(parts.size() > 40);
    for (const auto* part : parts) {
        const auto title = part->getTitle();
        CAPTURE(title);
        const bool spansTwo = title == "Sound Width" || title == "LFO Amount" || title == "Arpeggiator Speed";
        CHECK(part->getWidth() == (spansTwo ? widthOfTwo : buttonWidth));
    }

    CHECK(rig.placeOf(fromLeft[0]).getX() == 0);
    for (int section = 1; section < fromLeft.size(); ++section) {
        CAPTURE(fromLeft[section]);
        const auto before = rig.placeOf(fromLeft[section - 1]);
        CHECK(rig.placeOf(fromLeft[section]).getX() == before.getRight() + gapBetweenBlocks);
    }
    CHECK(rig.placeOf("LFO").getRight() == rig.controls().getWidth());
    CHECK(rig.placeOf("Display").getWidth() > 3 * buttonWidth);
}

TEST_CASE("every name and every value is whole in a control of that width, with the letters of this system")
{
    constexpr float narrowestLetters = 0.7f; // JUCE makes them no narrower. After that, it cuts the text.
    const auto checkFits = [&](const juce::Font& font, const juce::String& text, int besideText) {
        CAPTURE(text);
        CHECK(narrowestLetters * juce::GlyphArrangement::getStringWidth(font, text)
              <= static_cast<float>(synthpage::buttonWidth - 2 * besideText));
    };
    for (const auto& info : controlTable()) {
        if (info.hidden)
            continue;
        if (info.choicesInView) {
            for (const auto& choice : info.choices)
                checkFits(look::font::label(), toText(choice.name), 3);
            continue;
        }
        checkFits(look::font::label(), toText(info.name), 4);
        std::set<juce::String> values;
        for (int place = 0; place <= 1000; ++place)
            values.insert(valueText(info, valueAt(info, place / 1000.0)));
        for (const auto& value : values)
            checkFits(look::font::body(), value, 4);
    }
}
