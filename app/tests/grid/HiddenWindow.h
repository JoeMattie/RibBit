#pragma once

#include "app.h"

namespace iconsequence::test {

// A window that JUCE takes for a real one, although nothing appears on the screen. Presses go the whole way through
// JUCE here: it finds the component, gives it the focus and knows where the release belongs.
class HiddenWindow final : public juce::Component {
public:
    explicit HiddenWindow(juce::Component& content)
    {
        setSize(content.getWidth(), content.getHeight());
        addAndMakeVisible(content);
        setVisible(true);
        addToDesktop(0);
    }
    ~HiddenWindow() override { juce::ModifierKeys::currentModifiers = {}; }

    void pressAt(const juce::Component& target, juce::Point<float> localPoint, juce::int64 time)
    {
        point(target, localPoint, button, time);
    }
    void dragTo(const juce::Component& target, juce::Point<float> localPoint, juce::int64 time)
    {
        isDragging = true;
        point(target, localPoint, button, time);
    }
    void releaseAt(const juce::Component& target, juce::Point<float> localPoint, juce::int64 time)
    {
        point(target, localPoint, juce::ModifierKeys::noModifiers, time);
        isDragging = false;
    }
    void clickAt(const juce::Component& target, juce::Point<float> localPoint, juce::int64 time)
    {
        pressAt(target, localPoint, time);
        releaseAt(target, localPoint, time + 50);
    }
    void turnWheelAt(const juce::Component& target, juce::Point<float> localPoint, const juce::MouseWheelDetails& wheel,
                     juce::int64 time)
    {
        point(target, localPoint, juce::ModifierKeys::noModifiers, time);
        turnWheelDuringPressAt(target, localPoint, wheel, time);
    }
    void turnWheelDuringPressAt(const juce::Component& target, juce::Point<float> localPoint,
                                const juce::MouseWheelDetails& wheel, juce::int64 time)
    {
        getPeer()->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse, getLocalPoint(&target, localPoint),
                                    time, wheel);
    }

    juce::ModifierKeys button = juce::ModifierKeys::leftButtonModifier; // And the keys that are held.

private:
    void point(const juce::Component& target, juce::Point<float> localPoint, juce::ModifierKeys buttons,
               juce::int64 time)
    {
        const auto place = getLocalPoint(&target, localPoint);
        // JUCE also asks where the real mouse is. So the window lies where that is over the same place. During a drag
        // it stays, because JUCE tells of a drag only when the pointer gets to another place on the screen.
        if (!isDragging)
            corner = juce::Desktop::getMousePosition() - place.roundToInt();
        // JUCE takes only the buttons from the event, and the keys from here. A real window has put them there before.
        juce::ModifierKeys::currentModifiers = button.withoutMouseButtons();
        getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, place, buttons,
                                    juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                    time);
    }

    class Peer final : public juce::ComponentPeer {
    public:
        Peer(HiddenWindow& owner, int styleFlags) : juce::ComponentPeer(owner, styleFlags), window(owner) {}

        juce::Rectangle<int> getBounds() const override { return window.getLocalBounds() + window.corner; }
        juce::Point<float> localToGlobal(juce::Point<float> place) override { return place + window.corner.toFloat(); }
        juce::Point<float> globalToLocal(juce::Point<float> place) override { return place - window.corner.toFloat(); }
        bool contains(juce::Point<int> place, bool) const override { return window.getLocalBounds().contains(place); }
        bool isShowing() const override { return true; }
        bool isFocused() const override { return true; }

        void* getNativeHandle() const override { return nullptr; }
        void setVisible(bool) override {}
        void setTitle(const juce::String&) override {}
        void setBounds(const juce::Rectangle<int>&, bool) override {}
        void setMinimised(bool) override {}
        bool isMinimised() const override { return false; }
        void setFullScreen(bool) override {}
        bool isFullScreen() const override { return false; }
        void setIcon(const juce::Image&) override {}
        OptionalBorderSize getFrameSizeIfPresent() const override { return {}; }
        juce::BorderSize<int> getFrameSize() const override { return {}; }
        bool setAlwaysOnTop(bool) override { return true; }
        void toFront(bool) override {}
        void toBehind(ComponentPeer*) override {}
        void grabFocus() override {}
        void repaint(const juce::Rectangle<int>&) override {}
        void performAnyPendingRepaintsNow() override {}
        void setAlpha(float) override {}
        juce::StringArray getAvailableRenderingEngines() override { return {"None"}; }
        void textInputRequired(juce::Point<int>, juce::TextInputTarget&) override {}

    private:
        HiddenWindow& window;
    };

    juce::ComponentPeer* createNewPeer(const juce::DesktopWindowOptions& options) override
    {
        return new Peer(*this, options.getStyleFlags());
    }

    juce::Point<int> corner;
    bool isDragging = false;
};

} // namespace iconsequence::test
