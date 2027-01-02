#include "Arranger.h"

#include <ranges>

namespace iconsequence::songs {

namespace {
Error cannot(const char* reason)
{
    return {ErrorKind::refused, reason};
}

juce::String wordsOf(const Error& error)
{
    return juce::String::fromUTF8(error.message.c_str());
}

int sizeOf(const PlaceRange& range)
{
    return range.last - range.first + 1;
}

PatternId neighbour(PatternId pattern, int distance)
{
    return PatternId{static_cast<std::uint32_t>(static_cast<int>(pattern) + distance)};
}

// Whether it puts something into the song that DELETE can take out again.
bool addsToSong(Action action)
{
    switch (action) {
    case Action::addNew:
    case Action::clone:
    case Action::repeat:
    case Action::pasteClones:
    case Action::pasteRepeats:
        return true;
    default:
        return false;
    }
}

// The same words wherever they are needed.
constexpr const char* emptySlot = "There is no pattern here.";
constexpr const char* needsOnePattern = "Tap one pattern in the song first.";
constexpr const char* endBoxFirst = "There is a box around patterns. Tap a pattern to end it.";

// Undo also brings back the same columns.
bool isSameOrder(const std::vector<Column>& one, const std::vector<Column>& other)
{
    return one == other && areSamePlaces(one, other);
}

// What CLONE and REPEAT make.
std::optional<CopyOfPattern> copiesOf(Action action)
{
    if (action == Action::clone)
        return CopyOfPattern::withNewNumber;
    return action == Action::repeat ? std::optional(CopyOfPattern::withSameNumber) : std::nullopt;
}

bool isPaste(Action action)
{
    return action == Action::pasteClones || action == Action::pasteRepeats;
}

// From the last column to the first, because a column goes with its last pattern.
Command takeOut(std::vector<OrderSlot> patterns)
{
    return {"Remove from song", std::nullopt, [patterns = std::move(patterns)](Song& song) -> Status {
                for (const auto slot : patterns)
                    if (auto done = removeFromColumn(slot).change(song); !done)
                        return done;
                return Done{};
            }};
}

// A song cannot contain an empty column. Preserve the distance between clusters with a silent pattern.
Status fillGaps(Song& song, PlaceRange range)
{
    for (int place = range.first; place <= range.last; ++place)
        if (song.order.at(static_cast<std::size_t>(place)).isEmpty())
            if (auto added = addPatternIn({place, 0}).change(song); !added)
                return added;
    return Done{};
}

Command move(const PatternBlock& from, const DropTarget& to)
{
    return {"Move patterns", std::nullopt, [=](Song& song) -> Status {
                auto landed = moveBlock(std::move(song.order), from, to);
                song.order = std::move(landed.order);
                return fillGaps(song, landed.block.places);
            }};
}

// A pattern that is in the box twice becomes one new pattern.
Command copy(const PatternBlock& from, const DropTarget& to, CopyOfPattern kind)
{
    return {"Copy patterns", std::nullopt, [=](Song& song) -> Status {
                auto columns = columnsOf(song.order, from);
                if (kind == CopyOfPattern::withNewNumber) { // Behind the last column first, to get their numbers.
                    const auto end = song.order.size();
                    auto group = copyPlaces(song, from.places.first, sizeOf(from.places));
                    group.columns = columns;
                    const auto paste = pasteAsCopies(std::move(group), static_cast<int>(end));
                    if (auto done = paste.change(song); !done)
                        return done;
                    columns.assign(song.order.begin() + static_cast<std::ptrdiff_t>(end), song.order.end());
                    song.order.resize(end);
                }
                auto landed = dropBlock(std::move(song.order), from, columns, to);
                song.order = std::move(landed.order);
                return fillGaps(song, landed.block.places);
            }};
}

Command dropAt(const PatternBlock& from, const DropTarget& to, std::optional<CopyOfPattern> copies)
{
    return copies ? copy(from, to, *copies) : move(from, to);
}

Command dropAt(OrderSlot from, const DropTarget& to, std::optional<CopyOfPattern> copies)
{
    if (!copies)
        return to.isNewColumn ? move(blockBetween(from, from), to) : movePattern(from, to.slot);
    return to.isNewColumn ? copyPatternBetween(from, to.slot, *copies) : copyPatternTo(from, to.slot, *copies);
}

// When the last pattern of a column leaves it, the column goes, and the later ones move up.
OrderSlot slotAfterDrop(const Song& before, OrderSlot from, const DropTarget& to, bool isCopy)
{
    if (isCopy)
        return to.slot;
    if (!to.isNewColumn)
        return slotAfterMove(before, from, to.slot);
    const bool columnGoes = isAlone(before.order, from) && from.place < to.slot.place;
    return {to.slot.place - (columnGoes ? 1 : 0), to.slot.row};
}

Command copiesOf(const Song& song, PlaceRange from, int place, CopyOfPattern kind)
{
    auto group = copyPlaces(song, from.first, sizeOf(from));
    return kind == CopyOfPattern::withNewNumber ? pasteAsCopies(std::move(group), place)
                                                : insertGroupInOrder(place, std::move(group.columns));
}
} // namespace

Arranger::Arranger(AppContext& context) : editor(context.editor), workspace(context.workspace), desk(context.desk) {}

std::optional<PlaceRange> Arranger::deleteGroup() const
{
    return workspace.groupToDelete();
}

std::optional<juce::String> Arranger::whyNot(Action action) const
{
    if (action == Action::copyGroup) {
        const auto slot = workspace.selectedSlot();
        if (const auto selection = selectedCells(); selection && selection->hasGaps())
            return patternsIn(editor.song().order, selectedBlock(*selection)).empty()
                       ? std::optional<juce::String>("Select a pattern first.") : std::nullopt;
        if (workspace.group() || (slot && !block() && patternIn(*slot)))
            return std::nullopt;
        return "Select a pattern or a group first.";
    }
    const auto planned = plan(action);
    if (!planned)
        return wordsOf(planned.error());
    const auto allowed = editor.check(planned.value().command);
    return allowed ? std::nullopt : std::optional(wordsOf(allowed.error()));
}

void Arranger::perform(Action action, HeldSlider heldButton)
{
    if (action == Action::copyGroup) {
        if (workspace.group() || selectedCells())
            rememberGroup();
        else if (const auto slot = workspace.selectedSlot(); slot && !block() && patternIn(*slot))
            workspace.copyPatternNotes(slot->row);
        return;
    }
    if (const auto selection = selectedCells(); selection && copiesOf(action)) {
        const auto box = selectedBlock(*selection);
        dropBlock(box, rightOf(box), copiesOf(action)); // The Workspace says why when it does not fit.
        return;
    }
    if (const auto planned = plan(action))
        carryOut(planned.value(), heldButton, addsToSong(action));
    else
        workspace.say(wordsOf(planned.error()));
}

void Arranger::rememberGroup()
{
    if (const auto selection = selectedCells(); selection && selection->hasGaps()) {
        const auto box = selectedBlock(*selection);
        copied = copyPlaces(editor.song(), box.places.first, sizeOf(box.places));
        copied.columns = columnsOf(editor.song().order, box);
    } else if (const auto group = workspace.group()) {
        copied = copyPlaces(editor.song(), group->first, sizeOf(*group));
    } else {
        return;
    }
    copiedFrom = editor.song().identity.value;
    copiedIn = desk.songInView();
    copiedInTrackLock = editor.song().trackLock;
}

bool Arranger::moveColumn(int from, int to)
{
    const auto whole = workspace.movingColumn();
    const auto group = workspace.group();
    const int shown = workspace.shownPlace();
    if (!carryOut({.command = moveInOrder(from, to), .shownPlace = placeAfterMove(shown, from, to)}))
        return false;

    // Dropped right beside its group, a position has left it. The Workspace cannot tell that from its neighbour
    // being dragged in.
    if (group && sizeOf(*group) > 1 && contains(*group, from) && !contains(*group, to))
        workspace.correctGroup(to < from ? PlaceRange{group->first + 1, group->last}
                                         : PlaceRange{group->first, group->last - 1});
    return true;
}

bool Arranger::copyColumns(PlaceRange from, int place, CopyOfPattern kind)
{
    const auto shownBefore = workspace.shownColumn().identity;
    if (!workspace.change(copiesOf(editor.song(), from, place, kind)))
        return false;
    if (const auto kept = placeKeptByLoop(shownBefore))
        workspace.selectInOrder(*kept, workspace.selectedRow());
    else
        workspace.selectNew(place + sizeOf(from) - 1, workspace.selectedRow());
    return true;
}

bool Arranger::canCopyColumns(PlaceRange from, int place, CopyOfPattern kind) const
{
    return editor.check(copiesOf(editor.song(), from, place, kind)).ok();
}

bool Arranger::canDropPattern(OrderSlot from, const DropTarget& to, std::optional<CopyOfPattern> copies) const
{
    if (copies == CopyOfPattern::withSameNumber && !patternIn(from))
        return patternIn(to.slot) && editor.check(removeFromColumn(to.slot)).ok();
    return editor.check(dropAt(from, to, copies)).ok();
}

bool Arranger::dropPattern(OrderSlot from, const DropTarget& to, std::optional<CopyOfPattern> copies)
{
    if (copies == CopyOfPattern::withSameNumber && !patternIn(from))
        return patternIn(to.slot) && carryOut(planToEmpty(to.slot));
    const auto landing = slotAfterDrop(editor.song(), from, to, copies.has_value());
    const auto shownBefore = workspace.shownColumn().identity;
    if (!workspace.change(dropAt(from, to, copies)))
        return false;
    selectAfterDrop(landing, shownBefore, copies.has_value());
    return true;
}

bool Arranger::changeNumber(OrderSlot slot, PatternId pattern)
{
    const auto shownBefore = workspace.shownColumn().identity;
    if (!workspace.change(setInOrder(slot, pattern)))
        return false;
    selectAfterDrop(slot, shownBefore, false);
    return true;
}

void Arranger::selectAfterDrop(OrderSlot landing, Identity shownBefore, bool isNew)
{
    const auto kept = placeKeptByLoop(shownBefore);
    if (kept && *kept != landing.place)
        workspace.selectInOrder(*kept, workspace.selectedRow());
    else if (isNew && !kept)
        workspace.selectNew(landing.place, landing.row);
    else
        workspace.selectDropped(landing);
}

// Where the column on screen is now, if the music would follow the screen to another one. Then the screen stays there.
std::optional<int> Arranger::placeKeptByLoop(Identity shownBefore) const
{
    const bool musicFollowsScreen = workspace.isPlaying() && workspace.isLooping() && !workspace.group();
    return musicFollowsScreen ? findPlace(editor.song().order, shownBefore) : std::nullopt;
}

bool Arranger::addPatternIn(OrderSlot slot)
{
    const Command add{"Add pattern", std::nullopt, [slot](Song& song) -> Status {
                          if (slot.place == std::ssize(song.order))
                              song.order.emplace_back();
                          return iconsequence::addPatternIn(slot).change(song);
                      }};
    if (!workspace.change(add))
        return false;
    workspace.selectNew(slot.place, slot.row);
    return true;
}

RightClicked Arranger::copyAt(OrderSlot slot, std::optional<OrderSlot> selected, CopyOfPattern kind)
{
    if (kind == CopyOfPattern::withSameNumber && patternIn(slot))
        return takeOutOrCopyInto(slot, selected);
    if (const auto box = block()) {
        const auto to = box->movedTo(slot);
        const bool overlaps = to.places.first <= box->places.last && box->places.first <= to.places.last &&
                              to.firstRow <= box->lastRow && box->firstRow <= to.lastRow;
        if (overlaps || to.lastRow >= rowCount || to.places.last >= mostOrderEntries)
            return RightClicked::nothing;
        return dropBlock(*box, {slot}, kind) ? RightClicked::copied : RightClicked::nothing;
    }
    if (!selected || *selected == slot)
        return RightClicked::nothing;
    if (!patternIn(*selected)) {
        if (!patternIn(slot) || !workspace.change(copyPatternTo(slot, *selected, kind)))
            return RightClicked::nothing;
        workspace.selectNew(selected->place, selected->row);
        return RightClicked::copiedBack;
    }
    return placeCopy(*selected, slot, kind);
}

RightClicked Arranger::takeOutOrCopyInto(OrderSlot slot, std::optional<OrderSlot> selected)
{
    if (patternIn(slot)) {
        auto source = block();
        const auto columnsBefore = editor.song().order.size();
        if (!carryOut(planToEmpty(slot)))
            return RightClicked::nothing;
        const bool removedColumn = editor.song().order.size() < columnsBefore;
        if (source && removedColumn) {
            if (slot.place < source->places.first)
                --source->places.first;
            if (slot.place <= source->places.last)
                --source->places.last;
        }
        if (source && source->places.first <= source->places.last && !patternsIn(editor.song().order, *source).empty())
            rememberBlock(*source);
        return removedColumn ? RightClicked::tookColumn : RightClicked::tookPattern;
    }
    if (!selected || !patternIn(*selected)) {
        workspace.say(needsOnePattern);
        return RightClicked::nothing;
    }
    return placeCopy(*selected, slot, CopyOfPattern::withNewNumber);
}

RightClicked Arranger::placeCopy(OrderSlot source, OrderSlot slot, CopyOfPattern kind)
{
    if (!workspace.change(copyPatternTo(source, slot, kind)))
        return RightClicked::nothing;
    workspace.selectRightClickCopy(slot, source);
    return RightClicked::copied;
}

std::optional<PatternId> Arranger::patternIn(OrderSlot slot) const
{
    const auto& order = editor.song().order;
    return slot.place < std::ssize(order) ? order[static_cast<std::size_t>(slot.place)].at(slot.row) : std::nullopt;
}

void Arranger::songChanged()
{
    const Song& song = editor.song();
    if (copiedFrom == song.identity.value && copiedInTrackLock != song.trackLock)
        copied = {};
}

std::optional<Error> Arranger::whyNotPaste() const
{
    if (copied.isEmpty() || !desk.hasOpen(*copiedFrom))
        return cannot("Nothing is copied yet. Select a group and press Copy first.");
    if (copiedFrom == editor.song().identity.value)
        return std::nullopt;
    return cannot(copiedIn == WhichSong::a ? "This group was copied in X. It can only be pasted there."
                                           : "This group was copied in Y. It can only be pasted there.");
}

void Arranger::selectBlock(std::optional<PatternBlock> block)
{
    blocks.clear();
    if (block && !patternsIn(editor.song().order, *block).empty())
        rememberBlock(*block);
}

void Arranger::rememberBlock(const PatternBlock& block)
{
    const auto& order = editor.song().order;
    std::erase_if(blocks, [&](const BlockInOrder& then) { return isSameOrder(then.order, order); });
    blocks.push_back({order, block.cells.value_or(CellSelection{cellBox(block)})});
    if (blocks.size() > EditorOptions{}.mostUndoSteps + 1) // One before each step that can be undone, and the last one.
        blocks.pop_front();
}

void Arranger::selectCells(const CellSelection& selection)
{
    blocks.clear();
    blocks.push_back({editor.song().order, selection});
}

std::optional<PatternBlock> Arranger::block() const
{
    if (const auto selection = selectedCells())
        return patternBlock(selection->activeBox());
    return std::nullopt;
}

std::optional<CellSelection> Arranger::selectedCells() const
{
    const auto now = std::ranges::find_if(
        blocks, [&](const BlockInOrder& then) { return isSameOrder(then.order, editor.song().order); });
    return now != blocks.end() ? std::optional(now->cells) : std::nullopt;
}

bool Arranger::canDropBlock(const PatternBlock& from, const DropTarget& to, std::optional<CopyOfPattern> copies) const
{
    return editor.check(dropAt(from, to, copies)).ok();
}

bool Arranger::dropBlock(const PatternBlock& from, const DropTarget& to, std::optional<CopyOfPattern> copies)
{
    const auto whole = workspace.movingColumn();
    const auto& order = editor.song().order;
    const auto landed = copies ? songs::dropBlock(order, from, columnsOf(order, from), to) : moveBlock(order, from, to);
    const auto shownBefore = workspace.shownColumn().identity;
    const int distance = workspace.shownPlace() - from.places.first;
    if (!workspace.change(dropAt(from, to, copies)))
        return false;
    rememberBlock(landed.block);
    // Its column has gone when all its patterns have moved to another one.
    const auto& [first, last] = landed.block.places;
    const int place = findPlace(editor.song().order, shownBefore).value_or(std::clamp(first + distance, first, last));
    if (place != workspace.shownPlace())
        workspace.selectInOrder(place, workspace.selectedRow());
    return true;
}

DropTarget Arranger::rightOf(const PatternBlock& box) const
{
    const int width = sizeOf(box.places);
    const int first = box.places.first + width;
    bool isTaken = false;
    for (int place = first; place < first + width && !isTaken; ++place)
        for (int row = box.firstRow; row <= box.lastRow && !isTaken; ++row)
            isTaken = patternIn({place, row}).has_value();
    return {.slot = {box.places.last + 1, box.firstRow}, .isNewColumn = isTaken};
}

static Command repeatPatterns(BoxRepeats repeats)
{
    return {"Repeat patterns", std::nullopt, [repeats](Song& song) -> Status {
                const auto box = repeats.source;
                for (int place = box.getRight(); place < repeats.end; ++place) {
                    if (place == std::ssize(song.order))
                        song.order.emplace_back();
                    const auto& from = song.order.at(static_cast<std::size_t>(repeats.sourceColumn(place)));
                    auto& to = song.order.at(static_cast<std::size_t>(place));
                    for (int row = box.getY(); row < box.getBottom(); ++row)
                        if (from.at(row))
                            to.at(row) = from.at(row);
                    if (!to.isEmpty())
                        continue;

                    // A song cannot hold a blank column. Keep the gap silent in a row outside the box.
                    int row = 0;
                    while (!from.at(row))
                        ++row;
                    if (auto added = iconsequence::addPatternIn({place, row}).change(song); !added)
                        return added;
                }
                return Done{};
            }};
}

std::vector<Column> Arranger::previewRepeats(const BoxRepeats& repeats) const
{
    Song preview = editor.song();
    if (!repeatPatterns(repeats).change(preview))
        return {};
    return std::move(preview.order);
}

bool Arranger::rotate(const std::vector<Column>& order)
{
    const auto selection = selectedCells();
    if (!selection || order == editor.song().order)
        return false;
    const Command rotatePatterns{"Rotate patterns", std::nullopt, [order](Song& song) -> Status {
                                     song.order = order;
                                     return Done{};
                                 }};
    if (!workspace.change(rotatePatterns))
        return false;
    rememberBlock(selectedBlock(*selection));
    return true;
}

bool Arranger::repeatBox(const BoxRepeats& repeats)
{
    if (!workspace.change(repeatPatterns(repeats)))
        return false;
    const auto box = repeats.source;
    rememberBlock({{box.getX(), box.getRight() - 1}, box.getY(), box.getBottom() - 1});
    return true;
}

bool Arranger::eraseStroke(const EraseStroke& stroke)
{
    std::vector<OrderSlot> patterns;
    for (const auto& [place, row] : std::views::reverse(stroke.cells))
        if (patternIn({place, row}))
            patterns.push_back({place, row});
    return !patterns.empty() && carryOut(planToErase(std::move(patterns)));
}

bool Arranger::eraseRow(const PatternBlock& row)
{
    const auto planned = planForBlock(Action::remove, row);
    return planned && carryOut(planned.value());
}

Result<Arranger::Plan> Arranger::planForBlock(Action action, const PatternBlock& box) const
{
    const int shown = workspace.shownPlace();
    if (const auto copies = copiesOf(action))
        return Plan{dropAt(box, rightOf(box), copies), shown};
    if (action != Action::remove)
        return cannot(endBoxFirst);
    return planToErase(patternsIn(editor.song().order, box));
}

// Both the box and the stroke supply occupied slots in descending column order.
Arranger::Plan Arranger::planToErase(std::vector<OrderSlot> patterns) const
{
    const auto& order = editor.song().order;
    const int shown = workspace.shownPlace();
    int gone = 0, goneBefore = 0;
    auto slot = patterns.begin();
    while (slot != patterns.end()) {
        const int place = slot->place;
        auto column = order.at(static_cast<std::size_t>(place));
        while (slot != patterns.end() && slot->place == place) {
            column.at(slot->row).reset();
            ++slot;
        }
        if (column.isEmpty()) {
            ++gone;
            if (place < shown)
                ++goneBefore;
        }
    }
    const int lastPlace = static_cast<int>(order.size()) - gone - 1;
    return {.command = takeOut(std::move(patterns)), .shownPlace = std::min(shown - goneBefore, lastPlace)};
}

Result<Arranger::Plan> Arranger::plan(Action action) const
{
    if (const auto selection = selectedCells(); selection && !isPaste(action))
        return planForBlock(action, selectedBlock(*selection));
    if (action == Action::remove)
        if (const auto group = deleteGroup())
            return planToRemove(*group);
    const auto slot = workspace.selectedSlot();
    return slot && !isPaste(action) ? planForSlot(action, *slot) : planForColumn(action);
}

Result<Arranger::Plan> Arranger::planForSlot(Action action, OrderSlot slot) const
{
    const auto pattern = patternIn(slot);
    const int next = slot.place + 1;
    if (action == Action::addNew)
        return pattern ? Plan{addPatternAfter(slot), next} : Plan{iconsequence::addPatternIn(slot), slot.place};
    if (!pattern)
        return cannot(emptySlot);

    switch (action) {
    case Action::clone:
        return Plan{iconsequence::copyPattern(slot), next};
    case Action::repeat:
        return Plan{repeatPattern(slot), next};
    case Action::remove:
        return planToEmpty(slot);
    case Action::numberDown:
        return Plan{setInOrder(slot, neighbour(*pattern, -1)), slot.place};
    case Action::numberUp:
        return Plan{setInOrder(slot, neighbour(*pattern, 1)), slot.place};
    default:
        return cannot("This does not change the song.");
    }
}

Result<Arranger::Plan> Arranger::planForColumn(Action action) const
{
    const int shown = workspace.shownPlace();
    const int next = shown + 1;
    // The last of the new columns is shown, so that pressing the button again carries on from there.
    const int lastPasted = shown + static_cast<int>(copied.columns.size());
    switch (action) {
    case Action::addNew:
        return Plan{addColumn(next), next};
    case Action::clone:
        return Plan{copyColumn(shown), next};
    case Action::repeat:
        return Plan{insertInOrder(next, workspace.shownColumn()), next};
    case Action::remove:
        return planToRemove({shown, shown});
    case Action::numberDown:
    case Action::numberUp:
        return cannot(needsOnePattern);
    case Action::pasteClones:
    case Action::pasteRepeats: {
        if (const auto reason = whyNotPaste())
            return *reason;
        auto paste = action == Action::pasteClones ? pasteAsCopies(copied, next)
                                                   : insertGroupInOrder(next, copied.columns);
        paste.change = [insert = std::move(paste.change), next, lastPasted](Song& song) -> Status {
            if (auto done = insert(song); !done)
                return done;
            return fillGaps(song, {next, lastPasted});
        };
        return Plan{std::move(paste), lastPasted};
    }
    case Action::copyGroup:
        break;
    }
    return cannot("This does not change the song.");
}

// The next position moves into view, or the one before when there is no next one.
Arranger::Plan Arranger::planToRemove(const PlaceRange& range) const
{
    const int count = sizeOf(range);
    const int shown = workspace.shownPlace();
    const int shifted = shown - std::clamp(shown - range.first, 0, count);
    const int lastPlace = static_cast<int>(editor.song().order.size()) - count - 1;
    return {.command = removeFromOrder(range.first, count), .shownPlace = std::min(shifted, lastPlace)};
}

// A column goes away with its last pattern.
Arranger::Plan Arranger::planToEmpty(OrderSlot slot) const
{
    const auto& column = editor.song().order[static_cast<std::size_t>(slot.place)];
    const bool isAlone = column == Column::with(*patternIn(slot), slot.row);
    return {.command = removeFromColumn(slot),
            .shownPlace = isAlone ? planToRemove({slot.place, slot.place}).shownPlace : workspace.shownPlace(),
            .emptiesSelected = slot == workspace.selectedSlot()};
}

bool Arranger::carryOut(const Plan& planned, HeldSlider heldButton, bool isNew)
{
    tookOutCopy = planned.emptiesSelected && workspace.takeOutCopy(planned.command, heldButton);
    if (tookOutCopy)
        return true;
    if (!workspace.change(planned.command, heldButton))
        return false; // The Workspace has said why.
    const auto row = workspace.selectedRow();
    if (isNew)
        workspace.selectNew(planned.shownPlace, row);
    else
        workspace.selectInOrder(planned.shownPlace, row);
    return true;
}

} // namespace iconsequence::songs
