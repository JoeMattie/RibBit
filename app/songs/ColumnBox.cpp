#include "ColumnBox.h"
#include "../controls/CellOutline.h"
#include "../patterns/GlassChip.h"
#include "Chip.h"

namespace iconsequence::songs {

namespace {
constexpr float slotCorner = chipCorner;

// The end of a looped stretch, drawn like the repeat sign in sheet music.
void paintRepeatSign(juce::Graphics& g, juce::Rectangle<float> bar, bool isStart)
{
    const auto draw = [&](float distance, float width, float top, float height) {
        const auto x = isStart ? bar.getX() + distance : bar.getRight() - distance - width;
        g.fillRect(juce::Rectangle{x, bar.getY() + top, width, height});
    };
    draw(2.0f, 2.0f, 2.0f, bar.getHeight() - 4.0f);
    draw(5.0f, 1.5f, 3.5f, 1.5f);
    draw(5.0f, 1.5f, bar.getHeight() - 5.0f, 1.5f);
}

void paintDashedEdge(juce::Graphics& g, juce::Rectangle<float> area)
{
    juce::Path edge, dashes;
    edge.addRoundedRectangle(area.reduced(look::size::outline / 2), slotCorner);
    const float pattern[]{4.0f, 3.0f};
    juce::PathStrokeType{look::size::outline}.createDashedStroke(dashes, edge, pattern, 2);
    g.fillPath(dashes);
}

// With a dark line that keeps it apart from any fill.
void paintFrame(juce::Graphics& g, juce::Rectangle<float> area, float thickness, juce::Colour colourOfFrame)
{
    const auto drawEdge = [&](juce::Colour colour, float width) {
        g.setColour(colour);
        g.drawRoundedRectangle(area.reduced(width / 2), slotCorner, width);
    };
    drawEdge(look::colour::page, thickness + 1.0f);
    drawEdge(colourOfFrame, thickness);
}

juce::Colour colourOf(std::optional<CopyOfPattern> copies)
{
    return copies ? look::colour::ribbitRed : look::colour::focus;
}

constexpr float signSize = 11.0f;

// Two arrows that point away from each other, one above the other.
void paintArrowsBothWays(juce::Graphics& g, juce::Rectangle<float> area)
{
    constexpr float line = 1.2f, head = 3.2f;
    const auto upper = area.getY() + area.getHeight() * 0.27f, lower = area.getY() + area.getHeight() * 0.73f;
    g.drawArrow({area.getX(), upper, area.getRight(), upper}, line, head, head);
    g.drawArrow({area.getRight(), lower, area.getX(), lower}, line, head, head);
}

// The plus is the sign that computers show for a copy, as in the pattern below. Neither sign depends on its colour.
void paintSign(juce::Graphics& g, juce::Rectangle<float> area, DropSign sign, juce::Colour fill)
{
    g.setColour(look::colour::page);
    g.fillEllipse(area);
    g.setColour(fill);
    g.fillEllipse(area.reduced(1.0f));
    g.setColour(look::colour::page);
    if (sign == DropSign::swap)
        return paintArrowsBothWays(g, area.reduced(2.2f, 2.0f));
    g.fillRect(area.withSizeKeepingCentre(6.0f, 1.6f));
    g.fillRect(area.withSizeKeepingCentre(1.6f, 6.0f));
}

// As in the pattern below, four columns are bright and the next four dark.
juce::Colour colourOfEmptySlot(int place)
{
    constexpr int columnsOfOneShade = 4;
    const bool isBright = place / columnsOfOneShade % 2 == 0;
    return isBright ? look::colour::slotBright : look::colour::slotDark;
}

juce::String describe(const SlotFace& face)
{
    return face.isSelected ? "selected" : "";
}

juce::String describe(const NumberFace& face)
{
    juce::StringArray words;
    if (face.isShown)
        words.add("on screen");
    if (face.isSelected)
        words.add("selected");
    if (face.playedSoFar)
        words.add("playing");
    if (face.span == NumberFace::Span::group)
        words.add("in the selected group");
    if (face.span == NumberFace::Span::loop)
        words.add("repeats while Loop is on");
    return words.joinIntoString(", ");
}

// All chips on the page are of one size, so they share what lies over them.
class ToolsOnPage final : private juce::DeletedAtShutdown {
public:
    ~ToolsOnPage() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE(ToolsOnPage, false)

    ChipTools tools = ChipTools::with<juce::NativeImageType>(digitShapes());
};

std::unique_ptr<juce::AccessibilityHandler> buttonHandler(juce::Component& box, std::function<void()> press)
{
    auto actions = juce::AccessibilityActions().addAction(juce::AccessibilityActionType::press, std::move(press));
    return std::make_unique<juce::AccessibilityHandler>(box, juce::AccessibilityRole::button, std::move(actions));
}
} // namespace

juce::String patternName(int number)
{
    return juce::String(number).paddedLeft('0', 2);
}

juce::String rowLetter(int row)
{
    return juce::String::charToString(static_cast<juce::juce_wchar>('A' + row));
}

juce::String tracksOfRow(int row)
{
    const int first = row * tracksInPattern + 1;
    return "row " + rowLetter(row) + ", tracks " + juce::String(first) + " to " +
           juce::String(first + tracksInPattern - 1);
}

SlotBox::SlotBox()
{
    setInterceptsMouseClicks(false, false);
    setSize(width, height);
}

void SlotBox::show(const SlotFace& face)
{
    if (shown == face && getTitle().isNotEmpty())
        return;
    shown = face;
    setTitle("Column " + juce::String(face.slot.place + 1) + ", " + tracksOfRow(face.slot.row) + ", " +
             (face.number ? "pattern " + patternName(*face.number) : "empty"));
    setDescription(describe(face));
    setAccessible(face.isInSong);
    repaint();
}

void SlotBox::paint(juce::Graphics& g)
{
    const auto tile = chip();
    const bool isEmpty = !shown.number.has_value();
    const bool isFull = !isEmpty && !shown.isGap;
    const auto roomForSign = shown.sign == DropSign::none ? 0.0f : signSize + 2.0f;
    if (isFull) {
        const auto behind = patterns::behindGlass(colourOfEmptySlot(shown.slot.place), look::colour::pattern);
        paintChip(g, tile, {shown.fill, shown.metal, shown.glass, behind, shown.number, roomForSign / 2},
                  ToolsOnPage::getInstance()->tools);
    } else {
        const auto empty = colourOfEmptySlot(shown.slot.place);
        g.setColour(shown.isGap && shown.copies ? empty.interpolatedWith(colourOf(shown.copies), 0.5f) : empty);
        g.fillRoundedRectangle(tile, slotCorner);
    }

    if (shown.isGap) {
        if (shown.copies)
            return; // The frame is above what is dragged.
        g.setColour(look::colour::focus);
        return paintDashedEdge(g, tile);
    }

    if (shown.isLifted) {
        g.setColour(colourOf(shown.copies));
        g.drawRoundedRectangle(tile.reduced(1.0f), slotCorner, 2.0f);
    } else if (shown.isSelected) {
        paintFrame(g, tile, 2.0f, look::colourOf(shown.selectorColour));
    }

    if (isEmpty)
        return;
    auto numberArea = tile;
    if (shown.sign != DropSign::none)
        paintSign(g, numberArea.removeFromRight(roomForSign).withSizeKeepingCentre(signSize, signSize), shown.sign,
                  shown.copies ? colourOf(shown.copies) : look::colour::active);
    g.setColour(look::colour::textOnNote);
    g.setFont(look::font::label().boldened());
    g.drawText(patternName(*shown.number), numberArea.withTrimmedBottom(1.5f), juce::Justification::centred, false);
}

std::unique_ptr<juce::AccessibilityHandler> SlotBox::createAccessibilityHandler()
{
    return buttonHandler(*this, [this] {
        if (onAccessiblePress)
            onAccessiblePress(shown.slot);
    });
}

NumberBox::NumberBox()
{
    setInterceptsMouseClicks(false, false);
    setSize(SlotBox::width, height);
}

void NumberBox::show(const NumberFace& face)
{
    if (shown == face && getTitle().isNotEmpty())
        return;
    shown = face;
    setTitle("Column " + juce::String(face.place + 1));
    setDescription(describe(face));
    setAccessible(face.isInSong);
    repaint();
}

void NumberBox::paint(juce::Graphics& g)
{
    const auto bar = getLocalBounds().withTrimmedBottom(1).toFloat();
    auto ink = shown.isShown ? look::colour::text : look::colour::textQuiet;
    const bool isLoop = shown.span == NumberFace::Span::loop;
    if (shown.span != NumberFace::Span::none) {
        const auto inset =
            bar.withTrimmedLeft(shown.spanStarts ? 1.0f : 0.0f).withTrimmedRight(shown.spanEnds ? 1.0f : 0.0f);
        juce::Path shape;
        shape.addRoundedRectangle(inset.getX(), inset.getY(), inset.getWidth(), inset.getHeight(), slotCorner,
                                  slotCorner, shown.spanStarts, shown.spanEnds, shown.spanStarts, shown.spanEnds);
        g.setColour(isLoop ? look::colour::active : look::colour::textQuiet);
        g.fillPath(shape);
        ink = look::colour::textOnActive;
        g.setColour(ink);
        if (isLoop && shown.spanStarts)
            paintRepeatSign(g, inset, true);
        if (isLoop && shown.spanEnds)
            paintRepeatSign(g, inset, false);
    }

    g.setColour(ink);
    g.setFont(shown.isShown ? look::font::label().boldened() : look::font::label());
    g.drawText(juce::String(shown.place + 1), bar, juce::Justification::centred, false);

    if (shown.playedSoFar) { // A line that grows as the column plays.
        g.setColour(shown.span != NumberFace::Span::none ? ink : look::colour::active);
        const auto line = bar.reduced(1.0f, 0.0f).removeFromBottom(2.0f);
        g.fillRect(line.withWidth(line.getWidth() * *shown.playedSoFar));
    }
}

std::unique_ptr<juce::AccessibilityHandler> NumberBox::createAccessibilityHandler()
{
    return buttonHandler(*this, [this] {
        if (onAccessiblePress)
            onAccessiblePress(shown.place);
    });
}

DropMark::DropMark()
{
    setInterceptsMouseClicks(false, false);
    setAccessible(false);
}

void DropMark::show(const DropTarget& target, std::optional<CopyOfPattern> copies)
{
    show(Face{.target = target, .copies = copies});
}

void DropMark::showColumns(int place, CopyOfPattern kind)
{
    show(Face{.target = {.slot = {place, 0}, .isNewColumn = true}, .copies = kind, .isForColumns = true});
}

void DropMark::show(const Face& face)
{
    if (std::exchange(shown, face) == face && !getBounds().isEmpty())
        return;
    const auto& target = face.target;
    const juce::Point corner{target.slot.place * SlotBox::width, NumberBox::height + target.slot.row * SlotBox::height};
    // The line is in the middle of its box.
    setBounds(target.isNewColumn ? juce::Rectangle{corner.x - SlotBox::width / 2, 0, SlotBox::width, ColumnBox::height}
                                 : juce::Rectangle{corner.x, corner.y, SlotBox::width, SlotBox::height});
    repaint();
}

void DropMark::paint(juce::Graphics& g)
{
    const auto colour = colourOf(shown.copies);
    if (!shown.target.isNewColumn)
        return paintFrame(g, SlotBox::chip(), 3.0f, colour);

    // Before the first column, half of the box is out of sight. So the line and its plus move in.
    const auto firstInSight = static_cast<float>(-std::min(getX(), 0));
    const auto border = static_cast<float>(SlotBox::width / 2);
    const auto drawLine = [&](juce::Colour ink, float width) {
        g.setColour(ink);
        const auto left = std::max(border - width / 2, firstInSight);
        g.fillRect(juce::Rectangle{left, 0.0f, border + width / 2 - left, static_cast<float>(getHeight())});
    };
    drawLine(look::colour::page, 5.0f);
    drawLine(colour, 3.0f);
    if (!shown.copies)
        return;
    const auto top = static_cast<float>(NumberBox::height + shown.target.slot.row * SlotBox::height);
    const auto height = static_cast<float>(shown.isForColumns ? rowCount * SlotBox::height : SlotBox::height);
    const juce::Rectangle besideIt{std::max(border - signSize / 2, firstInSight), top, signSize, height};
    paintSign(g, besideIt.withSizeKeepingCentre(signSize, signSize), DropSign::copy, colour);
}

BlockFrame::BlockFrame()
{
    setInterceptsMouseClicks(false, false);
}

void BlockFrame::show(const PatternBlock& block, Look look, look::ColourName colour, std::optional<CellSelection> selection)
{
    if (std::exchange(cells, std::move(selection)) != cells || shownLook != look || selectorColour != colour)
        repaint();
    shownLook = look;
    selectorColour = colour;
    shown = block;
    setBounds(block.places.first * SlotBox::width, NumberBox::height + block.firstRow * SlotBox::height,
              (block.places.last - block.places.first + 1) * SlotBox::width,
              (block.lastRow - block.firstRow + 1) * SlotBox::height);
}

void BlockFrame::paint(juce::Graphics& g)
{
    const auto colour = [this] {
        switch (shownLook) {
        case Look::drawn:
            return juce::Colours::white;
        case Look::done:
            return look::colourOf(selectorColour);
        case Look::moved:
            return colourOf(std::nullopt);
        case Look::cloned:
        case Look::repeated:
        case Look::erased:
            return look::colour::ribbitRed;
        }
        return look::colour::outline;
    };
    if (cells && cells->hasGaps()) {
        const auto bounds = [&](int place, int row) {
            return juce::Rectangle<int>{(place - shown.places.first) * SlotBox::width,
                                        (row - shown.firstRow) * SlotBox::height,
                                        SlotBox::width, SlotBox::height}.toFloat();
        };
        return paintCellOutline(g, *cells, bounds, colour());
    }
    paintFrame(g, getLocalBounds().toFloat(), 3.0f, colour());
}

ColumnBox::ColumnBox()
{
    setInterceptsMouseClicks(false, false);
    setSize(width, height);
    addAndMakeVisible(number);
    int y = NumberBox::height;
    for (auto& slot : slots) {
        addAndMakeVisible(slot);
        slot.setTopLeftPosition(0, std::exchange(y, y + SlotBox::height));
    }
}

void ColumnBox::show(const ColumnFace& face)
{
    number.show(face.number);
    for (std::size_t row = 0; row < slots.size(); ++row)
        slots[row].show(face.slots[row]);
    const bool looksOther = std::exchange(copies, face.copies) != copies;
    if (std::exchange(isLifted, face.isLifted) != isLifted || looksOther)
        repaint();
}

void ColumnBox::paint(juce::Graphics& g)
{
    if (isLifted) // It covers the columns that it passes over.
        g.fillAll(look::colour::panel);
}

void ColumnBox::paintOverChildren(juce::Graphics& g)
{
    if (!isLifted)
        return;
    g.setColour(colourOf(copies));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), slotCorner, 2.0f);
}

} // namespace iconsequence::songs
