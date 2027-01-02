// Focused Mac tests for Phase 2 MCP Pattern Grid and Note Grid reading, editing, validation, live updates, and Undo/Redo.

#include "../Messages.h"
#include "../controls/Rig.h"
#include "app.h"
#include "core/edit/InstrumentCommands.h"
#include "mcp/McpDomains.h"
#include "mcp/McpRegistry.h"
#include "mcp/McpServer.h"

#include <doctest/doctest.h>

#include <future>

using namespace iconsequence;
using namespace iconsequence::mcp;

namespace {

struct RawHttpReply {
    int statusCode = 0;
    juce::String body;
};

RawHttpReply postMcpWhilePumping(int port, const juce::String& jsonBody)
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

juce::var callTool(int port, int id, const juce::String& toolName, const juce::String& argsJson = "{}")
{
    const juce::String payload = R"({"jsonrpc":"2.0","id":)" + juce::String(id) +
                                 R"(,"method":"tools/call","params":{"name":")" + toolName + R"(","arguments":)" +
                                 argsJson + R"(}})";
    const auto reply = postMcpWhilePumping(port, payload);
    REQUIRE(reply.statusCode == 200);
    juce::var parsed;
    REQUIRE(juce::JSON::parse(reply.body, parsed).wasOk());
    return parsed;
}

juce::var requireToolOk(int port, int id, const juce::String& toolName, const juce::String& argsJson = "{}")
{
    const auto res = callTool(port, id, toolName, argsJson);
    CAPTURE(toolName);
    CAPTURE(argsJson);
    CAPTURE(juce::JSON::toString(res, true));
    REQUIRE(res["error"].isVoid());
    REQUIRE_FALSE(static_cast<bool>(res["result"]["isError"]));
    return res["result"]["structuredContent"];
}

struct ChangeCounter final : juce::ChangeListener {
    explicit ChangeCounter(juce::ChangeBroadcaster& broadcaster) : source(broadcaster) { source.addChangeListener(this); }
    ~ChangeCounter() override { source.removeChangeListener(this); }

    void changeListenerCallback(juce::ChangeBroadcaster*) override { ++count; }

    juce::ChangeBroadcaster& source;
    int count = 0;
};

void addExtraInstruments(test::Rig& rig)
{
    // Add instrument 2 (melodic lead) and instrument 3 (drum) so instrument assignment & drum-transpose tests work.
    Instrument lead;
    lead.name = "Lead 2";
    lead.isDrum = false;
    REQUIRE(rig.app.workspace.change(addInstrument(std::move(lead))));

    Instrument drum;
    drum.name = "Kick Drum";
    drum.isDrum = true;
    REQUIRE(rig.app.workspace.change(addInstrument(std::move(drum))));
}

} // namespace

TEST_CASE("MCP registry exposes all Phase 2 Pattern Grid and Note Grid tools with valid schemas")
{
    ToolRegistry registry;
    registerAllDomains(registry);

    const std::vector<juce::String> expectedGridTools{
        // Note Grid
        "get_pattern_notes",
        "set_note",
        "edit_note",
        "delete_note",
        "set_slot_marker",
        "transpose_notes",
        "rotate_notes",
        "reverse_notes",
        "clear_notes",
        "batch_edit_notes",
        // Pattern Grid
        "get_pattern_grid",
        "set_pattern_cell",
        "clear_pattern_cell",
        "clear_pattern_region",
        "set_end_mark",
        "clone_pattern",
        "repeat_pattern_region",
        "copy_pattern_region",
        "paste_pattern_region",
        "rotate_pattern_region",
        "reverse_pattern_region",
        "set_loop_range",
    };

    for (const auto& name : expectedGridTools) {
        CAPTURE(name);
        CHECK(registry.hasTool(name));
        const auto* def = registry.findTool(name);
        REQUIRE(def != nullptr);
        CHECK(def->description.isNotEmpty());
        CHECK(def->inputSchema.isObject());
    }
}

TEST_CASE("MCP Note Grid supports reading, setting, editing, length, offset, glide, markers, delete, live updates, and Undo/Redo")
{
    test::Rig rig;
    addExtraInstruments(rig);
    ChangeCounter songChangeCounter(rig.app.songChanges);

    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // 1. Set a note by patternId with pitch, velocity, length, fractional offset, glide, instrument.
    {
        const int beforeChanges = songChangeCounter.count;
        const auto sc = requireToolOk(
            port, 1, "set_note",
            R"({"patternId":0,"track":0,"step":4,"pitch":64,"velocity":96,"length":4,"offset":12,"glide":true,"instrument":2})");
        CHECK(static_cast<int>(sc["note"]["pitch"]) == 64);
        CHECK(static_cast<int>(sc["note"]["velocity"]) == 96);
        CHECK(static_cast<int>(sc["note"]["length"]) == 4);
        CHECK(static_cast<int>(sc["note"]["offset"]) == 12);
        CHECK(static_cast<double>(sc["note"]["offsetFraction"]) == doctest::Approx(0.5));
        CHECK(static_cast<bool>(sc["note"]["glide"]));
        CHECK(static_cast<int>(sc["note"]["instrument"]) == 2);
        CHECK(static_cast<bool>(sc["canUndo"]));
        CHECK(songChangeCounter.count > beforeChanges);

        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        const auto* note = std::get_if<Note>(&pat->at({0, 4}));
        REQUIRE(note != nullptr);
        CHECK(note->pitch.value() == 64);
        CHECK(note->velocity.value() == 96);
        CHECK(note->offset.parts() == 12);
        CHECK(note->glide);
        CHECK(note->instrument.value() == 2);
        CHECK(std::holds_alternative<Stop>(pat->at({0, 8})));
    }

    // 2. Edit the note partially (change length from 4 -> 2, offset -> 8, glide -> false, velocity -> 80).
    {
        const auto sc = requireToolOk(
            port, 2, "edit_note",
            R"({"patternId":0,"track":0,"step":4,"velocity":80,"length":2,"offset":8,"glide":false})");
        CHECK(static_cast<int>(sc["note"]["pitch"]) == 64);
        CHECK(static_cast<int>(sc["note"]["velocity"]) == 80);
        CHECK(static_cast<int>(sc["note"]["length"]) == 2);
        CHECK(static_cast<int>(sc["note"]["offset"]) == 8);
        CHECK_FALSE(static_cast<bool>(sc["note"]["glide"]));
        CHECK(static_cast<int>(sc["note"]["instrument"]) == 2);

        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::holds_alternative<Stop>(pat->at({0, 6})));
        CHECK(std::holds_alternative<Empty>(pat->at({0, 8})));
    }

    // 3. Place a Stop marker and a PatternBreak (END) marker via set_slot_marker, then read via get_pattern_notes.
    {
        requireToolOk(port, 3, "set_slot_marker", R"({"patternId":0,"track":1,"step":10,"kind":"stop"})");
        requireToolOk(port, 4, "set_slot_marker", R"({"patternId":0,"track":2,"step":16,"kind":"break"})");

        const auto readAll = requireToolOk(port, 5, "get_pattern_notes", R"({"patternId":0})");
        CHECK(readAll["mode"] == "pattern");
        CHECK(static_cast<int>(readAll["patternId"]) == 0);
        CHECK(static_cast<int>(readAll["noteCount"]) == 1);
        CHECK(static_cast<int>(readAll["stopCount"]) == 2); // step 6 (from length=2) + step 10
        CHECK(static_cast<int>(readAll["breakCount"]) == 1);
        CHECK(static_cast<int>(readAll["playedSteps"]) == 16);
        CHECK(readAll["slots"].size() == 4);

        const auto readTrack0 = requireToolOk(port, 6, "get_pattern_notes", R"({"patternId":0,"track":0})");
        CHECK(readTrack0["slots"].size() == 2); // note at 4 + stop at 6
    }

    // 4. Write into a column place on a genuinely empty row (clear row 1 first, then write track 4), verifying auto pattern creation.
    {
        requireToolOk(port, 70, "clear_pattern_cell", R"({"place":0,"row":1})");
        REQUIRE_FALSE(rig.app.editor.song().order[0].at(1).has_value());

        const auto sc = requireToolOk(
            port, 7, "set_note",
            R"({"place":0,"track":4,"step":0,"pitch":72,"velocity":110,"offset":6,"instrument":1})");
        CHECK(static_cast<int>(sc["note"]["pitch"]) == 72);
        CHECK(rig.app.editor.song().order[0].at(1).has_value());

        const auto readCol = requireToolOk(port, 8, "get_pattern_notes", R"({"place":0,"track":4})");
        CHECK(readCol["mode"] == "column");
        CHECK(static_cast<int>(readCol["noteCount"]) == 1);
        CHECK(static_cast<int>(readCol["slots"][0]["pitch"]) == 72);

        // Editing an empty slot returns a tool error without mutating the song.
        const auto noNote = callTool(port, 71, "edit_note", R"({"place":0,"track":4,"step":5,"velocity":64})");
        CHECK(static_cast<bool>(noNote["result"]["isError"]));
    }

    // 5. delete_note with clearOwnStop: true removes both the note and its Stop, and Undo/Redo restores both.
    {
        requireToolOk(port, 9, "delete_note", R"({"patternId":0,"track":0,"step":4,"clearOwnStop":true})");
        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::holds_alternative<Empty>(pat->at({0, 4})));
        CHECK(std::holds_alternative<Empty>(pat->at({0, 6})));

        requireToolOk(port, 10, "undo");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::holds_alternative<Note>(pat->at({0, 4})));
        CHECK(std::holds_alternative<Stop>(pat->at({0, 6})));

        requireToolOk(port, 11, "redo");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::holds_alternative<Empty>(pat->at({0, 4})));
        CHECK(std::holds_alternative<Empty>(pat->at({0, 6})));
    }

    server.stop();
}

TEST_CASE("MCP Note Grid supports bulk batch edits, transpose, rotate, reverse, clear, and single-step Undo/Redo")
{
    test::Rig rig;
    addExtraInstruments(rig);
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // 1. Atomic bulk batch edit: notes, fractional offset, glide, drum note, stop, break in ONE undo step.
    {
        const auto sc = requireToolOk(port, 1, "batch_edit_notes", R"({
            "patternId": 0,
            "edits": [
                {"track": 0, "step": 0, "kind": "note", "pitch": 60, "velocity": 100, "length": 2, "offset": 3, "glide": false, "instrument": 1},
                {"track": 0, "step": 4, "kind": "note", "pitch": 64, "velocity": 110, "offset": 15, "glide": true, "instrument": 2},
                {"track": 1, "step": 0, "kind": "note", "pitch": 48, "velocity": 127, "instrument": 3},
                {"track": 0, "step": 4, "kind": "edit", "velocity": 120},
                {"track": 2, "step": 12, "kind": "stop"},
                {"track": 3, "step": 16, "kind": "break"}
            ]
        })");
        CHECK(static_cast<int>(sc["appliedCount"]) == 6);

        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::get<Note>(pat->at({0, 0})).pitch.value() == 60);
        CHECK(std::get<Note>(pat->at({0, 0})).offset.parts() == 3);
        CHECK(std::holds_alternative<Stop>(pat->at({0, 2})));
        CHECK(std::get<Note>(pat->at({0, 4})).pitch.value() == 64);
        CHECK(std::get<Note>(pat->at({0, 4})).velocity.value() == 120);
        CHECK(std::get<Note>(pat->at({0, 4})).glide);
        CHECK(std::get<Note>(pat->at({1, 0})).instrument.value() == 3);
        CHECK(std::holds_alternative<Stop>(pat->at({2, 12})));
        CHECK(std::holds_alternative<PatternBreak>(pat->at({3, 16})));

        // Single undo reverts the ENTIRE batch atomically.
        requireToolOk(port, 2, "undo");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(isEmpty(*pat));

        // Redo brings the entire batch back.
        requireToolOk(port, 3, "redo");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::get<Note>(pat->at({0, 4})).velocity.value() == 120);
    }

    // 2. Transpose melodic notes (skipping drums by default, including drums when includeDrums: true).
    {
        requireToolOk(port, 4, "transpose_notes", R"({"patternId":0,"semitones":5})");
        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::get<Note>(pat->at({0, 0})).pitch.value() == 65);
        CHECK(std::get<Note>(pat->at({0, 4})).pitch.value() == 69);
        CHECK(std::get<Note>(pat->at({1, 0})).pitch.value() == 48); // drum untouched

        requireToolOk(port, 5, "transpose_notes",
                      R"({"patternId":0,"firstTrack":1,"lastTrack":1,"semitones":2,"includeDrums":true})");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::get<Note>(pat->at({1, 0})).pitch.value() == 50);

        // Out-of-range transpose refuses cleanly and changes nothing.
        const auto tooHigh = callTool(port, 6, "transpose_notes", R"({"patternId":0,"semitones":60})");
        CHECK(static_cast<bool>(tooHigh["result"]["isError"]));
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        CHECK(std::get<Note>(pat->at({0, 4})).pitch.value() == 69);
    }

    // 3. Rotate notes right (+2) and left (-2) within a step slice.
    {
        requireToolOk(port, 7, "rotate_notes",
                      R"({"patternId":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7,"steps":2})");
        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::holds_alternative<Empty>(pat->at({0, 0})));
        CHECK(std::get<Note>(pat->at({0, 2})).pitch.value() == 65);
        CHECK(std::holds_alternative<Stop>(pat->at({0, 4})));
        CHECK(std::get<Note>(pat->at({0, 6})).pitch.value() == 69);

        requireToolOk(port, 8, "rotate_notes",
                      R"({"patternId":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7,"steps":-2})");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        CHECK(std::get<Note>(pat->at({0, 0})).pitch.value() == 65);
        CHECK(std::get<Note>(pat->at({0, 4})).pitch.value() == 69);
    }

    // 4. Reverse notes horizontally within steps 0..7 on track 0; Undo restores original order.
    {
        requireToolOk(port, 9, "reverse_notes",
                      R"({"patternId":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7})");
        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        // Step 0 -> 7, step 2 (Stop) -> 5, step 4 -> 3.
        CHECK(std::get<Note>(pat->at({0, 7})).pitch.value() == 65);
        CHECK(std::holds_alternative<Stop>(pat->at({0, 5})));
        CHECK(std::get<Note>(pat->at({0, 3})).pitch.value() == 69);

        requireToolOk(port, 10, "undo");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        CHECK(std::get<Note>(pat->at({0, 0})).pitch.value() == 65);
        CHECK(std::get<Note>(pat->at({0, 4})).pitch.value() == 69);
    }

    // 5. Clear a sub-region without disturbing outside tracks, then Undo.
    {
        requireToolOk(port, 11, "clear_notes",
                      R"({"patternId":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7})");
        const auto* pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        REQUIRE(pat != nullptr);
        CHECK(std::holds_alternative<Empty>(pat->at({0, 0})));
        CHECK(std::holds_alternative<Empty>(pat->at({0, 4})));
        CHECK(std::holds_alternative<Note>(pat->at({1, 0}))); // track 1 untouched

        requireToolOk(port, 12, "undo");
        pat = rig.app.editor.song().findPattern(patternWithNumber(0));
        CHECK(std::get<Note>(pat->at({0, 0})).pitch.value() == 65);
    }

    // 6. Column-mode transforms (transpose, rotate, reverse, clear) via place=0.
    {
        requireToolOk(port, 13, "transpose_notes",
                      R"({"place":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7,"semitones":-5})");
        CHECK(std::get<Note>(rig.app.editor.song().findPattern(patternWithNumber(0))->at({0, 0})).pitch.value() == 60);

        requireToolOk(port, 14, "rotate_notes",
                      R"({"place":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7,"steps":1})");
        CHECK(std::get<Note>(rig.app.editor.song().findPattern(patternWithNumber(0))->at({0, 1})).pitch.value() == 60);

        requireToolOk(port, 15, "reverse_notes",
                      R"({"place":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7})");
        CHECK(std::get<Note>(rig.app.editor.song().findPattern(patternWithNumber(0))->at({0, 6})).pitch.value() == 60);

        requireToolOk(port, 16, "clear_notes",
                      R"({"place":0,"firstTrack":0,"lastTrack":0,"firstStep":0,"lastStep":7})");
        CHECK(std::holds_alternative<Empty>(rig.app.editor.song().findPattern(patternWithNumber(0))->at({0, 6})));
    }

    server.stop();
}

TEST_CASE("MCP Pattern Grid supports cells, END mark, clone, repeat, copy/paste, rotate, reverse, clear, loop/Group, and Undo/Redo")
{
    test::Rig rig;
    ChangeCounter songChangeCounter(rig.app.songChanges);
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    // Seed pattern 0 with a distinguishing note so clones can be verified independently.
    requireToolOk(port, 1, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":60})");

    // 1. Place cells: allocate new empty pattern in (0, 1), append column 1 with patternId 5 in row 0.
    // test::Rig initializes column 0 with patterns 0..3, so lowest free ID is 4.
    {
        const auto emptyPaste = callTool(port, 199, "paste_pattern_region", R"({"targetPlace":0})");
        CHECK(static_cast<bool>(emptyPaste["result"]["isError"]));

        const int beforeChanges = songChangeCounter.count;
        const auto created = requireToolOk(port, 2, "set_pattern_cell", R"({"place":0,"row":1,"createNew":true})");
        const int newId = static_cast<int>(created["patternId"]);
        CHECK(newId == 4);
        CHECK(rig.app.editor.song().order[0].at(1) == patternWithNumber(newId));
        CHECK(songChangeCounter.count > beforeChanges);

        const auto appended = requireToolOk(port, 3, "set_pattern_cell", R"({"place":1,"row":0,"patternId":5})");
        CHECK(static_cast<int>(appended["orderLength"]) == 2);
        CHECK(rig.app.editor.song().order[1].at(0) == patternWithNumber(5));
        requireToolOk(port, 4, "set_note", R"({"patternId":5,"track":0,"step":0,"pitch":67})");
    }

    // 2. END mark: set at step 16, move to step 8 (old END cleared), clear with clear: true and step: null, verify Undo.
    {
        const auto end16 = requireToolOk(port, 5, "set_end_mark", R"({"patternId":0,"step":16})");
        CHECK(static_cast<int>(end16["playedSteps"]) == 16);
        CHECK(playedStepCount(*rig.app.editor.song().findPattern(patternWithNumber(0))) == 16);

        const auto end8 = requireToolOk(port, 6, "set_end_mark", R"({"patternId":0,"step":8})");
        CHECK(static_cast<int>(end8["playedSteps"]) == 8);
        CHECK(playedStepCount(*rig.app.editor.song().findPattern(patternWithNumber(0))) == 8);

        const auto cleared = requireToolOk(port, 7, "set_end_mark", R"({"patternId":0,"clear":true})");
        CHECK(static_cast<int>(cleared["playedSteps"]) == 32);
        CHECK(playedStepCount(*rig.app.editor.song().findPattern(patternWithNumber(0))) == 32);

        requireToolOk(port, 8, "undo");
        CHECK(playedStepCount(*rig.app.editor.song().findPattern(patternWithNumber(0))) == 8);

        const auto clearedByNull = requireToolOk(port, 85, "set_end_mark", R"({"patternId":0,"step":null})");
        CHECK(static_cast<int>(clearedByNull["playedSteps"]) == 32);
        CHECK(playedStepCount(*rig.app.editor.song().findPattern(patternWithNumber(0))) == 32);
    }

    // 3. Clone pattern cell (independent copy with new ID) and verify edits stay independent.
    {
        const auto cloned = requireToolOk(port, 10, "clone_pattern",
                                          R"({"place":0,"row":0,"targetPlace":1,"targetRow":1,"insertColumn":false})");
        const int cloneId = static_cast<int>(cloned["patternId"]);
        CHECK(cloneId != 0);
        CHECK(rig.app.editor.song().order[1].at(1) == patternWithNumber(cloneId));
        CHECK(std::get<Note>(rig.app.editor.song().findPattern(patternWithNumber(cloneId))->at({0, 0})).pitch.value() ==
              60);

        // Editing the clone leaves pattern 0 untouched.
        requireToolOk(port, 11, "edit_note",
                      R"({"patternId":)" + juce::String(cloneId) + R"(,"track":0,"step":0,"pitch":72})");
        CHECK(std::get<Note>(rig.app.editor.song().findPattern(patternWithNumber(0))->at({0, 0})).pitch.value() == 60);
        CHECK(std::get<Note>(rig.app.editor.song().findPattern(patternWithNumber(cloneId))->at({0, 0})).pitch.value() ==
              72);

        // Whole-column clone + undo returns to 2 columns cleanly.
        const auto colCloned = requireToolOk(port, 115, "clone_pattern", R"({"place":0})");
        CHECK(static_cast<int>(colCloned["orderLength"]) == 3);
        CHECK(rig.app.editor.song().order[1].at(0) != patternWithNumber(0));
        requireToolOk(port, 116, "undo");
        CHECK(rig.app.editor.song().order.size() == 2);
    }

    // 4. Repeat region (count: 2, mode: "same_id" and mode: "clone") in single Undo steps.
    {
        const int lenBefore = static_cast<int>(rig.app.editor.song().order.size());
        REQUIRE(lenBefore == 2);

        const auto repeated = requireToolOk(
            port, 12, "repeat_pattern_region",
            R"({"firstPlace":0,"lastPlace":1,"count":2,"mode":"same_id"})");
        CHECK(static_cast<int>(repeated["orderLength"]) == 6);
        CHECK(rig.app.editor.song().order[2].at(0) == patternWithNumber(0));
        CHECK(rig.app.editor.song().order[3].at(0) == patternWithNumber(5));
        CHECK(rig.app.editor.song().order[4].at(0) == patternWithNumber(0));
        CHECK(rig.app.editor.song().order[5].at(0) == patternWithNumber(5));

        requireToolOk(port, 13, "undo");
        CHECK(rig.app.editor.song().order.size() == 2);

        const auto repeatedClones = requireToolOk(
            port, 14, "repeat_pattern_region",
            R"({"firstPlace":0,"lastPlace":1,"count":1,"mode":"clone"})");
        CHECK(static_cast<int>(repeatedClones["orderLength"]) == 4);
        CHECK(rig.app.editor.song().order[2].at(0).has_value());
        CHECK(rig.app.editor.song().order[2].at(0) != patternWithNumber(0));
        CHECK(rig.app.editor.song().order[3].at(0).has_value());
        CHECK(rig.app.editor.song().order[3].at(0) != patternWithNumber(5));
    }

    // 5. Copy and paste pattern region (same_id and clone modes).
    {
        const auto copied = requireToolOk(port, 15, "copy_pattern_region", R"({"firstPlace":0,"lastPlace":1})");
        CHECK(static_cast<int>(copied["width"]) == 2);

        const auto pastedSame = requireToolOk(port, 16, "paste_pattern_region",
                                              R"({"targetPlace":4,"mode":"same_id","overwrite":false})");
        CHECK(static_cast<int>(pastedSame["orderLength"]) == 6);
        CHECK(rig.app.editor.song().order[4].at(0) == patternWithNumber(0));
        CHECK(rig.app.editor.song().order[5].at(0) == patternWithNumber(5));

        const auto pastedClone = requireToolOk(port, 17, "paste_pattern_region",
                                               R"({"targetPlace":6,"mode":"clone","overwrite":false})");
        CHECK(static_cast<int>(pastedClone["orderLength"]) == 8);
        CHECK(rig.app.editor.song().order[6].at(0) != patternWithNumber(0));
        CHECK(rig.app.editor.song().order[7].at(0) != patternWithNumber(5));
    }

    // 6. Rotate and reverse Pattern Grid regions + Undo/Redo.
    {
        const auto col0 = rig.app.editor.song().order[0].patterns;
        const auto col1 = rig.app.editor.song().order[1].patterns;
        const auto col2 = rig.app.editor.song().order[2].patterns;
        const auto col3 = rig.app.editor.song().order[3].patterns;

        requireToolOk(port, 18, "rotate_pattern_region", R"({"firstPlace":0,"lastPlace":3,"shift":1})");
        CHECK(rig.app.editor.song().order[0].patterns == col3);
        CHECK(rig.app.editor.song().order[1].patterns == col0);
        CHECK(rig.app.editor.song().order[2].patterns == col1);
        CHECK(rig.app.editor.song().order[3].patterns == col2);

        requireToolOk(port, 19, "undo");
        CHECK(rig.app.editor.song().order[0].patterns == col0);
        CHECK(rig.app.editor.song().order[3].patterns == col3);

        requireToolOk(port, 20, "reverse_pattern_region", R"({"firstPlace":0,"lastPlace":3})");
        CHECK(rig.app.editor.song().order[0].patterns == col3);
        CHECK(rig.app.editor.song().order[1].patterns == col2);
        CHECK(rig.app.editor.song().order[2].patterns == col1);
        CHECK(rig.app.editor.song().order[3].patterns == col0);

        requireToolOk(port, 21, "undo");
        CHECK(rig.app.editor.song().order[0].patterns == col0);

        // Sub-row rotate and reverse (row 0 only, leaving other rows untouched).
        const auto row0Before0 = rig.app.editor.song().order[0].at(0);
        const auto row0Before1 = rig.app.editor.song().order[1].at(0);
        const auto row1Before0 = rig.app.editor.song().order[0].at(1);
        requireToolOk(port, 215, "reverse_pattern_region",
                      R"({"firstPlace":0,"lastPlace":1,"firstRow":0,"lastRow":0})");
        CHECK(rig.app.editor.song().order[0].at(0) == row0Before1);
        CHECK(rig.app.editor.song().order[1].at(0) == row0Before0);
        CHECK(rig.app.editor.song().order[0].at(1) == row1Before0);
        requireToolOk(port, 216, "undo");
        CHECK(rig.app.editor.song().order[0].at(0) == row0Before0);
    }

    // 7. Set and clear loop / Group range + verify via get_pattern_grid and Workspace.
    {
        const auto grouped =
            requireToolOk(port, 22, "set_loop_range", R"({"firstPlace":1,"lastPlace":3,"loop":true})");
        CHECK(static_cast<int>(grouped["group"]["first"]) == 1);
        CHECK(static_cast<int>(grouped["group"]["last"]) == 3);
        CHECK(static_cast<bool>(grouped["loop"]));
        REQUIRE(rig.app.workspace.group().has_value());
        CHECK(rig.app.workspace.group()->first == 1);
        CHECK(rig.app.workspace.group()->last == 3);
        CHECK(rig.app.workspace.isLooping());
        REQUIRE(rig.app.workspace.loopedPlaces().has_value());
        CHECK(rig.app.workspace.loopedPlaces()->first == 1);
        CHECK(rig.app.workspace.loopedPlaces()->last == 3);

        const auto grid = requireToolOk(port, 23, "get_pattern_grid", R"({"firstPlace":0,"lastPlace":3})");
        CHECK(grid["columns"].size() == 4);
        CHECK(static_cast<int>(grid["group"]["first"]) == 1);
        CHECK(static_cast<int>(grid["group"]["last"]) == 3);
        CHECK(static_cast<bool>(grid["loop"]));

        const auto clearedGroup = requireToolOk(port, 24, "set_loop_range", R"({"clear":true,"loop":false})");
        CHECK(clearedGroup["group"].isVoid());
        CHECK_FALSE(static_cast<bool>(clearedGroup["loop"]));
        CHECK_FALSE(rig.app.workspace.group().has_value());
        CHECK_FALSE(rig.app.workspace.isLooping());
    }

    // 8. Clear single cell and clear region + Undo/Redo + refuse emptying the whole song.
    {
        const auto clearedCell = requireToolOk(port, 25, "clear_pattern_cell", R"({"place":0,"row":1})");
        CHECK_FALSE(rig.app.editor.song().order[0].at(1).has_value());
        CHECK(static_cast<int>(clearedCell["orderLength"]) == 8);

        const auto clearedRegion =
            requireToolOk(port, 26, "clear_pattern_region", R"({"firstPlace":4,"lastPlace":7})");
        CHECK(static_cast<int>(clearedRegion["orderLength"]) == 4);

        requireToolOk(port, 27, "undo");
        CHECK(rig.app.editor.song().order.size() == 8);

        // Attempting to clear every column in the song must refuse cleanly and leave song intact.
        const auto refusedAll = callTool(port, 28, "clear_pattern_region", R"({"firstPlace":0,"lastPlace":7})");
        CHECK(static_cast<bool>(refusedAll["result"]["isError"]));
        CHECK(rig.app.editor.song().order.size() == 8);

        // Sub-row clear spanning a column that collapses does not corrupt neighboring columns.
        const auto col2Before = rig.app.editor.song().order[2].patterns;
        requireToolOk(port, 29, "clear_pattern_region", R"({"firstPlace":1,"lastPlace":1,"firstRow":0,"lastRow":1})");
        CHECK(rig.app.editor.song().order.size() == 7);
        CHECK(rig.app.editor.song().order[1].patterns == col2Before);
        requireToolOk(port, 30, "undo");
        CHECK(rig.app.editor.song().order.size() == 8);
    }

    server.stop();
}

TEST_CASE("MCP Pattern Grid and Note Grid reject out-of-bounds and invalid-type inputs with JSON-RPC -32602")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();

    const auto songBefore = rig.app.editor.song();

    const auto expectInvalidParams = [&](int id, const juce::String& tool, const juce::String& args) {
        const auto res = callTool(port, id, tool, args);
        CAPTURE(tool);
        CAPTURE(args);
        CAPTURE(juce::JSON::toString(res, true));
        CHECK(static_cast<int>(res["error"]["code"]) == invalidParamsCode);
        CHECK_FALSE(res["error"]["message"].toString().startsWith("Unknown tool:"));
    };

    // Note Grid validation
    expectInvalidParams(1, "get_pattern_notes", R"({"patternId":-1})");
    expectInvalidParams(2, "get_pattern_notes", R"({"patternId":1000})");
    expectInvalidParams(3, "get_pattern_notes", R"({"patternId":55})"); // does not exist
    expectInvalidParams(4, "get_pattern_notes", R"({"patternId":0,"place":0})"); // mutually exclusive
    expectInvalidParams(5, "get_pattern_notes", R"({"place":5})"); // out of order bounds
    expectInvalidParams(6, "get_pattern_notes", R"({"patternId":0,"track":4})"); // pattern only has 0..3
    expectInvalidParams(7, "set_note", R"({"patternId":0,"track":0,"step":32,"pitch":60})");
    expectInvalidParams(8, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":35})");
    expectInvalidParams(9, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":121})");
    expectInvalidParams(10, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":60,"velocity":0})");
    expectInvalidParams(11, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":60,"velocity":128})");
    expectInvalidParams(12, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":60,"offset":5})"); // invalid 24th
    expectInvalidParams(13, "set_note", R"({"patternId":0,"track":0,"step":30,"pitch":60,"length":5})"); // > 32
    expectInvalidParams(14, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":60,"length":0})");
    expectInvalidParams(15, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":60,"instrument":99})"); // missing inst
    expectInvalidParams(16, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":"C4"})"); // wrong type
    expectInvalidParams(17, "set_note", R"({"patternId":0,"track":0,"step":0,"pitch":60,"glide":"yes"})");
    expectInvalidParams(18, "edit_note", R"({"patternId":0,"track":0,"step":0})"); // no fields to edit
    expectInvalidParams(19, "set_slot_marker", R"({"patternId":0,"track":0,"step":0,"kind":"bogus"})");
    expectInvalidParams(20, "batch_edit_notes", R"({"patternId":0,"edits":[]})"); // empty batch
    expectInvalidParams(21, "batch_edit_notes", R"({"patternId":0,"edits":[{"track":0,"step":0,"kind":"note","pitch":60},{"track":0,"step":1,"kind":"note","pitch":200}]})");
    expectInvalidParams(22, "rotate_notes", R"({"patternId":0,"firstStep":10,"lastStep":5,"steps":1})");

    // Pattern Grid validation
    expectInvalidParams(30, "get_pattern_grid", R"({"firstPlace":0,"lastPlace":5})");
    expectInvalidParams(31, "set_pattern_cell", R"({"place":2,"row":0,"patternId":0})"); // skips column 1
    expectInvalidParams(32, "set_pattern_cell", R"({"place":0,"row":4,"patternId":0})");
    expectInvalidParams(33, "set_pattern_cell", R"({"place":0,"row":0,"patternId":1000})");
    expectInvalidParams(34, "set_pattern_cell", R"({"place":0,"row":0,"patternId":0,"createNew":true})");
    expectInvalidParams(35, "set_pattern_cell", R"({"place":0,"row":0})");
    expectInvalidParams(36, "clear_pattern_cell", R"({"place":0,"row":-1})");
    expectInvalidParams(37, "set_end_mark", R"({"patternId":0,"step":32})");
    expectInvalidParams(38, "set_end_mark", R"({"patternId":0,"step":8,"clear":true})");
    expectInvalidParams(39, "clone_pattern", R"({"place":5,"row":0})");
    expectInvalidParams(40, "repeat_pattern_region", R"({"firstPlace":0,"lastPlace":0,"count":0})");
    expectInvalidParams(41, "repeat_pattern_region", R"({"firstPlace":0,"lastPlace":0,"mode":"invalid"})");
    expectInvalidParams(42, "rotate_pattern_region", R"({"firstPlace":0,"lastPlace":5,"shift":1})");
    expectInvalidParams(43, "reverse_pattern_region", R"({"firstPlace":1,"lastPlace":0})");
    expectInvalidParams(44, "set_loop_range", R"({"firstPlace":0,"lastPlace":5})");
    expectInvalidParams(45, "set_loop_range", R"({"firstPlace":0})");
    expectInvalidParams(46, "set_loop_range", R"({"firstPlace":0,"lastPlace":0,"clear":true})");
    expectInvalidParams(47, "set_loop_range", R"({})");

    // Verify zero mutations occurred and undo stack stayed clean.
    CHECK(rig.app.editor.song() == songBefore);
    CHECK_FALSE(rig.app.editor.canUndo());

    server.stop();
}

TEST_CASE("MCP Offset checks the final note arrangement by pattern and place")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();
    requireToolOk(port, 1, "set_note", R"({"patternId":0,"track":0,"step":5,"pitch":60,"offset":12})");
    const auto before = rig.app.editor.snapshot();
    requireToolOk(port, 2, "set_note", R"({"place":0,"track":0,"step":6,"pitch":64})");
    const auto edited = requireToolOk(port, 3, "edit_note", R"({"patternId":0,"track":0,"step":5,"offset":6})");
    CHECK(static_cast<int>(edited["note"]["offset"]) == 0);
    requireToolOk(port, 4, "undo");
    CHECK(rig.app.editor.snapshot() == before);
    requireToolOk(port, 5, "batch_edit_notes", R"({"patternId":0,"edits":[
        {"track":0,"step":6,"kind":"note","pitch":64},
        {"track":0,"step":6,"kind":"empty"}]})");
    CHECK(rig.app.editor.snapshot() == before);
}

TEST_CASE("disjoint selection with an empty cursor edits only selected offsets over local MCP")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();
    requireToolOk(port, 1, "batch_edit_notes", R"({"place":0,"edits":[
        {"track":0,"step":1,"kind":"note","pitch":60},
        {"track":0,"step":3,"kind":"note","pitch":62},
        {"track":0,"step":5,"kind":"note","pitch":64}]})");
    auto& w = rig.app.workspace;
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    CellSelection cells{{5, 0, 1, 1}};
    cells.select({0, 0, 2, 1}, {0, 0}, true);
    w.selectCells(cells);
    w.setOffset(NoteOffset{6}, nullptr);
    const auto read = requireToolOk(port, 2, "get_pattern_notes", R"({"place":0,"track":0})");
    REQUIRE(read["slots"].size() == 3);
    for (const auto& slot : *read["slots"].getArray())
        CHECK(static_cast<int>(slot["offset"]) == (static_cast<int>(slot["step"]) == 3 ? 0 : 6));
}

TEST_CASE("MCP reverse clears blocked Offset inside the slice and at its edges")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();
    requireToolOk(port, 1, "batch_edit_notes", R"({"place":0,"edits":[
        {"track":0,"step":1,"kind":"note","pitch":60},
        {"track":0,"step":2,"kind":"note","pitch":62,"offset":12},
        {"track":1,"step":0,"kind":"note","pitch":64,"offset":12},
        {"track":1,"step":3,"kind":"note","pitch":65,"offset":12},
        {"track":2,"step":1,"kind":"note","pitch":66,"offset":12},
        {"track":2,"step":4,"kind":"note","pitch":67}]})");
    const auto before = rig.app.editor.snapshot();
    SUBCASE("pattern") { requireToolOk(port, 2, "reverse_notes", R"({"patternId":0,"firstStep":1,"lastStep":3})"); }
    SUBCASE("column") { requireToolOk(port, 2, "reverse_notes", R"({"place":0,"firstStep":1,"lastStep":3})"); }
    const auto read = requireToolOk(port, 3, "get_pattern_notes", R"({"place":0,"track":0})");
    REQUIRE(read["slots"].size() == 2);
    CHECK(static_cast<int>(read["slots"][0]["pitch"]) == 62);
    CHECK(static_cast<int>(read["slots"][0]["offset"]) == 0);
    CHECK(rig.noteAt(1, 0)->offset == NoteOffset{});
    CHECK(rig.noteAt(1, 1)->offset == NoteOffset{12});
    CHECK(rig.noteAt(2, 3)->offset == NoteOffset{});
    requireToolOk(port, 4, "undo");
    CHECK(rig.app.editor.snapshot() == before);
}

TEST_CASE("MCP batch clears a shared pattern offset without restoring the old pitch")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();
    requireToolOk(port, 1, "set_pattern_cell", R"({"place":0,"row":1,"patternId":0})");
    requireToolOk(port, 2, "set_note", R"({"place":0,"track":0,"step":5,"pitch":60,"offset":12})");
    const auto before = rig.app.editor.snapshot();
    requireToolOk(port, 3, "batch_edit_notes", R"({"place":0,"edits":[
        {"track":0,"step":5,"kind":"note","pitch":72},
        {"track":4,"step":6,"kind":"note","pitch":64}]})");
    const auto* pattern = rig.app.editor.song().findPattern(patternWithNumber(0));
    REQUIRE(pattern != nullptr);
    const auto& left = std::get<Note>(pattern->at({0, 5}));
    CHECK(left.pitch.value() == 72);
    CHECK(left.offset == NoteOffset{});
    CHECK(std::get<Note>(pattern->at({0, 6})).pitch.value() == 64);
    requireToolOk(port, 4, "undo");
    CHECK(rig.app.editor.snapshot() == before);
}

TEST_CASE("MCP rotation clears a newly blocked Offset and keeps a delay with room")
{
    test::Rig rig;
    auto& server = rig.model.mcp();
    REQUIRE(server.startOnPort(0));
    const int port = server.boundPort();
    requireToolOk(port, 1, "batch_edit_notes", R"({"place":0,"edits":[
        {"track":0,"step":0,"kind":"note","pitch":60},
        {"track":0,"step":2,"kind":"note","pitch":62,"offset":12},
        {"track":1,"step":0,"kind":"note","pitch":60},
        {"track":1,"step":1,"kind":"note","pitch":62,"offset":12}]})");
    const auto before = rig.app.editor.snapshot();
    SUBCASE("pattern") { requireToolOk(port, 2, "rotate_notes", R"({"patternId":0,"lastStep":2,"steps":1})"); }
    SUBCASE("column") { requireToolOk(port, 2, "rotate_notes", R"({"place":0,"lastStep":2,"steps":1})"); }
    const auto read = requireToolOk(port, 3, "get_pattern_notes", R"({"place":0,"track":0})");
    REQUIRE(read["slots"].size() == 2);
    CHECK(static_cast<int>(read["slots"][0]["pitch"]) == 62);
    CHECK(static_cast<int>(read["slots"][0]["offset"]) == 0);
    requireToolOk(port, 4, "undo");
    CHECK(rig.app.editor.snapshot() == before);
    requireToolOk(port, 5, "rotate_notes", R"({"place":0,"firstTrack":1,"lastTrack":1,"lastStep":2,"steps":2})");
    const auto free = requireToolOk(port, 6, "get_pattern_notes", R"({"place":0,"track":1})");
    CHECK(static_cast<int>(free["slots"][0]["offset"]) == 12);
}
