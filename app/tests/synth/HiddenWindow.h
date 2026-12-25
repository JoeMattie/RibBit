#pragma once

#include "app.h"

namespace iconsequence::test {

// A window that JUCE takes for a real one, although nothing appears on the screen. Presses go the whole way through
// JUCE here: it finds the component, gives it the focus and knows where the release belongs. Lists do not stay open.
class HiddenWindow final : public juce::Component {
public:
    explicit HiddenWindow(juce::Component& content)
    {
        setSize(content.getWidth(), content.getHeight());
        addAndMakeVisible(content);
        setVisible(true);
        addToDesktop(0);
    }

    // This far from the middle of the component, at this time in milliseconds.
    void press(const juce::Component& target, juce::int64 time, juce::Point<int> offset = {},
               juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        point(target, juce::ModifierKeys::leftButtonModifier, time, offset, source);
    }
    void release(const juce::Component& target, juce::int64 time, juce::Point<int> offset = {},
                 juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        point(target, juce::ModifierKeys::noModifiers, time, offset, source);
    }
    void click(const juce::Component& target, juce::int64 time, juce::Point<int> offset = {},
               juce::MouseInputSource::InputSourceType source = juce::MouseInputSource::InputSourceType::mouse)
    {
        press(target, time, offset, source);
        release(target, time + 50, offset, source);
    }

    // As when a window of the system comes in front and goes again. In between, that one gets the keys, also a release.
    void loseFocus()
    {
        isInFront = false;
        getPeer()->handleFocusLoss();
    }
    void regainFocus()
    {
        isInFront = true;
        getPeer()->handleFocusGain();
    }

private:
    void point(const juce::Component& target, juce::ModifierKeys buttons, juce::int64 time, juce::Point<int> offset,
               juce::MouseInputSource::InputSourceType source)
    {
        pointer = getLocalPoint(&target, target.getLocalBounds().getCentre() + offset).toFloat();
        getPeer()->handleMouseEvent(source, pointer, buttons, juce::MouseInputSource::defaultPressure,
                                    juce::MouseInputSource::defaultOrientation, time);
    }

    class Peer final : public juce::ComponentPeer {
    public:
        Peer(HiddenWindow& owner, int styleFlags) : juce::ComponentPeer(owner, styleFlags), window(owner) {}

        juce::Rectangle<int> getBounds() const override { return window.getLocalBounds() + corner; }
        juce::Point<float> localToGlobal(juce::Point<float> place) override { return place + corner.toFloat(); }
        // JUCE also asks where the real mouse is, which somebody may be using. That is far from this window, and counts
        // as the place of the last press or release.
        juce::Point<float> globalToLocal(juce::Point<float> place) override
        {
            const auto isOnScreen = place.x < static_cast<float>(corner.x) / 2;
            return isOnScreen ? window.pointer : place - corner.toFloat();
        }
        bool contains(juce::Point<int> place, bool) const override { return window.getLocalBounds().contains(place); }
        bool isShowing() const override { return true; }
        bool isFocused() const override { return window.isInFront; }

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
    bool isInFront = true;
};

} // namespace iconsequence::test
