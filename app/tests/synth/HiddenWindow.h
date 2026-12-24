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

private:
    void point(const juce::Component& target, juce::ModifierKeys buttons, juce::int64 time, juce::Point<int> offset,
               juce::MouseInputSource::InputSourceType source)
    {
        const auto place = getLocalPoint(&target, target.getLocalBounds().getCentre() + offset);
        // JUCE also asks where the real mouse is. So the window lies where that is over the first place. It stays
        // there, because JUCE counts two clicks as one double click only at the same place of the screen.
        if (!std::exchange(isPlaced, true))
            corner = juce::Desktop::getMousePosition() - place;
        getPeer()->handleMouseEvent(source, place.toFloat(), buttons, juce::MouseInputSource::defaultPressure,
                                    juce::MouseInputSource::defaultOrientation, time);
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
    bool isPlaced = false;
};

} // namespace iconsequence::test
