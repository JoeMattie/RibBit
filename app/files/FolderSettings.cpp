#include "FolderSettings.h"

namespace iconsequence {

namespace {
constexpr int spaceAboveFolders = 6, gapBetweenFolders = 4;
constexpr int nameIndent = 5; // As in a label, so that all texts begin at the same place.
constexpr int nameWidth = 86, chooseWidth = 110, usualWidth = 138;
constexpr int explanationHeight = 19;
const juce::String ellipsis = juce::String::fromUTF8("\xe2\x80\xa6");

int widthIn(const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt(font, text) + 1;
}

// The end of a path tells more than its beginning.
juce::String endThatFits(const juce::String& path, const juce::Font& font, int width)
{
    auto shown = path;
    for (int from = 1; from < path.length() && widthIn(font, shown) > width; ++from)
        shown = ellipsis + path.substring(from);
    return shown;
}

// The path of the folder. While it is gone, it also says so.
class FolderPath final : public juce::Component, public juce::SettableTooltipClient {
public:
    void show(const juce::String& name, const ChosenFolder::Places& places)
    {
        isUsual = places.chosen == juce::File{};
        path = (isUsual ? places.usual : places.chosen).getFullPathName();
        note = places.isGone ? "Not there. New " + name.toLowerCase() + " go to the usual folder until it is back."
                             : juce::String{};
        setTitle(name + ": " + path + (note.isEmpty() ? "" : ". " + note));
        setTooltip(path);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(look::colour::page);
        g.setColour(look::colour::outline);
        g.drawRect(getLocalBounds());

        const auto isGone = note.isNotEmpty();
        auto area = getLocalBounds().reduced(look::size::gap + 2, 0);
        g.setColour(isGone ? look::colour::warning : isUsual ? look::colour::textQuiet : look::colour::text);
        if (isGone) {
            constexpr int sign = look::size::warningSign;
            look::drawWarningSign(g, area.removeFromLeft(sign).withSizeKeepingCentre(sign, sign).toFloat());
            area.removeFromLeft(look::size::gap);
            g.setFont(look::font::label());
            g.drawText(note, area.removeFromRight(widthIn(look::font::label(), note)),
                       juce::Justification::centredRight, false);
            area.removeFromRight(2 * look::size::gap);
        }
        g.setFont(look::font::body());
        g.drawText(endThatFits(path, look::font::body(), area.getWidth()), area, juce::Justification::centredLeft,
                   false);
    }

private:
    juce::String path, note;
    bool isUsual = true;
};
} // namespace

class FolderSettings::Row final : public juce::Component, private juce::ChangeListener {
public:
    // Such as "Exports", for its files.
    Row(const juce::String& name, SongDesk& desk, ChosenFolder& itsFolder) : folder(itsFolder)
    {
        setName(name);
        choose.setTitle("Choose another folder for " + name.toLowerCase());
        choose.setTooltip("Chooses another folder for new " + name.toLowerCase());
        choose.onClick = [&desk, this] { desk.chooseFolder(folder); };
        usual.setTitle("Usual folder for " + name.toLowerCase());
        usual.setTooltip("New " + name.toLowerCase() + " go to the usual folder again");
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
        g.setColour(look::colour::text);
        g.setFont(look::font::body());
        g.drawText(getName(), getLocalBounds().removeFromLeft(nameWidth).withTrimmedLeft(nameIndent),
                   juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedLeft(nameWidth);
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
        path.show(getName(), folder.places());
        usual.setEnabled(folder.places().chosen != juce::File{});
    }

    ChosenFolder& folder;
    FolderPath path;
    juce::TextButton choose{"Choose" + ellipsis}, usual{"Usual folder"};
};

FolderSettings::FolderSettings(SongDesk& desk) : exports(std::make_unique<Row>("Exports", desk, desk.exportFolder()))
{
    explanation.setText("Choosing another folder moves no file.", juce::dontSendNotification);
    explanation.setFont(look::font::label());
    look::setColour(explanation, juce::Label::textColourId, &look::Skin::textQuiet);
    addAndMakeVisible(*exports);
    addAndMakeVisible(explanation);
}

FolderSettings::~FolderSettings() = default;

void FolderSettings::resized()
{
    auto area = getLocalBounds().reduced(look::size::gap, 0).withTrimmedTop(spaceAboveFolders);
    exports->setBounds(area.removeFromTop(look::size::touchTarget));
    area.removeFromTop(gapBetweenFolders);
    explanation.setBounds(area.removeFromTop(explanationHeight));
}

} // namespace iconsequence
