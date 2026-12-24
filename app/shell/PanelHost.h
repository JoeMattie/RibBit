#pragma once

namespace iconsequence {

// Opens a large panel over the lower part of the page. The grid and all the controls
// stay visible and usable. Only one panel is open at a time.
class PanelHost {
public:
    virtual ~PanelHost() = default;

    // Shows this content under a title and a Close button. Replaces a panel that is already open.
    // The content is given 1248 x 172 units and is deleted when the panel closes.
    virtual void openPanel(const juce::String& title, std::unique_ptr<juce::Component> content) = 0;

    // The Close button and the Escape key do the same.
    virtual void closePanel() = 0;
};

} // namespace iconsequence
