#include "InspectionTools.h"

#include "../../controls/Workspace.h"
#include "../../files/SongDesk.h"
#include "core/edit/Editor.h"
#include "core/model/EffectGoals.h"
#include "core/model/Racks.h"
#include "core/playback/SilentTracks.h"

#include <array>

namespace iconsequence::mcp {

namespace inspection_detail {

struct EffectLabel {
    const char* kind;
    const char* pedal;
};

EffectLabel labelOf(const Effect& effect)
{
    return std::visit(
        [](const auto& value) -> EffectLabel {
            using Kind = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<Kind, NoEffect>)
                return {"empty", ""};
            else if constexpr (std::is_same_v<Kind, Delay>)
                return {"delay", "Lily Echo"};
            else if constexpr (std::is_same_v<Kind, Reverb>)
                return {"reverb", "Deep Ocean"};
            else if constexpr (std::is_same_v<Kind, TrackFilter>)
                return {"filter", "Hot Toad"};
            else if constexpr (std::is_same_v<Kind, Eq>)
                return {"eq", "Voodoo FX 3000"};
            else if constexpr (std::is_same_v<Kind, Compressor>)
                return {"compressor", "Shark Bite"};
            else if constexpr (std::is_same_v<Kind, TubeDrive>)
                return {"tube_drive", "Hot Rod"};
            else if constexpr (std::is_same_v<Kind, Pumper>)
                return {"pumper", "Dolphin Jumper"};
            else if constexpr (std::is_same_v<Kind, Gate>)
                return {"gate", "The Black"};
            else if constexpr (std::is_same_v<Kind, Tremolo>)
                return {"tremolo", "Milkshake"};
            else if constexpr (std::is_same_v<Kind, Amp>)
                return {"amp", "Grand Touring"};
            else if constexpr (std::is_same_v<Kind, Fuzz>)
                return {"fuzz", "16-Bit Master"};
            else if constexpr (std::is_same_v<Kind, Crusher>)
                return {"crusher", "8-Bit Hero"};
            else if constexpr (std::is_same_v<Kind, Distortion>)
                return {"distortion", "The Wizard"};
            else if constexpr (std::is_same_v<Kind, RingMod>)
                return {"ring_mod", "Final Bell II"};
            else if constexpr (std::is_same_v<Kind, Chorus>)
                return {"chorus", "Couch Co-Op"};
            else if constexpr (std::is_same_v<Kind, Flanger>)
                return {"flanger", "Astro-Matic"};
            else if constexpr (std::is_same_v<Kind, Maximizer>)
                return {"maximizer", "Chick"};
            else if constexpr (std::is_same_v<Kind, TinySpeaker>)
                return {"tiny_speaker", "4xAA"};
            else if constexpr (std::is_same_v<Kind, Stutter>)
                return {"stutter", "Fry Switch"};
            else if constexpr (std::is_same_v<Kind, Vinyl>)
                return {"vinyl", "The Bubbler"};
            else
                return {"unknown", ""};
        },
        effect);
}

const char* rackName(Rack rack)
{
    switch (rack) {
    case Rack::tracks:
        return "tracks";
    case Rack::group1:
        return "group1";
    case Rack::group2:
        return "group2";
    case Rack::group3:
        return "group3";
    case Rack::group4:
        return "group4";
    case Rack::master:
        return "master";
    }
    return "tracks";
}

juce::String goalName(const EffectGoal& goal)
{
    if (std::holds_alternative<ToMaster>(goal))
        return "master";
    if (const auto* group = std::get_if<ToGroup>(&goal))
        return "group" + juce::String(group->group + 1);
    if (const auto* fx = std::get_if<ToEffect>(&goal))
        return "fx:" + juce::String(fx->place + 1);
    return "master";
}

const char* reverseName(Reverse value)
{
    switch (value) {
    case Reverse::off:
        return "off";
    case Reverse::notes:
        return "notes";
    case Reverse::sound:
        return "sound";
    }
    return "off";
}

} // namespace inspection_detail

juce::DynamicObject::Ptr buildTransportPayload(const ToolContext& context)
{
    const auto& song = context.editor.song();
    const auto& workspace = context.workspace;
    const auto playheadPos = workspace.playhead();
    const auto engineHead = context.engine.playhead();

    auto playheadObj = makeObject();
    playheadObj->setProperty("state", engineHead.state == PlayState::playing ? "playing" : "stopped");
    if (playheadPos.place)
        playheadObj->setProperty("place", *playheadPos.place);
    else
        playheadObj->setProperty("place", juce::var());
    playheadObj->setProperty("step", playheadPos.step);

    auto obj = makeObject();
    obj->setProperty("playing", workspace.isPlaying());
    obj->setProperty("playHeard", workspace.isPlayHeard());
    obj->setProperty("tempo", song.tempo.value());
    obj->setProperty("shuffle", song.shuffle.value());
    obj->setProperty("loop", workspace.isLooping());
    if (const auto looped = workspace.loopedPlaces()) {
        auto range = makeObject();
        range->setProperty("first", looped->first);
        range->setProperty("last", looped->last);
        obj->setProperty("loopedPlaces", toVar(range));
    } else {
        obj->setProperty("loopedPlaces", juce::var());
    }
    obj->setProperty("halfSpeed", workspace.isAtHalfSpeed());
    obj->setProperty("metronome", workspace.isMetronomeOn());
    obj->setProperty("reverse", inspection_detail::reverseName(workspace.reverse()));
    obj->setProperty("record", workspace.isRecordOn());
    obj->setProperty("shownPlace", workspace.shownPlace());
    obj->setProperty("playhead", toVar(playheadObj));
    return obj;
}

void registerInspectionTools(ToolRegistry& registry)
{
    registry.registerTool({
        .name = "get_song_state",
        .domain = "inspection",
        .description = "Returns a summary of the open RibBit song, workspace state, undo availability, and transport.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const auto& song = ctx.editor.song();
            auto payload = makeObject();
            payload->setProperty("name", juce::String::fromUTF8(song.name.c_str()));
            payload->setProperty("author", juce::String::fromUTF8(song.author.c_str()));
            payload->setProperty("comment", juce::String::fromUTF8(song.comment.c_str()));
            payload->setProperty("title", ctx.desk.title());
            payload->setProperty("file", ctx.desk.file().getFullPathName());
            payload->setProperty("hasUnsavedChanges", ctx.editor.hasUnsavedChanges() || ctx.desk.hasUnsavedChanges());
            payload->setProperty("tempo", song.tempo.value());
            payload->setProperty("shuffle", song.shuffle.value());
            payload->setProperty("masterVolume", song.masterVolume.value());
            payload->setProperty("trackLock", song.trackLock);
            payload->setProperty("patternCount", static_cast<int>(song.patterns.size()));
            payload->setProperty("orderLength", static_cast<int>(song.order.size()));
            payload->setProperty("instrumentCount", static_cast<int>(song.instruments.size()));
            payload->setProperty("savedSoundCount", static_cast<int>(song.savedSounds.size()));
            payload->setProperty("shownPlace", ctx.workspace.shownPlace());
            if (const auto row = ctx.workspace.selectedRow())
                payload->setProperty("selectedRow", *row);
            else
                payload->setProperty("selectedRow", juce::var());
            payload->setProperty("side", ctx.workspace.side() == PatternSide::automation ? "automation" : "notes");
            payload->setProperty("canUndo", ctx.editor.canUndo());
            payload->setProperty("canRedo", ctx.editor.canRedo());
            payload->setProperty("transport", toVar(buildTransportPayload(ctx)));
            return toolOk(payload);
        },
    });

    registry.registerTool({
        .name = "list_tracks",
        .domain = "inspection",
        .description = "Lists all 16 mixer tracks (volume, mute, solo, silent state, FX sends) and the 4 track groups.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const auto& song = ctx.editor.song();
            const auto silent = silentTracks(song);

            juce::Array<juce::var> tracks;
            for (int index = 0; index < trackCount; ++index) {
                const auto& track = song.tracks[static_cast<std::size_t>(index)];
                juce::Array<juce::var> sends;
                for (const auto& amount : track.sends)
                    sends.add(amount.value());

                auto item = makeObject();
                item->setProperty("index", index);
                item->setProperty("number", index + 1);
                item->setProperty("group", rowOf(index));
                item->setProperty("volume", track.volume.value());
                item->setProperty("mute", track.mute);
                item->setProperty("solo", track.solo);
                item->setProperty("silent", silent[static_cast<std::size_t>(index)]);
                item->setProperty("sends", sends);
                tracks.add(toVar(item));
            }

            static constexpr std::array<const char*, rowCount> groupLabels{"1-4", "5-8", "9-12", "13-16"};
            juce::Array<juce::var> groups;
            for (int row = 0; row < rowCount; ++row) {
                const auto& group = song.trackGroups[static_cast<std::size_t>(row)];
                auto item = makeObject();
                item->setProperty("index", row);
                item->setProperty("label", groupLabels[static_cast<std::size_t>(row)]);
                item->setProperty("volume", group.volume.value());
                item->setProperty("mute", group.mute);
                item->setProperty("solo", group.solo);
                groups.add(toVar(item));
            }

            auto payload = makeObject();
            payload->setProperty("masterVolume", song.masterVolume.value());
            payload->setProperty("tracks", tracks);
            payload->setProperty("groups", groups);
            return toolOk(payload);
        },
    });

    registry.registerTool({
        .name = "list_patterns",
        .domain = "inspection",
        .description = "Lists all patterns in the song with note/stop/break/automation counts and the playing order.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const auto& song = ctx.editor.song();

            juce::Array<juce::var> patterns;
            for (const auto& pattern : song.patterns) {
                int notes = 0;
                int stops = 0;
                int breaks = 0;
                for (const auto& track : pattern.slots) {
                    for (const auto& slot : track) {
                        if (std::holds_alternative<Note>(slot))
                            ++notes;
                        else if (std::holds_alternative<Stop>(slot))
                            ++stops;
                        else if (std::holds_alternative<PatternBreak>(slot))
                            ++breaks;
                    }
                }
                auto item = makeObject();
                item->setProperty("id", shownNumber(pattern.id));
                item->setProperty("noteCount", notes);
                item->setProperty("stopCount", stops);
                item->setProperty("breakCount", breaks);
                item->setProperty("automationNoteCount", static_cast<int>(pattern.automation.size()));
                item->setProperty("playedSteps", playedStepCount(pattern));
                item->setProperty("isEmpty", isEmpty(pattern));
                patterns.add(toVar(item));
            }

            juce::Array<juce::var> order;
            for (int place = 0; place < static_cast<int>(song.order.size()); ++place) {
                const auto& column = song.order[static_cast<std::size_t>(place)];
                juce::Array<juce::var> rows;
                for (const auto& cell : column.patterns)
                    rows.add(cell ? juce::var(shownNumber(*cell)) : juce::var());
                auto item = makeObject();
                item->setProperty("place", place);
                item->setProperty("playedSteps", playedStepCount(song, column));
                item->setProperty("rows", rows);
                order.add(toVar(item));
            }

            auto payload = makeObject();
            payload->setProperty("shownPlace", ctx.workspace.shownPlace());
            payload->setProperty("patterns", patterns);
            payload->setProperty("order", order);
            return toolOk(payload);
        },
    });

    registry.registerTool({
        .name = "list_instruments",
        .domain = "inspection",
        .description = "Lists all instruments in the open song along with the currently selected instrument.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const auto& song = ctx.editor.song();
            juce::Array<juce::var> instruments;
            for (std::size_t index = 0; index < song.instruments.size(); ++index) {
                const auto& inst = song.instruments[index];
                int activeOscillators = 1;
                for (const auto& osc : inst.otherOscillators)
                    if (isOn(osc))
                        ++activeOscillators;

                auto item = makeObject();
                item->setProperty("number", static_cast<int>(index) + 1);
                item->setProperty("name", juce::String::fromUTF8(inst.name.c_str()));
                item->setProperty("isDrum", inst.isDrum);
                item->setProperty("synthVersion", inst.synthVersion.value());
                item->setProperty("activeOscillators", activeOscillators);
                item->setProperty("controlCount", static_cast<int>(inst.controls.size()));
                instruments.add(toVar(item));
            }

            auto payload = makeObject();
            payload->setProperty("selectedInstrument", ctx.workspace.instrument().value());
            payload->setProperty("trackLock", song.trackLock);
            payload->setProperty("instruments", instruments);
            return toolOk(payload);
        },
    });

    {
        auto props = makeObject();
        props->setProperty("rack", makeStringProperty("Optional rack filter.", {"all", "tracks", "master", "group1",
                                                                                "group2", "group3", "group4"}));
        props->setProperty("includeEmpty",
                           makeBooleanProperty("Include empty slots in the result (defaults to false)."));

        registry.registerTool({
            .name = "list_effects",
            .domain = "inspection",
            .description =
                "Lists effects across the FX 1-8, Master, and 4-track group racks with power, mix, and routing.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto* obj = arguments.getDynamicObject();
                const auto& args = obj != nullptr ? obj->getProperties() : juce::NamedValueSet{};

                juce::String error;
                const auto rackFilter = getStrictString(args, "rack", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto includeEmpty = getStrictBool(args, "includeEmpty", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const juce::String wantedRack = rackFilter.value_or("all");
                if (wantedRack != "all" && wantedRack != "tracks" && wantedRack != "master" && wantedRack != "group1" &&
                    wantedRack != "group2" && wantedRack != "group3" && wantedRack != "group4")
                    return invalidParams("Invalid rack filter '" + wantedRack + "'.");

                const auto& song = ctx.editor.song();
                juce::Array<juce::var> effects;
                for (int place = 0; place < allEffectPlaceCount; ++place) {
                    const Rack rack = rackOf(place);
                    const juce::String rName = inspection_detail::rackName(rack);
                    if (wantedRack != "all" && wantedRack != rName)
                        continue;

                    const Effect& effect = effectAt(song, place);
                    const bool isEmptySlot = std::holds_alternative<NoEffect>(effect);
                    if (isEmptySlot && !includeEmpty.value_or(false))
                        continue;

                    const auto label = inspection_detail::labelOf(effect);
                    auto item = makeObject();
                    item->setProperty("place", place);
                    item->setProperty("rack", rName);
                    item->setProperty("slot", numberInRack(place));
                    item->setProperty("kind", label.kind);
                    item->setProperty("pedalName", label.pedal);
                    item->setProperty("isOn", isSwitchedOn(effect));
                    if (rack == Rack::tracks && !isEmptySlot) {
                        const bool onSend = isOnSend(song, place);
                        item->setProperty("routing", onSend ? "send" : "insert");
                        if (onSend) {
                            if (const auto goal = goalOf(song, place))
                                item->setProperty("sendGoal", inspection_detail::goalName(*goal));
                        }
                    }
                    if (const auto mix = rowMixOf(effect))
                        item->setProperty("rowMix", *mix);
                    effects.add(toVar(item));
                }

                auto payload = makeObject();
                payload->setProperty("rack", wantedRack);
                payload->setProperty("totalPlaces", allEffectPlaceCount);
                payload->setProperty("effects", effects);
                return toolOk(payload);
            },
        });
    }

    registry.registerTool({
        .name = "get_transport",
        .domain = "inspection",
        .description =
            "Returns live transport state: playing, tempo, shuffle, loop, half-speed, metronome, and playhead.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            return toolOk(buildTransportPayload(ctx));
        },
    });
}

} // namespace iconsequence::mcp
