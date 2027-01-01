// Focused regression tests for Phase 4 MCP Mixer, FX Shelf/RACK, pedals, presets, Mix, and sidechain routing.

#include "../Messages.h"
#include "../controls/Rig.h"
#include "../files/DiskWithOthers.h"
#include "../mixer/MixerRig.h"
#include "app.h"
#include "files/LastFolders.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "files/SynthRules.h"
#include "mcp/McpDomains.h"
#include "mcp/McpRegistry.h"
#include "mcp/McpServer.h"
#include "mixer/OwnEffects.h"
#include "synth/instruments/ControlTable.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <future>
#include <string>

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

        const auto lines = juce::StringArray::fromLines(juce::String(raw.substr(0, headerEnd)));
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
    const juce::String body = R"({"jsonrpc":"2.0","id":)" + juce::String(id) +
                              R"(,"method":"tools/call","params":{"name":")" + toolName + R"(","arguments":)" +
                              argsJson + R"(}})";
    const auto utf8 = body.toStdString();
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

struct ChangeCounter final : juce::ChangeListener {
    int count = 0;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { ++count; }
};

// Real disk-backed OwnEffects rig rooted in an isolated temporary directory for testing user pedal presets on disk.
struct DiskMixerMcpRig {
    DiskMixerMcpRig() : root(makeTempRoot()), folders(makeFolders(root)), model(makeSettings(), makeSongFiles())
    {
        desk.start();
        settleDisk();
    }

    ~DiskMixerMcpRig()
    {
        model.mcp().stop();
        settleDisk();
        root.deleteRecursively();
    }

    void settleDisk(int timeoutMs = 10'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(timeoutMs);
        const auto isPresetWorking = [](const auto& list) {
            const auto* onDisk = dynamic_cast<const OwnPresetsOnDiskOf<NamedEffect>*>(list.get());
            return onDisk != nullptr && onDisk->isWorking();
        };
        const auto isWorking = [&] {
            return desk.isLookingAtDisk() || std::ranges::any_of(app.ownEffects.all(), isPresetWorking);
        };
        do {
            test::deliverMessages();
            if (isWorking())
                juce::Thread::sleep(2);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (isWorking());
        test::deliverMessages();
    }

    static juce::File makeTempRoot()
    {
        const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("ribbit-mcp-mixer-" + juce::Uuid().toString());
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

TEST_CASE("MCP registers dedicated Mixer/FX tools and exposes complete pedal catalog")
{
    ToolRegistry registry;
    registerAllDomains(registry);

    const std::vector<juce::String> expectedTools{
        "get_mixer",           "set_track_mix",        "set_track_send",      "set_group_mix",
        "set_master_volume",   "set_fx_routing",       "list_available_pedals", "get_effect",
        "add_effect",          "remove_effect",        "move_effect",         "set_effect_bypass",
        "set_effect_parameters", "set_effect_mix",     "set_effect_sidechain", "list_effect_presets",
        "load_effect_preset",  "save_effect_preset",
    };

    for (const auto& name : expectedTools) {
        CAPTURE(name);
        CHECK(registry.hasTool(name));
        const auto* def = registry.findTool(name);
        REQUIRE(def != nullptr);
        CHECK(def->domain == "mixer_fx");
        CHECK(def->description.isNotEmpty());
        CHECK(def->inputSchema.isObject());
    }

    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto catalog = callToolJson(port, 1, "list_available_pedals");
    REQUIRE(catalog["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(catalog["result"]["isError"]));
    const auto pedals = catalog["result"]["structuredContent"]["pedals"];
    REQUIRE(pedals.isArray());
    CHECK(pedals.size() == 20);

    const auto maxOnly = callToolJson(port, 2, "list_available_pedals", R"({"kind":"maximizer"})");
    REQUIRE(maxOnly["error"].isVoid());
    const auto maxList = maxOnly["result"]["structuredContent"]["pedals"];
    REQUIRE(maxList.size() == 1);
    CHECK(maxList[0]["kind"] == "maximizer");
    CHECK(maxList[0]["pedalName"] == "Chick");
    CHECK_FALSE(static_cast<bool>(maxList[0]["allowedInTracksRack"]));
    CHECK(static_cast<bool>(maxList[0]["allowedInGroupRack"]));
    CHECK(static_cast<bool>(maxList[0]["allowedInMasterRack"]));

    const auto compOnly = callToolJson(port, 3, "list_available_pedals", R"({"kind":"compressor"})");
    REQUIRE(compOnly["error"].isVoid());
    const auto compEntry = compOnly["result"]["structuredContent"]["pedals"][0];
    CHECK(static_cast<bool>(compEntry["supportsSidechain"]));
    CHECK(static_cast<bool>(compEntry["supportsOwnMix"]));
    CHECK(compEntry["parameters"].size() >= 9);

    server.stop();
}

TEST_CASE("MCP Mixer tools mutate track volume/mute/solo/sends, group mix, master volume, and FX routing with Undo and live UI updates")
{
    test::MixerRig rig;
    ChangeCounter songChanges;
    rig.app.songChanges.addChangeListener(&songChanges);

    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto initial = callToolJson(port, 1, "get_mixer");
    REQUIRE(initial["error"].isVoid());
    const auto initSc = initial["result"]["structuredContent"];
    CHECK(static_cast<int>(initSc["masterVolume"]) == 100);
    CHECK(initSc["tracks"].size() == trackCount);
    CHECK(initSc["groups"].size() == rowCount);
    CHECK(initSc["fxRack"].size() == effectPlaceCount);

    const int changesBefore = songChanges.count;
    const auto trackEdit =
        callToolJson(port, 2, "set_track_mix", R"({"track":3,"volume":78,"mute":true,"solo":true})");
    REQUIRE(trackEdit["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(trackEdit["result"]["isError"]));
    CHECK(rig.app.editor.song().tracks[2].volume.value() == 78);
    CHECK(rig.app.editor.song().tracks[2].mute);
    CHECK(rig.app.editor.song().tracks[2].solo);
    CHECK(songChanges.count > changesBefore);
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.fader("Track 3").volume().value() == 78);
    CHECK(rig.button(3, "mute").getToggleState());
    CHECK(rig.button(3, "solo").getToggleState());

    REQUIRE(callToolJson(port, 3, "undo")["error"].isVoid());
    CHECK(rig.app.editor.song().tracks[2].volume.value() == TrackSettings{}.volume.value());
    CHECK_FALSE(rig.app.editor.song().tracks[2].mute);
    CHECK_FALSE(rig.app.editor.song().tracks[2].solo);
    rig.checkThatThePanelShowsTheSong();

    REQUIRE(callToolJson(port, 4, "redo")["error"].isVoid());
    CHECK(rig.app.editor.song().tracks[2].volume.value() == 78);
    CHECK(rig.app.editor.song().tracks[2].mute);
    CHECK(rig.app.editor.song().tracks[2].solo);

    const auto sendEdit = callToolJson(port, 5, "set_track_send", R"({"track":1,"fxSlot":1,"amount":65})");
    REQUIRE(sendEdit["error"].isVoid());
    CHECK(rig.app.editor.song().tracks[0].sends[0].value() == 65);
    rig.checkThatThePanelShowsTheSong();
    CHECK(rig.send(1, 1).amount() == 65);
    REQUIRE(callToolJson(port, 6, "undo")["error"].isVoid());
    CHECK(rig.app.editor.song().tracks[0].sends[0].value() == 0);
    REQUIRE(callToolJson(port, 7, "redo")["error"].isVoid());
    CHECK(rig.app.editor.song().tracks[0].sends[0].value() == 65);

    // 4. 4-track group mix (group2 = tracks 5-8)
    const auto groupEdit =
        callToolJson(port, 8, "set_group_mix", R"({"group":"group2","volume":84,"mute":false,"solo":true})");
    REQUIRE(groupEdit["error"].isVoid());
    CHECK(rig.app.editor.song().trackGroups[1].volume.value() == 84);
    CHECK(rig.app.editor.song().trackGroups[1].solo);
    REQUIRE(callToolJson(port, 9, "undo")["error"].isVoid());
    CHECK(rig.app.editor.song().trackGroups[1].volume.value() == 100);
    CHECK_FALSE(rig.app.editor.song().trackGroups[1].solo);

    // 5. Master volume
    const auto masterEdit = callToolJson(port, 10, "set_master_volume", R"({"volume":88})");
    REQUIRE(masterEdit["error"].isVoid());
    CHECK(rig.app.editor.song().masterVolume.value() == 88);
    REQUIRE(callToolJson(port, 11, "undo")["error"].isVoid());
    CHECK(rig.app.editor.song().masterVolume.value() == 100);

    // 6. FX 1-8 Insert/Send routing & goal chaining + cycle protection
    REQUIRE(callToolJson(port, 12, "add_effect", R"({"rack":"tracks","slot":2,"kind":"reverb"})")["error"].isVoid());
    // FX 1 (Delay) -> Send to group2
    const auto routeToGroup =
        callToolJson(port, 13, "set_fx_routing", R"({"fxSlot":1,"mode":"send","goal":"group2"})");
    REQUIRE(routeToGroup["error"].isVoid());
    CHECK(isOnSend(rig.app.editor.song(), 0));
    CHECK(goalOf(rig.app.editor.song(), 0) == std::optional<EffectGoal>{ToGroup{1}});

    // FX 2 (Reverb) -> Send into FX 1
    const auto routeChain = callToolJson(port, 14, "set_fx_routing", R"({"fxSlot":2,"mode":"send","goal":"fx:1"})");
    REQUIRE(routeChain["error"].isVoid());
    CHECK(goalOf(rig.app.editor.song(), 1) == std::optional<EffectGoal>{ToEffect{0}});

    // Cycle FX 1 -> FX 2 must be rejected with invalidParams
    const auto routeCycle = callToolJson(port, 15, "set_fx_routing", R"({"fxSlot":1,"mode":"send","goal":"fx:2"})");
    CHECK(static_cast<int>(routeCycle["error"]["code"]) == invalidParamsCode);

    // Switch FX 1 to Insert (must clear incoming FX 2 -> FX 1 goal to Master)
    const auto toInsert = callToolJson(port, 16, "set_fx_routing", R"({"fxSlot":1,"mode":"insert"})");
    REQUIRE(toInsert["error"].isVoid());
    CHECK_FALSE(isOnSend(rig.app.editor.song(), 0));
    CHECK(goalOf(rig.app.editor.song(), 1) == std::optional<EffectGoal>{ToMaster{}});

    // Undo restores FX 1 back to Send -> group2 and FX 2 -> fx:1
    REQUIRE(callToolJson(port, 17, "undo")["error"].isVoid());
    CHECK(isOnSend(rig.app.editor.song(), 0));
    CHECK(goalOf(rig.app.editor.song(), 1) == std::optional<EffectGoal>{ToEffect{0}});

    rig.app.songChanges.removeChangeListener(&songChanges);
    server.stop();
}

TEST_CASE("MCP FX tools add, configure, bypass, reorder, remove, set Mix, and route sidechain across 4-track strips and Master")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // 1. Add Compressor on group1 slot 1, Filter on group1 slot 2, Pumper on group4 slot 1, Maximizer on master slot 2
    REQUIRE(callToolJson(port, 1, "add_effect", R"({"rack":"group1","slot":1,"kind":"compressor"})")["error"].isVoid());
    REQUIRE(callToolJson(port, 2, "add_effect", R"({"rack":"group1","slot":2,"kind":"filter"})")["error"].isVoid());
    REQUIRE(callToolJson(port, 3, "add_effect", R"({"rack":"group4","slot":1,"kind":"pumper"})")["error"].isVoid());
    REQUIRE(callToolJson(port, 4, "add_effect", R"({"rack":"master","slot":2,"kind":"maximizer"})")["error"].isVoid());

    CHECK(std::holds_alternative<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))));
    CHECK(std::holds_alternative<TrackFilter>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)));
    CHECK(std::holds_alternative<Pumper>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group4))));
    CHECK(std::holds_alternative<Maximizer>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master) + 1)));

    // 2. Configure multiple pedal parameters atomically (integers, scaled half-dB, enums, booleans, 0-or-Hz)
    const auto compSet = callToolJson(
        port, 5, "set_effect_parameters",
        R"({"rack":"group1","slot":1,"parameters":{"threshold":-18,"ratio":6.5,"attack_ms":5,"release_ms":200,"gain":4.5,"bass_cut":120,"auto_gain":true}})");
    REQUIRE(compSet["error"].isVoid());
    const auto& comp = std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1)));
    CHECK(comp.threshold.value() == -18);
    CHECK(comp.ratio.value() == 13); // 6.5:1 stored in halves
    CHECK(comp.attack.value() == 5);
    CHECK(comp.release.value() == 200);
    CHECK(comp.gain.value() == 9); // +4.5 dB stored in halves
    REQUIRE(comp.bassCut.has_value());
    CHECK(comp.bassCut->value() == 120);
    CHECK(comp.autoGain);

    // Verify get_effect reads back all parameters cleanly
    const auto compGet = callToolJson(port, 6, "get_effect", R"({"rack":"group1","slot":1})");
    REQUIRE(compGet["error"].isVoid());
    const auto compParams = compGet["result"]["structuredContent"]["parameters"];
    CHECK(static_cast<int>(compParams["threshold"]) == -18);
    CHECK(static_cast<double>(compParams["ratio"]) == doctest::Approx(6.5));
    CHECK(compParams["auto_gain"] == "on");

    // Configure Master slot 1 (EQ) band threshold ("off" and numeric dB) and band type
    const auto eqSet = callToolJson(
        port, 7, "set_effect_parameters",
        R"({"rack":"master","slot":1,"parameters":{"band.1.type":"high_pass","band.1.frequency":40,"band.2.gain":3.5,"band.2.threshold":-24}})");
    REQUIRE(eqSet["error"].isVoid());
    const auto& eq = std::get<Eq>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master)));
    CHECK(eq.bands[0].type == EqBand::Type::highPass);
    CHECK(eq.bands[0].frequency.value() == 40);
    CHECK(eq.bands[1].gain.value() == 7);
    REQUIRE(eq.bands[1].threshold.has_value());
    CHECK(eq.bands[1].threshold->value() == -24);

    // Turn band.2.threshold back off via "off"
    REQUIRE(callToolJson(port, 8, "set_effect_parameters",
                         R"({"rack":"master","slot":1,"parameters":{"band.2.threshold":"off"}})")["error"]
                .isVoid());
    CHECK_FALSE(std::get<Eq>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master))).bands[1].threshold.has_value());

    const auto pumperCurveRes = callToolJson(
        port, 9, "set_effect_parameters",
        R"({"rack":"group4","slot":1,"parameters":{"depth":85},"pumperCurve":[{"x":0,"y":10},{"x":40,"y":60},{"x":100,"y":100}]})");
    REQUIRE(pumperCurveRes["error"].isVoid());
    const auto& pumper = std::get<Pumper>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group4)));
    CHECK(pumper.depth.value() == 85);
    REQUIRE(pumper.customCurve.has_value());
    CHECK(pumper.customCurve->count == 3);

    // Clearing Pumper customCurve via null
    REQUIRE(callToolJson(port, 26, "set_effect_parameters",
                         R"({"rack":"group4","slot":1,"pumperCurve":null})")["error"]
                .isVoid());
    CHECK_FALSE(std::get<Pumper>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group4))).customCurve.has_value());

    // Delay step lengths + Tremolo rhythm steps + flat place addressing
    REQUIRE(callToolJson(port, 27, "set_effect_parameters",
                         R"({"place":0,"parameters":{"left":1.5,"right":3,"ping_pong":true}})")["error"]
                .isVoid());
    const auto& delay = std::get<Delay>(effectAt(rig.app.editor.song(), 0));
    CHECK(delay.left.inSteps() == doctest::Approx(1.5));
    CHECK(delay.right.inSteps() == doctest::Approx(3.0));
    CHECK(delay.pingPong);

    REQUIRE(callToolJson(port, 28, "add_effect", R"({"rack":"group2","slot":1,"kind":"tremolo"})")["error"].isVoid());
    REQUIRE(callToolJson(
                port, 29, "set_effect_parameters",
                R"({"rack":"group2","slot":1,"parameters":{"steps":true},"tremoloSteps":{"patternLength":8,"stepLevels":[100,0,50,100,100,0,50,100,100,0,50,100,100,0,50,100]}})")["error"]
                .isVoid());
    const auto& tremolo = std::get<Tremolo>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group2)));
    CHECK(tremolo.useSteps);
    CHECK(tremolo.patternLength == TremoloPatternLength::of8);
    CHECK(tremolo.stepLevels[2].value() == 50);

    // 3. Dry/Wet Mix across 4-track strip, Master, and own-mix pedal in FX 1-8
    const auto filterMix = callToolJson(port, 10, "set_effect_mix", R"({"rack":"group1","slot":2,"mix":42})");
    REQUIRE(filterMix["error"].isVoid());
    CHECK(rowMixOf(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)) == 42);

    const auto eqMix = callToolJson(port, 11, "set_effect_mix", R"({"rack":"master","slot":1,"mix":75})");
    REQUIRE(eqMix["error"].isVoid());
    CHECK(rowMixOf(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master))) == 75);

    // Own-mix pedal (Chorus) in tracks rack (FX 2) supports Mix
    REQUIRE(callToolJson(port, 12, "add_effect", R"({"rack":"tracks","slot":2,"kind":"chorus"})")["error"].isVoid());
    const auto chorusMix = callToolJson(port, 13, "set_effect_mix", R"({"rack":"tracks","slot":2,"mix":35})");
    REQUIRE(chorusMix["error"].isVoid());
    CHECK(std::get<Chorus>(effectAt(rig.app.editor.song(), 1)).mix.value() == 35);

    // 4. Sidechain routing on Compressor, Filter, Pumper, and Gate
    const auto compSc = callToolJson(port, 14, "set_effect_sidechain", R"({"rack":"group1","slot":1,"sidechainTrack":1})");
    REQUIRE(compSc["error"].isVoid());
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).sidechain.value() == 1);

    const auto filterSc =
        callToolJson(port, 15, "set_effect_sidechain", R"({"rack":"group1","slot":2,"sidechainTrack":4})");
    REQUIRE(filterSc["error"].isVoid());
    CHECK(std::get<TrackFilter>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)).sidechain.value() == 4);

    // Turn Compressor sidechain off (0) and verify Undo brings Track 1 back
    REQUIRE(callToolJson(port, 16, "set_effect_sidechain", R"({"rack":"group1","slot":1,"sidechainTrack":0})")["error"]
                .isVoid());
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).sidechain.value() == 0);
    REQUIRE(callToolJson(port, 17, "undo")["error"].isVoid());
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).sidechain.value() == 1);

    // 5. Bypass pedal while keeping settings + Undo/Redo
    const auto bypassOn = callToolJson(port, 18, "set_effect_bypass", R"({"rack":"group1","slot":1,"bypassed":true})");
    REQUIRE(bypassOn["error"].isVoid());
    CHECK_FALSE(isSwitchedOn(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))));
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).threshold.value() == -18);

    REQUIRE(callToolJson(port, 19, "undo")["error"].isVoid());
    CHECK(isSwitchedOn(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))));
    REQUIRE(callToolJson(port, 20, "redo")["error"].isVoid());
    CHECK_FALSE(isSwitchedOn(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))));

    // 6. Reorder/swap pedals in group1 (slot 1 Compressor <-> slot 2 Filter) and move slot 2 to slot 4
    const auto swapRes = callToolJson(
        port, 21, "move_effect", R"({"fromRack":"group1","fromSlot":1,"toRack":"group1","toSlot":2})");
    REQUIRE(swapRes["error"].isVoid());
    CHECK(std::holds_alternative<TrackFilter>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))));
    CHECK(std::holds_alternative<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)));
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)).threshold.value() == -18);

    // Move across racks: group1 slot 2 (Compressor) -> master slot 3
    const auto crossRack = callToolJson(
        port, 22, "move_effect", R"({"fromRack":"group1","fromSlot":2,"toRack":"master","toSlot":3})");
    REQUIRE(crossRack["error"].isVoid());
    CHECK(std::holds_alternative<NoEffect>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)));
    CHECK(std::holds_alternative<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master) + 2)));

    // Undo cross-rack move
    REQUIRE(callToolJson(port, 23, "undo")["error"].isVoid());
    CHECK(std::holds_alternative<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)));
    CHECK(std::holds_alternative<NoEffect>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::master) + 2)));

    // 7. Remove pedal and restore via Undo
    const auto removeRes = callToolJson(port, 24, "remove_effect", R"({"rack":"group1","slot":2})");
    REQUIRE(removeRes["error"].isVoid());
    CHECK(std::holds_alternative<NoEffect>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)));
    REQUIRE(callToolJson(port, 25, "undo")["error"].isVoid());
    CHECK(std::holds_alternative<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1) + 1)));

    server.stop();
}

TEST_CASE("MCP pedal presets list/load factory presets, save/load user presets in isolated temp dir, and reject unsafe names")
{
    DiskMixerMcpRig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Put a Compressor on group1 slot 1 with sidechain=2 and bypassed=true so we prove preset loading preserves them.
    REQUIRE(callToolJson(port, 1, "add_effect", R"({"rack":"group1","slot":1,"kind":"compressor"})")["error"].isVoid());
    REQUIRE(callToolJson(port, 2, "set_effect_sidechain", R"({"rack":"group1","slot":1,"sidechainTrack":2})")["error"]
                .isVoid());
    REQUIRE(callToolJson(port, 3, "set_effect_bypass", R"({"rack":"group1","slot":1,"bypassed":true})")["error"]
                .isVoid());

    // 1. List factory presets
    const auto factoryList = callToolJson(port, 4, "list_effect_presets",
                                          R"({"rack":"group1","slot":1,"source":"factory"})");
    REQUIRE(factoryList["error"].isVoid());
    const auto presets = factoryList["result"]["structuredContent"]["presets"];
    REQUIRE(presets.isArray());
    REQUIRE(presets.size() >= 2);
    const juce::String secondFactoryName = presets[1]["name"].toString();
    REQUIRE(secondFactoryName.isNotEmpty());

    // 2. Load a factory preset and verify parameters update while sidechain=2 & bypassed=true stay preserved
    const auto loadFactory = callToolJson(
        port, 5, "load_effect_preset",
        R"({"rack":"group1","slot":1,"source":"factory","name":")" + secondFactoryName + R"("})");
    REQUIRE(loadFactory["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(loadFactory["result"]["isError"]));
    {
        const auto& comp = std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1)));
        CHECK(comp.sidechain.value() == 2);
        CHECK_FALSE(comp.isOn);
    }

    // Undo restores previous Compressor settings
    REQUIRE(callToolJson(port, 6, "undo")["error"].isVoid());
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).threshold.value() ==
          Compressor{}.threshold.value());

    // 3. Customize Compressor and save as a user preset in root folder + custom subfolder
    REQUIRE(callToolJson(port, 7, "set_effect_parameters",
                         R"({"rack":"group1","slot":1,"parameters":{"threshold":-22,"ratio":10,"attack_ms":3}})")["error"]
                .isVoid());
    const auto saveRoot = callToolJson(port, 8, "save_effect_preset",
                                       R"({"rack":"group1","slot":1,"name":"Punchy Bus"})");
    REQUIRE(saveRoot["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(saveRoot["result"]["isError"]));
    rig.settleDisk();
    CHECK(rig.folders.effects.getChildFile("Compressor/Punchy Bus.pedal").existsAsFile());

    // Saving duplicate without overwrite returns actionable toolError
    const auto dupRefused = callToolJson(port, 9, "save_effect_preset",
                                         R"({"rack":"group1","slot":1,"name":"Punchy Bus"})");
    CHECK(dupRefused["error"].isVoid());
    CHECK(static_cast<bool>(dupRefused["result"]["isError"]));

    // Modify threshold and save with overwrite: true
    REQUIRE(callToolJson(port, 10, "set_effect_parameters",
                         R"({"rack":"group1","slot":1,"parameters":{"threshold":-28}})")["error"]
                .isVoid());
    const auto saveOverwrite = callToolJson(
        port, 11, "save_effect_preset",
        R"({"rack":"group1","slot":1,"name":"Punchy Bus","overwrite":true})");
    REQUIRE(saveOverwrite["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(saveOverwrite["result"]["isError"]));

    // Save into a named user subfolder
    const auto saveSubfolder = callToolJson(
        port, 12, "save_effect_preset",
        R"({"rack":"group1","slot":1,"name":"Vocal Glue","folder":"Studio"})");
    REQUIRE(saveSubfolder["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(saveSubfolder["result"]["isError"]));
    rig.settleDisk();
    CHECK(rig.folders.effects.getChildFile("Compressor/Studio/Vocal Glue.pedal").existsAsFile());

    // 4. List user presets and reload "Punchy Bus" after changing parameters away
    const auto userList = callToolJson(port, 13, "list_effect_presets",
                                       R"({"kind":"compressor","source":"user"})");
    REQUIRE(userList["error"].isVoid());
    CHECK(userList["result"]["structuredContent"]["presets"].size() == 2);

    REQUIRE(callToolJson(port, 14, "set_effect_parameters",
                         R"({"rack":"group1","slot":1,"parameters":{"threshold":-5,"ratio":2}})")["error"]
                .isVoid());
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).threshold.value() == -5);

    const auto loadUser = callToolJson(
        port, 15, "load_effect_preset",
        R"({"rack":"group1","slot":1,"source":"user","name":"Punchy Bus"})");
    REQUIRE(loadUser["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(loadUser["result"]["isError"]));
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).threshold.value() == -28);
    CHECK(std::get<Compressor>(effectAt(rig.app.editor.song(), firstPlaceOf(Rack::group1))).ratio.value() == 20);

    // Explicit empty folder "" saves to root "My presets"
    const auto saveEmptyFolder = callToolJson(
        port, 16, "save_effect_preset",
        R"({"rack":"group1","slot":1,"name":"Root Explicit","folder":""})");
    REQUIRE(saveEmptyFolder["error"].isVoid());
    CHECK_FALSE(static_cast<bool>(saveEmptyFolder["result"]["isError"]));
    rig.settleDisk();
    CHECK(rig.folders.effects.getChildFile("Compressor/Root Explicit.pedal").existsAsFile());

    // Path traversal and unsafe preset/folder names are strictly rejected with -32602
    const std::vector<juce::String> unsafeNames{
        "../escape", "..\\escape", "sub/name", "sub\\name", "..", ".hidden", "._mac", "CON", "NUL", "bad.", "   ",
    };
    int reqId = 20;
    for (const auto& badName : unsafeNames) {
        CAPTURE(badName);
        const auto escaped = badName.replace("\\", "\\\\");
        const auto saveBad = callToolJson(
            port, reqId++, "save_effect_preset",
            R"({"rack":"group1","slot":1,"name":")" + escaped + R"("})");
        CHECK(static_cast<int>(saveBad["error"]["code"]) == invalidParamsCode);

        const auto folderBad = callToolJson(
            port, reqId++, "save_effect_preset",
            R"({"rack":"group1","slot":1,"name":"SafeName","folder":")" + escaped + R"("})");
        CHECK(static_cast<int>(folderBad["error"]["code"]) == invalidParamsCode);
    }
    CHECK_FALSE(rig.folders.effects.getChildFile("escape.pedal").existsAsFile());
    CHECK_FALSE(rig.root.getChildFile("escape.pedal").existsAsFile());

    server.stop();
}

TEST_CASE("MCP Mixer/FX tools reject out-of-bounds and invalid inputs with clear JSON-RPC -32602 errors")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Track bounds & unsupported per-track pan
    CHECK(static_cast<int>(callToolJson(port, 1, "set_track_mix", R"({"track":0,"volume":50})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 2, "set_track_mix", R"({"track":17,"volume":50})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 3, "set_track_mix", R"({"track":1,"volume":101})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 4, "set_track_mix", R"({"track":1,"volume":-1})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 5, "set_track_mix", R"({"track":1,"pan":25})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 6, "set_track_mix", R"({"track":1})")["error"]["code"]) ==
          invalidParamsCode);

    // Send & group & master bounds
    CHECK(static_cast<int>(
              callToolJson(port, 7, "set_track_send", R"({"track":1,"fxSlot":9,"amount":50})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(
              callToolJson(port, 8, "set_track_send", R"({"track":1,"fxSlot":1,"amount":120})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(
              callToolJson(port, 9, "set_group_mix", R"({"group":"group5","volume":50})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 10, "set_master_volume", R"({"volume":150})")["error"]["code"]) ==
          invalidParamsCode);

    // Rack / slot / place / pedal bounds
    CHECK(static_cast<int>(
              callToolJson(port, 11, "add_effect", R"({"rack":"aux","slot":1,"kind":"delay"})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(
              callToolJson(port, 12, "add_effect", R"({"rack":"group1","slot":9,"kind":"delay"})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 13, "add_effect", R"({"place":48,"kind":"delay"})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(
              callToolJson(port, 14, "add_effect", R"({"rack":"group1","slot":1,"kind":"laser_beam"})")["error"]["code"]) ==
          invalidParamsCode);
    // Maximizer is forbidden in tracks (FX 1-8)
    CHECK(static_cast<int>(
              callToolJson(port, 15, "add_effect", R"({"rack":"tracks","slot":2,"kind":"maximizer"})")["error"]["code"]) ==
          invalidParamsCode);

    // Empty slot rejections
    CHECK(static_cast<int>(
              callToolJson(port, 16, "set_effect_bypass", R"({"rack":"group2","slot":3,"bypassed":true})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(
              callToolJson(port, 17, "set_effect_mix", R"({"rack":"group2","slot":3,"mix":50})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(
              callToolJson(port, 18, "set_effect_sidechain", R"({"rack":"group2","slot":3,"sidechainTrack":1})")["error"]["code"]) ==
          invalidParamsCode);

    // Unsupported Mix (Delay has no Mix; Filter in tracks rack has no strip Mix) and unsupported Sidechain (Delay)
    CHECK(static_cast<int>(
              callToolJson(port, 19, "set_effect_mix", R"({"rack":"tracks","slot":1,"mix":50})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(
              callToolJson(port, 20, "set_effect_sidechain", R"({"rack":"tracks","slot":1,"sidechainTrack":1})")["error"]["code"]) ==
          invalidParamsCode);

    REQUIRE(callToolJson(port, 21, "add_effect", R"({"rack":"tracks","slot":3,"kind":"filter"})")["error"].isVoid());
    CHECK(static_cast<int>(
              callToolJson(port, 22, "set_effect_mix", R"({"rack":"tracks","slot":3,"mix":50})")["error"]["code"]) ==
          invalidParamsCode);

    // Sidechain track out of range and invalid parameter values
    REQUIRE(callToolJson(port, 23, "add_effect", R"({"rack":"group1","slot":1,"kind":"compressor"})")["error"].isVoid());
    CHECK(static_cast<int>(
              callToolJson(port, 24, "set_effect_sidechain", R"({"rack":"group1","slot":1,"sidechainTrack":17})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(
                               port, 25, "set_effect_parameters",
                               R"({"rack":"group1","slot":1,"parameters":{"threshold":-99}})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(
                               port, 26, "set_effect_parameters",
                               R"({"rack":"group1","slot":1,"parameters":{"unknown_knob":5}})")["error"]["code"]) ==
          invalidParamsCode);
    // bass_cut active min is 30 Hz (0 is off); 10 Hz must fail instead of silently clamping
    CHECK(static_cast<int>(callToolJson(
                               port, 27, "set_effect_parameters",
                               R"({"rack":"group1","slot":1,"parameters":{"bass_cut":10}})")["error"]["code"]) ==
          invalidParamsCode);
    // Conflicting place + rack/slot selector and unknown extra argument
    CHECK(static_cast<int>(
              callToolJson(port, 28, "get_effect", R"({"place":0,"rack":"tracks","slot":1})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 29, "get_mixer", R"({"extra":1})")["error"]["code"]) ==
          invalidParamsCode);

    server.stop();
}

TEST_CASE("MCP rejects live-only reverb.freeze and stutter.hold in set_effect_parameters and omits them from catalog/readback")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto hasParamInCatalog = [&](int id, const juce::String& kind, const juce::String& paramName) {
        const auto res = callToolJson(port, id, "list_available_pedals", R"({"kind":")" + kind + R"("})");
        REQUIRE(res["error"].isVoid());
        const auto params = res["result"]["structuredContent"]["pedals"][0]["parameters"];
        REQUIRE(params.isArray());
        for (int i = 0; i < params.size(); ++i)
            if (params[i]["name"].toString() == paramName)
                return true;
        return false;
    };

    CHECK_FALSE(hasParamInCatalog(1, "reverb", "freeze"));
    CHECK_FALSE(hasParamInCatalog(2, "stutter", "hold"));

    REQUIRE(callToolJson(port, 3, "add_effect", R"({"rack":"group1","slot":1,"kind":"reverb"})")["error"].isVoid());
    REQUIRE(callToolJson(port, 4, "add_effect", R"({"rack":"group1","slot":2,"kind":"stutter"})")["error"].isVoid());

    const auto reverbGet = callToolJson(port, 5, "get_effect", R"({"rack":"group1","slot":1})");
    REQUIRE(reverbGet["error"].isVoid());
    const auto* reverbParams = reverbGet["result"]["structuredContent"]["parameters"].getDynamicObject();
    REQUIRE(reverbParams != nullptr);
    CHECK_FALSE(reverbParams->hasProperty("freeze"));

    const auto stutterGet = callToolJson(port, 6, "get_effect", R"({"rack":"group1","slot":2})");
    REQUIRE(stutterGet["error"].isVoid());
    const auto* stutterParams = stutterGet["result"]["structuredContent"]["parameters"].getDynamicObject();
    REQUIRE(stutterParams != nullptr);
    CHECK_FALSE(stutterParams->hasProperty("hold"));

    const int reverbPlace = firstPlaceOf(Rack::group1);
    const int stutterPlace = firstPlaceOf(Rack::group1) + 1;
    const int initialReverbVol = std::get<Reverb>(effectAt(rig.app.editor.song(), reverbPlace)).volume.value();
    const int initialStutterChance = std::get<Stutter>(effectAt(rig.app.editor.song(), stutterPlace)).chance.value();

    // Reject reverb.freeze in all forms without mutating Song or sibling parameters
    CHECK(static_cast<int>(callToolJson(port, 7, "set_effect_parameters",
                                        R"({"rack":"group1","slot":1,"parameters":{"freeze":true}})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 8, "set_effect_parameters",
                                        R"({"rack":"group1","slot":1,"parameters":{"freeze":"on"}})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 9, "set_effect_parameters",
                                        R"({"rack":"group1","slot":1,"parameters":{"freeze":false}})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 10, "set_effect_parameters",
                                        R"({"rack":"group1","slot":1,"parameters":{"volume":45,"freeze":true}})")["error"]
                                       ["code"]) == invalidParamsCode);
    CHECK_FALSE(std::get<Reverb>(effectAt(rig.app.editor.song(), reverbPlace)).isFrozen);
    CHECK(std::get<Reverb>(effectAt(rig.app.editor.song(), reverbPlace)).volume.value() == initialReverbVol);

    // Reject stutter.hold in all forms without mutating Song or sibling parameters
    CHECK(static_cast<int>(callToolJson(port, 11, "set_effect_parameters",
                                        R"({"rack":"group1","slot":2,"parameters":{"hold":true}})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 12, "set_effect_parameters",
                                        R"({"rack":"group1","slot":2,"parameters":{"hold":"on"}})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 13, "set_effect_parameters",
                                        R"({"rack":"group1","slot":2,"parameters":{"hold":false}})")["error"]["code"]) ==
          invalidParamsCode);
    CHECK(static_cast<int>(callToolJson(port, 14, "set_effect_parameters",
                                        R"({"rack":"group1","slot":2,"parameters":{"chance":40,"hold":true}})")["error"]
                                       ["code"]) == invalidParamsCode);
    CHECK_FALSE(std::get<Stutter>(effectAt(rig.app.editor.song(), stutterPlace)).hold);
    CHECK(std::get<Stutter>(effectAt(rig.app.editor.song(), stutterPlace)).chance.value() == initialStutterChance);

    // Persisted parameters on Reverb and Stutter still work normally
    REQUIRE(callToolJson(port, 15, "set_effect_parameters",
                         R"({"rack":"group1","slot":1,"parameters":{"volume":55}})")["error"]
                .isVoid());
    CHECK(std::get<Reverb>(effectAt(rig.app.editor.song(), reverbPlace)).volume.value() == 55);
    CHECK_FALSE(std::get<Reverb>(effectAt(rig.app.editor.song(), reverbPlace)).isFrozen);

    REQUIRE(callToolJson(port, 16, "set_effect_parameters",
                         R"({"rack":"group1","slot":2,"parameters":{"chance":40}})")["error"]
                .isVoid());
    CHECK(std::get<Stutter>(effectAt(rig.app.editor.song(), stutterPlace)).chance.value() == 40);
    CHECK_FALSE(std::get<Stutter>(effectAt(rig.app.editor.song(), stutterPlace)).hold);

    server.stop();
}
