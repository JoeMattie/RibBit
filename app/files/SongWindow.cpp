#include "SongWindow.h"
#include "../shell/LastInput.h"
#include "../synth/ToText.h"
#include "UnsavedDot.h"
#include "songfile/storage/VersionName.h"

#include <ranges>

namespace iconsequence {

namespace {
constexpr int songSideWidth = 476;
constexpr int gapBetweenSides = 24;
constexpr int fieldLabelWidth = 64;
constexpr int drawnRowHeight = 40; // Of the left side. A finger hits a little above and below, too.
constexpr int closeButtonWidth = 72; // As in every other window.
constexpr int listButtonWidth = 116;
constexpr int newFromFileButtonWidth = 140;
constexpr int templateButtonWidth = 132;
constexpr int viewButtonWidth = 84;
constexpr int versionModeWidth = 128;
constexpr int gapBeforeClose = 12;
constexpr int marginOfRow = (look::size::touchTarget - drawnRowHeight) / 2;
constexpr int textIndent = 9;
constexpr int messageHeight = 84; // Four lines.

const juce::String saveTooltip = "Saves over the song's own file. A new song gets its title as its name.";
const juce::String renameTooltip = "Saves the song and gives its file the new title";
const juce::String saveNewTooltip = "Saves under the title that you have typed, and goes on with that file";
const juce::String saveNewVersionTooltip =
    "Saves as a new file with the next number, and goes on with that one. The version before stays as it is.";
const juce::String overwriteTooltip = "Puts your song into the file of another one. It asks first.";
const juce::String saveOpenTooltip = "Saves your open song. The one that is selected in the list stays as it is.";

void setOneLine(juce::TextEditor& field)
{
    field.setJustification(juce::Justification::centredLeft);
    field.setIndents(textIndent, 0);
}

// A title is the name of a file. So what no file name can have does not get in, also not with Paste.
struct TitleFilter final : juce::TextEditor::LengthAndCharacterRestriction {
    TitleFilter() : LengthAndCharacterRestriction(longestSongName, {}) {}

    juce::String filterNewText(juce::TextEditor& editor, const juce::String& typed) override
    {
        return LengthAndCharacterRestriction::filterNewText(editor, typed.removeCharacters("\\/:*?\"<>|"));
    }
};

// The list says the rest. The text is not where the keyboard is, and it can come late.
void announce(const juce::Component& window, const juce::String& text)
{
    if (window.isShowing() && text.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

class UnsavedNote final : public juce::Component {
public:
    UnsavedNote()
    {
        setTitle("Your open song has unsaved changes.");
        setInterceptsMouseClicks(false, false);
    }

    void paint(juce::Graphics& g) override
    {
        const auto words = drawUnsavedDot(g, getLocalBounds());
        g.setColour(look::colour::textQuiet);
        g.setFont(look::font::body());
        g.drawText(getTitle(), words, juce::Justification::centredLeft);
    }
};
} // namespace

SongWindow::SongWindow(AppContext& appContext, SongDesk& songDesk)
    : context(appContext),
      desk(songDesk),
      browser(songDesk),
      preview(songDesk.diskToBrowse()),
      fields{{{"Title", title, &Song::name, renameSong, {}, {}},
              {"Author", author, &Song::author, setAuthor, {}, {}}}},
      songs(browser),
      gallery(browser, songDesk.diskToBrowse().disk),
      unsavedNote(std::make_unique<UnsavedNote>())
{
    setTitle("Song");
    setOneLine(title);
    setOneLine(author);
    connect(fields[0], longestSongName);
    connect(fields[1], longestAuthor);
    title.setInputFilter(new TitleFilter, true);
    // Never Rename or Overwrite. Somebody who types v13 over v12 wants to keep v12.
    title.onReturnKey = [this] {
        if (!showsOther && saveButtons().first == SaveButtons::First::save)
            pressFirst();
    };

    newSong.onClick = [this] { desk.newSong(); };
    save.onClick = [this] { pressFirst(); };
    saveNew.onClick = [this] { pressSecond(); };
    exportFile.onClick = [this] { desk.exportProjectFile(); };
    exportSound.onClick = [this] { desk.exportSound(); };
    savePicture.onClick = [this] { desk.savePicture(fileOfShownSong(), picture.drawingForFile()); };
    newSong.setTooltip("Starts an empty song");
    exportFile.setTooltip("Writes a copy to send to someone. You go on with your own file.");
    exportSound.setTooltip("Makes a sound file of the whole song, or a file of its notes for another music program");
    connectBrowser();
    connectViews();

    int order = 1; // For the Tab key. By their places, it would jump between the two sides.
    for (auto* component : std::initializer_list<juce::Component*>{
             &title, &author, &newSong, &save, &saveNew, &exportFile, &exportSound, &savePicture, &picture,
             &versionMode, &asGallery, &asList, &close, &path, &songs, &gallery, &newFromFile, &setDefault, &open,
             &cancel, &remove}) {
        component->setExplicitFocusOrder(order++);
        addAndMakeVisible(component);
    }
    for (auto* button : {&newSong, &save, &saveNew, &exportFile, &exportSound, &savePicture})
        look::setMarginsAboveAndBelow(*button, marginOfRow);
    for (auto* label : {&message, &reason, &defaultNote}) {
        look::setColour(*label, juce::Label::textColourId, &look::Skin::textQuiet);
        label->setFont(look::font::body());
        label->setMinimumHorizontalScale(1.0f);
        label->setBorderSize({});
        addChildComponent(label);
    }
    addChildComponent(*unsavedNote);
    addChildComponent(movedNote);
    preview.changed = [this] { refresh(); };
    desk.changes.addChangeListener(this);
    browser.changes.addChangeListener(this);
    context.songChanges.addChangeListener(this);
    browser.setVersionMode(versionMode.getToggleState());
    browser.goHome();
    showAsList(context.settings.getBoolValue(asListSetting));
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
    browser.hasPathDraft = [this] { return visit == browser.visits() && path.getText() != browser.pathText(); };
    path.onReturnKey = [this] { browser.goToTyped(path.getText()); };
    path.onFocusLost = [this] { path.setText(browser.pathText(), false); };
    open.onClick = [this] { browser.openChosen(); };
    newFromFile.onClick = [this] { browser.newFromChosen(); };
    newFromFile.setTooltip("Starts a new unsaved song from the selected file without changing that file");
    setDefault.onClick = [this] { browser.setDefaultChosen(); };
    setDefault.setTooltip("Uses the selected song as the template for new songs and startup");
    cancel.setVisible(false);
    cancel.onClick = [this] { browser.goHome(); };
    remove.onClick = [this] { browser.deleteChosen(); };
    cancel.setTooltip("Goes back to the open song and its folder");
}

void SongWindow::connectViews()
{
    constexpr int radioGroup = 1; // Only tells screen readers that one of them is on at a time.
    const auto show = [this](bool isList) {
        context.settings.setValue(asListSetting, isList);
        showAsList(isList);
        focusSongs(); // For the arrow keys, which would stay on the button.
    };
    versionMode.setToggleState(context.settings.getBoolValue(versionModeSetting), juce::dontSendNotification);
    versionMode.onClick = [this] {
        context.settings.setValue(versionModeSetting, versionMode.getToggleState());
        browser.setVersionMode(versionMode.getToggleState());
        refreshBrowser();
        songs.isVisible() ? songs.showChosen() : gallery.showChosen();
        focusSongs();
    };
    versionMode.setTooltip("Shows all versions of a song, such as Bus v1 and Bus v2, as one song");
    asGallery.onClick = [show] { show(false); };
    asList.onClick = [show] { show(true); };
    asGallery.setTooltip("Shows each song as a picture of its chips");
    asList.setTooltip("Shows the songs as a list, with the time when they were saved");
    asGallery.setConnectedEdges(juce::Button::ConnectedOnRight);
    asList.setConnectedEdges(juce::Button::ConnectedOnLeft);
    for (auto* button : {&asGallery, &asList})
        button->setRadioGroupId(radioGroup, juce::dontSendNotification);
}

void SongWindow::showAsList(bool isList)
{
    asGallery.setToggleState(!isList, juce::dontSendNotification);
    asList.setToggleState(isList, juce::dontSendNotification);
    songs.setVisible(isList);
    gallery.setVisible(!isList);
    isList ? songs.showChosen() : gallery.showChosen();
}

void SongWindow::focusSongs()
{
    songs.isVisible() ? songs.focusRows() : gallery.grabKeyboardFocus();
}

void SongWindow::connect(Field& field, int longest)
{
    field.editor.setInputRestrictions(longest);
    field.editor.setEscapeAndReturnKeysConsumed(false); // Escape closes the window. What was typed is in the song.
    // At once, so that the dot shows and Save never misses the last letters.
    field.editor.onTextChange = [this, &field] {
        field.known = field.editor.getText();
        if (&field.editor == &title && !showsOther && desk.file() != juce::File{}) {
            newTitle = field.known; // Only Rename makes it the title.
            browser.forgetMoved(); // Now it counts why Rename is grey.
            return refreshSaving();
        }
        const auto typed = field.known.toStdString();
        if (!showsOther && typed != context.editor.song().*field.text)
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

bool SongWindow::goBack()
{
    const auto isAway = browser.isAway();
    if (isAway)
        browser.goHome();
    return isAway;
}

juce::String SongWindow::textOf(const Field& field) const
{
    const auto isTitle = &field.editor == &title;
    if (!preview.isOn())
        return isTitle && desk.file() != juce::File{} ? newTitle.value_or(desk.title())
                                                       : toText(context.editor.song().*field.text);
    if (isTitle)
        return preview.title();
    return preview.song() != nullptr ? toText((*preview.song()).*field.text) : juce::String{};
}

void SongWindow::refresh()
{
    const auto before = std::exchange(titledFile, desk.file());
    const auto isOtherSong = std::exchange(titledSong, desk.songsOpened()) != desk.songsOpened();
    if (isOtherSong || before.getFileName() != titledFile.getFileName())
        newTitle.reset(); // It was for another one. A song that has only moved keeps it.
    if (std::exchange(showsOther, preview.isOn()) != preview.isOn()) {
        picture.showNothing();
        for (const auto& field : fields) {
            context.workspace.letGoOfSlider(&field.editor);
            field.editor.setReadOnly(showsOther);
            look::setColour(field.editor, juce::TextEditor::backgroundColourId,
                            showsOther ? &look::Skin::panel : &look::Skin::page);
        }
    }
    for (auto& field : fields) {
        // Only what changed elsewhere, such as by undo. News about the last letter must not take the next one away.
        const auto text = textOf(field);
        if (std::exchange(field.known, text) != text && field.editor.getText() != text)
            field.editor.setText(text, false);
    }
    showPicture();
    refreshMessage();
    refreshSaving();
    const auto templateFile = desk.defaultTemplate();
    const auto defaultText =
        templateFile != juce::File{} ? "Default template: " + templateFile.getFileNameWithoutExtension() : juce::String{};
    defaultNote.setText(defaultText, juce::dontSendNotification);
    defaultNote.setVisible(defaultText.isNotEmpty());
}

void SongWindow::showPicture()
{
    if (!preview.isOn())
        picture.show(context.editor.song());
    else if (preview.song() != nullptr)
        picture.show(*preview.song());
    else
        picture.showNothing(); // Never an old picture beside a new name
}

void SongWindow::refreshMessage()
{
    const auto text = preview.message();
    if (text == message.getText())
        return;
    message.setText(text, juce::dontSendNotification);
    message.setVisible(text.isNotEmpty());
    placePicture();
    announce(*this, text);
}

// Of the open song. Without a file, it is a part of the song.
juce::String SongWindow::typedTitle() const
{
    const auto isInFile = desk.file() != juce::File{};
    return (isInFile ? newTitle.value_or(desk.title()) : toText(context.editor.song().name)).trim();
}

void SongWindow::lookForNewNames()
{
    otherVersions.clear();
    sameSong.clear();
    const auto name = typedTitle().toStdString();
    const auto old = desk.title().toStdString();
    if (!browser.isVersionMode() || desk.file() == juce::File{} || name == old || problemWithName(name))
        return;
    const auto files = browser.songsBesideOpenOne();
    std::vector<std::string> names;
    for (const auto& file : files)
        names.push_back(iconsequence::textOf(file.stem()));
    if (std::ranges::find(names, old) == names.end())
        return; // Nobody knows yet what is there.
    const auto change = newNamesFor(old, name, names);
    if (change.wouldMixSongs)
        sameSong = toText(versionOf(name, names).song);
    for (const auto& [file, newName] : change.files | std::views::drop(1)) {
        const auto& version = files[static_cast<size_t>(std::ranges::find(names, file) - names.begin())];
        otherVersions.push_back({version, version.parent_path() / pathOf(newName + std::string{songFile.ending})});
    }
}

const SongBrowser::Row* SongWindow::songToOverwrite() const
{
    return showsOther ? browser.chosen() : browser.otherSongCalled(typedTitle());
}

SaveButtons SongWindow::saveButtons() const
{
    const auto name = typedTitle().toStdString();
    const auto hasFile = desk.file() != juce::File{};
    const auto isOther = hasFile && newTitle && *newTitle != desk.title() && typedTitle() != desk.title();
    const auto* song = songToOverwrite();
    const auto keepsFile = song != nullptr && !browser.canOverwrite(*song);
    const auto openElsewhere = desk.otherSong();
    const auto isOpenElsewhere = [&](const FileStep& version) {
        return std::ranges::find(openElsewhere.files, version.file) != openElsewhere.files.end();
    };
    const auto keepsName = std::ranges::any_of(otherVersions, isOpenElsewhere);
    using Folder = SaveState::Folder;
    return saveButtonsFor({.hasFile = hasFile,
                           .needsSaving = desk.hasUnsavedChanges() || (!showsOther && desk.needsOtherFile()),
                           .canRename = desk.canRename(),
                           .isOtherChosen = showsOther,
                           .hasNewTitle = isOther,
                           .isSameName = hasFile && isSameFileName(name, desk.title().toStdString()),
                           .problem = problemWithName(name),
                           .folder = browser.folderToSaveIn().empty()   ? Folder::none
                                     : browser.showsFolderOfOpenSong() ? Folder::own
                                                                       : Folder::other,
                           .isTaken = browser.otherSongCalled(typedTitle()) != nullptr,
                           .openIn = keepsFile ? std::optional{browser.placeOfOther()} : std::nullopt,
                           .isVersionMode = browser.isVersionMode(),
                           .versionsToRename = 1 + static_cast<int>(otherVersions.size()),
                           .versionOpenIn = keepsName ? std::optional{openElsewhere.place} : std::nullopt,
                           .sameSong = sameSong});
}

void SongWindow::pressFirst()
{
    const auto buttons = saveButtons();
    if (!buttons.canUseFirst)
        return;
    const auto folder = browser.folderToSaveIn();
    if (buttons.first == SaveButtons::First::rename)
        desk.renameAll(typedTitle(), otherVersions);
    else if (desk.file() != juce::File{} || showsOther || folder.empty())
        desk.save();
    else
        desk.saveNew(folder, typedTitle());
}

void SongWindow::pressSecond()
{
    const auto pressedBefore = std::exchange(secondPressedAt, juce::Time::getMillisecondCounter());
    const auto isDoubleClick = pressedBefore && isWithinDoubleClick(*pressedBefore);
    const auto buttons = saveButtons();
    if (!buttons.canUseSecond)
        return;
    if (buttons.second == SaveButtons::Second::saveNew)
        desk.saveNew(browser.folderToSaveIn(), typedTitle());
    else if (buttons.second == SaveButtons::Second::saveNewVersion) {
        if (!isDoubleClick) // The first click can have saved its new version by now.
            desk.saveNewVersion();
    } else if (const auto* song = songToOverwrite())
        browser.overwrite(*song, showsOther ? preview.message() : juce::String{});
}

// It exports and saves the open song only, whatever is selected.
void SongWindow::refreshSaving()
{
    lookForNewNames();
    const auto buttons = saveButtons();
    const auto isRename = buttons.first == SaveButtons::First::rename;
    const auto isOverwrite = buttons.second == SaveButtons::Second::overwrite;
    const auto isNewVersion = buttons.second == SaveButtons::Second::saveNewVersion;
    save.setButtonText(showsOther ? "Save (Current)" : isRename ? "Rename" : "Save");
    save.setTooltip(showsOther ? saveOpenTooltip : isRename ? renameTooltip : saveTooltip);
    saveNew.setButtonText(isOverwrite ? "Overwrite" : isNewVersion ? "Save New Version" : "Save new");
    saveNew.setTooltip(isOverwrite ? overwriteTooltip : isNewVersion ? saveNewVersionTooltip : saveNewTooltip);
    look::setColour(saveNew, juce::TextButton::textColourOffId,
                    isOverwrite ? &look::Skin::ribbitRed : &look::Skin::text);
    for (auto [button, isUsable] : {std::pair{&save, buttons.canUseFirst}, {&saveNew, buttons.canUseSecond}}) {
        if (!isUsable && button->hasKeyboardFocus(true))
            focusSongs(); // A button that goes grey would leave the keyboard nowhere.
        button->setEnabled(isUsable);
    }
    exportFile.setEnabled(!showsOther);
    exportSound.setEnabled(!showsOther);
    movedNote.show(browser.moved()); // While it is there, the other notes are not.
    reason.setText(buttons.why, juce::dontSendNotification);
    reason.setVisible(buttons.why.isNotEmpty() && !movedNote.isVisible());
    const auto isLeftUnsaved = showsOther && desk.hasUnsavedChanges() && !movedNote.isVisible();
    if (isLeftUnsaved && !unsavedNote->isVisible())
        announce(*this, unsavedNote->getTitle());
    unsavedNote->setVisible(isLeftUnsaved);
    placeNotes();
    refreshSavePicture();
}

juce::File SongWindow::fileOfShownSong() const
{
    if (!preview.isOn())
        return desk.file();
    const auto* chosen = browser.chosen();
    return chosen != nullptr && preview.song() != nullptr ? fileOf(chosen->path) : juce::File{};
}

void SongWindow::refreshSavePicture()
{
    // It stays as it is while a song is being read, or it would flicker for everyone who walks through the list.
    const auto isComing = preview.isOn() && preview.song() == nullptr && preview.message().isEmpty();
    const auto canSavePicture = fileOfShownSong() != juce::File{};
    if (isComing)
        return;
    savePicture.setEnabled(canSavePicture);
    savePicture.setTooltip(canSavePicture   ? "Saves the picture below as a PNG file, beside the file of the song"
                           : preview.isOn() ? "There is no picture of this song."
                                            : "Save the song first. The picture goes beside its file.");
}

void SongWindow::refreshBrowser()
{
    songs.refresh();
    gallery.refresh();
    const bool canGoBack = browser.isAway();
    if (!canGoBack && cancel.hasKeyboardFocus(false))
        focusSongs();
    cancel.setVisible(canGoBack);
    const auto* chosen = browser.chosen();
    const auto isSong = chosen != nullptr && chosen->kind == SongBrowser::Row::Kind::song;
    if (!isSong && (newFromFile.hasKeyboardFocus(true) || setDefault.hasKeyboardFocus(true)))
        focusSongs();
    newFromFile.setEnabled(isSong);
    setDefault.setEnabled(isSong);
    open.setEnabled(chosen != nullptr && browser.canOpen(*chosen));
    const auto isOtherSong = isSong && !browser.isOpenSong(*chosen);
    remove.setEnabled(isOtherSong && browser.canDelete(*chosen));
    isOtherSong ? preview.show(*chosen) : preview.showNothing();
    refresh();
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

    // The one in the middle can be wider than the two others, for a long name.
    const auto placeRow = [&side](juce::Component& left, juce::Component& middle, juce::Component& right, int wider) {
        auto row = side.removeFromTop(drawnRowHeight).expanded(0, marginOfRow);
        side.removeFromTop(gap);
        const auto width = (row.getWidth() - 2 * gap - wider) / 3;
        left.setBounds(row.removeFromLeft(width));
        right.setBounds(row.removeFromRight(width));
        middle.setBounds(row.reduced(gap, 0));
    };
    for (auto& field : fields) {
        field.place(side.removeFromTop(drawnRowHeight));
        side.removeFromTop(gap);
    }
    placeRow(newSong, save, saveNew, 0);
    placeRow(exportFile, exportSound, savePicture, 40);
    pictureArea = side.removeFromTop(side.getWidth());
    placePicture();

    heading = area.removeFromTop(touchTarget);
    close.setBounds(heading.removeFromRight(closeButtonWidth));
    heading.removeFromRight(gapBeforeClose);
    asList.setBounds(heading.removeFromRight(viewButtonWidth));
    asGallery.setBounds(heading.removeFromRight(viewButtonWidth));
    heading.removeFromRight(gapBeforeClose);
    versionMode.setBounds(heading.removeFromRight(versionModeWidth));
    area.removeFromTop(gap);
    path.setBounds(area.removeFromTop(touchTarget));
    area.removeFromTop(gap);
    auto buttons = area.removeFromBottom(touchTarget);
    remove.setBounds(buttons.removeFromRight(listButtonWidth));
    for (auto* button : {&open, &cancel}) {
        button->setBounds(buttons.removeFromLeft(listButtonWidth));
        buttons.removeFromLeft(gap);
    }
    notePlace = buttons.withTrimmedLeft(gap);
    movedNote.setBounds(notePlace.withTrimmedRight(gap));
    placeNotes();
    area.removeFromBottom(gapBeforeClose);
    auto templateRow = area.removeFromBottom(touchTarget);
    newFromFile.setBounds(templateRow.removeFromLeft(newFromFileButtonWidth));
    templateRow.removeFromLeft(gap);
    setDefault.setBounds(templateRow.removeFromLeft(templateButtonWidth));
    templateRow.removeFromLeft(gapBeforeClose);
    defaultNote.setBounds(templateRow);
    area.removeFromBottom(gapBeforeClose);
    songs.setBounds(area);
    gallery.setBounds(area);
}

void SongWindow::Field::place(juce::Rectangle<int> row)
{
    labelBounds = row.removeFromLeft(fieldLabelWidth);
    editor.setBounds(row);
}

// When both are there, one stands below the other.
void SongWindow::placeNotes()
{
    auto place = notePlace;
    const auto areBoth = reason.isVisible() && unsavedNote->isVisible();
    const auto top = areBoth ? place.removeFromTop(place.getHeight() / 2) : place;
    reason.setBounds(top.withTrimmedRight(look::size::gap));
    unsavedNote->setBounds(place);
}

void SongWindow::placePicture()
{
    auto area = pictureArea;
    if (message.isVisible() && preview.song() != nullptr)
        message.setBounds(area.removeFromBottom(messageHeight).withTrimmedTop(look::size::gap));
    else
        message.setBounds(area.reduced(look::size::touchTarget));
    message.setJustificationType(preview.song() != nullptr ? juce::Justification::topLeft
                                                           : juce::Justification::centred);
    picture.setBounds(area.withSizeKeepingCentre(area.getHeight(), area.getHeight()));
}

} // namespace iconsequence
