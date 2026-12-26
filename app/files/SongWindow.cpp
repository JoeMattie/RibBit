#include "SongWindow.h"
#include "../synth/ToText.h"

namespace iconsequence {

namespace {
constexpr int songSideWidth = 520;
constexpr int gapBetweenSides = 32;
constexpr int fieldLabelWidth = 84;
constexpr int commentHeight = 160;
constexpr int commentLineHeight = 24;
constexpr int listHeadingHeight = 28;
constexpr int listButtonWidth = 136;
} // namespace

SongWindow::SongWindow(AppContext& appContext, SongDesk& songDesk)
    : context(appContext),
      desk(songDesk),
      finder(appContext.songFinder),
      fields{{{"Title", title, &Song::name, renameSong, {}, {}},
              {"Author", author, &Song::author, setAuthor, {}, {}},
              {"Comment", comment, &Song::comment, setComment, {}, {}}}},
      songs(songDesk, appContext.songFinder)
{
    setTitle("Song");
    title.setJustification(juce::Justification::centredLeft);
    author.setJustification(juce::Justification::centredLeft);
    comment.setMultiLine(true);
    comment.setReturnKeyStartsNewLine(true);
    connect(fields[0], longestSongName);
    connect(fields[1], longestAuthor);
    connect(fields[2], longestComment);

    newSong.onClick = [this] { desk.newSong(); };
    save.onClick = [this] { desk.save(); };
    saveAs.onClick = [this] { desk.saveAs(); };
    exportFile.onClick = [this] { desk.exportProjectFile(); };
    exportSound.onClick = [this] { desk.exportSound(); };
    newSong.setTooltip("Starts an empty song");
    save.setTooltip("Saves over the song's own file. The first time, it asks for a name.");
    saveAs.setTooltip("Saves under a new name, and goes on with that file");
    exportFile.setTooltip("Writes a copy to send to someone. You go on with your own file.");
    exportSound.setTooltip("Makes a sound file of the whole song, which plays anywhere");

    open.onClick = [this] {
        if (const auto song = songs.chosen())
            desk.open(*song);
    };
    openOther.onClick = [this] { desk.chooseAndOpen(); };
    remove.onClick = [this] {
        if (const auto song = songs.chosen())
            desk.deleteSong(*song, songs.folderOfChosen());
    };
    openOther.setTooltip("Opens a song from anywhere else");
    songs.onOpen = open.onClick;
    songs.onDelete = remove.onClick;
    songs.onChoose = [this] { refreshButtons(); };

    for (auto* component :
         std::initializer_list<juce::Component*>{&title, &author, &comment, &newSong, &save, &saveAs, &exportFile,
                                                 &exportSound, &songs, &open, &openOther, &remove})
        addAndMakeVisible(component);
    desk.changes.addChangeListener(this);
    finder.changes.addChangeListener(this);
    context.songChanges.addChangeListener(this);
    desk.lookForSongs();
    refresh();
}

SongWindow::~SongWindow()
{
    context.songChanges.removeChangeListener(this);
    finder.changes.removeChangeListener(this);
    desk.changes.removeChangeListener(this);
    for (const auto& field : fields)
        context.workspace.letGoOfSlider(&field.editor);
}

void SongWindow::connect(Field& field, int longest)
{
    field.editor.setInputRestrictions(longest);
    field.editor.setEscapeAndReturnKeysConsumed(false); // Escape closes the window. What was typed is in the song.
    // At once, so that the dot shows and Save never misses the last letters.
    field.editor.onTextChange = [this, &field] {
        field.known = field.editor.getText();
        const auto typed = field.known.toStdString();
        if (typed != context.editor.song().*field.text)
            context.workspace.change(field.change(typed), &field.editor);
    };
    field.editor.onFocusLost = [this, &field] { context.workspace.letGoOfSlider(&field.editor); };
}

void SongWindow::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (desk.filesOpened() != filesOpenedBefore)
        return context.panels.closePanel(); // Deletes this.
    refresh();
}

void SongWindow::refresh()
{
    for (auto& field : fields) {
        // Only what changed elsewhere, such as by undo. News about the last letter must not take the next one away.
        const auto text = toText(context.editor.song().*field.text);
        if (std::exchange(field.known, text) != text && field.editor.getText() != text)
            field.editor.setText(text, false);
    }
    songs.refresh();
    repaint();
}

void SongWindow::refreshButtons()
{
    open.setEnabled(songs.chosen().has_value());
    remove.setEnabled(songs.chosen().has_value());
}

void SongWindow::paint(juce::Graphics& g)
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::body());
    for (const auto& field : fields)
        g.drawText(field.label, field.labelBounds, juce::Justification::centredLeft);
    g.setFont(look::font::heading());
    g.setColour(look::colour::text);
    g.drawText("Your songs, newest first", listHeading, juce::Justification::centredLeft);
}

void SongWindow::resized()
{
    auto area = getLocalBounds();
    auto side = area.removeFromLeft(songSideWidth);
    area.removeFromLeft(gapBetweenSides);

    const auto placeField = [&side](Field& field, int height) {
        auto row = side.removeFromTop(height);
        const auto labelHeight = field.editor.isMultiLine() ? commentLineHeight : height; // Beside the first line.
        field.labelBounds = row.removeFromLeft(fieldLabelWidth).removeFromTop(labelHeight);
        field.editor.setBounds(row);
        side.removeFromTop(look::size::gap);
    };
    placeField(fields[0], look::size::touchTarget);
    placeField(fields[1], look::size::touchTarget);
    placeField(fields[2], commentHeight);
    side.removeFromTop(look::size::gap);

    const auto placeRow = [&side](std::initializer_list<juce::Component*> buttons) {
        auto row = side.removeFromTop(look::size::touchTarget);
        const auto count = static_cast<int>(buttons.size());
        const auto width = (row.getWidth() - (count - 1) * look::size::gap) / count;
        for (auto* button : buttons) {
            button->setBounds(row.removeFromLeft(width));
            row.removeFromLeft(look::size::gap);
        }
        side.removeFromTop(look::size::gap);
    };
    placeRow({&newSong, &save, &saveAs});
    placeRow({&exportFile});
    placeRow({&exportSound}); // MIDI goes beside it.

    listHeading = area.removeFromTop(listHeadingHeight);
    auto buttons = area.removeFromBottom(look::size::touchTarget);
    for (auto* button : {&open, &openOther}) {
        button->setBounds(buttons.removeFromLeft(listButtonWidth));
        buttons.removeFromLeft(look::size::gap);
    }
    remove.setBounds(buttons.removeFromRight(listButtonWidth));
    area.removeFromBottom(look::size::gap);
    songs.setBounds(area);
}

} // namespace iconsequence
