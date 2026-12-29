// The section of the settings with the skins.

#include "../OtherSkin.h"
#include "QuickPage.h"
#include "files/OwnSkins.h"
#include "look/Skins.h"
#include "options/SkinSettings.h"
#include "shell/Picture.h"
#include "synth/instruments/Presets.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::partOf;

namespace {
struct SkinRig : test::QuickPage {
    SkinRig()
    {
        for (const auto* text : {"Options", "Settings", "Skins"}) {
            button(text).onClick();
            settle();
        }
        REQUIRE(partOf<SkinSettings>(page) != nullptr);
    }

    juce::Button& card(const juce::String& name) { return test::find(page, name); }
    void clickCard(const juce::String& name) { click(placeOf(card(name))); }
    juce::StringArray chosen()
    {
        juce::StringArray names;
        for (const auto& skin : look::readyMadeSkins())
            if (card(skin.name).getToggleState())
                names.add(skin.name);
        return names;
    }
    juce::Image picture() { return page.createComponentSnapshot(page.getLocalBounds()); }
    juce::ToggleButton& instrumentInNotes()
    {
        return dynamic_cast<juce::ToggleButton&>(button("Instrument colour in the notes"));
    }

    const test::SkinForATest usual{{}};
};
} // namespace

TEST_CASE("a click on a skin changes the whole app at once, and it is there again after the next start")
{
    SkinRig rig;
    CHECK(rig.chosen() == juce::StringArray{"RibBit"});
    // Each place lies on another area: behind them all, the arranger, the buttons on the left, the settings.
    const std::array places{juce::Point{2, 400}, juce::Point{970, 8}, juce::Point{12, 512}, juce::Point{1200, 780}};
    for (const auto* name : {"Daylight", "Candy", "RibBit"}) {
        CAPTURE(name);
        const auto before = rig.picture();
        rig.clickCard(name);
        CHECK(rig.chosen() == juce::StringArray{name});
        CHECK_FALSE(rig.card(name).hasKeyboardFocus(false)); // Its ring would hide the edge of the chosen one.
        const auto after = rig.picture();
        for (const auto place : places) {
            CAPTURE(place.x);
            CHECK(after.getPixelAt(place.x, place.y) != before.getPixelAt(place.x, place.y));
        }

        look::changeSkin(test::otherSkin()); // Whatever it was, the next start gets it from the settings.
        const AppModel restarted{std::make_unique<juce::PropertySet>(rig.app.settings)};
        restarted.useChosenSkin();
        CHECK(look::colour::page == look::chosenSkin(rig.app.settings).skin.page);
        CHECK(look::chosenSkin(rig.app.settings).name == name);
    }
}

TEST_CASE("the section shows the skin that the app has, also when somebody opens it again")
{
    SkinRig rig;
    rig.clickCard("Gunmetal");
    rig.button("Sound").onClick();
    rig.settle();
    REQUIRE(partOf<SkinSettings>(rig.page) == nullptr);
    rig.button("Skins").onClick();
    rig.settle();
    CHECK(rig.chosen() == juce::StringArray{"Gunmetal"});
}

TEST_CASE("a skin can be chosen with the keyboard and by a screen reader")
{
    SkinRig rig;
    rig.card("Lavender").grabKeyboardFocus();
    rig.type(juce::KeyPress{juce::KeyPress::returnKey});
    CHECK(rig.chosen() == juce::StringArray{"Lavender"});

    juce::Component& card = rig.card("Candy");
    const auto handler = card.createAccessibilityHandler();
    CHECK(handler->getRole() == juce::AccessibilityRole::radioButton);
    REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
    rig.settle();
    CHECK(rig.chosen() == juce::StringArray{"Candy"});
    CHECK(look::chosenSkin(rig.app.settings).name == "Candy");

    // A screen reader on a Mac asks for this first, and it can ask for the chosen one too.
    for (int time = 0; time < 2; ++time) {
        juce::Component& other = rig.card("Gunmetal");
        REQUIRE(other.createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::toggle));
        rig.settle();
        CHECK(rig.chosen() == juce::StringArray{"Gunmetal"});
        CHECK(look::chosenSkin(rig.app.settings).name == "Gunmetal");
    }
}

TEST_CASE("a skin is no change of the song, and the song goes on playing")
{
    SkinRig rig;
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.isPlaying());
    rig.clickCard("Daylight");
    CHECK(look::colour::page == look::chosenSkin(rig.app.settings).skin.page);
    CHECK(rig.app.workspace.isPlaying());
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("the switch below the cards puts the instrument colours into the notes at once, whatever skin is chosen")
{
    SkinRig rig;
    const auto areMixed = [] {
        return look::noteFill(Pitch{40}, juce::Colours::orange) != look::noteFill(Pitch{40}) ||
               look::noteFill(Pitch{50}, juce::Colours::orange) != look::noteFill(Pitch{50});
    };
    const auto pictureOf = [&](const char* name) {
        const auto image = rig.card(name).createComponentSnapshot(rig.card(name).getLocalBounds());
        std::vector<juce::uint32> pixels;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                pixels.push_back(image.getPixelAt(x, y).getARGB());
        return pixels;
    };
    const auto candy = pictureOf("Candy"), gunmetal = pictureOf("Gunmetal");
    CHECK_FALSE(rig.instrumentInNotes().getToggleState());
    CHECK_FALSE(areMixed());

    rig.click(rig.placeOf(rig.instrumentInNotes()));
    CHECK(rig.instrumentInNotes().getToggleState());
    CHECK(areMixed());
    CHECK((pictureOf("Candy") != candy));
    CHECK((pictureOf("Gunmetal") != gunmetal));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.app.editor.canUndo());

    rig.clickCard("Daylight");
    CHECK(rig.chosen() == juce::StringArray{"Daylight"});
    CHECK(areMixed());
    for (const auto* section : {"Sound", "Skins"}) {
        rig.button(section).onClick();
        rig.settle();
    }
    CHECK(rig.instrumentInNotes().getToggleState());
    look::changeSkin({});
    const AppModel restarted{std::make_unique<juce::PropertySet>(rig.app.settings)};
    restarted.useChosenSkin();
    CHECK(areMixed());

    rig.click(rig.placeOf(rig.instrumentInNotes()));
    CHECK_FALSE(areMixed());
    CHECK(rig.chosen() == juce::StringArray{"Daylight"});
    rig.clickCard("RibBit"); // The edge of each card has the colour of the skin that the app has.
    CHECK((pictureOf("Candy") == candy));
}

TEST_CASE("the switch works with the keyboard and with a screen reader")
{
    SkinRig rig;
    rig.instrumentInNotes().grabKeyboardFocus();
    rig.type(juce::KeyPress{juce::KeyPress::returnKey});
    CHECK(look::isInstrumentInNotes(rig.app.settings));
    juce::Component& button = rig.instrumentInNotes();
    const auto handler = button.createAccessibilityHandler();
    CHECK(handler->getRole() == juce::AccessibilityRole::toggleButton);
    CHECK(handler->getCurrentState().isChecked());
    REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::press));
    rig.settle();
    CHECK_FALSE(look::isInstrumentInNotes(rig.app.settings));
}

TEST_CASE("every card is large enough to tap and lies inside the section at both sizes")
{
    SkinRig rig;
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        rig.page.setSize(size.x, size.y);
        const auto* section = partOf<SkinSettings>(rig.page);
        for (const auto& skin : look::readyMadeSkins()) {
            CAPTURE(skin.name);
            const auto& card = rig.card(skin.name);
            CHECK(section->getLocalBounds().contains(section->getLocalArea(&card, card.getLocalBounds())));
            CHECK(std::min(card.getWidth(), card.getHeight()) >= look::size::touchTarget);
        }
    }
}

namespace {
// Notes of every pitch and of many instruments, stops, and automation notes behind them.
Song songToLookAt()
{
    auto song = songWithFourPatterns();
    song.name = "Night at the pond";
    while (song.instruments.size() < 24) {
        song.instruments.push_back(song.instruments.front());
        song.instruments.back().sound = Identity{};
    }
    for (int track = 0; track < trackCount; ++track) {
        for (int step = track % 3; step < stepCount; step += 2 + track % 4)
            slotIn(song, 0, {track, step}) = Note{.pitch = Pitch{Pitch::lowest + (track * 5 + step * 3) % 85},
                                                  .instrument = InstrumentNumber{1 + (track + step / 8) % 24}};
        slotIn(song, 0, {track, stepCount - 1}) = Stop{};
    }
    song.tracks[1].mute = song.tracks[6].mute = song.tracks[4].solo = true;
    return song;
}
} // namespace

namespace {
// A short tune with five instruments. The third one has its arpeggiator on.
Song songWithFiveInstruments()
{
    auto song = songWithFourPatterns();
    song.name = "Night at the pond";
    song.instruments.clear();
    for (const std::string name : {"Kick", "Round Bass", "Pluck", "Slow Choir", "Square Lead"}) {
        const auto preset = std::ranges::find(builtInPresets(), name, [](const auto& each) { return each.sound.name; });
        REQUIRE(preset != builtInPresets().end());
        song.instruments.push_back(preset->sound);
        song.instruments.back().sound = Identity{};
    }
    auto& arp = song.instruments[2].controls;
    arp["arpeggio"] = std::string{"on"};
    arp["arpeggio_2"] = 4.0;
    arp["arpeggio_3"] = 7.0;

    const auto put = [&](int track, int step, int pitch, int instrument) {
        slotIn(song, 0, {track, step}) =
            Note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{instrument}, .velocity = Velocity{110}};
    };
    constexpr std::array roots{57, 53, 60, 55}, chord{0, 7, 12, 16};
    constexpr std::array melody{0, 7, 4, 12, 11, 7, 4, 2};
    for (int step = 0; step < stepCount; ++step) {
        const int root = roots.at(static_cast<size_t>(step / 8)), at = step % 8;
        if (at % 4 == 0)
            put(at / 4, step, 36, 1);
        if (at == 0 || at == 3 || at == 6)
            put(4 + at / 3, step, root - 12 + at, 2);
        if (at == 2 || at == 5)
            put(7, step, root + 24 + at, 3);
        if (at == 0)
            for (int voice = 0; voice < 4; ++voice)
                put(8 + voice, step, root + 12 + chord.at(static_cast<size_t>(voice)), 4);
        if (at % 2 == 1)
            put(12 + at / 2, step, root + 24 + melody.at(static_cast<size_t>((step / 2) % 8)), 5);
    }
    return song;
}
} // namespace

// ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of the notes*"
TEST_CASE("pictures of the notes without and with the colour of their instrument")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    SkinRig rig;
    REQUIRE(rig.app.workspace.openSong(songWithFiveInstruments()));
    rig.settle();
    const auto press = [&](const juce::String& text) {
        rig.button(text).onClick();
        rig.settle();
    };
    const auto save = [&](const juce::String& name) {
        for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            rig.page.setSize(size.x, size.y);
            const auto file = juce::File{folder}.getChildFile("notes-" + name + "-" + juce::String(size.x) + ".png");
            CHECK(savePicture(rig.page, file).wasOk());
        }
    };
    for (const auto* state : {"off", "on"}) {
        if (state == std::string_view{"on"})
            rig.click(rig.placeOf(rig.instrumentInNotes()));
        for (const auto* skin : {"Daylight", "RibBit"}) {
            rig.clickCard(skin);
            save(juce::String{"section-"} + skin + "-" + state);
            press("Close");
            save(juce::String{skin} + "-" + state);
            press("Options");
            press("Settings");
            press("Skins");
        }
        rig.clickCard("Make your own...");
        save(juce::String{"own-page-"} + state);
        press("Options");
        press("Settings");
        press("Skins");
    }
}

// ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of the empty cells*"
TEST_CASE("pictures of the empty cells of both grids in every skin and in an own one")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    SkinRig rig;
    auto song = songWithFiveInstruments();
    for (const int row : {0, 1, 3, 0, 2, 1}) // Columns with one pattern, so that the others are empty.
        song.order.push_back(Column::with(song.patterns.at(static_cast<size_t>(row)).id));
    for (int track = 9; track < 12; ++track) // Room for the tails of the notes above.
        for (int step = 0; step < stepCount; ++step)
            slotIn(song, 0, {track, step}) = Empty{};
    REQUIRE(rig.app.workspace.openSong(song));
    rig.button("Close").onClick();
    rig.settle();
    const auto save = [&](const juce::String& name) {
        const auto file = juce::File{folder}.getChildFile("empty-cells-" + name + ".png");
        CHECK(savePicture(rig.page, file).wasOk());
    };
    for (const auto& skin : look::readyMadeSkins()) {
        look::changeSkin(skin.skin, rig.window);
        save(skin.name);
    }
    look::changeSkin(skinOf(look::OwnSkin{.madeFrom = "RibBit",
                                          .panels = juce::Colour{0xff10241c},
                                          .buttons = juce::Colour{0xff2c5a48},
                                          .words = juce::Colour{0xffffd27a}}),
                     rig.window);
    save("own");
    look::changeSkin({}, rig.window);
    rig.app.workspace.select({.track = 7, .step = 10, .tracks = 4, .steps = 9});
    rig.settle();
    save("selection");
    const auto saveInTwoSkins = [&](const juce::String& name) {
        rig.settle();
        for (const auto* skin : {"RibBit", "Daylight"}) {
            look::changeSkin(look::readyMadeSkin(skin)->skin, rig.window);
            save(name + "-" + skin);
        }
    };
    rig.app.workspace.select(SlotRect::single({15, 0}));
    REQUIRE(rig.app.workspace.change(setSolo(4, true)));
    saveInTwoSkins("solo");
    REQUIRE(rig.app.workspace.change(setSolo(4, false)));
    for (const int track : {5, 8})
        REQUIRE(rig.app.workspace.change(setMuted(track, true)));
    saveInTwoSkins("mute");
    rig.app.workspace.select({.track = 5, .step = 6, .tracks = 1, .steps = 8});
    saveInTwoSkins("selection-on-silent");
}

// ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of the app in every skin"
TEST_CASE("pictures of the app in every skin")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};
    SkinRig rig;
    REQUIRE(rig.app.workspace.openSong(songToLookAt()));
    rig.settle();
    const auto save = [&](const juce::String& name) {
        for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            rig.page.setSize(size.x, size.y);
            const auto file = juce::File{folder}.getChildFile(name + "-" + juce::String(size.x) + ".png");
            CHECK(savePicture(rig.page, file).wasOk());
        }
    };
    const auto press = [&](const char* text) {
        rig.button(text).onClick();
        rig.settle();
    };
    const auto saveInEverySkin = [&](const juce::String& name) {
        for (const auto& skin : look::readyMadeSkins()) {
            look::changeSkin(skin.skin, rig.window);
            save("skins-" + name + "-" + skin.name);
        }
    };
    for (const auto& skin : look::readyMadeSkins()) {
        rig.clickCard(skin.name);
        save("skins-section-" + skin.name);
    }
    for (const auto* skin : {"Daylight", "Candy"}) {
        rig.clickCard(skin);
        rig.clickCard("Make your own...");
        save("skins-own-page-" + juce::String{skin});
        press("Buttons");
        press("Randomize");
        save("skins-own-picker-" + juce::String{skin});
        press("Buttons"); // Closes the picker.
        rig.app.ownSkins.save(*look::chosenOwnSkin(rig.app.settings), [](const auto&) {});
        rig.settle(); // The page takes over the file, and closes what is open under a button.
        press("Options");
        press("Settings");
        press("Skins");
        save("skins-own-section-" + juce::String{skin});
        look::choose(look::readyMadeSkins().front(), rig.app.settings, rig.window);
    }
    // On both sides of the lightness at which the logo changes.
    for (const auto& [name, panels] : {std::pair{"just-below", 0xff467e8cu}, std::pair{"just-above", 0xff477f8du}}) {
        look::changeSkin(skinOf(look::OwnSkin{.madeFrom = "RibBit", .panels = juce::Colour{panels}}), rig.window);
        save("skins-logo-" + juce::String{name});
    }
    press("Options");
    press("About");
    saveInEverySkin("about");
    press("Close");
    saveInEverySkin("page");
    rig.app.toggles.set(Toggle::twoRowKeyboard, true);
    press("Mixer");
    saveInEverySkin("mixer");
    press("Mixer");
    test::click(rig.page, "Automation");
    rig.app.workspace.putAutomationNote({3, 8});
    rig.app.workspace.putAutomationNote({9, 14});
    rig.settle();
    saveInEverySkin("back");
    rig.app.workspace.setArmed(true);
    rig.settle();
    saveInEverySkin("back-armed");
}
