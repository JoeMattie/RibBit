#include "MidiKeyboardField.h"

#include <limits>

namespace iconsequence {

namespace {
const juce::String leftOut = juce::String::fromUTF8("…");
constexpr int fewestLetters = 12;

// How a text is written, from the most that it can say to the least.
struct Writing {
    juce::Font fontOfNames = look::font::body();
    int lettersInName = std::numeric_limits<int>::max();
    bool hasAdvice = true;
    bool hasEachName = true; // Or else only how many there are.
};

juce::StringArray allOf(const KeyboardNames& names)
{
    auto all = names.open;
    all.addArray(names.refused);
    all.addArray(names.lost);
    return all;
}

int lettersInCommon(const juce::String& one, const juce::String& other)
{
    int count = 0;
    for (auto a = one.getCharPointer(), b = other.getCharPointer(); !a.isEmpty() && *a == *b; ++a, ++b)
        ++count;
    return count;
}

// Leaves out what is in the middle, but not the first letter by which it differs from the most similar other name.
juce::String shortened(const juce::String& name, const juce::StringArray& all, int letters)
{
    if (name.length() <= letters)
        return name;
    int differsAt = 0;
    for (const auto& other : all)
        if (other != name)
            differsAt = juce::jmax(differsAt, lettersInCommon(name, other));

    const int atEnd = letters / 2;
    const int atStart = letters - atEnd - 1;
    const auto start = name.substring(0, atStart) + leftOut;
    const bool differsInMiddle = differsAt >= atStart && differsAt < name.length() - atEnd;
    return differsInMiddle ? start + name.substring(differsAt, differsAt + atEnd - 1) + leftOut
                           : start + name.getLastCharacters(atEnd);
}

juce::AttributedString write(const KeyboardNames& names, const Writing& writing)
{
    const auto listed = [&writing, all = allOf(names)](const juce::StringArray& some) {
        if (!writing.hasEachName && some.size() > 1)
            return juce::String(some.size()) + " keyboards";
        juce::StringArray shorter;
        for (const auto& name : some)
            shorter.add(shortened(name, all, writing.lettersInName));
        return shorter.joinIntoString(", ");
    };

    juce::AttributedString text;
    // This breaks only a word that is longer than a line. With byWord, JUCE leaves out the end of such a word.
    text.setWordWrap(juce::AttributedString::byChar);
    if (!names.open.isEmpty())
        text.append(listed(names.open), writing.fontOfNames, look::colour::text);
    else if (names.refused.isEmpty())
        text.append("None connected", writing.fontOfNames, look::colour::text);
    juce::String between = text.getText().isEmpty() ? "" : "\n";
    const auto addSentence = [&](const juce::String& sentence, juce::Colour colour) {
        text.append(between + sentence, look::font::label(), colour);
        between = " ";
    };
    if (!names.refused.isEmpty())
        addSentence(cannotUse(listed(names.refused), names.refused.size()), look::colour::warning);
    if (!names.lost.isEmpty())
        addSentence("No longer connected: " + listed(names.lost) + ".", look::colour::text);
    if (writing.hasAdvice && names.advice.isNotEmpty())
        addSentence(names.advice, look::colour::textQuiet);
    return text;
}

juce::TextLayout fitted(const KeyboardNames& names, juce::Rectangle<float> area)
{
    juce::TextLayout text;
    const auto fits = [&](const Writing& writing) {
        text.createLayout(write(names, writing), area.getWidth());
        return text.getWidth() <= area.getWidth() && text.getHeight() <= area.getHeight();
    };
    Writing writing;
    if (fits(writing))
        return text;
    writing.fontOfNames = look::font::label();
    if (fits(writing))
        return text;

    writing.hasAdvice = false;
    int most = fewestLetters, tooMany = 0;
    for (const auto& name : allOf(names))
        tooMany = juce::jmax(tooMany, name.length() + 1);
    while (tooMany - most > 1) {
        writing.lettersInName = (most + tooMany) / 2;
        (fits(writing) ? most : tooMany) = writing.lettersInName;
    }
    writing.lettersInName = most;
    writing.hasEachName = fits(writing);
    if (!writing.hasEachName)
        fits(writing);
    return text;
}
} // namespace

void MidiKeyboardField::show(const KeyboardNames& now)
{
    if (now == names && getTitle().isNotEmpty()) // Without a keyboard, the first names are as empty as those before.
        return;
    names = now;
    const auto whole = write(names, {}).getText();
    setTitle("MIDI keyboard: " + whole.replace("\n", ". "));
    setTooltip(whole);
    repaint();
}

void MidiKeyboardField::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const auto text = fitted(names, area);
    // A short text stands in the middle of the row, as the words in the menus beside it do.
    text.draw(g, area.withTrimmedTop(juce::jmax(0.0f, (look::size::touchTarget - text.getHeight()) / 2)));
}

std::unique_ptr<juce::AccessibilityHandler> MidiKeyboardField::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::staticText);
}

} // namespace iconsequence
