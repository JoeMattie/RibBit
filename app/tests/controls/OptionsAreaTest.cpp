#include "../HiddenWindow.h"
#include "Checks.h"

#include "files/QuestionBox.h"
#include "options/OptionsArea.h"
#include "shell/OtherPrograms.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct OptionsRig : Rig {
    OptionsArea area{app};
};

const juce::String manual = "https://github.com/JoeMattie/RibBit/blob/main/docs/manual.md";

/// Stands in for the browser and the network, so that nothing opens here.
struct HelpRig : OptionsRig {
    bool hasBrowser = true;
    bool hasNetwork = true;
    juce::StringArray opened;

    const juce::ScopedValueSetter<std::function<bool(const juce::URL&)>> browser{
        OtherPrograms::openPage, [this](const juce::URL& page) {
            opened.add(page.toString(true));
            return hasBrowser;
        }};
    const juce::ScopedValueSetter<std::function<bool()>> network{OtherPrograms::isInNetwork,
                                                                 [this] { return hasNetwork; }};
};

} // namespace

TEST_CASE("each square turns its own toggle on and off")
{
    OptionsRig rig;
    for (const ToggleInfo& info : toggleTable()) {
        INFO(info.label);
        for (const bool expected : {!info.onAtFirst, info.onAtFirst}) {
            click(rig.area, info.label);
            CHECK(rig.app.toggles.isOn(info.toggle) == expected);
            CHECK(find(rig.area, info.label).getToggleState() == expected);
        }
    }
}

TEST_CASE("the playhead square steps through the three styles")
{
    OptionsRig rig;
    const std::pair<const char*, PlayheadStyle> steps[] = {
        {"Playhead: line", PlayheadStyle::box},
        {"Playhead: box", PlayheadStyle::dash},
        {"Playhead: dash above", PlayheadStyle::line},
    };
    for (const auto& [shownNow, next] : steps) {
        click(rig.area, shownNow);
        CHECK(rig.app.toggles.playheadStyle() == next);
    }
}

TEST_CASE("the options are named, explained, large enough to tap and do not overlap")
{
    OptionsRig rig;
    checkButtons(rig.area);
}

TEST_CASE("the last row of the options opens Sound settings and About")
{
    struct Panels final : PanelHost {
        void openPanel(const juce::String& title, std::unique_ptr<juce::Component>) override { opened.add(title); }
        void closePanel() override {}
        juce::StringArray opened;
    } panels;
    Rig rig;
    auto context = rig.model.contextWith(panels);
    OptionsArea area{context};
    for (const juce::String title : {"Sound settings", "About"}) {
        click(area, title);
        CHECK(panels.opened.strings.getLast() == title);
        CHECK(find(area, title).getY() > find(area, "Playhead: line").getBottom());
    }
}

TEST_CASE("Help is beside About and opens exactly the manual")
{
    HelpRig rig;
    CHECK(find(rig.area, "Help").getY() == find(rig.area, "About").getY());
    click(rig.area, "Help");
    CHECK(rig.opened == juce::StringArray{manual});
    CHECK(rig.app.desk.question() == nullptr);
}

TEST_CASE("without a browser or a network, Help says so, and the address can be selected")
{
    HelpRig rig;
    juce::String title;
    SUBCASE("no browser")
    {
        rig.hasBrowser = false;
        title = "The manual could not be opened in a browser.";
    }
    SUBCASE("no network")
    {
        rig.hasNetwork = false;
        title = "The manual needs a connection to the internet.";
    }
    click(rig.area, "Help");
    CHECK(rig.opened.size() == (rig.hasNetwork ? 1 : 0));
    const Question* question = rig.app.desk.question();
    REQUIRE(question);
    CHECK(question->title == title);
    CHECK(question->answers.size() == 1);

    QuestionBox box{*question};
    box.setSize(960, 600);
    HiddenWindow window{box};
    juce::TextEditor* address = nullptr;
    for (auto* child : box.getChildren())
        if (auto* editor = dynamic_cast<juce::TextEditor*>(child))
            address = editor;
    REQUIRE(address);
    window.click(*address, 1000);
    window.getPeer()->handleKeyPress(juce::KeyPress{'a', juce::ModifierKeys::commandModifier, 0});
    CHECK(address->getHighlightedText() == manual);
}

TEST_CASE("a computer is in a network when one of its addresses counts outside it")
{
    const auto isIn = [](std::initializer_list<const char*> own) {
        juce::Array<juce::IPAddress> addresses;
        for (const char* each : own)
            addresses.add(juce::IPAddress{each});
        return canLeadOutside(addresses);
    };
    CHECK_FALSE(isIn({}));
    CHECK_FALSE(isIn({"127.0.0.1", "169.254.12.7", "::1", "fe80::1"}));
    CHECK_FALSE(isIn({"224.0.0.251", "239.255.255.250", "ff02::fb"})); // For groups. Windows always has some.
    CHECK(isIn({"127.0.0.1", "192.168.1.20"}));
    CHECK(isIn({"::1", "2001:db8::7"}));
}
