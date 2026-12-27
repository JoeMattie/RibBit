#pragma once

#include "app.h"

namespace iconsequence::test {

// The class in tests/synth has this name too. With the same full name, a program that uses both would mix them up.
inline namespace forGrid {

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

    void pressAt(const juce::Component& target, juce::Point<float> localPoint, juce::int64 when,
                 juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        point(target, localPoint, button, when, source);
    }
    void dragTo(const juce::Component& target, juce::Point<float> localPoint, juce::int64 when,
                juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        point(target, localPoint, button, when, source);
    }
    void releaseAt(const juce::Component& target, juce::Point<float> localPoint, juce::int64 when,
                   juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        point(target, localPoint, juce::ModifierKeys::noModifiers, when, source);
    }
    void changeKeys(int keys) // Holds only these from now on. The buttons and the pointer stay as they are.
    {
        button = button.withOnlyMouseButtons().withFlags(keys);
        juce::ModifierKeys::currentModifiers = button;
        getPeer()->handleModifierKeysChange();
    }
    void clickAt(const juce::Component& target, juce::Point<float> localPoint, juce::int64 when,
                 juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        pressAt(target, localPoint, when, source);
        releaseAt(target, localPoint, when + 50, source);
    }
    void turnWheelAt(const juce::Component& target, juce::Point<float> localPoint, const juce::MouseWheelDetails& wheel,
                     juce::int64 when)
    {
        point(target, localPoint, juce::ModifierKeys::noModifiers, when);
        turnWheelDuringPressAt(target, localPoint, wheel, when);
    }
    void turnWheelDuringPressAt(const juce::Component& target, juce::Point<float> localPoint,
                                const juce::MouseWheelDetails& wheel, juce::int64 when)
    {
        getPeer()->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse, getLocalPoint(&target, localPoint),
                                    when, wheel);
    }

    juce::ModifierKeys button = juce::ModifierKeys::leftButtonModifier; // And the keys that are held.

private:
    void point(const juce::Component& target, juce::Point<float> localPoint, juce::ModifierKeys buttons,
               juce::int64 when,
               juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        pointer = getLocalPoint(&target, localPoint);
        // JUCE takes only the buttons from the event, and the keys from here. A real window has put them there before.
        juce::ModifierKeys::currentModifiers = button.withoutMouseButtons();
        getPeer()->handleMouseEvent(source, pointer, buttons, juce::MouseInputSource::defaultPressure,
                                    juce::MouseInputSource::defaultOrientation, when);
    }

    class Peer final : public juce::ComponentPeer {
    public:
        Peer(HiddenWindow& owner, int styleFlags) : juce::ComponentPeer(owner, styleFlags), window(owner) {}

        juce::Rectangle<int> getBounds() const override { return window.getLocalBounds() + corner; }
        juce::Point<float> localToGlobal(juce::Point<float> place) override { return place + corner.toFloat(); }
        // JUCE also asks where the real mouse is, which somebody may be using. That is far from this window, and counts
        // as the place of the last event. So a double click stays one, wherever the real mouse goes in between.
        juce::Point<float> globalToLocal(juce::Point<float> place) override
        {
            const auto isOnScreen = place.x < static_cast<float>(corner.x) / 2;
            return isOnScreen ? window.pointer : place - corner.toFloat();
        }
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
        static constexpr juce::Point<int> corner{100'000, 100'000};

        HiddenWindow& window;
    };

    juce::ComponentPeer* createNewPeer(const juce::DesktopWindowOptions& options) override
    {
        return new Peer(*this, options.getStyleFlags());
    }

    juce::Point<float> pointer;
};

} // namespace forGrid

} // namespace iconsequence::test
