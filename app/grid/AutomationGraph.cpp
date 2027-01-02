#include "AutomationGraph.h"
#include "core/edit/AutomationCommands.h"
#include "../mixer/EffectSettings.h"
#include "../mixer/VolumeSlider.h"
#include "../synth/AutomationText.h"
#include "synth/engine/SongAutomation.h"

namespace iconsequence {
namespace {

constexpr int perPage = 4;

// Use the pedal's own notches, including its order for lists such as Amp Model.
// A Glide can pass between notches, even when the slider edits whole steps.
struct EffectTravel {
    explicit EffectTravel(const EffectControl& control)
    {
        const auto* slider = mixer::sliderFor(control);
        if (!slider) {
            range = {double(control.lowest), double(control.highest)};
            return;
        }
        range = {0, double(slider->highest - slider->lowest), 1, slider->skew};
        const auto& kinds = mixer::effectKinds();
        auto effect = std::ranges::find_if(kinds, [&](const auto& kind) {
            return control.valueIn(kind.usual).has_value();
        })->usual;
        for (int i = slider->lowest; i <= slider->highest; ++i) {
            slider->write(effect, i);
            values.push_back(*control.valueIn(effect));
        }
        ordered = std::ranges::is_sorted(values);
    }

    double position(double value) const
    {
        if (values.empty())
            return range.convertTo0to1(value);
        if (!ordered) {
            const auto index = std::ranges::find(values, value) - values.begin();
            return range.convertTo0to1(static_cast<double>(index));
        }
        const auto next = std::ranges::lower_bound(values, value);
        if (next == values.begin())
            return 0;
        if (next == values.end())
            return 1;
        const double part = (value - next[-1]) / (*next - next[-1]);
        return range.convertTo0to1(static_cast<double>(next - values.begin() - 1) + part);
    }

    int valueAt(double fraction) const
    {
        const auto notch = static_cast<int>(std::lround(range.convertFrom0to1(fraction)));
        return values.empty() ? notch : values[static_cast<size_t>(notch)];
    }

    juce::NormalisableRange<double> range;
    std::vector<int> values;
    bool ordered = true;
};

const EffectTravel& effectTravel(std::size_t index)
{
    static const auto scales = [] {
        std::vector<EffectTravel> result;
        for (const auto& control : effectControls())
            result.emplace_back(control);
        return result;
    }();
    return scales[index];
}

juce::NormalisableRange<double> stripRange(std::size_t target)
{
    if (target == automated::masterVolume ||
        automated::StripSetting::from(target).control == automated::TrackControl::volume)
        return mixer::VolumeSlider::squareLaw();
    return {0, automated::StripSetting::from(target).isSwitch() ? 1.0 : 100.0};
}

float fractionOf(std::size_t target, float value)
{
    if (target < automated::firstOfTracks)
        return static_cast<float>(positionOf(controlInfo(automated::Setting::from(target).control), value));
    if (target >= automated::firstOfEffects)
        return static_cast<float>(effectTravel(automated::EffectSetting::from(target).control).position(value));
    return static_cast<float>(stripRange(target).convertTo0to1(value));
}

int graphStep(juce::Rectangle<float> area, float x)
{
    return std::clamp(juce::roundToInt((x - area.getX()) * stepCount / area.getWidth()), 0, stepCount - 1);
}

ControlValue graphValue(std::size_t target, juce::Rectangle<float> area, float y)
{
    const float fraction = std::clamp((area.getBottom() - y) / area.getHeight(), 0.0f, 1.0f);
    if (target < automated::firstOfTracks) {
        const auto& info = controlInfo(automated::Setting::from(target).control);
        return toStore(info, valueAt(info, fraction));
    }
    if (target >= automated::firstOfEffects) {
        const auto index = automated::EffectSetting::from(target).control;
        return effectControls()[index].stored(effectTravel(index).valueAt(fraction));
    }
    return automated::toStore(target, static_cast<float>(std::round(stripRange(target).convertFrom0to1(fraction))));
}

using Curve = AutomationGraph::Curve;

juce::Colour curveColour(size_t index)
{
    const float hue = std::fmod(0.49f + static_cast<float>(index) * 0.618034f, 1.0f);
    return juce::Colour::fromHSV(hue, 0.61f, 1.0f, 1.0f);
}

void makePath(Curve& curve, const Song& song, int place, std::span<const Slide> slides)
{
    auto& path = curve.path;
    const auto outgoing = std::ranges::find_if(slides, [&](const Slide& s) {
        return s.control == curve.target && s.toNote.place > place && s.fromNote && s.fromNote->place == place;
    });
    for (const auto& point : curve.points) {
        const auto step = point.slot.step;
        const auto slide = std::ranges::find_if(slides, [&](const Slide& s) {
            return s.control == curve.target && s.toNote.place == place && s.toNote.slot == point.slot;
        });
        if (slide != slides.end()) {
            const auto start = slide->ends - stepStartTick(step, song.shuffle);
            const int begin = slide->fromNote && slide->fromNote->place == place ? slide->fromNote->slot.step : 0;
            if (!path.empty() && path.back().x < static_cast<float>(begin))
                path.emplace_back(static_cast<float>(begin), path.back().y);
            for (int i = begin; i < step; ++i) {
                const auto tick = static_cast<double>(start + stepStartTick(i, song.shuffle));
                path.emplace_back(static_cast<float>(i), fractionOf(curve.target, slide->valueAt(tick)));
            }
        } else if (!path.empty()) {
            path.emplace_back(static_cast<float>(step), path.back().y);
        }
        path.emplace_back(static_cast<float>(step), point.fraction);

        // A break can leave editable points after the last one playback reaches.
        if (outgoing == slides.end() || outgoing->fromNote->slot != point.slot)
            continue;
        const auto start = outgoing->begins - stepStartTick(step, song.shuffle);
        const int end = playedStepCount(song, song.order.at(static_cast<size_t>(place)));
        for (int i = step + 1; i <= end; ++i) {
            const auto tick = static_cast<double>(start + stepStartTick(i, song.shuffle));
            path.emplace_back(static_cast<float>(i), fractionOf(curve.target, outgoing->valueAt(tick)));
        }
    }
    if (path.back().x < stepCount)
        path.emplace_back(static_cast<float>(stepCount), path.back().y);
}

std::vector<Curve> curvesIn(const Song& song, int place, int row)
{
    const auto id = song.order.at(static_cast<size_t>(place)).at(row);
    const auto* pattern = id ? song.findPattern(*id) : nullptr;
    if (!pattern || pattern->automation.empty())
        return {};
    std::map<AutomationGraph::CurveId, Curve> targets;
    bool glide = false;
    for (const auto& [slot, note] : pattern->automation) {
        glide |= note.glide;
        for (const auto& [key, value] : note.changes) {
            const auto name = ControlName::from(key);
            const auto change = name ? PreparedChange::fromStored(*name, value) : std::nullopt;
            if (!change)
                continue;
            const auto target = change->controlIn(row);
            const SlotPosition at{slot.track + row * tracksInPattern, slot.step};
            auto& curve = targets[{at.track, target}];
            if (curve.points.empty()) {
                curve.track = at.track;
                curve.target = target;
                const auto control = nameWithoutValue(textOf({{name->inRow(row).text(), value}}, song).front());
                curve.name = "T" + juce::String(at.track + 1) + " · " + control;
            }
            if (!curve.points.empty() && curve.points.back().slot.step == slot.step) {
                if (change->perRow == 0)
                    continue; // Playback takes the own name last.
                curve.points.pop_back();
            }
            curve.points.push_back({at, key, fractionOf(target, change->value)});
        }
    }
    std::vector<Slide> slides;
    if (glide || place + 1 < std::ssize(song.order)) {
        const std::vector<InstrumentSound> sounds(song.instruments.begin(), song.instruments.end());
        slides = SongAutomation::slidesOf(song, sounds);
        std::erase_if(slides, [place](const Slide& slide) {
            return slide.toNote.place != place && (!slide.fromNote || slide.fromNote->place != place);
        });
    }
    std::vector<Curve> result;
    for (auto& [target, curve] : targets) {
        curve.colour = curveColour(result.size());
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
    setWantsKeyboardFocus(true);
    setTitle("Automation curves");
    allTracks.setTitle("All Tracks");
    allTracks.onClick = [this] { refresh(); };
    addAndMakeVisible(allTracks);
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
            selected = lines.at(static_cast<size_t>(first + i)).id();
            showLegend();
            if (onReveal)
                onReveal(selected->target);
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
    finishDrag(true);
}

void AutomationGraph::selectionChanged()
{
    const auto track = context.workspace.cursor().track;
    if (row != rowOf(track) || (onlyTrack && *onlyTrack != track))
        refresh();
    else
        repaint();
}

void AutomationGraph::refresh()
{
    const int now = context.workspace.shownPlace();
    const int track = context.workspace.cursor().track;
    const int trackRow = rowOf(track);
    const auto filter = allTracks.getToggleState() ? std::nullopt : std::optional{track};
    if (now == place && row == trackRow && onlyTrack == filter && snapshot == context.editor.snapshot())
        return;
    place = now;
    row = trackRow;
    onlyTrack = filter;
    snapshot = context.editor.snapshot();
    lines = curvesIn(*snapshot, place, row);
    if (onlyTrack)
        std::erase_if(lines, [track](const Curve& curve) { return curve.id().track != track; });
    if (selected && onlyTrack)
        selected->track = track;
    auto active = selected ? std::ranges::find(lines, *selected, &Curve::id) : lines.end();
    if (active == lines.end()) {
        active = lines.begin();
        selected = lines.empty() ? std::nullopt : std::optional{active->id()};
    }
    first = static_cast<int>(active - lines.begin()) / perPage * perPage;
    showLegend();
}

void AutomationGraph::preview(const ControlName& name, const std::optional<ControlValue>& value)
{
    if (!value || context.workspace.side() != PatternSide::automation)
        return;
    const auto change = PreparedChange::fromStored(name, *value);
    if (!change)
        return;
    refresh();
    const int track = context.workspace.cursor().track;
    selected = CurveId{track, change->controlIn(row)};
    if (!lines.empty() && lines.back().points.empty())
        lines.pop_back();
    const auto existing = std::ranges::find(lines, *selected, &Curve::id);
    first = static_cast<int>(existing - lines.begin()) / perPage * perPage;
    if (existing == lines.end()) {
        const auto fraction = fractionOf(selected->target, change->value);
        const auto label = nameWithoutValue(textOf({{name.text(), *value}}, *snapshot).front());
        lines.push_back({track, selected->target, "T" + juce::String(track + 1) + " · " + label,
                         curveColour(lines.size()), {}, {{0, fraction}, {stepCount, fraction}}});
    }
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
        const bool active = selected == curve.id();
        button.setColour(juce::TextButton::buttonColourId, active ? curve.colour : juce::Colour{0xff243042});
        button.setColour(juce::TextButton::textColourOffId, active ? juce::Colours::black : curve.colour);
    }
    repaint();
}

void AutomationGraph::resized()
{
    auto strip = getLocalBounds().reduced(4).removeFromTop(31);
    allTracks.setBounds(strip.removeFromLeft(118));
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

void AutomationGraph::mouseDown(const juce::MouseEvent& event)
{
    if (!event.mods.isLeftButtonDown() || event.getNumberOfClicks() > 1 || context.workspace.isDragging())
        return;
    refresh();
    float closest = 8.0f;
    for (const auto& curve : lines)
        for (const auto& point : curve.points) {
            const auto at = position(static_cast<float>(point.slot.step), point.fraction);
            const float distance = event.position.getDistanceFrom(at);
            if (distance < closest || (distance == closest && selected == curve.id())) {
                closest = distance;
                drag = Drag{point.slot, curve.target, point.slot.step, at - event.position, selected};
            }
        }
    if (!drag)
        return;
    context.workspace.select(SlotRect::single(drag->source));
    context.workspace.setDragging(true, this);
    context.workspace.hold(this);
}

void AutomationGraph::mouseDrag(const juce::MouseEvent& event)
{
    if (!drag || !event.mouseWasDraggedSinceMouseDown() || plot().isEmpty())
        return;
    auto& workspace = context.workspace;
    if (!workspace.isHeld(this)) {
        finishDrag(false);
        return;
    }
    const CurveId id{drag->source.track, drag->target};
    if (selected != id) {
        selected = id;
        showLegend();
    }
    const auto at = event.position + drag->offset;
    const int step = graphStep(plot(), at.x);
    // Restore any point we crossed, including an earlier value of this same control.
    if (step != drag->step)
        workspace.takeBackSlider(this);
    const auto target = drag->target;
    const SlotPosition destination{drag->source.track, step};
    const auto value = graphValue(target, plot(), at.y);
    if (workspace.change(setAutomationPoint(place, destination, automated::nameOf(target), value,
            step == drag->step ? step : drag->source.step), this))
        drag->step = step;
    else
        drag->step = drag->source.step;
    workspace.select(SlotRect::single({drag->source.track, drag->step}));
    refresh();
}

void AutomationGraph::mouseUp(const juce::MouseEvent& event)
{
    mouseDrag(event);
    finishDrag(false);
}

void AutomationGraph::finishDrag(bool cancel)
{
    if (!drag)
        return;
    if (cancel)
        selected = drag->previousTarget;
    const auto source = drag->source;
    drag.reset();
    if (cancel) {
        context.workspace.takeBackSlider(this);
        context.workspace.select(SlotRect::single(source));
    } else
        context.workspace.letGoOfSlider(this);
    context.workspace.setDragging(false);
}

bool AutomationGraph::keyPressed(const juce::KeyPress& key)
{
    if (!drag || !key.isKeyCode(juce::KeyPress::escapeKey))
        return false;
    finishDrag(true);
    refresh();
    showLegend();
    return true;
}

void AutomationGraph::mouseDoubleClick(const juce::MouseEvent& event)
{
    refresh();
    const auto area = plot();
    if (!event.mods.isLeftButtonDown() || !selected || area.isEmpty() || !area.expanded(0, 1).contains(event.position))
        return;
    const int step = graphStep(area, event.position.x);
    const SlotPosition destination{selected->track, step};
    context.workspace.change(setAutomationPoint(place, destination, automated::nameOf(selected->target),
        graphValue(selected->target, area, event.position.y)));
    refresh();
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
            if (highlight != (curve.id() == selected))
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
    for (const auto& curve : lines) {
        for (const auto& point : curve.points) {
            if (!context.workspace.selection().contains(point.slot))
                continue;
            const auto at = position(static_cast<float>(point.slot.step), point.fraction);
            const auto ring = juce::Rectangle<float>(16, 16).withCentre(at);
            g.setColour(juce::Colours::black);
            g.drawEllipse(ring, 4.0f);
            g.setColour(juce::Colours::white);
            g.drawEllipse(ring, 2.0f);
        }
    }
    if (context.workspace.isPlayheadShown()) {
        const float x = grid.playheadLine().x().value_or(grid.slotPlaces().header(context.workspace.playhead().step).getX());
        g.setColour(look::colour::playhead);
        g.drawVerticalLine(juce::roundToInt(x) - look::size::gap, area.getY(), area.getBottom());
    }
}

} // namespace iconsequence
