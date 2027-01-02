#include "TremoloPicture.h"
#include "EffectSettings.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace tremolo_picture {
constexpr int outerPadX = 10, outerPadY = 6;
constexpr int headerHeight = 26, headerGap = 6;
constexpr int gridPadX = 8, gridPadTop = 6, numberRowHeight = 18;
constexpr int barGap = 5;
constexpr int edgeSnapPixels = 3;

const juce::Colour cardBackground{0xff141924};
const juce::Colour cardBorder{0xff2c3549};
const juce::Colour gridBackground{0xff0e131d};
const juce::Colour wellFill{0xff171e2d};
const juce::Colour neonPink{0xffff6bb8};
const juce::Colour neonPinkDark{0xff40102d};
const juce::Colour neonMint{0xff7df5c8};
const juce::Colour neonMintDark{0xff0e241e};
const juce::Colour dinerGreenOff{0xff163331};
const juce::Colour dinerGreenBorder{0xff2f5b57};
const juce::Colour pillBackground{0xff1d2433};
const juce::Colour pillBorder{0xff3a455d};
const juce::Colour headerText{0xffeef3fb};
const juce::Colour mutedText{0xff8a96ab};
const juce::Colour dimmedText{0xff4b5568};

const EffectButton& stepsButtonOfTremolo()
{
    const auto& rows = kindOf(Tremolo{})->rows;
    for (const auto& row : rows)
        for (const auto& button : row.buttons)
            if (std::string_view{button.id} == "steps")
                return button;
    jassertfalse;
    return rows.front().buttons.back();
}

void drawPillFrame(juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour fill, juce::Colour border,
                   bool isHovered, bool isPressed, bool hasFocus)
{
    const auto area = bounds.toFloat().reduced(0.5f);
    const auto activeFill = isPressed ? fill.brighter(0.18f) : isHovered ? fill.brighter(0.08f) : fill;
    g.setColour(activeFill);
    g.fillRoundedRectangle(area, 4.0f);
    g.setColour(border);
    g.drawRoundedRectangle(area, 4.0f, 1.0f);
    if (hasFocus) {
        g.setColour(look::colour::focus);
        g.drawRoundedRectangle(area.reduced(1.0f), 3.5f, look::size::focusRing);
    }
}

class StepsPillButton final : public RackButton {
public:
    explicit StepsPillButton(const EffectButton& button) : RackButton("Steps: Off", button.explanation, false)
    {
        setTitle("Steps");
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const bool isOn = getToggleState();
        const auto fill = isOn ? neonPink : dinerGreenOff;
        const auto border = isOn ? neonPink.brighter(0.25f) : dinerGreenBorder;
        drawPillFrame(g, getLocalBounds(), fill, border, isHovered, isPressed, hasKeyboardFocus(false));
        g.setColour(isOn ? neonPinkDark : headerText);
        g.setFont(look::font::label().boldened());
        g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }
};

class HeaderPillButton final : public juce::TextButton {
public:
    enum class Style { action, length };

    HeaderPillButton(const juce::String& text, Style styleToUse) : TextButton(text), style(styleToUse)
    {
        setMouseClickGrabsKeyboardFocus(false);
        look::setSmallWords(*this);
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const bool isLit = style == Style::length && getToggleState();
        const auto fill = isLit ? neonMint : pillBackground;
        const auto border = isLit ? neonMint.brighter(0.2f) : pillBorder;
        drawPillFrame(g, getLocalBounds(), fill, border, isHovered, isPressed, hasKeyboardFocus(false));
        g.setColour(isLit ? neonMintDark : headerText);
        g.setFont(isLit ? look::font::label().boldened() : look::font::label());
        g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centred, false);
    }

private:
    Style style;
};
} // namespace tremolo_picture

TremoloStepLevels TremoloPicture::allFullLevels()
{
    TremoloStepLevels levels = defaultTremoloStepLevels;
    levels.fill(TremoloStepLevel{100});
    return levels;
}

TremoloStepLevels TremoloPicture::alternatingLevels()
{
    TremoloStepLevels levels = defaultTremoloStepLevels;
    for (size_t i = 0; i < tremoloStepCount; ++i)
        levels[i] = TremoloStepLevel{i % 2 == 0 ? 100 : 0};
    return levels;
}

TremoloStepLevels TremoloPicture::clearedLevels()
{
    TremoloStepLevels levels = defaultTremoloStepLevels;
    levels.fill(TremoloStepLevel{0});
    return levels;
}

TremoloPicture::TremoloPicture()
    : stepsButton(std::make_unique<tremolo_picture::StepsPillButton>(tremolo_picture::stepsButtonOfTremolo())),
      allFullButton(std::make_unique<tremolo_picture::HeaderPillButton>(
          "All 100%", tremolo_picture::HeaderPillButton::Style::action)),
      alternatingButton(std::make_unique<tremolo_picture::HeaderPillButton>(
          "Alternating", tremolo_picture::HeaderPillButton::Style::action)),
      clearButton(std::make_unique<tremolo_picture::HeaderPillButton>(
          "Clear", tremolo_picture::HeaderPillButton::Style::action)),
      closeButton(std::make_unique<tremolo_picture::HeaderPillButton>(
          juce::String::charToString(0xd7), tremolo_picture::HeaderPillButton::Style::action))
{
    setTitle("Milkshake 16-step rhythm editor");
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setTooltip("Click or drag across bars to paint step levels. Right-click sets 0%, double-click sets 100%.");

    addAndMakeVisible(*stepsButton);

    for (size_t i = 0; i < lengthChoices.size(); ++i) {
        const auto choice = lengthChoices[i];
        auto button = std::make_unique<tremolo_picture::HeaderPillButton>(
            choice.label, tremolo_picture::HeaderPillButton::Style::length);
        button->setTitle("Pattern length " + juce::String(choice.label) + " steps");
        button->setTooltip("Loop the rhythm after " + juce::String(choice.label) + " steps.");
        button->setToggleable(true);
        button->onClick = [this, length = choice.length] {
            beforeEdit();
            onLength(length);
        };
        addAndMakeVisible(*button);
        lengthButtons[i] = std::move(button);
    }

    allFullButton->setTitle("Fill all steps to 100%");
    allFullButton->setTooltip("Sets all 16 steps to 100%.");
    allFullButton->onClick = [this] {
        beforeEdit();
        onQuickFill(allFullLevels());
    };
    addAndMakeVisible(*allFullButton);

    alternatingButton->setTitle("Alternating step pattern");
    alternatingButton->setTooltip("Sets odd steps to 100% and even steps to 0%.");
    alternatingButton->onClick = [this] {
        beforeEdit();
        onQuickFill(alternatingLevels());
    };
    addAndMakeVisible(*alternatingButton);

    clearButton->setTitle("Clear all steps");
    clearButton->setTooltip("Sets all 16 steps to 0%.");
    clearButton->onClick = [this] {
        beforeEdit();
        onQuickFill(clearedLevels());
    };
    addAndMakeVisible(*clearButton);

    closeButton->setTitle("Close Milkshake editor");
    closeButton->setTooltip("Close the 16-step rhythm editor and return to the previous view.");
    closeButton->onClick = [this] { onClose(); };
    addAndMakeVisible(*closeButton);

    updateHeaderStates();
}

std::vector<ButtonOfSetting> TremoloPicture::buttons()
{
    return {{*stepsButton, tremolo_picture::stepsButtonOfTremolo()}};
}

void TremoloPicture::setPlaceName(const juce::String& name)
{
    if (std::exchange(placeName, name) != name)
        repaint();
}

void TremoloPicture::show(const Tremolo& tremolo)
{
    const bool changed = shown != tremolo;
    shown = tremolo;
    if (!isPainting)
        paintedLevels = tremolo.stepLevels;
    updateHeaderStates();
    if (changed)
        repaint();
}

void TremoloPicture::showPlayheadStep(std::optional<int> step)
{
    if (std::exchange(playhead, step) != step)
        repaint(gridFrameBounds);
}

void TremoloPicture::forgetInput()
{
    endGesture();
    isPainting = false;
    lastPaintedStep = -1;
    lastPaintedLevel = -1;
    paintedLevels = shown.stepLevels;
}

void TremoloPicture::updateHeaderStates()
{
    stepsButton->setToggleState(shown.useSteps, juce::dontSendNotification);
    stepsButton->setButtonText(shown.useSteps ? "Steps: On" : "Steps: Off");
    for (size_t i = 0; i < lengthChoices.size(); ++i)
        lengthButtons[i]->setToggleState(shown.patternLength == lengthChoices[i].length, juce::dontSendNotification);
}

juce::Rectangle<int> TremoloPicture::barsArea() const
{
    return barRegionBounds;
}

juce::Rectangle<int> TremoloPicture::barSlot(int step) const
{
    using namespace tremolo_picture;
    const int clamped = std::clamp(step, 0, static_cast<int>(tremoloStepCount) - 1);
    const int count = static_cast<int>(tremoloStepCount);
    const float totalWidth = static_cast<float>(barRegionBounds.getWidth());
    const float slotSpan = (totalWidth - static_cast<float>((count - 1) * barGap)) / static_cast<float>(count);
    const float x = static_cast<float>(barRegionBounds.getX()) +
                    static_cast<float>(clamped) * (slotSpan + static_cast<float>(barGap));
    const int left = juce::roundToInt(x);
    const int right = clamped == count - 1 ? barRegionBounds.getRight() : juce::roundToInt(x + slotSpan);
    return {left, barRegionBounds.getY(), std::max(4, right - left), barRegionBounds.getHeight()};
}

std::optional<int> TremoloPicture::stepAt(juce::Point<int> point) const
{
    if (!barRegionBounds.contains(point))
        return std::nullopt;
    return clampedStepAtX(point.x);
}

int TremoloPicture::clampedStepAtX(int x) const
{
    if (barRegionBounds.getWidth() <= 0)
        return 0;
    const float relative = static_cast<float>(x - barRegionBounds.getX()) / static_cast<float>(barRegionBounds.getWidth());
    const int index = static_cast<int>(std::floor(relative * static_cast<float>(tremoloStepCount)));
    return std::clamp(index, 0, static_cast<int>(tremoloStepCount) - 1);
}

int TremoloPicture::levelAtY(int y) const
{
    using namespace tremolo_picture;
    const int top = barRegionBounds.getY() + edgeSnapPixels;
    const int bottom = barRegionBounds.getBottom() - edgeSnapPixels;
    if (bottom <= top)
        return 100;
    if (y <= top)
        return 100;
    if (y >= bottom)
        return 0;
    const float ratio = static_cast<float>(bottom - y) / static_cast<float>(bottom - top);
    return std::clamp(juce::roundToInt(ratio * 100.0f), 0, 100);
}

void TremoloPicture::resized()
{
    using namespace tremolo_picture;
    const auto card = getLocalBounds().reduced(2, 1);
    auto content = card.reduced(outerPadX, outerPadY);
    auto header = content.removeFromTop(tremolo_picture::headerHeight);

    closeButton->setBounds(header.removeFromRight(26));
    header.removeFromRight(6);
    clearButton->setBounds(header.removeFromRight(48));
    header.removeFromRight(4);
    alternatingButton->setBounds(header.removeFromRight(76));
    header.removeFromRight(4);
    allFullButton->setBounds(header.removeFromRight(62));
    header.removeFromRight(10);

    for (size_t i = lengthButtons.size(); i-- > 0;) {
        lengthButtons[i]->setBounds(header.removeFromRight(28));
        if (i > 0)
            header.removeFromRight(3);
    }
    header.removeFromRight(4);
    lengthLabelBounds = header.removeFromRight(46);
    header.removeFromRight(10);

    stepsButton->setBounds(header.removeFromRight(78));
    header.removeFromRight(8);
    titleBounds = header;

    content.removeFromTop(headerGap);
    gridFrameBounds = content;
    auto inside = gridFrameBounds.reduced(gridPadX, gridPadTop);
    numberRowBounds = inside.removeFromBottom(numberRowHeight);
    barRegionBounds = inside.withTrimmedBottom(2);
}

void TremoloPicture::paint(juce::Graphics& g)
{
    using namespace tremolo_picture;
    g.fillAll(look::colour::panel);

    const auto card = getLocalBounds().reduced(2, 1).toFloat();
    g.setColour(cardBackground);
    g.fillRoundedRectangle(card, 7.0f);
    g.setColour(cardBorder);
    g.drawRoundedRectangle(card.reduced(0.5f), 7.0f, 1.0f);

    const auto title = placeName + "  Milkshake (Tremolo) " + juce::String::charToString(0x2014) + " 16-step Rhythm";
    g.setColour(headerText);
    g.setFont(look::font::heading());
    g.drawFittedText(title, titleBounds, juce::Justification::centredLeft, 1);

    g.setColour(mutedText);
    g.setFont(look::font::label());
    g.drawText("Length:", lengthLabelBounds, juce::Justification::centredRight, false);

    const auto frame = gridFrameBounds.toFloat();
    g.setColour(gridBackground);
    g.fillRoundedRectangle(frame, 6.0f);
    g.setColour(cardBorder);
    g.drawRoundedRectangle(frame.reduced(0.5f), 6.0f, 1.0f);

    paintBars(g);
    paintStepNumbers(g);
}

void TremoloPicture::paintBars(juce::Graphics& g) const
{
    using namespace tremolo_picture;
    const auto area = barRegionBounds.toFloat();
    if (area.isEmpty())
        return;

    // Subtle 25%, 50%, 75% horizontal guide lines.
    g.setColour(juce::Colours::white.withAlpha(0.07f));
    for (const float share : {0.25f, 0.5f, 0.75f}) {
        const float y = area.getBottom() - area.getHeight() * share;
        g.fillRect(area.getX(), y, area.getWidth(), 1.0f);
    }

    const int activeLength = stepCountOf(shown.patternLength);
    const bool effectActive = shown.isOn && shown.useSteps;
    const float globalAlpha = !shown.isOn ? 0.45f : shown.useSteps ? 1.0f : 0.62f;

    for (int step = 0; step < static_cast<int>(tremoloStepCount); ++step) {
        const auto slot = barSlot(step);
        const auto slotF = slot.toFloat();
        const bool isInLoop = step < activeLength;
        const bool isPlayhead = effectActive && isInLoop && playhead && *playhead == step;
        const bool isHovered = hovered && *hovered == step;
        const int level = shown.stepLevels[static_cast<size_t>(step)].value();

        // Subtle dark well behind each step bar.
        g.setColour(wellFill.withAlpha(isInLoop ? 0.95f : 0.45f));
        g.fillRoundedRectangle(slotF, 3.0f);

        if (isPlayhead) {
            g.setColour(neonMint.withAlpha(0.14f));
            g.fillRoundedRectangle(slotF, 3.0f);
        } else if (isHovered) {
            g.setColour(juce::Colours::white.withAlpha(0.06f));
            g.fillRoundedRectangle(slotF, 3.0f);
        }

        const float stepAlpha = isInLoop ? globalAlpha : 0.24f;
        if (level > 0) {
            const float height = std::max(3.0f, slotF.getHeight() * static_cast<float>(level) / 100.0f);
            const juce::Rectangle<float> bar{slotF.getX(), slotF.getBottom() - height, slotF.getWidth(), height};
            const auto fill = (isPlayhead ? neonMint : neonPink).withAlpha(stepAlpha);
            if (isPlayhead) {
                g.setColour(neonMint.withAlpha(0.20f));
                g.fillRoundedRectangle(bar.expanded(2.0f, 1.5f), 4.0f);
            }
            g.setColour(fill);
            g.fillRoundedRectangle(bar, 3.0f);
            g.setColour(juce::Colours::white.withAlpha(isPlayhead ? 0.35f : 0.22f * stepAlpha));
            g.fillRoundedRectangle(bar.withHeight(std::min(3.0f, bar.getHeight())), 2.5f);
        } else if (isPlayhead) {
            const juce::Rectangle<float> base{slotF.getX(), slotF.getBottom() - 4.0f, slotF.getWidth(), 4.0f};
            g.setColour(neonMint.withAlpha(0.32f));
            g.fillRoundedRectangle(base.expanded(1.5f, 1.5f), 3.0f);
            g.setColour(neonMint);
            g.fillRoundedRectangle(base, 2.0f);
        }

        if (hasKeyboardFocus(false) && focused == step) {
            g.setColour(look::colour::focus);
            g.drawRoundedRectangle(slotF.reduced(0.5f), 3.0f, look::size::focusRing);
        }
    }

    // Subtle beat-group dividers (4, 8, 12) and a clearer loop-end marker when length < 16.
    for (const int beatEnd : {4, 8, 12}) {
        const auto left = barSlot(beatEnd - 1);
        const auto right = barSlot(beatEnd);
        const float dividerX = static_cast<float>(left.getRight() + right.getX()) * 0.5f;
        const bool isLoopBoundary = beatEnd == activeLength;
        g.setColour(isLoopBoundary ? neonMint.withAlpha(0.55f) : juce::Colours::white.withAlpha(0.10f));
        g.fillRect(dividerX - (isLoopBoundary ? 0.75f : 0.5f), area.getY(), isLoopBoundary ? 1.5f : 1.0f,
                   area.getHeight());
    }
}

void TremoloPicture::paintStepNumbers(juce::Graphics& g) const
{
    using namespace tremolo_picture;
    const int activeLength = stepCountOf(shown.patternLength);
    const bool effectActive = shown.isOn && shown.useSteps;
    for (int step = 0; step < static_cast<int>(tremoloStepCount); ++step) {
        const auto slot = barSlot(step);
        const juce::Rectangle<int> cell{slot.getX(), numberRowBounds.getY(), slot.getWidth(),
                                        numberRowBounds.getHeight()};
        const bool isInLoop = step < activeLength;
        const bool isBeat = step % 4 == 0;
        const bool isPlayhead = effectActive && isInLoop && playhead && *playhead == step;
        const auto colour = isPlayhead ? neonMint : !isInLoop ? dimmedText : isBeat ? headerText : mutedText;
        g.setColour(colour);
        g.setFont(isPlayhead || isBeat ? look::font::label().boldened() : look::font::label());
        g.drawText(juce::String(step + 1), cell, juce::Justification::centred, false);
    }
}

void TremoloPicture::updateHover(juce::Point<int> point)
{
    const auto step = stepAt(point);
    if (std::exchange(hovered, step) != step)
        repaint(barRegionBounds);
    if (step) {
        const int level = shown.stepLevels[static_cast<size_t>(*step)].value();
        setTooltip("Step " + juce::String(*step + 1) + ": " + juce::String(level) +
                   "%\nDrag to paint, right-click for 0%, double-click for 100%.");
    } else {
        setTooltip("Click or drag across bars to paint step levels. Right-click sets 0%, double-click sets 100%.");
    }
}

void TremoloPicture::endGesture()
{
    stopTimer();
    clickedStep = nudgedStep = -1;
    onEndPaint();
}

void TremoloPicture::nudge(int step, int level)
{
    if (nudgedStep != step)
        endGesture();
    nudgedStep = step;
    onBeginPaint();
    onSetStep(step, level);
    startTimer(500);
}

void TremoloPicture::mouseDown(const juce::MouseEvent& event)
{
    const auto step = stepAt(event.getPosition());
    if (!step)
        return;
    beforeEdit();
    if (event.getNumberOfClicks() < 2 || clickedStep != *step || event.mods.isPopupMenu())
        endGesture();
    focused = *step;
    repaint(barRegionBounds);
    if (event.mods.isPopupMenu()) {
        onSetStep(*step, 0);
        return;
    }
    if (!event.mods.isLeftButtonDown() || event.getNumberOfClicks() >= 2)
        return;
    const int level = levelAtY(event.y);
    isPainting = true;
    lastPaintedStep = *step;
    lastPaintedLevel = level;
    paintedLevels = shown.stepLevels;
    paintedLevels[static_cast<size_t>(*step)] = TremoloStepLevel{level};
    onBeginPaint();
    onPaintSteps(paintedLevels);
    updateHover(event.getPosition());
}

void TremoloPicture::mouseDrag(const juce::MouseEvent& event)
{
    if (!isPainting)
        return;
    const int step = clampedStepAtX(event.x);
    const int level = levelAtY(event.y);
    focused = step;
    if (lastPaintedStep >= 0 && lastPaintedStep != step) {
        const int delta = step - lastPaintedStep;
        const int count = std::abs(delta);
        const int dir = delta > 0 ? 1 : -1;
        for (int offset = 1; offset <= count; ++offset) {
            const int s = lastPaintedStep + dir * offset;
            const float fraction = static_cast<float>(offset) / static_cast<float>(count);
            const int interpolated = std::clamp(
                juce::roundToInt(static_cast<float>(lastPaintedLevel) +
                                 fraction * static_cast<float>(level - lastPaintedLevel)),
                0, 100);
            paintedLevels[static_cast<size_t>(s)] = TremoloStepLevel{interpolated};
        }
    } else {
        paintedLevels[static_cast<size_t>(step)] = TremoloStepLevel{level};
    }
    lastPaintedStep = step;
    lastPaintedLevel = level;
    onPaintSteps(paintedLevels);
    updateHover(event.getPosition());
}

void TremoloPicture::mouseUp(const juce::MouseEvent& event)
{
    if (!isPainting)
        return;
    isPainting = false;
    if (event.mouseWasDraggedSinceMouseDown()) {
        endGesture();
    } else {
        clickedStep = lastPaintedStep;
        startTimer(juce::MouseEvent::getDoubleClickTimeout());
    }
    lastPaintedStep = -1;
    lastPaintedLevel = -1;
}

void TremoloPicture::mouseDoubleClick(const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
        return;
    const auto step = stepAt(event.getPosition());
    if (!step)
        return;
    if (isPainting) {
        isPainting = false;
        onEndPaint();
    }
    beforeEdit();
    focused = *step;
    onSetStep(*step, 100);
    endGesture();
    updateHover(event.getPosition());
}

void TremoloPicture::mouseMove(const juce::MouseEvent& event)
{
    updateHover(event.getPosition());
}

void TremoloPicture::mouseExit(const juce::MouseEvent&)
{
    if (hovered.has_value()) {
        hovered.reset();
        repaint(barRegionBounds);
    }
}

void TremoloPicture::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    const auto step = stepAt(event.getPosition());
    if (!step || juce::exactlyEqual(wheel.deltaY, 0.0f))
        return;
    beforeEdit();
    const int delta = wheel.deltaY > 0.0f ? 5 : -5;
    const int current = shown.stepLevels[static_cast<size_t>(*step)].value();
    const int next = std::clamp(current + delta, 0, 100);
    nudge(*step, next);
    updateHover(event.getPosition());
}

bool TremoloPicture::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) {
        if (!isPainting)
            return false;
        isPainting = false;
        lastPaintedStep = -1;
        lastPaintedLevel = -1;
        onCancelPaint();
        return true;
    }
    const int code = key.getKeyCode();
    if (code != juce::KeyPress::upKey && code != juce::KeyPress::downKey && isTimerRunning())
        endGesture();
    if (code == juce::KeyPress::leftKey) {
        focused = std::max(0, focused - 1);
        repaint(barRegionBounds);
        return true;
    }
    if (code == juce::KeyPress::rightKey) {
        focused = std::min(static_cast<int>(tremoloStepCount) - 1, focused + 1);
        repaint(barRegionBounds);
        return true;
    }
    const int stepDelta = key.getModifiers().isShiftDown() ? 1 : 5;
    if (code == juce::KeyPress::upKey) {
        beforeEdit();
        const int current = shown.stepLevels[static_cast<size_t>(focused)].value();
        nudge(focused, std::min(100, current + stepDelta));
        return true;
    }
    if (code == juce::KeyPress::downKey) {
        beforeEdit();
        const int current = shown.stepLevels[static_cast<size_t>(focused)].value();
        nudge(focused, std::max(0, current - stepDelta));
        return true;
    }
    if (code == juce::KeyPress::homeKey || code == juce::KeyPress::pageUpKey) {
        beforeEdit();
        onSetStep(focused, 100);
        return true;
    }
    if (code == juce::KeyPress::endKey || code == juce::KeyPress::pageDownKey ||
        code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) {
        beforeEdit();
        onSetStep(focused, 0);
        return true;
    }
    return false;
}

void TremoloPicture::focusGained(FocusChangeType)
{
    repaint(barRegionBounds);
}

void TremoloPicture::focusLost(FocusChangeType)
{
    repaint(barRegionBounds);
}

juce::String TremoloPicture::describe() const
{
    return (shown.useSteps ? juce::String{"Steps on, "} : juce::String{"Steps off, "}) +
           juce::String(stepCountOf(shown.patternLength)) + " steps, Step " + juce::String(focused + 1) + " at " +
           juce::String(shown.stepLevels[static_cast<size_t>(focused)].value()) + "%";
}

std::unique_ptr<juce::AccessibilityHandler> TremoloPicture::createAccessibilityHandler()
{
    class Reader final : public juce::AccessibilityHandler {
    public:
        explicit Reader(TremoloPicture& pictureToRead)
            : AccessibilityHandler(pictureToRead, juce::AccessibilityRole::group), picture(pictureToRead)
        {
        }
        juce::String getDescription() const override { return picture.describe(); }

    private:
        TremoloPicture& picture;
    };
    return std::make_unique<Reader>(*this);
}

} // namespace iconsequence::mixer
