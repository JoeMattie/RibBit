#include "QuestionBox.h"
#include "Card.h"

namespace iconsequence {

namespace {
constexpr int lineHeight = 20;
constexpr int mostLinesInView = 10;
constexpr int usualAnswerWidth = 136;
constexpr int contentWidth = card::width - 2 * card::padding;
} // namespace

QuestionBox::QuestionBox(const Question& toAsk) : question(toAsk)
{
    setTitle(question.title);
    setDescription(question.text);
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    text.setWordWrap(juce::AttributedString::byChar); // Only breaks a word that is wider than the box, as in a path.
    text.append(question.text, look::font::body(), look::colour::text);

    lines.setTitle("Details");
    lines.setMultiLine(true);
    lines.setReadOnly(true);
    lines.setCaretVisible(false);
    look::setColour(lines, juce::TextEditor::backgroundColourId, &look::Skin::page);
    look::setColour(lines, juce::TextEditor::outlineColourId, &look::Skin::divider);
    look::setColour(lines, juce::TextEditor::textColourId, &look::Skin::text);
    lines.setFont(look::font::body());
    lines.setText(question.lines.joinIntoString("\n"), false);
    addChildComponent(lines);
    lines.setVisible(!question.lines.isEmpty());

    closing.setText(questions::closingWaits(), juce::dontSendNotification);
    closing.setFont(look::font::body());
    closing.setBorderSize({});
    look::setColour(closing, juce::Label::textColourId, &look::Skin::warning);
    addChildComponent(closing);

#if !defined(__EMSCRIPTEN__)
    if (question.exportOffer != nullptr) {
        choices = std::make_unique<ExportChoicesView>(*question.exportOffer);
        addAndMakeVisible(*choices);
    }

#endif
    for (int index = 0; index < static_cast<int>(question.answers.size()); ++index) {
        const auto& answer = question.answers[static_cast<size_t>(index)];
        auto* button = answers.add(std::make_unique<juce::TextButton>(answer.label));
        look::setWarning(*button, answer.losesSomething);
        button->onClick = [this, index] { give(index); };
        if (index != question.escape) {
            auto* press = deliberatePresses.add(std::make_unique<DeliberatePress>(*button));
            press->onEarlyPress = [this] { pressWasLost(); };
            button->onClick = [this, index, press] {
                if (press->wasMeant())
                    pick(index, *press);
            };
        }
        addAndMakeVisible(button);
    }
}

void QuestionBox::pick(int answer, DeliberatePress& press)
{
    const auto& askAgain = question.answers[static_cast<size_t>(answer)].askAgain;
    auto& button = *answers[answer];
    if (askAgain.isEmpty() || button.getButtonText() == askAgain)
        return give(answer);
    button.setButtonText(askAgain);
    press.warningAppears();
    // So that Return deletes nothing when it is held or comes again. Both, because the first does nothing while another
    // window is in front, and the second does nothing when the focus is elsewhere.
    auto& safe = *answers[question.escape];
    safe.grabKeyboardFocus();
    press.moveOldFocusTo(safe);
}

void QuestionBox::give(int answer)
{
    // Later, because the button that was clicked goes away with this.
    juce::MessageManager::callAsync([self = SafePointer<QuestionBox>{this}, answer] {
        if (self != nullptr && self->onAnswer) {
            const auto tell = std::exchange(self->onAnswer, nullptr); // Once, also after a double click.
            tell(answer);
        }
    });
}

void QuestionBox::focusSafeAnswer()
{
    if (!isShowing())
        return;
    for (int index = 0; index < answers.size(); ++index)
        if (!question.answers[static_cast<size_t>(index)].losesSomething)
            return answers[index]->grabKeyboardFocus();
}

bool QuestionBox::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) {
        give(question.escape);
        return true;
    }
    if (key != juce::KeyPress::returnKey || choices == nullptr)
        return false;
    answers.getFirst()->triggerClick(); // Not give(), because Return has to wait like any other press.
    return true;
}

void QuestionBox::lookAndFeelChanged()
{
    text.setColour(look::colour::text);
}

int QuestionBox::textHeight() const
{
    juce::TextLayout layout;
    layout.createLayout(text, static_cast<float>(contentWidth));
    return juce::roundToInt(std::ceil(layout.getHeight()));
}

int QuestionBox::linesHeight() const
{
    constexpr int fewest = 3; // Room for a long line that goes on below.
    return juce::jlimit(fewest, mostLinesInView, question.lines.size() + 1) * lineHeight;
}

int QuestionBox::choicesHeight() const
{
    return choices != nullptr ? choices->neededHeight(contentWidth) : 0;
}

// All are as wide as the widest one, with everything that it can say.
int QuestionBox::answerWidth() const
{
    auto width = usualAnswerWidth;
    for (int index = 0; index < answers.size(); ++index) {
        const auto& answer = question.answers[static_cast<size_t>(index)];
        auto& button = *answers[index];
        const auto font = button.getLookAndFeel().getTextButtonFont(button, look::size::touchTarget);
        const auto sign = answer.losesSomething ? look::size::warningSign + look::size::gap : 0;
        for (const auto& words : {answer.label, answer.askAgain})
            width =
                std::max(width, juce::GlyphArrangement::getStringWidthInt(font, words) + sign + 2 * look::size::gap);
    }
    return width;
}

juce::Rectangle<int> QuestionBox::box() const
{
    const auto details = lines.isVisible() ? linesHeight() + 2 * look::size::gap : 0;
    const auto height = 2 * card::padding + card::titleHeight + look::size::gap + textHeight() + details +
                        choicesHeight() + card::padding + look::size::touchTarget;
    return getLocalBounds().withSizeKeepingCentre(card::width, height);
}

void QuestionBox::paint(juce::Graphics& g)
{
    text.draw(g, card::draw(g, box(), question.title).removeFromTop(textHeight()).toFloat());
}

// The half second is for reading, so it begins when the question can be seen. Drawing the page can take a while.
void QuestionBox::paintOverChildren(juce::Graphics&)
{
    if (std::exchange(hasBeenDrawn, true))
        return;
    for (auto* press : deliberatePresses)
        press->warningAppears();
}

void QuestionBox::pressWasLost()
{
    for (auto* press : deliberatePresses)
        press->pressWasLost();
}

void QuestionBox::sayThatClosingWaits()
{
    if (closing.isVisible())
        return;
    closing.setVisible(true);
    juce::AccessibilityHandler::postAnnouncement(closing.getText(),
                                                 juce::AccessibilityHandler::AnnouncementPriority::medium);
}

// JUCE gives the focus back to the part that had it, and that can lie behind this. A click can come before that.
void QuestionBox::windowCameBack()
{
    if (!hasKeyboardFocus(true) && !focusLastPart())
        focusSafeAnswer();
}

bool QuestionBox::focusLastPart()
{
    const auto* window = getPeer();
    auto* last = window != nullptr ? window->getLastFocusedSubcomponent() : nullptr;
    if (!isParentOf(last))
        return false;
    last->grabKeyboardFocus();
    return hasKeyboardFocus(true);
}

void QuestionBox::resized()
{
    auto area = box().reduced(card::padding);
    auto row = area.removeFromBottom(look::size::touchTarget);
    const auto width = answerWidth();
    row.removeFromLeft(row.getWidth() - answers.size() * (width + look::size::gap) + look::size::gap);
    for (auto* answer : answers) {
        answer->setBounds(row.removeFromLeft(width));
        row.removeFromLeft(look::size::gap);
    }
    closing.setBounds(area.removeFromBottom(card::padding));
    if (choices != nullptr)
        choices->setBounds(area.removeFromBottom(choicesHeight()));
    lines.setBounds(area.removeFromBottom(linesHeight()));
}

} // namespace iconsequence
