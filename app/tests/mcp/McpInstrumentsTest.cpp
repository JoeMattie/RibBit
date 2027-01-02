// Focused tests for MCP Instruments domain: instrument CRUD/copy/rename/select/delete, 4-oscillator &
// instrument-level synth parameters, custom drawn waveforms, factory presets,
// isolated on-disk user presets, Undo/Redo, live UI notifications, and strict invalid-params validation.

#include "../Messages.h"
#include "../controls/Rig.h"
#include "../files/DiskWithOthers.h"
#include "app.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "files/SynthRules.h"
#include "mcp/McpDomains.h"
#include "mcp/McpServer.h"
#include "synth/SynthArea.h"
#include "synth/instruments/ControlTable.h"
#include "synth/instruments/Factory.h"

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <future>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::mcp;

namespace {

struct RawHttpReply {
    int statusCode = 0;
    juce::String body;
};

RawHttpReply sendHttpWhilePumping(int port, const std::string& rawRequest)
{
    auto future = std::async(std::launch::async, [port, rawRequest]() -> RawHttpReply {
        RawHttpReply reply;
        juce::StreamingSocket client;
        if (!client.connect("127.0.0.1", port, 3000))
            return reply;

        std::size_t sent = 0;
        while (sent < rawRequest.size()) {
            const int written = client.write(rawRequest.data() + sent, static_cast<int>(rawRequest.size() - sent));
            if (written <= 0)
                return reply;
            sent += static_cast<std::size_t>(written);
        }

        std::string raw;
        char chunk[4096];
        for (;;) {
            const int ready = client.waitUntilReady(true, 3000);
            if (ready <= 0)
                break;
            const int n = client.read(chunk, static_cast<int>(sizeof(chunk)), false);
            if (n <= 0)
                break;
            raw.append(chunk, static_cast<std::size_t>(n));
        }

        const auto headerEnd = raw.find("\r\n\r\n");
        if (headerEnd == std::string::npos)
            return reply;

        const juce::String headerBlock(raw.substr(0, headerEnd));
        const auto lines = juce::StringArray::fromLines(headerBlock);
        if (!lines.isEmpty()) {
            const auto parts = juce::StringArray::fromTokens(lines[0], " ", "");
            if (parts.size() >= 2)
                reply.statusCode = parts[1].getIntValue();
        }
        reply.body = juce::String::fromUTF8(raw.data() + headerEnd + 4, static_cast<int>(raw.size() - (headerEnd + 4)));
        return reply;
    });

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (future.wait_for(std::chrono::milliseconds(5)) != std::future_status::ready) {
        test::deliverMessages();
        if (std::chrono::steady_clock::now() > deadline)
            FAIL("Timed out waiting for MCP HTTP response while pumping JUCE message thread");
    }
    test::deliverMessages();
    return future.get();
}

juce::var callToolJson(int port, int id, const juce::String& toolName, const juce::String& argsJson = "{}")
{
    const juce::String payload = R"({"jsonrpc":"2.0","id":)" + juce::String(id) +
                                 R"(,"method":"tools/call","params":{"name":")" + toolName + R"(","arguments":)" +
                                 argsJson + R"(}})";
    const auto utf8 = payload.toStdString();
    const std::string req = "POST /mcp HTTP/1.1\r\n"
                            "Host: 127.0.0.1:" +
                            std::to_string(port) +
                            "\r\n"
                            "Content-Type: application/json\r\n"
                            "Accept: application/json\r\n"
                            "Content-Length: " +
                            std::to_string(utf8.size()) + "\r\nConnection: close\r\n\r\n" + utf8;
    const auto reply = sendHttpWhilePumping(port, req);
    REQUIRE(reply.statusCode == 200);
    juce::var parsed;
    REQUIRE(juce::JSON::parse(reply.body, parsed).wasOk());
    return parsed;
}

juce::var expectOk(const juce::var& response)
{
    CAPTURE(juce::JSON::toString(response));
    REQUIRE(response["error"].isVoid());
    REQUIRE_FALSE(static_cast<bool>(response["result"]["isError"]));
    return response["result"]["structuredContent"];
}

void expectInvalidParams(const juce::var& response)
{
    CAPTURE(juce::JSON::toString(response));
    REQUIRE(response["error"].isObject());
    CHECK(static_cast<int>(response["error"]["code"]) == invalidParamsCode);
    CHECK_FALSE(response["error"]["message"].toString().startsWith("Unknown tool:"));
}

void expectToolError(const juce::var& response)
{
    CAPTURE(juce::JSON::toString(response));
    REQUIRE(response["error"].isVoid());
    CHECK(static_cast<bool>(response["result"]["isError"]));
}

struct ChangeCounter final : juce::ChangeListener {
    explicit ChangeCounter(juce::ChangeBroadcaster& source) : broadcaster(source)
    {
        broadcaster.addChangeListener(this);
    }
    ~ChangeCounter() override { broadcaster.removeChangeListener(this); }

    void changeListenerCallback(juce::ChangeBroadcaster*) override { ++count; }

    juce::ChangeBroadcaster& broadcaster;
    int count = 0;
};

// Isolated temporary folder harness backed by real OwnPresetsOnDisk for user preset persistence tests.
struct IsolatedPresetsRig {
    IsolatedPresetsRig() : root(makeTempRoot()), folders(makeFolders(root)), model(makeSettings(), makeSongFiles())
    {
        desk.start();
        REQUIRE(waitUntil([this] { return desk.canChangeSongs() && !desk.isLookingAtDisk() && !isOwnPresetsWorking(); }));
    }

    ~IsolatedPresetsRig()
    {
        model.mcp().stop();
        waitUntil([this] { return !isOwnPresetsWorking(); });
        test::deliverMessages();
        root.deleteRecursively();
    }

    bool isOwnPresetsWorking() const
    {
        if (const auto* onDisk = dynamic_cast<const OwnPresetsOnDisk*>(&app.ownPresets))
            return onDisk->isWorking();
        return false;
    }

    template <typename Pred>
    bool waitUntil(Pred pred, int timeoutMs = 10'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(timeoutMs);
        while (!pred() && juce::Time::getMillisecondCounter() < end) {
            test::deliverMessages();
            juce::Thread::sleep(2);
        }
        test::deliverMessages();
        return pred();
    }

    static juce::File makeTempRoot()
    {
        const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("ribbit-mcp-inst-" + juce::Uuid().toString());
        REQUIRE(dir.createDirectory().wasOk());
        return dir;
    }

    static AppFolders makeFolders(const juce::File& base)
    {
        AppFolders f;
        f.home = base.getChildFile("Home");
        f.songs = f.home.getChildFile("Songs");
        f.exports = f.home.getChildFile("Exports");
        f.sounds = f.home.getChildFile("Sounds");
        f.effects = f.home.getChildFile("Effects");
        f.skins = f.home.getChildFile("Skins");
        f.saves = base.getChildFile("Saves");
        f.recovery = base.getChildFile("Recovery");
        for (const auto& dir : {f.home, f.songs, f.exports, f.sounds, f.effects, f.skins, f.saves, f.recovery})
            REQUIRE(dir.createDirectory().wasOk());
        return f;
    }

    static std::unique_ptr<juce::PropertySet> makeSettings() { return std::make_unique<juce::PropertySet>(); }

    struct NoFileWindows final : FileWindows {
        void chooseWhereToSave(const juce::String&, const juce::File&,
                               std::function<void(std::optional<FileToWrite>)> then) override
        {
            then(std::nullopt);
        }
        void chooseFolder(const juce::String&, const juce::File&,
                          std::function<void(std::optional<juce::File>)> then) override
        {
            then(std::nullopt);
        }
    };

    SongFiles makeSongFiles()
    {
        const auto makeKeeper = [this](WhichSong openAs) {
            return makeSongKeeper(
                pathTo(folders.recovery), soundRulesOf(controlTable()),
                [](auto work) { juce::MessageManager::callAsync(std::move(work)); }, pathTo(folders.home),
                userFolders(folders), keeperDisk, openAs);
        };
        return {.folders = folders,
                .disk = spareDisk,
                .keeper = makeKeeper(WhichSong::a),
                .makeKeeperForB = [makeKeeper] { return makeKeeper(WhichSong::b); },
                .sound = std::make_unique<SoundExport>(folders.saves, exportDisk),
                .windows = std::make_unique<NoFileWindows>(),
                .showInFolder = [](const juce::File&) {},
                .moveToRecycleBin = [](const juce::File&) { return false; }};
    }

    struct LastMessages {
        ~LastMessages() { test::deliverMessages(); }
    };

    LastMessages lastMessages;
    const juce::File root;
    const AppFolders folders;
    test::DiskWithOthers exportDisk;
    test::DiskWithOthers& spareDisk = test::DiskWithOthers::make();
    test::DiskWithOthers keeperDisk;
    test::Rig::NoPanels panels;
    AppModel model;
    AppContext app = model.contextWith(panels);
    SongDesk& desk = model.songDesk();
};

} // namespace

TEST_CASE("MCP Instruments domain registers all expected tools in ToolRegistry")
{
    ToolRegistry registry;
    registerAllDomains(registry);

    const std::vector<juce::String> expectedTools{
        "get_instrument",        "select_instrument",  "create_instrument",   "rename_instrument",
        "copy_instrument",       "delete_instrument",  "set_instrument_params", "set_oscillator_params",
        "list_synth_controls",   "get_drawn_wave",     "set_drawn_wave",      "list_presets",
        "load_preset",           "save_user_preset",
    };

    for (const auto& name : expectedTools) {
        CAPTURE(name);
        CHECK(registry.hasTool(name));
        const auto* def = registry.findTool(name);
        REQUIRE(def != nullptr);
        CHECK(def->domain == "instruments");
        CHECK(def->description.isNotEmpty());
        CHECK(def->inputSchema.isObject());
    }
}

TEST_CASE("MCP Instruments CRUD, selection, rename, copy, delete, Track Lock rules, Undo/Redo, and UI updates")
{
    test::Rig rig;
    SynthArea synthStrip{rig.app};
    ChangeCounter songNotifs(rig.app.songChanges);
    test::Ear workspaceEar(rig.app.workspace);
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const int initialCount = static_cast<int>(rig.app.editor.song().instruments.size());
    REQUIRE(initialCount >= 1);

    const auto findSoundButton = [&]() -> SoundNameButton* {
        for (auto* child : synthStrip.getChildren())
            if (auto* btn = dynamic_cast<SoundNameButton*>(child))
                return btn;
        return nullptr;
    };

    const auto created = expectOk(callToolJson(port, 1, "create_instrument", R"({"name":"Acid Bass","isDrum":false})"));
    const int newSlot = static_cast<int>(created["number"]);
    CHECK(newSlot == initialCount + 1);
    CHECK(created["name"] == "Acid Bass");
    CHECK_FALSE(static_cast<bool>(created["isDrum"]));
    CHECK(static_cast<int>(created["selectedInstrument"]) == newSlot);
    CHECK(rig.app.workspace.instrument().value() == newSlot);
    CHECK(songNotifs.count > 0);
    CHECK(workspaceEar.modeChanges > 0);
    test::deliverMessages();
    REQUIRE(findSoundButton() != nullptr);
    CHECK(findSoundButton()->getButtonText() == "Acid Bass");

    const auto renamed =
        expectOk(callToolJson(port, 2, "rename_instrument",
                              R"({"instrument":)" + juce::String(newSlot) + R"(,"name":"Sub Acid"})"));
    CHECK(renamed["name"] == "Sub Acid");
    CHECK(rig.app.editor.song().findInstrument(InstrumentNumber{newSlot})->name == "Sub Acid");
    test::deliverMessages();
    CHECK(findSoundButton()->getButtonText() == "Sub Acid");

    expectOk(callToolJson(port, 3, "undo"));
    CHECK(rig.app.editor.song().findInstrument(InstrumentNumber{newSlot})->name == "Acid Bass");
    expectOk(callToolJson(port, 4, "redo"));
    CHECK(rig.app.editor.song().findInstrument(InstrumentNumber{newSlot})->name == "Sub Acid");

    // 3. Select instrument 1
    const auto selected = expectOk(callToolJson(port, 5, "select_instrument", R"({"instrument":1})"));
    CHECK(static_cast<int>(selected["selectedInstrument"]) == 1);
    CHECK(rig.app.workspace.instrument().value() == 1);

    // 4. Customize instrument 2 and copy it to a new slot 3, then copy onto slot 1 preserving slot 1's colour
    expectOk(callToolJson(port, 6, "set_instrument_params",
                          R"({"instrument":1,"colour":{"red":200,"green":100,"blue":50}})"));
    expectOk(callToolJson(port, 7, "set_oscillator_params",
                          R"({"instrument":)" + juce::String(newSlot) +
                              R"(,"oscillator":1,"params":{"waveform":"saw","cutoff":1400,"tune":-12}})"));

    const auto copiedNew = expectOk(callToolJson(
        port, 8, "copy_instrument", R"({"source":)" + juce::String(newSlot) + R"(,"name":"Sub Acid Copy"})"));
    const int copySlot = static_cast<int>(copiedNew["target"]);
    CHECK(copySlot == newSlot + 1);
    CHECK(copiedNew["name"] == "Sub Acid Copy");
    const auto* srcInst = rig.app.editor.song().findInstrument(InstrumentNumber{newSlot});
    const auto* dstInst = rig.app.editor.song().findInstrument(InstrumentNumber{copySlot});
    REQUIRE(srcInst != nullptr);
    REQUIRE(dstInst != nullptr);
    CHECK(srcInst->sound != dstInst->sound);

    const auto copiedOver = expectOk(
        callToolJson(port, 9, "copy_instrument", R"({"source":)" + juce::String(newSlot) + R"(,"target":1})"));
    CHECK(static_cast<int>(copiedOver["target"]) == 1);
    const auto* slot1 = rig.app.editor.song().findInstrument(InstrumentNumber{1});
    REQUIRE(slot1 != nullptr);
    REQUIRE(slot1->colour.has_value());
    CHECK(slot1->colour->red == 200);
    CHECK(slot1->colour->green == 100);
    CHECK(slot1->colour->blue == 50);

    // 5. Delete non-last instrument must be refused; delete last succeeds and updates selection if needed
    expectToolError(callToolJson(port, 10, "delete_instrument", R"({"instrument":1})"));

    expectOk(callToolJson(port, 11, "select_instrument", R"({"instrument":)" + juce::String(copySlot) + "}"));
    const auto deleted = expectOk(callToolJson(port, 12, "delete_instrument", R"({"instrument":)" + juce::String(copySlot) + "}"));
    CHECK(static_cast<int>(deleted["deleted"]) == copySlot);
    CHECK(static_cast<int>(deleted["instrumentCount"]) == copySlot - 1);
    CHECK(rig.app.workspace.instrument().value() == copySlot - 1);

    // Undo restores the deleted instrument
    expectOk(callToolJson(port, 13, "undo"));
    CHECK(static_cast<int>(rig.app.editor.song().instruments.size()) == copySlot);

    // 6. Delete down to 1 instrument, then deleting slot 1 is refused
    while (static_cast<int>(rig.app.editor.song().instruments.size()) > 1) {
        const int last = static_cast<int>(rig.app.editor.song().instruments.size());
        expectOk(callToolJson(port, 20 + last, "delete_instrument", R"({"instrument":)" + juce::String(last) + "}"));
    }
    expectToolError(callToolJson(port, 50, "delete_instrument", R"({"instrument":1})"));

    // 7. Track Lock rules: cannot create past track lock or delete below 16 instruments
    REQUIRE(rig.app.workspace.change(switchTrackLockOn(Instrument{})));
    expectToolError(callToolJson(port, 90, "create_instrument", R"({"name":"Too Many"})"));
    expectToolError(callToolJson(port, 91, "delete_instrument", R"({"instrument":16})"));

    server.stop();
}

TEST_CASE("MCP reads and sets all 4-oscillator synth parameters, glide, drum flag, arpeggiator, and Undo/Redo")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // 1. Discover controls from ControlTable
    const auto controls = expectOk(callToolJson(port, 1, "list_synth_controls"));
    REQUIRE(controls["controls"].isArray());
    CHECK(controls["controls"].size() >= 30);

    // 2. Instrument-level params: isDrum, glide_time, sound_volume, arpeggio, colour in a single Undo step
    const auto instSet = expectOk(callToolJson(
        port, 2, "set_instrument_params",
        R"({"instrument":1,"isDrum":true,"glide_time":3.5,"sound_volume":1.4,"arpeggio":"on","arpeggio_2":4,"arpeggio_3":7,"arpeggio_4":"off","arpeggio_5":12,"arpeggio_speed":"2_per_step","colour":{"red":10,"green":20,"blue":30}})"));
    CHECK(static_cast<bool>(instSet["isDrum"]));
    CHECK(static_cast<double>(instSet["wholeSound"]["glide_time"]) == doctest::Approx(3.5));
    CHECK(static_cast<double>(instSet["wholeSound"]["sound_volume"]) == doctest::Approx(1.4));
    CHECK(instSet["wholeSound"]["arpeggio"] == "on");
    CHECK(static_cast<int>(instSet["wholeSound"]["arpeggio_2"]) == 4);
    CHECK(static_cast<int>(instSet["wholeSound"]["arpeggio_3"]) == 7);
    CHECK(instSet["wholeSound"]["arpeggio_4"] == "off");
    CHECK(static_cast<int>(instSet["wholeSound"]["arpeggio_5"]) == 12);
    CHECK(instSet["wholeSound"]["arpeggio_speed"] == "2_per_step");

    // Undo reverts the entire atomic instrument-level edit
    expectOk(callToolJson(port, 3, "undo"));
    const auto afterUndoInst = expectOk(callToolJson(port, 4, "get_instrument", R"({"instrument":1})"));
    CHECK_FALSE(static_cast<bool>(afterUndoInst["isDrum"]));
    CHECK(static_cast<double>(afterUndoInst["wholeSound"]["glide_time"]) == doctest::Approx(1.0));
    expectOk(callToolJson(port, 5, "redo"));

    // 3. Set every per-oscillator parameter group on Oscillator 1
    const auto osc1Set = expectOk(callToolJson(
        port, 6, "set_oscillator_params",
        R"({"instrument":1,"oscillator":1,"params":{
            "waveform":"saw",
            "width":25,
            "wave_start":15,
            "tune":-12,
            "fine_tune":18,
            "sub_level":45,
            "sub_octave":2,
            "filter_type":"band",
            "cutoff":2400,
            "resonance":55,
            "sweep_to_pitch":12,
            "sweep_to_cutoff":-2.5,
            "sweep_time":350,
            "attack":15,
            "decay":420,
            "sustain":65,
            "release":180,
            "length_sync":"off",
            "length_ms":500,
            "length_steps":"4_steps",
            "lfo_shape":"square",
            "lfo_sync":"on",
            "lfo_hz":6.5,
            "lfo_steps":"2_steps",
            "lfo_target":"cutoff",
            "lfo_amount":-35,
            "volume":1.25,
            "pan":-40
        }})"));
    CHECK(static_cast<bool>(osc1Set["enabled"]));
    CHECK(osc1Set["controls"]["waveform"] == "saw");
    CHECK(static_cast<int>(osc1Set["controls"]["tune"]) == -12);
    CHECK(static_cast<int>(osc1Set["controls"]["fine_tune"]) == 18);
    CHECK(static_cast<double>(osc1Set["controls"]["sub_level"]) == doctest::Approx(45.0));
    CHECK(static_cast<int>(osc1Set["controls"]["sub_octave"]) == 2);
    CHECK(osc1Set["controls"]["filter_type"] == "band");
    CHECK(static_cast<double>(osc1Set["controls"]["cutoff"]) == doctest::Approx(2400.0));
    CHECK(static_cast<double>(osc1Set["controls"]["resonance"]) == doctest::Approx(55.0));
    CHECK(static_cast<double>(osc1Set["controls"]["sweep_to_pitch"]) == doctest::Approx(12.0));
    CHECK(static_cast<double>(osc1Set["controls"]["sweep_to_cutoff"]) == doctest::Approx(-2.5));
    CHECK(static_cast<double>(osc1Set["controls"]["sweep_time"]) == doctest::Approx(350.0));
    CHECK(static_cast<double>(osc1Set["controls"]["attack"]) == doctest::Approx(15.0));
    CHECK(static_cast<double>(osc1Set["controls"]["decay"]) == doctest::Approx(420.0));
    CHECK(static_cast<double>(osc1Set["controls"]["sustain"]) == doctest::Approx(65.0));
    CHECK(static_cast<double>(osc1Set["controls"]["release"]) == doctest::Approx(180.0));
    CHECK(static_cast<double>(osc1Set["controls"]["length_ms"]) == doctest::Approx(500.0));
    CHECK(osc1Set["controls"]["length_steps"] == "4_steps");
    CHECK(osc1Set["controls"]["lfo_shape"] == "square");
    CHECK(osc1Set["controls"]["lfo_sync"] == "on");
    CHECK(static_cast<double>(osc1Set["controls"]["lfo_hz"]) == doctest::Approx(6.5));
    CHECK(osc1Set["controls"]["lfo_steps"] == "2_steps");
    CHECK(osc1Set["controls"]["lfo_target"] == "cutoff");
    CHECK(static_cast<double>(osc1Set["controls"]["lfo_amount"]) == doctest::Approx(-35.0));
    CHECK(static_cast<double>(osc1Set["controls"]["volume"]) == doctest::Approx(1.25));
    CHECK(static_cast<double>(osc1Set["controls"]["pan"]) == doctest::Approx(-40.0));

    // Verify setting length_ms back to "off" works
    const auto lenOff = expectOk(callToolJson(
        port, 7, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"length_ms":"off"}})"));
    CHECK(lenOff["controls"]["length_ms"] == "off");

    // 4. Enable oscillators 2, 3, and 4 with distinct parameters
    expectOk(callToolJson(
        port, 8, "set_oscillator_params",
        R"({"instrument":1,"oscillator":2,"enabled":true,"params":{"waveform":"triangle","tune":7,"pan":40}})"));
    expectOk(callToolJson(
        port, 9, "set_oscillator_params",
        R"({"instrument":1,"oscillator":3,"enabled":true,"params":{"waveform":"pulse","tune":12,"width":12.5}})"));
    expectOk(callToolJson(
        port, 10, "set_oscillator_params",
        R"({"instrument":1,"oscillator":4,"enabled":true,"params":{"waveform":"sine","tune":-24,"volume":0.8}})"));

    const auto fullInst = expectOk(callToolJson(port, 11, "get_instrument", R"({"instrument":1})"));
    REQUIRE(fullInst["oscillators"].size() == 4);
    for (int i = 0; i < 4; ++i)
        CHECK(static_cast<bool>(fullInst["oscillators"][i]["enabled"]));
    CHECK(fullInst["oscillators"][1]["controls"]["waveform"] == "triangle");
    CHECK(static_cast<int>(fullInst["oscillators"][1]["controls"]["tune"]) == 7);
    CHECK(fullInst["oscillators"][2]["controls"]["waveform"] == "pulse");
    CHECK(fullInst["oscillators"][3]["controls"]["waveform"] == "sine");

    // Confirm InstrumentSound builds all 4 active oscillators cleanly
    const InstrumentSound sound(*rig.app.editor.song().findInstrument(InstrumentNumber{1}));
    for (std::size_t osc = 0; osc < mostOscillators; ++osc)
        CHECK(sound.oscillator(osc) != nullptr);

    // 5. Disable oscillator 2 and verify settings are preserved when re-enabled
    const auto osc2Off = expectOk(
        callToolJson(port, 12, "set_oscillator_params", R"({"instrument":1,"oscillator":2,"enabled":false})"));
    CHECK_FALSE(static_cast<bool>(osc2Off["enabled"]));
    CHECK(static_cast<bool>(osc2Off["initialized"]));
    CHECK(osc2Off["controls"]["waveform"] == "triangle");

    const auto osc2On = expectOk(
        callToolJson(port, 13, "set_oscillator_params", R"({"instrument":1,"oscillator":2,"enabled":true})"));
    CHECK(static_cast<bool>(osc2On["enabled"]));
    CHECK(osc2On["controls"]["waveform"] == "triangle");
    CHECK(static_cast<int>(osc2On["controls"]["tune"]) == 7);

    // Undo disables oscillator 2 again
    expectOk(callToolJson(port, 14, "undo"));
    const auto afterUndoOsc = expectOk(callToolJson(port, 15, "get_instrument", R"({"instrument":1})"));
    CHECK_FALSE(static_cast<bool>(afterUndoOsc["oscillators"][1]["enabled"]));

    server.stop();
}

TEST_CASE("MCP reads and writes custom drawn waveforms with Undo/Redo and InstrumentSound verification")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Initially no drawn wave
    const auto emptyWave = expectOk(callToolJson(port, 1, "get_drawn_wave", R"({"instrument":1,"oscillator":1})"));
    CHECK_FALSE(static_cast<bool>(emptyWave["hasDrawnWave"]));
    CHECK_FALSE(static_cast<bool>(emptyWave["isActive"]));

    // Write custom drawn wave to oscillator 1 and activate it
    const auto wrote = expectOk(callToolJson(
        port, 2, "set_drawn_wave",
        R"({"instrument":1,"oscillator":1,"name":"Shark Fin","points":[-10000,-5000,0,5000,10000,2500,-2500,-8000],"select":true})"));
    CHECK(static_cast<bool>(wrote["hasDrawnWave"]));
    CHECK(static_cast<bool>(wrote["isActive"]));
    CHECK(wrote["name"] == "Shark Fin");
    CHECK(static_cast<int>(wrote["pointCount"]) == 8);

    // Read back via get_drawn_wave and get_instrument(includeDrawnWavePoints: true)
    const auto readBack = expectOk(callToolJson(port, 3, "get_drawn_wave", R"({"instrument":1,"oscillator":1})"));
    CHECK(static_cast<bool>(readBack["hasDrawnWave"]));
    CHECK(static_cast<bool>(readBack["isActive"]));
    CHECK(readBack["name"] == "Shark Fin");
    REQUIRE(readBack["points"].size() == 8);
    CHECK(static_cast<int>(readBack["points"][0]) == -10000);
    CHECK(static_cast<int>(readBack["points"][4]) == 10000);
    CHECK(static_cast<int>(readBack["points"][7]) == -8000);

    const auto instWithPoints =
        expectOk(callToolJson(port, 4, "get_instrument", R"({"instrument":1,"includeDrawnWavePoints":true})"));
    CHECK(instWithPoints["oscillators"][0]["controls"]["waveform"] == "drawn");
    CHECK(instWithPoints["oscillators"][0]["drawnWaveName"] == "Shark Fin");
    CHECK(instWithPoints["oscillators"][0]["drawnWavePoints"].size() == 8);

    // Verify synth engine builds the drawn WaveTable cleanly
    const InstrumentSound built(*rig.app.editor.song().findInstrument(InstrumentNumber{1}));
    CHECK(built.choice<Waveform>(Control::waveform) == Waveform::drawn);

    // Write drawn wave to oscillator 2 with enableOscillator: true and select: false (stores wave without changing waveform)
    const auto osc2Wave = expectOk(callToolJson(
        port, 5, "set_drawn_wave",
        R"({"instrument":1,"oscillator":2,"name":"Step Wave","points":[-10000,10000,-10000,10000],"select":false,"enableOscillator":true})"));
    CHECK(static_cast<bool>(osc2Wave["hasDrawnWave"]));

    // Undo removes oscillator 2's drawn wave; second Undo removes oscillator 1's drawn wave
    expectOk(callToolJson(port, 6, "undo"));
    expectOk(callToolJson(port, 7, "undo"));
    const auto undoneWave = expectOk(callToolJson(port, 8, "get_drawn_wave", R"({"instrument":1,"oscillator":1})"));
    CHECK_FALSE(static_cast<bool>(undoneWave["hasDrawnWave"]));
    CHECK_FALSE(static_cast<bool>(undoneWave["isActive"]));

    expectOk(callToolJson(port, 9, "redo"));
    const auto redoneWave = expectOk(callToolJson(port, 10, "get_drawn_wave", R"({"instrument":1,"oscillator":1})"));
    CHECK(static_cast<bool>(redoneWave["hasDrawnWave"]));
    CHECK(redoneWave["name"] == "Shark Fin");

    server.stop();
}

TEST_CASE("MCP browses and loads all 644 factory presets across the 8 folders with Undo/Redo")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto all = expectOk(callToolJson(port, 4, "list_presets", "{}"));
    CHECK(all["presets"].size() == 644);
    REQUIRE(all["folders"].isArray());
    for (const auto& folder : *all["folders"].getArray())
        CHECK(folder["name"] != "Defaults");

    const auto listed = expectOk(callToolJson(port, 1, "list_presets", R"({"source":"factory"})"));
    CHECK(static_cast<int>(listed["totalCount"]) == 644);
    CHECK(static_cast<int>(listed["factoryTotal"]) == 644);
    REQUIRE(listed["folders"].size() == 8);
    REQUIRE(listed["presets"].size() == 644);
    int position = 0;
    for (const auto& family : factoryFolders()) {
        for (const auto& preset : family.presets) {
            const auto& item = listed["presets"][position++];
            CHECK(item["name"] == juce::String{preset.sound.name});
            CHECK(item["folder"] == family.name);
        }
    }

    const std::array<std::pair<const char*, int>, 8> expectedFolders{{
        {"Kick", 64},
        {"Snare", 64},
        {"Hat", 64},
        {"Crash", 64},
        {"Bass", 160},
        {"Lead", 128},
        {"Pad", 36},
        {"Arp", 64},
    }};

    for (int i = 0; i < 8; ++i) {
        CHECK(listed["folders"][i]["name"] == expectedFolders[static_cast<std::size_t>(i)].first);
        CHECK(static_cast<int>(listed["folders"][i]["count"]) == expectedFolders[static_cast<std::size_t>(i)].second);
    }

    // Filter by folder (case-insensitive) and query
    const auto bassOnly = expectOk(callToolJson(port, 2, "list_presets", R"({"source":"factory","folder":"bass"})"));
    CHECK(static_cast<int>(bassOnly["totalCount"]) == 160);

    const auto queryFiltered =
        expectOk(callToolJson(port, 3, "list_presets", R"({"source":"factory","folder":"Kick","query":"Iron Heel"})"));
    REQUIRE(static_cast<int>(queryFiltered["totalCount"]) == 1);
    CHECK(queryFiltered["presets"][0]["name"] == "Iron Heel");

    int reqId = 10;
    for (const auto& preset : builtInPresets()) {
        const juce::String args = R"({"name":")" + juce::String{preset.sound.name} + R"(","instrument":1})";
        const auto loaded = expectOk(callToolJson(port, reqId++, "load_preset", args));
        CHECK(loaded["source"] == "factory");
        CHECK(loaded["folder"] != "Defaults");
        CHECK(loaded["name"] == juce::String{preset.sound.name});
    }

    // Load a preset from each factory folder over HTTP and verify live song mutation + Undo/Redo
    for (const auto& folder : factoryFolders()) {
        const auto& preset = folder.presets.front();
        const juce::String args = R"({"source":"factory","folder":")" + juce::String(folder.name) + R"(","name":")" +
                                  juce::String::fromUTF8(preset.sound.name.c_str()) + R"(","instrument":1})";
        const auto loaded = expectOk(callToolJson(port, reqId++, "load_preset", args));
        CHECK(loaded["source"] == "factory");
        CHECK(loaded["folder"] == folder.name);
        CHECK(loaded["name"] == juce::String::fromUTF8(preset.sound.name.c_str()));
        CHECK(static_cast<bool>(loaded["isDrum"]) == preset.sound.isDrum);

        const auto* current = rig.app.editor.song().findInstrument(InstrumentNumber{1});
        REQUIRE(current != nullptr);
        CHECK(current->name == preset.sound.name);
        CHECK(current->isDrum == preset.sound.isDrum);
    }

    // Undo restores the previous loaded preset (Pad -> Arp -> Pad)
    const auto arpName = rig.app.editor.song().findInstrument(InstrumentNumber{1})->name;
    expectOk(callToolJson(port, reqId++, "undo"));
    CHECK(rig.app.editor.song().findInstrument(InstrumentNumber{1})->name != arpName);
    expectOk(callToolJson(port, reqId++, "redo"));
    CHECK(rig.app.editor.song().findInstrument(InstrumentNumber{1})->name == arpName);

    // Load preset with create: true appends a new instrument
    const int beforeCount = static_cast<int>(rig.app.editor.song().instruments.size());
    const auto createdPreset = expectOk(callToolJson(
        port, reqId++, "load_preset", R"({"source":"factory","folder":"Crash","name":"Bronze Crash","create":true})"));
    CHECK(static_cast<int>(createdPreset["instrument"]) == beforeCount + 1);
    CHECK(static_cast<int>(rig.app.editor.song().instruments.size()) == beforeCount + 1);
    CHECK(rig.app.editor.song().instruments.back().name == "Bronze Crash");

    // Load every factory preset through the registry
    ToolRegistry registry;
    registerAllDomains(registry);
    ToolContext ctx{.editor = rig.app.editor,
                    .engine = rig.app.engine,
                    .heard = rig.app.heard,
                    .workspace = rig.app.workspace,
                    .toggles = rig.app.toggles,
                    .desk = rig.app.desk,
                    .ownPresets = rig.app.ownPresets,
                    .ownEffects = rig.app.ownEffects,
                    .settings = rig.app.settings,
                    .songChanges = rig.app.songChanges,
                    .heardChanges = rig.app.heardChanges};
    int loadedCount = 0;
    for (const auto& folder : factoryFolders()) {
        for (const auto& preset : folder.presets) {
            auto args = makeObject();
            args->setProperty("source", "factory");
            args->setProperty("folder", folder.name);
            args->setProperty("name", juce::String::fromUTF8(preset.sound.name.c_str()));
            args->setProperty("instrument", 1);
            const auto res = registry.callTool("load_preset", ctx, toVar(args));
            const auto* out = std::get_if<ToolOutput>(&res);
            REQUIRE(out != nullptr);
            REQUIRE_FALSE(out->isError);
            const auto* loaded = rig.app.editor.song().findInstrument(InstrumentNumber{1});
            REQUIRE(loaded != nullptr);
            auto expected = preset.sound;
            expected.colour = loaded->colour;
            CHECK(*loaded == expected);
            ++loadedCount;
        }
    }
    CHECK(loadedCount == 644);

    server.stop();
}

TEST_CASE("MCP lists, saves, overwrites, and loads user presets in an isolated temp folder with safe name guards")
{
    IsolatedPresetsRig rig;
    ChangeCounter ownPresetNotifs(rig.app.ownPresets.changes);
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // 1. Customize instrument 1 and save to default user folder ("Custom 1")
    expectOk(callToolJson(port, 1, "set_instrument_params", R"({"instrument":1,"glide_time":4.0,"isDrum":false})"));
    expectOk(callToolJson(
        port, 2, "set_oscillator_params",
        R"({"instrument":1,"oscillator":1,"params":{"waveform":"saw","cutoff":1800,"resonance":40}})"));
    expectOk(callToolJson(
        port, 3, "set_oscillator_params",
        R"({"instrument":1,"oscillator":2,"enabled":true,"params":{"waveform":"pulse","tune":7,"width":25}})"));

    const auto savedRoot = expectOk(callToolJson(port, 4, "save_user_preset", R"({"instrument":1,"name":"Warm Lead"})"));
    CHECK(static_cast<bool>(savedRoot["saved"]));
    CHECK(savedRoot["name"] == "Warm Lead");
    CHECK(savedRoot["folder"] == "Custom 1");
    CHECK_FALSE(static_cast<bool>(savedRoot["overwritten"]));
    CHECK(static_cast<bool>(savedRoot["persistedToDisk"]));
    CHECK(ownPresetNotifs.count > 0);

    // 2. Save into a custom subfolder (auto-created safely inside temp Sounds/)
    const auto savedSub = expectOk(
        callToolJson(port, 5, "save_user_preset", R"({"instrument":1,"name":"Deep Pluck","folder":"My Leads"})"));
    CHECK(static_cast<bool>(savedSub["saved"]));
    CHECK(savedSub["folder"] == "My Leads");

    REQUIRE(rig.waitUntil([&] { return !rig.isOwnPresetsWorking(); }));
    CHECK(rig.folders.sounds.getChildFile("Warm Lead.bit").existsAsFile());
    CHECK(rig.folders.sounds.getChildFile("My Leads").getChildFile("Deep Pluck.bit").existsAsFile());

    // 3. Duplicate save without overwrite is refused; with overwrite: true succeeds
    expectToolError(callToolJson(port, 6, "save_user_preset", R"({"instrument":1,"name":"Warm Lead"})"));

    expectOk(callToolJson(port, 7, "set_oscillator_params",
                          R"({"instrument":1,"oscillator":1,"params":{"cutoff":950}})"));
    const auto overwritten = expectOk(
        callToolJson(port, 8, "save_user_preset", R"({"instrument":1,"name":"Warm Lead","overwrite":true})"));
    CHECK(static_cast<bool>(overwritten["overwritten"]));
    REQUIRE(rig.waitUntil([&] { return !rig.isOwnPresetsWorking(); }));

    // 4. List user presets and folders
    const auto userList = expectOk(callToolJson(port, 9, "list_presets", R"({"source":"user"})"));
    CHECK(static_cast<int>(userList["totalCount"]) == 2);
    const auto subList =
        expectOk(callToolJson(port, 10, "list_presets", R"({"source":"user","folder":"My Leads"})"));
    REQUIRE(static_cast<int>(subList["totalCount"]) == 1);
    CHECK(subList["presets"][0]["name"] == "Deep Pluck");

    // 5. Mutate instrument 1 to a different sound, then load back both user presets
    expectOk(callToolJson(port, 11, "load_preset", R"({"source":"factory","folder":"Kick","name":"Iron Heel","instrument":1})"));
    CHECK(rig.app.editor.song().findInstrument(InstrumentNumber{1})->isDrum);

    const auto loadedWarm = expectOk(callToolJson(
        port, 12, "load_preset", R"({"source":"user","folder":"Custom 1","name":"Warm Lead","instrument":1})"));
    CHECK(loadedWarm["name"] == "Warm Lead");
    const auto warmState = expectOk(callToolJson(port, 13, "get_instrument", R"({"instrument":1})"));
    CHECK_FALSE(static_cast<bool>(warmState["isDrum"]));
    CHECK(static_cast<double>(warmState["wholeSound"]["glide_time"]) == doctest::Approx(4.0));
    CHECK(static_cast<double>(warmState["oscillators"][0]["controls"]["cutoff"]) == doctest::Approx(950.0));
    CHECK(static_cast<bool>(warmState["oscillators"][1]["enabled"]));
    CHECK(warmState["oscillators"][1]["controls"]["waveform"] == "pulse");

    const auto loadedSub = expectOk(callToolJson(
        port, 14, "load_preset", R"({"source":"user","folder":"My Leads","name":"Deep Pluck","instrument":1})"));
    CHECK(loadedSub["name"] == "Deep Pluck");
    const auto subState = expectOk(callToolJson(port, 15, "get_instrument", R"({"instrument":1})"));
    CHECK(static_cast<double>(subState["oscillators"][0]["controls"]["cutoff"]) == doctest::Approx(1800.0));

    // 6. Path traversal and invalid preset/folder names are strictly refused with -32602
    const std::vector<juce::String> badPresetNames{
        "", "   ", "../escape", "sub/name", "sub\\name", "..", ".hidden", "._mac", "CON", "NUL", "bad.",
        "line\nbreak", "ThisPresetNameIsWayLongerThanFortyCharactersLong",
    };
    int badId = 30;
    for (const auto& bad : badPresetNames) {
        CAPTURE(bad);
        auto args = makeObject();
        args->setProperty("instrument", 1);
        args->setProperty("name", bad);
        expectInvalidParams(callToolJson(port, badId++, "save_user_preset", juce::JSON::toString(toVar(args), true)));
    }

    const std::vector<juce::String> badFolderNames{
        "../outside", "a/b", "a\\b", "..", ".hidden", "CON", "Waves", "waves", "Defaults", "This song", "bad.",
        "ThisFolderNameIsWayLongerThanFortyCharactersLong",
    };
    for (const auto& bad : badFolderNames) {
        CAPTURE(bad);
        auto args = makeObject();
        args->setProperty("instrument", 1);
        args->setProperty("name", "Safe Name");
        args->setProperty("folder", bad);
        expectInvalidParams(callToolJson(port, badId++, "save_user_preset", juce::JSON::toString(toVar(args), true)));
    }

    // Confirm nothing leaked outside Sounds/
    CHECK_FALSE(rig.folders.home.getChildFile("escape.bit").existsAsFile());
    CHECK_FALSE(rig.folders.home.getChildFile("outside").exists());

    server.stop();
}

TEST_CASE("MCP Instruments tools strictly reject invalid types, unknown controls, and out-of-bounds values")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Out-of-bounds instruments
    expectInvalidParams(callToolJson(port, 1, "get_instrument", R"({"instrument":0})"));
    expectInvalidParams(callToolJson(port, 2, "get_instrument", R"({"instrument":99})"));
    expectInvalidParams(callToolJson(port, 3, "select_instrument", R"({"instrument":0})"));
    expectInvalidParams(callToolJson(port, 4, "select_instrument", R"({"instrument":50})"));
    expectInvalidParams(callToolJson(port, 5, "rename_instrument", R"({"instrument":1,"name":""})"));
    expectInvalidParams(callToolJson(
        port, 6, "rename_instrument",
        R"({"instrument":1,"name":"12345678901234567890123456789012345678901"})")); // 41 chars

    // Oscillator bounds and rules
    expectInvalidParams(callToolJson(port, 10, "set_oscillator_params", R"({"instrument":1,"oscillator":0,"enabled":true})"));
    expectInvalidParams(callToolJson(port, 11, "set_oscillator_params", R"({"instrument":1,"oscillator":5,"enabled":true})"));
    expectInvalidParams(callToolJson(port, 12, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"enabled":false})"));
    expectInvalidParams(callToolJson(port, 13, "set_oscillator_params", R"({"instrument":1,"oscillator":2,"params":{"waveform":"saw"}})"));
    expectInvalidParams(callToolJson(port, 14, "set_oscillator_params", R"({"instrument":1,"oscillator":1})"));

    // Control validation: unknown key, whole-sound control on oscillator, out-of-range, wrong types, bad choice
    expectInvalidParams(callToolJson(port, 20, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"no_such_param":1}})"));
    expectInvalidParams(callToolJson(port, 21, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"glide_time":2}})"));
    expectInvalidParams(callToolJson(port, 22, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"cutoff":5}})"));
    expectInvalidParams(callToolJson(port, 23, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"cutoff":99999}})"));
    expectInvalidParams(callToolJson(port, 24, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"tune":1.5}})"));
    expectInvalidParams(callToolJson(port, 25, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"tune":99}})"));
    expectInvalidParams(callToolJson(port, 26, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"waveform":"laser_beam"}})"));
    expectInvalidParams(callToolJson(port, 27, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"waveform":"drawn"}})"));
    expectInvalidParams(callToolJson(port, 28, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"volume":true}})"));
    expectInvalidParams(callToolJson(port, 29, "set_oscillator_params", R"({"instrument":1,"oscillator":1,"params":{"pan":-150}})"));

    // Instrument-level param validation
    expectInvalidParams(callToolJson(port, 30, "set_instrument_params", R"({"instrument":1})"));
    expectInvalidParams(callToolJson(port, 31, "set_instrument_params", R"({"instrument":1,"glide_time":0.1})"));
    expectInvalidParams(callToolJson(port, 32, "set_instrument_params", R"({"instrument":1,"glide_time":25})"));
    expectInvalidParams(callToolJson(port, 33, "set_instrument_params", R"({"instrument":1,"isDrum":"yes"})"));
    expectInvalidParams(callToolJson(port, 34, "set_instrument_params", R"({"instrument":1,"unknown_key":1})"));
    expectInvalidParams(callToolJson(port, 35, "set_instrument_params", R"({"instrument":1,"colour":{"red":300,"green":0,"blue":0}})"));

    // Drawn wave validation (including >1024 points)
    expectInvalidParams(callToolJson(port, 40, "set_drawn_wave", R"({"instrument":1,"points":[0]})"));
    expectInvalidParams(callToolJson(port, 41, "set_drawn_wave", R"({"instrument":1,"points":[0,10001]})"));
    expectInvalidParams(callToolJson(port, 42, "set_drawn_wave", R"({"instrument":1,"points":[0,-10001]})"));
    expectInvalidParams(callToolJson(port, 43, "set_drawn_wave", R"({"instrument":1,"points":[0,1.5]})"));
    expectInvalidParams(callToolJson(port, 44, "set_drawn_wave", R"({"instrument":1,"points":"bad"})"));
    expectInvalidParams(callToolJson(
        port, 45, "set_drawn_wave",
        R"({"instrument":1,"points":[0,100],"name":"12345678901234567890123456789012345678901"})"));
    expectInvalidParams(callToolJson(port, 46, "set_drawn_wave", R"({"instrument":1,"oscillator":2,"points":[0,100]})"));
    {
        auto tooManyArgs = makeObject();
        tooManyArgs->setProperty("instrument", 1);
        juce::Array<juce::var> tooMany;
        for (int i = 0; i < static_cast<int>(DrawnWave::mostPoints) + 1; ++i)
            tooMany.add(0);
        tooManyArgs->setProperty("points", tooMany);
        expectInvalidParams(callToolJson(port, 47, "set_drawn_wave", juce::JSON::toString(toVar(tooManyArgs), true)));
    }

    // Preset listing & loading validation, unknown top-level arguments, and folder traversal guard
    expectInvalidParams(callToolJson(port, 50, "list_presets", R"({"source":"invalid"})"));
    expectInvalidParams(callToolJson(port, 51, "load_preset", R"({"source":"factory","folder":"Brass","name":"Horn"})"));
    expectInvalidParams(callToolJson(port, 52, "load_preset", R"({"name":"Iron Heel","instrument":1,"create":true})"));
    expectInvalidParams(callToolJson(port, 53, "load_preset", R"({"name":"Warm Lead","folder":"../outside"})"));
    expectInvalidParams(callToolJson(port, 54, "get_instrument", R"({"instrument":1,"extra_field":true})"));
    expectToolError(callToolJson(port, 55, "load_preset", R"({"source":"factory","folder":"Kick","name":"No Such Kick"})"));

    server.stop();
}
