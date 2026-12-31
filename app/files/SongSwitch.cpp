#include "SongSwitch.h"
#include "Question.h"
#include "../keyboard/ComputerKeys.h"

namespace iconsequence {

namespace {
constexpr char placeOfSwitchKey = '\\';

struct SignsOnLetter {
    bool plays = false;
    bool isUnsaved = false;

    friend bool operator==(const SignsOnLetter&, const SignsOnLetter&) = default;
};
} // namespace

class SongSwitch::LetterButton final : public juce::TextButton, public HasKey {
public:
    explicit LetterButton(const juce::String& letter) : juce::TextButton{letter}
    {
        setToggleable(true); // For screen readers.
        setMouseClickGrabsKeyboardFocus(false); // The grid keeps the arrow keys.
        show(false, {});
    }

    void show(bool isNowInView, SignsOnLetter now)
    {
        setToggleState(isNowInView, juce::dontSendNotification);
        if (std::exchange(signs, now) != now)
            repaint();
        setTitle("Song " + getButtonText() + (signs.plays ? ", playing" : "") + (signs.isUnsaved ? ", not saved" : ""));
    }

    juce::String getTooltip() override
    {
        const auto song = "song " + getButtonText();
        const auto what = getToggleState() ? "This is " + song : "Shows " + song + " (" + keyNow() + ")";
        return what + (signs.plays ? "\nThe triangle means that you hear this song." : "") +
               (signs.isUnsaved ? "\nThe dot means that there are changes to save." : "");
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        juce::TextButton::paintButton(g, isHovered, isPressed);
        const auto middle = getLocalBounds().toFloat().getCentre();
        const auto setColour = [&](juce::Colour atRest) {
            const auto colour = getToggleState() ? look::colour::textOnActive : atRest;
            g.setColour(colour.withMultipliedAlpha(isEnabled() ? 1.0f : 0.6f)); // As the letter.
        };
        if (signs.plays) {
            constexpr float width = 6.5f, height = 9.0f, tipBeforeMiddle = 6.0f;
            const auto tip = middle.translated(-tipBeforeMiddle, 0);
            juce::Path triangle;
            triangle.addTriangle(tip, tip.translated(-width, -height / 2), tip.translated(-width, height / 2));
            setColour(look::colour::active);
            g.fillPath(triangle);
        }
        if (signs.isUnsaved) {
            constexpr float dotSize = 5.0f;
            setColour(look::colour::warning);
            g.fillEllipse(juce::Rectangle{dotSize, dotSize}.withCentre(middle.translated(9, -7)));
        }
    }

private:
    SignsOnLetter signs;
};

SongSwitch::SongSwitch(LetterAt letterAtPlace)
    : letterAt(std::move(letterAtPlace)),
      buttons{std::make_unique<LetterButton>(questions::letterOf(WhichSong::a)),
              std::make_unique<LetterButton>(questions::letterOf(WhichSong::b))}
{
    setTitle("Songs X and Y");
    for (const auto song : {WhichSong::a, WhichSong::b}) {
        auto& button = *buttons[static_cast<std::size_t>(song)];
        button.keyNow = [this, &button] { // It leads away from the one in view.
            return button.getToggleState() ? juce::String{} : keyAtPlace(placeOfSwitchKey, letterAt).label;
        };
        button.onClick = [this, song] { onSwitch(song); };
        addAndMakeVisible(button);
    }
    buttons.front()->setConnectedEdges(juce::Button::ConnectedOnRight);
    buttons.back()->setConnectedEdges(juce::Button::ConnectedOnLeft);
    show({});
}

SongSwitch::~SongSwitch() = default;

void SongSwitch::show(const Songs& songs)
{
    const auto showOn = [&songs](LetterButton& button, WhichSong song, bool isUnsaved) {
        button.show(songs.inView == song, {.plays = songs.playing == song, .isUnsaved = isUnsaved});
    };
    showOn(*buttons.front(), WhichSong::a, songs.isAUnsaved);
    showOn(*buttons.back(), WhichSong::b, songs.isBUnsaved);
    for (const auto& button : buttons)
        button->setEnabled(songs.canChange);
}

bool SongSwitch::isItsKey(const juce::KeyPress& key) const
{
    return isVisible() && !key.getModifiers().isAnyModifierKeyDown() &&
           keyAtPlace(placeOfSwitchKey, letterAt).isPressedBy(key) && isFromPlace(placeOfSwitchKey).value_or(true);
}

bool SongSwitch::press(const juce::KeyPress& key)
{
    if (!isItsKey(key) || isTypingOrChoosing())
        return false;
    auto& other = buttons.front()->getToggleState() ? *buttons.back() : *buttons.front();
    const auto holdsSomething = juce::Desktop::getInstance().getNumDraggingMouseSources() > 0;
    if (!holdsSomething && other.isEnabled() && isInReach(other))
        other.onClick();
    return true; // Or a Mac would beep.
}

void SongSwitch::resized()
{
    auto area = getLocalBounds();
    buttons.front()->setBounds(area.removeFromLeft(area.getWidth() / 2));
    buttons.back()->setBounds(area);
}

} // namespace iconsequence
