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
    struct CurveId {
        int track;
        std::size_t target;
        auto operator<=>(const CurveId&) const = default;
    };
    struct Curve {
        CurveId id() const { return {track, target}; }
        int track;
        std::size_t target; // Playback control number, resolved in the current row.
        juce::String name;
        juce::Colour colour;
        std::vector<Point> points;
        std::vector<juce::Point<float>> path; // Step and fraction, including holds and slides.
    };

    AutomationGraph(AppContext&, GridArea&);
    ~AutomationGraph() override;
    std::function<void()> onClose;
    std::function<void(std::size_t)> onReveal;
    void preview(const ControlName&, const std::optional<ControlValue>&);
    const std::vector<Curve>& curves() const { return lines; }
    std::optional<CurveId> selectedCurve() const { return selected; }
    std::optional<std::size_t> selectedTarget() const { return selected ? std::optional{selected->target} : std::nullopt; }
    juce::Rectangle<float> plot() const;
    juce::Point<float> position(float step, float fraction) const;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Drag {
        SlotPosition source;
        std::size_t target;
        int step;
        juce::Point<float> offset;
        std::optional<CurveId> previousTarget;
    };
    std::optional<Drag> drag;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void finishDrag(bool cancel);
    void refresh();
    void playheadMoved() override { repaint(); }
    void selectionChanged() override;
    void shownPlaceChanged() override { refresh(); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void showLegend();

    AppContext& context;
    GridArea& grid;
    std::shared_ptr<const Song> snapshot;
    int place = -1, row = -1;
    std::optional<int> onlyTrack;
    std::vector<Curve> lines;
    std::optional<CurveId> selected;
    juce::ToggleButton allTracks{"All Tracks"};
    juce::TextButton close{"X"}, previous{"<"}, next{">"};
    juce::OwnedArray<juce::TextButton> legend;
    int first = 0;
    juce::VBlankAttachment follow;
};

} // namespace iconsequence
