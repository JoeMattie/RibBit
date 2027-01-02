// Focused regression tests for Phase 5 MCP tools:
// Automation layer CRUD/targets/glide + Undo/Redo, WAV/MP3 export path/overwrite/encoder safety,
// starter templates (list, get/set default, detached new_song_from_file with SongDesk safety),
// and live UI view/panel switching, track/pattern/bank selection, and Follow/Write toggles.

#include "../shell/PageWithButtons.h"
#include "grid/AutomationGraph.h"
#include "mixer/EffectShelf.h"
#include "keyboard/Piano.h"
#include "../DoubleClickTime.h"
#include "../HiddenWindow.h"
#include "../Messages.h"
#include "../controls/Rig.h"
#include "../files/DiskWithOthers.h"
#include "app.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SongCommands.h"
#include "export/mp3/Mp3Export.h"
#include "files/Paths.h"
#include "files/SongTemplate.h"
#include "files/SynthRules.h"
#include "mcp/McpDomains.h"
#include "mcp/McpServer.h"
#include "songfile/format/SongText.h"
#include "synth/engine/SongAutomation.h"
#include "synth/instruments/ControlTable.h"

#include <doctest/doctest.h>

#include <future>
#include <map>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::mcp;

namespace {

struct HttpReply {
    int statusCode = 0;
    juce::String body;
};

HttpReply postMcpRequest(int port, const juce::String& jsonBody)
{
    const auto utf8 = jsonBody.toStdString();
    const std::string rawRequest = "POST /mcp HTTP/1.1\r\n"
                                   "Host: 127.0.0.1:" +
                                   std::to_string(port) +
                                   "\r\n"
                                   "Content-Type: application/json\r\n"
                                   "Accept: application/json\r\n"
                                   "Content-Length: " +
                                   std::to_string(utf8.size()) + "\r\nConnection: close\r\n\r\n" + utf8;

    auto future = std::async(std::launch::async, [port, rawRequest]() -> HttpReply {
        HttpReply reply;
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

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (future.wait_for(std::chrono::milliseconds(5)) != std::future_status::ready) {
        test::deliverMessages();
        if (std::chrono::steady_clock::now() > deadline)
            FAIL("Timed out waiting for MCP HTTP response");
    }
    test::deliverMessages();
    return future.get();
}

juce::var callTool(int port, int id, const juce::String& name, const juce::String& argsJson = "{}")
{
    const juce::String payload = R"({"jsonrpc":"2.0","id":)" + juce::String(id) +
                                 R"(,"method":"tools/call","params":{"name":")" + name + R"(","arguments":)" +
                                 argsJson + R"(}})";
    const auto reply = postMcpRequest(port, payload);
    REQUIRE(reply.statusCode == 200);
    juce::var parsed;
    REQUIRE(juce::JSON::parse(reply.body, parsed).wasOk());
    return parsed;
}

juce::String escapeJsonPath(const juce::File& file)
{
    return file.getFullPathName().replace("\\", "\\\\").replace("\"", "\\\"");
}

juce::String pathArgs(const juce::File& file, const juce::String& extraFields = {})
{
    return R"({"path":")" + escapeJsonPath(file) + R"(")" +
           (extraFields.isNotEmpty() ? "," + extraFields : juce::String{}) + "}";
}

// Real FileSongKeeper + SongDesk harness with shipped _template.rib support.
struct RealTemplateMcpRig {
    RealTemplateMcpRig() : root(makeTempRoot()), folders(makeFolders(root)), model(makeSettings(), makeSongFiles())
    {
        desk.start();
        REQUIRE(waitUntil([this] { return desk.canChangeSongs() && !desk.isLookingAtDisk(); }));
    }

    ~RealTemplateMcpRig()
    {
        model.mcp().stop();
        test::deliverMessages();
        root.deleteRecursively();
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
                             .getChildFile("ribbit-mcp-phase5-" + juce::Uuid().toString());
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
                .moveToRecycleBin = [](const juce::File&) { return false; },
                .shipDefaultTemplate = true};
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

// Live PageView + HiddenWindow harness for real UI view/panel switching over MCP.
struct LiveUiMcpRig {
    LiveUiMcpRig() : model(std::make_unique<juce::PropertySet>()), page(model), window(page)
    {
        window.setWantsKeyboardFocus(true);
        REQUIRE(app.workspace.openSong(songWithFourPatterns()).ok());
        test::deliverMessages();
    }

    ~LiveUiMcpRig()
    {
        model.mcp().stop();
        test::deliverMessages();
    }

    AppModel model;
    PageView page;
    test::HiddenWindow window;
    AppContext& app = page.appContext();
};

} // namespace

TEST_CASE("MCP Phase 5 registers Automation, Export, Template, and View tools with schemas")
{
    ToolRegistry registry;
    registerAllDomains(registry);

    const std::vector<juce::String> expectedPhase5Tools{
        "list_automation_notes",   "get_automation_note",  "place_automation_note", "set_automation_target",
        "remove_automation_target", "set_automation_glide", "delete_automation_note", "get_export_status",
        "export_wav",              "export_mp3",           "list_songs_and_templates", "new_song_from_file",
        "get_default_template",    "set_default_template", "get_view_state",        "set_view",
        "select_track",            "select_pattern",       "select_bank",           "set_follow",
        "set_write",
    };

    for (const auto& name : expectedPhase5Tools) {
        CAPTURE(name);
        CHECK(registry.hasTool(name));
        const auto* def = registry.findTool(name);
        REQUIRE(def != nullptr);
        CHECK(def->description.isNotEmpty());
        CHECK(def->inputSchema.isObject());
    }
}

TEST_CASE("MCP automation tools support CRUD, target attach/edit/remove, glide, Undo/Redo, and strict validation")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Initially empty automation layer.
    {
        const auto listed = callTool(port, 1, "list_automation_notes");
        REQUIRE(listed["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(listed["result"]["isError"]));
        CHECK(listed["result"]["structuredContent"]["notes"].size() == 0);

        const auto missing = callTool(port, 2, "get_automation_note", R"({"track":1,"step":4})");
        REQUIRE(missing["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(missing["result"]["structuredContent"]["exists"]));
    }

    // Place an automation note with initial targets and glide enabled.
    {
        const auto placed = callTool(
            port, 3, "place_automation_note",
            R"({"place":0,"track":1,"step":4,"glide":true,"targets":{"track.1.volume":80,"instrument.1.cutoff":1200}})");
        REQUIRE(placed["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(placed["result"]["isError"]));
        const auto sc = placed["result"]["structuredContent"];
        CHECK(static_cast<bool>(sc["exists"]));
        CHECK(static_cast<bool>(sc["glide"]));
        CHECK(static_cast<double>(sc["targets"]["track.1.volume"]) == doctest::Approx(80.0));
        CHECK(static_cast<double>(sc["targets"]["instrument.1.cutoff"]) == doctest::Approx(1200.0));
        CHECK(rig.app.editor.canUndo());

        const auto autoMap = automationOf(rig.app.editor.song(), rig.app.editor.song().order[0]);
        REQUIRE(autoMap.contains(SlotPosition{1, 4}));
        CHECK(autoMap.at(SlotPosition{1, 4}).glide);
        CHECK(autoMap.at(SlotPosition{1, 4}).changes.at("track.1.volume") == ControlValue{80.0});
    }

    // Attach new targets, edit existing target, and verify get/list.
    {
        const auto attached = callTool(
            port, 4, "set_automation_target",
            R"({"track":1,"step":4,"control":"master.volume","value":75})");
        REQUIRE(attached["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(attached["result"]["isError"]));
        CHECK(static_cast<double>(attached["result"]["structuredContent"]["targets"]["master.volume"]) ==
              doctest::Approx(75.0));

        const auto edited = callTool(
            port, 5, "set_automation_target",
            R"({"track":1,"step":4,"control":"track.1.volume","value":50})");
        REQUIRE(edited["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(edited["result"]["isError"]));
        CHECK(static_cast<double>(edited["result"]["structuredContent"]["targets"]["track.1.volume"]) ==
              doctest::Approx(50.0));

        const auto switchTarget = callTool(
            port, 6, "set_automation_target",
            R"({"track":1,"step":4,"control":"track.2.mute","value":"on"})");
        REQUIRE(switchTarget["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(switchTarget["result"]["isError"]));
        CHECK(switchTarget["result"]["structuredContent"]["targets"]["track.2.mute"] == "on");

        const auto effectTarget = callTool(
            port, 60, "set_automation_target",
            R"({"track":1,"step":4,"control":"effect.1.delay.repeats","value":45})");
        REQUIRE(effectTarget["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(effectTarget["result"]["isError"]));
        CHECK(static_cast<double>(effectTarget["result"]["structuredContent"]["targets"]["effect.1.delay.repeats"]) ==
              doctest::Approx(45.0));

        // Setting a target on an empty slot without createIfMissing refuses cleanly.
        const auto missingNote = callTool(
            port, 7, "set_automation_target",
            R"({"track":2,"step":8,"control":"master.volume","value":60})");
        CHECK(static_cast<bool>(missingNote["result"]["isError"]));

        // With createIfMissing: true, creates the note and target in one Undo step.
        const auto createdNote = callTool(
            port, 8, "set_automation_target",
            R"({"track":2,"step":8,"control":"master.volume","value":60,"createIfMissing":true})");
        REQUIRE(createdNote["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(createdNote["result"]["isError"]));

        const auto listed = callTool(port, 9, "list_automation_notes");
        CHECK(listed["result"]["structuredContent"]["notes"].size() == 2);

        const auto filtered = callTool(port, 10, "list_automation_notes", R"({"track":2})");
        CHECK(filtered["result"]["structuredContent"]["notes"].size() == 1);
    }

    // Remove targets (single and multiple).
    {
        const auto removedOne = callTool(
            port, 11, "remove_automation_target",
            R"({"track":1,"step":4,"control":"master.volume"})");
        REQUIRE(removedOne["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(removedOne["result"]["isError"]));
        CHECK(static_cast<int>(removedOne["result"]["structuredContent"]["removedCount"]) == 1);
        CHECK(removedOne["result"]["structuredContent"]["targets"]["master.volume"].isVoid());

        const auto removedMany = callTool(
            port, 12, "remove_automation_target",
            R"({"track":1,"step":4,"controls":["track.2.mute","instrument.1.cutoff"]})");
        REQUIRE(removedMany["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(removedMany["result"]["isError"]));
        CHECK(static_cast<int>(removedMany["result"]["structuredContent"]["removedCount"]) == 2);
        CHECK(removedMany["result"]["structuredContent"]["targets"]["track.2.mute"].isVoid());
        CHECK(removedMany["result"]["structuredContent"]["targets"]["instrument.1.cutoff"].isVoid());
    }

    // Toggle glide + Undo/Redo.
    {
        const auto glideOff = callTool(port, 13, "set_automation_glide", R"({"track":1,"step":4,"glide":false})");
        REQUIRE(glideOff["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(glideOff["result"]["structuredContent"]["glide"]));
        CHECK_FALSE(automationOf(rig.app.editor.song(), rig.app.editor.song().order[0]).at(SlotPosition{1, 4}).glide);

        // Undo restores glide = true.
        const auto undone = callTool(port, 14, "undo");
        CHECK(static_cast<bool>(undone["result"]["structuredContent"]["undone"]));
        CHECK(automationOf(rig.app.editor.song(), rig.app.editor.song().order[0]).at(SlotPosition{1, 4}).glide);

        // Redo reapplies glide = false.
        const auto redone = callTool(port, 15, "redo");
        CHECK(static_cast<bool>(redone["result"]["structuredContent"]["redone"]));
        CHECK_FALSE(automationOf(rig.app.editor.song(), rig.app.editor.song().order[0]).at(SlotPosition{1, 4}).glide);

        // Setting glide on an empty slot returns tool error.
        const auto emptyGlide = callTool(port, 16, "set_automation_glide", R"({"track":5,"step":5,"glide":true})");
        CHECK(static_cast<bool>(emptyGlide["result"]["isError"]));
    }

    // Delete automation note + Undo/Redo.
    {
        const auto deleted = callTool(port, 17, "delete_automation_note", R"({"track":1,"step":4})");
        REQUIRE(deleted["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(deleted["result"]["isError"]));
        CHECK(static_cast<int>(deleted["result"]["structuredContent"]["removedCount"]) == 1);
        CHECK_FALSE(automationOf(rig.app.editor.song(), rig.app.editor.song().order[0]).contains(SlotPosition{1, 4}));

        const auto undone = callTool(port, 18, "undo");
        CHECK(static_cast<bool>(undone["result"]["structuredContent"]["undone"]));
        CHECK(automationOf(rig.app.editor.song(), rig.app.editor.song().order[0]).contains(SlotPosition{1, 4}));

        const auto redone = callTool(port, 19, "redo");
        CHECK(static_cast<bool>(redone["result"]["structuredContent"]["redone"]));
        CHECK_FALSE(automationOf(rig.app.editor.song(), rig.app.editor.song().order[0]).contains(SlotPosition{1, 4}));
    }

    // Strict invalid-input JSON-RPC -32602 errors.
    {
        CHECK(static_cast<int>(callTool(port, 20, "get_automation_note", R"({"track":16,"step":0})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(callTool(port, 21, "get_automation_note", R"({"track":0,"step":32})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(callTool(port, 22, "list_automation_notes", R"({"place":99})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(
                  callTool(port, 23, "set_automation_target",
                           R"({"track":2,"step":8,"control":"not.a.real.control","value":10})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(
                  callTool(port, 24, "set_automation_target",
                           R"({"track":2,"step":8,"control":"track.1.volume","value":999})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(
                  callTool(port, 25, "set_automation_target",
                           R"({"track":2,"step":8,"control":"track.1.mute","value":true})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(
                  callTool(port, 26, "place_automation_note",
                           R"({"track":0,"step":0,"targets":{"instrument.1.cutoff":-500}})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(
                  callTool(port, 27, "set_automation_glide", R"({"track":2,"step":8,"glide":"yes"})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(
                  callTool(port, 28, "set_automation_target",
                           R"({"track":2,"step":8,"control":"effect.1.delay.repeats","value":999})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(
                  callTool(port, 281, "set_automation_target",
                           R"({"track":2,"step":8,"control":"effect.1.delay.nonexistent","value":50})")["error"]["code"]) ==
              invalidParamsCode);
    }

    // Headless view control reports honest error for panel-only views while supporting side switches.
    {
        const auto headlessAuto = callTool(port, 29, "set_view", R"({"view":"automation"})");
        REQUIRE(headlessAuto["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(headlessAuto["result"]["structuredContent"]["hasLiveUi"]));
        CHECK(rig.app.workspace.side() == PatternSide::automation);

        const auto headlessMixer = callTool(port, 30, "set_view", R"({"view":"mixer"})");
        CHECK(static_cast<bool>(headlessMixer["result"]["isError"]));
    }

    server.stop();
}

TEST_CASE("MCP WAV and MP3 export run off the message thread, enforce guards, reject concurrency, and cancel cleanly")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("ribbit-mcp-export-" + juce::Uuid().toString());
    REQUIRE(tempDir.createDirectory().wasOk());

    const auto pollUntilDone = [](int serverPort, int& nextId, int timeoutMs = 10'000) -> juce::var {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        juce::var last;
        while (std::chrono::steady_clock::now() < deadline) {
            last = callTool(serverPort, nextId++, "get_export_status");
            REQUIRE(last["error"].isVoid());
            if (last["result"]["structuredContent"]["state"].toString() != "running")
                return last;
            juce::Thread::sleep(5);
        }
        FAIL("Timed out polling get_export_status for background export completion");
        return last;
    };

    const auto makeHeavySong = [] {
        Song heavy = songWithFourPatterns();
        heavy.tempo = Tempo{40};
        for (int row = 0; row < rowCount; ++row) {
            auto& pattern = heavy.patterns[static_cast<std::size_t>(row)];
            for (int t = 0; t < tracksInPattern; ++t)
                for (int s = 0; s < stepCount; s += 2)
                    pattern.slots[static_cast<std::size_t>(t)][static_cast<std::size_t>(s)] =
                        test::noteWith(48 + row * 4 + t, 120);
        }
        const Column firstCol = heavy.order.front();
        for (int i = 0; i < 120; ++i) {
            Column col = firstCol;
            col.identity = Identity{};
            heavy.order.push_back(col);
        }
        return heavy;
    };

    int reqId = 1;

    // Initial export status reports idle state and host MP3 capability accurately.
    {
        const auto statusRes = callTool(port, reqId++, "get_export_status");
        REQUIRE(statusRes["error"].isVoid());
        const auto sc = statusRes["result"]["structuredContent"];
        CHECK(sc["state"] == "idle");
        CHECK_FALSE(static_cast<bool>(sc["running"]));
        CHECK(static_cast<int>(sc["jobId"]) == 0);
        CHECK(static_cast<juce::int64>(sc["bytesWritten"]) == 0);
        CHECK(sc["error"].toString().isEmpty());
        CHECK(static_cast<bool>(sc["mp3Supported"]) == canExportMp3().ok());
    }

    // Empty song refuses export honestly without creating target file.
    const auto emptyTarget = tempDir.getChildFile("empty.wav");
    {
        const auto res = callTool(port, reqId++, "export_wav", pathArgs(emptyTarget));
        CHECK(static_cast<bool>(res["result"]["isError"]));
        CHECK_FALSE(emptyTarget.existsAsFile());
    }

    // Add a real note so the song renders audible sound.
    rig.put(0, 0, test::noteWith(60, 120));

    // Safe path validation: wrong extension and directory targets fail with -32602.
    {
        const auto wrongExt = tempDir.getChildFile("wrong.txt");
        CHECK(static_cast<int>(callTool(port, reqId++, "export_wav", pathArgs(wrongExt))["error"]["code"]) ==
              invalidParamsCode);
        CHECK_FALSE(wrongExt.existsAsFile());

        CHECK(static_cast<int>(callTool(port, reqId++, "export_wav", pathArgs(tempDir))["error"]["code"]) ==
              invalidParamsCode);

        const auto wavForMp3 = tempDir.getChildFile("mismatch.wav");
        CHECK(static_cast<int>(callTool(port, reqId++, "export_mp3", pathArgs(wavForMp3))["error"]["code"]) ==
              invalidParamsCode);

        CHECK(static_cast<int>(
                  callTool(port, reqId++, "export_wav",
                           pathArgs(tempDir.getChildFile("bad-q.wav"), R"("quality":"32bit")"))["error"]["code"]) ==
              invalidParamsCode);
    }

    // Valid async WAV export starts off-thread and polls via get_export_status to a real RIFF/WAVE file.
    const auto wavFile = tempDir.getChildFile("render.wav");
    {
        const auto started =
            callTool(port, reqId++, "export_wav", pathArgs(wavFile, R"("quality":"16bit","songEnd":"stop_at_last_step")"));
        REQUIRE(started["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(started["result"]["isError"]));
        const auto startSc = started["result"]["structuredContent"];
        CHECK(static_cast<bool>(startSc["started"]));
        const int jobId = static_cast<int>(startSc["jobId"]);
        CHECK(jobId > 0);
        CHECK(startSc["format"] == "wav");

        const auto done = pollUntilDone(port, reqId);
        const auto sc = done["result"]["structuredContent"];
        CHECK(sc["state"] == "completed");
        CHECK_FALSE(static_cast<bool>(sc["running"]));
        CHECK(static_cast<int>(sc["jobId"]) == jobId);
        CHECK(sc["format"] == "wav");
        CHECK(sc["error"].toString().isEmpty());
        CHECK(static_cast<juce::int64>(sc["bytesWritten"]) > 44);
        CHECK(static_cast<juce::int64>(sc["frames"]) > 0);
        CHECK(static_cast<int>(sc["sampleRate"]) == 44100);
        REQUIRE(wavFile.existsAsFile());
        CHECK(wavFile.getSize() == static_cast<juce::int64>(sc["bytesWritten"]));

        juce::MemoryBlock bytes;
        REQUIRE(wavFile.loadFileAsData(bytes));
        REQUIRE(bytes.getSize() >= 12);
        const auto* data = static_cast<const char*>(bytes.getData());
        CHECK(std::string_view(data, 4) == "RIFF");
        CHECK(std::string_view(data + 8, 4) == "WAVE");
    }

    // Existing file is never silently overwritten unless overwrite: true is explicitly passed.
    const auto sentinelWav = tempDir.getChildFile("existing.wav");
    REQUIRE(sentinelWav.replaceWithText("sentinel-wav-do-not-clobber"));
    {
        const auto refused = callTool(port, reqId++, "export_wav", pathArgs(sentinelWav));
        CHECK(static_cast<bool>(refused["result"]["isError"]));
        CHECK(sentinelWav.loadFileAsString() == "sentinel-wav-do-not-clobber");

        const auto allowed = callTool(
            port, reqId++, "export_wav",
            pathArgs(sentinelWav, R"("overwrite":true,"quality":"24bit","songEnd":"stop_at_last_step")"));
        REQUIRE(allowed["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(allowed["result"]["isError"]));
        CHECK(static_cast<bool>(allowed["result"]["structuredContent"]["started"]));

        const auto done = pollUntilDone(port, reqId);
        const auto sc = done["result"]["structuredContent"];
        CHECK(sc["state"] == "completed");
        CHECK(sc["quality"] == "24bit");
        juce::MemoryBlock bytes;
        REQUIRE(sentinelWav.loadFileAsData(bytes));
        REQUIRE(bytes.getSize() >= 12);
        CHECK(std::string_view(static_cast<const char*>(bytes.getData()), 4) == "RIFF");
    }

    // MP3 export reports honest encoder error on hosts without an MP3 encoder (macOS) and never creates a broken file.
    const auto mp3File = tempDir.getChildFile("render.mp3");
    {
        const auto mp3Res = callTool(port, reqId++, "export_mp3", pathArgs(mp3File, R"("songEnd":"stop_at_last_step")"));
        REQUIRE(mp3Res["error"].isVoid());
        if (!canExportMp3()) {
            CHECK(static_cast<bool>(mp3Res["result"]["isError"]));
            CHECK_FALSE(static_cast<bool>(mp3Res["result"]["structuredContent"]["mp3Supported"]));
            CHECK_FALSE(mp3File.existsAsFile());
        } else {
            CHECK_FALSE(static_cast<bool>(mp3Res["result"]["isError"]));
            const auto done = pollUntilDone(port, reqId);
            CHECK(done["result"]["structuredContent"]["state"] == "completed");
            CHECK(mp3File.existsAsFile());
            CHECK(mp3File.getSize() > 0);
        }
    }

    // Long export returns immediately without blocking the message thread, rejects concurrent exports,
    // and cancels cleanly on server.stop() without overwriting the target file.
    {
        REQUIRE(rig.app.workspace.openSong(makeHeavySong()).ok());
        rig.deliverChanges();

        const auto cancelTarget = tempDir.getChildFile("cancel-sentinel.wav");
        REQUIRE(cancelTarget.replaceWithText("sentinel-cancelled-must-not-overwrite"));
        const auto concurrentTarget = tempDir.getChildFile("concurrent.wav");

        const auto t0 = std::chrono::steady_clock::now();
        const auto started = callTool(port, reqId++, "export_wav", pathArgs(cancelTarget, R"("overwrite":true)"));
        const auto startMs =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(started["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(started["result"]["isError"]));
        CHECK(static_cast<bool>(started["result"]["structuredContent"]["started"]));
        CHECK(started["result"]["structuredContent"]["state"] == "running");
        CHECK(startMs < 1500);

        // Concurrent export must be refused while the first job is still running.
        const auto concurrent = callTool(port, reqId++, "export_wav", pathArgs(concurrentTarget));
        CHECK(static_cast<bool>(concurrent["result"]["isError"]));
        CHECK_FALSE(concurrentTarget.existsAsFile());

        // Stopping the server cancels via JobControl and joins the worker thread cleanly.
        server.stop();
        CHECK(cancelTarget.loadFileAsString() == "sentinel-cancelled-must-not-overwrite");

        // Restarting server reports the prior job as cancelled with zero bytes written.
        REQUIRE(server.startOnPort(0));
        const int restartedPort = server.boundPort();
        const auto statusAfterCancel = callTool(restartedPort, reqId++, "get_export_status");
        REQUIRE(statusAfterCancel["error"].isVoid());
        const auto cancelSc = statusAfterCancel["result"]["structuredContent"];
        CHECK(cancelSc["state"] == "cancelled");
        CHECK_FALSE(static_cast<bool>(cancelSc["running"]));
        CHECK(static_cast<juce::int64>(cancelSc["bytesWritten"]) == 0);
        CHECK(cancelSc["error"].toString().isNotEmpty());
        server.stop();
    }

    // Destroying AppModel/McpServer while an export is running cancels and joins cleanly without writing the file.
    const auto teardownTarget = tempDir.getChildFile("teardown-cancelled.wav");
    {
        test::Rig teardownRig;
        REQUIRE(teardownRig.app.workspace.openSong(makeHeavySong()).ok());
        teardownRig.deliverChanges();
        auto& teardownServer = teardownRig.model.mcp();
        REQUIRE(teardownServer.startOnPort(0));
        const auto started = callTool(teardownServer.boundPort(), 1, "export_wav", pathArgs(teardownTarget));
        REQUIRE(started["error"].isVoid());
        CHECK(started["result"]["structuredContent"]["state"] == "running");
        // Scope exits without calling stop(): ~McpServer() cancels JobControl and joins the worker thread.
    }
    CHECK_FALSE(teardownTarget.existsAsFile());

    tempDir.deleteRecursively();
}

TEST_CASE(
    "MCP starter template tools list songs, manage default template safely, and enforce detached new_song_from_file")
{
    RealTemplateMcpRig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Shipped _template.rib exists and is reported as the default template.
    const auto shippedTemplate = rig.folders.songs.getChildFile("_template.rib");
    REQUIRE(shippedTemplate.existsAsFile());

    {
        const auto defRes = callTool(port, 1, "get_default_template");
        REQUIRE(defRes["error"].isVoid());
        CHECK(static_cast<bool>(defRes["result"]["structuredContent"]["exists"]));
        CHECK(static_cast<bool>(defRes["result"]["structuredContent"]["isBuiltIn"]));
        CHECK(juce::File(defRes["result"]["structuredContent"]["path"].toString()) == shippedTemplate);
    }

    // Create a custom starter template file and a corrupt .rib file in the Songs folder.
    Song starterSong = makeNewSong();
    starterSong.name = "Starter Kit";
    starterSong.tempo = Tempo{154};
    starterSong.shuffle = Shuffle{22};
    const auto starterText = songToText(starterSong, soundRulesOf(controlTable()));
    REQUIRE(starterText);
    const auto starterFile = rig.folders.songs.getChildFile("starter-kit.rib");
    REQUIRE(starterFile.replaceWithData(starterText.value().data(), starterText.value().size()));
    const auto starterOriginalBytes = starterFile.loadFileAsString();

    const auto corruptFile = rig.folders.songs.getChildFile("corrupt.rib");
    REQUIRE(corruptFile.replaceWithText("{not a ribbit song"));
    const auto nonRibFile = rig.folders.songs.getChildFile("notes.txt");
    REQUIRE(nonRibFile.replaceWithText("hello"));

    // list_songs_and_templates returns .rib files with accurate flags.
    {
        const auto listed = callTool(port, 2, "list_songs_and_templates");
        REQUIRE(listed["error"].isVoid());
        const auto entries = listed["result"]["structuredContent"]["entries"];
        REQUIRE(entries.isArray());
        bool sawBuiltIn = false;
        bool sawStarter = false;
        for (int i = 0; i < entries.size(); ++i) {
            const auto fileName = entries[i]["fileName"].toString();
            CHECK(fileName.endsWithIgnoreCase(".rib"));
            if (fileName == "_template.rib") {
                sawBuiltIn = true;
                CHECK(static_cast<bool>(entries[i]["isBuiltInTemplate"]));
                CHECK(static_cast<bool>(entries[i]["isDefaultTemplate"]));
            }
            if (fileName == "starter-kit.rib") {
                sawStarter = true;
                CHECK_FALSE(static_cast<bool>(entries[i]["isDefaultTemplate"]));
            }
        }
        CHECK(sawBuiltIn);
        CHECK(sawStarter);
    }

    // set_default_template validates extension, existence, and parseability.
    {
        CHECK(static_cast<int>(callTool(port, 3, "set_default_template", pathArgs(nonRibFile))["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<bool>(
            callTool(port, 4, "set_default_template",
                     pathArgs(rig.folders.songs.getChildFile("missing.rib")))["result"]["isError"]));
        CHECK(static_cast<bool>(callTool(port, 5, "set_default_template", pathArgs(corruptFile))["result"]["isError"]));
        // Default remains unchanged after invalid attempts.
        CHECK(rig.desk.defaultTemplate() == shippedTemplate);

        const auto setRes = callTool(port, 6, "set_default_template", pathArgs(starterFile));
        REQUIRE(setRes["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(setRes["result"]["isError"]));
        CHECK(rig.desk.defaultTemplate() == starterFile);

        const auto verifyDef = callTool(port, 7, "get_default_template");
        CHECK(juce::File(verifyDef["result"]["structuredContent"]["path"].toString()) == starterFile);
        CHECK_FALSE(static_cast<bool>(verifyDef["result"]["structuredContent"]["isBuiltIn"]));
    }

    // new_song_from_file enforces dirty guard, active-save guard, and full detachment safety.
    {
        const auto currentSongFile = rig.folders.songs.getChildFile("work-in-progress.rib");
        REQUIRE_FALSE(
            static_cast<bool>(callTool(port, 8, "save_song", pathArgs(currentSongFile))["result"]["isError"]));
        REQUIRE(callTool(port, 9, "set_tempo", R"({"tempo":131})")["error"].isVoid());
        REQUIRE(rig.desk.hasUnsavedChanges());

        // Refuses while dirty without force: true.
        const auto refusedDirty = callTool(port, 10, "new_song_from_file", pathArgs(starterFile));
        CHECK(static_cast<bool>(refusedDirty["result"]["isError"]));
        CHECK(rig.app.editor.song().tempo.value() == 131);

        // Refuses during active background SongDesk::save() even with force: true.
        {
            test::Hold hold(rig.keeperDisk, rig.keeperDisk.resolved(pathTo(rig.folders.songs)));
            rig.desk.save();
            REQUIRE(rig.waitUntil([&] { return rig.desk.isSaving() && hold.isHeld(); }));

            const auto refusedSaving =
                callTool(port, 11, "new_song_from_file", pathArgs(starterFile, R"("force":true)"));
            CHECK(static_cast<bool>(refusedSaving["result"]["isError"]));

            hold.letGo();
        }
        REQUIRE(rig.waitUntil([&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));

        // Succeeds cleanly once save completes, loading starter template as a DETACHED song.
        const auto fromTemplate = callTool(port, 12, "new_song_from_file", pathArgs(starterFile));
        REQUIRE(fromTemplate["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(fromTemplate["result"]["isError"]));
        const auto sc = fromTemplate["result"]["structuredContent"];
        CHECK(static_cast<bool>(sc["detached"]));
        CHECK(sc["file"].toString().isEmpty());
        CHECK(static_cast<int>(sc["tempo"]) == 154);
        CHECK(static_cast<int>(sc["shuffle"]) == 22);
        CHECK(rig.desk.file() == juce::File{});
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK(rig.app.editor.song().tempo.value() == 154);

        // Mutating the detached song and calling save_song without a path MUST refuse and NEVER overwrite starterFile!
        REQUIRE(callTool(port, 13, "set_tempo", R"({"tempo":166})")["error"].isVoid());
        const auto noPathSave = callTool(port, 14, "save_song");
        CHECK(static_cast<bool>(noPathSave["result"]["isError"]));
        CHECK(starterFile.loadFileAsString() == starterOriginalBytes);

        // Saving to a distinct new path works and leaves starterFile byte-for-byte untouched.
        const auto newOutputFile = rig.folders.songs.getChildFile("derived-song.rib");
        const auto savedNew = callTool(port, 15, "save_song", pathArgs(newOutputFile));
        CHECK_FALSE(static_cast<bool>(savedNew["result"]["isError"]));
        CHECK(newOutputFile.existsAsFile());
        CHECK(newOutputFile.loadFileAsString().contains("166"));
        CHECK(starterFile.loadFileAsString() == starterOriginalBytes);
    }

    server.stop();
}

TEST_CASE("MCP view/panel controls switch live UI views, select track/pattern/bank, and toggle Follow and Write")
{
    LiveUiMcpRig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Add a second column so pattern/column selection can be tested thoroughly.
    {
        Song twoCols = rig.app.editor.song();
        const auto nextId = patternWithNumber(rowCount);
        twoCols.patterns.push_back({.id = nextId});
        twoCols.order.push_back(Column::with(nextId));
        REQUIRE(rig.app.workspace.openSong(std::move(twoCols)).ok());
        test::deliverMessages();
    }

    // Initial live view state.
    {
        const auto state = callTool(port, 1, "get_view_state");
        REQUIRE(state["error"].isVoid());
        const auto sc = state["result"]["structuredContent"];
        CHECK(static_cast<bool>(sc["hasLiveUi"]));
        CHECK(sc["activeView"] == "piano");
        CHECK(sc["side"] == "notes");
        CHECK(static_cast<bool>(sc["write"]));
        CHECK_FALSE(static_cast<bool>(sc["follow"]));
    }

    // Switch through all 7 views on the live PageView.
    {
        const auto toAuto = callTool(port, 2, "set_view", R"({"view":"automation"})");
        REQUIRE(toAuto["error"].isVoid());
        CHECK(toAuto["result"]["structuredContent"]["activeView"] == "automation");
        CHECK(rig.app.workspace.side() == PatternSide::automation);

        const auto toInst = callTool(port, 3, "set_view", R"({"view":"instruments"})");
        REQUIRE(toInst["error"].isVoid());
        CHECK(toInst["result"]["structuredContent"]["activeView"] == "instruments");
        CHECK(static_cast<bool>(toInst["result"]["structuredContent"]["instrumentsOpen"]));

        const auto toFx = callTool(port, 4, "set_view", R"({"view":"fx_shelf"})");
        REQUIRE(toFx["error"].isVoid());
        CHECK(toFx["result"]["structuredContent"]["activeView"] == "fx_shelf");
        CHECK(static_cast<bool>(toFx["result"]["structuredContent"]["fxShelfOpen"]));

        const auto toRackFromFx = callTool(port, 41, "set_view", R"({"view":"rack"})");
        REQUIRE(toRackFromFx["error"].isVoid());
        CHECK(toRackFromFx["result"]["structuredContent"]["activeView"] == "rack");
        CHECK(static_cast<bool>(toRackFromFx["result"]["structuredContent"]["rackOpen"]));

        const auto toMixer = callTool(port, 5, "set_view", R"({"view":"mixer"})");
        REQUIRE(toMixer["error"].isVoid());
        CHECK(toMixer["result"]["structuredContent"]["activeView"] == "mixer");
        CHECK(static_cast<bool>(toMixer["result"]["structuredContent"]["mixerOpen"]));

        const auto toMixerAgain = callTool(port, 51, "set_view", R"({"view":"mixer"})");
        REQUIRE(toMixerAgain["error"].isVoid());
        CHECK(toMixerAgain["result"]["structuredContent"]["activeView"] == "mixer");

        const auto toRack = callTool(port, 6, "set_view", R"({"view":"rack"})");
        REQUIRE(toRack["error"].isVoid());
        CHECK(toRack["result"]["structuredContent"]["activeView"] == "rack");
        CHECK(static_cast<bool>(toRack["result"]["structuredContent"]["rackOpen"]));

        const auto toSong = callTool(port, 7, "set_view", R"({"view":"song"})");
        REQUIRE(toSong["error"].isVoid());
        CHECK(toSong["result"]["structuredContent"]["activeView"] == "song");
        CHECK(static_cast<bool>(toSong["result"]["structuredContent"]["songWindowOpen"]));

        const auto toPiano = callTool(port, 8, "set_view", R"({"view":"piano"})");
        REQUIRE(toPiano["error"].isVoid());
        CHECK(toPiano["result"]["structuredContent"]["activeView"] == "piano");
        CHECK(static_cast<bool>(toPiano["result"]["structuredContent"]["pianoVisible"]));
        CHECK(rig.app.workspace.side() == PatternSide::notes);
    }

    // Track, bank, and pattern selection.
    {
        const auto trackRes = callTool(port, 9, "select_track", R"({"track":6,"step":12})");
        REQUIRE(trackRes["error"].isVoid());
        CHECK(static_cast<int>(trackRes["result"]["structuredContent"]["track"]) == 6);
        CHECK(static_cast<int>(trackRes["result"]["structuredContent"]["bank"]) == 1);
        CHECK(static_cast<int>(trackRes["result"]["structuredContent"]["step"]) == 12);
        CHECK(rig.app.workspace.cursor() == SlotPosition{6, 12});

        const auto bankRes = callTool(port, 10, "select_bank", R"({"bank":2})");
        REQUIRE(bankRes["error"].isVoid());
        CHECK(static_cast<int>(bankRes["result"]["structuredContent"]["bank"]) == 2);
        CHECK(rig.app.workspace.selectedRow() == std::optional<int>{2});
        CHECK(rowOf(rig.app.workspace.cursor().track) == 2);

        const auto patPlaceRes = callTool(port, 11, "select_pattern", R"({"place":1,"row":0})");
        REQUIRE(patPlaceRes["error"].isVoid());
        CHECK(static_cast<int>(patPlaceRes["result"]["structuredContent"]["shownPlace"]) == 1);
        CHECK(static_cast<int>(patPlaceRes["result"]["structuredContent"]["selectedRow"]) == 0);
        CHECK(rig.app.workspace.shownPlace() == 1);
        CHECK(rig.app.workspace.selectedRow() == std::optional<int>{0});

        const auto patIdRes = callTool(port, 12, "select_pattern", R"({"patternId":2})");
        REQUIRE(patIdRes["error"].isVoid());
        CHECK(rig.app.workspace.shownPlace() == 0);
        CHECK(rig.app.workspace.selectedRow() == std::optional<int>{2});
    }

    // Follow and Write toggles (explicit and toggle mode).
    {
        const auto followOn = callTool(port, 13, "set_follow", R"({"enabled":true})");
        REQUIRE(followOn["error"].isVoid());
        CHECK(static_cast<bool>(followOn["result"]["structuredContent"]["follow"]));
        CHECK(rig.app.workspace.isRecordOn());

        const auto followToggle = callTool(port, 14, "set_follow");
        REQUIRE(followToggle["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(followToggle["result"]["structuredContent"]["follow"]));
        CHECK_FALSE(rig.app.workspace.isRecordOn());

        const auto writeOff = callTool(port, 15, "set_write", R"({"enabled":false})");
        REQUIRE(writeOff["error"].isVoid());
        CHECK_FALSE(static_cast<bool>(writeOff["result"]["structuredContent"]["write"]));
        CHECK_FALSE(rig.app.workspace.isWriting());

        const auto writeToggle = callTool(port, 16, "set_write");
        REQUIRE(writeToggle["error"].isVoid());
        CHECK(static_cast<bool>(writeToggle["result"]["structuredContent"]["write"]));
        CHECK(rig.app.workspace.isWriting());
    }

    // Invalid inputs return JSON-RPC -32602 errors.
    {
        CHECK(static_cast<int>(callTool(port, 17, "set_view", R"({"view":"invalid_panel"})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(callTool(port, 18, "select_track", R"({"track":20})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(callTool(port, 19, "select_bank", R"({"bank":4})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(callTool(port, 20, "select_pattern", R"({"place":99})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(callTool(port, 21, "set_follow", R"({"enabled":"on"})")["error"]["code"]) ==
              invalidParamsCode);
        CHECK(static_cast<int>(callTool(port, 22, "set_write", R"({"enabled":1})")["error"]["code"]) ==
              invalidParamsCode);
    }

    server.stop();
}

TEST_CASE("Double-clicking an automation note opens the graph and keeps it open")
{
    test::PageWithButtons rig;
    const test::DoubleClickTime timeout{400};
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const auto placed = callTool(server.boundPort(), 1, "place_automation_note",
        R"({"track":1,"step":6,"targets":{"track.1.volume":20,"master.volume":40}})");
    REQUIRE(placed["error"].isVoid());
    REQUIRE_FALSE(static_cast<bool>(placed["result"]["isError"]));
    rig.deliverChanges();
    rig.clickButton("Automation");
    constexpr SlotPosition note{1, 6};
    const auto secondClick = [&] {
        rig.window.clickAt(rig.grid, rig.centreOf(note), rig.time += 100);
        test::deliverMessages();
    };

    rig.clickSlot(note);
    CHECK(rig.workspace.cursor() == note);
    CHECK(rig.all<AutomationGraph>().empty());
    secondClick();
    REQUIRE(rig.all<AutomationGraph>().size() == 1);
    auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
    CHECK(rig.workspace.selection() == SlotRect::single(note));
    REQUIRE(graph.curves().size() == 2);
    for (const auto& curve : graph.curves()) {
        REQUIRE(curve.points.size() == 1);
        CHECK(curve.points.front().slot == note);
    }

    juce::Component::SafePointer<AutomationGraph> original{&graph};
    rig.clickSlot(rig.start);
    rig.clickSlot(note);
    secondClick();
    REQUIRE(original != nullptr);
    CHECK(original->isShowing());
    CHECK(rig.workspace.selection() == SlotRect::single(note));
    rig.clickButton("Automation graph");
    CHECK(rig.all<AutomationGraph>().empty());
}

TEST_CASE("Automation graph follows MCP writes, Glide, deletion, undo and the active pattern")
{
    test::PageWithButtons rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const auto port = server.boundPort();
    int request = 0;
    const auto call = [&](const char* tool, const char* args) {
        CAPTURE(tool);
        CAPTURE(args);
        const auto result = callTool(port, ++request, tool, args);
        REQUIRE(result["error"].isVoid());
        REQUIRE_FALSE(static_cast<bool>(result["result"]["isError"]));
        rig.deliverChanges();
    };
    call("set_view", R"({"view":"automation"})");
    rig.clickButton("Edit");
    auto& copy = test::find(rig.page, "Copy");
    REQUIRE(copy.isShowing());
    CHECK_FALSE(copy.isEnabled());
    const auto copyBounds = copy.getBounds();
    rig.clickButton("Automation graph");
    auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
    REQUIRE(graph.curves().empty());
    call("place_automation_note", R"({"track":1,"step":1,"targets":{"track.1.volume":20,"track.2.volume":75,"master.volume":40}})");
    REQUIRE(graph.curves().size() == 3);
    const auto& curves = graph.curves();
    CHECK(curves[0].colour != curves[1].colour);
    CHECK(curves[0].name != curves[1].name);
    CHECK(curves[0].points.front().fraction == doctest::Approx(std::sqrt(0.2)));
    CHECK(curves[2].path.back() == juce::Point<float>(stepCount, std::sqrt(0.4f)));
    call("place_automation_note", R"({"track":1,"step":9,"targets":{"track.1.volume":85,"track.2.volume":55}})");
    REQUIRE(curves[0].path.size() == 4);
    CHECK(curves[0].path[1] == juce::Point<float>(9, std::sqrt(0.2f)));
    CHECK(curves[0].path[2] == juce::Point<float>(9, std::sqrt(0.85f)));
    call("place_automation_note", R"({"track":1,"step":17,"glide":true,"targets":{"track.1.volume":15,"track.2.volume":95}})");
    call("place_automation_note", R"({"track":1,"step":25,"glide":true,"targets":{"track.1.volume":65,"track.2.volume":10}})");
    CHECK(std::ranges::find(curves[0].path, juce::Point<float>(13, std::sqrt(0.5f))) != curves[0].path.end());
    rig.clickButton(curves[1].name);
    CHECK(graph.selectedTarget() == curves[1].target);
    rig.workspace.tapSlot({1, 3});
    call("place_automation_note", R"({"track":1,"step":5,"targets":{"master.volume":35}})");
    const auto addPoint = [&](juce::Point<float> at) {
        using Source = juce::MouseInputSource;
        const auto now = juce::Time::getCurrentTime();
        static_cast<juce::Component&>(graph).mouseDoubleClick({juce::Desktop::getInstance().getMainMouseSource(), at,
            juce::ModifierKeys::leftButtonModifier, Source::defaultPressure, Source::defaultOrientation,
            Source::defaultRotation, Source::defaultTiltX, Source::defaultTiltY, &graph, &graph, now, at, now, 2, false});
        rig.deliverChanges();
    };
    addPoint(graph.position(5, 0.65f));
    CHECK(rig.workspace.shownAutomation().at({1, 5}).changes ==
        ControlChanges{{"master.volume", 35.0}, {"track.2.volume", 42.0}});
    call("undo", "{}");
    CHECK(rig.workspace.shownAutomation().at({1, 5}).changes == ControlChanges{{"master.volume", 35.0}});
    call("undo", "{}");
    rig.clickAt(graph, graph.position(1, std::sqrt(0.2f)));
    CHECK(copy.isShowing());
    CHECK(copy.isEnabled());
    CHECK(copy.getBounds() == copyBounds);
    CHECK(rig.workspace.cursor() == SlotPosition{1, 1});
    CHECK(graph.selectedTarget() == curves[1].target);
    call("place_automation_note", R"({"track":2,"step":1,"targets":{"master.volume":90}})");
    call("place_automation_note", R"({"track":2,"step":21,"targets":{"master.volume":70}})");
    REQUIRE(curves.size() == 3);
    rig.clickButton("All Tracks");
    REQUIRE(curves.size() == 4);
    CHECK(curves[2].name != curves[3].name);
    const auto colour = curves[3].colour;
    rig.workspace.tapSlot({2, 3});
    rig.clickButton("All Tracks");
    REQUIRE(curves.size() == 1);
    CHECK(curves.front().colour == colour);
    CHECK(curves.front().points.front().slot == SlotPosition{2, 1});
    rig.workspace.tapSlot({1, 3});
    REQUIRE(curves.size() == 3);
    rig.workspace.tapSlot({3, 3});
    CHECK(curves.empty());
    rig.clickButton("All Tracks");
    REQUIRE(curves.size() == 4);
    rig.clickButton(curves[3].name);
    addPoint(graph.position(9, 0.5f));
    CHECK(rig.workspace.shownAutomation().at({2, 9}).changes.contains("master.volume"));
    CHECK_FALSE(rig.workspace.shownAutomation().at({1, 9}).changes.contains("master.volume"));
    call("undo", "{}");
    rig.clickButton(curves[1].name);
    for (int width : {1280, 960}) {
        rig.page.setSize(width, width * 5 / 8);
        rig.window.setSize(rig.page.getWidth(), rig.page.getHeight());
        const auto dot = graph.position(17, std::sqrt(0.95f));
        const auto slot = rig.grid.slotPlaces().header(17).getTopLeft();
        CHECK(rig.page.getLocalPoint(&graph, dot).x == doctest::Approx(rig.page.getLocalPoint(&rig.grid, slot).x));
        const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
        if (folder.isNotEmpty()) {
            const auto image = rig.page.createComponentSnapshot(rig.page.getLocalBounds());
            juce::FileOutputStream out(juce::File(folder).getChildFile("graph-" + juce::String(width) + ".png"));
            REQUIRE(out.setPosition(0));
            REQUIRE(out.truncate().wasOk());
            REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, out));
        }
    }
    call("undo", "{}");
    call("undo", "{}");
    call("set_automation_target", R"({"track":1,"step":25,"control":"track.2.volume","value":30})");
    CHECK(curves[1].points.back().fraction == doctest::Approx(std::sqrt(0.3)));
    CHECK(graph.selectedTarget() == curves[1].target);
    call("delete_automation_note", R"({"track":1,"step":25})");
    CHECK(curves[1].points.size() == 3);
    call("undo", "{}");
    CHECK(curves[1].points.size() == 4);
    call("set_automation_target", R"({"track":1,"step":1,"control":"instrument.1.pan","value":-50})");
    call("set_automation_target", R"({"track":1,"step":1,"control":"track.1.mute","value":"on"})");
    REQUIRE(curves.size() == 5);
    CHECK(curves.front().points.front().fraction == doctest::Approx(0.25));
    CHECK(curves[2].points.front().fraction == 1.0f);
    rig.clickButton("Next automation controls");
    rig.clickButton(curves.back().name);
    CHECK(graph.selectedTarget() == curves.back().target);
    rig.clickButton("Previous automation controls");
    rig.workspace.tapSlot({6, 3});
    CHECK(curves.empty());
    rig.workspace.tapSlot({1, 3});
    CHECK(curves.size() == 5);
    server.stop();
}

TEST_CASE("Automation graph and FX Shelf select the same control without writing a point")
{
    test::PageWithButtons rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    int request = 0;
    const auto call = [&](const char* tool, const char* args) {
        CAPTURE(tool);
        CAPTURE(args);
        const auto result = callTool(server.boundPort(), ++request, tool, args);
        REQUIRE(result["error"].isVoid());
        REQUIRE_FALSE(static_cast<bool>(result["result"]["isError"]));
        rig.deliverChanges();
        return result["result"]["structuredContent"];
    };
    call("set_view", R"({"view":"automation"})");
    call("set_write", R"({"enabled":false})");
    SUBCASE("a tab opens the shelf at its rack and slot and highlights the setting")
    {
        call("add_effect", R"({"rack":"group2","slot":7,"kind":"delay"})");
        call("add_effect", R"({"rack":"master","slot":3,"kind":"delay"})");
        call("place_automation_note", R"({"track":1,"step":1,"targets":{"effect.1.delay.repeats":45,
            "group.2.effect.7.delay.repeats":40,"master.effect.3.delay.repeats":30}})");
        rig.clickButton("Automation graph");
        auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
        REQUIRE(graph.curves().size() == 3);
        for (const auto& curve : graph.curves()) {
            const auto& key = curve.points.front().key;
            const auto place = key.starts_with("group") ? "Tracks 5-8 FX 7"
                             : key.starts_with("master") ? "Master 3" : "FX 1";
            rig.clickButton(curve.name);
            test::letTimeGoBy(1000);
            auto& box = test::find<mixer::SliderBox>(rig.page, juce::String(place) + " Delay Repeats");
            CHECK(box.isShowing());
            CHECK(box.hasKeyboardFocus(false));
            CHECK(rig.all<mixer::EffectShelf>().front()->isWhole(test::find<mixer::EffectCard>(rig.page, place)));
            CHECK(graph.selectedTarget() == curve.target);
        }
    }
    SUBCASE("a Flanger speed curve focuses the visible speed without changing Sync")
    {
        call("add_effect", R"({"rack":"tracks","slot":2,"kind":"flanger"})");
        call("place_automation_note", R"({"track":1,"step":1,"targets":{"effect.2.flanger.speed_hz":1.5}})");
        std::string_view expected = "speed_hz";
        SUBCASE("free speed") {}
        SUBCASE("synced speed")
        {
            call("set_effect_parameters", R"({"rack":"tracks","slot":2,"parameters":{"sync":true}})");
            expected = "speed_steps";
        }
        rig.clickButton("Automation graph");
        auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
        REQUIRE(graph.curves().size() == 1);
        const auto before = rig.app.editor.snapshot();
        rig.clickButton(graph.curves().front().name);
        test::letTimeGoBy(1000);
        auto& card = test::find<mixer::EffectCard>(rig.page, "FX 2");
        const auto boxes = card.boxes();
        const auto speed = std::ranges::find_if(boxes, [&](const auto& item) {
            return item.box.isShowing() && item.setting.id == expected;
        });
        REQUIRE(speed != boxes.end());
        CHECK(speed->box.hasKeyboardFocus(false));
        CHECK(graph.selectedTarget() == graph.curves().front().target);
        CHECK(rig.app.editor.snapshot() == before);
    }
    SUBCASE("All Tracks keeps a preview separate from another track's points")
    {
        call("place_automation_note", R"({"track":2,"step":1,"targets":{"effect.1.delay.repeats":45}})");
        call("set_view", R"({"view":"fx_shelf"})");
        rig.clickButton("Automation graph");
        auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
        REQUIRE(graph.curves().empty());
        rig.clickButton("All Tracks");
        REQUIRE(graph.curves().size() == 1);
        auto& box = test::find<mixer::SliderBox>(rig.page, "FX 1 Delay Repeats");
        rig.clickAt(box, box.getLocalBounds().toFloat().getCentre());
        REQUIRE(graph.curves().size() == 2);
        CHECK(graph.curves().front().points.front().slot == SlotPosition{2, 1});
        CHECK(graph.curves().back().points.empty());
        CHECK(graph.selectedCurve() == graph.curves().back().id());
        CHECK(graph.selectedCurve()->track == 1);
        rig.clickButton("All Tracks");
        CHECK(graph.curves().empty());
    }
    SUBCASE("a switch previews on press before its click")
    {
        call("set_view", R"({"view":"fx_shelf"})");
        rig.clickButton("Automation graph");
        auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
        auto& button = test::find(rig.page, "FX 1 Delay Ping-pong");
        const auto before = rig.app.editor.snapshot();
        const auto centre = button.getLocalBounds().toFloat().getCentre();
        rig.window.pressAt(button, centre, rig.time += 1000);
        rig.deliverChanges();
        REQUIRE(graph.curves().size() == 1);
        CHECK(graph.curves().front().points.empty());
        CHECK(graph.curves().front().path.front().y == (button.getToggleState() ? 1.0f : 0.0f));
        CHECK(rig.app.editor.snapshot() == before);
        rig.window.releaseAt(button, {-20, -20}, rig.time += 100);
    }
    SUBCASE("a press previews the current value until an edit creates a point")
    {
        call("set_view", R"({"view":"fx_shelf"})");
        rig.clickButton("Automation graph");
        auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
        auto& box = test::find<mixer::SliderBox>(rig.page, "FX 1 Delay Repeats");
        const auto before = rig.app.editor.snapshot();
        const auto undo = rig.app.editor.undoStepNumber();
        const auto centre = box.getLocalBounds().toFloat().getCentre();
        rig.clickAt(box, centre);
        const auto& lines = graph.curves();
        REQUIRE(lines.size() == 1);
        CHECK(lines.front().points.empty());
        const auto fraction = static_cast<float>(box.getValue() / box.getMaximum());
        CHECK(lines.front().path == std::vector<juce::Point<float>>{{0, fraction}, {stepCount, fraction}});
        CHECK(graph.selectedTarget() == lines.front().target);
        auto& tab = test::find(graph, lines.front().name);
        CHECK(tab.isShowing());
        CHECK(tab.findColour(juce::TextButton::buttonColourId) == lines.front().colour);
        const auto image = graph.createComponentSnapshot(graph.getLocalBounds());
        const auto atLine = graph.position(12.5f, fraction).roundToInt();
        CHECK(image.getPixelAt(atLine.x, atLine.y) == lines.front().colour);
        CHECK(rig.app.editor.snapshot() == before);
        CHECK(rig.app.editor.undoStepNumber() == undo);
        CHECK(rig.workspace.shownAutomation().empty());
        SUBCASE("double click")
        {
            const auto at = graph.position(8, 0.5f);
            rig.window.clickAt(graph, at, rig.time += 1000);
            rig.window.clickAt(graph, at, rig.time += 100);
            rig.deliverChanges();
            const auto note = call("get_automation_note", R"({"track":1,"step":8})");
            CHECK(static_cast<int>(note["targets"]["effect.1.delay.repeats"]) == 45);
        }
        SUBCASE("Write drag")
        {
            call("set_write", R"({"enabled":true})");
            rig.window.pressAt(box, centre, rig.time += 1000);
            const auto moved = centre.translated(35, -35);
            rig.window.dragTo(box, moved, rig.time += 100);
            rig.window.releaseAt(box, moved, rig.time += 100);
            rig.deliverChanges();
            const auto note = call("get_automation_note", R"({"track":1,"step":4})");
            CHECK(static_cast<int>(note["targets"]["effect.1.delay.repeats"]) == box.amount());
        }
        REQUIRE(lines.size() == 1);
        REQUIRE(lines.front().points.size() == 1);
        CHECK(lines.front().points.front().key == "effect.1.delay.repeats");
        call("undo", "{}");
        CHECK(rig.workspace.shownAutomation().empty());
    }
    server.stop();
}

TEST_CASE("Sound picker and editor return to the playing keys with the chosen instrument")
{
    test::PageWithButtons rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    int request = 0;
    const auto call = [&](const char* tool, const char* args) {
        const auto result = callTool(server.boundPort(), ++request, tool, args);
        REQUIRE(result["error"].isVoid());
        REQUIRE_FALSE(static_cast<bool>(result["result"]["isError"]));
        rig.deliverChanges();
    };
    const auto picker = [&] { return test::find<juce::Component>(rig.page, "Sounds").isShowing(); };
    call("create_instrument", R"({"name":"Second","select":false})");
    call("load_preset", R"({"source":"factory","folder":"Kick","name":"Iron Heel","instrument":1})");
    SUBCASE("The playing header follows the same preset changes as the picker")
    {
        rig.clickButton("Sound: Iron Heel");
        REQUIRE(picker());
        call("set_instrument_params", R"({"instrument":1,"sound_volume":0})");
        REQUIRE(test::find(rig.page, "Sound: Iron Heel (changed)").isShowing());
        rig.clickButton("Piano");
        CHECK(test::find(rig.page, "Sound: Iron Heel (changed)").isShowing());
        call("undo", "{}");
        CHECK(test::find(rig.page, "Sound: Iron Heel").isShowing());
    }
    SUBCASE("Sound opens the picker from the shelf and the editor")
    {
        call("set_view", R"({"view":"fx_shelf"})");
        rig.clickButton("Instrument Edit");
        REQUIRE(picker());
        rig.clickPickerEdit();
        REQUIRE_FALSE(picker());
        auto& editor = test::find<juce::Component>(rig.page, "Edit instrument");
        REQUIRE(test::find<juce::Component>(editor, "Controls").isShowing());
        rig.clickButton("Instrument Edit");
        CHECK(picker());
    }
    SUBCASE("Return by name or Piano")
    {
        call("set_write", R"({"enabled":false})");
        for (const juce::String mode : {"Piano", "Keytar", "Pads", "Computer keys"}) {
            CAPTURE(mode.toStdString());
            rig.clickButton(mode);
            for (const juce::String leave : {"Sound: Second", "Piano"}) {
                call("select_instrument", R"({"instrument":1})");
                if (mode == "Pads")
                    rig.clickButton("Pad 1");
                rig.clickButton("Instrument Edit");
                REQUIRE(picker());
                rig.clickPickerEdit();
                call("select_instrument", R"({"instrument":2})");
                if (leave != "Piano") {
                    rig.clickButton("Sound: Second");
                    REQUIRE(picker());
                }
                rig.clickButton(leave);
                REQUIRE_FALSE(rig.isPanelOpen());
                CHECK(test::find(rig.page, mode).getToggleState());
                CHECK(rig.workspace.instrumentForEditing().value() == 2);
            }
            if (mode != "Piano")
                rig.clickButton(mode);
        }
    }
    server.stop();
}

TEST_CASE("Piano plays the instrument selected in Instrument Edit with or without FX Shelf")
{
    test::PageWithButtons rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    int request = 0;
    const auto call = [&](const char* tool, const char* args) {
        CAPTURE(tool);
        CAPTURE(args);
        const auto result = callTool(server.boundPort(), ++request, tool, args);
        REQUIRE(result["error"].isVoid());
        REQUIRE_FALSE(static_cast<bool>(result["result"]["isError"]));
        rig.deliverChanges();
    };
    for (int i = 2; i <= 6; ++i)
        call("create_instrument", "{}");
    call("set_instrument_params", R"({"instrument":4,"sound_volume":0})");
    call("select_track", R"({"track":4})");
    call("select_instrument", R"({"instrument":4})");
    SUBCASE("Choose before opening the editor")
    {
        call("select_instrument", R"({"instrument":6})");
        rig.clickButton("Instrument Edit");
        REQUIRE(rig.workspace.instrumentForEditing().value() == 6);
        rig.clickButton("Piano");
    }
    SUBCASE("Choose in the editor")
    {
        call("set_view", R"({"view":"instruments"})");
        call("select_instrument", R"({"instrument":6})");
        REQUIRE(rig.workspace.instrumentForEditing().value() == 6);
        SUBCASE("Piano button") { rig.clickButton("Piano"); }
        SUBCASE("Picker Close")
        {
            rig.clickButton("Close");
            const auto state = callTool(server.boundPort(), ++request, "get_view_state");
            CHECK(state["result"]["structuredContent"]["activeView"] == "piano");
            const auto list = callTool(server.boundPort(), ++request, "list_instruments");
            CHECK(static_cast<int>(list["result"]["structuredContent"]["selectedInstrument"]) == 6);
        }
        SUBCASE("Piano over MCP") { call("set_view", R"({"view":"piano"})"); }
        SUBCASE("FX Shelf then Piano")
        {
            rig.clickButton("FX Shelf");
            CHECK(rig.workspace.instrument().value() == 6);
            rig.clickButton("Piano");
        }
    }
    CHECK(rig.workspace.instrument().value() == 6);
    rig.workspace.setWriting(false);
    auto& keys = test::find<Piano>(rig.page, "Piano keys");
    keys.touch(0, Pitch{60});
    CHECK(rig.process(2048) > 0.0001f);
    keys.lift(0);
}

TEST_CASE("Automation graph keeps the outgoing Glide when a break in another row skips a point")
{
    test::PageWithButtons rig;
    REQUIRE(rig.workspace.change(addColumn(1)));
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    int request = 0;
    const auto call = [&](const char* tool, const char* args) {
        CAPTURE(tool);
        const auto result = callTool(server.boundPort(), ++request, tool, args);
        REQUIRE(result["error"].isVoid());
        REQUIRE_FALSE(static_cast<bool>(result["result"]["isError"]));
        rig.deliverChanges();
    };
    call("set_slot_marker", R"({"patternId":1,"track":0,"step":16,"kind":"break"})");
    call("place_automation_note", R"({"place":0,"track":1,"step":8,"targets":{"track.1.volume":20}})");
    call("place_automation_note", R"({"place":1,"track":1,"step":8,"glide":true,"targets":{"track.1.volume":80}})");
    call("set_view", R"({"view":"automation"})");
    rig.clickButton("Automation graph");
    auto& graph = test::find<AutomationGraph>(rig.page, "Automation curves");
    REQUIRE(graph.curves().size() == 1);
    const auto& before = graph.curves().front().path;
    REQUIRE_FALSE(before.empty());
    const auto atBreak = before.back().y;
    REQUIRE(atBreak > before.front().y);

    call("place_automation_note", R"({"place":0,"track":1,"step":24,"targets":{"track.1.volume":90}})");
    REQUIRE(graph.curves().size() == 1);
    const auto& curve = graph.curves().front();
    REQUIRE(curve.points.size() == 2);
    CHECK(curve.points.back().slot.step == 24);
    CHECK(std::ranges::find(curve.path, juce::Point<float>{16, atBreak}) != curve.path.end());
    CHECK(curve.path.back().y == curve.points.back().fraction);

    call("play", R"({"fromStart":true})");
    rig.runSteps(16);
    const auto volume = automated::numberOf(*ControlName::from("track.1.volume")).value();
    const auto heard = rig.app.engine.heardValues().at(volume);
    REQUIRE(heard);
    CHECK(*heard == doctest::Approx(50).epsilon(0.002));
    call("stop", "{}");
    server.stop();
}
