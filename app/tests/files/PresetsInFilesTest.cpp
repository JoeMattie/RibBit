// The whole app with own presets for effects in files: one folder for each kind, closing, and spare copies.

#include "TwoCopies.h"
#include "files/OwnPresetsOnDisk.h"
#include "mixer/EffectPresets.h"
#include "mixer/OwnEffects.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
NamedEffect deep()
{
    return {"Deep", Pumper{.depth = PumperDepth{90}}};
}

struct PresetsRig : DeskRig {
    explicit PresetsRig(const TwoCopies& copies)
        : DeskRig(std::make_unique<juce::PropertySet>(), copies.in(copies.older)), effects(folders.effects)
    {
        settle();
    }

    void save(const NamedEffect& preset, const char* folder = "")
    {
        REQUIRE(app.ownEffects.of(preset.settings).save({preset, folder}));
    }
    void close()
    {
        desk.close([this] {
            hasClosed = true;
            filesThen = filesNow();
        });
    }
    int filesNow() const
    {
        return effects.findChildFiles(juce::File::findFiles, true, "*" + toText(effectFile.ending)).size();
    }

    const juce::File effects;
    bool hasClosed = false;
    int filesThen = 0;
};
} // namespace

TEST_CASE("own presets for effects are files, with a folder for each kind, and the app closes when all are written")
{
    const TwoCopies copies;
    {
        PresetsRig rig{copies};
        rig.save(deep());
        rig.save({"Far", Delay{}}, "Live");
        rig.save({"Hall", Reverb{}});
        rig.close();
        rig.settle();
        REQUIRE(rig.hasClosed);
        CHECK(rig.filesThen == 3);
        CHECK(rig.effects.getChildFile("Pumper/Deep.pedal").existsAsFile());
        CHECK(rig.effects.getChildFile("Delay/Live/Far.pedal").existsAsFile());
        CHECK(rig.effects.getChildFile("Reverb/Hall.pedal").existsAsFile());
    }
    const PresetsRig rig{copies};
    REQUIRE(rig.app.ownEffects.of(Pumper{}).all().size() == 1);
    CHECK(rig.app.ownEffects.of(Pumper{}).all()[0].sound == deep());
    REQUIRE(rig.app.ownEffects.of(Delay{}).all().size() == 1);
    CHECK(rig.app.ownEffects.of(Delay{}).all()[0].folder == "Live");
    CHECK(rig.app.ownEffects.of(Eq{}).all().empty());
}

TEST_CASE("the folders of the files keep their names for ever, or nobody would find their presets")
{
    const std::vector<std::pair<Effect, std::string>> names{
        {Delay{}, "Delay"},           {Reverb{}, "Reverb"},        {TrackFilter{}, "Filter"}, {Eq{}, "EQ"},
        {Compressor{}, "Compressor"}, {TubeDrive{}, "Tube drive"}, {Pumper{}, "Pumper"},      {Gate{}, "Gate"},
        {Tremolo{}, "Tremolo"},       {Maximizer{}, "Maximizer"}, {Amp{}, "Amp"},
        {Fuzz{}, "Fuzz"},             {Crusher{}, "Crusher"},      {Distortion{}, "Distortion"},
        {RingMod{}, "Ring mod"},
        {Chorus{}, "Chorus"},
        {Flanger{}, "Flanger"},
        {TinySpeaker{}, "Tiny speaker"},
        {Stutter{}, "Stutter"},
        {Vinyl{}, "Vinyl"}};
    CHECK(names.size() == std::variant_size_v<Effect> - 1); // All but the empty place.
    for (const auto& [kind, name] : names)
        CHECK(OwnEffects::folderOf(kind) == name);
}

TEST_CASE("closing asks about own presets that could not be written, whatever their kind")
{
    const TwoCopies copies;
    PresetsRig rig{copies};
    REQUIRE(rig.effects.createDirectory());
    const auto inTheWay = rig.effects.getChildFile("Reverb"); // A file where the folder should be.
    REQUIRE(inTheWay.create());
    rig.save(deep());
    rig.save({"Hall", Reverb{}});
    rig.settle();
    REQUIRE(rig.asked().contains("Hall"));
    rig.answer("OK");
    rig.close();
    rig.settle();
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked() == "The preset " + questions::quoted("Hall") + " is not saved as a file.");

    SUBCASE("Try again")
    {
        REQUIRE(inTheWay.deleteFile());
        rig.answer("Try again");
        rig.settle();
        CHECK(rig.hasClosed);
        CHECK(rig.filesThen == 2);
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        rig.settle();
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.asked().isEmpty());
    }
    SUBCASE("Close anyway")
    {
        rig.answer("Close anyway");
        rig.settle();
        CHECK(rig.hasClosed);
        CHECK(rig.filesThen == 1);
    }
}

TEST_CASE("an own preset that comes back from the spare copies is in the list at once, and so is another one")
{
    const TwoCopies copies;
    {
        Started rig{copies, copies.older};
        REQUIRE(rig.app.ownEffects.of(Pumper{}).save({deep()}));
        REQUIRE(rig.app.ownEffects.of(Delay{}).save({{"Far", Delay{}}, "Live"}));
        rig.settle();
    }
    copies.deleteOlder();
    Started rig{copies};
    REQUIRE(rig.asked() == "Bring back 2 presets?");
    rig.answer("Bring back");
    CHECK(rig.asked().isEmpty());
    REQUIRE(rig.app.ownEffects.of(Pumper{}).all().size() == 1);
    CHECK(rig.app.ownEffects.of(Pumper{}).all()[0].sound == deep());
    CHECK(rig.app.ownEffects.of(Delay{}).all().size() == 1);

    // One that was deleted in the app stays away.
    REQUIRE(rig.app.ownEffects.of(Pumper{}).remove({"Deep"}));
    rig.settle();
    REQUIRE(copies.newer.deleteRecursively());
    Started again{copies};
    CHECK(again.asked() == "Bring back the preset " + questions::quoted("Delay/Live/Far") + "?");
}

#if !JUCE_WINDOWS
TEST_CASE("when nobody may look into the folder with the presets, the app says so once, and not for each kind")
{
    namespace fs = std::filesystem;
    const TwoCopies copies;
    const auto effects = copies.older.getChildFile("Effects");
    REQUIRE(effects.getChildFile("Pumper").createDirectory());
    fs::permissions(pathTo(effects), fs::perms::none);
    {
        PresetsRig rig{copies};
        CHECK(rig.asked() == "Your own presets are not in the list.");
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
    }
    fs::permissions(pathTo(effects), fs::perms::owner_all);
}
#endif

TEST_CASE("all built-in crusher presets round-trip cleanly through preset files on disk")
{
    const auto& defaults = mixer::defaultPresetsFor(Crusher{});
    REQUIRE(defaults.size() >= 15);
    const TwoCopies copies;
    {
        PresetsRig rig{copies};
        for (const auto& preset : defaults)
            rig.save({preset.name, preset.settings});
        rig.close();
        rig.settle();
        REQUIRE(rig.hasClosed);
        CHECK(rig.filesThen == static_cast<int>(defaults.size()));
        for (const auto& preset : defaults)
            CHECK(rig.effects.getChildFile("Crusher/" + toText(preset.name) + toText(effectFile.ending))
                      .existsAsFile());
    }
    const PresetsRig reopened{copies};
    const auto& loaded = reopened.app.ownEffects.of(Crusher{}).all();
    REQUIRE(loaded.size() == defaults.size());
    for (const auto& preset : defaults) {
        CAPTURE(preset.name);
        const auto found = std::ranges::find_if(loaded, [&](const auto& own) { return own.sound.name == preset.name; });
        REQUIRE(found != loaded.end());
        CHECK(found->sound.settings == preset.settings);
    }
}

TEST_CASE("an own fuzz preset with Octave and Starve round-trips cleanly through preset files on disk")
{
    const NamedEffect shimmer{
        "Octave Sputter",
        Fuzz{.drive = FuzzDrive{70},
             .fuzz = FuzzAmount{65},
             .tone = FuzzTone{55},
             .volume = FuzzVolume{-4},
             .octave = FuzzOctave{80},
             .starve = FuzzStarve{75}}};
    const TwoCopies copies;
    {
        PresetsRig rig{copies};
        rig.save(shimmer);
        rig.close();
        rig.settle();
        REQUIRE(rig.hasClosed);
        CHECK(rig.effects.getChildFile("Fuzz/Octave Sputter" + toText(effectFile.ending)).existsAsFile());
    }
    const PresetsRig reopened{copies};
    const auto& loaded = reopened.app.ownEffects.of(Fuzz{}).all();
    REQUIRE(loaded.size() == 1);
    CHECK(loaded.front().sound == shimmer);
}

TEST_CASE("an own amp preset with non-default Box and Mic round-trips cleanly through preset files on disk")
{
    const Amp custom{.gain = AmpGain{65},
                     .bass = AmpBass{55},
                     .mid = AmpMid{70},
                     .treble = AmpTreble{40},
                     .sweetSpot = AmpSweetSpot{900},
                     .model = Amp::Model::britishCrunch,
                     .box = Amp::Box::wall,
                     .mic = Amp::Mic::nearRim};
    const TwoCopies copies;
    {
        PresetsRig rig{copies};
        rig.save({"Wall stack", custom});
        rig.close();
        rig.settle();
        REQUIRE(rig.hasClosed);
        CHECK(rig.effects.getChildFile("Amp/Wall stack" + toText(effectFile.ending)).existsAsFile());
    }
    const PresetsRig reopened{copies};
    const auto& loaded = reopened.app.ownEffects.of(Amp{}).all();
    REQUIRE(loaded.size() == 1);
    CHECK(loaded[0].sound.name == "Wall stack");
    CHECK(loaded[0].sound.settings == Effect{custom});
}

TEST_CASE("an own pumper preset with a custom curve saves at v32 and reloads identically from disk")
{
    const NamedEffect custom{"Double jump", Pumper{.depth = PumperDepth{90}, .customCurve = doublePumperCurve()}};
    const TwoCopies copies;
    {
        PresetsRig rig{copies};
        rig.save(custom);
        rig.close();
        rig.settle();
        REQUIRE(rig.hasClosed);
        const auto file = rig.effects.getChildFile("Pumper/Double jump.pedal");
        REQUIRE(file.existsAsFile());
        const auto text = file.loadFileAsString();
        CHECK(text.contains("\"formatVersion\": " + juce::String(pumperCurveVersion) + ","));
        CHECK(text.contains("\"custom_curve\""));
    }
    const PresetsRig reopened{copies};
    const auto& loaded = reopened.app.ownEffects.of(Pumper{}).all();
    REQUIRE(loaded.size() == 1);
    CHECK(loaded[0].sound == custom);
}
