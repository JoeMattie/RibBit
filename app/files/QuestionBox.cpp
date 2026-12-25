#include "QuestionBox.h"

namespace iconsequence {

namespace {
constexpr int cardWidth = 640;
constexpr int cardPadding = 24;
constexpr int cardTitleHeight = 28;
constexpr int lineHeight = 20;
constexpr int mostLinesInView = 10;
constexpr int answerWidth = 136;
constexpr float dimmed = 0.7f;
} // namespace

QuestionBox::QuestionBox(const Question& toAsk) : question(toAsk)
{
    setTitle(question.title);
    setDescription(question.text);
    setWantsKeyboardFocus(true);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);

    text.setWordWrap(juce::AttributedString::byWord);
    text.append(question.text, look::font::body(), look::colour::text);

    lines.setTitle("Details");
    lines.setMultiLine(true);
    lines.setReadOnly(true);
    lines.setCaretVisible(false);
    lines.setColour(juce::TextEditor::backgroundColourId, look::colour::page);
    lines.setColour(juce::TextEditor::outlineColourId, look::colour::divider);
    lines.setColour(juce::TextEditor::textColourId, look::colour::text);
    lines.setFont(look::font::body());
    lines.setText(question.lines.joinIntoString("\n"), false);
    addChildComponent(lines);
    lines.setVisible(!question.lines.isEmpty());

    for (int index = 0; index < static_cast<int>(question.answers.size()); ++index) {
        const auto& answer = question.answers[static_cast<size_t>(index)];
        auto* button = answers.add(std::make_unique<juce::TextButton>(answer.label));
        look::setWarning(*button, answer.losesSomething);
        button->onClick = [this, index] { give(index); };
        if (answer.losesSomething) {
            auto* press = losingPresses.add(std::make_unique<DeliberatePress>(*button));
            button->onClick = [this, index, press] {
                if (press->wasMeant())
                    give(index);
            };
        }
        addAndMakeVisible(button);
    }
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
    if (key != juce::KeyPress::escapeKey)
        return false;
    give(question.escape);
    return true;
}

int QuestionBox::textHeight() const
{
    juce::TextLayout layout;
    layout.createLayout(text, static_cast<float>(cardWidth - 2 * cardPadding));
    return juce::roundToInt(std::ceil(layout.getHeight()));
}

int QuestionBox::linesHeight() const
{
    constexpr int fewest = 3; // Room for a long line that goes on below.
    return juce::jlimit(fewest, mostLinesInView, question.lines.size() + 1) * lineHeight;
}

juce::Rectangle<int> QuestionBox::card() const
{
    const auto details = lines.isVisible() ? linesHeight() + 2 * look::size::gap : 0;
    const auto height = 2 * cardPadding + cardTitleHeight + look::size::gap + textHeight() + details + cardPadding +
                        look::size::touchTarget;
    return getLocalBounds().withSizeKeepingCentre(cardWidth, height);
}

void QuestionBox::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page.withAlpha(dimmed));
    const auto box = card();
    g.setColour(look::colour::panel);
    g.fillRoundedRectangle(box.toFloat(), look::size::corner);
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(box.toFloat().reduced(look::size::outline / 2), look::size::corner, look::size::outline);

    auto area = box.reduced(cardPadding);
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    g.drawFittedText(question.title, area.removeFromTop(cardTitleHeight), juce::Justification::centredLeft, 1);
    area.removeFromTop(look::size::gap);
    text.draw(g, area.removeFromTop(textHeight()).toFloat());
}

void QuestionBox::resized()
{
    auto area = card().reduced(cardPadding);
    auto row = area.removeFromBottom(look::size::touchTarget);
    row.removeFromLeft(row.getWidth() - answers.size() * (answerWidth + look::size::gap) + look::size::gap);
    for (auto* answer : answers) {
        answer->setBounds(row.removeFromLeft(answerWidth));
        row.removeFromLeft(look::size::gap);
    }
    area.removeFromBottom(cardPadding);
    lines.setBounds(area.removeFromBottom(linesHeight()));
}

} // namespace iconsequence
