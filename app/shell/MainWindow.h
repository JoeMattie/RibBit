#pragma once

#include "../keyboard/ComputerKeyboard.h"

namespace iconsequence {

class MainWindow final : public juce::DocumentWindow {
public:
    explicit MainWindow(std::unique_ptr<juce::Component> page);

    void closeButtonPressed() override { onClose(); }
    void activeWindowStatusChanged() override;
    void parentHierarchyChanged() override;
    bool keyPressed(const juce::KeyPress&) override;

    // What the close button does. Tests replace it, because they are not the app.
    std::function<void()> onClose = [] { juce::JUCEApplicationBase::getInstance()->systemRequestedQuit(); };

private:
    // Keeps the page's shape and its limits while the window changes size. JUCE's own version gives that shape to
    // the window with its title bar, which leaves empty strips beside the page.
    class PageShape final : public juce::ComponentBoundsConstrainer {
    public:
        explicit PageShape(const juce::Component& shapedWindow) : window(shapedWindow) {}

        void checkBounds(juce::Rectangle<int>& bounds, const juce::Rectangle<int>& old,
                         const juce::Rectangle<int>& limits, bool isStretchingTop, bool isStretchingLeft,
                         bool isStretchingBottom, bool isStretchingRight) override;

    private:
        const juce::Component& window;
    };

    PageShape pageShape{*this};
    AccentKeys accentKeys;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
};

} // namespace iconsequence
