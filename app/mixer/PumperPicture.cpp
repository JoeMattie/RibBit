#include "PumperPicture.h"
#include "PlaceOfEffect.h"
#include "synth/mix/PumperEffect.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
namespace pumperCurveUi {
const juce::Colour cyan{0xff3ee8f6};
const juce::Colour playheadYellow{0xfff2dc78};
const juce::Colour dryBarColour{0xff526b75};

constexpr int topBarHeight = 26;
constexpr int plotLeftMargin = 36;
constexpr int plotRightMargin = 16;
constexpr int xAxisRowHeight = 14;
constexpr int footerRowHeight = 16;
constexpr int pillHeight = 20;
constexpr int pillGap = 5;
constexpr int statusPillWidth = 98;
constexpr int shapeLabelWidth = 42;
constexpr float pointHitRadius = 11.0f;
constexpr float lineHitDistance = 18.0f;

int percentOf(double value)
{
    return std::clamp(juce::roundToInt(value * 100.0), 0, 100);
}

double wrapShare(double share)
{
    return share - std::floor(share);
}
} // namespace pumperCurveUi
} // namespace

PumperPicture::PillButton::PillButton(const juce::String& label, const juce::String& title,
                                      const juce::String& tooltip, bool highlightWhenToggled)
    : Button(title), text(label), highlightActive(highlightWhenToggled)
{
    setTitle(title);
    setTooltip(tooltip);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setToggleable(highlightWhenToggled);
}

void PumperPicture::PillButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    constexpr float corner = 4.0f;
    const bool isLit = highlightActive && getToggleState();
    const bool active = isEnabled();

    juce::Colour fill = look::colour::control;
    juce::Colour border = look::colour::divider;
    juce::Colour ink = active ? look::colour::text : look::colour::textQuiet;
    if (isLit) {
        fill = pumperCurveUi::cyan.withAlpha(isPressed ? 0.34f : isHovered ? 0.28f : 0.22f);
        border = pumperCurveUi::cyan;
        ink = pumperCurveUi::cyan.interpolatedWith(juce::Colours::white, 0.35f);
    } else if (isPressed && active) {
        fill = look::colour::control.brighter(0.18f);
        border = look::colour::textQuiet;
    } else if (isHovered && active) {
        fill = look::colour::control.brighter(0.10f);
        border = look::colour::textQuiet;
    }

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, corner);
    g.setColour(border);
    g.drawRoundedRectangle(bounds, corner, 1.0f);
    g.setColour(ink);
    g.setFont(isLit ? look::font::label().boldened() : look::font::label());
    g.drawText(text, getLocalBounds(), juce::Justification::centred, false);

    if (hasKeyboardFocus(false)) {
        g.setColour(look::colour::focus);
        g.drawRoundedRectangle(bounds.reduced(1.0f), corner, look::size::focusRing);
    }
}

PumperPicture::PumperPicture()
{
    setTitle("Dolphin Jumper own curve");
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::NormalCursor);

    smooth.onClick = [this] { applyPresetShape(smoothPumperCurve()); };
    tight.onClick = [this] { applyPresetShape(tightPumperCurve()); };
    doubled.onClick = [this] { applyPresetShape(doublePumperCurve()); };
    useSliders.onClick = [this] {
        beforeEdit();
        if (pumper.customCurve)
            onEditCurve(std::nullopt, false);
    };
    closeBtn.onClick = [this] { onClose(); };

    for (auto* button : {&smooth, &tight, &doubled, &useSliders, &closeBtn})
        addAndMakeVisible(button);
    updateButtonStates();
}

void PumperPicture::setPlace(int place)
{
    if (std::exchange(effectPlace, place) != place)
        repaint();
}

void PumperPicture::show(const Pumper& shown)
{
    const bool changed = pumper != shown;
    pumper = shown;
    sliderPreview = curveFromSliders(pumper);
    updateButtonStates();
    if (changed)
        repaint();
}

void PumperPicture::showRound(const HeardRound::Picture& picture)
{
    if (std::exchange(round, picture) != picture)
        repaint(plotArea().getSmallestIntegerContainer().expanded(2));
}

void PumperPicture::forgetInput()
{
    if (!draggedIndex)
        return;
    const bool wasDragged = hasDragged;
    draggedIndex.reset();
    hasDragged = false;
    if (wasDragged)
        onEndDrag();
    repaint();
}

PumperCurve PumperPicture::curveFromSliders(const Pumper& source)
{
    const PumperDuck duck{
        static_cast<double>(source.attack.value()) / 100.0,
        static_cast<double>(source.hold.value()) / 100.0,
        static_cast<double>(source.release.value()) / 100.0,
        static_cast<double>(source.shape.value()) / 100.0,
        0.0,
        nullptr,
    };
    constexpr double shortest = 0.005;
    const auto sample = [&](int xPercent) -> PumperCurvePoint {
        const double open = opennessInRound(duck, static_cast<double>(xPercent) / 100.0, shortest);
        return {PumperCurveX{xPercent}, PumperCurveY{pumperCurveUi::percentOf(open)}};
    };
    const int holdEnd = std::clamp(source.hold.value(), 0, 96);
    const int releaseLen = std::max(1, source.release.value());
    const int relEnd = std::clamp(holdEnd + releaseLen, holdEnd + 1, 99);
    const std::array candidates{0, holdEnd, holdEnd + releaseLen / 3, holdEnd + (2 * releaseLen) / 3, relEnd, 100};

    std::array<PumperCurvePoint, pumperCurveMaxPoints> pts{};
    std::size_t count = 0;
    for (const int x : candidates) {
        const int clamped = std::clamp(x, 0, 100);
        if (count > 0 && clamped <= pts[count - 1].x.value())
            continue;
        if (count + 1 == pumperCurveMaxPoints && clamped < 100)
            continue;
        pts[count++] = sample(clamped);
    }
    if (count == 0 || pts[count - 1].x.value() != 100) {
        const int endY = pumperCurveUi::percentOf(opennessInRound(duck, 0.999, shortest));
        if (count < pumperCurveMaxPoints)
            pts[count++] = {PumperCurveX{100}, PumperCurveY{endY}};
        else
            pts[count - 1] = {PumperCurveX{100}, PumperCurveY{endY}};
    }
    return pumperCurveFrom(std::span<const PumperCurvePoint>(pts).first(count));
}

const PumperCurve& PumperPicture::displayedPoints() const
{
    if (draggedIndex)
        return workingCurve;
    return pumper.customCurve ? *pumper.customCurve : sliderPreview;
}

juce::Rectangle<float> PumperPicture::plotArea() const
{
    const auto bounds = getLocalBounds();
    const int top = pumperCurveUi::topBarHeight + 2;
    const int bottom = std::max(top + 24, bounds.getHeight() - pumperCurveUi::xAxisRowHeight - pumperCurveUi::footerRowHeight);
    return juce::Rectangle<float>::leftTopRightBottom(
        static_cast<float>(pumperCurveUi::plotLeftMargin), static_cast<float>(top),
        static_cast<float>(std::max(pumperCurveUi::plotLeftMargin + 40, bounds.getWidth() - pumperCurveUi::plotRightMargin)),
        static_cast<float>(bottom));
}

float PumperPicture::screenX(double share) const
{
    const auto plot = plotArea();
    return plot.getX() + static_cast<float>(std::clamp(share, 0.0, 1.0)) * plot.getWidth();
}

float PumperPicture::screenY(double openness) const
{
    const auto plot = plotArea();
    return plot.getBottom() - static_cast<float>(std::clamp(openness, 0.0, 1.0)) * plot.getHeight();
}

juce::Point<float> PumperPicture::pointPosition(PumperCurvePoint point) const
{
    return {screenX(static_cast<double>(point.x.value()) / 100.0),
            screenY(static_cast<double>(point.y.value()) / 100.0)};
}

std::optional<int> PumperPicture::pointAt(juce::Point<float> position) const
{
    const auto pts = displayedPoints().active();
    std::optional<int> best;
    float bestDistance = pumperCurveUi::pointHitRadius;
    for (std::size_t i = 0; i < pts.size(); ++i) {
        const float dist = pointPosition(pts[i]).getDistanceFrom(position);
        if (dist <= bestDistance) {
            bestDistance = dist;
            best = static_cast<int>(i);
        }
    }
    return best;
}

double PumperPicture::opennessForDisplay(double share) const
{
    if (draggedIndex)
        return evaluatePumperCurve(workingCurve, share);
    if (pumper.customCurve)
        return evaluatePumperCurve(*pumper.customCurve, share);
    const PumperDuck duck{
        static_cast<double>(pumper.attack.value()) / 100.0,
        static_cast<double>(pumper.hold.value()) / 100.0,
        static_cast<double>(pumper.release.value()) / 100.0,
        static_cast<double>(pumper.shape.value()) / 100.0,
        0.0,
        nullptr,
    };
    return opennessInRound(duck, share, 0.005);
}

void PumperPicture::updateButtonStates()
{
    const bool isCustom = pumper.customCurve.has_value();
    smooth.setToggleState(isCustom && *pumper.customCurve == smoothPumperCurve(), juce::dontSendNotification);
    tight.setToggleState(isCustom && *pumper.customCurve == tightPumperCurve(), juce::dontSendNotification);
    doubled.setToggleState(isCustom && *pumper.customCurve == doublePumperCurve(), juce::dontSendNotification);
    useSliders.setEnabled(isCustom);
}

void PumperPicture::applyPresetShape(const PumperCurve& shape)
{
    beforeEdit();
    if (pumper.customCurve != shape)
        onEditCurve(shape, false);
}

void PumperPicture::resized()
{
    const int y = (pumperCurveUi::topBarHeight - pumperCurveUi::pillHeight) / 2;
    int right = getWidth() - 8;
    const auto placeRight = [&](juce::Component& control, int width) {
        right -= width;
        control.setBounds(right, y, width, pumperCurveUi::pillHeight);
        right -= pumperCurveUi::pillGap;
    };
    placeRight(closeBtn, 24);
    placeRight(useSliders, 78);
    placeRight(doubled, 54);
    placeRight(tight, 46);
    placeRight(smooth, 56);
}

void PumperPicture::mouseMove(const juce::MouseEvent& event)
{
    const auto found = pointAt(event.position);
    if (std::exchange(hoveredIndex, found) != found) {
        setMouseCursor(found ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void PumperPicture::mouseExit(const juce::MouseEvent&)
{
    if (hoveredIndex) {
        hoveredIndex.reset();
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void PumperPicture::mouseDown(const juce::MouseEvent& event)
{
    beforeEdit();
    const auto hit = pointAt(event.position);
    if (event.mods.isPopupMenu()) {
        if (!hit)
            return;
        PumperCurve curve = pumper.customCurve.value_or(curveFromSliders(pumper));
        const int idx = *hit;
        if (idx <= 0 || idx >= static_cast<int>(curve.count) - 1 || curve.count <= pumperCurveMinPoints)
            return;
        std::array<PumperCurvePoint, pumperCurveMaxPoints> remaining{};
        std::size_t out = 0;
        for (int i = 0; i < static_cast<int>(curve.count); ++i)
            if (i != idx)
                remaining[out++] = curve.points[static_cast<std::size_t>(i)];
        onEditCurve(pumperCurveFrom(std::span<const PumperCurvePoint>(remaining).first(out)), false);
        return;
    }
    if (!hit)
        return;
    dragStartCurve = pumper.customCurve;
    workingCurve = pumper.customCurve.value_or(curveFromSliders(pumper));
    draggedIndex = *hit;
    hoveredIndex = *hit;
    hasDragged = false;
    setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    repaint();
}

void PumperPicture::mouseDrag(const juce::MouseEvent& event)
{
    if (!draggedIndex || event.mods.isPopupMenu())
        return;
    const int idx = *draggedIndex;
    const int last = static_cast<int>(workingCurve.count) - 1;
    if (idx < 0 || idx > last)
        return;

    const auto plot = plotArea();
    const double rawX = (static_cast<double>(event.position.x) - plot.getX()) / std::max(1.0f, plot.getWidth());
    const double rawY = 1.0 - (static_cast<double>(event.position.y) - plot.getY()) / std::max(1.0f, plot.getHeight());

    int x = 0;
    if (idx == 0) {
        x = 0;
    } else if (idx == last) {
        x = 100;
    } else {
        const int low = workingCurve.points[static_cast<std::size_t>(idx - 1)].x.value() + 1;
        const int high = workingCurve.points[static_cast<std::size_t>(idx + 1)].x.value() - 1;
        x = low <= high ? std::clamp(pumperCurveUi::percentOf(rawX), low, high) : low;
    }
    const int y = pumperCurveUi::percentOf(rawY);
    const PumperCurvePoint moved{PumperCurveX{x}, PumperCurveY{y}};
    if (workingCurve.points[static_cast<std::size_t>(idx)] == moved && hasDragged)
        return;
    workingCurve.points[static_cast<std::size_t>(idx)] = moved;
    hasDragged = true;
    onEditCurve(workingCurve, true);
    repaint();
}

void PumperPicture::mouseUp(const juce::MouseEvent&)
{
    if (!draggedIndex)
        return;
    const bool wasDragged = hasDragged;
    draggedIndex.reset();
    hasDragged = false;
    if (wasDragged)
        onEndDrag();
    repaint();
}

void PumperPicture::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
        return;
    beforeEdit();
    const auto plot = plotArea();
    if (!plot.expanded(4.0f).contains(event.position) || pointAt(event.position).has_value())
        return;

    const double share =
        std::clamp((static_cast<double>(event.position.x) - plot.getX()) / std::max(1.0f, plot.getWidth()), 0.0, 1.0);
    const double curveOpen = opennessForDisplay(share);
    if (std::abs(event.position.y - screenY(curveOpen)) > pumperCurveUi::lineHitDistance)
        return;

    PumperCurve curve = pumper.customCurve.value_or(curveFromSliders(pumper));
    if (curve.count >= pumperCurveMaxPoints)
        return;

    const auto isTaken = [&](int candidate) {
        for (const auto& pt : curve.active())
            if (pt.x.value() == candidate)
                return true;
        return false;
    };
    const int wantedX = std::clamp(pumperCurveUi::percentOf(share), 1, 99);
    int chosenX = -1;
    for (int delta = 0; delta < 99; ++delta) {
        if (wantedX + delta <= 99 && !isTaken(wantedX + delta)) {
            chosenX = wantedX + delta;
            break;
        }
        if (delta > 0 && wantedX - delta >= 1 && !isTaken(wantedX - delta)) {
            chosenX = wantedX - delta;
            break;
        }
    }
    if (chosenX < 0)
        return;

    const int chosenY = pumperCurveUi::percentOf(evaluatePumperCurve(curve, static_cast<double>(chosenX) / 100.0));
    std::array<PumperCurvePoint, pumperCurveMaxPoints> updated = curve.points;
    updated[curve.count] = {PumperCurveX{chosenX}, PumperCurveY{chosenY}};
    onEditCurve(pumperCurveFrom(std::span<const PumperCurvePoint>(updated).first(static_cast<std::size_t>(curve.count) + 1)),
                false);
}

bool PumperPicture::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && draggedIndex) {
        const bool wasDragged = hasDragged;
        const auto prior = dragStartCurve;
        draggedIndex.reset();
        hasDragged = false;
        if (wasDragged) {
            onEditCurve(prior, true);
            onEndDrag();
        }
        repaint();
        return true;
    }
    return false;
}

void PumperPicture::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::panel);
    paintHeader(g);
    paintGrid(g);
    paintWaveform(g);
    paintCurve(g);
    paintPlayhead(g);
    paintPoints(g);
    paintFooter(g);
}

void PumperPicture::paintHeader(juce::Graphics& g) const
{
    const int y = (pumperCurveUi::topBarHeight - pumperCurveUi::pillHeight) / 2;
    const int shapeLabelX = smooth.getX() - pumperCurveUi::pillGap - pumperCurveUi::shapeLabelWidth;
    const int statusPillX = shapeLabelX - pumperCurveUi::pillGap - pumperCurveUi::statusPillWidth;

    const juce::Rectangle<int> titleArea{10, 0, std::max(40, statusPillX - 18), pumperCurveUi::topBarHeight};
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    const juce::String title = shortNameOfPlace(effectPlace) + "  Dolphin Jumper (Pumper) " +
                               juce::String::charToString(0x2014) + " Own Curve";
    g.drawFittedText(title, titleArea, juce::Justification::centredLeft, 1, 0.85f);

    const bool isCustom = pumper.customCurve.has_value();
    const juce::Rectangle<float> pill{static_cast<float>(statusPillX), static_cast<float>(y),
                                      static_cast<float>(pumperCurveUi::statusPillWidth),
                                      static_cast<float>(pumperCurveUi::pillHeight)};
    g.setColour(isCustom ? pumperCurveUi::cyan.withAlpha(0.20f) : look::colour::control);
    g.fillRoundedRectangle(pill, 4.0f);
    g.setColour(isCustom ? pumperCurveUi::cyan : look::colour::divider);
    g.drawRoundedRectangle(pill.reduced(0.5f), 4.0f, 1.0f);
    g.setColour(isCustom ? pumperCurveUi::cyan.interpolatedWith(juce::Colours::white, 0.3f) : look::colour::textQuiet);
    g.setFont(isCustom ? look::font::label().boldened() : look::font::label());
    g.drawText(isCustom ? "Own curve: On" : "Own curve: Off", pill.toNearestInt(), juce::Justification::centred, false);

    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawText("Shape:",
               juce::Rectangle<int>{shapeLabelX, y, pumperCurveUi::shapeLabelWidth, pumperCurveUi::pillHeight},
               juce::Justification::centredRight, false);
}

void PumperPicture::paintGrid(juce::Graphics& g) const
{
    const auto plot = plotArea();
    g.setColour(look::fixed::meterGround);
    g.fillRect(plot);

    g.setColour(look::fixed::meterMark.withAlpha(0.10f));
    for (const int percent : {0, 25, 50, 75, 100}) {
        const double share = static_cast<double>(percent) / 100.0;
        g.fillRect(plot.withY(screenY(share)).withHeight(1.0f));
        g.fillRect(plot.withX(screenX(share)).withWidth(1.0f));
    }

    g.setColour(look::colour::divider);
    g.drawRect(plot, 1.0f);

    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::tiny());
    for (const int percent : {0, 25, 50, 75, 100}) {
        const double share = static_cast<double>(percent) / 100.0;
        const float y = screenY(share);
        g.drawText(juce::String(percent) + "%",
                   juce::Rectangle<int>{0, juce::roundToInt(y) - 6, pumperCurveUi::plotLeftMargin - 5, 12},
                   juce::Justification::centredRight, false);
        const int x = juce::roundToInt(screenX(share));
        const auto justify = percent == 0     ? juce::Justification::centredLeft
                             : percent == 100 ? juce::Justification::centredRight
                                              : juce::Justification::centred;
        const int labelX = percent == 0 ? x : percent == 100 ? x - 34 : x - 17;
        g.drawText(juce::String(percent) + "%",
                   juce::Rectangle<int>{labelX, juce::roundToInt(plot.getBottom()) + 1, 34,
                                        pumperCurveUi::xAxisRowHeight - 1},
                   justify, false);
    }
}

void PumperPicture::paintWaveform(juce::Graphics& g) const
{
    const auto plot = plotArea();
    const juce::Graphics::ScopedSaveState clip{g};
    g.reduceClipRegion(plot.toNearestInt());

    const float midY = plot.getCentreY();
    const float maxHalf = plot.getHeight() * 0.44f;
    const float depth = static_cast<float>(pumper.depth.value()) / 100.0f;
    const double shift = static_cast<double>(pumper.shift.value()) / 100.0;
    const int count = WatchedRound::pointCount;
    constexpr float stride = 3.0f;
    constexpr float barW = 1.5f;
    const int bars = std::max(count, juce::roundToInt(plot.getWidth() / stride));

    for (int i = 0; i < bars; ++i) {
        const double share = (static_cast<double>(i) + 0.5) / bars;
        const double beatPos = pumperCurveUi::wrapShare(share + shift) * count;
        const int bin0 = static_cast<int>(std::floor(beatPos)) % count;
        const int bin1 = (bin0 + 1) % count;
        const float frac = static_cast<float>(beatPos - std::floor(beatPos));
        const float loud = std::clamp(
            std::lerp(round.loudness[static_cast<std::size_t>(bin0)], round.loudness[static_cast<std::size_t>(bin1)], frac),
            0.0f, 1.0f);
        if (loud <= 0.005f)
            continue;
        const float x = plot.getX() + static_cast<float>(share) * plot.getWidth() - barW * 0.5f;
        const float dryHalf = loud * maxHalf;
        g.setColour(pumperCurveUi::dryBarColour.withAlpha(0.30f));
        g.fillRect(x, midY - dryHalf, barW, 2.0f * dryHalf);

        const float open = static_cast<float>(opennessForDisplay(share));
        const float gain = pumper.isOn ? (1.0f - depth * (1.0f - open)) : 1.0f;
        const float wetHalf = dryHalf * gain;
        g.setColour(pumperCurveUi::cyan.withAlpha(pumper.isOn ? 0.36f : 0.16f));
        g.fillRect(x, midY - wetHalf, barW, 2.0f * wetHalf);
    }
}

void PumperPicture::paintCurve(juce::Graphics& g) const
{
    const auto plot = plotArea();
    const juce::Graphics::ScopedSaveState clip{g};
    g.reduceClipRegion(plot.toNearestInt());

    juce::Path line;
    const bool isCustom = draggedIndex.has_value() || pumper.customCurve.has_value();
    if (isCustom) {
        const auto pts = displayedPoints().active();
        if (pts.empty())
            return;
        line.startNewSubPath(pointPosition(pts.front()));
        for (std::size_t i = 1; i < pts.size(); ++i)
            line.lineTo(pointPosition(pts[i]));
    } else {
        const int steps = std::max(48, juce::roundToInt(plot.getWidth() / 2.0f));
        for (int s = 0; s <= steps; ++s) {
            const double share = static_cast<double>(s) / steps;
            const juce::Point<float> p{screenX(share), screenY(opennessForDisplay(share))};
            if (s == 0)
                line.startNewSubPath(p);
            else
                line.lineTo(p);
        }
    }

    juce::Path area = line;
    area.lineTo(plot.getRight(), plot.getBottom());
    area.lineTo(plot.getX(), plot.getBottom());
    area.closeSubPath();

    const float alphaScale = pumper.isOn ? (isCustom ? 1.0f : 0.72f) : 0.40f;
    g.setGradientFill(juce::ColourGradient{pumperCurveUi::cyan.withAlpha(0.18f * alphaScale), plot.getX(), plot.getY(),
                                           pumperCurveUi::cyan.withAlpha(0.02f * alphaScale), plot.getX(),
                                           plot.getBottom(), false});
    g.fillPath(area);

    g.setColour(pumperCurveUi::cyan.withAlpha(0.24f * alphaScale));
    g.strokePath(line, juce::PathStrokeType{4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
    g.setColour(pumperCurveUi::cyan.withAlpha(alphaScale));
    g.strokePath(line, juce::PathStrokeType{2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
}

void PumperPicture::paintPlayhead(juce::Graphics& g) const
{
    if (!round.share)
        return;
    const auto plot = plotArea();
    const double shift = static_cast<double>(pumper.shift.value()) / 100.0;
    const double phase = pumperCurveUi::wrapShare(static_cast<double>(*round.share) - shift);
    const float x = screenX(phase);

    g.setColour(pumperCurveUi::playheadYellow.withAlpha(pumper.isOn ? 0.90f : 0.45f));
    g.fillRect(x - 0.75f, plot.getY(), 1.5f, plot.getHeight());
    juce::Path marker;
    marker.addTriangle(x - 4.0f, plot.getY(), x + 4.0f, plot.getY(), x, plot.getY() + 5.5f);
    g.fillPath(marker);
}

void PumperPicture::paintPoints(juce::Graphics& g) const
{
    const auto pts = displayedPoints().active();
    const bool isCustom = draggedIndex.has_value() || pumper.customCurve.has_value();
    const float baseAlpha = pumper.isOn ? (isCustom ? 1.0f : 0.65f) : 0.40f;
    const std::optional<int> active = draggedIndex ? draggedIndex : hoveredIndex;

    for (std::size_t i = 0; i < pts.size(); ++i) {
        const bool isActive = active && *active == static_cast<int>(i);
        const auto pos = pointPosition(pts[i]);
        if (isActive) {
            g.setColour(pumperCurveUi::cyan.withAlpha(0.30f));
            g.fillEllipse(pos.x - 10.0f, pos.y - 10.0f, 20.0f, 20.0f);
            g.setColour(pumperCurveUi::cyan);
            g.fillEllipse(pos.x - 6.5f, pos.y - 6.5f, 13.0f, 13.0f);
            g.setColour(juce::Colours::white);
            g.fillEllipse(pos.x - 3.0f, pos.y - 3.0f, 6.0f, 6.0f);
        } else {
            g.setColour(look::fixed::meterGround);
            g.fillEllipse(pos.x - 4.5f, pos.y - 4.5f, 9.0f, 9.0f);
            g.setColour(pumperCurveUi::cyan.withAlpha(baseAlpha));
            g.drawEllipse(pos.x - 4.5f, pos.y - 4.5f, 9.0f, 9.0f, 1.8f);
        }
    }
    if (active && *active >= 0 && *active < static_cast<int>(pts.size())) {
        const auto& pt = pts[static_cast<std::size_t>(*active)];
        paintBadge(g, pt, pointPosition(pt));
    }
}

void PumperPicture::paintBadge(juce::Graphics& g, PumperCurvePoint pt, juce::Point<float> pos) const
{
    const auto plot = plotArea();
    const juce::String text =
        juce::String(pt.x.value()) + "% " + juce::String::charToString(0x00b7) + " " + juce::String(pt.y.value()) + "%";
    const auto font = look::font::label().boldened();
    const float w = static_cast<float>(juce::GlyphArrangement::getStringWidthInt(font, text) + 12);
    const float h = 18.0f;
    float bx = pos.x + 11.0f;
    if (bx + w > plot.getRight() - 4.0f)
        bx = pos.x - 11.0f - w;
    float by = pos.y - h * 0.5f;
    by = std::clamp(by, plot.getY() + 3.0f, plot.getBottom() - h - 3.0f);
    const juce::Rectangle<float> box{bx, by, w, h};
    g.setColour(look::fixed::meterGround.withAlpha(0.92f));
    g.fillRoundedRectangle(box, 4.0f);
    g.setColour(pumperCurveUi::cyan.withAlpha(0.85f));
    g.drawRoundedRectangle(box, 4.0f, 1.0f);
    g.setColour(juce::Colours::white);
    g.setFont(font);
    g.drawText(text, box.toNearestInt(), juce::Justification::centred, false);
}

void PumperPicture::paintFooter(juce::Graphics& g) const
{
    const auto footer = getLocalBounds().removeFromBottom(pumperCurveUi::footerRowHeight);
    const int countWidth = 86;
    const auto countArea =
        footer.withLeft(footer.getRight() - countWidth - pumperCurveUi::plotRightMargin).withWidth(countWidth);
    const auto hintArea = footer.withLeft(pumperCurveUi::plotLeftMargin).withRight(countArea.getX() - 8);

    const juce::String dot = " " + juce::String::charToString(0x00b7) + " ";
    const juce::String hint = "Drag points" + dot + "Double-click line to add (max 8)" + dot +
                              "Right-click point to remove" + dot +
                              "Moving Attack/Hold/Release/Shape returns to sliders";
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::tiny());
    g.drawFittedText(hint, hintArea, juce::Justification::centredLeft, 1, 0.85f);

    const bool isCustom = draggedIndex.has_value() || pumper.customCurve.has_value();
    const int ptsCount = static_cast<int>(displayedPoints().count);
    g.setColour(isCustom ? pumperCurveUi::cyan : look::colour::textQuiet);
    g.setFont(isCustom ? look::font::label().boldened() : look::font::label());
    const juce::String countText =
        isCustom ? (juce::String(ptsCount) + " / " + juce::String(pumperCurveMaxPoints) + " points")
                 : juce::String{"Sliders"};
    g.drawText(countText, countArea, juce::Justification::centredRight, false);
}

} // namespace iconsequence::mixer
