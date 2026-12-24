#include "SoundBar.h"
#include "../about/AboutPanel.h"
#include "../mixer/MixerPanel.h"
#include "SoundSettings.h"

namespace iconsequence {

namespace {
constexpr int mixerWidth = 72;
constexpr int settingsWidth = 140;
constexpr int aboutWidth = 72;

juce::String milliseconds(double value)
{
    return juce::String(value, 1) + " ms";
}
} // namespace

juce::String describe(const SoundStatus& status)
{
    if (status.problem.isNotEmpty())
        return "No sound: " + status.problem.replaceCharacters("\r\n", "  ").trim();
    if (!status.isRunning())
        return "Sound is off";

    const juce::StringArray parts{
        status.device,
        "Buffer " + juce::String(status.bufferFrames) + " (" + milliseconds(status.bufferMilliseconds) + ")",
        "Delay " + milliseconds(status.delayMilliseconds),
        "Dropouts " + juce::String(status.dropouts) + (status.dropoutsAreEstimated ? " (estimate)" : "")};
    return parts.joinIntoString("   |   ");
}

SoundBar::SoundBar(AppContext& context) : sound(context.sound)
{
    setTitle("Sound");
    status.setFont(look::font::label());
    mixerButton.onClick = [&context] { context.panels.openPanel("Mixer", std::make_unique<MixerPanel>(context)); };
    settingsButton.onClick = [&context] {
        context.panels.openPanel("Sound settings", std::make_unique<SoundSettings>(context.sound));
    };
    aboutButton.onClick = [&context] { context.panels.openPanel("About", std::make_unique<AboutPanel>()); };

    addAndMakeVisible(status);
    addAndMakeVisible(mixerButton);
    addAndMakeVisible(settingsButton);
    addAndMakeVisible(aboutButton);
    sound.addChangeListener(this);
    startTimerHz(statusRefreshesPerSecond);
    refresh();
}

SoundBar::~SoundBar()
{
    sound.removeChangeListener(this);
}

void SoundBar::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void SoundBar::resized()
{
    auto area = getLocalBounds();
    aboutButton.setBounds(area.removeFromRight(aboutWidth));
    area.removeFromRight(look::size::gap);
    settingsButton.setBounds(area.removeFromRight(settingsWidth));
    area.removeFromRight(look::size::gap);
    mixerButton.setBounds(area.removeFromRight(mixerWidth));
    status.setBounds(area);
}

void SoundBar::refresh()
{
    const auto now = sound.status();
    const auto needsAttention = now.problem.isNotEmpty() || now.dropouts > 0;
    status.setColour(juce::Label::textColourId, needsAttention ? look::colour::warning : look::colour::text);
    status.setText(describe(now), juce::dontSendNotification);
}

} // namespace iconsequence
