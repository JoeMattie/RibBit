#include "DeskRig.h"
#include "files/Paths.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "synth/OwnPresets.h"

using namespace iconsequence;
using test::DeskRig;

TEST_CASE("a file always gets its ending, and what the system asked counts only for the same name")
{
    const juce::File folder{"/Songs"};
    const auto added = withEnding(".rib", folder.getChildFile("Bus 1.5"));
    CHECK(added.file.getFileName() == "Bus 1.5.rib");
    CHECK_FALSE(added.mayReplace);
    for (const auto* name : {"Bus.rib", "Bus.RIB"}) {
        CHECK(withEnding(".rib", folder.getChildFile(name)).file.getFileName() == name);
        CHECK(withEnding(".rib", folder.getChildFile(name)).mayReplace);
    }
    CHECK(withEnding(".wav", folder.getChildFile("Bus.rib")).file.getFileName() == "Bus.rib.wav");
}

TEST_CASE("each kind of file has a folder of its own, and the app's private ones are not among the documents")
{
    const auto folders = AppFolders::ofThisUser();
    const auto documents = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    for (const auto& theirs : {folders.songs, folders.exports, folders.sounds})
        CHECK(theirs.isAChildOf(documents.getChildFile(ICONSEQUENCE_PRODUCT_NAME)));
    for (const auto& ours : {folders.recovery, folders.saves}) {
        CHECK(ours.getParentDirectory().getFileName() == "PatternSequencer");
        CHECK_FALSE(ours.isAChildOf(documents));
    }
    CHECK(folders.recovery != folders.saves);
    CHECK(folders.songs != folders.exports);
}

TEST_CASE("paths and times keep their meaning between JUCE and the song files")
{
    const juce::File file{juce::CharPointer_UTF8{"/S\xC3\xB6ngs/N\xC3\xA4"
                                                 "chte.rib"}};
    CHECK(fileOf(pathTo(file)) == file);
    CHECK(pathTo(juce::File{}).empty());
    CHECK(fileOf({}) == juce::File{});

    const auto anHourAgo = std::filesystem::file_time_type::clock::now() - std::chrono::hours{1};
    CHECK(std::abs((juce::Time::getCurrentTime() - timeOf(anHourAgo)).inSeconds() - 3600) < 5);
}

TEST_CASE("the song files know every control of the synth")
{
    const auto rules = soundRulesOf(controlTable());
    REQUIRE(rules.settings.size() == controlTable().size());
    for (size_t index = 0; index < rules.settings.size(); ++index) {
        const auto& info = controlTable()[index];
        const auto& rule = rules.settings[index];
        CAPTURE(rule.id);
        CHECK(rule.id == info.id);
        CHECK(rule.lowest == lowestNumber(info));
        CHECK(rule.highest == highestNumber(info));
        REQUIRE(rule.choices.size() == info.choices.size());
        for (size_t choice = 0; choice < info.choices.size(); ++choice)
            CHECK(isLaterChoice(rule, rule.choices[choice]) == info.choices[choice].cameLater);
        CHECK(rule.startingValue == toStore(info, info.defaultValue));
        CHECK(rule.whenMissing == (rule.id == "arpeggio_speed" ? ControlValue{"4_per_step"} : rule.startingValue));
        CHECK(rule.canBeOff == canBeOff(info));
        CHECK(rule.leftOutUnlessChanged == info.cameLater);
        CHECK(rule.ofWholeSound == info.ofWholeSound);
        CHECK(rule.ofArpeggiator == rule.id.starts_with("arpeggio"));
    }
    CHECK(findProblem(rules).value_or("") == "");
}

TEST_CASE("a length above the highest is repaired to the highest and does not become Off")
{
    const auto rules = soundRulesOf(controlTable());
    const auto* length = rules.find("length_ms");
    REQUIRE(length != nullptr);
    const std::string off{settingIsOff};
    for (const auto& [stored, repaired, fit] :
         {std::tuple{ControlValue{10300.0}, ControlValue{10000.0}, SettingFit::changed},
          std::tuple{ControlValue{10000.0}, ControlValue{10000.0}, SettingFit::fits},
          std::tuple{ControlValue{off}, ControlValue{off}, SettingFit::fits}}) {
        auto value = stored;
        CHECK(makeFit(*length, value) == fit);
        CHECK(value == repaired);
    }
}

TEST_CASE("an old song with Roll opens with the arpeggiator, and only one with a Sub has a message, until it is saved")
{
    const auto rules = soundRulesOf(controlTable());
    const auto openedWithSub = [&](double level) {
        Song song = makeNewSong();
        song.instruments = {{.name = "Old game", .controls = {{"chord", "major"}, {"roll", "4_per_step"}}}};
        song.instruments[0].controls["sub_level"] = level;
        const auto text = songToText(song, rules);
        REQUIRE(text.ok());
        auto opened = songFromText(text.value(), rules);
        REQUIRE(opened.ok());
        return std::move(opened).value();
    };
    for (const double level : {0.0, 40.0}) {
        CAPTURE(level);
        const auto opened = openedWithSub(level);
        const auto& controls = opened.song.instruments.at(0).controls;
        CHECK(controls.at("roll") == ControlValue("off"));
        CHECK(controls.at("arpeggio_2") == ControlValue(4.0));
        CHECK(controls.at("arpeggio_speed") == ControlValue("4_per_step"));
        CHECK(opened.report.keepOriginalSong() == (level > 0)); // Otherwise Save goes to the same file.
        CHECK(questions::hasSomethingToSay(opened.report) == (level > 0));
        const auto saved = songToText(opened.song, rules);
        REQUIRE(saved.ok());
        const auto again = songFromText(saved.value(), rules);
        REQUIRE(again.ok());
        CHECK(again.value().song == opened.song);
        CHECK_FALSE(questions::hasSomethingToSay(again.value().report));
    }
    const auto question = questions::openedWithReport("Bus.rib", openedWithSub(40).report);
    CHECK(question.text.contains("arpeggiator"));
    CHECK(question.text.contains("Save will ask"));
}

TEST_CASE("without files the app works, and never has anything to save or ask")
{
    AppModel model{std::make_unique<juce::PropertySet>()};
    test::Rig::NoPanels panels;
    auto app = model.contextWith(panels);
    auto& desk = model.songDesk();
    desk.start();
    REQUIRE(app.workspace.change(setTempo(Tempo{99})));
    desk.save();
    desk.saveAs();
    const auto end = juce::Time::getMillisecondCounter() + 5000;
    do
        test::deliverMessages();
    while (desk.isLookingAtDisk() && juce::Time::getMillisecondCounter() < end);
    CHECK_FALSE(desk.hasUnsavedChanges());
    CHECK(desk.question() == nullptr);
    CHECK_FALSE(app.ownPresets.areKeptForNextTime());

    bool hasClosed = false;
    desk.close([&] { hasClosed = true; });
    test::deliverMessages();
    CHECK(hasClosed);
}

TEST_CASE("work in the background answers in order, and none of it is lost when the app closes")
{
    std::vector<int> answers;
    std::atomic<int> done{0};
    {
        BackgroundWork work;
        for (int job = 0; job < 3; ++job)
            work.run([job] { return job; }, [&](int answer) { answers.push_back(answer); });
        while (work.isRunning())
            test::deliverMessages();
        CHECK(answers == std::vector{0, 1, 2});

        for (int job = 0; job < 3; ++job)
            work.run(
                [&done] {
                    juce::Thread::sleep(5);
                    return ++done;
                },
                [&](int answer) { answers.push_back(answer); });
    }
    CHECK(done == 3);
    test::deliverMessages();
    CHECK(answers.size() == 3); // Nobody is there any more to hear the others.
}
