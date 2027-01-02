#include "GridTools.h"

#include "../../controls/Workspace.h"
#include "core/edit/Editor.h"
#include "core/edit/NewPattern.h"
#include "core/edit/Refused.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace iconsequence::mcp {

namespace grid_detail {

struct PatternTarget {
    PatternId id;
};

struct ColumnTarget {
    int place = 0;
};

using NoteTarget = std::variant<PatternTarget, ColumnTarget>;

struct PatternRegion {
    int firstPlace = 0;
    int lastPlace = 0;
    int firstRow = 0;
    int lastRow = rowCount - 1;
};

struct NoteEditOp {
    enum class Kind { setNote, editNote, stop, patternBreak, clear };

    int track = 0;
    int step = 0;
    Kind kind = Kind::setNote;
    std::optional<Pitch> pitch;
    std::optional<Velocity> velocity;
    std::optional<int> length;
    std::optional<NoteOffset> offset;
    std::optional<bool> glide;
    std::optional<InstrumentNumber> instrument;
    bool clearOwnStop = false;
};

struct CopiedPatternRegion {
    int width = 0;
    int firstRow = 0;
    int lastRow = rowCount - 1;
    std::vector<Column> columns;
    std::vector<Pattern> patterns;
    Identity songIdentity;
    bool trackLock = false;
};

struct PatternClipboard {
    std::optional<CopiedPatternRegion> copied;
};

const juce::NamedValueSet& argsOf(const juce::var& arguments)
{
    static const juce::NamedValueSet empty;
    const auto* obj = arguments.getDynamicObject();
    return obj != nullptr ? obj->getProperties() : empty;
}

juce::var makeArrayProperty(const juce::String& description, const juce::var& itemSchema)
{
    auto prop = makeObject();
    prop->setProperty("type", "array");
    prop->setProperty("description", description);
    prop->setProperty("items", itemSchema);
    return toVar(prop);
}

juce::var makeNullableIntegerProperty(const juce::String& description, std::optional<int> minimum = std::nullopt,
                                      std::optional<int> maximum = std::nullopt)
{
    auto prop = makeObject();
    juce::Array<juce::var> types;
    types.add("integer");
    types.add("null");
    prop->setProperty("type", types);
    prop->setProperty("description", description);
    if (minimum)
        prop->setProperty("minimum", *minimum);
    if (maximum)
        prop->setProperty("maximum", *maximum);
    return toVar(prop);
}

void addTargetProperties(const juce::DynamicObject::Ptr& props)
{
    props->setProperty("patternId",
                       makeIntegerProperty("0-based pattern ID (0-999, tracks 0-3). Mutually exclusive with 'place'.",
                                           0, mostPatterns - 1));
    props->setProperty("place", makeIntegerProperty(
                                    "0-based column index in the playing order (tracks 0-15). Defaults to shownPlace.",
                                    0, mostOrderEntries - 1));
}

void addNoteRegionProperties(const juce::DynamicObject::Ptr& props)
{
    props->setProperty("firstTrack", makeIntegerProperty("First track (inclusive, 0-3 for patternId or 0-15 for place).",
                                                         0, trackCount - 1));
    props->setProperty("lastTrack", makeIntegerProperty("Last track (inclusive, 0-3 for patternId or 0-15 for place).",
                                                        0, trackCount - 1));
    props->setProperty("firstStep", makeIntegerProperty("First step (inclusive, 0-31).", 0, stepCount - 1));
    props->setProperty("lastStep", makeIntegerProperty("Last step (inclusive, 0-31).", 0, stepCount - 1));
}

void addPatternRegionProperties(const juce::DynamicObject::Ptr& props)
{
    props->setProperty("firstPlace",
                       makeIntegerProperty("First 0-based column index (inclusive).", 0, mostOrderEntries - 1));
    props->setProperty("lastPlace",
                       makeIntegerProperty("Last 0-based column index (inclusive).", 0, mostOrderEntries - 1));
    props->setProperty("firstRow", makeIntegerProperty("First 0-based row (0-3, defaults to 0).", 0, rowCount - 1));
    props->setProperty("lastRow", makeIntegerProperty("Last 0-based row (0-3, defaults to 3).", 0, rowCount - 1));
}

juce::String validOffsetsText()
{
    return "0, 3, 6, 8, 9, 12, 15, 16, 18, 21";
}

int maxTracksFor(const NoteTarget& target)
{
    return std::holds_alternative<PatternTarget>(target) ? tracksInPattern : trackCount;
}

std::optional<int> firstPlaceOf(const Song& song, PatternId id)
{
    for (int place = 0; place < static_cast<int>(song.order.size()); ++place)
        if (song.order[static_cast<std::size_t>(place)].holds(id))
            return place;
    return std::nullopt;
}

std::optional<NoteTarget> parseNoteTarget(const juce::NamedValueSet& args, const Song& song, const Workspace& workspace,
                                          juce::String& error)
{
    const auto patternId = getStrictInt(args, "patternId", false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const auto place = getStrictInt(args, "place", false, error);
    if (error.isNotEmpty())
        return std::nullopt;

    if (patternId && place) {
        error = "Specify either 'patternId' or 'place', not both.";
        return std::nullopt;
    }

    if (patternId) {
        if (*patternId < 0 || *patternId >= mostPatterns) {
            error = "Argument 'patternId' must be between 0 and " + juce::String(mostPatterns - 1) + ".";
            return std::nullopt;
        }
        const PatternId id = patternWithNumber(*patternId);
        if (song.findPattern(id) == nullptr) {
            error = "Pattern " + juce::String(*patternId) + " does not exist.";
            return std::nullopt;
        }
        return PatternTarget{id};
    }

    const int orderSize = static_cast<int>(song.order.size());
    if (place) {
        if (*place < 0 || *place >= orderSize) {
            error = "Argument 'place' must be between 0 and " + juce::String(orderSize - 1) + ".";
            return std::nullopt;
        }
        return ColumnTarget{*place};
    }

    return ColumnTarget{workspace.shownPlace()};
}

std::optional<int> parseTrack(const juce::NamedValueSet& args, const juce::Identifier& key, int maxTracks,
                              bool required, juce::String& error)
{
    const auto track = getStrictInt(args, key, required, error);
    if (error.isNotEmpty() || !track)
        return std::nullopt;
    if (*track < 0 || *track >= maxTracks) {
        error = "Argument '" + key.toString() + "' must be between 0 and " + juce::String(maxTracks - 1) + ".";
        return std::nullopt;
    }
    return track;
}

std::optional<int> parseStep(const juce::NamedValueSet& args, const juce::Identifier& key, bool required,
                             juce::String& error)
{
    const auto step = getStrictInt(args, key, required, error);
    if (error.isNotEmpty() || !step)
        return std::nullopt;
    if (*step < 0 || *step >= stepCount) {
        error = "Argument '" + key.toString() + "' must be between 0 and " + juce::String(stepCount - 1) + ".";
        return std::nullopt;
    }
    return step;
}

std::optional<Pitch> parsePitch(const juce::NamedValueSet& args, bool required, juce::String& error)
{
    const auto raw = getStrictInt(args, "pitch", required, error);
    if (error.isNotEmpty() || !raw)
        return std::nullopt;
    const auto pitch = Pitch::from(*raw);
    if (!pitch) {
        error = "Argument 'pitch' must be between " + juce::String(Pitch::lowest) + " and " +
                juce::String(Pitch::highest) + ".";
        return std::nullopt;
    }
    return pitch;
}

std::optional<Velocity> parseVelocity(const juce::NamedValueSet& args, bool required, juce::String& error)
{
    const auto raw = getStrictInt(args, "velocity", required, error);
    if (error.isNotEmpty() || !raw)
        return std::nullopt;
    const auto velocity = Velocity::from(*raw);
    if (!velocity) {
        error = "Argument 'velocity' must be between " + juce::String(Velocity::lowest) + " and " +
                juce::String(Velocity::highest) + ".";
        return std::nullopt;
    }
    return velocity;
}

std::optional<NoteOffset> parseOffset(const juce::NamedValueSet& args, bool required, juce::String& error)
{
    const auto raw = getStrictInt(args, "offset", required, error);
    if (error.isNotEmpty() || !raw)
        return std::nullopt;
    if (std::ranges::find(NoteOffset::choices, *raw) == NoteOffset::choices.end()) {
        error = "Argument 'offset' must be one of: " + validOffsetsText() + ".";
        return std::nullopt;
    }
    return NoteOffset{*raw};
}

std::optional<InstrumentNumber> parseInstrument(const juce::NamedValueSet& args, const Song& song, bool required,
                                                juce::String& error)
{
    const auto raw = getStrictInt(args, "instrument", required, error);
    if (error.isNotEmpty() || !raw)
        return std::nullopt;
    const auto number = InstrumentNumber::from(*raw);
    if (!number || song.findInstrument(*number) == nullptr) {
        error = "Argument 'instrument' must be an existing instrument between 1 and " +
                juce::String(static_cast<int>(song.instruments.size())) + ".";
        return std::nullopt;
    }
    return number;
}

std::optional<int> parseNoteLength(const juce::NamedValueSet& args, int step, juce::String& error)
{
    const auto raw = getStrictInt(args, "length", false, error);
    if (error.isNotEmpty() || !raw)
        return std::nullopt;
    const int maxLength = stepCount - step;
    if (*raw < 1 || *raw > maxLength) {
        error = "Argument 'length' must be between 1 and " + juce::String(maxLength) + " for step " +
                juce::String(step) + ".";
        return std::nullopt;
    }
    return raw;
}

std::optional<SlotRect> parseNoteRect(const juce::NamedValueSet& args, int maxTracks, juce::String& error)
{
    const auto firstTrack = parseTrack(args, "firstTrack", maxTracks, false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const auto lastTrack = parseTrack(args, "lastTrack", maxTracks, false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const auto firstStep = parseStep(args, "firstStep", false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const auto lastStep = parseStep(args, "lastStep", false, error);
    if (error.isNotEmpty())
        return std::nullopt;

    const int t0 = firstTrack.value_or(0);
    const int t1 = lastTrack.value_or(maxTracks - 1);
    const int s0 = firstStep.value_or(0);
    const int s1 = lastStep.value_or(stepCount - 1);
    if (t0 > t1) {
        error = "Argument 'firstTrack' must be <= 'lastTrack'.";
        return std::nullopt;
    }
    if (s0 > s1) {
        error = "Argument 'firstStep' must be <= 'lastStep'.";
        return std::nullopt;
    }
    return SlotRect{.track = t0, .step = s0, .tracks = t1 - t0 + 1, .steps = s1 - s0 + 1};
}

std::optional<PatternRegion> parsePatternRegion(const juce::NamedValueSet& args, int orderSize, bool requirePlaces,
                                                juce::String& error)
{
    const auto firstPlace = getStrictInt(args, "firstPlace", requirePlaces, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const auto lastPlace = getStrictInt(args, "lastPlace", requirePlaces, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const auto firstRow = getStrictInt(args, "firstRow", false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const auto lastRow = getStrictInt(args, "lastRow", false, error);
    if (error.isNotEmpty())
        return std::nullopt;

    const int p0 = firstPlace.value_or(0);
    const int p1 = lastPlace.value_or(orderSize - 1);
    if (p0 < 0 || p0 >= orderSize || p1 < 0 || p1 >= orderSize) {
        error = "Place range must lie between 0 and " + juce::String(orderSize - 1) + ".";
        return std::nullopt;
    }
    if (p0 > p1) {
        error = "Argument 'firstPlace' must be <= 'lastPlace'.";
        return std::nullopt;
    }

    const int r0 = firstRow.value_or(0);
    const int r1 = lastRow.value_or(rowCount - 1);
    if (r0 < 0 || r0 >= rowCount || r1 < 0 || r1 >= rowCount) {
        error = "Row range must lie between 0 and " + juce::String(rowCount - 1) + ".";
        return std::nullopt;
    }
    if (r0 > r1) {
        error = "Argument 'firstRow' must be <= 'lastRow'.";
        return std::nullopt;
    }

    return PatternRegion{.firstPlace = p0, .lastPlace = p1, .firstRow = r0, .lastRow = r1};
}

std::optional<CopyOfPattern> parseCopyMode(const juce::NamedValueSet& args, const juce::String& defaultMode,
                                           juce::String& error)
{
    const auto raw = getStrictString(args, "mode", false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const juce::String mode = raw.value_or(defaultMode);
    if (mode == "same_id")
        return CopyOfPattern::withSameNumber;
    if (mode == "clone")
        return CopyOfPattern::withNewNumber;
    error = "Argument 'mode' must be 'same_id' or 'clone'.";
    return std::nullopt;
}

std::pair<int, const char*> computeNoteLength(const TrackSlots& slots, int step, int playedSteps)
{
    const int limit = step < playedSteps ? playedSteps : stepCount;
    for (int s = step + 1; s < limit; ++s) {
        const Slot& next = slots[static_cast<std::size_t>(s)];
        if (std::holds_alternative<Note>(next))
            return {s - step, "note"};
        if (std::holds_alternative<Stop>(next))
            return {s - step, "stop"};
        if (std::holds_alternative<PatternBreak>(next))
            return {s - step, "break"};
    }
    if (step >= playedSteps)
        return {stepCount - step, "after_end"};
    return {playedSteps - step, playedSteps < stepCount ? "break" : "pattern_end"};
}

void clearOwnStopAfter(TrackSlots& slots, int step)
{
    for (int s = step + 1; s < stepCount; ++s) {
        Slot& slot = slots[static_cast<std::size_t>(s)];
        if (std::holds_alternative<Empty>(slot))
            continue;
        if (std::holds_alternative<Stop>(slot))
            slot = Empty{};
        return;
    }
}

void applyNoteLength(TrackSlots& slots, int step, int length)
{
    clearOwnStopAfter(slots, step);
    const int stopStep = step + length;
    bool interruptedBeforeStop = false;
    for (int s = step + 1; s < stopStep && s < stepCount; ++s) {
        Slot& slot = slots[static_cast<std::size_t>(s)];
        if (std::holds_alternative<Stop>(slot)) {
            slot = Empty{};
        } else if (!std::holds_alternative<Empty>(slot)) {
            interruptedBeforeStop = true;
            break;
        }
    }
    if (!interruptedBeforeStop && stopStep < stepCount &&
        std::holds_alternative<Empty>(slots[static_cast<std::size_t>(stopStep)]))
        slots[static_cast<std::size_t>(stopStep)] = Stop{};
}

juce::DynamicObject::Ptr serializeNote(const Song& song, const TrackSlots& trackSlots, int track, int step,
                                       int playedSteps, bool isColumnMode, const Note& note)
{
    const auto [length, stoppedBy] = computeNoteLength(trackSlots, step, playedSteps);
    auto item = makeObject();
    item->setProperty("track", track);
    item->setProperty("step", step);
    item->setProperty("kind", "note");
    item->setProperty("pitch", note.pitch.value());
    item->setProperty("velocity", note.velocity.value());
    item->setProperty("length", length);
    item->setProperty("stoppedBy", stoppedBy);
    item->setProperty("offset", note.offset.parts());
    item->setProperty("offsetFraction", note.offset.fraction());
    item->setProperty("glide", note.glide);
    item->setProperty("instrument", note.instrument.value());
    if (isColumnMode)
        item->setProperty("effectiveInstrument", instrumentOn(song, track, note).value());
    if (note.arp) {
        juce::Array<juce::var> arpPitches;
        for (std::size_t i = 0; i < ArpPitches::count; ++i) {
            if (const auto semi = note.arp->at(i))
                arpPitches.add(*semi);
            else
                arpPitches.add(juce::var());
        }
        item->setProperty("arp", arpPitches);
    }
    return item;
}

juce::DynamicObject::Ptr serializeSlot(const Song& song, const TrackSlots& trackSlots, int track, int step,
                                       int playedSteps, bool isColumnMode)
{
    const Slot& slot = trackSlots[static_cast<std::size_t>(step)];
    if (const auto* note = std::get_if<Note>(&slot))
        return serializeNote(song, trackSlots, track, step, playedSteps, isColumnMode, *note);

    auto item = makeObject();
    item->setProperty("track", track);
    item->setProperty("step", step);
    if (std::holds_alternative<Stop>(slot))
        item->setProperty("kind", "stop");
    else if (std::holds_alternative<PatternBreak>(slot))
        item->setProperty("kind", "break");
    else
        item->setProperty("kind", "empty");
    return item;
}

std::optional<juce::String> applyCommand(ToolContext& ctx, const Command& command)
{
    if (ctx.workspace.change(command))
        return std::nullopt;
    const Status checked = ctx.editor.check(command);
    if (!checked)
        return juce::String::fromUTF8(checked.error().message.c_str());
    return juce::String("Edit could not be applied.");
}

void reverseNotes(TrackSlots& track, const SlotRect& region)
{
    const auto before = track;
    const auto first = track.begin() + region.step;
    std::reverse(first, first + region.steps);
    // The note just before the range can also gain a new neighbour.
    const int end = std::min(region.step + region.steps, stepCount - 1);
    for (int step = std::max(0, region.step - 1); step < end; ++step)
        if (track.at(step) != before.at(step) || track.at(step + 1) != before.at(step + 1))
            resolveNoteOffsets(track, step, NoteEdit::offset);
}

Status writeColumnChanges(Song& song, int place, const SlotGrid& before, const SlotGrid& after)
{
    for (int track = 0; track < trackCount; ++track) {
        for (int step = 0; step < stepCount; ++step) {
            const SlotPosition pos{track, step};
            if (after.at(pos) == before.at(pos))
                continue;
            auto& cell = song.order.at(static_cast<std::size_t>(place)).at(rowOf(track));
            if (!cell)
                if (const Status status = putEmptyPattern(song, cell); !status)
                    return status;
            song.findPattern(*cell)->at(inPattern(pos)) = after.at(pos);
        }
    }
    return Done{};
}

Status applySingleNoteEdit(const Song& song, TrackSlots& trackSlots, const NoteEditOp& op,
                           InstrumentNumber defaultInstrument)
{
    Slot& slot = trackSlots[static_cast<std::size_t>(op.step)];
    switch (op.kind) {
    case NoteEditOp::Kind::setNote: {
        const InstrumentNumber inst = op.instrument.value_or(defaultInstrument);
        if (song.findInstrument(inst) == nullptr)
            return refused("Instrument does not exist.");
        Note note;
        note.pitch = *op.pitch;
        note.velocity = op.velocity.value_or(Velocity{127});
        note.offset = op.offset.value_or(NoteOffset{});
        note.glide = op.glide.value_or(false);
        note.instrument = inst;
        slot = note;
        if (op.length)
            applyNoteLength(trackSlots, op.step, *op.length);
        return Done{};
    }
    case NoteEditOp::Kind::editNote: {
        auto* note = std::get_if<Note>(&slot);
        if (note == nullptr)
            return refused("No note exists at track " + std::to_string(op.track) + ", step " +
                           std::to_string(op.step) + ".");
        if (op.instrument) {
            if (song.findInstrument(*op.instrument) == nullptr)
                return refused("Instrument does not exist.");
            note->instrument = *op.instrument;
        }
        if (op.pitch)
            note->pitch = *op.pitch;
        if (op.velocity)
            note->velocity = *op.velocity;
        if (op.offset)
            note->offset = *op.offset;
        if (op.glide)
            note->glide = *op.glide;
        if (op.length)
            applyNoteLength(trackSlots, op.step, *op.length);
        return Done{};
    }
    case NoteEditOp::Kind::stop:
        slot = Stop{};
        return Done{};
    case NoteEditOp::Kind::patternBreak:
        slot = PatternBreak{};
        return Done{};
    case NoteEditOp::Kind::clear:
        if (op.clearOwnStop && std::holds_alternative<Note>(slot))
            clearOwnStopAfter(trackSlots, op.step);
        slot = Empty{};
        return Done{};
    }
    return Done{};
}

template <typename Tracks>
Status applyNoteEdits(const Song& song, Tracks& tracks, const std::vector<NoteEditOp>& ops,
                      InstrumentNumber defaultInstrument)
{
    for (const auto& op : ops) {
        auto& track = tracks.at(static_cast<std::size_t>(op.track));
        if (const auto status = applySingleNoteEdit(song, track, op, defaultInstrument); !status)
            return status;
    }
    return Done{};
}

template <typename Resolve>
void resolveEditedOffsets(const std::vector<NoteEditOp>& ops, Resolve resolve)
{
    for (const auto& op : ops) {
        if (op.kind == NoteEditOp::Kind::setNote)
            resolve(op, NoteEdit::placement);
        else if (op.offset)
            resolve(op, NoteEdit::offset);
    }
}

Command makeNoteEditsCommand(std::string label, const NoteTarget& target, std::vector<NoteEditOp> ops,
                             InstrumentNumber defaultInstrument, const Song& currentSong)
{
    if (const auto* patTarget = std::get_if<PatternTarget>(&target)) {
        const PatternId id = patTarget->id;
        return {std::move(label), firstPlaceOf(currentSong, id),
                [id, ops = std::move(ops), defaultInstrument](Song& song) -> Status {
                    Pattern* pattern = song.findPattern(id);
                    if (pattern == nullptr)
                        return refused("That pattern is no longer in the song.");
                    if (const auto status = applyNoteEdits(song, pattern->slots, ops, defaultInstrument); !status)
                        return status;
                    resolveEditedOffsets(ops, [&](const NoteEditOp& op, NoteEdit edit) {
                        resolveNoteOffsets(pattern->slots.at(static_cast<std::size_t>(op.track)), op.step, edit);
                    });
                    return Done{};
                }};
    }

    const int place = std::get<ColumnTarget>(target).place;
    return {std::move(label), place, [place, ops = std::move(ops), defaultInstrument](Song& song) -> Status {
                if (place < 0 || place >= static_cast<int>(song.order.size()))
                    return refused("That position is no longer in the song.");
                const SlotGrid before = slotsOf(song, song.order.at(static_cast<std::size_t>(place)));
                SlotGrid after = before;
                if (const auto status = applyNoteEdits(song, after.slots, ops, defaultInstrument); !status)
                    return status;
                if (const auto status = writeColumnChanges(song, place, before, after); !status)
                    return status;
                resolveEditedOffsets(ops, [&](const NoteEditOp& op, NoteEdit edit) {
                    resolveNoteOffsets(song, place, {op.track, op.step}, edit);
                });
                return Done{};
            }};
}

std::optional<NoteEditOp> parseBatchEditItem(const juce::var& itemVar, const Song& song, int maxTracks,
                                             int itemIndex, juce::String& error)
{
    const auto* obj = itemVar.getDynamicObject();
    if (obj == nullptr) {
        error = "Edit entry at index " + juce::String(itemIndex) + " must be an object.";
        return std::nullopt;
    }
    const auto& args = obj->getProperties();
    const auto track = parseTrack(args, "track", maxTracks, true, error);
    if (!track)
        return std::nullopt;
    const auto step = parseStep(args, "step", true, error);
    if (!step)
        return std::nullopt;
    const auto kindStr = getStrictString(args, "kind", true, error);
    if (!kindStr)
        return std::nullopt;

    NoteEditOp op;
    op.track = *track;
    op.step = *step;

    if (*kindStr == "note") {
        op.kind = NoteEditOp::Kind::setNote;
        op.pitch = parsePitch(args, true, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.velocity = parseVelocity(args, false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.length = parseNoteLength(args, *step, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.offset = parseOffset(args, false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.glide = getStrictBool(args, "glide", false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.instrument = parseInstrument(args, song, false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        return op;
    }

    if (*kindStr == "edit") {
        op.kind = NoteEditOp::Kind::editNote;
        op.pitch = parsePitch(args, false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.velocity = parseVelocity(args, false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.length = parseNoteLength(args, *step, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.offset = parseOffset(args, false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.glide = getStrictBool(args, "glide", false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.instrument = parseInstrument(args, song, false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        if (!op.pitch && !op.velocity && !op.length && !op.offset && !op.glide && !op.instrument) {
            error = "Edit entry at index " + juce::String(itemIndex) + " must specify at least one field to change.";
            return std::nullopt;
        }
        return op;
    }

    if (*kindStr == "stop") {
        op.kind = NoteEditOp::Kind::stop;
        return op;
    }
    if (*kindStr == "break") {
        op.kind = NoteEditOp::Kind::patternBreak;
        return op;
    }
    if (*kindStr == "empty") {
        op.kind = NoteEditOp::Kind::clear;
        const auto clearOwn = getStrictBool(args, "clearOwnStop", false, error);
        if (error.isNotEmpty())
            return std::nullopt;
        op.clearOwnStop = clearOwn.value_or(false);
        return op;
    }

    error = "Edit entry at index " + juce::String(itemIndex) +
            " has invalid kind '" + *kindStr + "'. Expected 'note', 'edit', 'stop', 'break', or 'empty'.";
    return std::nullopt;
}

void addUndoFields(const juce::DynamicObject::Ptr& payload, const Editor& editor)
{
    payload->setProperty("canUndo", editor.canUndo());
    payload->setProperty("canRedo", editor.canRedo());
}

void addTargetFields(const juce::DynamicObject::Ptr& payload, const NoteTarget& target)
{
    if (const auto* pat = std::get_if<PatternTarget>(&target)) {
        payload->setProperty("mode", "pattern");
        payload->setProperty("patternId", shownNumber(pat->id));
    } else {
        payload->setProperty("mode", "column");
        payload->setProperty("place", std::get<ColumnTarget>(target).place);
    }
}

juce::DynamicObject::Ptr serializeSingleSlotResult(const ToolContext& ctx, const NoteTarget& target, int track,
                                                   int step)
{
    const Song& song = ctx.editor.song();
    auto payload = makeObject();
    addTargetFields(payload, target);

    if (const auto* patTarget = std::get_if<PatternTarget>(&target)) {
        const Pattern* pat = song.findPattern(patTarget->id);
        if (pat != nullptr) {
            const int played = playedStepCount(*pat);
            const auto& slots = pat->slots[static_cast<std::size_t>(track)];
            const auto slotObj = serializeSlot(song, slots, track, step, played, false);
            if (std::holds_alternative<Note>(slots[static_cast<std::size_t>(step)]))
                payload->setProperty("note", toVar(slotObj));
            payload->setProperty("slot", toVar(slotObj));
            payload->setProperty("playedSteps", played);
        }
    } else {
        const int place = std::get<ColumnTarget>(target).place;
        const Column& col = song.order[static_cast<std::size_t>(place)];
        const SlotGrid grid = slotsOf(song, col);
        const int played = playedStepCount(song, col);
        const auto& slots = grid.slots[static_cast<std::size_t>(track)];
        const auto slotObj = serializeSlot(song, slots, track, step, played, true);
        if (std::holds_alternative<Note>(slots[static_cast<std::size_t>(step)]))
            payload->setProperty("note", toVar(slotObj));
        payload->setProperty("slot", toVar(slotObj));
        payload->setProperty("playedSteps", played);
    }

    addUndoFields(payload, ctx.editor);
    return payload;
}

CopiedPatternRegion snapshotPatternRegion(const Song& song, const PatternRegion& region)
{
    CopiedPatternRegion snap;
    snap.width = region.lastPlace - region.firstPlace + 1;
    snap.firstRow = region.firstRow;
    snap.lastRow = region.lastRow;
    snap.songIdentity = song.identity.value;
    snap.trackLock = song.trackLock;
    snap.columns.resize(static_cast<std::size_t>(snap.width));

    for (int i = 0; i < snap.width; ++i) {
        const Column& src = song.order[static_cast<std::size_t>(region.firstPlace + i)];
        for (int row = region.firstRow; row <= region.lastRow; ++row)
            snap.columns[static_cast<std::size_t>(i)].at(row) = src.at(row);
    }

    for (const Pattern& pattern : song.patterns) {
        const bool used = std::ranges::any_of(snap.columns, [&](const Column& col) { return col.holds(pattern.id); });
        if (used)
            snap.patterns.push_back(pattern);
    }
    return snap;
}

Status pasteRegionIntoSong(Song& song, const CopiedPatternRegion& region, int targetPlace, int targetRow,
                           CopyOfPattern mode, bool overwrite, int repeatCount)
{
    const int height = region.lastRow - region.firstRow + 1;
    const int totalWidth = region.width * repeatCount;
    const int currentLen = static_cast<int>(song.order.size());

    if (targetPlace < 0 || targetPlace > currentLen)
        return refused("There is no such position in the song.");
    if (targetRow < 0 || targetRow + height > rowCount)
        return refused("Target row range exceeds the 4 pattern rows.");

    const int finalLen = overwrite ? std::max(currentLen, targetPlace + totalWidth) : currentLen + totalWidth;
    if (finalLen > mostOrderEntries)
        return refused("A song can have " + std::to_string(mostOrderEntries) + " columns at most.");

    if (mode == CopyOfPattern::withSameNumber) {
        for (const Column& col : region.columns)
            for (const auto& id : col.patterns)
                if (id && song.findPattern(*id) == nullptr)
                    return refused("A copied pattern is no longer in the song.");
    }

    if (!overwrite) {
        for (int i = 0; i < totalWidth; ++i)
            song.order.insert(song.order.begin() + targetPlace + i, Column{});
    } else if (static_cast<int>(song.order.size()) < finalLen) {
        song.order.resize(static_cast<std::size_t>(finalLen));
    }

    for (int rep = 0; rep < repeatCount; ++rep) {
        std::map<PatternId, PatternId> cloneMap;
        for (int i = 0; i < region.width; ++i) {
            Column& dst = song.order[static_cast<std::size_t>(targetPlace + rep * region.width + i)];
            const Column& src = region.columns[static_cast<std::size_t>(i)];
            for (int r = 0; r < height; ++r) {
                const auto srcId = src.at(region.firstRow + r);
                auto& dstSlot = dst.at(targetRow + r);
                if (!srcId) {
                    dstSlot.reset();
                    continue;
                }
                if (mode == CopyOfPattern::withSameNumber) {
                    dstSlot = srcId;
                    continue;
                }
                if (const auto found = cloneMap.find(*srcId); found != cloneMap.end()) {
                    dstSlot = found->second;
                    continue;
                }
                const auto srcPat = std::ranges::find(region.patterns, *srcId, &Pattern::id);
                if (srcPat == region.patterns.end())
                    return refused("Copied pattern data is missing.");
                if (const Status status = putCopy(song, dstSlot, *srcPat); !status)
                    return status;
                cloneMap.emplace(*srcId, *dstSlot);
            }
        }
    }
    return Done{};
}

void addLoopFields(const juce::DynamicObject::Ptr& payload, const Workspace& workspace)
{
    payload->setProperty("loop", workspace.isLooping());
    payload->setProperty("shownPlace", workspace.shownPlace());
    if (const auto grp = workspace.group()) {
        auto range = makeObject();
        range->setProperty("first", grp->first);
        range->setProperty("last", grp->last);
        payload->setProperty("group", toVar(range));
    } else {
        payload->setProperty("group", juce::var());
    }
    if (const auto looped = workspace.loopedPlaces()) {
        auto range = makeObject();
        range->setProperty("first", looped->first);
        range->setProperty("last", looped->last);
        payload->setProperty("loopedPlaces", toVar(range));
    } else {
        payload->setProperty("loopedPlaces", juce::var());
    }
}

juce::DynamicObject::Ptr serializePatternGrid(const ToolContext& ctx, int firstPlace, int lastPlace)
{
    const Song& song = ctx.editor.song();
    juce::Array<juce::var> columns;
    for (int place = firstPlace; place <= lastPlace; ++place) {
        const Column& col = song.order[static_cast<std::size_t>(place)];
        juce::Array<juce::var> rows;
        for (const auto& cell : col.patterns)
            rows.add(cell ? juce::var(shownNumber(*cell)) : juce::var());
        auto item = makeObject();
        item->setProperty("place", place);
        item->setProperty("playedSteps", playedStepCount(song, col));
        item->setProperty("rows", rows);
        columns.add(toVar(item));
    }

    auto payload = makeObject();
    payload->setProperty("orderLength", static_cast<int>(song.order.size()));
    payload->setProperty("patternCount", static_cast<int>(song.patterns.size()));
    if (const auto row = ctx.workspace.selectedRow())
        payload->setProperty("selectedRow", *row);
    else
        payload->setProperty("selectedRow", juce::var());
    addLoopFields(payload, ctx.workspace);
    payload->setProperty("columns", columns);
    return payload;
}

juce::DynamicObject::Ptr serializeLoopState(const ToolContext& ctx)
{
    auto payload = makeObject();
    addLoopFields(payload, ctx.workspace);
    return payload;
}

} // namespace grid_detail

void registerGridTools(ToolRegistry& registry)
{
    auto clipboard = std::make_shared<grid_detail::PatternClipboard>();

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        props->setProperty("track",
                           makeIntegerProperty("Optional track filter (0-3 for patternId, 0-15 for place).", 0,
                                               trackCount - 1));

        registry.registerTool({
            .name = "get_pattern_notes",
            .domain = "note_grid",
            .description = "Reads notes (pitch, velocity, length, offset, glide, instrument, arp) and stop/break "
                           "markers in a pattern or column.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;
                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);

                const int maxTracks = grid_detail::maxTracksFor(*target);
                const auto trackFilter = grid_detail::parseTrack(args, "track", maxTracks, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const int firstTrack = trackFilter.value_or(0);
                const int lastTrack = trackFilter.value_or(maxTracks - 1);

                juce::Array<juce::var> slotsOut;
                int noteCount = 0;
                int stopCount = 0;
                int breakCount = 0;
                int playedSteps = stepCount;

                const auto collectTrack = [&](const TrackSlots& trackSlots, int track, int played, bool isCol) {
                    for (int step = 0; step < stepCount; ++step) {
                        const Slot& slot = trackSlots[static_cast<std::size_t>(step)];
                        if (std::holds_alternative<Empty>(slot))
                            continue;
                        if (std::holds_alternative<Note>(slot))
                            ++noteCount;
                        else if (std::holds_alternative<Stop>(slot))
                            ++stopCount;
                        else if (std::holds_alternative<PatternBreak>(slot))
                            ++breakCount;
                        slotsOut.add(toVar(grid_detail::serializeSlot(song, trackSlots, track, step, played, isCol)));
                    }
                };

                if (const auto* patTarget = std::get_if<grid_detail::PatternTarget>(&*target)) {
                    const Pattern& pat = *song.findPattern(patTarget->id);
                    playedSteps = playedStepCount(pat);
                    for (int t = firstTrack; t <= lastTrack; ++t)
                        collectTrack(pat.slots[static_cast<std::size_t>(t)], t, playedSteps, false);
                } else {
                    const int place = std::get<grid_detail::ColumnTarget>(*target).place;
                    const Column& col = song.order[static_cast<std::size_t>(place)];
                    const SlotGrid grid = slotsOf(song, col);
                    playedSteps = playedStepCount(song, col);
                    for (int t = firstTrack; t <= lastTrack; ++t)
                        collectTrack(grid.slots[static_cast<std::size_t>(t)], t, playedSteps, true);
                }

                auto payload = makeObject();
                grid_detail::addTargetFields(payload, *target);
                payload->setProperty("trackCount", maxTracks);
                payload->setProperty("stepCount", stepCount);
                payload->setProperty("playedSteps", playedSteps);
                payload->setProperty("trackLock", song.trackLock);
                payload->setProperty("noteCount", noteCount);
                payload->setProperty("stopCount", stopCount);
                payload->setProperty("breakCount", breakCount);
                payload->setProperty("slots", slotsOut);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        props->setProperty("track", makeIntegerProperty("0-based track (0-3 for patternId, 0-15 for place).", 0,
                                                        trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step (0-31).", 0, stepCount - 1));
        props->setProperty("pitch", makeIntegerProperty("MIDI pitch (36=C-0 to 120=C-7).", Pitch::lowest, Pitch::highest));
        props->setProperty("velocity", makeIntegerProperty("Velocity (1-127, defaults to 127).", Velocity::lowest,
                                                           Velocity::highest));
        props->setProperty("length", makeIntegerProperty("Optional length in steps (1..32-step); places Stop marker.", 1,
                                                         stepCount));
        props->setProperty("offset", makeIntegerProperty("Fractional delay in 24ths of a step (" +
                                                             grid_detail::validOffsetsText() + ").",
                                                         0, 21));
        props->setProperty("glide", makeBooleanProperty("Enable portamento glide (defaults to false)."));
        props->setProperty("instrument",
                           makeIntegerProperty("1-based instrument number (defaults to selected instrument).",
                                               InstrumentNumber::lowest, InstrumentNumber::highest));

        registry.registerTool({
            .name = "set_note",
            .domain = "note_grid",
            .description = "Places or replaces a note at (track, step) with pitch, velocity, optional length, "
                           "fractional offset, glide, and instrument through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"track", "step", "pitch"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto track = grid_detail::parseTrack(args, "track", grid_detail::maxTracksFor(*target), true, error);
                if (!track)
                    return invalidParams(error);
                const auto step = grid_detail::parseStep(args, "step", true, error);
                if (!step)
                    return invalidParams(error);

                grid_detail::NoteEditOp op;
                op.track = *track;
                op.step = *step;
                op.kind = grid_detail::NoteEditOp::Kind::setNote;
                op.pitch = grid_detail::parsePitch(args, true, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.velocity = grid_detail::parseVelocity(args, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.length = grid_detail::parseNoteLength(args, *step, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.offset = grid_detail::parseOffset(args, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.glide = getStrictBool(args, "glide", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.instrument = grid_detail::parseInstrument(args, song, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const Command cmd = grid_detail::makeNoteEditsCommand("Enter note", *target, {op},
                                                                      ctx.workspace.instrument(), song);
                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                return toolOk(grid_detail::serializeSingleSlotResult(ctx, *target, *track, *step));
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        props->setProperty("track", makeIntegerProperty("0-based track (0-3 for patternId, 0-15 for place).", 0,
                                                        trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step (0-31).", 0, stepCount - 1));
        props->setProperty("pitch", makeIntegerProperty("New MIDI pitch (36-120).", Pitch::lowest, Pitch::highest));
        props->setProperty("velocity",
                           makeIntegerProperty("New velocity (1-127).", Velocity::lowest, Velocity::highest));
        props->setProperty("length", makeIntegerProperty("New length in steps (1..32-step).", 1, stepCount));
        props->setProperty("offset", makeIntegerProperty("New fractional delay in 24ths (" +
                                                             grid_detail::validOffsetsText() + ").",
                                                         0, 21));
        props->setProperty("glide", makeBooleanProperty("New glide flag."));
        props->setProperty("instrument",
                           makeIntegerProperty("New 1-based instrument number.", InstrumentNumber::lowest,
                                               InstrumentNumber::highest));

        registry.registerTool({
            .name = "edit_note",
            .domain = "note_grid",
            .description = "Edits specified properties of an existing note at (track, step) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"track", "step"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto track = grid_detail::parseTrack(args, "track", grid_detail::maxTracksFor(*target), true, error);
                if (!track)
                    return invalidParams(error);
                const auto step = grid_detail::parseStep(args, "step", true, error);
                if (!step)
                    return invalidParams(error);

                grid_detail::NoteEditOp op;
                op.track = *track;
                op.step = *step;
                op.kind = grid_detail::NoteEditOp::Kind::editNote;
                op.pitch = grid_detail::parsePitch(args, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.velocity = grid_detail::parseVelocity(args, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.length = grid_detail::parseNoteLength(args, *step, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.offset = grid_detail::parseOffset(args, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.glide = getStrictBool(args, "glide", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                op.instrument = grid_detail::parseInstrument(args, song, false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (!op.pitch && !op.velocity && !op.length && !op.offset && !op.glide && !op.instrument)
                    return invalidParams("Specify at least one note field to edit.");

                const Command cmd = grid_detail::makeNoteEditsCommand("Edit note", *target, {op},
                                                                      ctx.workspace.instrument(), song);
                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                return toolOk(grid_detail::serializeSingleSlotResult(ctx, *target, *track, *step));
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        props->setProperty("track", makeIntegerProperty("0-based track (0-3 for patternId, 0-15 for place).", 0,
                                                        trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step (0-31).", 0, stepCount - 1));
        props->setProperty("clearOwnStop",
                           makeBooleanProperty("Also clear the note's own Stop marker when true (defaults to false)."));

        registry.registerTool({
            .name = "delete_note",
            .domain = "note_grid",
            .description = "Deletes the note or marker at (track, step) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"track", "step"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto track = grid_detail::parseTrack(args, "track", grid_detail::maxTracksFor(*target), true, error);
                if (!track)
                    return invalidParams(error);
                const auto step = grid_detail::parseStep(args, "step", true, error);
                if (!step)
                    return invalidParams(error);
                const auto clearOwn = getStrictBool(args, "clearOwnStop", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                grid_detail::NoteEditOp op;
                op.track = *track;
                op.step = *step;
                op.kind = grid_detail::NoteEditOp::Kind::clear;
                op.clearOwnStop = clearOwn.value_or(false);

                const Command cmd =
                    grid_detail::makeNoteEditsCommand("Clear", *target, {op}, ctx.workspace.instrument(), song);
                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                return toolOk(grid_detail::serializeSingleSlotResult(ctx, *target, *track, *step));
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        props->setProperty("track", makeIntegerProperty("0-based track (0-3 for patternId, 0-15 for place).", 0,
                                                        trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step (0-31).", 0, stepCount - 1));
        props->setProperty("kind", makeStringProperty("Marker kind to place.", {"stop", "break", "empty"}));

        registry.registerTool({
            .name = "set_slot_marker",
            .domain = "note_grid",
            .description = "Places a stop, break (END), or empty marker at (track, step) through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"track", "step", "kind"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto track = grid_detail::parseTrack(args, "track", grid_detail::maxTracksFor(*target), true, error);
                if (!track)
                    return invalidParams(error);
                const auto step = grid_detail::parseStep(args, "step", true, error);
                if (!step)
                    return invalidParams(error);
                const auto kind = getStrictString(args, "kind", true, error);
                if (!kind)
                    return invalidParams(error);

                grid_detail::NoteEditOp op;
                op.track = *track;
                op.step = *step;
                std::string label = "Clear";
                if (*kind == "stop") {
                    op.kind = grid_detail::NoteEditOp::Kind::stop;
                    label = "Stop note";
                } else if (*kind == "break") {
                    op.kind = grid_detail::NoteEditOp::Kind::patternBreak;
                    label = "Pattern break";
                } else if (*kind == "empty") {
                    op.kind = grid_detail::NoteEditOp::Kind::clear;
                    label = "Clear";
                } else {
                    return invalidParams("Argument 'kind' must be 'stop', 'break', or 'empty'.");
                }

                const Command cmd =
                    grid_detail::makeNoteEditsCommand(std::move(label), *target, {op}, ctx.workspace.instrument(), song);
                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                return toolOk(grid_detail::serializeSingleSlotResult(ctx, *target, *track, *step));
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        grid_detail::addNoteRegionProperties(props);
        props->setProperty("semitones",
                           makeIntegerProperty("Semitone shift (negative or positive).", -(Pitch::highest - Pitch::lowest),
                                               Pitch::highest - Pitch::lowest));
        props->setProperty("includeDrums",
                           makeBooleanProperty("Transpose drum instruments too when true (defaults to false)."));

        registry.registerTool({
            .name = "transpose_notes",
            .domain = "note_grid",
            .description = "Transposes notes in a pattern or column region by semitones through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"semitones"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto rect = grid_detail::parseNoteRect(args, grid_detail::maxTracksFor(*target), error);
                if (!rect)
                    return invalidParams(error);
                const auto semitones = getStrictInt(args, "semitones", true, error);
                if (!semitones)
                    return invalidParams(error);
                const auto includeDrums = getStrictBool(args, "includeDrums", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const int maxShift = Pitch::highest - Pitch::lowest;
                if (*semitones < -maxShift || *semitones > maxShift)
                    return invalidParams("Argument 'semitones' must be between " + juce::String(-maxShift) + " and " +
                                         juce::String(maxShift) + ".");

                const TransposeOptions options{.includeDrums = includeDrums.value_or(false)};
                Command cmd;
                if (const auto* patTarget = std::get_if<grid_detail::PatternTarget>(&*target)) {
                    const PatternId id = patTarget->id;
                    const SlotRect region = *rect;
                    const int shift = *semitones;
                    cmd = {"Transpose", grid_detail::firstPlaceOf(song, id), [=](Song& s) -> Status {
                               Pattern* pat = s.findPattern(id);
                               if (pat == nullptr)
                                   return refused("That pattern is no longer in the song.");
                               bool allFit = true;
                               for (int t = region.track; t < region.track + region.tracks; ++t) {
                                   for (int st = region.step; st < region.step + region.steps; ++st) {
                                       if (auto* note = std::get_if<Note>(&pat->at({t, st}))) {
                                           const Instrument* inst = s.findInstrument(note->instrument);
                                           if (inst != nullptr && inst->isDrum && !options.includeDrums)
                                               continue;
                                           const auto next = Pitch::from(note->pitch.value() + shift);
                                           allFit = allFit && next.has_value();
                                           note->pitch = next.value_or(note->pitch);
                                       }
                                   }
                               }
                               if (!allFit)
                                   return refused(shift > 0 ? "A note would go above C-7, so nothing was transposed."
                                                            : "A note would go below C-0, so nothing was transposed.");
                               return Done{};
                           }};
                } else {
                    cmd = transposeSlots(std::get<grid_detail::ColumnTarget>(*target).place, *rect, *semitones, options);
                }

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                grid_detail::addTargetFields(payload, *target);
                payload->setProperty("semitones", *semitones);
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        grid_detail::addNoteRegionProperties(props);
        props->setProperty("steps", makeIntegerProperty("Steps to rotate (positive=right, negative=left)."));

        registry.registerTool({
            .name = "rotate_notes",
            .domain = "note_grid",
            .description = "Rotates slots horizontally within a pattern or column region through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"steps"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto rect = grid_detail::parseNoteRect(args, grid_detail::maxTracksFor(*target), error);
                if (!rect)
                    return invalidParams(error);
                const auto steps = getStrictInt(args, "steps", true, error);
                if (!steps)
                    return invalidParams(error);

                Command cmd;
                if (const auto* patTarget = std::get_if<grid_detail::PatternTarget>(&*target)) {
                    const PatternId id = patTarget->id;
                    const SlotRect region = *rect;
                    const int shift = *steps;
                    cmd = {"Rotate", grid_detail::firstPlaceOf(song, id), [=](Song& s) -> Status {
                               Pattern* pat = s.findPattern(id);
                               if (pat == nullptr)
                                   return refused("That pattern is no longer in the song.");
                               const int toTheRight = shift % region.steps;
                               const int newFirst = toTheRight > 0 ? region.steps - toTheRight : -toTheRight;
                               for (int t = region.track; t < region.track + region.tracks; ++t) {
                                   auto first = pat->slots.at(static_cast<std::size_t>(t)).begin() + region.step;
                                   std::rotate(first, first + newFirst, first + region.steps);
                               }
                               return Done{};
                           }};
                } else {
                    cmd = rotateSlots(std::get<grid_detail::ColumnTarget>(*target).place, *rect, *steps);
                }

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                grid_detail::addTargetFields(payload, *target);
                payload->setProperty("steps", *steps);
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        grid_detail::addNoteRegionProperties(props);

        registry.registerTool({
            .name = "reverse_notes",
            .domain = "note_grid",
            .description = "Reverses slots horizontally along each track in a pattern or column region through the "
                           "Undo stack.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto rect = grid_detail::parseNoteRect(args, grid_detail::maxTracksFor(*target), error);
                if (!rect)
                    return invalidParams(error);

                Command cmd;
                if (const auto* patTarget = std::get_if<grid_detail::PatternTarget>(&*target)) {
                    const PatternId id = patTarget->id;
                    const SlotRect region = *rect;
                    cmd = {"Reverse notes", grid_detail::firstPlaceOf(song, id), [=](Song& s) -> Status {
                               Pattern* pat = s.findPattern(id);
                               if (pat == nullptr)
                                   return refused("That pattern is no longer in the song.");
                               for (int t = region.track; t < region.track + region.tracks; ++t)
                                   grid_detail::reverseNotes(pat->slots.at(static_cast<std::size_t>(t)), region);
                               return Done{};
                           }};
                } else {
                    const int place = std::get<grid_detail::ColumnTarget>(*target).place;
                    const SlotRect region = *rect;
                    cmd = {"Reverse notes", place, [=](Song& s) -> Status {
                               if (place < 0 || place >= static_cast<int>(s.order.size()))
                                   return refused("That position is no longer in the song.");
                               const SlotGrid before = slotsOf(s, s.order.at(static_cast<std::size_t>(place)));
                               SlotGrid after = before;
                               for (int t = region.track; t < region.track + region.tracks; ++t)
                                   grid_detail::reverseNotes(after.slots.at(static_cast<std::size_t>(t)), region);
                               return grid_detail::writeColumnChanges(s, place, before, after);
                           }};
                }

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                grid_detail::addTargetFields(payload, *target);
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        grid_detail::addNoteRegionProperties(props);

        registry.registerTool({
            .name = "clear_notes",
            .domain = "note_grid",
            .description = "Clears all notes and markers in a pattern or column region through the Undo stack.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto rect = grid_detail::parseNoteRect(args, grid_detail::maxTracksFor(*target), error);
                if (!rect)
                    return invalidParams(error);

                Command cmd;
                if (const auto* patTarget = std::get_if<grid_detail::PatternTarget>(&*target)) {
                    const PatternId id = patTarget->id;
                    const SlotRect region = *rect;
                    cmd = {"Clear", grid_detail::firstPlaceOf(song, id), [=](Song& s) -> Status {
                               Pattern* pat = s.findPattern(id);
                               if (pat == nullptr)
                                   return refused("That pattern is no longer in the song.");
                               for (int t = region.track; t < region.track + region.tracks; ++t)
                                   for (int st = region.step; st < region.step + region.steps; ++st)
                                       pat->at({t, st}) = Empty{};
                               return Done{};
                           }};
                } else {
                    cmd = clearSlots(std::get<grid_detail::ColumnTarget>(*target).place, *rect);
                }

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                grid_detail::addTargetFields(payload, *target);
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto itemProps = makeObject();
        itemProps->setProperty("track", makeIntegerProperty("0-based track.", 0, trackCount - 1));
        itemProps->setProperty("step", makeIntegerProperty("0-based step (0-31).", 0, stepCount - 1));
        itemProps->setProperty("kind", makeStringProperty("Operation kind.", {"note", "edit", "stop", "break", "empty"}));
        itemProps->setProperty("pitch", makeIntegerProperty("MIDI pitch (36-120).", Pitch::lowest, Pitch::highest));
        itemProps->setProperty("velocity", makeIntegerProperty("Velocity (1-127).", Velocity::lowest, Velocity::highest));
        itemProps->setProperty("length", makeIntegerProperty("Note length in steps (1..32-step).", 1, stepCount));
        itemProps->setProperty("offset", makeIntegerProperty("Fractional delay in 24ths (" +
                                                                 grid_detail::validOffsetsText() + ").",
                                                             0, 21));
        itemProps->setProperty("glide", makeBooleanProperty("Portamento glide flag."));
        itemProps->setProperty("instrument",
                               makeIntegerProperty("1-based instrument number.", InstrumentNumber::lowest,
                                                   InstrumentNumber::highest));
        itemProps->setProperty("clearOwnStop",
                               makeBooleanProperty("For kind='empty', also remove the note's own Stop."));

        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        props->setProperty(
            "edits", grid_detail::makeArrayProperty("Non-empty list of note/slot edits applied in order.",
                                                    makeObjectSchema(itemProps, {"track", "step", "kind"})));

        registry.registerTool({
            .name = "batch_edit_notes",
            .domain = "note_grid",
            .description = "Applies a list of note and marker edits atomically as a single Undo step.",
            .inputSchema = makeObjectSchema(props, {"edits"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);

                if (!args.contains("edits") || !args["edits"].isArray())
                    return invalidParams("Argument 'edits' must be a non-empty array.");
                const auto* editsArray = args["edits"].getArray();
                if (editsArray == nullptr || editsArray->isEmpty())
                    return invalidParams("Argument 'edits' must not be empty.");

                const int maxTracks = grid_detail::maxTracksFor(*target);
                std::vector<grid_detail::NoteEditOp> ops;
                ops.reserve(static_cast<std::size_t>(editsArray->size()));
                for (int i = 0; i < editsArray->size(); ++i) {
                    auto op = grid_detail::parseBatchEditItem((*editsArray)[i], song, maxTracks, i, error);
                    if (!op)
                        return invalidParams(error);
                    ops.push_back(*op);
                }

                const int appliedCount = static_cast<int>(ops.size());
                const Command cmd = grid_detail::makeNoteEditsCommand("Batch edit notes", *target, std::move(ops),
                                                                      ctx.workspace.instrument(), song);
                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                grid_detail::addTargetFields(payload, *target);
                payload->setProperty("appliedCount", appliedCount);
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("firstPlace",
                           makeIntegerProperty("Optional first 0-based column index.", 0, mostOrderEntries - 1));
        props->setProperty("lastPlace",
                           makeIntegerProperty("Optional last 0-based column index.", 0, mostOrderEntries - 1));

        registry.registerTool({
            .name = "get_pattern_grid",
            .domain = "pattern_grid",
            .description = "Reads the Pattern Grid playing order, column cells, playedSteps, Group range, and loop state.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const int orderSize = static_cast<int>(ctx.editor.song().order.size());
                juce::String error;
                const auto region = grid_detail::parsePatternRegion(args, orderSize, false, error);
                if (!region)
                    return invalidParams(error);
                return toolOk(grid_detail::serializePatternGrid(ctx, region->firstPlace, region->lastPlace));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (0..orderLength to append a column).", 0,
                                                        mostOrderEntries - 1));
        props->setProperty("row", makeIntegerProperty("0-based row (0-3).", 0, rowCount - 1));
        props->setProperty("patternId", makeIntegerProperty("0-based pattern ID (0-999). Mutually exclusive with createNew.",
                                                            0, mostPatterns - 1));
        props->setProperty("createNew", makeBooleanProperty("Allocate a new empty pattern ID in this cell when true."));

        registry.registerTool({
            .name = "set_pattern_cell",
            .domain = "pattern_grid",
            .description = "Places a pattern ID or newly allocated empty pattern into a Pattern Grid cell through the "
                           "Undo stack.",
            .inputSchema = makeObjectSchema(props, {"place", "row"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                const int orderSize = static_cast<int>(song.order.size());
                juce::String error;

                const auto place = getStrictInt(args, "place", true, error);
                if (!place)
                    return invalidParams(error);
                const auto row = getStrictInt(args, "row", true, error);
                if (!row)
                    return invalidParams(error);
                const auto patternId = getStrictInt(args, "patternId", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto createNew = getStrictBool(args, "createNew", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (*place < 0 || *place > orderSize || *place >= mostOrderEntries)
                    return invalidParams("Argument 'place' must be between 0 and " +
                                         juce::String(std::min(orderSize, mostOrderEntries - 1)) + ".");
                if (*row < 0 || *row >= rowCount)
                    return invalidParams("Argument 'row' must be between 0 and " + juce::String(rowCount - 1) + ".");

                const bool wantsNew = createNew.value_or(false);
                if (patternId && wantsNew)
                    return invalidParams("Specify either 'patternId' or 'createNew: true', not both.");
                if (!patternId && !wantsNew)
                    return invalidParams("Specify either 'patternId' or 'createNew: true'.");
                if (patternId && (*patternId < 0 || *patternId >= mostPatterns))
                    return invalidParams("Argument 'patternId' must be between 0 and " +
                                         juce::String(mostPatterns - 1) + ".");

                const OrderSlot slot{*place, *row};
                Command cmd;
                if (wantsNew) {
                    cmd = {"Add pattern", *place, [slot](Song& s) -> Status {
                               if (slot.place == static_cast<int>(s.order.size()))
                                   s.order.emplace_back();
                               return putEmptyPattern(s, s.order.at(static_cast<std::size_t>(slot.place)).at(slot.row));
                           }};
                } else {
                    const PatternId id = patternWithNumber(*patternId);
                    cmd = {"Choose pattern", *place, [slot, id](Song& s) -> Status {
                               if (slot.place == static_cast<int>(s.order.size()))
                                   s.order.emplace_back();
                               return setInOrder(slot, id).change(s);
                           }};
                }

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                const auto placed = ctx.editor.song().order[static_cast<std::size_t>(*place)].at(*row);
                auto payload = makeObject();
                payload->setProperty("place", *place);
                payload->setProperty("row", *row);
                payload->setProperty("patternId", placed ? juce::var(shownNumber(*placed)) : juce::var());
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index.", 0, mostOrderEntries - 1));
        props->setProperty("row", makeIntegerProperty("0-based row (0-3).", 0, rowCount - 1));

        registry.registerTool({
            .name = "clear_pattern_cell",
            .domain = "pattern_grid",
            .description = "Clears a single Pattern Grid cell through the Undo stack, collapsing empty columns.",
            .inputSchema = makeObjectSchema(props, {"place", "row"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const int orderSize = static_cast<int>(ctx.editor.song().order.size());
                juce::String error;

                const auto place = getStrictInt(args, "place", true, error);
                if (!place)
                    return invalidParams(error);
                const auto row = getStrictInt(args, "row", true, error);
                if (!row)
                    return invalidParams(error);

                if (*place < 0 || *place >= orderSize)
                    return invalidParams("Argument 'place' must be between 0 and " + juce::String(orderSize - 1) + ".");
                if (*row < 0 || *row >= rowCount)
                    return invalidParams("Argument 'row' must be between 0 and " + juce::String(rowCount - 1) + ".");

                if (const auto failed = grid_detail::applyCommand(ctx, removeFromColumn({*place, *row})))
                    return toolError(*failed);

                auto payload = makeObject();
                payload->setProperty("place", *place);
                payload->setProperty("row", *row);
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addPatternRegionProperties(props);

        registry.registerTool({
            .name = "clear_pattern_region",
            .domain = "pattern_grid",
            .description = "Clears a rectangular region of Pattern Grid cells atomically through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"firstPlace", "lastPlace"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const int orderSize = static_cast<int>(ctx.editor.song().order.size());
                juce::String error;

                const auto region = grid_detail::parsePatternRegion(args, orderSize, true, error);
                if (!region)
                    return invalidParams(error);

                const auto reg = *region;
                const Command cmd = {"Clear pattern region", std::nullopt, [reg](Song& song) -> Status {
                                         for (int place = reg.firstPlace; place <= reg.lastPlace; ++place)
                                             for (int row = reg.firstRow; row <= reg.lastRow; ++row)
                                                 song.order.at(static_cast<std::size_t>(place)).at(row).reset();
                                         std::erase_if(song.order,
                                                       [](const Column& column) { return column.isEmpty(); });
                                         if (song.order.empty())
                                             return refused("A song needs at least one pattern.");
                                         return Done{};
                                     }};

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addTargetProperties(props);
        props->setProperty("step", grid_detail::makeNullableIntegerProperty(
                                       "0-based END mark step (0-31), or null to clear END marks.", 0, stepCount - 1));
        props->setProperty("track",
                           makeIntegerProperty("Optional track for END mark (0-3 for patternId, 0-15 for place; defaults to 0).",
                                               0, trackCount - 1));
        props->setProperty("clear", makeBooleanProperty("Clear all END marks in the target pattern/column when true."));

        registry.registerTool({
            .name = "set_end_mark",
            .domain = "pattern_grid",
            .description = "Sets, moves, or clears the END (pattern break) mark on a pattern or column through the "
                           "Undo stack.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                juce::String error;

                const auto target = grid_detail::parseNoteTarget(args, song, ctx.workspace, error);
                if (!target)
                    return invalidParams(error);
                const auto trackOpt =
                    grid_detail::parseTrack(args, "track", grid_detail::maxTracksFor(*target), false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto clearFlag = getStrictBool(args, "clear", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const bool hasStepKey = args.contains("step");
                const bool stepIsNull = hasStepKey && args["step"].isVoid();
                std::optional<int> stepValue;
                if (hasStepKey && !stepIsNull) {
                    stepValue = grid_detail::parseStep(args, "step", true, error);
                    if (!stepValue)
                        return invalidParams(error);
                }

                const bool wantsClear = clearFlag.value_or(false) || stepIsNull;
                if (stepValue && clearFlag.value_or(false))
                    return invalidParams("Specify either 'step' or 'clear: true', not both.");
                if (!stepValue && !wantsClear)
                    return invalidParams("Specify 'step' (0-31), 'step: null', or 'clear: true'.");

                const int track = trackOpt.value_or(0);
                Command cmd;
                if (const auto* patTarget = std::get_if<grid_detail::PatternTarget>(&*target)) {
                    const PatternId id = patTarget->id;
                    cmd = {wantsClear ? "Clear END mark" : "Pattern break", grid_detail::firstPlaceOf(song, id),
                           [id, track, stepValue](Song& s) -> Status {
                               Pattern* pat = s.findPattern(id);
                               if (pat == nullptr)
                                   return refused("That pattern is no longer in the song.");
                               for (auto& trackSlots : pat->slots)
                                   for (Slot& slot : trackSlots)
                                       if (std::holds_alternative<PatternBreak>(slot))
                                           slot = Empty{};
                               if (stepValue)
                                   pat->at({track, *stepValue}) = PatternBreak{};
                               return Done{};
                           }};
                } else {
                    const int place = std::get<grid_detail::ColumnTarget>(*target).place;
                    cmd = {wantsClear ? "Clear END mark" : "Pattern break", place,
                           [place, track, stepValue](Song& s) -> Status {
                               if (place < 0 || place >= static_cast<int>(s.order.size()))
                                   return refused("That position is no longer in the song.");
                               const SlotGrid before = slotsOf(s, s.order.at(static_cast<std::size_t>(place)));
                               SlotGrid after = before;
                               for (auto& trackSlots : after.slots)
                                   for (Slot& slot : trackSlots)
                                       if (std::holds_alternative<PatternBreak>(slot))
                                           slot = Empty{};
                               if (stepValue)
                                   after.at({track, *stepValue}) = PatternBreak{};
                               return grid_detail::writeColumnChanges(s, place, before, after);
                           }};
                }

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                int played = stepCount;
                if (const auto* patTarget = std::get_if<grid_detail::PatternTarget>(&*target))
                    played = playedStepCount(*ctx.editor.song().findPattern(patTarget->id));
                else
                    played = playedStepCount(
                        ctx.editor.song(),
                        ctx.editor.song().order[static_cast<std::size_t>(std::get<grid_detail::ColumnTarget>(*target).place)]);

                auto payload = makeObject();
                grid_detail::addTargetFields(payload, *target);
                payload->setProperty("playedSteps", played);
                if (stepValue)
                    payload->setProperty("step", *stepValue);
                else
                    payload->setProperty("step", juce::var());
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based source column index.", 0, mostOrderEntries - 1));
        props->setProperty("row",
                           makeIntegerProperty("Optional 0-based source row (0-3). Omit to clone the whole column.", 0,
                                               rowCount - 1));
        props->setProperty("targetPlace",
                           makeIntegerProperty("Optional 0-based destination column index.", 0, mostOrderEntries - 1));
        props->setProperty("targetRow", makeIntegerProperty("Optional 0-based destination row (0-3).", 0, rowCount - 1));
        props->setProperty("insertColumn",
                           makeBooleanProperty("Insert a new column at targetPlace instead of placing into an existing "
                                               "column (defaults to false)."));

        registry.registerTool({
            .name = "clone_pattern",
            .domain = "pattern_grid",
            .description = "Clones a pattern cell or whole column into an independent copy with a new pattern ID "
                           "through the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"place"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                const int orderSize = static_cast<int>(song.order.size());
                juce::String error;

                const auto place = getStrictInt(args, "place", true, error);
                if (!place)
                    return invalidParams(error);
                const auto row = getStrictInt(args, "row", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto targetPlace = getStrictInt(args, "targetPlace", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto targetRow = getStrictInt(args, "targetRow", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto insertColumn = getStrictBool(args, "insertColumn", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (*place < 0 || *place >= orderSize)
                    return invalidParams("Argument 'place' must be between 0 and " + juce::String(orderSize - 1) + ".");
                if (row && (*row < 0 || *row >= rowCount))
                    return invalidParams("Argument 'row' must be between 0 and " + juce::String(rowCount - 1) + ".");
                if (targetPlace && (*targetPlace < 0 || *targetPlace > orderSize || *targetPlace >= mostOrderEntries))
                    return invalidParams("Argument 'targetPlace' must be between 0 and " +
                                         juce::String(std::min(orderSize, mostOrderEntries - 1)) + ".");
                if (targetRow && (*targetRow < 0 || *targetRow >= rowCount))
                    return invalidParams("Argument 'targetRow' must be between 0 and " + juce::String(rowCount - 1) +
                                         ".");

                if (row) {
                    const OrderSlot from{*place, *row};
                    if (!song.order[static_cast<std::size_t>(*place)].at(*row))
                        return toolError("There is no pattern at the source cell.");

                    OrderSlot landing{*place + 1, *row};
                    Command cmd;
                    if (!targetPlace) {
                        cmd = copyPattern(from);
                    } else {
                        landing = {*targetPlace, targetRow.value_or(*row)};
                        cmd = insertColumn.value_or(false)
                                  ? copyPatternBetween(from, landing, CopyOfPattern::withNewNumber)
                                  : copyPatternTo(from, landing, CopyOfPattern::withNewNumber);
                    }

                    if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                        return toolError(*failed);

                    const auto newId = ctx.editor.song().order[static_cast<std::size_t>(landing.place)].at(landing.row);
                    auto payload = makeObject();
                    payload->setProperty("place", landing.place);
                    payload->setProperty("row", landing.row);
                    payload->setProperty("patternId", newId ? juce::var(shownNumber(*newId)) : juce::var());
                    payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                    grid_detail::addUndoFields(payload, ctx.editor);
                    return toolOk(payload);
                }

                if (targetRow)
                    return invalidParams("Argument 'targetRow' requires 'row' when cloning a single cell.");

                const int destPlace = targetPlace.value_or(*place + 1);
                const Command cmd = targetPlace ? pasteAsCopies(copyPlaces(song, *place, 1), destPlace)
                                                : copyColumn(*place);
                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                juce::Array<juce::var> rows;
                for (const auto& cell : ctx.editor.song().order[static_cast<std::size_t>(destPlace)].patterns)
                    rows.add(cell ? juce::var(shownNumber(*cell)) : juce::var());

                auto payload = makeObject();
                payload->setProperty("place", destPlace);
                payload->setProperty("rows", rows);
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addPatternRegionProperties(props);
        props->setProperty("count", makeIntegerProperty("Number of repetitions (>= 1, defaults to 1).", 1,
                                                        mostOrderEntries));
        props->setProperty("mode", makeStringProperty("Repeat mode: 'same_id' (shared) or 'clone' (independent copies).",
                                                      {"same_id", "clone"}));
        props->setProperty("insertAt",
                           makeIntegerProperty("Optional 0-based destination column (defaults to lastPlace + 1).", 0,
                                               mostOrderEntries - 1));
        props->setProperty("overwrite",
                           makeBooleanProperty("Overwrite target cells instead of inserting columns (defaults to false)."));

        registry.registerTool({
            .name = "repeat_pattern_region",
            .domain = "pattern_grid",
            .description = "Repeats a Pattern Grid region count times (shared IDs or independent clones) in a single "
                           "Undo step.",
            .inputSchema = makeObjectSchema(props, {"firstPlace", "lastPlace"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                const int orderSize = static_cast<int>(song.order.size());
                juce::String error;

                const auto region = grid_detail::parsePatternRegion(args, orderSize, true, error);
                if (!region)
                    return invalidParams(error);
                const auto countOpt = getStrictInt(args, "count", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const int count = countOpt.value_or(1);
                if (count < 1 || count > mostOrderEntries)
                    return invalidParams("Argument 'count' must be at least 1.");

                const auto mode = grid_detail::parseCopyMode(args, "same_id", error);
                if (!mode)
                    return invalidParams(error);
                const auto insertAtOpt = getStrictInt(args, "insertAt", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto overwriteOpt = getStrictBool(args, "overwrite", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const int insertAt = insertAtOpt.value_or(region->lastPlace + 1);
                const bool overwrite = overwriteOpt.value_or(false);
                if (insertAt < 0 || insertAt > orderSize)
                    return invalidParams("Argument 'insertAt' must be between 0 and " + juce::String(orderSize) + ".");

                const auto snap = grid_detail::snapshotPatternRegion(song, *region);
                const int totalWidth = snap.width * count;
                const int projectedLen = overwrite ? std::max(orderSize, insertAt + totalWidth) : orderSize + totalWidth;
                if (projectedLen > mostOrderEntries)
                    return invalidParams("Repeating this region would exceed the maximum of " +
                                         juce::String(mostOrderEntries) + " columns.");

                const Command cmd = {"Repeat pattern region", std::nullopt,
                                     [snap, insertAt, row = region->firstRow, mode = *mode, overwrite,
                                      count](Song& s) -> Status {
                                         return grid_detail::pasteRegionIntoSong(s, snap, insertAt, row, mode,
                                                                                 overwrite, count);
                                     }};

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                payload->setProperty("insertAt", insertAt);
                payload->setProperty("repeatedColumns", totalWidth);
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addPatternRegionProperties(props);

        registry.registerTool({
            .name = "copy_pattern_region",
            .domain = "pattern_grid",
            .description = "Copies a Pattern Grid region into the MCP pattern clipboard for subsequent "
                           "paste_pattern_region calls.",
            .inputSchema = makeObjectSchema(props, {"firstPlace", "lastPlace"}),
            .handler = [clipboard](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                const int orderSize = static_cast<int>(song.order.size());
                juce::String error;

                const auto region = grid_detail::parsePatternRegion(args, orderSize, true, error);
                if (!region)
                    return invalidParams(error);

                const auto snap = grid_detail::snapshotPatternRegion(song, *region);
                clipboard->copied = snap;

                auto payload = makeObject();
                payload->setProperty("firstPlace", region->firstPlace);
                payload->setProperty("lastPlace", region->lastPlace);
                payload->setProperty("firstRow", region->firstRow);
                payload->setProperty("lastRow", region->lastRow);
                payload->setProperty("width", snap.width);
                payload->setProperty("patternCount", static_cast<int>(snap.patterns.size()));
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("targetPlace",
                           makeIntegerProperty("0-based destination column index (0..orderLength).", 0,
                                               mostOrderEntries - 1));
        props->setProperty("targetRow",
                           makeIntegerProperty("Optional 0-based destination top row (defaults to copied firstRow).", 0,
                                               rowCount - 1));
        props->setProperty("mode", makeStringProperty("Paste mode: 'same_id' (shared) or 'clone' (independent copies).",
                                                      {"same_id", "clone"}));
        props->setProperty("overwrite",
                           makeBooleanProperty("Overwrite cells starting at targetPlace instead of inserting columns "
                                               "(defaults to false)."));

        registry.registerTool({
            .name = "paste_pattern_region",
            .domain = "pattern_grid",
            .description = "Pastes the last copied Pattern Grid region at targetPlace (shared IDs or clones) through "
                           "the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"targetPlace"}),
            .handler = [clipboard](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const Song& song = ctx.editor.song();
                const int orderSize = static_cast<int>(song.order.size());
                juce::String error;

                const auto targetPlace = getStrictInt(args, "targetPlace", true, error);
                if (!targetPlace)
                    return invalidParams(error);
                const auto targetRowOpt = getStrictInt(args, "targetRow", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto mode = grid_detail::parseCopyMode(args, "same_id", error);
                if (!mode)
                    return invalidParams(error);
                const auto overwriteOpt = getStrictBool(args, "overwrite", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (*targetPlace < 0 || *targetPlace > orderSize)
                    return invalidParams("Argument 'targetPlace' must be between 0 and " + juce::String(orderSize) +
                                         ".");

                if (!clipboard->copied)
                    return toolError("Nothing is copied yet. Call copy_pattern_region first.");

                const auto& snap = *clipboard->copied;
                if (snap.songIdentity != song.identity.value)
                    return toolError("Copied region belongs to a different song. Call copy_pattern_region again.");
                if (snap.trackLock != song.trackLock)
                    return toolError("Track Lock changed since copy_pattern_region. Copy the region again.");

                const int targetRow = targetRowOpt.value_or(snap.firstRow);
                const int height = snap.lastRow - snap.firstRow + 1;
                if (targetRow < 0 || targetRow + height > rowCount)
                    return invalidParams("Argument 'targetRow' places the copied region outside rows 0-3.");

                const bool overwrite = overwriteOpt.value_or(false);
                const Command cmd = {"Paste pattern region", std::nullopt,
                                     [snap, place = *targetPlace, targetRow, mode = *mode, overwrite](Song& s) -> Status {
                                         return grid_detail::pasteRegionIntoSong(s, snap, place, targetRow, mode,
                                                                                 overwrite, 1);
                                     }};

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                payload->setProperty("targetPlace", *targetPlace);
                payload->setProperty("targetRow", targetRow);
                payload->setProperty("pastedColumns", snap.width);
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addPatternRegionProperties(props);
        props->setProperty("shift", makeIntegerProperty("Columns to rotate (positive=right, negative=left)."));

        registry.registerTool({
            .name = "rotate_pattern_region",
            .domain = "pattern_grid",
            .description = "Rotates columns or sub-row cells horizontally within a Pattern Grid region through the "
                           "Undo stack.",
            .inputSchema = makeObjectSchema(props, {"firstPlace", "lastPlace", "shift"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const int orderSize = static_cast<int>(ctx.editor.song().order.size());
                juce::String error;

                const auto region = grid_detail::parsePatternRegion(args, orderSize, true, error);
                if (!region)
                    return invalidParams(error);
                const auto shift = getStrictInt(args, "shift", true, error);
                if (!shift)
                    return invalidParams(error);

                const auto reg = *region;
                const int amount = *shift;
                const Command cmd = {
                    "Rotate pattern region", std::nullopt, [reg, amount](Song& song) -> Status {
                        const int width = reg.lastPlace - reg.firstPlace + 1;
                        const int toTheRight = amount % width;
                        const int newFirst = toTheRight > 0 ? width - toTheRight : -toTheRight;
                        if (newFirst == 0)
                            return Done{};

                        if (reg.firstRow == 0 && reg.lastRow == rowCount - 1) {
                            auto first = song.order.begin() + reg.firstPlace;
                            std::rotate(first, first + newFirst, first + width);
                            return Done{};
                        }

                        for (int row = reg.firstRow; row <= reg.lastRow; ++row) {
                            std::vector<std::optional<PatternId>> slice(static_cast<std::size_t>(width));
                            for (int i = 0; i < width; ++i)
                                slice[static_cast<std::size_t>(i)] =
                                    song.order[static_cast<std::size_t>(reg.firstPlace + i)].at(row);
                            std::rotate(slice.begin(), slice.begin() + newFirst, slice.end());
                            for (int i = 0; i < width; ++i)
                                song.order[static_cast<std::size_t>(reg.firstPlace + i)].at(row) =
                                    slice[static_cast<std::size_t>(i)];
                        }
                        return Done{};
                    }};

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                payload->setProperty("shift", *shift);
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        grid_detail::addPatternRegionProperties(props);

        registry.registerTool({
            .name = "reverse_pattern_region",
            .domain = "pattern_grid",
            .description = "Reverses column or sub-row cell order horizontally within a Pattern Grid region through "
                           "the Undo stack.",
            .inputSchema = makeObjectSchema(props, {"firstPlace", "lastPlace"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const int orderSize = static_cast<int>(ctx.editor.song().order.size());
                juce::String error;

                const auto region = grid_detail::parsePatternRegion(args, orderSize, true, error);
                if (!region)
                    return invalidParams(error);

                const auto reg = *region;
                const Command cmd = {
                    "Reverse pattern region", std::nullopt, [reg](Song& song) -> Status {
                        const int width = reg.lastPlace - reg.firstPlace + 1;
                        if (reg.firstRow == 0 && reg.lastRow == rowCount - 1) {
                            auto first = song.order.begin() + reg.firstPlace;
                            std::reverse(first, first + width);
                            return Done{};
                        }

                        for (int row = reg.firstRow; row <= reg.lastRow; ++row) {
                            for (int i = 0; i < width / 2; ++i) {
                                std::swap(song.order[static_cast<std::size_t>(reg.firstPlace + i)].at(row),
                                          song.order[static_cast<std::size_t>(reg.lastPlace - i)].at(row));
                            }
                        }
                        return Done{};
                    }};

                if (const auto failed = grid_detail::applyCommand(ctx, cmd))
                    return toolError(*failed);

                auto payload = makeObject();
                payload->setProperty("orderLength", static_cast<int>(ctx.editor.song().order.size()));
                grid_detail::addUndoFields(payload, ctx.editor);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("firstPlace",
                           makeIntegerProperty("First 0-based column of the Group range (inclusive).", 0,
                                               mostOrderEntries - 1));
        props->setProperty("lastPlace",
                           makeIntegerProperty("Last 0-based column of the Group range (inclusive).", 0,
                                               mostOrderEntries - 1));
        props->setProperty("clear", makeBooleanProperty("Clear the active Group range when true."));
        props->setProperty("loop", makeBooleanProperty("Optional transport loop enable/disable flag."));

        registry.registerTool({
            .name = "set_loop_range",
            .domain = "pattern_grid",
            .description = "Sets or clears the Pattern Grid Group range and optionally toggles transport looping.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = grid_detail::argsOf(arguments);
                const int orderSize = static_cast<int>(ctx.editor.song().order.size());
                juce::String error;

                const auto firstPlace = getStrictInt(args, "firstPlace", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto lastPlace = getStrictInt(args, "lastPlace", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto clearFlag = getStrictBool(args, "clear", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto loopFlag = getStrictBool(args, "loop", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const bool hasRange = firstPlace.has_value() || lastPlace.has_value();
                const bool wantsClear = clearFlag.value_or(false);
                if (hasRange && wantsClear)
                    return invalidParams("Specify either 'firstPlace'/'lastPlace' or 'clear: true', not both.");
                if (firstPlace.has_value() != lastPlace.has_value())
                    return invalidParams("Both 'firstPlace' and 'lastPlace' must be provided together.");
                if (!hasRange && !wantsClear && !loopFlag.has_value())
                    return invalidParams("Specify 'firstPlace'/'lastPlace', 'clear: true', or 'loop'.");

                if (hasRange) {
                    if (*firstPlace < 0 || *lastPlace < *firstPlace || *lastPlace >= orderSize)
                        return invalidParams("Group range must satisfy 0 <= firstPlace <= lastPlace <= " +
                                             juce::String(orderSize - 1) + ".");
                    ctx.workspace.setGroup(PlaceRange{*firstPlace, *lastPlace});
                } else if (wantsClear) {
                    ctx.workspace.setGroup(std::nullopt);
                }

                if (loopFlag)
                    ctx.workspace.setLooping(*loopFlag);

                return toolOk(grid_detail::serializeLoopState(ctx));
            },
        });
    }
}

} // namespace iconsequence::mcp
