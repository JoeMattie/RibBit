#include "ShortMessage.h"

namespace iconsequence {

ShortMessage::ShortMessage(Workspace& workspaceToUse) : workspace(workspaceToUse)
{
    setTitle("Message");
    workspace.addListener(this);
}

ShortMessage::~ShortMessage()
{
    workspace.removeListener(this);
}

void ShortMessage::messageToShow(const juce::String& newText)
{
    constexpr int shortestTime = 5000, timeForEachLetter = 80; // In milliseconds, for slow readers.
    text = newText;
    setDescription(text);
    setVisible(true);
    repaint();
    startTimer(juce::jmax(shortestTime, timeForEachLetter * text.length()));
    juce::AccessibilityHandler::postAnnouncement(text, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

void ShortMessage::messageToTakeBack(const juce::String& oldText)
{
    if (text == oldText)
        hide();
}

void ShortMessage::hide()
{
    stopTimer();
    setVisible(false);
}

void ShortMessage::paint(juce::Graphics& g)
{
    g.setColour(look::colour::panel);
    g.fillRect(getLocalBounds());
    g.setColour(look::colour::warning);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(look::size::outline), look::size::corner,
                           look::size::outline);

    // As large as it can be. The name of a song can be long, and one without spaces goes on in the next line.
    const auto room = getLocalBounds().reduced(8, 4);
    for (const auto& font : {look::font::body(), look::font::label(), look::font::tiny()}) {
        juce::AttributedString words;
        words.append(text, font, look::colour::warning);
        words.setJustification(juce::Justification::centredLeft);
        words.setWordWrap(juce::AttributedString::byChar);
        juce::TextLayout layout;
        layout.createLayout(words, static_cast<float>(room.getWidth()));
        if (layout.getHeight() <= static_cast<float>(room.getHeight()))
            return layout.draw(g, room.toFloat());
    }
    // Only the path to a folder can be as long as that. It ends in dots.
    const auto smallest = look::font::tiny();
    g.setFont(smallest);
    g.drawFittedText(text, room, juce::Justification::centredLeft,
                     static_cast<int>(static_cast<float>(room.getHeight()) / smallest.getHeight()));
}

} // namespace iconsequence
