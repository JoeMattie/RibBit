#pragma once

#include "../controls/EscapeWhileHeld.h"

namespace iconsequence {

struct AppContext;

// Sounds a note with the open instrument, so that a sound can be heard without the piano keys. It writes
// nothing into the pattern.
//
// It never leaves a note sounding: a held note ends with letGo(), a short one by itself, and both when this is
// deleted. Neither ends the other, so whichever began last sounds on. The note is the one under the cursor, or
// C-2 where there is none. The workspace decides whether a sound that was just chosen is heard, and ends it.
class NotePreview final : private juce::Timer {
public:
    explicit NotePreview(AppContext&);
    ~NotePreview() override;

    void hold(); // Until letGo().
    void letGo();
    Press holdPreset(Workspace::PresetSource source, bool again) { return workspace.holdPreset(note(), source, again); }
    void releasePreset(Press press) { workspace.releasePreset(press); }
    void playShortNote(); // About a beat.
    void hearChosenWaveform();
    void hearChosenPreset(bool isChosenAgain = false);

private:
    Note note() const;
    void begin(Press&);
    void end(Press&);
    void timerCallback() override;

    Workspace& workspace;
    Press held = Press::none;
    Press shortNote = Press::none;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NotePreview)
};

template <class ButtonType>
class PreviewButton : public ButtonType, private juce::Timer {
public:
    template <class... Args>
    explicit PreviewButton(NotePreview& player, Args&&... args)
        : ButtonType(std::forward<Args>(args)...), preview(player)
    {
    }
    ~PreviewButton() override { end(); }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (finger || !this->isEnabled() || !event.mods.isLeftButtonDown() || event.mods.isPopupMenu())
            return;
        ButtonType::mouseDown(event);
        finger = event.source;
        press = begin();
        escape.pressed();
        startTimerHz(10);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (finger != event.source)
            return;
        if (!this->getLocalBounds().contains(event.getPosition()))
            return cancel();
        juce::Component::SafePointer<PreviewButton> alive{this};
        ButtonType::mouseUp(event);
        if (alive != nullptr)
            end();
    }

    void visibilityChanged() override
    {
        ButtonType::visibilityChanged();
        if (!this->isVisible())
            cancel();
    }

    void enablementChanged() override
    {
        ButtonType::enablementChanged();
        if (!this->isEnabled())
            cancel();
    }

protected:
    std::function<Press()> begin;

    // An accessibility click has no pointer press and still needs a short note.
    bool end()
    {
        if (!finger)
            return false;
        stopTimer();
        escape.released();
        finger.reset();
        preview.releasePreset(std::exchange(press, Press::none));
        return true;
    }

private:
    void cancel()
    {
        if (end())
            this->setState(juce::Button::buttonNormal);
    }

    void timerCallback() override
    {
        if (!finger->isDragging() || !this->isShowing() ||
            (finger->isMouse() && !juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown()))
            cancel();
    }

    NotePreview& preview;
    Press press = Press::none;
    std::optional<juce::MouseInputSource> finger;
    EscapeWhileHeld escape{*this, [this] { cancel(); }};
};

} // namespace iconsequence
