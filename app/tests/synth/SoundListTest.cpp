#include "../HiddenWindow.h"
#include "SynthRig.h"
#include "files/SharedSettings.h"
#include "synth/ToText.h"
#include "synth/instruments/Factory.h"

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
    std::vector<juce::Button*> folders() { return buttonsIn(*viewsIn(*page).at(0)); }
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

const auto everyFolder = {"This song", "Defaults", "Custom 1"};
} // namespace

TEST_CASE("the titles for a screen reader follow the headings of the sound lists")
{
    ListRig rig{1};
    rig.openList();
    rig.openFolder("Custom 1");
    const auto lists = viewsIn(*rig.page);
    REQUIRE(lists.size() == 2);
    CHECK(lists[0]->getParentComponent()->getTitle() == "FOLDERS");
    CHECK(lists[1]->getParentComponent()->getTitle() == "Custom 1, 1 SOUND");
    rig.openFolder("Defaults");
    CHECK(lists[1]->getParentComponent()->getTitle().startsWith("DEFAULTS, "));
}

TEST_CASE("the list has This song first, then Defaults, Custom 1 and the other folders by their names")
{
    ListRig rig{0};
    rig.openList();
    CHECK(ListRig::namesOn(rig.folders()) == "This song, Defaults, Custom 1"); // Also before there is any own sound.
    CHECK(ListRig::namesOn(rig.sounds()).startsWith(toText(builtInPresets().front().sound.name)));

    for (const auto* folder : {"Set 10", "bass", "Set 2", ""})
        saveOwnSounds(rig.own, 1, folder);
    rig.own.changes.sendChangeMessage();
    rig.settle();
    CHECK(ListRig::namesOn(rig.folders()) == "This song, Defaults, Custom 1, bass, Set 2, Set 10");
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
    CHECK(rig.instrument.preset()->folder.name == "Bass");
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

TEST_CASE("This song, Defaults and four own folders are in view, and so is every built-in sound")
{
    ListRig rig{0};
    for (const auto* folder : {"Bass", "Drums", "Leads"})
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
        std::ranges::copy(rig.folders(), std::back_inserter(buttons));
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
        rig.instrument.load(rig.own.all()[45].sound, rig.own.all()[45].number);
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
        CHECK(rig.instrument.preset()->isOwn());
    }
    CHECK(rig.isInView(rig.sound().name));
}

TEST_CASE("New folder is always in view, except while the question before Delete needs the room")
{
    ListRig rig{3};
    rig.openList();
    auto& newFolder = test::buttonNamed(*rig.page, "New folder");
    auto& list = *newFolder.getParentComponent();
    const auto checkRoom = [&] {
        CHECK(newFolder.isVisible());
        CHECK(newFolder.isEnabled());
        CHECK(newFolder.getHeight() >= look::size::touchTarget);
        CHECK(list.getLocalBounds().contains(newFolder.getBounds()));
        for (auto* other : list.getChildren()) {
            if (other != &newFolder && other->isVisible())
                CHECK_FALSE(other->getBounds().intersects(newFolder.getBounds()));
            auto* heading = dynamic_cast<juce::Label*>(other);
            if (heading == nullptr)
                continue;
            CAPTURE(heading->getText());
            const auto room = heading->getBorderSize().subtractedFrom(heading->getLocalBounds());
            const auto width = juce::GlyphArrangement::getStringWidthInt(heading->getFont(), heading->getText());
            CHECK(width <= room.getWidth());
            CHECK(heading->getFont().getHeight() <= static_cast<float>(room.getHeight()));
        }
    };
    checkRoom();
    rig.openFolder("Custom 1");
    test::press(*rig.page, toText(rig.own.all().front().sound.name));
    rig.settle();
    checkRoom();
    test::press(*rig.page, "Delete");
    CHECK_FALSE(newFolder.isVisible());
    test::letTimeGoBy(4500); // Until nobody has answered.
    checkRoom();
    rig.pressSaveAs();
    rig.settle();
    checkRoom();
}

TEST_CASE("Factory folders preview every sound and select it on release without altering a matching user preset")
{
    test::Rig rig;
    OwnPresetsInMemory own;
    const auto& first = factoryDefault(Family::kick);
    auto mine = ownSound(0);
    mine.name = first.name;
    REQUIRE(own.save({mine, "Kick"}).ok());
    PresetList presets{factoryFolders(), own, rig.app};
    OpenInstrument instrument{rig.app, controlTable(), presets};
    SynthPage page{rig.app, instrument, SynthPage::Shows::sounds};
    page.setSize(1248, 169);
    test::HiddenWindow window{page};
    test::deliverMessages();
    REQUIRE_FALSE(presets.problemWithFolderName("Lead"));
    const auto folders = ListRig::buttonsIn(*viewsIn(page).at(0));
    REQUIRE(ListRig::namesOn(folders)
            == "This song, Kick, Snare, Hat, Crash, Bass, Lead, Pad, Arp, Custom 1, Kick (yours)");
    auto time = juce::Time::currentTimeMillis();
    size_t index = 1;
    for (const auto family :
         {Family::kick, Family::snare, Family::hat, Family::crash, Family::bass, Family::lead, Family::pad, Family::arp}) {
        auto& folder = *folders.at(index++);
        REQUIRE(ListRig::isInView(&folder));
        folder.onClick();
        test::deliverMessages();
        const auto sounds = ListRig::buttonsIn(*viewsIn(page).at(1));
        REQUIRE(sounds.size() == factoryPresets(family).size());
        size_t sound = 0;
        for (const auto& preset : factoryPresets(family)) {
            CAPTURE(preset.sound.name);
            auto& button = *sounds.at(sound++);
            REQUIRE(button.getButtonText() == toText(preset.sound.name));
            ListRig::viewOf(button).setViewPosition(0, button.getY());
            const auto before = instrument.sound()->name;
            window.press(button, time += 1000);
            CHECK(rig.run(24000) > 0.0001f);
            CHECK(instrument.sound()->name == before);
            window.release(button, time + 500);
            test::deliverMessages();
            CHECK(instrument.sound()->name == preset.sound.name);
            REQUIRE(instrument.preset());
            CHECK(instrument.preset()->sound == &preset.sound);
            CHECK(folder.getToggleState());
        }
    }
    folders.back()->onClick();
    test::deliverMessages();
    ListRig::buttonsIn(*viewsIn(page).at(1)).at(0)->onClick();
    test::deliverMessages();
    REQUIRE(instrument.preset());
    CHECK(instrument.preset()->isOwn());
    REQUIRE(own.all().size() == 1);
    CHECK(own.all().front().folder == "Kick");
    CHECK(own.all().front().sound == mine);
}

TEST_CASE("Factory folders cannot receive writes destined for a matching user folder")
{
    ListRig rig{0};
    REQUIRE(rig.own.save({ownSound(0), "Kick"}).ok());
    const SoundFolder factory{SoundFolder::Kind::defaults, "Kick"};
    CHECK_FALSE(rig.instrument.saveAs("Mine 1", factory));
    CHECK_FALSE(rig.instrument.saveAs("Another", factory));
    REQUIRE(rig.own.all().size() == 1);
    CHECK(rig.own.all().front().sound.name == "Mine 1");
}

TEST_CASE("a factory folder and both user folders have distinct names even when one ends in (yours)")
{
    test::Rig rig;
    OwnPresetsInMemory own;
    REQUIRE(own.save({ownSound(0), "Kick"}).ok());
    REQUIRE(own.save({ownSound(1), "Kick (yours)"}).ok());
    PresetList presets{factoryFolders(), own, rig.app};
    OpenInstrument instrument{rig.app, controlTable(), presets};
    SynthPage page{rig.app, instrument, SynthPage::Shows::sounds};
    page.setSize(1248, 169);
    test::deliverMessages();
    const auto folders = ListRig::buttonsIn(*viewsIn(page).at(0));
    REQUIRE(folders.size() >= 2);
    CHECK(folders[folders.size() - 2]->getButtonText() == "Kick (yours 2)");
    CHECK(folders.back()->getButtonText() == "Kick (yours)");
}

TEST_CASE("Custom swaps only the two sounds, remembers the folder and puts new saves first")
{
    ListRig rig{0};
    for (auto name : {"alpha", "Bravo", "Charlie"})
        REQUIRE(rig.own.save({Instrument{.name = name, .controls = {}}}).ok());
    rig.openList();
    rig.openFolder("Custom 1");
    test::HiddenWindow window{*rig.page};
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
    auto time = juce::Time::currentTimeMillis();
    const auto swapEnds = [&] {
        auto& target = rig.buttonFor("Charlie");
        window.press(rig.buttonFor("alpha"), time += 1000);
        window.dragTo(target, target.getLocalBounds().toFloat().getCentre(), time += 30);
        window.release(target, time += 30);
        rig.settle();
    };
    const auto before = rig.sound();
    swapEnds();
    CHECK(rig.sound() == before);
    CHECK(ListRig::namesOn(rig.sounds()) == "Charlie, Bravo, alpha");
    rig.openFolder("A-Z");
    swapEnds();
    CHECK(ListRig::namesOn(rig.sounds()) == "alpha, Bravo, Charlie");
    REQUIRE(rig.own.save({Instrument{.name = "Zulu", .controls = {}}}).ok());
    rig.openFolder("Defaults");
    rig.openFolder("Custom 1");
    CHECK(ListRig::namesOn(rig.sounds()) == "alpha, Bravo, Charlie, Zulu");
    rig.openFolder("Custom");
    CHECK(ListRig::namesOn(rig.sounds()) == "Zulu, Charlie, Bravo, alpha");
    rig.buttonFor("Charlie").onClick();
    rig.settle();
    CHECK(rig.sound().name == "Charlie");
}

TEST_CASE("Custom swaps in a factory folder leave Sound ranked and the user folder independent")
{
    test::Rig rig;
    OwnPresetsInMemory own;
    const auto& kick = factoryPresets(Family::kick);
    REQUIRE(own.save({kick[0].sound, "Kick"}));
    REQUIRE(own.save({kick[1].sound, "Kick"}));
    PresetList presets{factoryFolders(), own, rig.app};
    OpenInstrument instrument{rig.app, controlTable(), presets};
    SynthPage page{rig.app, instrument, SynthPage::Shows::sounds};
    page.setSize(1248, 169);
    test::HiddenWindow window{page};
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
    const auto show = [&](const juce::String& name) {
        test::press(page, name);
        test::deliverMessages();
        return ListRig::buttonsIn(*viewsIn(page).at(1));
    };
    auto buttons = show("Factory folder Kick");
    REQUIRE(buttons.size() == kick.size());
    const auto first = toText(kick.front().sound.name);
    const auto third = toText(kick[2].sound.name);
    CHECK(buttons.front()->getButtonText() == first);
    const auto time = juce::Time::currentTimeMillis();
    window.press(*buttons.front(), time);
    window.dragTo(*buttons[2], buttons[2]->getLocalBounds().getCentre().toFloat(), time + 30);
    window.release(*buttons[2], time + 60);
    test::deliverMessages();
    CHECK(show("Custom").front()->getButtonText() == third);
    CHECK(show("Sound").front()->getButtonText() == first);
    CHECK(show("Custom").front()->getButtonText() == third);
    CHECK(show("Kick (yours)").size() == 2);
    CHECK(show("Factory folder Kick").front()->getButtonText() == third);
}

TEST_CASE("Custom swaps stay separate from Sound when a user changes a preset in place")
{
    ListRig rig{0};
    Instrument rough{.name = "Ash", .controls = {{"waveform", "tear"}, {"lfo_amount", 95.0}}};
    Instrument clean{.name = "Zinc", .controls = {{"waveform", "sine"}}};
    REQUIRE(rig.own.save({rough}));
    REQUIRE(rig.own.save({clean}));
    rig.openList();
    rig.openFolder("Custom 1");
    rig.openFolder("Sound");
    const auto waitFor = [&](const juce::String& names) {
        const auto until = juce::Time::getMillisecondCounterHiRes() + 5000;
        while (ListRig::namesOn(rig.sounds()) != names && juce::Time::getMillisecondCounterHiRes() < until) {
            juce::Thread::sleep(2);
            rig.settle();
        }
        CHECK(ListRig::namesOn(rig.sounds()) == names);
    };
    waitFor("Zinc, Ash");
    std::swap(clean.controls, rough.controls);
    REQUIRE(rig.own.replace(rig.presets.ownNumber({"Ash"}), {rough}));
    REQUIRE(rig.own.replace(rig.presets.ownNumber({"Zinc"}), {clean}));
    rig.own.changes.sendChangeMessage();
    waitFor("Ash, Zinc");
    rig.buttonFor("Ash").onClick();
    rig.settle();
    CHECK(rig.sound().controls == rough.controls);
}

TEST_CASE("A favorite star takes the press without playing, loading or carrying a sound")
{
    ListRig rig{4};
    rig.openList();
    rig.openFolder("Custom 1");
    test::HiddenWindow window{*rig.page};
    const auto before = rig.sound();
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
    auto time = juce::Time::currentTimeMillis();
    const auto names = ListRig::namesOn(rig.sounds());
    const auto name = rig.sounds().at(2)->getButtonText();
    const auto corner = [](const juce::Component& button) {
        return juce::Point<float>{static_cast<float>(button.getWidth() - 9), 9.0f};
    };
    auto& source = *rig.sounds().at(2);
    auto& target = *rig.sounds().front();
    const auto middle = target.getLocalBounds().toFloat().getCentre();
    window.pressAt(source, corner(source), time);
    CHECK(rig.run(24000) == 0.0f);
    window.dragTo(target, middle, time + 500);
    window.releaseAt(target, middle, time + 550);
    rig.settle();
    CHECK(ListRig::namesOn(rig.sounds()) == names);
    CHECK(rig.sound() == before);

    auto& button = *rig.sounds().at(2);
    window.clickAt(button, corner(button), time += 1000);
    rig.settle();
    CHECK(rig.run(24000) == 0.0f);
    CHECK(rig.sound() == before);
    REQUIRE(rig.sounds().front()->getButtonText() == name);
    auto& favorite = *rig.sounds().front();
    window.clickAt(favorite, corner(favorite), time + 1000);
    rig.settle();
    CHECK(ListRig::namesOn(rig.sounds()) == names);
    CHECK(rig.sound() == before);

    auto& destination = *rig.sounds().front();
    window.press(*rig.sounds().at(2), time += 2000);
    window.dragTo(destination, corner(destination), time + 50);
    window.releaseAt(destination, corner(destination), time + 100);
    rig.settle();
    CHECK(ListRig::namesOn(rig.sounds()) == names);
    CHECK(rig.sound() == before);
}

TEST_CASE("A factory favorite survives restart and leaves a same-named user sound alone")
{
    const juce::TemporaryFile settings;
    for (const bool restarted : {false, true}) {
        test::Rig rig{std::make_unique<SharedSettings>(settings.getFile())};
        OwnPresetsInMemory own;
        const auto& sound = factoryPresets(Family::kick).back().sound;
        REQUIRE(own.save({sound, "Kick"}).ok());
        PresetList presets{factoryFolders(), own, rig.app};
        OpenInstrument instrument{rig.app, controlTable(), presets};
        SynthPage page{rig.app, instrument, SynthPage::Shows::sounds};
        page.setSize(1248, 169);
        test::HiddenWindow window{page};
        test::click(page, "Factory folder Kick");
        test::deliverMessages();
        const auto title = "Favorite " + toText(sound.name);
        if (!restarted) {
            auto& star = test::find(page, title);
            const auto* button = star.findParentComponentOfClass<juce::TextButton>();
            REQUIRE(button);
            ListRig::viewOf(*button).setViewPosition(0, button->getY());
            window.click(star, juce::Time::currentTimeMillis());
            test::deliverMessages();
        }
        CHECK(test::find(page, title).getToggleState());
        CHECK(ListRig::buttonsIn(*viewsIn(page).at(1)).front()->getButtonText() == toText(sound.name));
        test::press(page, "Kick (yours)");
        test::deliverMessages();
        CHECK_FALSE(test::find(page, title).getToggleState());
    }
}

TEST_CASE("Custom swaps stay in each favorite group through A-Z, Sound and restart")
{
    const juce::TemporaryFile settings;
    for (const bool restarted : {false, true}) {
        test::Rig rig{std::make_unique<SharedSettings>(settings.getFile())};
        OwnPresetsInMemory own;
        const auto add = [&](const char* name, const char* wave) {
            REQUIRE(own.save({Instrument{.name = name, .controls = {{"waveform", wave}}}}).ok());
        };
        add("amber", "hiss");
        add("Brass", "sine");
        add("Cloud", "hiss");
        add("delta", "sine");
        add("echo", "saw");
        add("Zinc", "saw");
        PresetList presets{builtInPresets(), own, rig.app};
        OpenInstrument instrument{rig.app, controlTable(), presets};
        SynthPage page{rig.app, instrument, SynthPage::Shows::sounds};
        page.setSize(1248, 169);
        test::HiddenWindow window{page};
        const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
        auto time = juce::Time::currentTimeMillis();
        const auto press = [&](const juce::String& name) {
            test::press(page, name);
            test::deliverMessages();
        };
        const auto drag = [&](const char* from, const char* to) {
            auto& target = test::buttonNamed(page, to);
            window.press(test::buttonNamed(page, from), time += 1000);
            window.dragTo(target, target.getLocalBounds().toFloat().getCentre(), time += 30);
            window.release(target, time += 30);
            test::deliverMessages();
        };
        const auto names = [&] { return ListRig::namesOn(ListRig::buttonsIn(*viewsIn(page).at(1))); };
        press("Custom 1");
        if (!restarted) {
            press("Favorite echo");
            press("Favorite amber");
            press("Favorite delta");
            CHECK(names() == "echo, amber, delta, Brass, Cloud, Zinc");
            drag("echo", "delta");
            drag("Brass", "Zinc");
            drag("delta", "Zinc");
        }
        CHECK(names() == "delta, amber, echo, Zinc, Cloud, Brass");
        press("A-Z");
        CHECK(names() == "amber, delta, echo, Brass, Cloud, Zinc");
        press("Sound");
        const auto deadline = juce::Time::getMillisecondCounter() + 5000;
        const auto bySound = "delta, echo, amber, Brass, Zinc, Cloud";
        while (names() != bySound && juce::Time::getMillisecondCounter() < deadline) {
            juce::Thread::sleep(2);
            test::deliverMessages();
        }
        CHECK(names() == bySound);
        press("Custom");
        CHECK(names() == "delta, amber, echo, Zinc, Cloud, Brass");
    }
}

TEST_CASE("holding a Custom drag at the sound list edge reaches offscreen sounds")
{
    ListRig rig{60};
    rig.openList();
    rig.openFolder("Custom 1");
    test::HiddenWindow window{*rig.page};
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
    auto& view = *viewsIn(*rig.page).at(1);
    auto buttons = ListRig::buttonsIn(view);
    REQUIRE(buttons.size() == 60);
    REQUIRE_FALSE(view.getViewArea().contains(buttons.back()->getBounds()));
    const auto last = buttons.back()->getButtonText();
    const auto time = juce::Time::currentTimeMillis();
    window.press(*buttons.front(), time);
    window.dragTo(view, {40.0f, static_cast<float>(view.getHeight() - 1)}, time + 30);
    test::letTimeGoBy(3000);
    REQUIRE(view.getViewArea().contains(buttons.back()->getBounds()));
    window.dragTo(*buttons.back(), buttons.back()->getLocalBounds().getCentre().toFloat(), time + 3100);
    window.release(*buttons.back(), time + 3120);
    rig.settle();
    CHECK(ListRig::buttonsIn(view).front()->getButtonText() == last);
}
