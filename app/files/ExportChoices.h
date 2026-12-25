#pragma once

#include "export/render/RenderForExport.h"
#include "export/wav/WavExport.h"

namespace iconsequence {

// What kind of sound file an export makes. The app remembers it between runs, and it is never part of a song.
struct ExportChoices {
    WavQuality wavQuality = WavQuality::bits16;
    SongEnd songEnd = SongEnd::soundsFadeOut;

    friend bool operator==(const ExportChoices&, const ExportChoices&) = default;
};

// What the settings do not say, or say in words that this version does not know, is as it is at the first start.
ExportChoices rememberedExportChoices(const juce::PropertySet&);
void rememberExportChoices(const ExportChoices&, juce::PropertySet&);

// Everything to choose, in the box before an export. What a person picks goes into the choices at once, which have to
// be there for as long as this is.
class ExportChoicesView final : public juce::Component {
public:
    explicit ExportChoicesView(ExportChoices&);
    ~ExportChoicesView() override;

    int neededHeight() const;
    void resized() override;

private:
    class Row;

    juce::OwnedArray<Row> rows; // From top to bottom. MP3 and its quality get rows of their own.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExportChoicesView)
};

} // namespace iconsequence
