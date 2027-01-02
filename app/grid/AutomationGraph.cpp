#include "AutomationGraph.h"
#include "../synth/AutomationText.h"
#include "synth/engine/SongAutomation.h"

namespace iconsequence {
namespace {

constexpr int perPage = 4;

float fractionOf(std::size_t target, float value)
{
    if (target < automated::firstOfTracks)
        return static_cast<float>(positionOf(controlInfo(automated::Setting::from(target).control), value));
    if (target >= automated::firstOfEffects) {
        const auto& info = effectControls()[automated::EffectSetting::from(target).control];
        return static_cast<float>((double{value} - info.lowest) / (info.highest - info.lowest));
    }
    if (target != automated::masterVolume && automated::StripSetting::from(target).isSwitch())
        return value;
    return value / 100.0f;
}

using Curve = AutomationGraph::Curve;

void makePath(Curve& curve, const Song& song, int place, std::span<const Slide> slides)
{
    auto& path = curve.path;
    for (const auto& point : curve.points) {
        const auto step = point.slot.step;
        const auto slide = std::ranges::find_if(slides, [&](const Slide& s) {
            return s.control == curve.target && s.toNote.slot == point.slot;
        });
        if (slide != slides.end()) {
            const auto start = slide->ends - stepStartTick(step, song.shuffle);
            const int begin = slide->fromNote && slide->fromNote->place == place ? slide->fromNote->slot.step : 0;
            for (int i = begin; i < step; ++i) {
                const auto tick = static_cast<double>(start + stepStartTick(i, song.shuffle));
                path.emplace_back(static_cast<float>(i), fractionOf(curve.target, slide->valueAt(tick)));
            }
        } else if (!path.empty()) {
            path.emplace_back(static_cast<float>(step), path.back().y);
        }
        path.emplace_back(static_cast<float>(step), point.fraction);
    }
    path.emplace_back(stepCount, path.back().y);
}

std::vector<Curve> curvesIn(const Song& song, int place, int row)
{
    const auto id = song.order.at(static_cast<size_t>(place)).at(row);
    const auto* pattern = id ? song.findPattern(*id) : nullptr;
    if (!pattern || pattern->automation.empty())
        return {};
    std::map<std::size_t, Curve> targets;
    bool glide = false;
    for (const auto& [slot, note] : pattern->automation) {
        glide |= note.glide;
        for (const auto& [key, value] : note.changes) {
            const auto name = ControlName::from(key);
            const auto change = name ? PreparedChange::fromStored(*name, value) : std::nullopt;
            if (!change)
                continue;
            const auto target = change->controlIn(row);
            auto& curve = targets[target];
            if (curve.points.empty()) {
                curve.target = target;
                curve.name = nameWithoutValue(textOf({{name->inRow(row).text(), value}}, song).front());
            }
            const SlotPosition at{slot.track + row * tracksInPattern, slot.step};
            if (!curve.points.empty() && curve.points.back().slot.step == slot.step) {
                if (curve.points.back().slot == at && change->perRow == 0)
                    continue; // Playback takes the own name last.
                curve.points.pop_back();
            }
            curve.points.push_back({at, key, fractionOf(target, change->value)});
        }
    }
    std::vector<Slide> slides;
    if (glide) {
        const std::vector<InstrumentSound> sounds(song.instruments.begin(), song.instruments.end());
        slides = SongAutomation::slidesOf(song, sounds);
        std::erase_if(slides, [place](const Slide& slide) { return slide.toNote.place != place; });
    }
    std::vector<Curve> result;
    for (auto& [target, curve] : targets) {
        const float hue = std::fmod(0.49f + static_cast<float>(result.size()) * 0.618034f, 1.0f);
        curve.colour = juce::Colour::fromHSV(hue, 0.61f, 1.0f, 1.0f);
        makePath(curve, song, place, slides);
        result.push_back(std::move(curve));
    }
    return result;
}

} // namespace

AutomationGraph::AutomationGraph(AppContext& app, GridArea& area)
    : context(app), grid(area), follow(this, [this] {
          if (context.workspace.isPlayHeard() && grid.playheadLine().x())
              repaint();
      })
{
    setTitle("Automation curves");
    close.setTitle("Close automation graph");
    previous.setTitle("Previous automation controls");
    next.setTitle("Next automation controls");
    close.onClick = [this] { onClose(); };
    previous.onClick = [this] { first -= perPage; showLegend(); };
    next.onClick = [this] { first += perPage; showLegend(); };
    for (auto* button : {&close, &previous, &next})
        addAndMakeVisible(button);
    for (int i = 0; i < perPage; ++i) {
        auto* button = legend.add(new juce::TextButton());
        button->onClick = [this, i] {
            selected = lines.at(static_cast<size_t>(first + i)).target;
            showLegend();
        };
        addChildComponent(button);
    }
    context.workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    refresh();
}

AutomationGraph::~AutomationGraph()
{
    context.songChanges.removeChangeListener(this);
    context.workspace.removeListener(this);
}

void AutomationGraph::selectionChanged()
{
    if (row != rowOf(context.workspace.cursor().track))
        refresh();
}

void AutomationGraph::refresh()
{
    const int now = context.workspace.shownPlace();
    const int trackRow = rowOf(context.workspace.cursor().track);
    if (now == place && row == trackRow && snapshot == context.editor.snapshot())
        return;
    place = now;
    row = trackRow;
    snapshot = context.editor.snapshot();
    lines = curvesIn(*snapshot, place, row);
    if (!selected || std::ranges::find(lines, *selected, &Curve::target) == lines.end())
        selected = lines.empty() ? std::nullopt : std::optional{lines.front().target};
    first = std::min(first, std::max(0, static_cast<int>(lines.size()) - 1) / perPage * perPage);
    showLegend();
}

void AutomationGraph::showLegend()
{
    const int count = static_cast<int>(lines.size());
    previous.setVisible(count > perPage);
    next.setVisible(count > perPage);
    previous.setEnabled(first > 0);
    next.setEnabled(first + perPage < count);
    for (int i = 0; i < perPage; ++i) {
        auto& button = *legend[i];
        button.setVisible(first + i < count);
        if (!button.isVisible())
            continue;
        const auto& curve = lines[static_cast<size_t>(first + i)];
        button.setTitle(curve.name);
        button.setButtonText(curve.name);
        button.setTooltip(curve.name);
        const bool active = selected == curve.target;
        button.setColour(juce::TextButton::buttonColourId, active ? curve.colour : juce::Colour{0xff243042});
        button.setColour(juce::TextButton::textColourOffId, active ? juce::Colours::black : curve.colour);
    }
    repaint();
}

void AutomationGraph::resized()
{
    auto strip = getLocalBounds().reduced(4).removeFromTop(31);
    close.setBounds(strip.removeFromRight(36));
    strip.removeFromRight(6);
    next.setBounds(strip.removeFromRight(32));
    previous.setBounds(strip.removeFromLeft(32));
    const int width = strip.getWidth() / perPage;
    for (auto* button : legend)
        button->setBounds(strip.removeFromLeft(width).reduced(3, 0));
}

juce::Rectangle<float> AutomationGraph::plot() const
{
    const auto slots = grid.slotPlaces().allSlots();
    return {slots.getX() - look::size::gap, 47.0f, slots.getWidth(), static_cast<float>(getHeight()) - 59.0f};
}

juce::Point<float> AutomationGraph::position(float step, float fraction) const
{
    const auto area = plot();
    return {area.getX() + step * area.getWidth() / stepCount, area.getBottom() - fraction * area.getHeight()};
}

void AutomationGraph::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour{0xff121924});
    g.setColour(juce::Colours::white);
    const auto area = plot();
    if (lines.empty()) {
        g.drawText("Add a control to an automation note to see its curve.", area, juce::Justification::centred);
    }
    for (int i = 0; !lines.empty() && i <= stepCount; ++i) {
        g.setColour(juce::Colours::white.withAlpha(i % 4 == 0 ? 0.22f : 0.07f));
        g.drawVerticalLine(juce::roundToInt(position(static_cast<float>(i), 0).x), area.getY(), area.getBottom());
    }
    for (int i = 0; !lines.empty() && i <= 100; i += 50) {
        const float y = position(0, static_cast<float>(i) / 100).y;
        g.setColour(juce::Colours::white.withAlpha(0.16f));
        g.drawHorizontalLine(juce::roundToInt(y), area.getX(), area.getRight());
        g.setColour(juce::Colours::lightgrey);
        g.drawText(juce::String(i) + "%", 12, juce::roundToInt(y) - 9, 44, 18, juce::Justification::left);
    }
    for (bool highlight : {false, true}) {
        for (const auto& curve : lines) {
            if (highlight != (curve.target == selected))
                continue;
            g.setColour(curve.colour.withAlpha(highlight ? 1.0f : 0.75f));
            juce::Path path;
            for (const auto& p : curve.path) {
                const auto at = position(p.x, p.y);
                if (&p == &curve.path.front())
                    path.startNewSubPath(at);
                else
                    path.lineTo(at);
            }
            g.strokePath(path, juce::PathStrokeType(highlight ? 3.0f : 1.7f));
            const float diameter = highlight ? 10.0f : 7.0f;
            for (const auto& point : curve.points)
                g.fillEllipse(juce::Rectangle<float>(diameter, diameter).withCentre(
                    position(static_cast<float>(point.slot.step), point.fraction)));
        }
    }
    if (context.workspace.isPlayheadShown()) {
        const float x = grid.playheadLine().x().value_or(grid.slotPlaces().header(context.workspace.playhead().step).getX());
        g.setColour(look::colour::playhead);
        g.drawVerticalLine(juce::roundToInt(x) - look::size::gap, area.getY(), area.getBottom());
    }
}

} // namespace iconsequence
