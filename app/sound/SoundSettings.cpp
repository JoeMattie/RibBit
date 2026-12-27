#include "SoundSettings.h"
#include "SoundStatusText.h"

namespace iconsequence {

namespace {
constexpr int refreshesPerSecond = 2; // Dropouts and delay change without a message.
constexpr int labelHeight = 20;
constexpr int midiHeight = 15; // All that the panel has left.
constexpr int deviceWidth = 440;
constexpr int bufferWidth = 320;
constexpr int settingsButtonWidth = 160;

// Leaves a menu alone when nothing in it changed, because the person may have it open.
void showItems(juce::ComboBox& menu, const juce::StringArray& texts, int chosenIndex)
{
    auto isSame = menu.getNumItems() == texts.size();
    for (int item = 0; isSame && item < texts.size(); ++item)
        isSame = menu.getItemText(item) == texts[item];

    if (!isSame) {
        menu.hidePopup(); // Or a click could land on another item than the one that was read.
        menu.clear(juce::dontSendNotification);
        menu.addItemList(texts, 1);
    }
    menu.setSelectedItemIndex(chosenIndex, juce::dontSendNotification);
}
} // namespace

SoundSettings::SoundSettings(SoundOutput& output, MidiKeyboards& midiKeyboards)
    : sound(output), midi(midiKeyboards), overload(output)
{
    const auto prepareLabel = [this](juce::Label& label, const juce::String& text) {
        label.setText(text, juce::dontSendNotification);
        label.setFont(look::font::label());
        label.setColour(juce::Label::textColourId, look::colour::textQuiet);
        addAndMakeVisible(label);
    };
    prepareLabel(deviceLabel, "Play through");
    prepareLabel(bufferLabel, "Buffer: smaller answers faster, larger is safer");
    prepareLabel(keyboardsLabel, "MIDI keyboard");
    prepareLabel(midiStatus, {});
    midiStatus.setTitle("MIDI keyboard");
    device.setTitle("Play through");
    buffer.setTitle("Buffer");
    status.setFont(look::font::body());

    device.onChange = [this] {
        const auto name = devicesInMenu[device.getSelectedItemIndex()];
        choose([&](SoundChoice& choice) { choice.device = name; });
    };
    buffer.onChange = [this] {
        const auto frames = buffersInMenu[buffer.getSelectedItemIndex()];
        choose([&](SoundChoice& choice) { choice.bufferFrames = frames; });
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
    addAndMakeVisible(keyboards);
    addAndMakeVisible(resetDropouts);
    addAndMakeVisible(status);
    addChildComponent(overload);
    sound.addChangeListener(this);
    midi.addListener(this);
    startTimerHz(refreshesPerSecond);
    refresh();
}

SoundSettings::~SoundSettings()
{
    midi.removeListener(this);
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
    if (lowLatency.isVisible()) {
        labels.removeFromLeft(settingsButtonWidth + look::size::gap);
        lowLatency.setBounds(controls.removeFromLeft(settingsButtonWidth));
        controls.removeFromLeft(look::size::gap);
    }
    keyboardsLabel.setBounds(labels);
    const auto border = keyboardsLabel.getBorderSize(); // So that both texts begin at the same place.
    keyboards.setBounds(controls.withHeight(MidiKeyboardField::height)
                            .withTrimmedLeft(border.getLeft())
                            .withTrimmedRight(border.getRight()));

    area.removeFromTop(2 * look::size::gap);
    auto lastRow = area.removeFromTop(look::size::touchTarget);
    resetDropouts.setBounds(lastRow.removeFromRight(settingsButtonWidth));
    status.setBounds(lastRow);
    overload.setBounds(area.removeFromTop(OverloadLine::height).withTrimmedLeft(status.getBorderSize().getLeft()));
    midiStatus.setBounds(area.removeFromTop(midiHeight));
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
    showMidi();
}

void SoundSettings::showMidi()
{
    midiStatus.setText(midi.status(), juce::dontSendNotification);
    keyboards.show(midi.names());
}

void SoundSettings::showDevices()
{
    const auto connected = sound.deviceNames();
    const auto& chosen = sound.choice().device;
    devicesInMenu = juce::StringArray{juce::String{}};
    devicesInMenu.addArray(connected);
    devicesInMenu.addIfNotAlreadyThere(chosen);

    juce::StringArray texts;
    for (const auto& name : devicesInMenu)
        texts.add(name.isEmpty() ? "System default" : connected.contains(name) ? name : name + " (not connected)");
    showItems(device, texts, devicesInMenu.indexOf(chosen));
}

void SoundSettings::showBufferSizes(const SoundStatus& now)
{
    const auto describeSize = [&now](int frames) {
        const auto milliseconds = now.sampleRate > 0 ? 1000 * frames / now.sampleRate : 0.0;
        return juce::String(frames) + (milliseconds > 0 ? " (" + juce::String(milliseconds, 1) + " ms)" : "");
    };
    const auto offered = sound.bufferSizes();
    const auto chosen = sound.choice().bufferFrames;
    juce::StringArray texts{"Automatic"};
    buffersInMenu = {0};

    // The choice may come from another device. The sound then uses the nearest size this one has.
    if (chosen != 0 && !offered.contains(chosen)) {
        texts.add(now.isRunning() ? describeSize(now.bufferFrames) + ", nearest to " + juce::String(chosen)
                                  : describeSize(chosen));
        buffersInMenu.add(chosen);
    }
    for (const auto frames : offered) {
        texts.add(describeSize(frames));
        buffersInMenu.add(frames);
    }
    showItems(buffer, texts, buffersInMenu.indexOf(chosen));
}

} // namespace iconsequence
