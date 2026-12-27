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

void saveOwnSounds(OwnPresets& own, int count, const std::string& folder = {})
{
    for (int index = 0; index < count; ++index)
        REQUIRE(own.save({ownSound(index), folder}).ok());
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

    void openFolder(const juce::String& name)
    {
        test::press(*page, name);
        settle();
    }

    static std::vector<juce::Button*> buttonsIn(const juce::Viewport& view)
    {
        std::vector<juce::Button*> all;
        for (auto* child : view.getViewedComponent()->getChildren())
            if (auto* button = dynamic_cast<juce::Button*>(child))
                all.push_back(button);
        return all;
    }
    std::vector<juce::Button*> foldersAndNewFolder() { return buttonsIn(*viewsIn(*page).at(0)); }
    std::vector<juce::Button*> folders()
    {
        auto buttons = foldersAndNewFolder();
        REQUIRE(test::nameOf(*buttons.back()) == "New folder");
        buttons.pop_back();
        return buttons;
    }
    std::vector<juce::Button*> sounds() { return buttonsIn(*viewsIn(*page).at(1)); }

    static juce::String namesOn(const std::vector<juce::Button*>& buttons)
    {
        juce::StringArray names;
        for (const auto* button : buttons)
            names.add(button->getButtonText());
        return names.joinIntoString(", ");
    }
    juce::String chosenIn(std::vector<juce::Button*> buttons)
    {
        std::erase_if(buttons, [](const auto* button) { return !button->getToggleState(); });
        return namesOn(buttons);
    }

    juce::Button& buttonFor(const std::string& name)
    {
        const auto all = sounds();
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

    static bool isInView(const juce::Button* button)
    {
        return viewOf(*button).getViewArea().contains(button->getBounds());
    }
    bool isInView(const std::string& name) { return isInView(&buttonFor(name)); }
};

const auto everyFolder = {"Defaults", "Custom 1"};
} // namespace

TEST_CASE("the list has Defaults first, then Custom 1 and the other folders by their names")
{
    ListRig rig{0};
    rig.openList();
    CHECK(ListRig::namesOn(rig.folders()) == "Defaults, Custom 1"); // Also before there is any own sound.
    CHECK(ListRig::namesOn(rig.sounds()).startsWith(toText(builtInPresets().front().sound.name)));

    for (const auto* folder : {"Set 10", "bass", "Set 2", ""})
        saveOwnSounds(rig.own, 1, folder);
    rig.own.changes.sendChangeMessage();
    rig.settle();
    CHECK(ListRig::namesOn(rig.folders()) == "Defaults, Custom 1, bass, Set 2, Set 10");
}

TEST_CASE("a folder shows its own sounds and no others")
{
    ListRig rig{2};
    REQUIRE(rig.own.save({ownSound(0), "Bass"}).ok()); // The same name as in Custom 1.
    REQUIRE(rig.own.save({ownSound(5), "Bass"}).ok());
    rig.openList();
    CHECK(rig.chosenIn(rig.folders()) == "Defaults");
    CHECK(rig.sounds().size() == builtInPresets().size());
    rig.openFolder("Bass");
    CHECK(rig.chosenIn(rig.folders()) == "Bass");
    CHECK(ListRig::namesOn(rig.sounds()) == "Mine 1, Mine 6");
    CHECK(rig.chosenIn(rig.sounds()).isEmpty());

    test::press(*rig.page, "Mine 1");
    rig.settle();
    CHECK(rig.instrument.preset()->folder == "Bass");
    CHECK(rig.chosenIn(rig.sounds()) == "Mine 1");
    rig.openFolder("Custom 1");
    CHECK(rig.sounds().size() == 2);
    CHECK(rig.chosenIn(rig.sounds()).isEmpty()); // The one with this name here is another one.
    CHECK(rig.sound().name == "Mine 1"); // To look into a folder changes nothing in the song.
}

TEST_CASE("the list opens the folder of a sound that comes from somewhere else, and otherwise the folder stays")
{
    ListRig rig{3};
    rig.openList();
    rig.openFolder("Custom 1");
    rig.instrument.setDrum(!rig.instrument.isDrum());
    rig.settle();
    CHECK(rig.chosenIn(rig.folders()) == "Custom 1"); // Although the sound in use is from Defaults.
    test::press(rig.page->titleRow(), "Next sound");
    rig.settle();
    CHECK(rig.chosenIn(rig.folders()) == "Defaults");
    REQUIRE(rig.app.editor.undo());
    rig.instrument.load(rig.own.all()[1].sound, rig.own.all()[1].number);
    rig.settle();
    CHECK(rig.chosenIn(rig.folders()) == "Custom 1");
    CHECK(rig.chosenIn(rig.sounds()) == toText(rig.own.all()[1].sound.name));
}

TEST_CASE("Defaults and five own folders are in view, and so is every built-in sound")
{
    ListRig rig{0};
    for (const auto* folder : {"Bass", "Drums", "Leads", "Pads"})
        saveOwnSounds(rig.own, 50, folder);
    rig.openList();
    CHECK(rig.folders().size() == 6);
    for (const auto* button : rig.folders())
        CHECK(ListRig::isInView(button));
    for (const auto* button : rig.sounds())
        CHECK(ListRig::isInView(button));
    CHECK(rig.sounds().size() == builtInPresets().size());
}

TEST_CASE("the list of sounds never goes off to the side, however many own sounds there are")
{
    for (const int ownCount : {0, 3, 12, 60}) {
        CAPTURE(ownCount);
        ListRig rig{ownCount};
        rig.openList();
        for (const auto* folder : everyFolder) {
            rig.openFolder(folder);
            for (auto* view : viewsIn(*rig.page)) {
                CHECK_FALSE(view->getHorizontalScrollBar().isVisible());
                CHECK(view->getViewedComponent()->getWidth() <= view->getMaximumVisibleWidth());
                CHECK(view->getVerticalScrollBar().isVisible() ==
                      (view->getViewedComponent()->getHeight() > view->getHeight()));
            }
        }
    }
}

TEST_CASE("every sound has a button that a finger can hit, however many own sounds there are")
{
    for (const int ownCount : {0, 3, 12, 60}) {
        CAPTURE(ownCount);
        ListRig rig{ownCount};
        rig.openList();
        rig.openFolder("Custom 1");
        auto buttons = rig.sounds();
        CHECK(buttons.size() == static_cast<size_t>(ownCount));
        std::ranges::copy(rig.foldersAndNewFolder(), std::back_inserter(buttons));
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

TEST_CASE("an own sound at the end of a long list can be scrolled to and chosen")
{
    ListRig rig{60};
    rig.openList();
    rig.openFolder("Custom 1");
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

// Draws the page with the list when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_synth_tests -tc="pictures of the list*"
TEST_CASE("pictures of the list with own folders")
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
        const auto save = [&](const juce::String& what) {
            test::deliverMessages();
            const auto name = "sounds-" + what + "-" + juce::String(size.x) + ".png";
            CHECK(savePicture(view, juce::File{folder}.getChildFile(name)).wasOk());
        };
        const auto press = [&](const juce::String& name) {
            test::press(view, name);
            test::deliverMessages();
        };
        const auto type = [&](const char* field, const juce::String& text) {
            test::find<juce::TextEditor>(view, field).setText(text);
            test::deliverMessages();
        };
        press("Edit");
        test::find<SynthPage>(view, "Edit instrument").show(SynthPage::Shows::sounds);
        save("first");
        for (const auto* name : {"Leads", "Pads", "Bass", "Drums"}) {
            press("New folder");
            type("Name of the folder", name);
            if (juce::String{"Drums"} == name)
                save("new-folder");
            press("Create");
        }
        save("empty-folder");
        for (int index = 0; index < 40; ++index) {
            press("Save as");
            type("Name of the sound", toText(ownName(index)));
            press("Save");
        }
        press("Defaults");
        save("defaults");
        press("Drums");
        save("own-folder");
        press("Save as");
        press("Bass");
        save("saving");
    }
}
