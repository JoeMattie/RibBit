// The presets that come with the app. Each kind of effect has a function of its own here. The first preset in it takes
// the settings with which the effect comes into the rack.

#include "EffectPresets.h"

namespace iconsequence::mixer {

namespace {
using Presets = std::vector<EffectPreset>;

// The numbers are those of the sliders, in their order.
Delay echoes(int left, int right, int repeats, int highCut, int volume)
{
    return {.left = EchoSteps{left},
            .right = EchoSteps{right},
            .repeats = Repeats{repeats},
            .highCut = HighCut{highCut},
            .volume = Volume{volume}};
}

Presets presetsOf(const Delay& usual)
{
    return {
        {"Short echo", "A few echoes close behind the sound, one on each side", usual},
        {"Doubling", "The sound once more, right after it", echoes(1, 1, 0, 8000, 60)},
        {"On the beat", "An echo on every beat, for some beats", echoes(4, 4, 35, 4000, 60)},
        {"Wide", "Echoes that go from side to side", echoes(3, 4, 45, 5000, 65)},
        {"Long and dark", "Slow echoes that lie behind the song", echoes(6, 8, 60, 1300, 65)},
        {"Endless", "Echoes that hardly die away", echoes(4, 6, 85, 2500, 55)},
        {"Slapback", "A single close bounce behind a lead",
         Delay{.left{1, 2}, .right{1, 2}, .repeats{0},
               .highCut{5000}, .volume{45}}},
        {"Triplet trail", "Triplet echoes that fade into the next beat",
         Delay{.left{4, 3}, .right{4, 3}, .repeats{45}, .highCut{6300}, .volume{40}}},
        {"Dotted bounce", "An echo crosses to the other side every three steps",
         Delay{.left{3}, .right{3}, .repeats{55}, .volume{55}, .pingPong = true}},
        {"Skipping stones", "A quick left tap and a longer wait for the right",
         Delay{.left{1}, .right{3}, .repeats{60}, .highCut{8000}, .volume{45}, .pingPong = true}},
        {"Tape flutter", "Short repeats wobble and soften as they fade",
         Delay{.left{2}, .right{2}, .repeats{48}, .highCut{3200}, .volume{55}, .tape{75}}},
        {"Dub throw", "A worn echo drifts across the beat and back",
         Delay{.left{6}, .right{6}, .repeats{72}, .highCut{2200}, .volume{50}, .pingPong = true, .tape{45}}},
        {"Ducked lead", "The echoes step forward when the lead pauses",
         Delay{.left{3}, .right{5}, .repeats{55}, .highCut{5600}, .volume{65}, .duck{85}}},
        {"One bar later", "A quiet answer a full sixteen steps later", echoes(16, 16, 0, 6300, 40)},
        {"Cross rhythm", "Five steps on the left against seven on the right", echoes(5, 7, 48, 8000, 42)},
    };
}

Presets presetsOf(const Reverb& usual)
{
    const auto room = [&usual](int milliseconds, int lowCut, int highCut) {
        auto changed = usual;
        changed.length = ReverbLength{milliseconds};
        changed.lowCut = LowCut{lowCut};
        changed.highCut = HighCut{highCut};
        return changed;
    };
    auto late = usual;
    late.gapSync = true;
    late.gapSteps = ReverbGapSteps{10};
    return {
        {"Room", "A room of usual size", usual},
        {"Small room", "Close walls, and it is over at once", room(500, 200, 6300)},
        {"Hall", "A large room", room(3000, 200, 6300)},
        {"Cathedral", "A huge one, for slow sounds", room(5000, 200, 6300)},
        {"Dark", "Without the high tones, so it stays behind the song", room(2500, 200, 1800)},
        {"Thin and bright", "Without the low tones, so bass and kick stay clear", room(1800, 790, 13000)},
        {"Late", "It begins a whole step after the sound", late},
        {"Drum booth", "A tight room that thickens a snare", room(300, 320, 5000)},
        {"Bright tiles", "A quick splash of treble behind each hit", room(800, 450, 16000)},
        {"Wooden stage", "Warm reflections with plenty of low end", room(1200, 80, 4000)},
        {"Vocal plate", "A bright tail leaves the start of each word clear",
         Reverb{.length{2100}, .gap{65}, .lowCut{250}, .highCut{10000}, .volume{50}}},
        {"After the chord", "A long wash fills the spaces between chords",
         Reverb{.length{3800}, .gap{45}, .lowCut{160}, .volume{60}, .duck{80}}},
        {"Half beat gap", "A short room answers each hit two steps later",
         Reverb{.length{900}, .gapSync = true, .gapSteps{20}, .lowCut{360}, .volume{55}}},
        {"Octave mist", "A faint upper octave hangs above the notes",
         Reverb{.length{2700}, .lowCut{400}, .highCut{8900}, .volume{45}, .shimmer{28}}},
        {"Rising choir", "Octaves build into a high sustained chord",
         Reverb{.length{4500}, .gap{80}, .lowCut{280}, .highCut{11000}, .volume{40}, .shimmer{68}}},
    };
}

Presets presetsOf(const TrackFilter& usual)
{
    using Type = TrackFilter::Type;
    // The gain is in halves of a decibel. It brings back about as much loudness as the filter takes away from the
    // built-in sounds that somebody would use the preset for.
    const auto filter = [](Type type, int cutoff, int resonance, int gain) {
        return TrackFilter{.type = type,
                           .cutoff = Cutoff{cutoff},
                           .resonance = Resonance{resonance},
                           .gain = FilterGain{gain}};
    };
    return {
        {"Darker", "Takes the high tones away", usual},
        {"Under water", "Only the low tones get through", filter(Type::low, 360, 30, 7)},
        {"Only bass", "For a second track that plays the lowest tones", filter(Type::low, 130, 10, 4)},
        {"Thinner", "Takes the low tones away, so there is room for a bass", filter(Type::high, 320, 10, 3)},
        {"Only treble", "Only the highest tones are left", filter(Type::high, 3200, 15, 15)},
        {"Telephone", "Only the tones in the middle", filter(Type::band, 1600, 40, 16)},
        {"Whistle", "One tone stands out", filter(Type::band, 2000, 90, 14)},
        {"Sub cleanup", "Cut deep rumble steeply and keep the body of the bass",
         TrackFilter{.type = Type::high, .cutoff{40}, .resonance{5}, .slope = TrackFilter::Slope::of24}},
        {"Soft cymbals", "Round off the sharp top of a drum loop", filter(Type::low, 7200, 5, 1)},
        {"Hollow keys", "Take out the lows and add a small peak above them", filter(Type::high, 500, 48, 4)},
        {"Long sweep", "Open and close the top end over 32 steps",
         TrackFilter{.cutoff{1800}, .resonance{32}, .gain{3}, .wobble{60}, .steps{32}}},
        {"Beat drop", "The cutoff falls and snaps open on each beat",
         TrackFilter{.cutoff{900}, .resonance{46}, .gain{4}, .wobble{45}, .shape = TrackFilter::Shape::ramp}},
        {"Two tone", "Jump between two bands of sound every step",
         TrackFilter{.type = Type::band, .cutoff{1100}, .resonance{40}, .gain{8}, .wobble{30},
                     .shape = TrackFilter::Shape::square, .steps{2}}},
        {"Bass wah", "Loud plucks open a resonant low pass",
         TrackFilter{.cutoff{250}, .resonance{55}, .gain{4}, .follow{70}}},
        {"Soft attack", "The filter closes on loud hits and brightens as they fade",
         TrackFilter{.cutoff{6400}, .resonance{12}, .gain{2}, .follow{-55}}},
    };
}

Presets presetsOf(const Compressor& usual)
{
    // As on the sliders, but the gain in halves of a decibel.
    const auto squash = [](int threshold, int ratio, int attack, int release, int gain) {
        return Compressor{.threshold = CompressorThreshold{threshold},
                          .ratio = CompressorRatio{2 * ratio},
                          .attack = CompressorAttack{attack},
                          .release = CompressorRelease{release},
                          .gain = CompressorGain{gain}};
    };
    auto drums = squash(-26, 8, 5, 80, 20);
    drums.mix = CompressorMix{40};
    auto glue = squash(-14, 2, 35, 350, 3);
    glue.bassCut = CompressorBassCut{110};
    auto room = squash(-30, 12, 2, 220, 24);
    room.bassCut = CompressorBassCut{200};
    room.mix = CompressorMix{55};
    return {
        {"Even out", "Holds back only what is much too loud", usual},
        {"A little", "Hardly heard, and the tracks are more alike", squash(-12, 2, 20, 200, 3)},
        {"Together", "Makes one sound of several tracks", squash(-15, 3, 30, 300, 6)},
        {"Punch", "The start of each note stands out, for drums", squash(-18, 4, 40, 120, 10)},
        {"Squashed", "Everything is about as loud, also what was quiet", squash(-24, 10, 3, 100, 20)},
        {"Pumping", "All goes down with each kick and comes back slowly", squash(-30, 20, 1, 400, 24)},
        {"Fast peaks", "Tame sudden spikes and let go quickly", squash(-6, 12, 1, 50, 0)},
        {"Bass anchor", "Keep long bass notes steady without flattening the pluck", squash(-20, 4, 25, 250, 8)},
        {"Vocal ride", "Bring quieter syllables closer to the loud ones", squash(-21, 3, 6, 110, 9)},
        {"Snare attack", "Let the stick hit through and pull down the ring", squash(-16, 6, 18, 70, 6)},
        {"Long sustain", "Smooth out a held chord with a slow recovery", squash(-22, 3, 12, 900, 10)},
        {"Parallel drums", "Blend a dense drum sound under the original hits", drums},
        {"Light glue", "Keep the mix together without reacting to deep kicks", glue},
        {"Room crush", "Bring out the space around a kit behind the dry sound", room},
        {"Slow swell", "Keep the first part of each chord and soften the rest", squash(-18, 5, 100, 500, 5)},
    };
}

Presets presetsOf(const Eq& usual)
{
    using Type = EqBand::Type;
    enum Band : size_t { lowest, low, middle, high, highest };
    struct Change {
        Band band;
        Type type;
        int frequency;
        int halfDecibels;
    };
    const auto with = [&usual](std::initializer_list<Change> changes) {
        auto changed = usual;
        for (const auto& change : changes) {
            auto& band = changed.bands.at(change.band);
            band.type = change.type;
            band.frequency = EqFrequency{change.frequency};
            band.gain = EqGain{change.halfDecibels};
        }
        return changed;
    };
    return {
        {"Flat", "Changes nothing", usual},
        {"More bass", "Louder low tones", with({{lowest, Type::lowShelf, 100, 10}, {low, Type::bell, 300, -4}})},
        {"Clearer", "Less of what makes a sound muddy",
         with({{low, Type::bell, 300, -8}, {high, Type::bell, 3550, 4}})},
        {"Brighter", "Louder high tones", with({{highest, Type::highShelf, 8000, 10}})},
        {"Warmer", "More low tones and fewer high ones",
         with({{lowest, Type::lowShelf, 150, 6}, {highest, Type::highShelf, 6000, -8}})},
        {"In front", "Louder where the ear is best, for a melody",
         with({{low, Type::bell, 250, -4}, {high, Type::bell, 3000, 8}})},
        {"No rumble", "Takes only the lowest tones away", with({{lowest, Type::highPass, 100, 0}})},
        {"Old radio", "Only the middle is left",
         with({{lowest, Type::highPass, 400, 0}, {middle, Type::bell, 1500, 12}, {highest, Type::lowPass, 3550, 0}})},
        {"Kick focus", "Lift the thump and trim the boxy sound above it",
         with({{lowest, Type::bell, 63, 8}, {low, Type::bell, 400, -7}})},
        {"Bass definition", "Cut subsonic rumble and bring out the pluck",
         with({{lowest, Type::highPass, 32, 0}, {middle, Type::bell, 850, 7}})},
        {"Soft consonants", "Ease the hiss in a sharp voice", with({{high, Type::bell, 6700, -8}})},
        {"Snare body", "Add weight below the snap and lift the stick hit",
         with({{low, Type::bell, 200, 6}, {high, Type::bell, 4500, 5}})},
        {"Under the vocal", "Leave space in the middle for a singer", with({{middle, Type::bell, 2000, -9}})},
        {"Air and space", "Clear the lows and lift the very top",
         with({{lowest, Type::highPass, 180, 0}, {highest, Type::highShelf, 11800, 7}})},
        {"Muffled room", "Roll off the highs and bring out the low mids",
         with({{low, Type::bell, 250, 5}, {highest, Type::lowPass, 2500, 0}})},
    };
}

Presets presetsOf(const Pumper& usual)
{
    const auto duck = [&usual](int steps, int depth) {
        auto changed = usual;
        changed.steps = PumperSteps{steps};
        changed.depth = PumperDepth{depth};
        return changed;
    };
    auto swell = duck(16, 90);
    swell.release = PumperRelease{95};
    auto offBeat = duck(4, 70);
    offBeat.shift = PumperShift{50};
    return {
        {"On every beat", "The sound makes room for a kick on every beat", usual},
        {"A little", "The same, and hardly noticed", duck(4, 35)},
        {"Deep", "Silence on every beat", duck(4, 100)},
        {"Fast", "Twice on every beat", duck(2, 70)},
        {"Slow swell", "The sound grows slowly over 16 steps", swell},
        {"Off the beat", "It goes away between the beats", offBeat},
        {"Half time", "On every second beat", duck(8, 70)},
        {"Quick dip", "Leaves a short gap for the kick and brings the bass straight back",
         Pumper{.depth = PumperDepth{85}, .release = PumperRelease{20}, .shape = PumperShape{15}}},
        {"Bass only", "Ducks only the bass below 120 Hz",
         Pumper{.depth = PumperDepth{90}, .release = PumperRelease{45}, .bassOnly = PumperBass{120}}},
        {"Late rise", "Holds a pad back until the end of each beat",
         Pumper{.depth = PumperDepth{95}, .hold = PumperHold{25}, .release = PumperRelease{70},
                .shape = PumperShape{85}}},
        {"Sixteenth pulse", "Gives a sustained note four light dips per beat", duck(1, 45)},
        {"Dotted eighth", "Shifts the accent across the beat with a dip every three steps", duck(3, 80)},
        {"Dotted quarter", "Makes room for a kick every six steps", duck(6, 95)},
        {"Backbeat", "Ducks on beats two and four of a four-beat bar",
         Pumper{.steps = PumperSteps{8}, .depth = PumperDepth{80}, .release = PumperRelease{25},
                .shift = PumperShift{50}}},
        {"Long breath", "Fades down and back up once in 16 steps",
         Pumper{.steps = PumperSteps{16}, .depth = PumperDepth{55}, .attack = PumperAttack{40},
                .release = PumperRelease{55}}},
    };
}

Presets presetsOf(const TubeDrive& usual)
{
    const auto dirt = [](int drive, int tone, int decibels) {
        return TubeDrive{
            .drive = TubeDriveAmount{drive}, .tone = TubeDriveTone{tone}, .volume = TubeDriveVolume{2 * decibels}};
    };
    return {
        {"Warm", "Some dirt, as from an amplifier that is up a little too far", usual},
        {"A little", "Hardly dirty, but fuller", dirt(15, 40, 0)},
        {"Dirty", "Plain to hear on every note", dirt(65, 55, 0)},
        {"Dark dirt", "Dirt without sharp high tones, for a bass", dirt(60, 20, 0)},
        {"Sharp", "Bright dirt that cuts through the others", dirt(60, 85, 0)},
        {"All the way", "As dirty as it gets", dirt(100, 60, 0)},
        {"Tape keys", "Softens the high notes of an electric piano",
         TubeDrive{.drive = TubeDriveAmount{30}, .tone = TubeDriveTone{30}, .mode = TubeDrive::Mode::tape}},
        {"Tape drums", "Rounds off hard snare hits and keeps the lows below 110 Hz clean",
         TubeDrive{.drive = TubeDriveAmount{65}, .tone = TubeDriveTone{55}, .cleanBass = TubeDriveBass{110},
                   .mode = TubeDrive::Mode::tape}},
        {"Hot tape", "Thick tape distortion for sustained chords",
         TubeDrive{.drive = TubeDriveAmount{90}, .tone = TubeDriveTone{40}, .mode = TubeDrive::Mode::tape}},
        {"Bass rasp", "Adds grit above 190 Hz and keeps the low notes clear",
         TubeDrive{.drive = TubeDriveAmount{80}, .tone = TubeDriveTone{75}, .cleanBass = TubeDriveBass{190}}},
        {"Snare crack", "Adds a hard bright edge to the attack",
         TubeDrive{.drive = TubeDriveAmount{45}, .tone = TubeDriveTone{85}, .mode = TubeDrive::Mode::transistor}},
        {"Clipped lead", "Hard clipping with softer highs for a single melody",
         TubeDrive{.drive = TubeDriveAmount{85}, .tone = TubeDriveTone{35}, .mode = TubeDrive::Mode::transistor}},
        {"Light sparkle", "Adds a little brightness to a clean pluck", dirt(20, 80, 0)},
        {"Muted chords", "Takes the edge off bright chords with a little drive", dirt(35, 10, 0)},
        {"Lead boost", "Bright overdrive with two decibels of output gain", dirt(75, 70, 2)},
    };
}

Presets presetsOf(const Amp& usual)
{
    using Model = Amp::Model;
    const auto amp = [](Model model, int gain, int bass, int mid, int treble, int decibels) {
        return Amp{.gain = AmpGain{gain},
                   .bass = AmpBass{bass},
                   .mid = AmpMid{mid},
                   .treble = AmpTreble{treble},
                   .volume = AmpVolume{2 * decibels},
                   .model = model};
    };
    // Volume makes up for what the others do, so that most sounds stay about as loud.
    return {
        {"Crunch", "Loud notes get dirty, and quiet ones stay nearly clean", usual},
        {"Acoustic", "Wide and clear, with a little body and even loudness", amp(Model::acoustic, 50, 50, 50, 55, 0)},
        {"American clean", "Glassy and scooped, stays clean for long", amp(Model::americanClean, 25, 50, 45, 60, 0)},
        {"Tweed", "Small and warm, breaks up early and softly", amp(Model::americanTweed, 55, 55, 60, 50, -1)},
        {"Chime", "Bright and jangling, rough when pushed", amp(Model::britishChime, 50, 45, 55, 70, -1)},
        {"Metal", "Tight low end with a lot of gain", amp(Model::metal, 75, 55, 45, 65, -1)},
        {"Deep bass", "Deep and round, growls when pushed", amp(Model::bass, 35, 70, 45, 30, -2)},
        {"Tiny radio", "Thin and broken, as from a pocket radio", amp(Model::tinyRadio, 60, 20, 80, 40, -2)},
        {"Jazz chords", "Warm clean chords with less pick noise", amp(Model::americanClean, 20, 60, 65, 20, -1)},
        {"Funk chops", "Thin bright chords leave room for the bass", amp(Model::americanClean, 30, 20, 35, 85, 0)},
        {"Slide guitar", "Brings out the middle of a sustained note", amp(Model::americanTweed, 80, 35, 80, 45, -2)},
        {"Rock rhythm", "Cuts the lows for tight overdriven chords", amp(Model::britishCrunch, 70, 30, 60, 65, -1)},
        {"Singing lead", "High gain with strong mids and softer highs", amp(Model::metal, 85, 40, 75, 35, -2)},
        {"Picked bass", "Brings out the attack of each bass note", amp(Model::bass, 60, 45, 65, 75, -1)},
        {"Even strum", "Evens out hard strums and cuts the low mids", amp(Model::acoustic, 85, 45, 25, 65, 0)},
    };
}

Presets presetsOf(const Fuzz& usual)
{
    const auto dirt = [](int drive, int torn, int tone, int decibels = 0) {
        return Fuzz{.drive = FuzzDrive{drive},
                    .fuzz = FuzzAmount{torn},
                    .tone = FuzzTone{tone},
                    .volume = FuzzVolume{2 * decibels}};
    };
    return {
        {"Thick", "Full lows and soft highs, and each note sings on", usual},
        {"A little", "Some dirt around the clean sound", dirt(25, 0, 45, 1)},
        {"Endless", "Holds a note as long as it can, for a melody", dirt(100, 0, 60)},
        {"Heavy", "Dark and full, for a bass", dirt(75, 0, 15)},
        {"Bright", "Cuts through the others and keeps its lows", dirt(65, 0, 85)},
        {"Rough", "Thick, with torn edges", dirt(60, 40, 50)},
        {"Torn", "Two notes at once tear each other", dirt(75, 85, 65)},
        {"All the way", "As dirty and torn as it gets", dirt(100, 100, 75)},
        {"Octave lead", "Adds a clear upper octave to single notes",
         Fuzz{.drive = FuzzDrive{70}, .tone = FuzzTone{75}, .octave = FuzzOctave{90}}},
        {"Bass harmonics", "Blends a little octave into a dark bass line",
         Fuzz{.drive = FuzzDrive{50}, .tone = FuzzTone{25}, .octave = FuzzOctave{35}}},
        {"Gated riff", "Cuts the tails short between loud notes",
         Fuzz{.drive = FuzzDrive{65}, .fuzz = FuzzAmount{25}, .starve = FuzzStarve{65}}},
        {"Fading battery", "Makes the end of each chord sputter",
         Fuzz{.drive = FuzzDrive{45}, .fuzz = FuzzAmount{65}, .tone = FuzzTone{40}, .starve = FuzzStarve{35}}},
        {"Octave stabs", "Short bright bursts with a ragged upper octave",
         Fuzz{.drive = FuzzDrive{80}, .fuzz = FuzzAmount{45}, .tone = FuzzTone{85},
              .octave = FuzzOctave{65}, .starve = FuzzStarve{50}}},
        {"Velvet sustain", "Keeps long notes smooth and rolls off the highs", dirt(90, 0, 25)},
        {"Snare buzz", "Adds a bright rasp with little sustain", dirt(30, 75, 90)},
    };
}

Presets presetsOf(const Crusher& usual)
{
    const auto crush = [](int bits, int rate, int jitter, int tone, std::optional<int> cleanBass = std::nullopt,
                          int halfDecibels = 0) {
        return Crusher{.bits = CrusherBits{bits},
                       .rate = CrusherRate{rate},
                       .jitter = CrusherJitter{jitter},
                       .tone = CrusherTone{tone},
                       .cleanBass = cleanBass ? std::optional<CrusherBass>{CrusherBass{*cleanBass}} : std::nullopt,
                       .volume = CrusherVolume{halfDecibels}};
    };
    return {
        {"Usual", "As the effect comes into the rack", usual},
        {"12-bit sampler", "Warm sampler grit with soft highs", crush(12, 24000, 15, 65)},
        {"8-bit console", "Crisp retro crunch with bright edges", crush(8, 16000, 0, 85)},
        {"Clean sub crush", "Crushed highs above an untouched low end", crush(4, 11000, 10, 75, 190)},
        {"4-bit grit", "Raw open crunch with every sharp edge kept", crush(4, 12000, 0, 100, 110, -2)},
        {"Lo-fi radio", "Dark and narrow, like a worn broadcast", crush(6, 5600, 25, 20, std::nullopt, 4)},
        {"Jitter dust", "Heavy jitter that turns aliasing into soft dust", crush(7, 6400, 85, 55, 140, 2)},
        {"Broken chip", "Severe low-rate sputter with an unsteady clock", crush(2, 1800, 40, 45, std::nullopt, -2)},
        {"Drum grain", "Adds grain to drum tails at full sample rate", crush(5, 48000, 0, 95)},
        {"Soft keys", "Rounds off the highs of a sampled piano", crush(10, 20000, 5, 30)},
        {"Metallic hats", "Folds high cymbal tones down into a steady clang", crush(14, 7500, 0, 100)},
        {"Bass fizz", "Leaves the lows clean and adds jitter above 110 Hz", crush(6, 14000, 65, 90, 110)},
        {"Pixel lead", "Coarse volume steps for a bright lead", crush(3, 32000, 0, 80, std::nullopt, -2)},
        {"Dusty drums", "Keeps the kick clear under a noisy snare", crush(8, 4200, 70, 40, 190)},
        {"Hollow bells", "Adds low ringing overtones with a slow steady clock", crush(12, 2700, 0, 65)},
    };
}

Presets presetsOf(const Distortion& usual)
{
    using Ball = Distortion::Ball;
    const auto dirt = [](int gain, int bass, int treble, int scoop, int sweetSpot, int magic, Ball ball, int steps,
                         int halfDecibels = 0) {
        return Distortion{.gain = DistortionGain{gain},
                          .bass = DistortionBass{bass},
                          .treble = DistortionTreble{treble},
                          .scoop = DistortionScoop{scoop},
                          .sweetSpot = DistortionSweetSpot{sweetSpot},
                          .volume = DistortionVolume{halfDecibels},
                          .magic = DistortionMagic{magic},
                          .ball = ball,
                          .sync = true,
                          .steps = DistortionSteps{steps}};
    };
    auto wild = dirt(85, 60, 65, 35, 1600, 90, Ball::shoot, 4, -2);
    wild.sync = false;
    wild.speed = DistortionSpeed{25};
    return {
        {"Crunch", "Hard-edged rock crunch, clean of phaser", usual},
        {"Scooped wall", "Hollowed mids and a tight heavy edge", dirt(90, 65, 65, 60, 820, 0, Ball::roll, 4, -2)},
        {"Mid bite", "Lifted mids that cut straight through the mix", dirt(70, 45, 55, -55, 1400, 0, Ball::roll, 4, -2)},
        {"Clean phaser", "No distortion, just a smooth rolling phaser", dirt(0, 50, 50, 0, 650, 70, Ball::roll, 8)},
        {"Talking dirt", "Distortion inside a sweeping phaser loop", dirt(65, 50, 55, 20, 1200, 55, Ball::roll, 4)},
        {"Pinball lead", "Each new note launches the pinball between bumpers",
         dirt(75, 45, 60, -20, 920, 75, Ball::shoot, 4)},
        {"Wild wizard", "Fast pinball bounces through heavy dirt", wild},
        {"Bass grit", "Add a low growl and soften the top of a bass line",
         dirt(38, 65, 28, -15, 525, 0, Ball::roll, 4, -2)},
        {"Bright strum", "Light drive and less bass for open chords",
         dirt(22, 32, 68, 15, 650, 0, Ball::roll, 4)},
        {"Nasal lead", "Push the upper mids and trim both ends for a solo",
         dirt(55, 25, 32, -70, 1600, 0, Ball::roll, 4, -4)},
        {"Muted chug", "Heavy drive with a low mid cut and less treble",
         dirt(82, 58, 35, 48, 525, 0, Ball::roll, 4, -2)},
        {"Slow phase", "A low sweep over 16 steps behind lightly driven chords",
         dirt(25, 50, 48, 0, 525, 48, Ball::roll, 16)},
        {"Clean bounce", "Each note sets off a bright phaser without drive",
         dirt(0, 50, 50, 0, 1600, 80, Ball::shoot, 2)},
        {"Three-step growl", "A deep sweep that shifts against a four-step beat",
         dirt(58, 60, 42, -20, 650, 72, Ball::roll, 3, -3)},
        {"Long ricochet", "Let the phaser bounce through a sustained lead note",
         dirt(48, 38, 58, -30, 1200, 65, Ball::shoot, 12, -2)},
    };
}

Presets presetsOf(const Gate& usual)
{
    const auto door = [](int threshold, int attack, int hold, int release) {
        return Gate{.threshold = GateThreshold{threshold},
                    .attack = GateAttack{attack},
                    .hold = GateHold{hold},
                    .release = GateRelease{release}};
    };
    return {
        {"Short ends", "A sound that dies away is over earlier", usual},
        {"Quiet ends", "Only what one hardly hears any more goes away", door(-45, 1, 200, 300)},
        {"Tight", "Only the loud start of each sound is left", door(-12, 1, 10, 20)},
        {"Soft ends", "Each sound fades out softly", door(-24, 1, 100, 600)},
        {"Shut at once", "It stays open for a moment and is silent right after that, for large drums",
         door(-20, 1, 250, 10)},
        {"Soft start", "Takes the click from the start of each sound", door(-30, 100, 100, 200)},
        {"Between phrases", "Lower noise in the gaps without cutting the track to silence",
         Gate{.threshold{-42}, .attack{3}, .hold{150}, .release{200}, .range{18}}},
        {"Keep the room", "Lower the room sound by 6 dB between drum hits",
         Gate{.threshold{-26}, .attack{1}, .hold{60}, .release{120}, .range{6}}},
        {"Snare snap", "Keep the crack of a snare and cut the ring short", door(-22, 1, 45, 30)},
        {"Kick body", "Let the low thump through before closing the gate", door(-28, 2, 120, 60)},
        {"Soft pluck", "Round off the pick attack and keep a short tail", door(-32, 14, 40, 90)},
        {"Bass sustain", "Stay open across small gaps between bass notes", door(-36, 5, 300, 180)},
        {"Long fade", "Give a held chord a full second to fade away", door(-27, 20, 200, 1000)},
        {"Gated wash", "Hold a reverb tail for half a second then cut it off", door(-34, 1, 500, 20)},
        {"Slow chords", "Swell into each chord and let it linger", door(-38, 80, 350, 700)},
    };
}

Presets presetsOf(const Tremolo& usual)
{
    const auto wave = [](int steps, int depth, int shape, int stereo) {
        return Tremolo{.steps = TremoloSteps{steps},
                       .depth = TremoloDepth{depth},
                       .shape = TremoloShape{shape},
                       .stereo = TremoloStereo{stereo}};
    };
    auto flutter = wave(2, 40, 0, 50);
    flutter.sync = false;
    flutter.speed = TremoloSpeed{80};
    auto tranceGate = wave(1, 100, 85, 40);
    tranceGate.useSteps = true;
    auto pingPongChop = wave(1, 100, 75, 100);
    pingPongChop.useSteps = true;
    pingPongChop.patternLength = TremoloPatternLength::of8;
    return {
        {"Gentle", "The sound swings softly, twice on every beat", usual},
        {"On the beat", "One wave on every beat, the same on both sides", wave(4, 60, 0, 0)},
        {"Chopped", "Loud and silent in turn, twice on every beat", wave(2, 100, 100, 0)},
        {"Side to side", "The sound goes from one side to the other and back", wave(8, 100, 0, 100)},
        {"Slow tide", "It comes and goes once in 16 steps", wave(16, 80, 0, 0)},
        {"Flutter", "Fast and light, whatever the tempo is", flutter},
        {"Trance gate", "Sixteen-step rhythmic chop synced to the pattern", tranceGate},
        {"Ping-pong chop", "Eight-step stereo bounce across both ears", pingPongChop},
        {"Quiet pulse", "A small dip every two beats under a melody", wave(8, 25, 0, 0)},
        {"Three-step swing", "Shift the accent across the beat every three steps", wave(3, 78, 35, 0)},
        {"Sixteenth chop", "Cut a held note into four short bursts per beat", wave(1, 100, 95, 0)},
        {"Wide ripple", "A shallow left and right sway on each beat", wave(4, 38, 0, 100)},
        {"Stereo switch", "Alternate sides sharply twice per beat", wave(4, 100, 95, 100)},
        {"Dotted swell", "Fade out and back over six steps", wave(6, 100, 0, 0)},
        {"Long blocks", "Hold the sound high then low over a 16-step cycle", wave(16, 65, 90, 0)},
    };
}

Presets presetsOf(const Vinyl& usual)
{
    return {
        {"1970s Crate", "Warm stereo with light wear and a few ticks", usual},
        {"1920s Shellac", "A narrow, scratchy sound for an old dance tune",
         Vinyl{.year{1920}, .wear{65}, .crackle{55}, .warp{12}, .noise{35}}},
        {"1950s Lounge", "Bring a small band close together with a soft top end",
         Vinyl{.year{1954}, .wear{32}, .crackle{12}, .warp{8}, .noise{10}}},
        {"Dusty Lo-Fi", "Worn grooves and loud pops for a drum loop",
         Vinyl{.year{1973}, .wear{82}, .crackle{78}, .warp{28}, .noise{40}}},
        {"Warped Thrift", "Let held chords bend with each turn of the record",
         Vinyl{.year{1968}, .wear{42}, .crackle{25}, .warp{85}, .noise{18}}},
        {"Subtle Warmth", "Blend in a little soft colour without the clicks",
         Vinyl{.year{1978}, .wear{30}, .crackle{0}, .warp{4}, .noise{0}, .mix{35}}},
        {"Clean 1990", "A wide stereo pressing with a quiet surface",
         Vinyl{.year{1990}, .wear{0}, .crackle{0}, .warp{0}, .noise{0}}},
        {"Quiet Shellac", "Narrow a piano to an early record sound without surface noise",
         Vinyl{.year{1930}, .wear{18}, .crackle{0}, .warp{0}, .noise{0}}},
        {"Dance Hall", "Soften the brass and add a faint hiss to a horn section",
         Vinyl{.year{1942}, .wear{45}, .crackle{4}, .warp{5}, .noise{16}}},
        {"Worn Single", "Dull sharp cymbals without bending the pitch",
         Vinyl{.year{1963}, .wear{88}, .crackle{10}, .warp{0}, .noise{6}}},
        {"Dust Clicks", "Scatter pops over a bright loop at steady pitch",
         Vinyl{.year{1988}, .wear{5}, .crackle{62}, .warp{0}, .noise{0}}},
        {"Unsteady Piano", "Let the pitch drift without any hiss or clicks",
         Vinyl{.year{1985}, .wear{8}, .crackle{0}, .warp{38}, .noise{0}}},
        {"Needle Hiss", "Add steady surface noise without pops",
         Vinyl{.year{1980}, .wear{12}, .crackle{0}, .warp{0}, .noise{48}}},
        {"Bent Single", "Blend a warped record with the original chords",
         Vinyl{.year{1965}, .wear{35}, .crackle{0}, .warp{70}, .noise{0}, .mix{45}}},
        {"Faded Drums", "Keep the dry attack over a layer of worn grooves and dust",
         Vinyl{.year{1948}, .wear{72}, .crackle{45}, .warp{6}, .noise{22}, .mix{32}}},
    };
}

Presets presetsOf(const Flanger& usual)
{
    return {
        {"Classic Jet", "A bright rising and falling sweep", usual},
        {"Through-Zero Tape", "The two sounds cancel as they pass each other",
         Flanger{.depth = FlangerDepth{100}, .feedback = FlangerFeedback{0}, .stereo = FlangerStereo{0},
                 .throughZero = true}},
        {"Hollow Metallic", "Inverted feedback for a hollow metallic ring",
         Flanger{.speed = FlangerSpeed{65}, .delay = FlangerDelay{28}, .feedback = FlangerFeedback{-75}}},
        {"Slow Sweep", "One wide sweep over 64 steps",
         Flanger{.sync = true, .steps = FlangerSteps{64}, .depth = FlangerDepth{90}}},
        {"Stereo Wide", "The left and right sweeps move in opposite directions",
         Flanger{.speed = FlangerSpeed{25}, .depth = FlangerDepth{80}, .stereo = FlangerStereo{100}}},
        {"Subtle Shimmer", "A little fast movement behind the dry sound",
         Flanger{.speed = FlangerSpeed{210}, .depth = FlangerDepth{20}, .delay = FlangerDelay{8},
                 .feedback = FlangerFeedback{15}, .mix = FlangerMix{22}}},
        {"Deep Comb", "A long delay with strong resonant peaks",
         Flanger{.speed = FlangerSpeed{12}, .depth = FlangerDepth{45}, .delay = FlangerDelay{60},
                 .feedback = FlangerFeedback{82}}},
        {"Beat Sweep", "Sweep both sides together once per beat",
         Flanger{.sync = true, .steps = FlangerSteps{4}, .depth = FlangerDepth{72}, .stereo = FlangerStereo{0}}},
        {"Dotted Comb", "A hollow sweep that repeats every six steps",
         Flanger{.sync = true, .steps = FlangerSteps{6}, .delay = FlangerDelay{32}, .feedback = FlangerFeedback{-48}}},
        {"Tape Dip", "Sweep both sides through zero together over a 16-step cycle",
         Flanger{.sync = true, .depth = FlangerDepth{85}, .feedback = FlangerFeedback{0},
                 .stereo = FlangerStereo{0}, .throughZero = true}},
        {"Slow Hollow", "A low hollow sweep under a sustained chord",
         Flanger{.speed = FlangerSpeed{8}, .depth = FlangerDepth{65}, .delay = FlangerDelay{72},
                 .feedback = FlangerFeedback{-58}, .mix = FlangerMix{38}}},
        {"High Whistle", "A short delay with bright peaks for hi-hats",
         Flanger{.speed = FlangerSpeed{48}, .depth = FlangerDepth{35}, .delay = FlangerDelay{5},
                 .feedback = FlangerFeedback{75}, .mix = FlangerMix{30}}},
        {"Fast Wobble", "Let the pitch of a held note waver five times a second",
         Flanger{.speed = FlangerSpeed{500}, .depth = FlangerDepth{24}, .delay = FlangerDelay{35},
                 .feedback = FlangerFeedback{0}, .stereo = FlangerStereo{0}, .mix = FlangerMix{100}}},
        {"Wide Double", "Blend a long moving delay with the dry sound on opposite sides",
         Flanger{.speed = FlangerSpeed{55}, .depth = FlangerDepth{28}, .delay = FlangerDelay{88},
                 .feedback = FlangerFeedback{5}, .stereo = FlangerStereo{100}, .mix = FlangerMix{35}}},
        {"Two-Beat Jet", "A strong rising and falling whistle every eight steps",
         Flanger{.sync = true, .steps = FlangerSteps{8}, .depth = FlangerDepth{95}, .delay = FlangerDelay{22},
                 .feedback = FlangerFeedback{68}, .stereo = FlangerStereo{70}}},
    };
}

Presets presetsOf(const TinySpeaker& usual)
{
    using Speaker = TinySpeaker::Speaker;
    return {
        {"Pocket Radio", "A small radio with fresh batteries", usual},
        {"Telephone Call", "Thin out a voice and bring the words forward",
         TinySpeaker{.speaker = Speaker::phone, .size{43}, .dirt{12}}},
        {"Plastic Toy", "A bright rattle for drums and short notes",
         TinySpeaker{.speaker = Speaker::toy, .size{28}, .dirt{58}, .volume{-30}}},
        {"Late Night TV", "A larger box with a little background hiss",
         TinySpeaker{.speaker = Speaker::oldTv, .size{80}, .dirt{18}, .noise{16}}},
        {"Street Megaphone", "Push a voice through a loud, gritty horn",
         TinySpeaker{.speaker = Speaker::megaphone, .size{60}, .dirt{75}, .volume{-40}}},
        {"Dying Batteries", "Let held notes sag and cut out as they fade",
         TinySpeaker{.size{65}, .dirt{38}, .battery{6}, .noise{10}, .volume{60}}},
        {"Broken Handheld", "A tiny speaker with heavy breakup and crackling static",
         TinySpeaker{.speaker = Speaker::toy, .size{20}, .dirt{92}, .battery{22}, .noise{70}, .volume{40}}},
        {"Desk Intercom", "Keep speech clear through a small horn",
         TinySpeaker{.speaker = Speaker::megaphone, .size{35}, .dirt{8}}},
        {"Clock Radio", "Give keys a thin sound with a little hiss",
         TinySpeaker{.size{16}, .dirt{14}, .noise{9}}},
        {"Arcade Cabinet", "Put a crunchy midrange on bass riffs",
         TinySpeaker{.speaker = Speaker::toy, .size{85}, .dirt{52}, .volume{-25}}},
        {"Bad Connection", "Make the ends of words break up over a noisy line",
         TinySpeaker{.speaker = Speaker::phone, .size{26}, .dirt{44}, .battery{14}, .noise{28}, .volume{30}}},
        {"Clean TV", "Play a mix through a large clean TV speaker",
         TinySpeaker{.speaker = Speaker::oldTv, .size{98}, .dirt{0}}},
        {"Fuzz Radio", "Colour loud snare hits with heavy radio distortion",
         TinySpeaker{.size{74}, .dirt{88}, .volume{-45}}},
        {"Toy Piano", "Give short melodies a small box resonance with little grit",
         TinySpeaker{.speaker = Speaker::toy, .size{45}, .dirt{6}}},
        {"Rally Horn", "Make sustained shouts sputter as the battery runs low",
         TinySpeaker{.speaker = Speaker::megaphone, .size{88}, .dirt{54}, .battery{12}, .noise{6}, .volume{25}}},
    };
}

Presets presetsOf(const Stutter& usual)
{
    return {
        {"Classic Fill", "Repeat half a step at the end of every 16 steps", usual},
        {"Fast Glitch", "A quick roll of eighth-step repeats every eight steps",
         Stutter{.length = StutterLength{1}, .every = StutterEvery{3}}},
        {"Reverse Chop", "Play each slice backwards with a gap before the next",
         Stutter{.length = StutterLength{5}, .reverse = true, .chop = true}},
        {"Rising Stutter", "Repeat two semitones above the original and swell",
         Stutter{.length = StutterLength{2}, .pitch = StutterPitch{2}, .fade = StutterFade{50}}},
        {"Tape Drag", "Slow the repeats to a crawl as they fade out",
         Stutter{.length = StutterLength{7}, .fade = StutterFade{-60}, .slowDown = StutterSlow{95}}},
        {"Random Spark", "Give every four steps a one-in-four chance of a short burst",
         Stutter{.length = StutterLength{2}, .every = StutterEvery{2}, .chance = StutterChance{25}, .chop = true}},
        {"Manual Hold", "Repeat only when you or an automation note switch Hold on", Stutter{.every = StutterEvery{0}}},
        {"Triplet Roll", "Fit three quick repeats into the last step of every eight",
         Stutter{.length = StutterLength{3}, .every = StutterEvery{3}}},
        {"Low Fill", "Pitch the repeats down three semitones at the end of every 16 steps",
         Stutter{.length = StutterLength{2}, .pitch = StutterPitch{-3}, .fade = StutterFade{-28}}},
        {"Skip a Step", "Replay the previous step backwards every other step",
         Stutter{.length = StutterLength{7}, .every = StutterEvery{1}, .reverse = true}},
        {"Snare Rattle", "Fade out a very fast roll every 32 steps",
         Stutter{.length = StutterLength{0}, .every = StutterEvery{5}, .fade = StutterFade{-78}}},
        {"Broken Beat", "Give each eight-step phrase an even chance of a gated repeat",
         Stutter{.length = StutterLength{7}, .every = StutterEvery{3}, .chance = StutterChance{50}, .chop = true}},
        {"Backspin", "Slow a backwards beat at the end of every 64 steps",
         Stutter{.length = StutterLength{10}, .every = StutterEvery{6}, .slowDown = StutterSlow{55}, .reverse = true}},
        {"Gated Swell", "Build up four short pulses with gaps every four steps",
         Stutter{.length = StutterLength{2}, .every = StutterEvery{2}, .fade = StutterFade{75}, .chop = true}},
        {"Dotted Loop", "Repeat a step and a half twice every 16 steps",
         Stutter{.length = StutterLength{8}}},
    };
}

Presets presetsOf(const RingMod& usual)
{
    using Direction = RingMod::Direction;
    return {
        {"Classic Bell", "A sine at 220 Hz adds a pair of bell tones to each note", usual},
        {"In-Tune Harmonics", "Follow the melody an octave up for a bright overtone",
         RingMod{.transpose = RingModTranspose{12}, .followNotes = true, .mix = RingModMix{75}}},
        {"Shift Up", "Lift every tone by 50 Hz",
         RingMod{.frequency = RingModFrequency{50}, .direction = Direction::up, .mix = RingModMix{100}}},
        {"Deep Shift Down", "Pull each tone down by 100 Hz",
         RingMod{.frequency = RingModFrequency{100}, .direction = Direction::down, .mix = RingModMix{100}}},
        {"Robot Voice", "A low square wave gives speech a metallic edge",
         RingMod{.frequency = RingModFrequency{32}, .wave = RingModWave{100}, .mix = RingModMix{70}}},
        {"Wobble Sci-Fi", "A saw wave swings up and down once a beat",
         RingMod{.wave = RingModWave{67}, .wobble = RingModWobble{45}, .sync = true, .mix = RingModMix{65}}},
        {"Subtle Shimmer", "Blend in a quiet second tone that drifts above the first",
         RingMod{.frequency = RingModFrequency{10}, .direction = Direction::up, .wobble = RingModWobble{12},
                 .speed = RingModSpeed{25}, .mix = RingModMix{18}}},
        {"Low Flutter", "Pulse under a held chord with a 13 Hz sine wave",
         RingMod{.frequency = RingModFrequency{13}, .mix = RingModMix{38}}},
        {"Triangle Chime", "Give plucked notes a bright metallic tail",
         RingMod{.frequency = RingModFrequency{630}, .wave = RingModWave{33}, .mix = RingModMix{42}}},
        {"Fifth Above", "Tune the carrier seven semitones above each note",
         RingMod{.transpose = RingModTranspose{7}, .followNotes = true, .mix = RingModMix{60}}},
        {"Bass Double", "Blend in a tone an octave below a single bass note",
         RingMod{.transpose = RingModTranspose{-12}, .direction = Direction::down, .followNotes = true,
                 .mix = RingModMix{36}}},
        {"Falling Cymbals", "Shift cymbals down by 360 Hz under the dry hits",
         RingMod{.frequency = RingModFrequency{360}, .direction = Direction::down, .mix = RingModMix{48}}},
        {"Slow Siren", "Sweep a high tone up and down over 16 steps",
         RingMod{.frequency = RingModFrequency{890}, .wobble = RingModWobble{62}, .sync = true,
                 .steps = RingModSteps{16}, .mix = RingModMix{30}}},
        {"Buzzing Reed", "Add a low saw buzz to a lead line",
         RingMod{.frequency = RingModFrequency{80}, .wave = RingModWave{67}, .mix = RingModMix{55}}},
        {"Quick Warble", "Shake the upward shift six times a second",
         RingMod{.frequency = RingModFrequency{71}, .direction = Direction::up, .wobble = RingModWobble{36},
                 .speed = RingModSpeed{600}, .mix = RingModMix{54}}},
    };
}

Presets presetsOf(const Chorus& usual)
{
    return {
        {"Classic", "Three gently moving voices around the original sound", usual},
        {"Warm 80s", "Two soft voices with a little more pitch movement",
         Chorus{.speed = ChorusSpeed{85}, .depth = ChorusDepth{55}, .voices = ChorusVoices{2}, .warm = true}},
        {"Wide Ensemble", "Eight voices across the full stereo field",
         Chorus{.speed = ChorusSpeed{40}, .voices = ChorusVoices{8}, .stereo = ChorusStereo{100}, .mix = ChorusMix{65}}},
        {"Clean Sub", "A wide top with the bass held steady in the centre",
         Chorus{.depth = ChorusDepth{35}, .voices = ChorusVoices{4}, .cleanBass = ChorusBass{150}}},
        {"Vibrato", "One voice bends in pitch with no original sound underneath",
         Chorus{.speed = ChorusSpeed{450}, .depth = ChorusDepth{12}, .voices = ChorusVoices{1},
                .stereo = ChorusStereo{0}, .mix = ChorusMix{100}}},
        {"Slow Drift", "One slow sweep every eight beats",
         Chorus{.sync = true, .steps = ChorusSteps{32}, .depth = ChorusDepth{70}, .mix = ChorusMix{40}}},
        {"Lush Pad", "Six warm voices spread out behind sustained chords",
         Chorus{.speed = ChorusSpeed{28}, .depth = ChorusDepth{60}, .voices = ChorusVoices{6},
                .stereo = ChorusStereo{90}, .warm = true, .mix = ChorusMix{55}}},
        {"Vocal Double", "Tuck one moving copy behind a centred vocal",
         Chorus{.speed = ChorusSpeed{35}, .depth = ChorusDepth{24}, .voices = ChorusVoices{1},
                .stereo = ChorusStereo{0}, .mix = ChorusMix{32}}},
        {"Spinning Organ", "Add a fast shallow swirl to held organ chords",
         Chorus{.speed = ChorusSpeed{580}, .depth = ChorusDepth{9}, .voices = ChorusVoices{2},
                .stereo = ChorusStereo{95}, .mix = ChorusMix{46}}},
        {"Bass Strings", "Keep the lows steady and soften the moving upper strings",
         Chorus{.speed = ChorusSpeed{48}, .depth = ChorusDepth{62}, .voices = ChorusVoices{5},
                .cleanBass = ChorusBass{250}, .warm = true, .mix = ChorusMix{58}}},
        {"Quarter Pulse", "Sweep a pair of voices every four steps",
         Chorus{.sync = true, .steps = ChorusSteps{4}, .depth = ChorusDepth{28}, .voices = ChorusVoices{2},
                .mix = ChorusMix{44}}},
        {"Tape Wow", "Bend the whole sound slowly in mono",
         Chorus{.speed = ChorusSpeed{22}, .depth = ChorusDepth{80}, .voices = ChorusVoices{1},
                .stereo = ChorusStereo{0}, .warm = true, .mix = ChorusMix{100}}},
        {"Narrow Choir", "Group seven voices close to the centre",
         Chorus{.speed = ChorusSpeed{72}, .depth = ChorusDepth{32}, .voices = ChorusVoices{7},
                .stereo = ChorusStereo{18}, .mix = ChorusMix{60}}},
        {"Wide Hats", "Spread the high end of a drum loop above 440 Hz",
         Chorus{.speed = ChorusSpeed{120}, .depth = ChorusDepth{30}, .voices = ChorusVoices{4},
                .stereo = ChorusStereo{100}, .cleanBass = ChorusBass{440}, .mix = ChorusMix{35}}},
        {"Eight Step Wash", "Sweep four soft voices together over eight steps",
         Chorus{.sync = true, .steps = ChorusSteps{8}, .depth = ChorusDepth{74}, .voices = ChorusVoices{4},
                .stereo = ChorusStereo{42}, .warm = true, .mix = ChorusMix{72}}},
    };
}

Presets presetsOf(const Maximizer& usual)
{
    const auto push = [](int decibels, int ceiling, int release) {
        return Maximizer{.loudness = MaximizerLoudness{2 * decibels},
                         .ceiling = MaximizerCeiling{2 * ceiling},
                         .release = MaximizerRelease{release}};
    };
    return {
        {"Louder", "The whole song is louder, and only the peaks are held back", usual},
        {"A little louder", "The same, and hardly anything is held back", push(3, -1, 150)},
        {"Only peaks", "Holds back the highest peaks, and the song stays as loud", push(0, -1, 100)},
        {"Loud", "For a song that should sound big", push(9, -1, 100)},
        {"Calm", "Louder, and it lets go slowly, for quiet music", push(6, -1, 500)},
        {"Rough", "Very loud, and one hears it work", push(15, -1, 12)},
        {"For MP3", "Louder, with room for the peaks that an MP3 adds", push(6, -2, 150)},
        {"Group Headroom", "Catch peaks at -6 dB before the group reaches Master", push(0, -6, 180)},
        {"Drum Snap", "Bring up drum tails and recover quickly between hits", push(5, -3, 45)},
        {"Steady Bass", "Hold the gain down between low bass notes", push(4, -3, 400)},
        {"Quiet Piano", "Lift soft phrases a little and ease back over most of a second", push(2, -1, 800)},
        {"Crushed Drums", "Press drum hits hard and bring the room sound forward", push(12, -4, 35)},
        {"Vocal Lift", "Bring up quieter words with a moderate release", push(7, -3, 220)},
        {"Long Chords", "Keep a dense pad level with a slow release", push(8, -2, 700)},
        {"Peak Catcher", "Trim brief spikes at -2 dB and let go quickly", push(0, -2, 25)},
    };
}

Presets presetsOf(const NoEffect&)
{
    return {};
}

// A new kind can have presets as soon as songs can hold it.
template <typename Kind>
Presets presetsOf(const Kind& usual)
{
    return {{"Usual", "As the effect comes into the rack", usual}};
}

// As it comes into the rack. A new kind that is not in the list yet has the settings that the song gives it.
template <typename Kind>
Kind usualOf()
{
    const auto* kind = kindOf(Kind{});
    return kind == nullptr ? Kind{} : std::get<Kind>(kind->usual);
}

template <size_t... kinds>
std::array<Presets, sizeof...(kinds)> presetsOfAll(std::index_sequence<kinds...>)
{
    return {presetsOf(usualOf<std::variant_alternative_t<kinds, Effect>>())...};
}
} // namespace

const std::vector<EffectPreset>& defaultPresetsFor(const Effect& effect)
{
    static const auto all = presetsOfAll(std::make_index_sequence<std::variant_size_v<Effect>>{});
    return all.at(effect.index());
}

} // namespace iconsequence::mixer
