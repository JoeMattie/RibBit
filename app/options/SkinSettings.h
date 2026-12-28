#pragma once

namespace iconsequence {

class OwnSkins;

// The section of the settings for the colours of the app. Each card shows a skin in its own colours. A click on one
// changes the whole app at once. The skins that somebody made come after those of the app, and the row scrolls sideways
// when there are many.
class SkinSettings final : public juce::Component, private juce::ChangeListener {
public:
    SkinSettings(juce::PropertySet&, OwnSkins&);
    ~SkinSettings() override;

    void resized() override;

private:
    class Card;
    class Note;

    void addCard(std::unique_ptr<Card>);
    void showOwnSkins();
    void showChosen();
    void placeCards();
    void scrollTo(const juce::Component& card);
    void changeListenerCallback(juce::ChangeBroadcaster*) override { showOwnSkins(); }

    juce::PropertySet& settings;
    OwnSkins& ownSkins;
    juce::Component row;
    juce::OwnedArray<Card> cards;
    juce::Viewport rowInView;
    std::unique_ptr<Note> note;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinSettings)
};

} // namespace iconsequence
