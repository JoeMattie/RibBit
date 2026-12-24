#include "SoundSettings.h"
#include "SoundBar.h"

namespace iconsequence {

namespace {
constexpr int labelHeight = 20;
constexpr int deviceWidth = 440;
constexpr int bufferWidth = 320;
constexpr int settingsButtonWidth = 160;

// Menu items count from 1. Buffer sizes use their own size as the number, and none is this small.
constexpr int firstItem = 1;
constexpr int firstNamedDevice = firstItem + 1;

// Leaves a menu alone when nothing in it changed, because the person may have it open.
void showItems(juce::ComboBox& menu, const juce::StringArray& texts, const juce::Array<int>& ids, int chosenId)
{
    auto isSame = menu.getNumItems() == texts.size();
    for (int item = 0; isSame && item < texts.size(); ++item)
        isSame = menu.getItemText(item) == texts[item] && menu.getItemId(item) == ids[item];

    if (!isSame) {
        menu.clear(juce::dontSendNotification);
        for (int item = 0; item < texts.size(); ++item)
            menu.addItem(texts[item], ids[item]);
    }
    menu.setSelectedId(chosenId, juce::dontSendNotification);
}
} // namespace

SoundSettings::SoundSettings(SoundOutput& output) : sound(output)
{
    const auto prepareLabel = [this](juce::Label& label, const juce::String& text) {
        label.setText(text, juce::dontSendNotification);
        label.setFont(look::font::label());
        label.setColour(juce::Label::textColourId, look::colour::textQuiet);
        addAndMakeVisible(label);
    };
    prepareLabel(deviceLabel, "Play through");
    prepareLabel(bufferLabel, "Buffer: smaller answers faster, larger is safer");
    device.setTitle("Play through");
    buffer.setTitle("Buffer");
    status.setFont(look::font::body());

    device.onChange = [this] {
        const auto name = deviceNames[device.getSelectedId() - firstNamedDevice];
        choose([&](SoundChoice& choice) { choice.device = name; });
    };
    buffer.onChange = [this] {
        const auto id = buffer.getSelectedId();
        choose([&](SoundChoice& choice) { choice.bufferFrames = id == firstItem ? 0 : id; });
    };
    lowLatency.onClick = [this] {
        // The two modes offer different buffers, so an old choice of buffer would not fit.
        choose([&](SoundChoice& choice) {
            choice.lowLatency = lowLatency.getToggleState();
            choice.bufferFrames = 0;
        });
    };
    resetDropouts.onClick = [this] {
        sound.resetDropouts();
        refresh();
    };

    addAndMakeVisible(device);
    addAndMakeVisible(buffer);
    addChildComponent(lowLatency);
    addAndMakeVisible(resetDropouts);
    addAndMakeVisible(status);
    sound.addChangeListener(this);
    startTimerHz(statusRefreshesPerSecond);
    refresh();
}

SoundSettings::~SoundSettings()
{
    sound.removeChangeListener(this);
}

void SoundSettings::resized()
{
    auto area = getLocalBounds().reduced(look::size::gap, 0);
    auto labels = area.removeFromTop(labelHeight);
    auto controls = area.removeFromTop(look::size::touchTarget);
    const auto place = [&](juce::Label& label, juce::ComboBox& menu, int width) {
        label.setBounds(labels.removeFromLeft(width));
        menu.setBounds(controls.removeFromLeft(width));
        labels.removeFromLeft(look::size::gap);
        controls.removeFromLeft(look::size::gap);
    };
    place(deviceLabel, device, deviceWidth);
    place(bufferLabel, buffer, bufferWidth);
    lowLatency.setBounds(controls.removeFromLeft(settingsButtonWidth));

    area.removeFromTop(2 * look::size::gap);
    auto lastRow = area.removeFromTop(look::size::touchTarget);
    resetDropouts.setBounds(lastRow.removeFromRight(settingsButtonWidth));
    status.setBounds(lastRow);
}

void SoundSettings::choose(const std::function<void(SoundChoice&)>& change)
{
    auto choice = sound.choice();
    change(choice);
    sound.open(choice);
    refresh();
}

void SoundSettings::refresh()
{
    const auto now = sound.status();
    showDevices();
    showBufferSizes(now);
    lowLatency.setVisible(sound.hasLowLatencyMode());
    lowLatency.setToggleState(sound.choice().lowLatency, juce::dontSendNotification);

    const auto needsAttention = now.problem.isNotEmpty() || now.dropouts > 0;
    status.setColour(juce::Label::textColourId, needsAttention ? look::colour::warning : look::colour::text);
    status.setText(describe(now), juce::dontSendNotification);
}

void SoundSettings::showDevices()
{
    const auto connected = sound.deviceNames();
    const auto& chosen = sound.choice().device;
    deviceNames = connected;
    if (chosen.isNotEmpty())
        deviceNames.addIfNotAlreadyThere(chosen);

    juce::StringArray texts{"System default"};
    juce::Array<int> ids{firstItem};
    for (const auto& name : deviceNames) {
        texts.add(connected.contains(name) ? name : name + " (not connected)");
        ids.add(firstItem + ids.size());
    }
    showItems(device, texts, ids, chosen.isEmpty() ? firstItem : firstNamedDevice + deviceNames.indexOf(chosen));
}

void SoundSettings::showBufferSizes(const SoundStatus& now)
{
    const auto describeSize = [&now](int frames) {
        const auto milliseconds = now.sampleRate > 0 ? 1000 * frames / now.sampleRate : 0.0;
        return juce::String(frames) + (milliseconds > 0 ? " (" + juce::String(milliseconds, 1) + " ms)" : "");
    };
    juce::StringArray texts{"Automatic"};
    juce::Array<int> ids{firstItem};
    const auto offered = sound.bufferSizes();
    const auto chosen = sound.choice().bufferFrames;

    // The choice may come from another device. The sound then uses the nearest size this one has.
    if (chosen != 0 && !offered.contains(chosen)) {
        texts.add(now.isRunning() ? describeSize(now.bufferFrames) + ", nearest to " + juce::String(chosen)
                                  : describeSize(chosen));
        ids.add(chosen);
    }
    for (const auto frames : offered) {
        texts.add(describeSize(frames));
        ids.add(frames);
    }
    showItems(buffer, texts, ids, chosen == 0 ? firstItem : chosen);
}

} // namespace iconsequence
