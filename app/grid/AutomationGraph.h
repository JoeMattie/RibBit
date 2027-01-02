#pragma once

#include "GridArea.h"

namespace iconsequence {

class AutomationGraph final : public juce::Component, private Workspace::Listener, private juce::ChangeListener {
public:
    struct Point {
        SlotPosition slot; // In the grid, including the row of the pattern.
        std::string key;   // As stored, including own names.
        float fraction;
    };
    struct Curve {
        std::size_t target; // Playback control number, resolved in the current row.
        juce::String name;
        juce::Colour colour;
        std::vector<Point> points;
        std::vector<juce::Point<float>> path; // Step and fraction, including holds and slides.
    };

    AutomationGraph(AppContext&, GridArea&);
    ~AutomationGraph() override;
    std::function<void()> onClose;
    const std::vector<Curve>& curves() const { return lines; }
    std::optional<std::size_t> selectedTarget() const { return selected; }
    juce::Rectangle<float> plot() const;
    juce::Point<float> position(float step, float fraction) const;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void refresh();
    void selectionChanged() override;
    void shownPlaceChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void showLegend();

    AppContext& context;
    GridArea& grid;
    int row = -1;
    std::vector<Curve> lines;
    std::optional<std::size_t> selected;
    juce::TextButton close{"X"}, previous{"<"}, next{">"};
    juce::OwnedArray<juce::TextButton> legend;
    int first = 0;
    void playheadMoved() override { repaint(); }
    juce::VBlankAttachment follow;
};

} // namespace iconsequence
