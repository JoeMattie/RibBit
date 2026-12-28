#pragma once

#include "export/mp3/Mp3Export.h"
#include "export/render/RenderForExport.h"
#include "export/wav/WavExport.h"

namespace iconsequence {

enum class ExportFormat { wav, mp3, midi };

// What kind of file an export makes. The app remembers it between runs, and it is never part of a song.
struct ExportChoices {
    ExportFormat format = ExportFormat::wav;
    WavQuality wavQuality = WavQuality::bits16; // Each format keeps its own, also while the other one is chosen.
    Mp3Quality mp3Quality = Mp3Quality::high;
    SongEnd songEnd = SongEnd::soundsFadeOut;

    friend bool operator==(const ExportChoices&, const ExportChoices&) = default;
};

// What the settings do not say, or say in words that this version does not know, is as it is at the first start.
ExportChoices rememberedExportChoices(const juce::PropertySet&);
// Stores the choices that are not as the window offered them. So MP3 stays remembered while it is greyed out.
void rememberExportChoices(const ExportChoices& offered, const ExportChoices& chosen, juce::PropertySet&);

// What the box before an export shows. The choices are those to begin with, and then those of the person.
struct ExportOffer {
    // Without an encoder for MP3, WAV is chosen when the settings say MP3.
    ExportOffer(const ExportChoices& toBeginWith, const std::optional<Error>& noMp3Encoder);

    ExportChoices choices;
    juce::String whyNoMp3; // Empty when this computer can make MP3 files.
    juce::URL mp3Help;     // Where to get what is missing. Empty when there is no such place.
};

// Everything to choose, in the box before an export. What a person picks goes into the offer at once, which has to be
// there for as long as this is.
class ExportChoicesView final : public juce::Component {
public:
    explicit ExportChoicesView(ExportOffer&);
    ~ExportChoicesView() override;

    int neededHeight(int width) const;
    void paint(juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;

private:
    class Row;

    int reasonHeight(int width) const;
    void showChoicesOfFormat();

    ExportOffer& offer;
    std::unique_ptr<Row> format;
    std::unique_ptr<Row> wavQuality; // These two share a place. Only the one of the chosen format shows.
    std::unique_ptr<Row> mp3Quality;
    std::unique_ptr<Row> songEnd;
    juce::Label midiNote;          // In place of the quality. There is nothing to choose for MIDI.
    juce::AttributedString reason; // Why MP3 is out of reach.
    juce::Rectangle<int> reasonBounds;
    juce::TextButton help{"Open Microsoft's page"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExportChoicesView)
};

} // namespace iconsequence
