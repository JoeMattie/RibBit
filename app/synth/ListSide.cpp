#include "ListSide.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int secondsToConfirm = 4;
constexpr int secondsToRead = 6;

// The name of the sound is there in full, so that nobody takes "Bass 12" for "Bass 13". When the room is too small, the
// letters get smaller, and then the name of the folder shorter.
juce::TextLayout questionIn(juce::Rectangle<float> room, const juce::String& question)
{
    const auto dots = juce::String::fromUTF8("…");
    const auto layoutOf = [&](const juce::String& words, const juce::Font& font) {
        juce::AttributedString text{words};
        text.setFont(font);
        text.setColour(look::colour::text);
        text.setJustification(juce::Justification::centredLeft);
        text.setWordWrap(juce::AttributedString::byChar); // Between words, and inside those longer than a line.
        juce::TextLayout layout;
        layout.createLayout(text, room.getWidth());
        return layout;
    };
    auto layout = layoutOf(question, look::font::body());
    if (layout.getHeight() > room.getHeight())
        layout = layoutOf(question, look::font::label());
    for (auto letters = question.length() - 2; layout.getHeight() > room.getHeight() && letters > 0; --letters)
        layout = layoutOf(question.substring(0, letters) + dots + "?", look::font::label());
    return layout;
}
} // namespace

ListSide::ListSide(Texts itsTexts, juce::Button* confirmation)
    : texts(std::move(itsTexts)), done(texts.done, texts.whereDoneLeads), confirm(confirmation)
{
    setMouseClickGrabsKeyboardFocus(false); // Or a click between the buttons leads it to the way back.
    heading.setFont(look::font::label());
    look::setColour(heading, juce::Label::textColourId, &look::Skin::textQuiet);
    heading.setMinimumHorizontalScale(1.0f);
    heading.setBorderSize({});
    heading.setInterceptsMouseClicks(false, false); // See mouseUp().
    newFolder.setTooltip("Makes a folder for your own " + texts.noun + "s");
    newFolder.onClick = [this] { onNewFolder(); };
    done.onClick = [this] { onDone(); };
    rename.onClick = [this] {
        if (const auto owned = inHand(); owned && owned->isFolder())
            onRenameFolder(owned->folder);
        else
            onRename();
    };
    remove.onClick = [this] { pressDelete(); };
    remove.setMouseClickGrabsKeyboardFocus(true); // A click that asks leads the focus to Edit, see askBeforeDeleting().

    addAndMakeVisible(heading);
    addAndMakeVisible(newFolder);
    addAndMakeVisible(done);
    if (confirm)
        addChildComponent(confirm);
    addChildComponent(rename);
    addChildComponent(remove);
}

juce::String ListSide::wordsFor(const Owned& owned) const
{
    if (!owned.isFolder())
        return owned.shownName;
    // The name comes last, because questionIn() cuts the end.
    const auto start = owned.soundsInside == 1 ? "1 " + texts.noun + " and its"
                                               : juce::String(owned.soundsInside) + " " + texts.noun + "s and their";
    return start + " folder " + owned.shownName;
}

void ListSide::refresh(const juce::String& whatListIsFor, bool isSaving, bool canBeDone)
{
    const auto owned = isSaving ? std::nullopt : inHand();
    rename.setVisible(owned.has_value());
    remove.setVisible(owned.has_value());
    usualHeading = whatListIsFor;
    if (toDelete && toDelete != owned)
        askBeforeDeleting(std::nullopt);
    else
        showWhatIsInHand(owned);
    done.setVisible(!isSaving);
    done.setEnabled(canBeDone);
    showHeading();
}

// What needs more room than the heading has. It stands in the place of New folder.
juce::String ListSide::longWords() const
{
    if (toDelete)
        return questionAbout(*toDelete);
    const auto room = heading.getBorderSize().subtractedFrom(heading.getLocalBounds()).getWidth();
    return juce::GlyphArrangement::getStringWidthInt(heading.getFont(), said) > room ? said : juce::String{};
}

void ListSide::showHeading()
{
    const auto hasRoom = longWords().isEmpty();
    newFolder.setVisible(hasRoom);
    if (confirm) {
        confirm->setVisible(hasRoom && done.isVisible());
        resized();
    }
    repaint();
    heading.setText(hasRoom && said.isNotEmpty() ? said : usualHeading, juce::dontSendNotification);
}

void ListSide::say(const juce::String& text)
{
    askBeforeDeleting(std::nullopt);
    said = text;
    showHeading();
    if (isShowing())
        juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
    startTimer(1000 * secondsToRead);
}

void ListSide::timerCallback()
{
    askBeforeDeleting(std::nullopt);
    said.clear();
    showHeading();
}

// A question with a long name needs four lines. A label would cut off the end of a name in one long word.
void ListSide::paint(juce::Graphics& g)
{
    const auto words = longWords();
    if (words.isEmpty())
        return;
    questionIn(questionArea.toFloat(), words).draw(g, questionArea.toFloat());
}

// While no panel is open, the button Edit in the row of the instrument reaches up to where the line above Edit is here.
// So a click on that line is one on Edit.
void ListSide::mouseUp(const juce::MouseEvent& event)
{
    const auto line = heading.getBounds();
    if (done.isVisible() && done.isEnabled() && line.contains(event.getMouseDownPosition()) &&
        line.getUnion(done.getBounds()).contains(event.getPosition()))
        onDone();
}

// The buttons are in line with the rows of the lists beside them. Edit is where the button of that name is while no
// panel is open.
void ListSide::resized()
{
    auto area = getLocalBounds();
    heading.setBounds(area.removeFromTop(ButtonShelf::headingHeight));
    const auto rowHeight = area.getHeight() / ButtonShelf::rowsInView;
    const auto takeRow = [&] {
        return area.removeFromTop(rowHeight).withTrimmedBottom(ButtonShelf::gapBetweenButtons);
    };
    const auto pairIn = [](juce::Rectangle<int> row, juce::Button& left, juce::Button& right) {
        left.setBounds(row.removeFromLeft((row.getWidth() - ButtonShelf::gapBetweenButtons) / 2));
        right.setBounds(row.withTrimmedLeft(ButtonShelf::gapBetweenButtons));
    };
    const auto first = takeRow(), second = takeRow(), third = takeRow();
    if (confirm && confirm->isVisible() && rename.isVisible()) {
        pairIn(first, done, newFolder);
        confirm->setBounds(second);
    } else {
        done.setBounds(first);
        newFolder.setBounds(second);
        if (confirm)
            confirm->setBounds(third);
    }
    questionArea = second.withTop(first.getBottom() + 1).withBottom(third.getY() - 1);
    pairIn(third, rename, remove);
}

void ListSide::showWhatIsInHand(const std::optional<Owned>& owned)
{
    const auto isFolder = owned && owned->isFolder();
    rename.setButtonText(isFolder ? "Rename folder" : "Rename");
    rename.setTooltip(isFolder ? juce::String{"Gives your folder another name"}
                               : "Gives this " + texts.noun + " another name");
    if (toDelete) {
        remove.setButtonText("Really delete?");
        remove.setTitle(questionAbout(*toDelete)); // For a screen reader.
        remove.setTooltip("Tap again to delete " + wordsFor(*toDelete));
        return;
    }
    remove.setButtonText(isFolder ? "Delete folder" : "Delete");
    remove.setTitle({});
    remove.setTooltip(isFolder ? "Deletes your folder and the " + texts.noun + "s in it. " + texts.afterDeleteFolder
                               : "Deletes this " + texts.noun + " from the list. " + texts.afterDelete);
}

void ListSide::pressDelete()
{
    const auto wasMeant = deleting.wasMeant();
    const auto owned = inHand();
    const auto losesNothing = owned && owned->isFolder() && owned->soundsInside == 0;
    if (!owned || !(losesNothing || (wasMeant && toDelete == owned))) {
        if (!toDelete)
            askBeforeDeleting(owned);
        return;
    }
    askBeforeDeleting(std::nullopt);
    if (const auto isGone = onDelete(*owned); !isGone)
        say(toText(isGone.error().message));
}

// Undo brings back only a sound that was saved in the song. The files of the others are not part of it.
void ListSide::askBeforeDeleting(std::optional<Owned> owned)
{
    const auto isNewQuestion = owned != toDelete;
    toDelete = std::move(owned);
    if (isNewQuestion)
        deleting.warningAppears();
    const auto isAsking = toDelete.has_value();
    showHeading();
    showWhatIsInHand(isAsking ? toDelete : inHand());
    rename.setEnabled(!isAsking); // It stays where it is, so that a click there by mistake does not delete.
    look::setWarning(remove, isAsking);
    remove.setMouseClickGrabsKeyboardFocus(!isAsking); // A click that asks leads the focus to Edit, see below.
    if (isAsking) {
        deleting.moveOldFocusTo(done); // So that Return does not answer when it is held or pressed once more.
        startTimer(1000 * secondsToConfirm);
    } else {
        stopTimer();
    }
}

} // namespace iconsequence
