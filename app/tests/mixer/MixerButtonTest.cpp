#include "../Contrast.h"
#include "../Messages.h"
#include "../controls/Rig.h"
#include "../HiddenWindow.h"
#include "mixer/MixerButton.h"
#include "mixer/MixerPanel.h"
#include "shell/LargePanel.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
template <typename Kind>
void collect(juce::Component& parent, std::vector<Kind*>& found)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child))
            found.push_back(match);
        collect(*child, found);
    }
}

template <typename Kind>
std::vector<Kind*> all(juce::Component& parent)
{
    std::vector<Kind*> found;
    collect(parent, found);
    return found;
}

// The whole page in a window that JUCE takes for a real one.
struct PageRig : Rig {
    PageRig() { deliverMessages(); }

    MixerButton& mixer()
    {
        const auto found = all<MixerButton>(page);
        REQUIRE(found.size() == 1);
        return *found.front();
    }
    bool isMixerOpen() { return !all<MixerPanel>(page).empty(); }

    void press(juce::Button& button)
    {
        window.clickAt(button, button.getLocalBounds().toFloat().getCentre(), time += 100);
        deliverMessages();
        deliverChanges();
    }
    // Also when something covers it.
    void pressText(const juce::String& text)
    {
        const auto buttons = all<juce::Button>(page);
        const auto button = std::ranges::find(buttons, text, [](auto* each) { return each->getButtonText(); });
        REQUIRE_MESSAGE(button != buttons.end(), "No button says ", text);
        (*button)->onClick();
        deliverMessages();
    }

    juce::Rectangle<int> onPage(juce::Component& part) { return page.getLocalArea(&part, part.getLocalBounds()); }

    PageView page{model};
    HiddenWindow window{page};
    juce::int64 time = juce::Time::currentTimeMillis();
};

struct AppLook {
    AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(&look); }
    ~AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }
    look::AppLookAndFeel look;
};

// Four units for each one of the page, so that thin lines have pixels of their pure colour.
constexpr int sharp = 4;

juce::Image pictureOf(juce::Component& button)
{
    return button.createComponentSnapshot(button.getLocalBounds(), true, static_cast<float>(sharp));
}

// The colours of this part of a picture from left to right, each one once for every time that it comes.
std::vector<juce::Colour> coloursAlong(const juce::Image& image, int y, std::initializer_list<juce::Colour> wanted)
{
    std::vector<juce::Colour> found;
    juce::Colour last;
    for (int x = 0; x < image.getWidth(); ++x) {
        const auto colour = image.getPixelAt(x, y);
        if (colour != last && std::ranges::find(wanted, colour) != wanted.end())
            found.push_back(colour);
        last = colour;
    }
    return found;
}

bool has(const juce::Image& image, juce::Rectangle<int> part, juce::Colour colour)
{
    for (int y = part.getY(); y < part.getBottom(); ++y)
        for (int x = part.getX(); x < part.getRight(); ++x)
            if (image.getPixelAt(x, y) == colour)
                return true;
    return false;
}
} // namespace

TEST_CASE("the Mixer button opens the mixer, is lit while it is open, and closes it again")
{
    PageRig rig;
    CHECK_FALSE(rig.mixer().getToggleState());
    for (int time = 0; time < 2; ++time) {
        rig.press(rig.mixer());
        CHECK(rig.isMixerOpen());
        CHECK(rig.mixer().getToggleState());
        rig.press(rig.mixer());
        CHECK_FALSE(rig.isMixerOpen());
        CHECK_FALSE(rig.mixer().getToggleState());
    }
}

// It switches the light first and only then says that the button was pressed.
TEST_CASE("a screen reader opens and closes the mixer with the Mixer button too")
{
    PageRig rig;
    juce::Component& button = rig.mixer();
    for (const bool shouldBeOpen : {true, false, true}) {
        REQUIRE(button.createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::toggle));
        deliverMessages();
        CHECK(rig.isMixerOpen() == shouldBeOpen);
        CHECK(rig.mixer().getToggleState() == shouldBeOpen);
    }
}

TEST_CASE("the Mixer button goes dark whatever closes the mixer")
{
    PageRig rig;
    const auto closesWith = [&](const char* what, const std::function<void()>& close) {
        INFO(what);
        rig.press(rig.mixer());
        REQUIRE(rig.isMixerOpen());
        REQUIRE(rig.mixer().getToggleState());
        close();
        CHECK_FALSE(rig.isMixerOpen());
        CHECK_FALSE(rig.mixer().getToggleState());
    };
    closesWith("Escape", [&] {
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey});
        deliverMessages();
    });
    closesWith("Settings", [&] {
        rig.pressText("Options");
        rig.pressText("Settings");
    });
    CHECK(all<LargePanel>(rig.page).size() == 1);
}

TEST_CASE("the Mixer button can go away before the mixer does")
{
    struct Keeper final : PanelHost {
        void openPanel(const juce::String&, std::unique_ptr<juce::Component> content) override
        {
            kept = std::move(content);
        }
        void closePanel() override { kept.reset(); }
        std::unique_ptr<juce::Component> kept;
    } keeper;
    Rig rig;
    auto context = rig.model.contextWith(keeper);
    {
        MixerButton button{context};
        button.onClick();
        CHECK(button.getToggleState());
    }
    REQUIRE(keeper.kept != nullptr);
    keeper.closePanel();
}

TEST_CASE("the six view buttons stay in reach beside the context bar and instrument strip")
{
    PageRig rig;
    auto& button = rig.mixer();
    const auto areas = layout::areaBounds();
    for (const auto* name : {"Automation", "RACK", "Mixer", "Piano", "Instrument Edit", "FX Shelf"}) {
        auto& part = find(rig.page, name);
        const auto bounds = rig.onPage(part);
        CHECK((areas.gridViews.contains(bounds) || areas.footerViews.contains(bounds)));
        CHECK(part.getWidth() >= look::size::touchTarget);
        CHECK(part.getHeight() >= look::size::touchTarget);
    }
    CHECK(rig.onPage(find(rig.page, "Automation")).getRight() < rig.onPage(button).getX());
    CHECK(rig.onPage(button).getBottom() < rig.onPage(find(rig.page, "FX Shelf")).getY());
    CHECK(rig.onPage(find(rig.page, "Instrument Edit")).getRight() < rig.onPage(find(rig.page, "FX Shelf")).getX());

    rig.press(button);
    for (const juce::Point size : {juce::Point{960, 600}, {1000, 700}, {1280, 800}, {1920, 1200}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        CHECK(rig.page.getLocalBounds().contains(rig.onPage(button)));
        const auto inside = rig.onPage(button).reduced(2);
        for (const auto point : {inside.getTopLeft(), inside.getTopRight(), inside.getCentre(), inside.getBottomLeft(),
                                 inside.getBottomRight()})
            CHECK(rig.page.getComponentAt(point) == &button);
    }
}

TEST_CASE("only one button says Mixer")
{
    PageRig rig;
    const auto buttons = all<juce::Button>(rig.page);
    CHECK(std::ranges::count(buttons, juce::String("Mixer"), [](auto* button) { return button->getButtonText(); }) ==
          1);
}

TEST_CASE("the Mixer button has a green edge, a white word and faders in green, pink, green and near white")
{
    AppLook look;
    Rig rig;
    MixerButton button{rig.app};
    button.setSize(93, 92);
    using namespace look::colour;
    const auto faders = {ribbitGreen, mixerPink, mixerWhite};
    constexpr int underTheKnobs = 55 * sharp, onTheEdge = 1 * sharp;
    const auto faderPart = button.getLocalBounds().withTrimmedBottom(30).reduced(6) * sharp;
    const auto wordPart = button.getLocalBounds().removeFromBottom(28).reduced(6) * sharp;

    const auto atRest = pictureOf(button);
    // The edge is green too, at both ends.
    CHECK(coloursAlong(atRest, underTheKnobs, faders) ==
          std::vector{ribbitGreen, ribbitGreen, mixerPink, ribbitGreen, mixerWhite, ribbitGreen});
    CHECK(atRest.getPixelAt(atRest.getWidth() / 2, onTheEdge) == ribbitGreen);
    CHECK(has(atRest, wordPart, juce::Colours::white));
    CHECK(contrast(control, juce::Colours::white) >= 7);

    button.setOn(true);
    const auto lit = pictureOf(button);
    CHECK(lit.getPixelAt(8 * sharp, underTheKnobs) == active);
    CHECK(coloursAlong(lit, underTheKnobs, {textOnActive}).size() == 4);
    CHECK(has(lit, wordPart, textOnActive));
    for (const auto colour : {mixerPink, mixerWhite})
        CHECK_FALSE(has(lit, faderPart, colour));
}

TEST_CASE("every full group opens its last four pedals on the shelf at both page sizes")
{
    PageRig rig;
    Song song = rig.app.editor.song();
    for (auto& group : song.trackGroups) {
        REQUIRE(group.effects.size() == 8);
        group.effects.fill(Delay{});
    }
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.deliverChanges();
    rig.press(rig.mixer());
    rig.press(find(rig.page, "RACK"));
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        for (const auto rack : {Rack::group1, Rack::group2, Rack::group3, Rack::group4})
            for (int index = 4; index < 8; ++index) {
                const auto name = mixer::nameOfPlace(firstPlaceOf(rack) + index);
                CAPTURE(name);
                auto& button = find(rig.page, "Show " + name + " Lily Echo (Delay)");
                REQUIRE(rig.page.getComponentAt(rig.onPage(button).getCentre()) == &button);
                rig.press(button);
                letTimeGoBy(1000);
                auto& card = find<mixer::EffectCard>(rig.page, name);
                auto* shelf = card.findParentComponentOfClass<mixer::EffectShelf>();
                REQUIRE(shelf != nullptr);
                CHECK(card.isShowing());
                CHECK(shelf->isWhole(card));
            }
    }
}
