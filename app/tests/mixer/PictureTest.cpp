#include "../Contrast.h"
#include "../Messages.h"
#include "../controls/Rig.h"
#include "sound/SoundBar.h"

using namespace iconsequence;

namespace {
// Saves an image for people to look at, when ICONSEQUENCE_PICTURES names a folder.
void keepToLookAt(juce::Component& component, const juce::String& name, float scale = 1.0f)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, scale);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

struct AppLook {
    AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(&look); }
    ~AppLook() { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }
    look::AppLookAndFeel look;
};

juce::Button& buttonWithText(juce::Component& parent, const juce::String& text)
{
    juce::Button* found = nullptr;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == text)
                found = button;
            search(*child);
        }
    };
    search(parent);
    REQUIRE_MESSAGE(found, "No button says ", text);
    return *found;
}

// What the page shows where this button is, without the bar at the bottom that says "on".
juce::Image drawn(juce::Component& page, const juce::Component& button)
{
    constexpr int edge = 5;
    const auto words = button.getLocalBounds().reduced(edge).withTrimmedBottom(3);
    return page.createComponentSnapshot(page.getLocalArea(&button, words), true, 1.0f);
}

// The strongest contrast between the button's fill, in a corner, and any other pixel of its word.
double contrastOfWord(const juce::Image& button)
{
    double strongest = 1;
    for (int y = 0; y < button.getHeight(); ++y)
        for (int x = 0; x < button.getWidth(); ++x)
            strongest = std::max(strongest, test::contrast(button.getPixelAt(0, 0), button.getPixelAt(x, y)));
    return strongest;
}

juce::Label& statusLine(SoundBar& bar)
{
    for (auto* child : bar.getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
            return *label;
    FAIL("The sound bar has no status line");
    std::abort();
}
} // namespace

TEST_CASE("the Mixer button opens the mixer, with the grid and the controls still in view")
{
    AppLook look;
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView page{model};
    buttonWithText(page, "Mixer").onClick();

    auto& fader = test::find<juce::Slider>(page, "Track 1 volume");
    const auto areas = layout::areaBounds();
    CHECK(areas.largePanel.contains(page.getLocalArea(&fader, fader.getLocalBounds())));

    const auto type = [&](const juce::String& name, const char* amount) {
        test::find<juce::Label>(page, name + " volume number").setText(amount, juce::sendNotificationSync);
    };
    type("Track 2", "100");
    type("Track 3", "50");
    type("Track 4", "25");
    type("Track 5", "5");
    type("Track 6", "0");
    type("Master", "90");
    for (const char* name : {"Track 2 mute", "Track 5 solo", "Track 7 mute", "Track 7 solo"})
        test::click(page, name);
    test::deliverMessages();
    keepToLookAt(page, "mixer-normal-window");
    page.setSize(768, 480); // The smallest window.
    keepToLookAt(page, "mixer-smallest-window");
    page.setSize(1280, 800);
    keepToLookAt(page, "mixer-sharp-screen", 2.0f);
    page.setSize(1920, 1200);
    keepToLookAt(page, "mixer-large-window");
}

TEST_CASE("MUTE lights up red and SOLO yellow, no other button does, and the words can be read in every window")
{
    AppLook look;
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView page{model};
    buttonWithText(page, "Mixer").onClick();
    const auto button = [&](int track, const juce::String& name) -> juce::Button& {
        return test::find<juce::TextButton>(page, "Track " + juce::String(track) + " " + name);
    };
    const auto check = [&](int muted, int solo) {
        for (const auto& size : {juce::Point{768, 480}, juce::Point{1280, 800}, juce::Point{1920, 1200}}) {
            page.setSize(size.x, size.y);
            for (int track = 1; track <= trackCount; ++track)
                for (const juce::String name : {"mute", "solo"}) {
                    CAPTURE(size.x);
                    CAPTURE(track);
                    CAPTURE(name);
                    const bool isOn = track == (name == "mute" ? muted : solo);
                    const auto whenOn = name == "mute" ? look::colour::muteOn : look::colour::soloOn;
                    const auto image = drawn(page, button(track, name));
                    CHECK(image.getPixelAt(0, 0) == (isOn ? whenOn : look::colour::control));
                    CHECK(contrastOfWord(image) >= 4.5);
                }
        }
    };
    check(0, 0);
    button(2, "mute").onClick();
    button(5, "solo").onClick();
    test::deliverMessages();
    check(2, 5);
    button(5, "mute").onClick();
    button(2, "mute").onClick();
    test::deliverMessages();
    check(5, 5);
    button(5, "mute").onClick();
    button(5, "solo").onClick();
    test::deliverMessages();
    check(0, 0);
}

TEST_CASE("the status line fits beside the buttons, up to the last word")
{
    AppLook look;
    test::Rig rig;
    SoundBar bar{rig.app};
    bar.setSize(layout::areaBounds().soundBar.getWidth(), layout::areaBounds().soundBar.getHeight());

    const juce::String longest = "Headphones (Realtek High Definition Audio)   |   Buffer 480 (10.0 ms)   |   "
                                 "Delay 22.0 ms   |   Dropouts 12 (estimate)";
    auto& line = statusLine(bar);
    line.setText(longest, juce::dontSendNotification);
    CHECK(juce::GlyphArrangement::getStringWidthInt(line.getFont(), longest) <=
          line.getWidth() - line.getBorderSize().getLeftAndRight());
    keepToLookAt(bar, "sound-bar", 2.0f);
}
