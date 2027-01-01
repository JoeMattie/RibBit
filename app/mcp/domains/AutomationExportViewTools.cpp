#include "AutomationExportViewTools.h"

#include "../../controls/Workspace.h"
#include "../../files/Paths.h"
#include "../../files/SongDesk.h"
#include "../../files/SongTemplate.h"
#include "../../files/SynthRules.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/Editor.h"
#include "core/model/Automation.h"
#include "core/model/EffectControls.h"
#include "export/mp3/Mp3Export.h"
#include "export/render/BackgroundJob.h"
#include "export/render/HeardSong.h"
#include "export/render/RenderForExport.h"
#include "export/render/SongTags.h"
#include "export/wav/WavExport.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/FileNames.h"
#include "synth/instruments/ControlTable.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace iconsequence::mcp {

namespace phase5_detail {

struct TempScratchFolder {
    juce::File dir;

    TempScratchFolder()
        : dir(juce::File::getSpecialLocation(juce::File::tempDirectory)
                  .getChildFile("ribbit-mcp-export-" + juce::Uuid().toString()))
    {
    }

    ~TempScratchFolder()
    {
        if (dir.exists())
            dir.deleteRecursively();
    }

    bool create() { return dir.createDirectory().wasOk(); }
};

juce::var makeAnyProperty(const juce::String& description)
{
    auto prop = makeObject();
    prop->setProperty("description", description);
    return toVar(prop);
}

juce::var makeObjectProperty(const juce::String& description)
{
    auto prop = makeObject();
    prop->setProperty("type", "object");
    prop->setProperty("description", description);
    return toVar(prop);
}

juce::var makeStringArrayProperty(const juce::String& description)
{
    auto items = makeObject();
    items->setProperty("type", "string");
    auto prop = makeObject();
    prop->setProperty("type", "array");
    prop->setProperty("description", description);
    prop->setProperty("items", toVar(items));
    return toVar(prop);
}

const juce::NamedValueSet& argSet(const juce::var& arguments)
{
    static const juce::NamedValueSet empty;
    const auto* obj = arguments.getDynamicObject();
    return obj != nullptr ? obj->getProperties() : empty;
}

std::optional<int> resolvePlace(const juce::NamedValueSet& args, const ToolContext& ctx, juce::String& error)
{
    const auto place = getStrictInt(args, "place", false, error);
    if (error.isNotEmpty())
        return std::nullopt;
    const int orderSize = static_cast<int>(ctx.editor.song().order.size());
    const int resolved = place.value_or(ctx.workspace.shownPlace());
    if (resolved < 0 || resolved >= orderSize) {
        error = "Argument 'place' must be between 0 and " + juce::String(orderSize - 1) + ".";
        return std::nullopt;
    }
    return resolved;
}

std::optional<SlotPosition> parseSlotPosition(const juce::NamedValueSet& args, juce::String& error)
{
    const auto track = getStrictInt(args, "track", true, error);
    if (!track)
        return std::nullopt;
    if (*track < 0 || *track >= trackCount) {
        error = "Argument 'track' must be between 0 and " + juce::String(trackCount - 1) + ".";
        return std::nullopt;
    }
    const auto step = getStrictInt(args, "step", true, error);
    if (!step)
        return std::nullopt;
    if (*step < 0 || *step >= stepCount) {
        error = "Argument 'step' must be between 0 and " + juce::String(stepCount - 1) + ".";
        return std::nullopt;
    }
    return SlotPosition{*track, *step};
}

std::optional<ControlValue> parseControlValue(const juce::var& raw, const juce::String& label, juce::String& error)
{
    if (raw.isBool() || raw.isVoid() || raw.isArray() || raw.isObject()) {
        error = "Value for '" + label + "' must be a finite number or string.";
        return std::nullopt;
    }
    if (raw.isInt() || raw.isInt64() || raw.isDouble()) {
        const double number = static_cast<double>(raw);
        if (!std::isfinite(number)) {
            error = "Numeric value for '" + label + "' must be finite.";
            return std::nullopt;
        }
        return ControlValue{number};
    }
    if (raw.isString())
        return ControlValue{raw.toString().toStdString()};

    error = "Value for '" + label + "' must be a finite number or string.";
    return std::nullopt;
}

bool validateControlAndValue(const ControlName& control, const ControlValue& value, juce::String& error)
{
    using Owner = ControlName::Owner;
    const juce::String name = juce::String::fromUTF8(control.text().c_str());

    if (control.owner == Owner::instrument || control.owner == Owner::ownInstrument) {
        if (control.oscillator > 1 && control.setting == oscillatorSwitch) {
            if (value == ControlValue{std::string(oscillatorIsOn)} ||
                value == ControlValue{std::string(oscillatorIsOff)})
                return true;
            error = "Control '" + name + "' requires \"on\" or \"off\".";
            return false;
        }
        const auto found = findControl(control.setting);
        if (!found) {
            error = "Unknown instrument control '" + name + "'.";
            return false;
        }
        const ControlInfo& info = controlInfo(*found);
        if (control.oscillator > 1 && info.ofWholeSound) {
            error = "Control '" + name + "' applies to the whole instrument, not oscillator " +
                    juce::String(control.oscillator) + ".";
            return false;
        }
        if (const auto* number = std::get_if<double>(&value)) {
            if (info.scale == ControlScale::choice) {
                error = "Control '" + name + "' expects a string choice id.";
                return false;
            }
            if (*number < lowestNumber(info) || *number > highestNumber(info)) {
                error = "Numeric value for '" + name + "' must be between " + juce::String(lowestNumber(info)) +
                        " and " + juce::String(highestNumber(info)) + ".";
                return false;
            }
            return true;
        }
        if (!valueFrom(info, value)) {
            error = "Invalid value for instrument control '" + name + "'.";
            return false;
        }
        return true;
    }

    if (control.isOfEffect()) {
        const auto found = findEffectControl(control.kind, control.setting);
        if (!found) {
            error = "Unknown effect control '" + name + "'.";
            return false;
        }
        if (!effectControls()[*found].from(value)) {
            error = "Value is out of range or wrong type for effect control '" + name + "'.";
            return false;
        }
        return true;
    }

    const auto checkPercent = [&] {
        const auto* number = std::get_if<double>(&value);
        if (number == nullptr || *number < Volume::lowest || *number > Volume::highest) {
            error = "Control '" + name + "' requires a number between " + juce::String(Volume::lowest) + " and " +
                    juce::String(Volume::highest) + ".";
            return false;
        }
        return true;
    };
    const auto checkSwitch = [&] {
        if (value == ControlValue{std::string("on")} || value == ControlValue{std::string("off")})
            return true;
        error = "Control '" + name + "' requires \"on\" or \"off\".";
        return false;
    };

    if (control.owner == Owner::master) {
        if (control.setting != "volume") {
            error = "Unknown master control '" + name + "'.";
            return false;
        }
        return checkPercent();
    }

    if (control.owner == Owner::track || control.owner == Owner::ownTrack) {
        if (control.setting == "volume" || placeOfSend(control.setting).has_value())
            return checkPercent();
        if (control.setting == "mute" || control.setting == "solo")
            return checkSwitch();
        error = "Unknown track control '" + name + "'.";
        return false;
    }

    if (control.owner == Owner::trackGroup || control.owner == Owner::ownTrackGroup) {
        if (control.setting == "volume")
            return checkPercent();
        if (control.setting == "mute" || control.setting == "solo")
            return checkSwitch();
        error = "Unknown track group control '" + name + "'.";
        return false;
    }

    error = "Unsupported automation control '" + name + "'.";
    return false;
}

ControlValue normalizeControlValue(const ControlName& control, const ControlValue& value)
{
    if (control.isOfEffect()) {
        const auto idx = findEffectControl(control.kind, control.setting);
        return effectControls()[*idx].stored(*effectControls()[*idx].from(value));
    }
    if (const auto* num = std::get_if<double>(&value)) {
        using Owner = ControlName::Owner;
        if (control.owner == Owner::master || control.owner == Owner::track || control.owner == Owner::trackGroup)
            return static_cast<double>(static_cast<int>(std::lround(*num)));
    }
    return value;
}

juce::var controlValueToVar(const ControlValue& value)
{
    if (const auto* number = std::get_if<double>(&value))
        return juce::var{*number};
    if (const auto* text = std::get_if<std::string>(&value))
        return juce::var{juce::String::fromUTF8(text->c_str())};
    if (const auto* unknown = std::get_if<UnknownValue>(&value))
        return juce::var{juce::String::fromUTF8(unknown->json.c_str())};
    return juce::var{"drawn_wave"};
}

juce::DynamicObject::Ptr automationNotePayload(int place, SlotPosition position, const AutomationNote* note)
{
    auto payload = makeObject();
    payload->setProperty("place", place);
    payload->setProperty("track", position.track);
    payload->setProperty("step", position.step);
    payload->setProperty("exists", note != nullptr);
    payload->setProperty("glide", note != nullptr && note->glide);

    auto targets = makeObject();
    if (note != nullptr) {
        for (const auto& [key, val] : note->changes)
            targets->setProperty(juce::Identifier(juce::String::fromUTF8(key.c_str())), controlValueToVar(val));
    }
    payload->setProperty("targets", toVar(targets));
    payload->setProperty("targetCount", note != nullptr ? static_cast<int>(note->changes.size()) : 0);
    return payload;
}

juce::DynamicObject::Ptr automationNoteState(const ToolContext& ctx, int place, SlotPosition position)
{
    const auto back = automationOf(ctx.editor.song(), ctx.editor.song().order[static_cast<std::size_t>(place)]);
    const auto found = back.find(position);
    auto payload = automationNotePayload(place, position, found != back.end() ? &found->second : nullptr);
    payload->setProperty("canUndo", ctx.editor.canUndo());
    payload->setProperty("canRedo", ctx.editor.canRedo());
    return payload;
}

bool hasTrailingSeparator(const juce::String& rawPath)
{
    return rawPath.endsWithChar('/') || rawPath.endsWithChar('\\');
}

std::optional<juce::File> validateFilePathWithExtension(const juce::String& rawPath,
                                                        const juce::String& requiredExtension, juce::String& error)
{
    const juce::String trimmed = rawPath.trim();
    if (trimmed.isEmpty()) {
        error = "Argument 'path' must not be empty.";
        return std::nullopt;
    }
    if (hasTrailingSeparator(trimmed)) {
        error = "Argument 'path' must name a file, not a directory.";
        return std::nullopt;
    }
    const juce::File target = juce::File::getCurrentWorkingDirectory().getChildFile(trimmed);
    if (target.isDirectory()) {
        error = "Argument 'path' points to a directory: " + target.getFullPathName();
        return std::nullopt;
    }
    if (!target.getFileName().endsWithIgnoreCase(requiredExtension) ||
        target.getFileNameWithoutExtension().trim().isEmpty()) {
        error = "Argument 'path' must name a file ending in " + requiredExtension + ".";
        return std::nullopt;
    }
    return target;
}

std::optional<SongEnd> parseSongEnd(const std::optional<juce::String>& raw, juce::String& error)
{
    if (!raw || *raw == "fade_out")
        return SongEnd::soundsFadeOut;
    if (*raw == "stop_at_last_step")
        return SongEnd::stopAtLastStep;
    error = "Argument 'songEnd' must be 'fade_out' or 'stop_at_last_step'.";
    return std::nullopt;
}

juce::DynamicObject::Ptr loudnessPayload(const ExportLoudness& loudness)
{
    auto obj = makeObject();
    if (loudness.integratedLufs)
        obj->setProperty("integratedLufs", *loudness.integratedLufs);
    else
        obj->setProperty("integratedLufs", juce::var());
    if (loudness.samplePeakDbfs)
        obj->setProperty("samplePeakDbfs", *loudness.samplePeakDbfs);
    else
        obj->setProperty("samplePeakDbfs", juce::var());
    return obj;
}

juce::DynamicObject::Ptr leftOutPayload(const LeftOutTracks& leftOut)
{
    juce::Array<juce::var> muted;
    for (int track : leftOut.muted)
        muted.add(track);
    juce::Array<juce::var> throughSolo;
    for (int track : leftOut.throughSolo)
        throughSolo.add(track);
    auto obj = makeObject();
    obj->setProperty("muted", muted);
    obj->setProperty("throughSolo", throughSolo);
    return obj;
}

enum class ExportJobState { idle, running, completed, failed, cancelled };

const char* exportJobStateName(ExportJobState state)
{
    switch (state) {
    case ExportJobState::idle:
        return "idle";
    case ExportJobState::running:
        return "running";
    case ExportJobState::completed:
        return "completed";
    case ExportJobState::failed:
        return "failed";
    case ExportJobState::cancelled:
        return "cancelled";
    }
    return "idle";
}

struct ExportJobSnapshot {
    ExportJobState state = ExportJobState::idle;
    int jobId = 0;
    juce::String format;
    juce::String path;
    juce::String quality;
    juce::String songEnd;
    double progress = 0.0;
    juce::int64 bytesWritten = 0;
    juce::int64 frames = 0;
    int sampleRate = 0;
    int bitrateKbps = 0;
    LeftOutTracks leftOut;
    std::optional<ExportLoudness> loudness;
    juce::String error;
};

juce::DynamicObject::Ptr buildExportJobPayload(const ExportJobSnapshot& snap)
{
    auto payload = makeObject();
    payload->setProperty("state", exportJobStateName(snap.state));
    payload->setProperty("running", snap.state == ExportJobState::running);
    payload->setProperty("jobId", snap.jobId);
    payload->setProperty("format", snap.format);
    payload->setProperty("path", snap.path);
    payload->setProperty("quality", snap.quality);
    payload->setProperty("songEnd", snap.songEnd);
    payload->setProperty("progress", snap.progress);
    payload->setProperty("bytesWritten", snap.bytesWritten);
    payload->setProperty("error", snap.error);
    if (snap.format == "mp3" && snap.bitrateKbps > 0)
        payload->setProperty("bitrateKbps", snap.bitrateKbps);
    if (snap.state == ExportJobState::completed) {
        payload->setProperty("frames", snap.frames);
        payload->setProperty("sampleRate", snap.sampleRate);
        payload->setProperty("leftOutTracks", toVar(leftOutPayload(snap.leftOut)));
        if (snap.loudness)
            payload->setProperty("loudness", toVar(loudnessPayload(*snap.loudness)));
    }
    return payload;
}

class ExportJobManager final {
public:
    ~ExportJobManager() { cancelAndJoin(); }

    ExportJobSnapshot current() const
    {
        std::scoped_lock lock(mutex);
        return snapshot;
    }

    bool isRunning() const
    {
        std::scoped_lock lock(mutex);
        return snapshot.state == ExportJobState::running;
    }

    void cancelAndJoin()
    {
        std::thread toJoin;
        {
            std::scoped_lock lock(mutex);
            cancelFlag.store(true, std::memory_order_release);
            if (worker.joinable())
                toJoin = std::move(worker);
        }
        if (toJoin.joinable())
            toJoin.join();
    }

    Result<ExportJobSnapshot> startJob(Song songSnapshot, LeftOutTracks leftOut, juce::File target, bool overwrite,
                                       SongEnd songEnd, std::optional<WavQuality> wavQuality,
                                       std::optional<Mp3Quality> mp3Quality)
    {
        std::thread previous;
        {
            std::scoped_lock lock(mutex);
            if (snapshot.state == ExportJobState::running)
                return Error{ErrorKind::refused, "An audio export job is already running."};
            if (worker.joinable())
                previous = std::move(worker);
        }
        if (previous.joinable())
            previous.join();

        const bool isMp3 = mp3Quality.has_value();
        ExportJobSnapshot started;
        {
            std::scoped_lock lock(mutex);
            if (snapshot.state == ExportJobState::running)
                return Error{ErrorKind::refused, "An audio export job is already running."};

            cancelFlag.store(false, std::memory_order_release);
            const int id = ++nextJobId;

            snapshot = ExportJobSnapshot{};
            snapshot.state = ExportJobState::running;
            snapshot.jobId = id;
            snapshot.format = isMp3 ? "mp3" : "wav";
            snapshot.path = target.getFullPathName();
            snapshot.quality = isMp3 ? (*mp3Quality == Mp3Quality::high     ? "high"
                                        : *mp3Quality == Mp3Quality::medium ? "medium"
                                                                            : "small")
                                     : (*wavQuality == WavQuality::bits24 ? "24bit" : "16bit");
            snapshot.songEnd = songEnd == SongEnd::stopAtLastStep ? "stop_at_last_step" : "fade_out";
            snapshot.progress = 0.0;
            snapshot.bytesWritten = 0;
            snapshot.sampleRate = 44100;
            snapshot.bitrateKbps = isMp3 ? kilobitsPerSecond(*mp3Quality) : 0;
            snapshot.leftOut = std::move(leftOut);
            started = snapshot;

            worker = std::thread([this, id, song = std::move(songSnapshot), target = std::move(target), overwrite,
                                  songEnd, wavQuality, mp3Quality]() mutable {
                runWorker(id, std::move(song), std::move(target), overwrite, songEnd, wavQuality, mp3Quality);
            });
        }
        return started;
    }

private:
    void markCancelled(int jobId)
    {
        std::scoped_lock lock(mutex);
        if (snapshot.jobId == jobId) {
            snapshot.state = ExportJobState::cancelled;
            snapshot.bytesWritten = 0;
            snapshot.error = "Audio export was cancelled.";
        }
    }

    void markFailed(int jobId, const juce::String& message)
    {
        std::scoped_lock lock(mutex);
        if (snapshot.jobId == jobId) {
            snapshot.state = ExportJobState::failed;
            snapshot.bytesWritten = 0;
            snapshot.error = message;
        }
    }

    void runWorker(int jobId, Song song, juce::File target, bool overwrite, SongEnd songEnd,
                   std::optional<WavQuality> wavQuality, std::optional<Mp3Quality> mp3Quality)
    {
        const auto isCancelled = [this] { return cancelFlag.load(std::memory_order_acquire); };
        if (isCancelled())
            return markCancelled(jobId);

        TempScratchFolder scratch;
        if (!scratch.create())
            return markFailed(jobId, "Could not create temporary scratch directory for audio export.");

        const JobControl job{
            .onProgress =
                [this, jobId](double done) {
                    std::scoped_lock lock(mutex);
                    if (snapshot.jobId == jobId && snapshot.state == ExportJobState::running)
                        snapshot.progress = std::clamp(done, 0.0, 1.0);
                },
            .shouldCancel = isCancelled,
        };

        const ExportSoundOptions options{.end = songEnd, .scratchFolder = pathTo(scratch.dir), .sampleRate = 44100};
        auto rendered = renderForExport(song, options, partOf(job, 0.0, 0.9));
        if (!rendered) {
            if (isCancelled() || rendered.error().kind == ErrorKind::cancelled)
                return markCancelled(jobId);
            return markFailed(jobId, "Could not render song for export: " +
                                         juce::String::fromUTF8(rendered.error().message.c_str()));
        }
        if (isCancelled())
            return markCancelled(jobId);

        auto sound = std::move(rendered).value();
        const ExportLoudness measured = sound.loudness();
        const SongTags tags = tagsOf(song);

        const juce::File parent = target.getParentDirectory();
        if (parent != juce::File{} && !parent.exists() && !parent.createDirectory().wasOk())
            return markFailed(jobId, "Could not create output folder: " + parent.getFullPathName());
        if (isCancelled())
            return markCancelled(jobId);

        const bool isMp3 = mp3Quality.has_value();
        juce::TemporaryFile temp{target};
        {
            auto stream = temp.getFile().createOutputStream();
            if (stream == nullptr)
                return markFailed(jobId, "Could not open temporary file for writing: " + target.getFullPathName());

            const ByteReceiver receive = [&stream, &isCancelled](std::span<const std::byte> chunk) -> Status {
                if (isCancelled())
                    return Error{ErrorKind::cancelled, "Audio export was cancelled."};
                if (chunk.empty())
                    return Done{};
                if (!stream->write(chunk.data(), chunk.size()))
                    return Error{ErrorKind::cannotWrite, "Failed while writing exported audio bytes."};
                return Done{};
            };

            const JobControl encodeJob = partOf(job, 0.9, 1.0);
            const Status writeStatus = isMp3 ? writeMp3(sound, *mp3Quality, tags, receive, encodeJob)
                                             : writeWav(sound, *wavQuality, tags, receive, encodeJob);
            if (!writeStatus) {
                if (isCancelled() || writeStatus.error().kind == ErrorKind::cancelled)
                    return markCancelled(jobId);
                return markFailed(jobId, "Could not encode audio file: " +
                                             juce::String::fromUTF8(writeStatus.error().message.c_str()));
            }
            stream->flush();
        }

        if (isCancelled())
            return markCancelled(jobId);
        if (!overwrite && target.existsAsFile())
            return markFailed(jobId, "Target file already exists: " + target.getFullPathName() +
                                         ". Pass overwrite: true to replace it.");
        if (!temp.overwriteTargetFileWithTemporary())
            return markFailed(jobId, "Could not write target export file: " + target.getFullPathName());

        std::scoped_lock lock(mutex);
        if (snapshot.jobId == jobId) {
            snapshot.state = ExportJobState::completed;
            snapshot.progress = 1.0;
            snapshot.bytesWritten = target.getSize();
            snapshot.frames = static_cast<juce::int64>(sound.frames());
            snapshot.sampleRate = static_cast<int>(std::lround(sound.sampleRate()));
            snapshot.loudness = measured;
            snapshot.error = {};
        }
    }

    mutable std::mutex mutex;
    std::atomic<bool> cancelFlag{false};
    int nextJobId = 0;
    ExportJobSnapshot snapshot;
    std::thread worker;
};

ToolCallResult startAudioExport(ToolContext& ctx, ExportJobManager& exportManager, const juce::File& target,
                                bool overwrite, SongEnd songEnd, std::optional<WavQuality> wavQuality,
                                std::optional<Mp3Quality> mp3Quality)
{
    if (ctx.desk.runningExport() != nullptr)
        return toolError("Another audio export is currently running.");

    if (exportManager.isRunning()) {
        const auto current = exportManager.current();
        return toolError("An MCP audio export job is already running (jobId " + juce::String(current.jobId) + ").",
                         buildExportJobPayload(current));
    }

    const bool isMp3 = mp3Quality.has_value();
    if (isMp3) {
        if (const Status mp3Cap = canExportMp3(); !mp3Cap) {
            auto details = makeObject();
            details->setProperty("mp3Supported", false);
            return toolError(juce::String::fromUTF8(mp3Cap.error().message.c_str()), details);
        }
    }

    if (target.existsAsFile() && !overwrite)
        return toolError("Target file already exists: " + target.getFullPathName() +
                         ". Pass overwrite: true to replace it.");

    const Song& song = ctx.editor.song();
    if (const auto why = whyNothingToExport(song))
        return toolError(juce::String::fromUTF8(why->message.c_str()));

    Song songCopy = song;
    LeftOutTracks leftOut = leftOutTracks(songCopy);
    auto started = exportManager.startJob(std::move(songCopy), std::move(leftOut), target, overwrite, songEnd,
                                          wavQuality, mp3Quality);
    if (!started)
        return toolError(juce::String::fromUTF8(started.error().message.c_str()),
                         buildExportJobPayload(exportManager.current()));

    auto payload = buildExportJobPayload(started.value());
    payload->setProperty("started", true);
    return toolOk(payload);
}

const char* viewPanelName(ViewPanel panel)
{
    switch (panel) {
    case ViewPanel::piano:
        return "piano";
    case ViewPanel::instruments:
        return "instruments";
    case ViewPanel::fxShelf:
        return "fx_shelf";
    case ViewPanel::automation:
        return "automation";
    case ViewPanel::rack:
        return "rack";
    case ViewPanel::mixer:
        return "mixer";
    case ViewPanel::song:
        return "song";
    }
    return "piano";
}

std::optional<ViewPanel> parseViewPanel(const juce::String& name)
{
    if (name == "piano")
        return ViewPanel::piano;
    if (name == "instruments")
        return ViewPanel::instruments;
    if (name == "fx_shelf")
        return ViewPanel::fxShelf;
    if (name == "automation")
        return ViewPanel::automation;
    if (name == "rack")
        return ViewPanel::rack;
    if (name == "mixer")
        return ViewPanel::mixer;
    if (name == "song")
        return ViewPanel::song;
    return std::nullopt;
}

juce::DynamicObject::Ptr buildViewStatePayload(const ToolContext& ctx)
{
    ViewSnapshot snap;
    if (ctx.viewControl != nullptr) {
        snap = ctx.viewControl->currentView();
    } else {
        snap.hasLiveUi = false;
        snap.automationSide = ctx.workspace.side() == PatternSide::automation;
        snap.pianoVisible = !snap.automationSide;
        snap.activeView = snap.automationSide ? ViewPanel::automation : ViewPanel::piano;
    }

    const SlotPosition cursor = ctx.workspace.cursor();
    auto payload = makeObject();
    payload->setProperty("hasLiveUi", snap.hasLiveUi);
    payload->setProperty("activeView", viewPanelName(snap.activeView));
    payload->setProperty("pianoVisible", snap.pianoVisible);
    payload->setProperty("instrumentsOpen", snap.instrumentsOpen);
    payload->setProperty("fxShelfOpen", snap.fxShelfOpen);
    payload->setProperty("automationSide", snap.automationSide);
    payload->setProperty("rackOpen", snap.rackOpen);
    payload->setProperty("mixerOpen", snap.mixerOpen);
    payload->setProperty("songWindowOpen", snap.songWindowOpen);
    payload->setProperty("side", ctx.workspace.side() == PatternSide::automation ? "automation" : "notes");
    payload->setProperty("activeTrack", cursor.track);
    payload->setProperty("activeStep", cursor.step);
    payload->setProperty("bank", rowOf(cursor.track));
    payload->setProperty("shownPlace", ctx.workspace.shownPlace());
    if (const auto row = ctx.workspace.selectedRow())
        payload->setProperty("selectedRow", *row);
    else
        payload->setProperty("selectedRow", juce::var());
    payload->setProperty("follow", ctx.workspace.isRecordOn());
    payload->setProperty("write", ctx.workspace.isWriting());
    payload->setProperty("armed", ctx.workspace.isArmed());
    return payload;
}

bool sameDiskFile(const juce::File& a, const juce::File& b)
{
    if (a == juce::File{} || b == juce::File{})
        return false;
    return a.getLinkedTarget() == b.getLinkedTarget();
}

} // namespace phase5_detail

void registerAutomationExportViewTools(ToolRegistry& registry)
{
    auto exportManager = std::make_shared<phase5_detail::ExportJobManager>();
    registry.registerShutdownHook([exportManager] { exportManager->cancelAndJoin(); });

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (defaults to shownPlace).", 0));
        props->setProperty("track", makeIntegerProperty("Optional 0-based track filter (0-15).", 0, trackCount - 1));

        registry.registerTool({
            .name = "list_automation_notes",
            .domain = "automation",
            .description = "Lists automation notes in a column with their positions, glide flags, and target values.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto place = phase5_detail::resolvePlace(args, ctx, error);
                if (!place)
                    return invalidParams(error);
                const auto trackFilter = getStrictInt(args, "track", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (trackFilter && (*trackFilter < 0 || *trackFilter >= trackCount))
                    return invalidParams("Argument 'track' must be between 0 and " + juce::String(trackCount - 1) +
                                         ".");

                const auto back =
                    automationOf(ctx.editor.song(), ctx.editor.song().order[static_cast<std::size_t>(*place)]);
                juce::Array<juce::var> notes;
                for (const auto& [position, note] : back) {
                    if (trackFilter && position.track != *trackFilter)
                        continue;
                    notes.add(toVar(phase5_detail::automationNotePayload(*place, position, &note)));
                }

                auto payload = makeObject();
                payload->setProperty("place", *place);
                payload->setProperty("shownPlace", ctx.workspace.shownPlace());
                payload->setProperty("side", ctx.workspace.side() == PatternSide::automation ? "automation" : "notes");
                payload->setProperty("count", notes.size());
                payload->setProperty("notes", notes);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (defaults to shownPlace).", 0));
        props->setProperty("track", makeIntegerProperty("0-based track index (0-15).", 0, trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step index (0-31).", 0, stepCount - 1));

        registry.registerTool({
            .name = "get_automation_note",
            .domain = "automation",
            .description = "Returns the automation note at (place, track, step), including glide and target values.",
            .inputSchema = makeObjectSchema(props, {"track", "step"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto place = phase5_detail::resolvePlace(args, ctx, error);
                if (!place)
                    return invalidParams(error);
                const auto position = phase5_detail::parseSlotPosition(args, error);
                if (!position)
                    return invalidParams(error);
                return toolOk(phase5_detail::automationNoteState(ctx, *place, *position));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (defaults to shownPlace).", 0));
        props->setProperty("track", makeIntegerProperty("0-based track index (0-15).", 0, trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step index (0-31).", 0, stepCount - 1));
        props->setProperty("glide", makeBooleanProperty("Whether automation values glide smoothly (defaults to false)."));
        props->setProperty("targets",
                           phase5_detail::makeObjectProperty(
                               "Optional object mapping canonical control names to numeric or string values."));

        registry.registerTool({
            .name = "place_automation_note",
            .domain = "automation",
            .description =
                "Places or replaces an automation note at (place, track, step) with optional glide and target map.",
            .inputSchema = makeObjectSchema(props, {"track", "step"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto place = phase5_detail::resolvePlace(args, ctx, error);
                if (!place)
                    return invalidParams(error);
                const auto position = phase5_detail::parseSlotPosition(args, error);
                if (!position)
                    return invalidParams(error);
                const auto glide = getStrictBool(args, "glide", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                AutomationNote note;
                note.glide = glide.value_or(false);

                if (args.contains("targets")) {
                    const auto& rawTargets = args["targets"];
                    const auto* targetObj = rawTargets.getDynamicObject();
                    if (targetObj == nullptr)
                        return invalidParams("Argument 'targets' must be an object.");

                    const int row = rowOf(position->track);
                    for (const auto& entry : targetObj->getProperties()) {
                        const auto parsedName = ControlName::from(entry.name.toString().toStdString());
                        if (!parsedName)
                            return invalidParams("Invalid automation control name '" + entry.name.toString() + "'.");
                        const auto parsedVal =
                            phase5_detail::parseControlValue(entry.value, entry.name.toString(), error);
                        if (!parsedVal)
                            return invalidParams(error);
                        const ControlName resolved = parsedName->inRow(row);
                        if (!phase5_detail::validateControlAndValue(resolved, *parsedVal, error))
                            return invalidParams(error);
                        note.changes.insert_or_assign(resolved.text(),
                                                      phase5_detail::normalizeControlValue(resolved, *parsedVal));
                    }
                }

                if (!ctx.workspace.change(setAutomationNote(*place, *position, std::move(note))))
                    return toolError("Could not place automation note at the requested position.");

                return toolOk(phase5_detail::automationNoteState(ctx, *place, *position));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (defaults to shownPlace).", 0));
        props->setProperty("track", makeIntegerProperty("0-based track index (0-15).", 0, trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step index (0-31).", 0, stepCount - 1));
        props->setProperty("control", makeStringProperty("Canonical automation control name, e.g. track.1.volume."));
        props->setProperty("value", phase5_detail::makeAnyProperty("Numeric or string value for the control."));
        props->setProperty("createIfMissing",
                           makeBooleanProperty("Create an automation note if none exists here (defaults to false)."));

        registry.registerTool({
            .name = "set_automation_target",
            .domain = "automation",
            .description = "Attaches or updates a parameter target and value on an automation note through Undo.",
            .inputSchema = makeObjectSchema(props, {"track", "step", "control", "value"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto place = phase5_detail::resolvePlace(args, ctx, error);
                if (!place)
                    return invalidParams(error);
                const auto position = phase5_detail::parseSlotPosition(args, error);
                if (!position)
                    return invalidParams(error);
                const auto controlStr = getStrictString(args, "control", true, error);
                if (!controlStr)
                    return invalidParams(error);
                if (!args.contains("value"))
                    return invalidParams("Missing required argument 'value'.");
                const auto createIfMissing = getStrictBool(args, "createIfMissing", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const auto parsedName = ControlName::from(controlStr->toStdString());
                if (!parsedName)
                    return invalidParams("Invalid automation control name '" + *controlStr + "'.");
                const auto parsedVal = phase5_detail::parseControlValue(args["value"], *controlStr, error);
                if (!parsedVal)
                    return invalidParams(error);

                const ControlName resolved = parsedName->inRow(rowOf(position->track));
                if (!phase5_detail::validateControlAndValue(resolved, *parsedVal, error))
                    return invalidParams(error);

                const auto back =
                    automationOf(ctx.editor.song(), ctx.editor.song().order[static_cast<std::size_t>(*place)]);
                const bool exists = back.contains(*position);

                if (!exists) {
                    if (!createIfMissing.value_or(false))
                        return toolError("No automation note exists at track " + juce::String(position->track) +
                                         ", step " + juce::String(position->step) +
                                         ". Call place_automation_note first or pass createIfMissing: true.");
                    AutomationNote created;
                    created.changes.emplace(resolved.text(),
                                            phase5_detail::normalizeControlValue(resolved, *parsedVal));
                    if (!ctx.workspace.change(setAutomationNote(*place, *position, std::move(created))))
                        return toolError("Could not create automation note with target.");
                } else {
                    if (!ctx.workspace.change(setInAutomationNote(*place, *position, resolved, *parsedVal)))
                        return toolError("Could not set automation target '" + *controlStr + "'.");
                }

                return toolOk(phase5_detail::automationNoteState(ctx, *place, *position));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (defaults to shownPlace).", 0));
        props->setProperty("track", makeIntegerProperty("0-based track index (0-15).", 0, trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step index (0-31).", 0, stepCount - 1));
        props->setProperty("control", makeStringProperty("Single canonical control name to remove."));
        props->setProperty("controls", phase5_detail::makeStringArrayProperty(
                                           "Array of canonical control names to remove in one Undo step."));

        registry.registerTool({
            .name = "remove_automation_target",
            .domain = "automation",
            .description = "Removes one or more parameter targets from an existing automation note through Undo.",
            .inputSchema = makeObjectSchema(props, {"track", "step"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto place = phase5_detail::resolvePlace(args, ctx, error);
                if (!place)
                    return invalidParams(error);
                const auto position = phase5_detail::parseSlotPosition(args, error);
                if (!position)
                    return invalidParams(error);

                std::vector<ControlName> toRemove;
                if (args.contains("control")) {
                    const auto single = getStrictString(args, "control", true, error);
                    if (!single)
                        return invalidParams(error);
                    const auto parsed = ControlName::from(single->toStdString());
                    if (!parsed)
                        return invalidParams("Invalid automation control name '" + *single + "'.");
                    toRemove.push_back(*parsed);
                }
                if (args.contains("controls")) {
                    const auto& arr = args["controls"];
                    if (!arr.isArray() || arr.size() == 0)
                        return invalidParams("Argument 'controls' must be a non-empty array of strings.");
                    for (int i = 0; i < arr.size(); ++i) {
                        if (!arr[i].isString())
                            return invalidParams("Every entry in 'controls' must be a string.");
                        const auto parsed = ControlName::from(arr[i].toString().toStdString());
                        if (!parsed)
                            return invalidParams("Invalid automation control name '" + arr[i].toString() + "'.");
                        toRemove.push_back(*parsed);
                    }
                }
                if (toRemove.empty())
                    return invalidParams("Provide either 'control' or 'controls' to remove.");

                const auto backBefore =
                    automationOf(ctx.editor.song(), ctx.editor.song().order[static_cast<std::size_t>(*place)]);
                const auto found = backBefore.find(*position);
                if (found == backBefore.end())
                    return toolError("No automation note exists at track " + juce::String(position->track) + ", step " +
                                     juce::String(position->step) + ".");

                const int beforeCount = static_cast<int>(found->second.changes.size());
                if (!ctx.workspace.change(takeOutOfAutomationNote(*place, *position, toRemove)))
                    return toolError("Could not remove automation targets.");

                const auto backAfter =
                    automationOf(ctx.editor.song(), ctx.editor.song().order[static_cast<std::size_t>(*place)]);
                const auto afterFound = backAfter.find(*position);
                const int afterCount =
                    afterFound != backAfter.end() ? static_cast<int>(afterFound->second.changes.size()) : 0;

                auto payload = phase5_detail::automationNoteState(ctx, *place, *position);
                payload->setProperty("removedCount", std::max(0, beforeCount - afterCount));
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (defaults to shownPlace).", 0));
        props->setProperty("track", makeIntegerProperty("0-based track index (0-15).", 0, trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based step index (0-31).", 0, stepCount - 1));
        props->setProperty("glide", makeBooleanProperty("True to enable glide, false to disable."));

        registry.registerTool({
            .name = "set_automation_glide",
            .domain = "automation",
            .description = "Enables or disables glide on an existing automation note through Undo.",
            .inputSchema = makeObjectSchema(props, {"track", "step", "glide"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto place = phase5_detail::resolvePlace(args, ctx, error);
                if (!place)
                    return invalidParams(error);
                const auto position = phase5_detail::parseSlotPosition(args, error);
                if (!position)
                    return invalidParams(error);
                const auto glide = getStrictBool(args, "glide", true, error);
                if (!glide)
                    return invalidParams(error);

                const auto back =
                    automationOf(ctx.editor.song(), ctx.editor.song().order[static_cast<std::size_t>(*place)]);
                if (!back.contains(*position))
                    return toolError("No automation note exists at track " + juce::String(position->track) + ", step " +
                                     juce::String(position->step) + ".");

                if (!ctx.workspace.change(setGlideOfAutomation(*place, SlotRect::single(*position), *glide)))
                    return toolError("Could not update automation glide.");

                return toolOk(phase5_detail::automationNoteState(ctx, *place, *position));
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index (defaults to shownPlace).", 0));
        props->setProperty("track", makeIntegerProperty("0-based starting track index (0-15).", 0, trackCount - 1));
        props->setProperty("step", makeIntegerProperty("0-based starting step index (0-31).", 0, stepCount - 1));
        props->setProperty("tracks", makeIntegerProperty("Number of tracks to clear (defaults to 1).", 1, trackCount));
        props->setProperty("steps", makeIntegerProperty("Number of steps to clear (defaults to 1).", 1, stepCount));

        registry.registerTool({
            .name = "delete_automation_note",
            .domain = "automation",
            .description = "Deletes one automation note or a rectangle of automation notes through Undo.",
            .inputSchema = makeObjectSchema(props, {"track", "step"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto place = phase5_detail::resolvePlace(args, ctx, error);
                if (!place)
                    return invalidParams(error);
                const auto position = phase5_detail::parseSlotPosition(args, error);
                if (!position)
                    return invalidParams(error);
                const auto tracks = getStrictInt(args, "tracks", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto steps = getStrictInt(args, "steps", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                const SlotRect rect{position->track, position->step, tracks.value_or(1), steps.value_or(1)};
                if (!isInGrid(rect))
                    return invalidParams("Deletion rectangle extends outside the 16x32 pattern grid.");

                const auto backBefore =
                    automationOf(ctx.editor.song(), ctx.editor.song().order[static_cast<std::size_t>(*place)]);
                int matchingBefore = 0;
                for (const auto& [pos, _] : backBefore)
                    if (rect.contains(pos))
                        ++matchingBefore;

                if (!ctx.workspace.change(clearAutomation(*place, rect)))
                    return toolError("Could not delete automation notes.");

                auto payload = makeObject();
                payload->setProperty("deleted", matchingBefore > 0);
                payload->setProperty("removedCount", matchingBefore);
                payload->setProperty("place", *place);
                payload->setProperty("track", rect.track);
                payload->setProperty("step", rect.step);
                payload->setProperty("tracks", rect.tracks);
                payload->setProperty("steps", rect.steps);
                payload->setProperty("canUndo", ctx.editor.canUndo());
                payload->setProperty("canRedo", ctx.editor.canRedo());
                return toolOk(payload);
            },
        });
    }

    registry.registerTool({
        .name = "get_export_status",
        .domain = "export",
        .description =
            "Reports current MCP/UI audio export job state (idle, running, completed, failed, cancelled) and host MP3 encoder support.",
        .inputSchema = makeObjectSchema(),
        .handler = [exportManager](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const Status mp3Cap = canExportMp3();
            const auto job = exportManager->current();
            auto* uiRunning = ctx.desk.runningExport();

            auto payload = phase5_detail::buildExportJobPayload(job);
            const bool mcpRunning = job.state == phase5_detail::ExportJobState::running;
            payload->setProperty("running", mcpRunning || uiRunning != nullptr);
            payload->setProperty("uiExportRunning", uiRunning != nullptr);
            payload->setProperty("fractionDone", mcpRunning           ? job.progress
                                                 : uiRunning != nullptr ? uiRunning->fractionDone()
                                                                        : job.progress);
            payload->setProperty("fileName", job.path.isNotEmpty() ? juce::File(job.path).getFileName()
                                             : uiRunning != nullptr ? uiRunning->fileName()
                                                                    : juce::String{});
            payload->setProperty("mp3Supported", mp3Cap.ok());
            payload->setProperty(
                "mp3UnavailableReason",
                mp3Cap ? juce::String{} : juce::String::fromUTF8(mp3Cap.error().message.c_str()));
            return toolOk(payload);
        },
    });

    {
        auto props = makeObject();
        props->setProperty("path", makeStringProperty("Output file path ending in .wav."));
        props->setProperty("quality", makeStringProperty("Bit depth (defaults to 16bit).", {"16bit", "24bit"}));
        props->setProperty(
            "songEnd",
            makeStringProperty("Ending mode (defaults to fade_out).", {"fade_out", "stop_at_last_step"}));
        props->setProperty("overwrite",
                           makeBooleanProperty("Allow replacing an existing file when true (defaults to false)."));

        registry.registerTool({
            .name = "export_wav",
            .domain = "export",
            .description =
                "Starts a background WAV export of the open song with safe path and overwrite validation; poll get_export_status for completion.",
            .inputSchema = makeObjectSchema(props, {"path"}),
            .handler = [exportManager](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto rawPath = getStrictString(args, "path", true, error);
                if (!rawPath)
                    return invalidParams(error);
                const auto target = phase5_detail::validateFilePathWithExtension(*rawPath, ".wav", error);
                if (!target)
                    return invalidParams(error);
                const auto qualityStr = getStrictString(args, "quality", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto songEndStr = getStrictString(args, "songEnd", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto overwrite = getStrictBool(args, "overwrite", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                WavQuality quality = WavQuality::bits16;
                if (qualityStr) {
                    if (*qualityStr == "16bit")
                        quality = WavQuality::bits16;
                    else if (*qualityStr == "24bit")
                        quality = WavQuality::bits24;
                    else
                        return invalidParams("Argument 'quality' must be '16bit' or '24bit'.");
                }
                const auto songEnd = phase5_detail::parseSongEnd(songEndStr, error);
                if (!songEnd)
                    return invalidParams(error);

                return phase5_detail::startAudioExport(ctx, *exportManager, *target, overwrite.value_or(false),
                                                       *songEnd, quality, std::nullopt);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("path", makeStringProperty("Output file path ending in .mp3."));
        props->setProperty("quality",
                           makeStringProperty("Bitrate preset (defaults to high: 320 kbps).", {"high", "medium", "small"}));
        props->setProperty(
            "songEnd",
            makeStringProperty("Ending mode (defaults to fade_out).", {"fade_out", "stop_at_last_step"}));
        props->setProperty("overwrite",
                           makeBooleanProperty("Allow replacing an existing file when true (defaults to false)."));

        registry.registerTool({
            .name = "export_mp3",
            .domain = "export",
            .description =
                "Starts a background MP3 export if the host provides an MP3 encoder; otherwise reports an honest error.",
            .inputSchema = makeObjectSchema(props, {"path"}),
            .handler = [exportManager](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto rawPath = getStrictString(args, "path", true, error);
                if (!rawPath)
                    return invalidParams(error);
                const auto target = phase5_detail::validateFilePathWithExtension(*rawPath, ".mp3", error);
                if (!target)
                    return invalidParams(error);
                const auto qualityStr = getStrictString(args, "quality", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto songEndStr = getStrictString(args, "songEnd", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto overwrite = getStrictBool(args, "overwrite", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                Mp3Quality quality = Mp3Quality::high;
                if (qualityStr) {
                    if (*qualityStr == "high")
                        quality = Mp3Quality::high;
                    else if (*qualityStr == "medium")
                        quality = Mp3Quality::medium;
                    else if (*qualityStr == "small")
                        quality = Mp3Quality::smallFile;
                    else
                        return invalidParams("Argument 'quality' must be 'high', 'medium', or 'small'.");
                }
                const auto songEnd = phase5_detail::parseSongEnd(songEndStr, error);
                if (!songEnd)
                    return invalidParams(error);

                return phase5_detail::startAudioExport(ctx, *exportManager, *target, overwrite.value_or(false),
                                                       *songEnd, std::nullopt, quality);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("folder", makeStringProperty("Optional folder path to list (defaults to Songs folder)."));
        props->setProperty("includeSubfolders",
                           makeBooleanProperty("Recurse into subfolders when true (defaults to false)."));

        registry.registerTool({
            .name = "list_songs_and_templates",
            .domain = "templates",
            .description = "Lists .rib songs and templates with default-template, built-in, and open-file flags.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto folderArg = getStrictString(args, "folder", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto includeSubfolders = getStrictBool(args, "includeSubfolders", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                juce::File folder;
                if (folderArg) {
                    if (folderArg->trim().isEmpty())
                        return invalidParams("Argument 'folder' must not be empty.");
                    folder = juce::File::getCurrentWorkingDirectory().getChildFile(folderArg->trim());
                    if (!folder.isDirectory())
                        return toolError("Folder does not exist: " + folder.getFullPathName());
                } else {
                    const auto chosen = ctx.desk.chosenSongsFolder();
                    folder = chosen != juce::File{} ? chosen : ctx.desk.usualSongsFolder();
                }

                const juce::File defaultTemplate = ctx.desk.defaultTemplate();
                const juce::File openFile = ctx.desk.file();
                std::vector<juce::File> ribFiles;
                if (folder != juce::File{} && folder.isDirectory()) {
                    const auto found = folder.findChildFiles(juce::File::findFiles, includeSubfolders.value_or(false));
                    for (const auto& candidate : found) {
                        if (isNamedLike(songFile, candidate.getFileName().toStdString()))
                            ribFiles.push_back(candidate);
                    }
                    std::ranges::sort(ribFiles, [](const juce::File& a, const juce::File& b) {
                        return a.getFullPathName().compareIgnoreCase(b.getFullPathName()) < 0;
                    });
                }

                juce::Array<juce::var> entries;
                for (const auto& file : ribFiles) {
                    auto item = makeObject();
                    item->setProperty("name", file.getFileNameWithoutExtension());
                    item->setProperty("fileName", file.getFileName());
                    item->setProperty("path", file.getFullPathName());
                    item->setProperty("bytes", file.getSize());
                    item->setProperty("isBuiltInTemplate",
                                      file.getFileName().equalsIgnoreCase(toText(defaultTemplateFileName)));
                    item->setProperty("isDefaultTemplate", phase5_detail::sameDiskFile(file, defaultTemplate));
                    item->setProperty("isOpen", phase5_detail::sameDiskFile(file, openFile));
                    entries.add(toVar(item));
                }

                auto payload = makeObject();
                payload->setProperty("folder", folder.getFullPathName());
                payload->setProperty("usualSongsFolder", ctx.desk.usualSongsFolder().getFullPathName());
                payload->setProperty("chosenSongsFolder", ctx.desk.chosenSongsFolder().getFullPathName());
                payload->setProperty("defaultTemplate", defaultTemplate.getFullPathName());
                payload->setProperty("defaultTemplateExists", defaultTemplate.existsAsFile());
                payload->setProperty("entries", entries);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("path", makeStringProperty("Path to an existing .rib starter or song file."));
        props->setProperty("force", makeBooleanProperty("Discard unsaved changes when true (defaults to false)."));
        props->setProperty("name", makeStringProperty("Optional song name for the new detached song."));

        registry.registerTool({
            .name = "new_song_from_file",
            .domain = "templates",
            .description =
                "Creates a fresh detached song from an existing .rib file without binding to its path, preserving SongDesk dirty and active-save safety.",
            .inputSchema = makeObjectSchema(props, {"path"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto rawPath = getStrictString(args, "path", true, error);
                if (!rawPath)
                    return invalidParams(error);
                const auto sourceFile = phase5_detail::validateFilePathWithExtension(*rawPath, ".rib", error);
                if (!sourceFile)
                    return invalidParams(error);
                const auto force = getStrictBool(args, "force", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto name = getStrictString(args, "name", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (name && name->length() > longestSongName)
                    return invalidParams("Argument 'name' must be at most " + juce::String(longestSongName) +
                                         " characters.");

                if (ctx.desk.hasUnsavedChanges() && !force.value_or(false))
                    return toolError(
                        "Current song has unsaved changes. Call save_song first or pass force: true to discard them.");

                if (!sourceFile->existsAsFile())
                    return toolError("Template file does not exist: " + sourceFile->getFullPathName());
                if (sourceFile->getSize() > static_cast<juce::int64>(largestFile))
                    return toolError("Template file exceeds maximum allowed size: " + sourceFile->getFullPathName());

                const std::string text = sourceFile->loadFileAsString().toStdString();
                auto opened = songFromText(text, soundRulesOf(controlTable()));
                if (!opened)
                    return toolError("Could not parse template file: " +
                                     juce::String::fromUTF8(opened.error().message.c_str()));

                Song detached = detachedFromTemplate(std::move(opened.value().song));
                if (name)
                    detached.name = name->toStdString();

                // Open with empty file path so SongDesk detaches completely from the source template.
                const Status status = ctx.desk.openSongDirect(std::move(detached));
                if (!status)
                    return toolError(juce::String::fromUTF8(status.error().message.c_str()));

                auto payload = makeObject();
                payload->setProperty("sourcePath", sourceFile->getFullPathName());
                payload->setProperty("detached", true);
                payload->setProperty("file", ctx.desk.file().getFullPathName());
                payload->setProperty("name", juce::String::fromUTF8(ctx.editor.song().name.c_str()));
                payload->setProperty("tempo", ctx.editor.song().tempo.value());
                payload->setProperty("shuffle", ctx.editor.song().shuffle.value());
                payload->setProperty("patternCount", static_cast<int>(ctx.editor.song().patterns.size()));
                payload->setProperty("instrumentCount", static_cast<int>(ctx.editor.song().instruments.size()));
                payload->setProperty("hasUnsavedChanges", ctx.desk.hasUnsavedChanges());
                return toolOk(payload);
            },
        });
    }

    registry.registerTool({
        .name = "get_default_template",
        .domain = "templates",
        .description = "Returns the configured default starter template path and whether the file exists.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            const juce::File active = ctx.desk.defaultTemplate();
            const juce::File saved = savedDefaultTemplate(ctx.settings);
            auto payload = makeObject();
            payload->setProperty("path", active.getFullPathName());
            payload->setProperty("savedPath", saved.getFullPathName());
            payload->setProperty("exists", active.existsAsFile());
            payload->setProperty("isBuiltIn", active.getFileName().equalsIgnoreCase(toText(defaultTemplateFileName)));
            return toolOk(payload);
        },
    });

    {
        auto props = makeObject();
        props->setProperty("path", makeStringProperty("Path to an existing valid .rib file to use as default template."));

        registry.registerTool({
            .name = "set_default_template",
            .domain = "templates",
            .description = "Validates an existing .rib song file and sets it as the persisted default starter template.",
            .inputSchema = makeObjectSchema(props, {"path"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto rawPath = getStrictString(args, "path", true, error);
                if (!rawPath)
                    return invalidParams(error);
                const auto candidate = phase5_detail::validateFilePathWithExtension(*rawPath, ".rib", error);
                if (!candidate)
                    return invalidParams(error);

                if (!candidate->existsAsFile())
                    return toolError("Template file does not exist: " + candidate->getFullPathName());
                if (candidate->getSize() > static_cast<juce::int64>(largestFile))
                    return toolError("Template file exceeds maximum allowed size: " + candidate->getFullPathName());

                const std::string text = candidate->loadFileAsString().toStdString();
                if (const auto parsed = songFromText(text, soundRulesOf(controlTable())); !parsed)
                    return toolError("File is not a valid RibBit song: " +
                                     juce::String::fromUTF8(parsed.error().message.c_str()));

                ctx.desk.setDefaultTemplate(*candidate);

                const juce::File active = ctx.desk.defaultTemplate();
                auto payload = makeObject();
                payload->setProperty("path", active.getFullPathName());
                payload->setProperty("exists", active.existsAsFile());
                payload->setProperty("isBuiltIn", active.getFileName().equalsIgnoreCase(toText(defaultTemplateFileName)));
                return toolOk(payload);
            },
        });
    }

    registry.registerTool({
        .name = "get_view_state",
        .domain = "view",
        .description =
            "Returns the live UI view/panel state, pattern side, active track/step, shown column/bank, and Follow/Write states.",
        .inputSchema = makeObjectSchema(),
        .handler = [](ToolContext& ctx, const juce::var&) -> ToolCallResult {
            return toolOk(phase5_detail::buildViewStatePayload(ctx));
        },
    });

    {
        auto props = makeObject();
        props->setProperty("view", makeStringProperty("Target view or panel.",
                                                      {"piano", "instruments", "fx_shelf", "automation", "rack",
                                                       "mixer", "song"}));

        registry.registerTool({
            .name = "set_view",
            .domain = "view",
            .description =
                "Switches the active RibBit view or panel (piano, instruments, fx_shelf, automation, rack, mixer, song).",
            .inputSchema = makeObjectSchema(props, {"view"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto viewStr = getStrictString(args, "view", true, error);
                if (!viewStr)
                    return invalidParams(error);
                const auto panel = phase5_detail::parseViewPanel(*viewStr);
                if (!panel)
                    return invalidParams(
                        "Argument 'view' must be one of: piano, instruments, fx_shelf, automation, rack, mixer, song.");

                if (ctx.viewControl != nullptr) {
                    if (!ctx.viewControl->showView(*panel))
                        return toolError("Could not switch to view '" + *viewStr +
                                         "' right now (a modal question may be open or the view is unavailable).");
                    return toolOk(phase5_detail::buildViewStatePayload(ctx));
                }

                if (*panel == ViewPanel::automation) {
                    ctx.workspace.showSide(PatternSide::automation);
                    return toolOk(phase5_detail::buildViewStatePayload(ctx));
                }
                if (*panel == ViewPanel::piano) {
                    ctx.workspace.showSide(PatternSide::notes);
                    return toolOk(phase5_detail::buildViewStatePayload(ctx));
                }
                return toolError("Cannot switch to UI view '" + *viewStr + "' because no live PageView is attached.");
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("track", makeIntegerProperty("0-based active track index (0-15).", 0, trackCount - 1));
        props->setProperty("step", makeIntegerProperty("Optional 0-based step index (0-31).", 0, stepCount - 1));

        registry.registerTool({
            .name = "select_track",
            .domain = "view",
            .description = "Selects the active write track (0-15) and optional step (0-31) on the live grid.",
            .inputSchema = makeObjectSchema(props, {"track"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto track = getStrictInt(args, "track", true, error);
                if (!track)
                    return invalidParams(error);
                if (*track < 0 || *track >= trackCount)
                    return invalidParams("Argument 'track' must be between 0 and " + juce::String(trackCount - 1) +
                                         ".");
                const auto step = getStrictInt(args, "step", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (step && (*step < 0 || *step >= stepCount))
                    return invalidParams("Argument 'step' must be between 0 and " + juce::String(stepCount - 1) + ".");

                if (step)
                    ctx.workspace.select(SlotRect::single({*track, *step}));
                else
                    ctx.workspace.selectWriteTrack(*track);

                const SlotPosition cursor = ctx.workspace.cursor();
                auto payload = makeObject();
                payload->setProperty("track", cursor.track);
                payload->setProperty("number", cursor.track + 1);
                payload->setProperty("bank", rowOf(cursor.track));
                payload->setProperty("step", cursor.step);
                payload->setProperty("shownPlace", ctx.workspace.shownPlace());
                if (const auto row = ctx.workspace.selectedRow())
                    payload->setProperty("selectedRow", *row);
                else
                    payload->setProperty("selectedRow", juce::var());
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("place", makeIntegerProperty("0-based column index in the song order.", 0));
        props->setProperty("row", makeIntegerProperty("Optional 0-based pattern row/bank (0-3).", 0, rowCount - 1));
        props->setProperty("patternId", makeIntegerProperty("Optional shown pattern ID to locate and select.", 0));
        props->setProperty("wholeColumn",
                           makeBooleanProperty("Select the entire column (clears row selection) when true."));

        registry.registerTool({
            .name = "select_pattern",
            .domain = "view",
            .description = "Selects an active column/row in the arranger or jumps to a pattern by its shown patternId.",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto placeArg = getStrictInt(args, "place", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto rowArg = getStrictInt(args, "row", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto patternIdArg = getStrictInt(args, "patternId", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                const auto wholeColumn = getStrictBool(args, "wholeColumn", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                if (!placeArg && !rowArg && !patternIdArg && !wholeColumn)
                    return invalidParams("Provide at least one of 'place', 'row', 'patternId', or 'wholeColumn'.");
                if (wholeColumn.value_or(false) && rowArg)
                    return invalidParams("Cannot pass both 'wholeColumn: true' and 'row'.");

                const auto& song = ctx.editor.song();
                const int orderSize = static_cast<int>(song.order.size());
                if (placeArg && (*placeArg < 0 || *placeArg >= orderSize))
                    return invalidParams("Argument 'place' must be between 0 and " + juce::String(orderSize - 1) + ".");
                if (rowArg && (*rowArg < 0 || *rowArg >= rowCount))
                    return invalidParams("Argument 'row' must be between 0 and " + juce::String(rowCount - 1) + ".");
                if (patternIdArg && *patternIdArg < 0)
                    return invalidParams("Argument 'patternId' must be non-negative.");

                int targetPlace = placeArg.value_or(ctx.workspace.shownPlace());
                std::optional<int> targetRow = wholeColumn.value_or(false) ? std::nullopt
                                               : rowArg                    ? rowArg
                                                                           : ctx.workspace.selectedRow();

                if (patternIdArg) {
                    const PatternId wanted = patternWithNumber(*patternIdArg);
                    bool found = false;
                    for (int p = 0; p < orderSize && !found; ++p) {
                        if (placeArg && p != *placeArg)
                            continue;
                        for (int r = 0; r < rowCount; ++r) {
                            if (rowArg && r != *rowArg)
                                continue;
                            if (song.order[static_cast<std::size_t>(p)].at(r) == wanted) {
                                targetPlace = p;
                                targetRow = r;
                                found = true;
                                break;
                            }
                        }
                    }
                    if (!found)
                        return toolError("Pattern " + juce::String(*patternIdArg) +
                                         " is not placed in the song order.");
                }

                ctx.workspace.selectInOrder(targetPlace, targetRow);

                const Column& col = ctx.workspace.shownColumn();
                juce::Array<juce::var> rowPatterns;
                for (int r = 0; r < rowCount; ++r)
                    rowPatterns.add(col.at(r) ? juce::var(shownNumber(*col.at(r))) : juce::var());

                auto payload = makeObject();
                payload->setProperty("shownPlace", ctx.workspace.shownPlace());
                if (const auto row = ctx.workspace.selectedRow()) {
                    payload->setProperty("selectedRow", *row);
                    payload->setProperty("bank", *row);
                    if (const auto id = col.at(*row))
                        payload->setProperty("patternId", shownNumber(*id));
                    else
                        payload->setProperty("patternId", juce::var());
                } else {
                    payload->setProperty("selectedRow", juce::var());
                    payload->setProperty("bank", juce::var());
                    payload->setProperty("patternId", juce::var());
                }
                payload->setProperty("rowPatterns", rowPatterns);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("bank", makeIntegerProperty("0-based track/pattern bank index (0-3: tracks 1-4, 5-8, 9-12, 13-16).",
                                                       0, rowCount - 1));
        props->setProperty("trackInBank",
                           makeIntegerProperty("Optional 0-based track offset within the bank (0-3).", 0,
                                               tracksInPattern - 1));

        registry.registerTool({
            .name = "select_bank",
            .domain = "view",
            .description = "Selects one of the four 4-track pattern banks (0-3) and moves the active track into it.",
            .inputSchema = makeObjectSchema(props, {"bank"}),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto bank = getStrictInt(args, "bank", true, error);
                if (!bank)
                    return invalidParams(error);
                if (*bank < 0 || *bank >= rowCount)
                    return invalidParams("Argument 'bank' must be between 0 and " + juce::String(rowCount - 1) + ".");
                const auto offset = getStrictInt(args, "trackInBank", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);
                if (offset && (*offset < 0 || *offset >= tracksInPattern))
                    return invalidParams("Argument 'trackInBank' must be between 0 and " +
                                         juce::String(tracksInPattern - 1) + ".");

                const int trackOffset = offset.value_or(ctx.workspace.cursor().track % tracksInPattern);
                const int targetTrack = *bank * tracksInPattern + trackOffset;
                ctx.workspace.selectInOrder(ctx.workspace.shownPlace(), *bank);
                ctx.workspace.selectWriteTrack(targetTrack);

                static constexpr std::array<const char*, rowCount> bankLabels{"1-4", "5-8", "9-12", "13-16"};
                auto payload = makeObject();
                payload->setProperty("bank", *bank);
                payload->setProperty("row", *bank);
                payload->setProperty("label", bankLabels[static_cast<std::size_t>(*bank)]);
                payload->setProperty("firstTrack", *bank * tracksInPattern);
                payload->setProperty("lastTrack", (*bank + 1) * tracksInPattern - 1);
                payload->setProperty("activeTrack", ctx.workspace.cursor().track);
                payload->setProperty("shownPlace", ctx.workspace.shownPlace());
                payload->setProperty("selectedRow", *bank);
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("enabled",
                           makeBooleanProperty("Set Follow explicitly when provided, or toggle when omitted."));

        registry.registerTool({
            .name = "set_follow",
            .domain = "view",
            .description = "Turns Follow on or off (or toggles it when 'enabled' is omitted).",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto enabled = getStrictBool(args, "enabled", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                ctx.workspace.setRecordOn(enabled.value_or(!ctx.workspace.isRecordOn()));

                auto payload = makeObject();
                payload->setProperty("follow", ctx.workspace.isRecordOn());
                payload->setProperty("record", ctx.workspace.isRecordOn());
                payload->setProperty("write", ctx.workspace.isWriting());
                payload->setProperty("armed", ctx.workspace.isArmed());
                payload->setProperty("side", ctx.workspace.side() == PatternSide::automation ? "automation" : "notes");
                return toolOk(payload);
            },
        });
    }

    {
        auto props = makeObject();
        props->setProperty("enabled",
                           makeBooleanProperty("Set Write explicitly when provided, or toggle when omitted."));

        registry.registerTool({
            .name = "set_write",
            .domain = "view",
            .description = "Turns Write on or off (or toggles it when 'enabled' is omitted).",
            .inputSchema = makeObjectSchema(props),
            .handler = [](ToolContext& ctx, const juce::var& arguments) -> ToolCallResult {
                const auto& args = phase5_detail::argSet(arguments);
                juce::String error;
                const auto enabled = getStrictBool(args, "enabled", false, error);
                if (error.isNotEmpty())
                    return invalidParams(error);

                ctx.workspace.setWriting(enabled.value_or(!ctx.workspace.isWriting()));

                auto payload = makeObject();
                payload->setProperty("write", ctx.workspace.isWriting());
                payload->setProperty("follow", ctx.workspace.isRecordOn());
                payload->setProperty("armed", ctx.workspace.isArmed());
                payload->setProperty("side", ctx.workspace.side() == PatternSide::automation ? "automation" : "notes");
                return toolOk(payload);
            },
        });
    }
}

} // namespace iconsequence::mcp
