#include "app.h"
#include "browser/Browser.h"
#include "export.h"
#include "export/mp3/Id3Tag.h"
#include "files/ExportChoices.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "exportMidi.h"

// ExportOffer has an empty help URL outside Windows. The browser omits JUCE networking.
juce::URL::URL() = default;

namespace iconsequence {
namespace {
bool canEncodeMp3 = false;
int progressQuestion = 0;
ExportChoices choices;
juce::String fileName;
juce::String omitted;

void startExport(const ExportChoices& selected)
{
    auto& context = desktopContext();
    auto& desk = context.desk;
    const auto& song = context.editor.song();
    if (selected.format == ExportFormat::midi)
        return downloadMidi(desk, song);
    if (auto error = whyNothingToExport(song))
        return desk.ask(questions::nothingToExport(*error), {});

    if (context.workspace.isPlaying())
        context.workspace.togglePlay();
    context.workspace.stopInBackground();
    choices = selected;
    fileName = juce::File::createLegalFileName(desk.title()) + (choices.format == ExportFormat::wav ? ".wav" : ".mp3");
    omitted = questions::leftOut(leftOutTracks(song));
    desk.ask({.title = questions::exporting(fileName), .text = omitted, .answers = {{"Cancel"}}},
             {[] { progressQuestion = 0; }});
    progressQuestion = desk.questionNumber();
}
} // namespace

void offerExport()
{
    auto& context = desktopContext();
    if (auto error = whyNoNotesToExport(context.editor.song()))
        return context.desk.ask(questions::nothingToExport(*error), {});

    std::optional<Error> missing;
    if (!canEncodeMp3)
        missing = Error{ErrorKind::encoderMissing, "This browser cannot encode MP3. Choose WAV for audio."};
    auto prompt = questions::exportSong({rememberedExportChoices(context.settings), missing});
    const auto offer = prompt.exportOffer;
    context.desk.ask(std::move(prompt), {[offer, initial = offer->choices] {
        rememberExportChoices(initial, offer->choices, desktopContext().settings);
        startExport(offer->choices);
    }});
}

extern "C" [[clang::export_name("mp3Available")]] void mp3Available(bool supported)
{
    canEncodeMp3 = supported;
}

extern "C" [[clang::export_name("exportJob")]] int exportJob() { return progressQuestion; }
extern "C" [[clang::export_name("exportName")]] const char* exportName() { return fileName.toRawUTF8(); }
extern "C" [[clang::export_name("exportCut")]] bool exportCut() { return choices.songEnd == SongEnd::stopAtLastStep; }

extern "C" [[clang::export_name("exportQuality")]] int exportQuality()
{
    if (choices.format == ExportFormat::wav)
        return choices.wavQuality == WavQuality::bits16 ? 16 : 24;
    switch (choices.mp3Quality) {
        case Mp3Quality::high: return 320;
        case Mp3Quality::medium: return 192;
        case Mp3Quality::smallFile: return 128;
    }
}

extern "C" [[clang::export_name("endExport")]] void endExport(const char* message, bool success)
{
    auto& desk = desktopContext().desk;
    desk.answer(0, progressQuestion);
    desk.ask({.title = success ? "Download requested for " + fileName : juce::String{"Export failed"},
              .text = juce::String::fromUTF8(message), .lines = {omitted}, .answers = {{"OK"}}}, {});
}

extern "C" {
[[clang::import_module("audioExport"), clang::import_name("writeBytes")]] void writeBytes(const std::byte*, int);
[[clang::import_module("audioExport"), clang::import_name("encodeFrames")]] void encodeFrames(const float*, const float*, int);
[[clang::import_module("audioExport"), clang::import_name("readings")]] void readings(double, double);
}

static Status render(const Song& song, int quality, bool cut)
{
    ExportSoundOptions options;
    if (cut)
        options.end = SongEnd::stopAtLastStep;
    auto sound = renderForExport(song, options);
    if (!sound)
        return sound.error();
    auto audio = std::move(sound).value();
    const auto levels = audio.loudness();
    readings(levels.integratedLufs.value_or(NAN), levels.samplePeakDbfs.value_or(NAN));
    if (quality == 16 || quality == 24)
        return writeWav(audio, quality == 16 ? WavQuality::bits16 : WavQuality::bits24, tagsOf(song),
                        [](std::span<const std::byte> bytes) -> Status {
                            writeBytes(bytes.data(), bytes.size());
                            return Done{};
                        });

    const auto tag = makeId3Tag(tagsOf(song));
    writeBytes(tag.data(), tag.size());
    return audio.play([](StereoBlock block) -> Status {
        encodeFrames(block.left.data(), block.right.data(), block.frames());
        return Done{};
    });
}

extern "C" [[clang::export_name("renderExport")]] const char* renderExport(const char* data, int size, int quality, bool cut)
{
    static std::string message;
    auto opened = songFromText({data, static_cast<std::size_t>(size)}, soundRulesOf(controlTable()));
    if (!opened)
        message = opened.error().message;
    else if (auto result = render(opened.value().song, quality, cut); !result)
        message = result.error().message;
    else
        return nullptr;
    return message.c_str();
}
} // namespace iconsequence
