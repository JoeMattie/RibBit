#pragma once

#include "../look/Skins.h"

namespace iconsequence {

struct AppContext;

// The section of the settings for the colours of the app. Each card shows a skin in its own colours. A click on one
// changes the whole app at once. The skins that somebody made come after those of the app, and the row scrolls sideways
// when there are many. The last card makes a new one from the skin that the app has. The switch below the cards is for
// all skins.
class SkinSettings final : public juce::Component, private juce::ChangeListener {
public:
    explicit SkinSettings(AppContext&);
    ~SkinSettings() override;

    void resized() override;

private:
    class Card;
    class MakeCard;
    class Note;

    struct Own {
        look::OwnSkinWithFile own;
        juce::String name; // On its card, which is unlike that of all others.
        juce::String remark;

        bool operator==(const Own&) const = default;
    };

    void addCard(std::unique_ptr<Card>);
    void switchInstrumentInNotes();
    std::vector<Own> ownSkinsNow() const;
    void showOwnSkins();
    void showChosen();
    void placeCards();
    void scrollTo(const juce::Component& card);
    // First asks whether to save the skin that the app has, if it would be lost.
    template <typename Skin>
    void choose(const Skin&);
    void leaveSkin(std::function<void()> then);
    void makeOwn();
    void openPage();
    void changeListenerCallback(juce::ChangeBroadcaster*) override { showOwnSkins(); }

    AppContext& context;
    juce::Component row;
    juce::OwnedArray<Card> cards;
    std::vector<Own> shownOwn; // The last cards, in the same order.
    std::unique_ptr<MakeCard> make;
    juce::Viewport rowInView;
    juce::ToggleButton instrumentInNotes{"Instrument colour in the notes"};
    juce::TextButton change{"Change this skin...", "Opens the colours and sliders of your own skin"};
    juce::TextButton showFile{"Show in folder"};
    juce::File fileOfChosen; // Empty for a skin of the app, and for an own one that has no file yet.
    std::unique_ptr<Note> note;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SkinSettings)
};

} // namespace iconsequence
