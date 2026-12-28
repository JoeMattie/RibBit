// The section of the settings with the skins.

#include "../OtherSkin.h"
#include "QuickPage.h"
#include "about/Logo.h"
#include "files/OwnSkins.h"
#include "look/Skins.h"
#include "options/SkinSettings.h"
#include "shell/Picture.h"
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

TEST_CASE("the logo lies on a dark plate in a light skin, and on nothing in a dark one")
{
    const auto cornerBesideLogo = [](const look::Skin& skin) {
        const test::SkinForATest ofApp{skin};
        Logo logo;
        logo.setSize(Logo::columns * 4 + 20, Logo::rows * 4 + 4);
        const auto image = logo.createComponentSnapshot(logo.getLocalBounds());
        return image.getPixelAt(Logo::columns * 4 + 2, logo.getHeight() / 2);
    };
    for (const auto& [name, skin] : look::readyMadeSkins()) {
        CAPTURE(name);
        const auto isLight = skin.panel.getPerceivedBrightness() > 0.5f;
        CHECK(isLight == (name == "Daylight"));
        CHECK(cornerBesideLogo(skin) == (isLight ? skin.logoPlate : juce::Colour{}));
    }
}

namespace {
// Notes of every pitch and of many instruments, stops, and automation notes behind them.
Song songToLookAt()
{
    auto song = makeNewSong();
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
