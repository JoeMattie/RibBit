#include "SongWindow.h"
#include "../synth/ToText.h"

namespace iconsequence {

namespace {
constexpr int songSideWidth = 476;
constexpr int gapBetweenSides = 24;
constexpr int fieldLabelWidth = 64;
constexpr int drawnRowHeight = 40; // Of the left side. A finger hits a little above and below, too.
constexpr int commentLineHeight = 40;
constexpr int closeButtonWidth = 72; // As in every other window.
constexpr int listButtonWidth = 116;
constexpr int marginOfRow = (look::size::touchTarget - drawnRowHeight) / 2;
constexpr int textIndent = 9;

void setOneLine(juce::TextEditor& field)
{
    field.setJustification(juce::Justification::centredLeft);
    field.setIndents(textIndent, 0);
}
} // namespace

void SongWindow::WaitingText::show(const questions::WaitsForDrive* now)
{
    const auto next = now != nullptr ? *now : questions::WaitsForDrive{};
    if (std::exchange(text, next) == next)
        return;
    const auto all = (text.what + " " + text.why).trim();
    setTitle(all);
    setVisible(all.isNotEmpty());
    if (isShowing())
        juce::AccessibilityHandler::postAnnouncement(all, juce::AccessibilityHandler::AnnouncementPriority::medium);
    repaint();
}

void SongWindow::WaitingText::paint(juce::Graphics& g)
{
    auto area = getLocalBounds();
    g.setColour(look::colour::text);
    g.setFont(look::font::body());
    g.drawText(text.what, area.removeFromTop(area.getHeight() / 2), juce::Justification::bottomLeft);
    g.drawText(text.why, area, juce::Justification::topLeft);
}

SongWindow::SongWindow(AppContext& appContext, SongDesk& songDesk)
    : context(appContext),
      desk(songDesk),
      browser(songDesk),
      fields{{{"Title", title, &Song::name, renameSong, {}, {}},
              {"Author", author, &Song::author, setAuthor, {}, {}},
              {"Comment", comment, &Song::comment, setComment, {}, {}}}},
      songs(browser)
{
    setTitle("Song");
    setOneLine(title);
    setOneLine(author);
    comment.setMultiLine(true);
    comment.setReturnKeyStartsNewLine(true);
    comment.setIndents(textIndent, textIndent + 2); // The first line stands beside the label.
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
    connectBrowser();

    int order = 1; // For the Tab key. By their places, it would jump between the two sides.
    for (auto* component : std::initializer_list<juce::Component*>{&title, &author, &newSong, &save, &saveAs,
                                                                   &exportFile, &exportSound, &comment, &close, &path,
                                                                   &up, &songs, &open, &cancel, &remove}) {
        component->setExplicitFocusOrder(order++);
        addAndMakeVisible(component);
    }
    addChildComponent(waiting);
    for (auto* button : {&newSong, &save, &saveAs, &exportFile, &exportSound})
        look::setMarginsAboveAndBelow(*button, marginOfRow);
    desk.changes.addChangeListener(this);
    browser.changes.addChangeListener(this);
    context.songChanges.addChangeListener(this);
    browser.goHome();
    refresh();
}

SongWindow::~SongWindow()
{
    context.songChanges.removeChangeListener(this);
    browser.changes.removeChangeListener(this);
    desk.changes.removeChangeListener(this);
    for (const auto& field : fields)
        context.workspace.letGoOfSlider(&field.editor);
}

void SongWindow::connectBrowser()
{
    close.onClick = [this] { closeLater(); };
    setOneLine(path);
    path.setTextToShowWhenEmpty("Drives", look::colour::textQuiet);
    path.setTooltip("The folder that is shown. Type or paste another one and press Return.");
    path.setSelectAllWhenFocused(true);
    path.setEscapeAndReturnKeysConsumed(false); // Escape closes the window.
    path.onReturnKey = [this] { browser.goToTyped(path.getText()); };
    path.onFocusLost = [this] { path.setText(browser.pathText(), false); };
    up.onClick = [this] { browser.goUp(); };
    open.onClick = [this] { browser.openChosen(); };
    cancel.onClick = [this] {
        desk.stopWaiting();
        browser.goHome();
    };
    remove.onClick = [this] { browser.deleteChosen(); };
    cancel.setTooltip("Goes back to the open song and its folder");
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

// The button that was pressed goes with the window, so it has to be finished with the click.
void SongWindow::closeLater()
{
    juce::MessageManager::callAsync([&panels = context.panels, window = SafePointer{this}] {
        if (window != nullptr)
            panels.closePanel();
    });
}

void SongWindow::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (desk.filesOpened() != filesOpenedBefore)
        return context.panels.closePanel(); // Deletes this.
    source == &browser.changes ? refreshBrowser() : refresh();
}

void SongWindow::refresh()
{
    for (auto& field : fields) {
        // Only what changed elsewhere, such as by undo. News about the last letter must not take the next one away.
        const auto text = toText(context.editor.song().*field.text);
        if (std::exchange(field.known, text) != text && field.editor.getText() != text)
            field.editor.setText(text, false);
    }
    refreshButtons(); // The desk can have begun to wait for a drive.
}

void SongWindow::refreshButtons()
{
    const auto* waits = browser.waitsForDrive();
    const auto* chosen = browser.chosen();
    const auto isSong = chosen != nullptr && chosen->kind == SongBrowser::Row::Kind::song;
    const auto isOtherSong = isSong && !browser.isOpenSong(*chosen) && waits == nullptr;
    newSong.setEnabled(waits == nullptr);
    open.setEnabled(isOtherSong || (chosen != nullptr && !isSong)); // It also goes into a folder.
    remove.setEnabled(isOtherSong);
    waiting.show(waits);
}

void SongWindow::refreshBrowser()
{
    songs.refresh();
    refreshButtons();
    up.setEnabled(browser.canGoUp());
    if (std::exchange(visit, browser.visits()) != browser.visits()) {
        path.setText(browser.pathText(), false);
        path.moveCaretToEnd(); // Of a long path, the end says more.
    }
}

void SongWindow::mouseDown(const juce::MouseEvent& event)
{
    for (const auto& field : fields)
        if (field.editor.getBounds().getUnion(field.labelBounds).expanded(0, marginOfRow).contains(event.getPosition()))
            field.editor.grabKeyboardFocus();
}

void SongWindow::paint(juce::Graphics& g)
{
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::body());
    for (const auto& field : fields)
        g.drawText(field.label, field.labelBounds, juce::Justification::centredLeft);
    g.setFont(look::font::heading());
    g.setColour(look::colour::text);
    g.drawText("Song", heading, juce::Justification::centredLeft);
}

void SongWindow::resized()
{
    constexpr auto gap = look::size::gap;
    constexpr auto touchTarget = look::size::touchTarget;
    auto area = getLocalBounds();
    auto side = area.removeFromLeft(songSideWidth);
    area.removeFromLeft(gapBetweenSides);

    const auto placeField = [](Field& field, juce::Rectangle<int> row) {
        field.labelBounds = row.removeFromLeft(fieldLabelWidth).removeFromTop(commentLineHeight);
        field.editor.setBounds(row);
    };
    const auto placeRow = [&side](std::initializer_list<juce::Component*> buttons) {
        auto row = side.removeFromTop(drawnRowHeight).expanded(0, marginOfRow);
        side.removeFromTop(gap);
        for (auto left = static_cast<int>(buttons.size()); auto* button : buttons) {
            button->setBounds(row.removeFromLeft((row.getWidth() - (left - 1) * gap + left / 2) / left));
            row.removeFromLeft(gap);
            --left;
        }
    };
    for (auto* field : {&fields[0], &fields[1]}) {
        placeField(*field, side.removeFromTop(drawnRowHeight));
        side.removeFromTop(gap);
    }
    placeRow({&newSong, &save, &saveAs});
    placeRow({&exportFile, &exportSound}); // MIDI goes beside them.
    placeField(fields[2], side);

    heading = area.removeFromTop(touchTarget);
    close.setBounds(heading.removeFromRight(closeButtonWidth));
    area.removeFromTop(gap);
    auto pathRow = area.removeFromTop(touchTarget);
    up.setBounds(pathRow.removeFromRight(touchTarget));
    path.setBounds(pathRow.withTrimmedRight(gap));
    area.removeFromTop(gap);
    auto buttons = area.removeFromBottom(touchTarget);
    remove.setBounds(buttons.removeFromRight(listButtonWidth));
    for (auto* button : {&open, &cancel}) {
        button->setBounds(buttons.removeFromLeft(listButtonWidth));
        buttons.removeFromLeft(gap);
    }
    waiting.setBounds(buttons.withTrimmedRight(gap));
    area.removeFromBottom(gap);
    songs.setBounds(area);
}

} // namespace iconsequence
