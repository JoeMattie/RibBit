// End-to-end localhost HTTP, message-thread marshalling, tool execution, conflict, lifecycle, and stdio bridge tests.

#include "../Messages.h"
#include "../controls/Rig.h"
#include "../files/DiskWithOthers.h"
#include "app.h"
#include "files/LastFolders.h"
#include "files/Paths.h"
#include "files/SynthRules.h"
#include "mcp/McpServer.h"
#include "mcp/McpStdioBridge.h"
#include "songfile/format/SongText.h"
#include "synth/instruments/ControlTable.h"

#include <doctest/doctest.h>

#include <future>
#include <sstream>
#include <thread>

using namespace iconsequence;
using namespace iconsequence::mcp;

namespace {

struct RawHttpReply {
    int statusCode = 0;
    std::map<juce::String, juce::String> headers;
    juce::String body;
};

// Runs a raw HTTP request on a background thread while pumping the JUCE message loop on the test (message) thread,
// so server-side MessageManager::callAsync marshalling runs just as it does in the live desktop app.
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
        for (int i = 1; i < lines.size(); ++i) {
            const auto colon = lines[i].indexOfChar(':');
            if (colon > 0)
                reply.headers[lines[i].substring(0, colon).trim().toLowerCase()] = lines[i].substring(colon + 1).trim();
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

RawHttpReply postMcp(int port, const juce::String& jsonBody, const juce::String& host = {},
                     const juce::String& origin = {}, const juce::String& sessionId = {})
{
    const auto utf8 = jsonBody.toStdString();
    const auto effectiveHost = host.isNotEmpty() ? host : ("127.0.0.1:" + juce::String(port));
    std::string req = "POST /mcp HTTP/1.1\r\n"
                      "Host: " +
                      effectiveHost.toStdString() +
                      "\r\n"
                      "Content-Type: application/json\r\n"
                      "Accept: application/json\r\n";
    if (origin.isNotEmpty())
        req += "Origin: " + origin.toStdString() + "\r\n";
    if (sessionId.isNotEmpty())
        req += "Mcp-Session-Id: " + sessionId.toStdString() + "\r\n";
    req += "Content-Length: " + std::to_string(utf8.size()) + "\r\nConnection: close\r\n\r\n" + utf8;
    return sendHttpWhilePumping(port, req);
}

juce::var callToolJson(int port, int id, const juce::String& toolName, const juce::String& argsJson = "{}")
{
    const juce::String payload = R"({"jsonrpc":"2.0","id":)" + juce::String(id) +
                                 R"(,"method":"tools/call","params":{"name":")" + toolName + R"(","arguments":)" +
                                 argsJson + R"(}})";
    const auto reply = postMcp(port, payload);
    REQUIRE(reply.statusCode == 200);
    juce::var parsed;
    REQUIRE(juce::JSON::parse(reply.body, parsed).wasOk());
    return parsed;
}

juce::String jsonPathArg(const juce::File& file, const juce::String& extraFields = {})
{
    const auto escaped = file.getFullPathName().replace("\\", "\\\\");
    return R"({"path":")" + escaped + R"(")" + (extraFields.isNotEmpty() ? "," + extraFields : juce::String{}) + "}";
}

// Real FileSongKeeper + SongDesk harness in a dedicated temporary folder for testing real save/open/Song B invariants.
struct RealMcpRig {
    RealMcpRig() : root(makeTempRoot()), folders(makeFolders(root)), model(makeSettings(), makeSongFiles())
    {
        desk.start();
        REQUIRE(waitUntil([this] { return desk.canChangeSongs() && !desk.isLookingAtDisk(); }));
    }

    ~RealMcpRig()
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
                             .getChildFile("ribbit-mcp-real-" + juce::Uuid().toString());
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

TEST_CASE("MCP server binds strictly to 127.0.0.1, rejects non-localhost Host/Origin, and restarts cleanly")
{
    test::Rig rig;
    auto& server = rig.model.mcp();

    CHECK_FALSE(server.status().isRunning());
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();
    REQUIRE(port > 0);
    CHECK(server.boundAddress() == "127.0.0.1");
    CHECK(server.status().kind == McpStatusKind::running);
    CHECK(server.status().endpointUrl() == "http://127.0.0.1:" + juce::String(port) + "/mcp");

    // Non-localhost Host header is refused with 403.
    const auto badHost = postMcp(port, R"({"jsonrpc":"2.0","id":1,"method":"ping"})", "evil.example.com");
    CHECK(badHost.statusCode == 403);

    // Non-localhost Origin header is refused with 403.
    const auto badOrigin = postMcp(port, R"({"jsonrpc":"2.0","id":1,"method":"ping"})", {}, "https://evil.example.com");
    CHECK(badOrigin.statusCode == 403);

    // Unknown path returns 404, GET /mcp returns 405, DELETE /mcp returns 204.
    const auto notFound = sendHttpWhilePumping(port, "POST /wrong HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) +
                                                         "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    CHECK(notFound.statusCode == 404);
    const auto getNotAllowed = sendHttpWhilePumping(
        port, "GET /mcp HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nConnection: close\r\n\r\n");
    CHECK(getNotAllowed.statusCode == 405);
    const auto deleteSession = sendHttpWhilePumping(
        port, "DELETE /mcp HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nConnection: close\r\n\r\n");
    CHECK(deleteSession.statusCode == 204);

    // Clean stop and restart cycle.
    server.stop();
    CHECK(server.status().kind == McpStatusKind::stopped);
    CHECK(server.boundPort() == 0);

    REQUIRE(server.startOnPort(0));
    CHECK(server.status().isRunning());
    CHECK(server.boundAddress() == "127.0.0.1");
    server.stop();
    CHECK_FALSE(server.status().isRunning());
}

TEST_CASE("MCP server reports port conflict cleanly when another listener occupies the port")
{
    juce::StreamingSocket blocker;
    REQUIRE(blocker.createListener(0, "127.0.0.1"));
    const int takenPort = blocker.getBoundPort();
    REQUIRE(takenPort > 0);

    test::Rig rig;
    auto& server = rig.model.mcp();
    CHECK_FALSE(server.startOnPort(takenPort));
    CHECK(server.status().kind == McpStatusKind::portConflict);
    CHECK(server.status().message.contains(juce::String(takenPort)));
    CHECK_FALSE(server.status().isRunning());

    blocker.close();
}

TEST_CASE(
    "MCP server handles Streamable HTTP handshake, inspection tools, transport controls, song lifecycle, and undo/redo")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // 1. Initialize handshake + notification
    {
        const auto initReply = postMcp(
            port,
            R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-03-26","capabilities":{},"clientInfo":{"name":"test","version":"1.0"}}})");
        REQUIRE(initReply.statusCode == 200);
        CHECK(initReply.headers.contains("mcp-session-id"));
        const auto sessionId = initReply.headers.at("mcp-session-id");
        CHECK(sessionId.isNotEmpty());

        juce::var initJson;
        REQUIRE(juce::JSON::parse(initReply.body, initJson).wasOk());
        CHECK(initJson["result"]["serverInfo"]["name"] == "RibBit");
        CHECK(initJson["result"]["protocolVersion"] == "2025-03-26");

        const auto notifReply =
            postMcp(port, R"({"jsonrpc":"2.0","method":"notifications/initialized"})", {}, {}, sessionId);
        CHECK(notifReply.statusCode == 202);
    }

    // 2. tools/list over HTTP
    {
        const auto listReply = postMcp(port, R"({"jsonrpc":"2.0","id":2,"method":"tools/list"})");
        REQUIRE(listReply.statusCode == 200);
        juce::var listJson;
        REQUIRE(juce::JSON::parse(listReply.body, listJson).wasOk());
        CHECK(listJson["result"]["tools"].size() >= 18);
    }

    // 3. Inspection tools
    {
        const auto state = callToolJson(port, 3, "get_song_state");
        CHECK_FALSE(static_cast<bool>(state["result"]["isError"]));
        const auto sc = state["result"]["structuredContent"];
        CHECK(static_cast<int>(sc["tempo"]) == rig.app.editor.song().tempo.value());
        CHECK(static_cast<int>(sc["instrumentCount"]) == static_cast<int>(rig.app.editor.song().instruments.size()));
        CHECK(static_cast<int>(sc["patternCount"]) == static_cast<int>(rig.app.editor.song().patterns.size()));

        const auto tracks = callToolJson(port, 4, "list_tracks");
        CHECK(tracks["result"]["structuredContent"]["tracks"].size() == trackCount);
        CHECK(tracks["result"]["structuredContent"]["groups"].size() == rowCount);

        const auto patterns = callToolJson(port, 5, "list_patterns");
        CHECK(patterns["result"]["structuredContent"]["patterns"].size() ==
              static_cast<int>(rig.app.editor.song().patterns.size()));
        CHECK(patterns["result"]["structuredContent"]["order"].size() ==
              static_cast<int>(rig.app.editor.song().order.size()));

        const auto instruments = callToolJson(port, 6, "list_instruments");
        CHECK(instruments["result"]["structuredContent"]["instruments"].size() ==
              static_cast<int>(rig.app.editor.song().instruments.size()));

        const auto effects = callToolJson(port, 7, "list_effects");
        CHECK(effects["result"]["structuredContent"]["effects"].size() >= 2); // FX 1 Delay + Master 1 EQ

        const auto transport = callToolJson(port, 8, "get_transport");
        CHECK_FALSE(static_cast<bool>(transport["result"]["structuredContent"]["playing"]));
    }

    // 4. Transport & song mutations through RibBit Workspace/Editor/Undo stack
    {
        const auto setTempoRes = callToolJson(port, 10, "set_tempo", R"({"tempo":142})");
        CHECK(static_cast<int>(setTempoRes["result"]["structuredContent"]["tempo"]) == 142);
        CHECK(rig.app.editor.song().tempo.value() == 142);
        CHECK(rig.app.editor.canUndo());

        const auto setShuffleRes = callToolJson(port, 11, "set_shuffle", R"({"shuffle":35})");
        CHECK(static_cast<int>(setShuffleRes["result"]["structuredContent"]["shuffle"]) == 35);
        CHECK(rig.app.editor.song().shuffle.value() == 35);

        const auto undoRes = callToolJson(port, 12, "undo");
        CHECK(static_cast<bool>(undoRes["result"]["structuredContent"]["undone"]));
        CHECK(rig.app.editor.song().shuffle.value() == 0);
        CHECK(rig.app.editor.song().tempo.value() == 142);

        const auto redoRes = callToolJson(port, 13, "redo");
        CHECK(static_cast<bool>(redoRes["result"]["structuredContent"]["redone"]));
        CHECK(rig.app.editor.song().shuffle.value() == 35);

        const auto playRes = callToolJson(port, 14, "play");
        CHECK(static_cast<bool>(playRes["result"]["structuredContent"]["playing"]));
        CHECK(rig.app.workspace.isPlaying());

        const auto loopRes = callToolJson(port, 15, "set_loop", R"({"enabled":true})");
        CHECK(static_cast<bool>(loopRes["result"]["structuredContent"]["loop"]));
        CHECK(rig.app.workspace.isLooping());

        const auto halfRes = callToolJson(port, 16, "set_half_speed", R"({"enabled":true})");
        CHECK(static_cast<bool>(halfRes["result"]["structuredContent"]["halfSpeed"]));
        CHECK(rig.app.workspace.isAtHalfSpeed());

        const auto metroRes = callToolJson(port, 17, "set_metronome", R"({"enabled":true})");
        CHECK(static_cast<bool>(metroRes["result"]["structuredContent"]["metronome"]));
        CHECK(rig.app.workspace.isMetronomeOn());

        const auto stopRes = callToolJson(port, 18, "stop");
        CHECK_FALSE(static_cast<bool>(stopRes["result"]["structuredContent"]["playing"]));
        CHECK_FALSE(rig.app.workspace.isPlaying());
    }

    // 5. Invalid inputs & unknown tools return JSON-RPC -32602 errors
    {
        const auto badTempo = callToolJson(port, 20, "set_tempo", R"({"tempo":999})");
        CHECK(static_cast<int>(badTempo["error"]["code"]) == invalidParamsCode);
        CHECK(rig.app.editor.song().tempo.value() == 142);

        const auto wrongType = callToolJson(port, 21, "set_loop", R"({"enabled":"yes"})");
        CHECK(static_cast<int>(wrongType["error"]["code"]) == invalidParamsCode);

        const auto unknownTool = callToolJson(port, 22, "does_not_exist");
        CHECK(static_cast<int>(unknownTool["error"]["code"]) == invalidParamsCode);
    }

    // 6. Basic save_song / new_song / open_song round-trip on headless Rig
    {
        const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                 .getChildFile("ribbit-mcp-test-" + juce::Uuid().toString());
        REQUIRE(tempDir.createDirectory().wasOk());
        const auto roundtripFile = tempDir.getChildFile("mcp-roundtrip.rib");

        const auto saveRes = callToolJson(port, 30, "save_song", jsonPathArg(roundtripFile));
        CHECK_FALSE(static_cast<bool>(saveRes["result"]["isError"]));
        CHECK(roundtripFile.existsAsFile());

        const auto forcedNew = callToolJson(port, 33, "new_song", R"({"force":true,"name":"Fresh"})");
        CHECK_FALSE(static_cast<bool>(forcedNew["result"]["isError"]));
        CHECK(rig.app.editor.song().tempo.value() == 120);
        CHECK(rig.app.editor.song().name == "Fresh");

        // Saving a brand-new song without a path returns an actionable tool error (never opens a modal dialog).
        const auto noPathSave = callToolJson(port, 34, "save_song");
        CHECK(static_cast<bool>(noPathSave["result"]["isError"]));

        // Reopen the saved song and verify tempo 142 and shuffle 35 return.
        const auto openRes = callToolJson(port, 35, "open_song", jsonPathArg(roundtripFile, R"("force":true)"));
        CHECK_FALSE(static_cast<bool>(openRes["result"]["isError"]));
        CHECK(rig.app.editor.song().tempo.value() == 142);
        CHECK(rig.app.editor.song().shuffle.value() == 35);

        tempDir.deleteRecursively();
    }

    // 7. Stdio bridge forwards JSON-RPC lines cleanly to the live HTTP server
    {
        auto bridgeFuture = std::async(std::launch::async, [port]() {
            std::istringstream in(
                "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-03-"
                "26\",\"capabilities\":{},\"clientInfo\":{\"name\":\"stdio-test\",\"version\":\"1\"}}}\n"
                "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n"
                "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/"
                "call\",\"params\":{\"name\":\"get_transport\",\"arguments\":{}}}\n");
            std::ostringstream out;
            const int code = runStdioBridge(port, in, out);
            return std::pair{code, out.str()};
        });

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (bridgeFuture.wait_for(std::chrono::milliseconds(5)) != std::future_status::ready) {
            test::deliverMessages();
            if (std::chrono::steady_clock::now() > deadline)
                FAIL("Timed out waiting for stdio bridge");
        }
        const auto [exitCode, stdoutText] = bridgeFuture.get();
        CHECK(exitCode == 0);
        const auto lines = juce::StringArray::fromLines(juce::String(stdoutText).trim());
        REQUIRE(lines.size() == 2); // initialize + get_transport (notification produces no line)
        juce::var first, second;
        REQUIRE(juce::JSON::parse(lines[0], first).wasOk());
        REQUIRE(juce::JSON::parse(lines[1], second).wasOk());
        CHECK(first["result"]["serverInfo"]["name"] == "RibBit");
        CHECK(static_cast<int>(second["result"]["structuredContent"]["tempo"]) == 142);
    }

    server.stop();
}

TEST_CASE("MCP save_song and open_song enforce .rib extension, no-clobber overwrite guard, and Song B protection")
{
    RealMcpRig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto alphaFile = rig.folders.songs.getChildFile("alpha.rib");
    const auto betaFile = rig.folders.songs.getChildFile("beta.rib");
    const auto existingOther = rig.folders.songs.getChildFile("existing-other.rib");
    const auto nonRibFile = rig.folders.songs.getChildFile("notes.txt");

    // Save initial Song A to alpha.rib.
    REQUIRE(callToolJson(port, 1, "set_tempo", R"({"tempo":128})")["error"].isVoid());
    const auto saveAlpha = callToolJson(port, 2, "save_song", jsonPathArg(alphaFile));
    CHECK_FALSE(static_cast<bool>(saveAlpha["result"]["isError"]));
    CHECK(alphaFile.existsAsFile());
    CHECK(rig.desk.file().getFileName() == "alpha.rib");
    CHECK_FALSE(rig.desk.hasUnsavedChanges());

    // Non-.rib extension is refused and never written.
    const auto badExt = callToolJson(port, 3, "save_song", jsonPathArg(nonRibFile));
    CHECK(static_cast<bool>(badExt["result"]["isError"]));
    CHECK_FALSE(nonRibFile.existsAsFile());

    // Existing unrelated .rib file is never silently overwritten when it is not the currently open song.
    REQUIRE(existingOther.replaceWithText("sentinel-do-not-clobber"));
    const auto clobberAttempt = callToolJson(port, 4, "save_song", jsonPathArg(existingOther));
    CHECK(static_cast<bool>(clobberAttempt["result"]["isError"]));
    CHECK(existingOther.loadFileAsString() == "sentinel-do-not-clobber");

    // Open beta.rib in Song B, then switch back to Song A.
    rig.desk.show(WhichSong::b);
    REQUIRE(callToolJson(port, 5, "set_tempo", R"({"tempo":104})")["error"].isVoid());
    const auto saveBeta = callToolJson(port, 6, "save_song", jsonPathArg(betaFile));
    CHECK_FALSE(static_cast<bool>(saveBeta["result"]["isError"]));
    const auto betaOriginalContent = betaFile.loadFileAsString();

    rig.desk.show(WhichSong::a);
    REQUIRE(rig.desk.file().getFileName() == "alpha.rib");

    // Song A cannot save over Song B's open file, nor open Song B's open file.
    const auto saveOverB = callToolJson(port, 7, "save_song", jsonPathArg(betaFile));
    CHECK(static_cast<bool>(saveOverB["result"]["isError"]));
    CHECK(betaFile.loadFileAsString() == betaOriginalContent);

    const auto openBInA = callToolJson(port, 8, "open_song", jsonPathArg(betaFile, R"("force":true)"));
    CHECK(static_cast<bool>(openBInA["result"]["isError"]));
    CHECK(rig.desk.file().getFileName() == "alpha.rib");

    // Editing Song A and calling save_song with no path saves in place to alpha.rib cleanly.
    REQUIRE(callToolJson(port, 9, "set_tempo", R"({"tempo":136})")["error"].isVoid());
    CHECK(rig.desk.hasUnsavedChanges());
    const auto saveInPlace = callToolJson(port, 10, "save_song");
    CHECK_FALSE(static_cast<bool>(saveInPlace["result"]["isError"]));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(alphaFile.loadFileAsString().contains("136"));

    server.stop();
}

TEST_CASE("MCP open_song and save_song preserve keepOriginal and ReadReport protections")
{
    RealMcpRig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Build a valid .rib song with an unknown top-level field so songFromText sets report.keepOriginalSong() +
    // losesParts.
    const auto baseText = songToText(rig.app.editor.song(), soundRulesOf(controlTable()));
    REQUIRE(baseText);
    const auto orderPos = baseText.value().find("\"order\":");
    REQUIRE(orderPos != std::string::npos);
    std::string protectedText = baseText.value();
    protectedText.insert(orderPos, R"("later":{"a":1},)");

    const auto protectedFile = rig.folders.songs.getChildFile("protected.rib");
    const auto distinctCopy = rig.folders.songs.getChildFile("protected-copy.rib");
    REQUIRE(protectedFile.replaceWithData(protectedText.data(), protectedText.size()));
    const auto originalProtectedBytes = protectedFile.loadFileAsString();

    const auto opened = callToolJson(port, 1, "open_song", jsonPathArg(protectedFile, R"("force":true)"));
    CHECK_FALSE(static_cast<bool>(opened["result"]["isError"]));
    CHECK(rig.desk.needsOtherFile());

    // Saving without a path must refuse and leave keepOriginal + original file intact.
    REQUIRE(callToolJson(port, 2, "set_tempo", R"({"tempo":155})")["error"].isVoid());
    const auto saveInPlace = callToolJson(port, 3, "save_song");
    CHECK(static_cast<bool>(saveInPlace["result"]["isError"]));
    CHECK(rig.desk.needsOtherFile());
    CHECK(protectedFile.loadFileAsString() == originalProtectedBytes);

    // Explicitly passing the protected original path must also refuse.
    const auto saveSamePath = callToolJson(port, 4, "save_song", jsonPathArg(protectedFile));
    CHECK(static_cast<bool>(saveSamePath["result"]["isError"]));
    CHECK(rig.desk.needsOtherFile());
    CHECK(protectedFile.loadFileAsString() == originalProtectedBytes);

    // Saving to a distinct new .rib path succeeds while leaving the protected original untouched.
    const auto saveDistinct = callToolJson(port, 5, "save_song", jsonPathArg(distinctCopy));
    CHECK_FALSE(static_cast<bool>(saveDistinct["result"]["isError"]));
    CHECK(distinctCopy.existsAsFile());
    CHECK(distinctCopy.loadFileAsString().contains("155"));
    CHECK(protectedFile.loadFileAsString() == originalProtectedBytes);

    server.stop();
}

TEST_CASE(
    "MCP refuses song operations during active UI save and clears hasUnsavedChanges after normal SongDesk::save()")
{
    RealMcpRig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto songAFile = rig.folders.songs.getChildFile("live-save.rib");
    const auto otherFile = rig.folders.songs.getChildFile("other-song.rib");
    const auto initialText = songToText(rig.app.editor.song(), soundRulesOf(controlTable()));
    REQUIRE(initialText);
    REQUIRE(otherFile.replaceWithText(juce::String::fromUTF8(initialText.value().c_str())));

    // Bind Song A to songAFile first.
    REQUIRE_FALSE(static_cast<bool>(callToolJson(port, 1, "save_song", jsonPathArg(songAFile))["result"]["isError"]));

    // Edit tempo: unsaved changes are reported and new_song/open_song without force refuse.
    REQUIRE(callToolJson(port, 2, "set_tempo", R"({"tempo":148})")["error"].isVoid());
    const auto dirtyState = callToolJson(port, 3, "get_song_state");
    CHECK(static_cast<bool>(dirtyState["result"]["structuredContent"]["hasUnsavedChanges"]));
    CHECK(static_cast<bool>(callToolJson(port, 4, "new_song")["result"]["isError"]));
    CHECK(static_cast<bool>(callToolJson(port, 5, "open_song", jsonPathArg(otherFile))["result"]["isError"]));

    // Start a real normal UI SongDesk::save() and pause its FileSongKeeper worker mid-save.
    {
        test::Hold hold(rig.keeperDisk, rig.keeperDisk.resolved(pathTo(rig.folders.songs)));
        rig.desk.save();
        REQUIRE(rig.waitUntil([&] { return rig.desk.isSaving() && hold.isHeld(); }));

        // All direct MCP song mutations must refuse while a background save is in flight.
        CHECK(static_cast<bool>(callToolJson(port, 6, "save_song")["result"]["isError"]));
        CHECK(static_cast<bool>(callToolJson(port, 7, "new_song", R"({"force":true})")["result"]["isError"]));
        CHECK(static_cast<bool>(
            callToolJson(port, 8, "open_song", jsonPathArg(otherFile, R"("force":true)"))["result"]["isError"]));

        hold.letGo();
    }

    // Wait for the normal UI save to finish.
    REQUIRE(rig.waitUntil([&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));

    // Confirm SongDesk::save() does not call editor.markSaved(), yet MCP uses the authoritative SongDesk dirty state.
    CHECK(rig.app.editor.hasUnsavedChanges());
    const auto cleanState = callToolJson(port, 9, "get_song_state");
    CHECK_FALSE(static_cast<bool>(cleanState["result"]["structuredContent"]["hasUnsavedChanges"]));

    // Both open_song and new_song now succeed without force: true.
    const auto openedClean = callToolJson(port, 10, "open_song", jsonPathArg(otherFile));
    CHECK_FALSE(static_cast<bool>(openedClean["result"]["isError"]));
    const auto newClean = callToolJson(port, 11, "new_song");
    CHECK_FALSE(static_cast<bool>(newClean["result"]["isError"]));

    server.stop();
}
