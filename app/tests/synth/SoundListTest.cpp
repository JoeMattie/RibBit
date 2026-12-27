#include "SynthRig.h"
#include "shell/Picture.h"
#include "synth/ToText.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
// Every third name is as long as a name can be.
std::string ownName(int index)
{
    const auto number = std::to_string(index + 1);
    if (index % 3 != 1)
        return "Mine " + number;
    return (number + " slow and very wide sounds for the end of a song").substr(0, PresetList::longestName);
}

Instrument ownSound(int index)
{
    auto sound = builtInPresets()[static_cast<size_t>(index) % builtInPresets().size()].sound;
    sound.name = ownName(index);
    return sound;
}

void saveOwnSounds(OwnPresets& own, int count)
{
    for (int index = 0; index < count; ++index)
        REQUIRE(own.save({ownSound(index)}).ok());
}

std::vector<juce::Viewport*> viewsIn(juce::Component& page)
{
    std::vector<juce::Viewport*> all;
    for (auto* child : page.getChildren()) {
        if (!child->isVisible())
            continue; // The list of the waves stays behind the list of the sounds.
        if (auto* view = dynamic_cast<juce::Viewport*>(child))
            all.push_back(view);
        else
            std::ranges::copy(viewsIn(*child), std::back_inserter(all));
    }
    return all;
}

void scrollToTheEnd(juce::Component& page)
{
    for (auto* view : viewsIn(page))
        view->setViewPosition(view->getViewedComponent()->getLocalBounds().getBottomRight());
}

struct ListRig : SynthRig {
    explicit ListRig(int ownCount) : SynthRig(controlTable(), builtInPresets()) { saveOwnSounds(own, ownCount); }

    void openList()
    {
        openPage(SynthPage::Shows::sounds);
        settle();
    }

    std::vector<juce::Button*> buttons()
    {
        std::vector<juce::Button*> all;
        for (auto* view : viewsIn(*page))
            for (auto* child : view->getViewedComponent()->getChildren())
                if (auto* button = dynamic_cast<juce::Button*>(child))
                    all.push_back(button);
        return all;
    }

    juce::Button& buttonFor(const std::string& name)
    {
        const auto all = buttons();
        const auto found = std::ranges::find(all, toText(name), &juce::Button::getButtonText);
        REQUIRE(found != all.end());
        return **found;
    }

    static juce::Viewport& viewOf(const juce::Button& button)
    {
        auto* view = button.findParentComponentOfClass<juce::Viewport>();
        REQUIRE(view != nullptr);
        return *view;
    }

    bool isInView(const std::string& name)
    {
        const auto& button = buttonFor(name);
        return viewOf(button).getViewArea().contains(button.getBounds());
    }
};
} // namespace

TEST_CASE("the list of sounds never goes off to the side, however many own sounds there are")
{
    for (const int ownCount : {0, 3, 12, 60}) {
        CAPTURE(ownCount);
        ListRig rig{ownCount};
        rig.openList();
        for (auto* view : viewsIn(*rig.page)) {
            CHECK_FALSE(view->getHorizontalScrollBar().isVisible());
            CHECK(view->getViewedComponent()->getWidth() <= view->getMaximumVisibleWidth());
            CHECK(view->getVerticalScrollBar().isVisible() ==
                  (view->getViewedComponent()->getHeight() > view->getHeight()));
        }
    }
}

TEST_CASE("every sound has a button that a finger can hit, however many own sounds there are")
{
    for (const int ownCount : {0, 3, 12, 60}) {
        CAPTURE(ownCount);
        ListRig rig{ownCount};
        rig.openList();
        const auto buttons = rig.buttons();
        CHECK(buttons.size() == builtInPresets().size() + static_cast<size_t>(ownCount));
        for (size_t index = 0; index < buttons.size(); ++index) {
            auto& button = *buttons[index];
            CAPTURE(button.getButtonText().toStdString());
            CHECK(button.getParentComponent()->getLocalBounds().contains(button.getBounds()));
            CHECK(button.getTooltip().isNotEmpty());
            CHECK(button.getWidth() >= look::size::touchTarget);
            CHECK(button.getHeight() >= look::size::touchTarget);
            for (size_t other = 0; other < index; ++other)
                if (buttons[other]->getParentComponent() == button.getParentComponent())
                    CHECK_FALSE(button.getBounds().intersects(buttons[other]->getBounds()));
        }
    }
}

TEST_CASE("the first own sounds are in view beside the built-in ones")
{
    ListRig rig{60};
    rig.openList();
    CHECK(rig.isInView(builtInPresets().front().sound.name));
    for (int index = 0; index < 3; ++index)
        CHECK(rig.isInView(rig.own.all()[static_cast<size_t>(index)].sound.name));
}

TEST_CASE("an own sound at the end of a long list can be scrolled to and chosen")
{
    ListRig rig{60};
    rig.openList();
    const auto name = rig.own.all().back().sound.name;
    CHECK_FALSE(rig.isInView(name));
    scrollToTheEnd(*rig.page);
    CHECK(rig.isInView(name));

    const auto before = ListRig::viewOf(rig.buttonFor(name)).getViewPosition();
    test::press(*rig.page, toText(name));
    rig.settle();
    CHECK(rig.sound().name == name);
    CHECK(ListRig::viewOf(rig.buttonFor(name)).getViewPosition() == before);
}

TEST_CASE("the list shows the sound that is in use")
{
    ListRig rig{60};
    SUBCASE("when it opens")
    {
        rig.instrument.load(rig.own.all()[45].sound);
        rig.settle();
        rig.openList();
    }
    SUBCASE("when the arrows get to one that is further down")
    {
        rig.instrument.load(builtInPresets().back().sound);
        rig.settle();
        rig.openList();
        for (int step = 0; step < 30; ++step) {
            test::press(rig.page->titleRow(), "Next sound");
            rig.settle();
        }
        CHECK(rig.instrument.preset()->isOwn);
    }
    CHECK(rig.isInView(rig.sound().name));
}

// Draws the page with the list and 0, 3, 12 and 60 own sounds when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_synth_tests -tc="pictures of the list*"
TEST_CASE("pictures of the list with few and many own sounds")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;

    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        AppModel model{std::make_unique<juce::PropertySet>()};
        PageView view{model};
        view.setSize(size.x, size.y);
        test::press(view, "Edit");
        auto& page = test::find<SynthPage>(view, "Edit instrument");
        int saved = 0;
        for (const int ownCount : {0, 3, 12, 60}) {
            for (; saved < ownCount; ++saved) {
                test::press(view, "Save as");
                test::find<juce::TextEditor>(view, "Name of the sound").setText(toText(ownName(saved)));
                test::deliverMessages();
                test::press(view, "Save");
                test::deliverMessages();
            }
            page.show(SynthPage::Shows::sounds);
            test::deliverMessages();
            const auto save = [&](const juce::String& where) {
                const auto name = "own-" + juce::String(ownCount) + where + "-" + juce::String(size.x) + ".png";
                CHECK(savePicture(view, juce::File{folder}.getChildFile(name)).wasOk());
            };
            for (auto* shelf : viewsIn(page))
                shelf->setViewPosition(0, 0);
            save("");
            scrollToTheEnd(page);
            if (ownCount > 0)
                save("-end");
            page.show(SynthPage::Shows::controls);
        }
    }
}
