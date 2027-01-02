#pragma once

#include "../controls/CopyStep.h"
#include "../controls/HalfDone.h"
#include "../controls/MousePress.h"
#include "../controls/PlaceGroup.h"
#include "../controls/WheelNotches.h"
#include "../grid/EraseStroke.h"
#include "../grid/MidpointSpan.h"
#include "ColumnBox.h"
#include "NumberDrag.h"
#include "Places.h"
#include "Scrolling.h"

namespace iconsequence::songs {

struct StripState {
    struct Playing {
        int place = 0;
        float soFar = 0; // How much of the column has played, from 0 to 1

        friend bool operator==(const Playing&, const Playing&) = default;
    };

    std::vector<Column> order;
    int shownPlace = 0;             // The column on screen
    std::optional<int> selectedRow; // Empty while the whole column is selected
    std::optional<Playing> playing;
    std::optional<PlaceRange> group;
    std::optional<PlaceRange> looped; // What Loop repeats
    std::optional<PatternBlock> block; // The box around several patterns
    std::optional<CellSelection> cells{};
    std::optional<OpenPatternSelection> openSelection{};
    bool staysAtSlot = false;         // The strip does not scroll along with the music then
    bool keepsPlayingSectionInView = false; // The note grid shows a copy while the strip follows the loop
    CopyStep copyStep = CopyStep::none;     // Only while it is being done
    bool isArranged = false; // Only when the column on screen has just got other patterns, and not because of a note
    DragAction dragAction = DragAction::move; // What the Move/Copy button says

    friend bool operator==(const StripState& one, const StripState& other)
    {
        return one.order == other.order && areSamePlaces(one.order, other.order) &&
               one.shownPlace == other.shownPlace && one.selectedRow == other.selectedRow &&
               one.playing == other.playing && one.group == other.group && one.looped == other.looped &&
               one.block == other.block && one.cells == other.cells && one.openSelection == other.openSelection &&
               one.staysAtSlot == other.staysAtSlot &&
               one.keepsPlayingSectionInView == other.keepsPlayingSectionInView &&
               one.copyStep == other.copyStep && one.isArranged == other.isArranged &&
               one.dragAction == other.dragAction;
    }
};

// The song as a grid: a column for each position, with a slot for each row. It holds no rules: it shows a state, and
// says what was tapped or dragged.
//
// Only the columns in view exist, so a long song costs no more than a short one.
class SongStrip final : public juce::Component, private juce::KeyListener, private juce::FocusChangeListener {
public:
    SongStrip();
    ~SongStrip() override;

    void show(const StripState&);
    void letGo();
    bool hasModifiedRotatePress() const { return held && held->selectionKeys.modifiedRotate(); }
    std::function<bool()> isRotateOn;
    std::function<bool(const std::vector<Column>&)> onRotate;
    void setSelectorColour(look::ColourName colour)
    {
        if (std::exchange(selectorColour, colour) != colour)
            update();
    }
    void wheelOutside(const juce::MouseEvent&);
    // While the strip stays with the loop, this column waits until Stop brings it in. A scroll by hand calls that off.
    void showAtStop(Identity column) { columnForStop = column; }
    // Unlike other columns, the one that plays is not shown again when it is chosen. For a copy in it, call this.
    void showCopy(int place);

    // The order that the columns stand for. Check it before you use the places below.
    const std::vector<Column>& order() const { return state.order; }

    std::function<void(int place)> onTapNumber;
    std::function<void(OrderSlot)> onTapSlot;
    // The second click of two. The place after the last column is possible, too.
    std::function<void(OrderSlot)> onDoubleClickEmpty;
    // These callbacks say whether they have changed the song.
    std::function<bool(int from, int to)> onMoveColumn;
    // Copies of neighbouring columns come in at this place, in the same order, between two others or at an end.
    std::function<bool(PlaceRange from, int place, CopyOfPattern)> onCopyColumns;
    // The place after the last column is possible, too, also for a right click.
    // Without a kind of copy, the pattern itself moves there.
    std::function<bool(OrderSlot from, DropTarget to, std::optional<CopyOfPattern>)> onDropPattern;
    std::function<bool(OrderSlot from, int lastPlace)> onPaintRepeats;
    std::function<bool(const PatternBlock&)> onEraseRow;
    std::function<bool(const EraseStroke&)> onEraseStroke;
    std::function<std::vector<Column>(const BoxRepeats&)> previewRepeats;
    std::function<bool(const BoxRepeats&)> onRepeatBox;
    std::function<bool(OrderSlot, PatternId)> onChangeNumber; // The slot plays this pattern then.
    // A box that was drawn around these slots. All its columns are in the song.
    std::function<void(const CellSelection&, bool)> onSelectCells;
    // The box ends: a new one was drawn around nothing, or there was a right click on the number of a column.
    std::function<void()> onEndBlock;
    // The box was dragged by one of its patterns. Its corner goes to the target. This, too, says whether it has changed
    // the song.
    std::function<bool(const PatternBlock& from, const DropTarget& to, std::optional<CopyOfPattern>)> onDropBlock;
    // Whether the song has room for it. Only then does the strip show that it would land there.
    std::function<bool(OrderSlot from, const DropTarget& to, std::optional<CopyOfPattern>)> canDropPattern =
        [](auto...) { return true; };
    std::function<bool(PlaceRange from, int place, CopyOfPattern)> canCopyColumns = [](auto...) { return true; };
    std::function<bool(const PatternBlock& from, const DropTarget& to, std::optional<CopyOfPattern>)> canDropBlock =
        [](auto...) { return true; };
    // A drag with the right button over the numbers of these columns.
    std::function<void(PlaceRange)> onSelectGroup;
    // The wheel over the numbers: so many columns to the right, or to the left when it is negative. 0 for a movement
    // that does not reach the next one yet. Says whether the wheel may choose columns now.
    std::function<bool(int columns)> onTurnWheel;
    std::function<void(OrderSlot, PatternId)> onWheelPattern;
    std::function<void()> onEndPatternTurn;
    // Also says which slot had the frame when the button went down, if it was a single one. The music can move it on.
    std::function<RightClicked(OrderSlot, std::optional<OrderSlot> selected, std::optional<CopyOfPattern>)> onEditClick;

    // To the left with -1 and to the right with 1.
    void turnPage(int direction);
    bool canTurnPage(int direction) const;
    std::function<void()> onScroll = [] {};

    bool isInView(int place) const; // As a whole

    // The patterns of the slots that are on screen, from left to right and from the top row down. Each one once.
    std::vector<PatternId> patternsInView() const;

    // The gradient that fills the chips of a pattern. Without one they are grey.
    std::function<juce::Image(PatternId)> gradientOf = [](PatternId) { return juce::Image{}; };

    // The metal over these chips.
    std::function<patterns::PatternMetal(PatternId)> metalOf = [](PatternId) { return patterns::PatternMetal{}; };

    // What their automation notes add.
    std::function<patterns::PatternGlass(PatternId)> glassOf = [](PatternId) { return patterns::PatternGlass{}; };

    // Empty beside the columns of the song.
    juce::String tooltipAt(juce::Point<int> pointInColumns) const;

    // A mouse picks something up at once. A finger holds it for a moment first, because a swipe scrolls.
    // Tests replace this, because they have no real fingers.
    std::function<bool(const juce::MouseEvent&)> isFinger = [](const auto& event) { return event.source.isTouch(); };

    void paint(juce::Graphics&) override;
    void resized() override;
    using juce::Component::keyPressed;
    bool keyPressed(const juce::KeyPress&, juce::Component*) override; // Escape ends what the mouse has begun.
    void modifierKeysChanged(const juce::ModifierKeys& held) override; // Also comes while the pointer stands still.

private:
    class Columns;
    class Window;

    // What can be tapped and dragged: a slot, or a whole column by its number.
    struct Part {
        int place = 0;
        std::optional<int> row; // Empty for the number

        friend bool operator==(const Part&, const Part&) = default;
    };

    // How a press began. Each can become a drag, unless it is on an empty slot.
    //   secondPress: on what was just tapped. A sideways mouse drag paints or erases. An empty slot gets a new pattern when it
    //                is let go there.
    //   middleClick: on a pattern or a number. Does nothing unless it becomes a drag, which always copies.
    //   editClick: a mouse click clones or repeats. A pen click can also remove a pattern.
    enum class PressKind { tap, secondPress, editRow, middleClick, editClick };

    struct RowAction {
        enum Kind { none, repeat, erase } kind = none;
        PatternBlock footprint{};
    };

    // Ctrl asks for a clone and Shift for a repeat, at any moment of a drag. Of both, the one pressed last counts, and
    // the clone when both were down already.
    class CopyKeys {
    public:
        explicit CopyKeys(const juce::ModifierKeys& keys) { update(keys); }
        void update(const juce::ModifierKeys& keys);
        std::optional<CopyOfPattern> asked() const;

    private:
        int cloneKeys = 0; // How many of them are down. On a Mac, Option is one, too.
        bool asksForRepeat = false;
        CopyOfPattern latest = CopyOfPattern::withNewNumber;
    };

    // A finger or the mouse button that is down.
    struct Press {
        juce::MouseInputSource source;
        PressButton button;
        PressKind kind;
        Part from;
        Part to;
        bool isBetween = false; // It gets a column of its own there, or a copied column comes in. Not for a moved one.
        bool hasRoom = true;    // In the song
        std::optional<OrderSlot> selected;
        RowAction rowAction;
        juce::Point<float> grabbedAt;      // Distance from the top left of the slot or the column
        juce::Point<float> dragStart{};    // In columns coordinates, for midpoint box selection
        juce::Point<float> dragNow{};
        PressTime pressed;
        SelectionKeys selectionKeys{};
        bool dragsSelection = false;
        bool startedInSelectMode = false;
        bool skipsRightClick = false;
        bool hasLeft = false; // It was somewhere else than where it began, so it is no right click any more.
        bool isLifted = false;
        bool hasMoved = false;
        CopyKeys keys;
        juce::Point<float> pointer{};                  // In the window, once something is lifted
        std::optional<CopyOfPattern> copiesWithoutKeys; // Settled when it is lifted
        std::optional<CopyOfPattern> copies;            // What the drop would make now. Empty when it only moves
        // On column numbers and with the pen, the first way decides. To the right repeats. To the left selects a group
        // when it begins on the number of a column, and draws a box when it begins on a pattern. Up or down changes the
        // number of a pattern.
        std::optional<FirstDirection> firstWay;
        std::optional<PatternBlock> box;  // Around it and others, when it was lifted. All of them go along.
        std::optional<NumberDrag> number; // Of the pattern, while this drag changes it
        bool drawsBlock = false;
        std::optional<RightStroke> stroke;
        std::vector<Column> orderPreview;

        bool startsBoxDrag() const
        {
            return from.row && button == PressButton::left && source.isMouse() && !isLifted &&
                   (selectionKeys.rotateMode || startedInSelectMode ||
                    (selectionKeys.extend && (selectionKeys.add || kind == PressKind::tap)) ||
                    keys.asked() == CopyOfPattern::withSameNumber);
        }
        bool copiesSlot() const { return from.row && button == PressButton::right && source.isMouse(); }
        bool changesNothing() const { return to == from && !isBetween; }
        bool drawsGroup() const { return firstWay == FirstDirection::left && !from.row; }
        PatternBlock sweptBlock(int columnCount) const;
        PlaceRange sweptPlaces() const { return {std::min(from.place, to.place), std::max(from.place, to.place)}; }
    };

    // The last press, if it was a tap and nothing has changed since.
    struct Click {
        Part part;
        PressTime pressed;
        RowAction rowAction;
    };

    struct LastRightClick {
        RightClicked what;
        int place;
        juce::Point<float> pointer; // On the strip and not in the song, which can move under it
        PressTime time;
    };

    // The wheel, until it rests. Where it began decides what it does, so that a hand that slips changes nothing.
    struct WheelRun {
        std::optional<Part> target; // Empty for horizontal scrolling.
        juce::Time last;
        WheelNotches notches;
    };

    void leaveWheelPattern(std::optional<juce::Point<float>>);
    void endWheelTurn();
    bool turnWheelOnNumbers(const juce::MouseEvent& inWindow, const juce::MouseWheelDetails&);
    Part partAt(juce::Point<float>) const;
    static OrderSlot slotOf(const Part&); // Not for a number.
    bool isOn(const Part&, juce::Point<float>) const;
    static juce::Point<int> topLeftOf(const Part&);
    bool movesEmptySlot(const Press&) const;
    bool canBeDragged(const Part&) const;
    std::optional<PressKind> kindOfPress(const juce::MouseEvent&, const Part&, const std::optional<Click>&) const;

    void press(const juce::MouseEvent&);
    void drag(const juce::MouseEvent&);
    RowAction rowActionFor(const Part&) const;
    bool editsRow(const juce::MouseEvent&);
    void release(const juce::MouseEvent&);
    bool rotateDrag(const juce::MouseEvent&);
    bool isReadyToLift(const juce::MouseEvent&);
    void chooseByFirstWay(const juce::MouseEvent&);
    void dragByRightButton(const juce::MouseEvent&);
    bool drawsBlock(const juce::MouseEvent&);
    void drawBlock(const juce::MouseEvent&);
    std::optional<PatternBlock> blockDrawnBy(const Press&) const;
    void keepBoxInSong(Part& to, bool isBetween) const;
    static DropTarget cornerTarget(const PatternBlock& box, OrderSlot from, OrderSlot to, bool isBetween);
    static DropTarget boxTarget(const Press&);
    CellSelection currentCells() const;
    void showBox();
    void lift();
    void useKeys(const juce::ModifierKeys&);
    std::optional<CopyOfPattern> copiesNow() const;
    juce::Point<float> scrollAtEdge(const juce::MouseEvent&);
    void moveWhatIsLifted(const juce::MouseEvent&);
    ColumnFace liftedColumn() const;
    PlaceRange columnsToCopy(int place) const;
    void aimAtPointer(juce::Point<float> pointerInWindow);
    void aimBetweenColumns(juce::Point<float> pointer);
    void aimAt(juce::Point<float> pointer, juce::Point<float> landing);
    bool givesTheSameSong(const Part& to, bool isBetween) const;
    bool hasRoomNow() const;
    DropTarget dropTarget() const;
    void showWhatIsLifted();
    void showWhereItLands();
    void finish(const Press&, const juce::MouseEvent& release);
    void tap(const Part&);
    void editClick(const Press&, const juce::MouseEvent& release);
    bool isMeantForWhatIsGone(const juce::MouseEvent& rightClick, const Part&) const;
    juce::Point<float> placeOnStrip(const juce::MouseEvent&) const;
    void drop(const Press&);
    bool sendDrop(const Press&); // Whether it has changed the song
    DropSign signForDrop() const;
    juce::MouseCursor cursorNow() const;
    void listenForKeys(juce::Component* focused);
    void stopListening();
    void globalFocusChanged(juce::Component* focused) override;

    Scrolling scrolling() const;
    int position() const;
    void scrollTo(int newPosition);
    void scrolled();
    void bringIntoView(int place, bool withWhatComesNext);
    void update();
    void setWidthForSong();
    OrderSlot whatComesTo(OrderSlot) const;
    ColumnFace columnFace(int place) const;
    NumberFace numberFace(int place, int position) const;
    SlotFace slotFace(OrderSlot shownAt, OrderSlot slot) const;
    std::optional<PatternId> patternIn(OrderSlot) const;
    std::optional<OrderSlot> selectedSlot() const;
    bool isSelected(OrderSlot) const;
    int count() const { return static_cast<int>(state.order.size()); }

    StripState state;
    look::ColourName selectorColour = &look::Skin::active;
    std::optional<Press> held;
    std::optional<WheelRun> wheelRun;
    juce::TimedCallback wheelRest{[this] { endWheelTurn(); }};
    std::optional<Click> lastClick;
    std::optional<LastRightClick> lastRightClick; // If it has put something else under the pointer
    std::array<SafePointer<juce::Component>, 2> keySources; // While something is held
    bool followsPlaying = true; // Until the person scrolls the playing column out of view
    std::optional<bool> followedBeforeCopy; // While the screen stays at a copy, unless the person has scrolled since
    bool scrollsByItself = false;
    std::optional<Identity> columnForStop; // See showAtStop().
    int lastPosition = 0;
    bool hasMovedSincePress = false;

    std::unique_ptr<Columns> columns;
    std::unique_ptr<Window> window;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongStrip)
};

} // namespace iconsequence::songs
