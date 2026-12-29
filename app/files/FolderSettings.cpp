#include "FolderSettings.h"
#include "PathText.h"

namespace iconsequence {

namespace {
constexpr int spaceAboveFolders = 4, gapBetweenFolders = 6, gapBetweenFolderColumns = 24;
constexpr int foldersInRow = 2; // The panel has no room for all of them below each other.
constexpr int nameIndent = 5;   // As in a label, so that all texts begin at the same place.
constexpr int folderNameHeight = 20, nameWidth = 86, chooseWidth = 110, usualWidth = 138;
constexpr int explanationHeight = 19;

juce::String titleOf(const ChosenFolder& folder)
{
    return folder.files.substring(0, 1).toUpperCase() + folder.files.substring(1);
}

juce::String noteAbout(const ChosenFolder& folder)
{
    return folder.places().isGone ? "Not there. New " + folder.files + " go to the usual folder until it is back."
                                  : juce::String{};
}

// The path of the folder. For a screen reader, it also says that the folder is gone.
class FolderPath final : public juce::Component, public juce::SettableTooltipClient {
public:
    void show(const ChosenFolder& folder)
    {
        const auto& places = folder.places();
        isUsual = places.chosen == juce::File{};
        path = (isUsual ? places.usual : places.chosen).getFullPathName();
        isGone = places.isGone;
        const auto note = noteAbout(folder);
        setTitle(titleOf(folder) + ": " + path + (note.isEmpty() ? "" : ". " + note));
        setTooltip(path);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(look::colour::page);
        g.setColour(look::colour::outline);
        g.drawRect(getLocalBounds());

        const auto area = getLocalBounds().reduced(look::size::gap + 2, 0);
        g.setColour(isGone ? look::colour::warning : isUsual ? look::colour::textQuiet : look::colour::text);
        g.setFont(look::font::body());
        g.drawText(endThatFits(path, look::font::body(), area.getWidth()), area, juce::Justification::centredLeft,
                   false);
    }

private:
    juce::String path;
    bool isUsual = true, isGone = false;
};
} // namespace

class FolderSettings::Row final : public juce::Component, private juce::ChangeListener {
public:
    Row(SongDesk& desk, ChosenFolder& itsFolder) : folder(itsFolder)
    {
        choose.setTitle("Choose another folder for " + folder.files);
        choose.setTooltip("Chooses another folder for new " + folder.files);
        choose.onClick = [&desk, this] { desk.chooseFolder(folder); };
        usual.setTitle("Usual folder for " + folder.files);
        usual.setTooltip("New " + folder.files + " go to the usual folder again");
        usual.onClick = [this] { folder.useUsual(); };
        for (auto* part : std::initializer_list<juce::Component*>{&path, &choose, &usual})
            addAndMakeVisible(part);
        folder.changes.addChangeListener(this);
        refresh();
        folder.look(); // The drive can have come or gone since the last time.
    }
    ~Row() override { folder.changes.removeChangeListener(this); }

    void paint(juce::Graphics& g) override
    {
        auto line = getLocalBounds().removeFromTop(folderNameHeight);
        g.setColour(look::colour::text);
        g.setFont(look::font::body());
        g.drawText(titleOf(folder), line.removeFromLeft(nameWidth).withTrimmedLeft(nameIndent),
                   juce::Justification::centredLeft);
        if (!folder.places().isGone)
            return;
        constexpr int sign = look::size::warningSign;
        g.setColour(look::colour::warning);
        look::drawWarningSign(g, line.removeFromLeft(sign).withSizeKeepingCentre(sign, sign).toFloat());
        line.removeFromLeft(look::size::gap);
        g.setFont(look::font::label());
        g.drawText(noteAbout(folder), line, juce::Justification::centredLeft, false);
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedTop(folderNameHeight);
        usual.setBounds(area.removeFromRight(usualWidth));
        area.removeFromRight(look::size::gap);
        choose.setBounds(area.removeFromRight(chooseWidth));
        area.removeFromRight(look::size::gap);
        path.setBounds(area.reduced(0, 2));
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    void refresh()
    {
        path.show(folder);
        usual.setEnabled(folder.places().chosen != juce::File{});
        repaint();
    }

    ChosenFolder& folder;
    FolderPath path;
    juce::TextButton choose{juce::String::fromUTF8("Choose\xe2\x80\xa6")}, usual{"Usual folder"};
};

FolderSettings::FolderSettings(SongDesk& desk)
{
    for (auto* folder : desk.chosenFolders())
        addAndMakeVisible(rows.add(new Row(desk, *folder)));
    explanation.setText(
        "Choosing another folder moves no file. The songs, sounds and presets in the usual folder can still be used.",
        juce::dontSendNotification);
    explanation.setFont(look::font::label());
    look::setColour(explanation, juce::Label::textColourId, &look::Skin::textQuiet);
    addAndMakeVisible(explanation);
}

FolderSettings::~FolderSettings() = default;

void FolderSettings::resized()
{
    auto area = getLocalBounds().reduced(look::size::gap, 0).withTrimmedTop(spaceAboveFolders);
    const auto rowWidth = (area.getWidth() - (foldersInRow - 1) * gapBetweenFolderColumns) / foldersInRow;
    for (int first = 0; first < rows.size(); first += foldersInRow) {
        auto line = area.removeFromTop(folderNameHeight + look::size::touchTarget);
        for (int at = first; at < std::min(first + foldersInRow, rows.size()); ++at) {
            rows[at]->setBounds(line.removeFromLeft(rowWidth));
            line.removeFromLeft(gapBetweenFolderColumns);
        }
        area.removeFromTop(gapBetweenFolders);
    }
    explanation.setBounds(area.removeFromTop(explanationHeight));
}

} // namespace iconsequence
