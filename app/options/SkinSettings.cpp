#include "SkinSettings.h"
#include "../files/OwnSkins.h"
#include "../files/Paths.h"
#include "../shell/OtherPrograms.h"
#include "../synth/OwnPresets.h"
#include "LeavingSkin.h"
#include "SkinPage.h"

namespace iconsequence {

namespace {
constexpr int cardWidth = 144, cardHeight = 100, gapBetweenCards = 12;
constexpr int spaceAround = 10, spaceAboveCards = 8;
constexpr int scrollBarHeight = 8, spaceAboveScrollBar = 3, spaceAboveNote = 3;
constexpr int switchWidth = 244, changeWidth = 168, showFileWidth = 124;
constexpr int groupOfCards = 1;

// Whatever colours the app has given it since.
bool isSame(const std::optional<look::OwnSkinWithFile>& chosen, const look::OwnSkinWithFile& other)
{
    return chosen && chosen->skin.name == other.skin.name && chosen->file == other.file;
}
} // namespace

// Its name, too, has the colours of the skin. So the way back can always be read, whatever skin the app has.
class SkinSettings::Card final : public juce::Button {
public:
    Card(const look::NamedSkin& skin, bool isInstrumentInNotes, const juce::String& remark,
         std::function<void()> choose)
        : Button(skin.name)
    {
        setInstrumentInNotes(skin.skin, isInstrumentInNotes);
        setTitle(skin.name);
        setTooltip("Gives the whole app these colours" + remark);
        setClickingTogglesState(true);
        setRadioGroupId(groupOfCards, juce::dontSendNotification);
        setMouseClickGrabsKeyboardFocus(false); // The ring of the focus would hide the edge of the chosen one.
        onClick = [this, choose = std::move(choose)] {
            const auto* cardsInView = findParentComponentOfClass<juce::Viewport>();
            if (getToggleState() &&
                !cardsInView->isCurrentlyScrollingOnDrag()) // Another one loses its light as a click.
                choose();
            onEveryClick();
        };
    }

    std::function<void()> onKeyboardFocus, onEveryClick;

    void setInstrumentInNotes(bool isOn) { setInstrumentInNotes(skin(), isOn); }

private:
    void setInstrumentInNotes(const look::Skin& ofCard, bool isOn)
    {
        palette = std::make_unique<const look::Palette>(look::withInstrumentInNotes(ofCard, isOn));
        repaint();
    }

    void focusGained(FocusChangeType cause) override
    {
        Button::focusGained(cause);
        onKeyboardFocus();
    }

    const look::Skin& skin() const { return palette->skin; }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        const auto isChosen = getToggleState();
        constexpr float edgeOfChosen = 3.0f, inside = 9.0f, nameHeight = 24.0f;
        look::drawButtonBody(g, *this, getLocalBounds(), skin().panel, look::colour::outline, isHovered, isPressed);
        if (isChosen && !hasKeyboardFocus(false)) {
            g.setColour(look::colour::active);
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(edgeOfChosen / 2), look::size::corner,
                                   edgeOfChosen);
        }
        auto area = getLocalBounds().toFloat().reduced(inside);
        paintName(g, area.removeFromBottom(nameHeight).withTrimmedTop(4.0f), isChosen);
        paintButtons(g, area.removeFromBottom(10.0f));
        area.removeFromBottom(5.0f);
        paintNotes(g, area);
    }

    // Two rows of notes, the higher ones below, each on the key of another instrument.
    void paintNotes(juce::Graphics& g, juce::Rectangle<float> area) const
    {
        constexpr std::array<std::array<int, 4>, 2> semitones{{{4, 16, 28, 40}, {33, 45, 57, 69}}};
        const auto rowHeight = area.getHeight() / static_cast<float>(semitones.size());
        for (const auto& notes : semitones) {
            auto slots = area.removeFromTop(rowHeight);
            const auto slotWidth = slots.getWidth() / static_cast<float>(notes.size());
            for (const auto semitone : notes) {
                const auto key = slots.removeFromLeft(slotWidth).reduced(1.5f, 1.0f);
                const auto instrument = palette->instrumentColour(1 + semitone * 7 % 33);
                g.setColour(instrument);
                g.fillRoundedRectangle(key, 4.0f);
                g.setColour(palette->noteFill(Pitch{Pitch::lowest + semitone}, instrument));
                g.fillRoundedRectangle(key.reduced(2.0f, 1.5f).withTrimmedBottom(3.0f), 3.0f);
            }
        }
    }

    // One that is lit and one that is not.
    void paintButtons(juce::Graphics& g, juce::Rectangle<float> area) const
    {
        const auto width = area.getWidth() / 3;
        const auto lit = area.removeFromLeft(width).reduced(1.5f, 0.5f);
        const auto unlit = area.removeFromLeft(width).reduced(1.5f, 0.5f);
        g.setColour(skin().active);
        g.fillRoundedRectangle(lit, 3.0f);
        g.setColour(skin().control);
        g.fillRoundedRectangle(unlit, 3.0f);
        g.setColour(skin().outline);
        g.drawRoundedRectangle(unlit, 3.0f, 1.0f);
    }

    // The chosen one has a tick, for eyes that cannot tell its edge from the others.
    void paintName(juce::Graphics& g, juce::Rectangle<float> area, bool isChosen) const
    {
        constexpr float tickSize = 11.0f, besideTick = 6.0f;
        const auto font = isChosen ? look::font::body().boldened() : look::font::body();
        const auto nameWidth = juce::GlyphArrangement::getStringWidth(font, getName());
        g.setColour(skin().text);
        g.setFont(font);
        auto place = area.withSizeKeepingCentre(
            std::min(area.getWidth(), std::ceil(nameWidth) + 1 + (isChosen ? tickSize + besideTick : 0)),
            area.getHeight());
        if (isChosen) {
            const auto tick = getLookAndFeel().getTickShape(1.0f);
            const auto tickPlace = place.removeFromLeft(tickSize).withSizeKeepingCentre(tickSize, tickSize);
            g.fillPath(tick, tick.getTransformToScaleToFit(tickPlace, true));
            place.removeFromLeft(besideTick);
        }
        constexpr float narrowest = 0.75f;
        g.drawFittedText(getName(), place.toNearestInt(), juce::Justification::centredLeft, 1, narrowest);
    }

    std::unique_ptr<const look::Palette> palette; // Never null.
};

class SkinSettings::MakeCard final : public juce::Button {
public:
    MakeCard() : Button("Make your own...")
    {
        setTitle(getName());
        setTooltip("Makes a skin of your own, which begins as a copy of the one that the app has");
    }

    std::function<void()> onKeyboardFocus;

private:
    void focusGained(FocusChangeType cause) override
    {
        Button::focusGained(cause);
        onKeyboardFocus();
    }

    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        constexpr float sizeOfPlus = 16.0f, thicknessOfPlus = 1.5f;
        constexpr int nameHeight = 40;
        look::drawButtonBody(g, *this, getLocalBounds(), look::colour::control, look::colour::outline, isHovered,
                             isPressed);
        auto area = getLocalBounds();
        g.setColour(look::colour::text);
        g.setFont(look::font::body());
        g.drawText(getName(), area.removeFromBottom(nameHeight), juce::Justification::centred);
        const auto middle = area.toFloat().withSizeKeepingCentre(sizeOfPlus, sizeOfPlus);
        g.fillRect(middle.withSizeKeepingCentre(sizeOfPlus, thicknessOfPlus));
        g.fillRect(middle.withSizeKeepingCentre(thicknessOfPlus, sizeOfPlus));
    }
};

// Below the cards. When a file could not be opened, or the skin of the app has no file yet, it says so instead.
class SkinSettings::Note final : public juce::Component, public juce::SettableTooltipClient {
public:
    void show(const std::vector<OwnSkins::NotOpened>& notOpened, const juce::String& notSaved)
    {
        isWarning = !notOpened.empty() && notSaved.isEmpty();
        if (notSaved.isNotEmpty())
            text = "The changes in " + notSaved + " are not saved as a file yet.";
        else if (!isWarning)
            text = "Pictures of songs and the covers of MP3 files get these colours too.";
        else if (notOpened.size() == 1)
            text = notOpened.front().file + " was not opened. " + notOpened.front().reason;
        else
            text = juce::String{notOpened.size()} + " files in the folder Skins were not opened.";
        juce::StringArray lines;
        for (const auto& [file, reason] : notOpened)
            lines.add(file + ": " + reason);
        setTitle(text);
        setTooltip(lines.joinIntoString("\n"));
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds();
        g.setColour(isWarning ? look::colour::warning : look::colour::textQuiet);
        if (isWarning) {
            constexpr int sign = look::size::warningSign;
            look::drawWarningSign(g, area.removeFromLeft(sign).withSizeKeepingCentre(sign, sign).toFloat());
            area.removeFromLeft(look::size::gap);
        }
        g.setFont(look::font::label());
        g.drawText(text, area, juce::Justification::centredLeft);
    }

private:
    juce::String text;
    bool isWarning = false;
};

SkinSettings::SkinSettings(AppContext& appContext)
    : context(appContext), make(std::make_unique<MakeCard>()), note(std::make_unique<Note>())
{
    for (const auto& skin : look::readyMadeSkins())
        addCard(std::make_unique<Card>(skin, look::isInstrumentInNotes(context.settings), "",
                                       [this, &skin] { choose(skin); }));
#if !defined(__EMSCRIPTEN__)
    make->onClick = [this] { leaveSkin([this] { makeOwn(); }); };
    make->onKeyboardFocus = [this] { scrollTo(*make); };
    row.addAndMakeVisible(*make);
#endif
    rowInView.setViewedComponent(&row, false);
    rowInView.setWantsKeyboardFocus(false); // The cards have it, and the row follows them.
    rowInView.setScrollBarsShown(false, true);
    rowInView.setScrollBarThickness(scrollBarHeight);
    rowInView.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::nonHover);
    addAndMakeVisible(rowInView);
    instrumentInNotes.setTooltip("Mixes a quarter of the instrument's hue into the colour of each note, in every skin. "
                                 "The border of a note shows its instrument either way.");
    instrumentInNotes.setToggleState(look::isInstrumentInNotes(context.settings), juce::dontSendNotification);
    instrumentInNotes.setMouseClickGrabsKeyboardFocus(false);
    instrumentInNotes.onClick = [this] { switchInstrumentInNotes(); };
    addAndMakeVisible(instrumentInNotes);
#if defined(__EMSCRIPTEN__)
    showChosen();
#else
    change.onClick = [this] { openPage(); };
    addChildComponent(change);
    showFile.onClick = [this] { OtherPrograms::showInFolder(fileOfChosen); };
    addChildComponent(showFile);
    addAndMakeVisible(*note);

    context.ownSkins.changes.addChangeListener(this);
    showOwnSkins();
    context.ownSkins.lookAgain();
#endif
}

SkinSettings::~SkinSettings()
{
#if !defined(__EMSCRIPTEN__)
    context.ownSkins.changes.removeChangeListener(this);
#endif
}

void SkinSettings::addCard(std::unique_ptr<Card> newCard)
{
    auto* card = cards.add(std::move(newCard));
    card->onKeyboardFocus = [this, card] { scrollTo(*card); };
    card->onEveryClick = [this] { showChosen(); };
    row.addAndMakeVisible(card);
}

void SkinSettings::switchInstrumentInNotes()
{
    const auto isOn = instrumentInNotes.getToggleState();
    look::setInstrumentInNotes(isOn, context.settings, *getTopLevelComponent());
    for (auto* card : cards)
        card->setInstrumentInNotes(isOn);
}

#if defined(__EMSCRIPTEN__)
void SkinSettings::showOwnSkins() { showChosen(); }

void SkinSettings::showChosen()
{
    const auto chosen = look::chosenSkin(context.settings).name;
    for (auto* card : cards)
        card->setToggleState(card->getName() == chosen, juce::dontSendNotification);
}

template <typename Skin>
void SkinSettings::choose(const Skin& skin)
{
    look::choose(skin, context.settings, *getTopLevelComponent());
}
#else
std::vector<SkinSettings::Own> SkinSettings::ownSkinsNow() const
{
    const auto chosen = look::chosenOwnSkin(context.settings);
    const auto* keptChosen = chosen ? context.ownSkins.find(chosen->file) : nullptr;
    std::vector<Own> all;
    for (const auto& kept : context.ownSkins.all())
        all.push_back(
            {&kept == keptChosen ? *chosen : kept.withFile(), kept.skin.name,
             "\n" + fileOf(kept.file).getFullPathName() +
                 (kept.report.newer ? "\nIt was made with a newer version, and some of it is missing here." : "")});
    if (!chosen || keptChosen != nullptr)
        return all;
    // It has no file, or something else is in that now, or the app is still reading. The app has it all the same.
    const auto& name = chosen->skin.name;
    all.push_back({*chosen, context.ownSkins.isTaken(name) ? name + " (not saved)" : name, {}});
    return all;
}

void SkinSettings::showOwnSkins()
{
    auto now = ownSkinsNow();
    if (now != shownOwn) {
        const auto numberOfReadyMade = static_cast<int>(look::readyMadeSkins().size());
        juce::String nameWithFocus;
        for (int index = numberOfReadyMade; index < cards.size(); ++index)
            if (cards[index]->hasKeyboardFocus(false))
                nameWithFocus = cards[index]->getName();
        cards.removeLast(cards.size() - numberOfReadyMade);
        for (const auto& [own, name, remark] : now) {
            addCard(std::make_unique<Card>(look::NamedSkin{name, skinOf(own.skin)}, instrumentInNotes.getToggleState(),
                                           remark, [this, chosen = own] { choose(chosen); }));
            if (name == nameWithFocus)
                cards.getLast()->grabKeyboardFocus();
        }
        shownOwn = std::move(now);
    }
    showChosen();
}

void SkinSettings::showChosen()
{
    const auto own = look::chosenOwnSkin(context.settings);
    const auto card = std::ranges::find_if(shownOwn, [&](const Own& shown) { return isSame(own, shown.own); });
    const auto chosen = card != shownOwn.end() ? card->name : look::chosenSkin(context.settings).name;
    for (auto* each : cards)
        each->setToggleState(each->getName() == chosen, juce::dontSendNotification);
    change.setVisible(own.has_value());
    const auto* kept = own ? context.ownSkins.find(own->file) : nullptr;
    fileOfChosen = kept != nullptr ? fileOf(kept->file) : juce::File{};
    showFile.setVisible(kept != nullptr);
    showFile.setTooltip("Shows the file of this skin, which you can copy or give to others:\n" +
                        fileOfChosen.getFullPathName());
    note->show(context.ownSkins.notOpened(),
               own && context.ownSkins.wouldLose(own->skin) ? own->skin.name : juce::String{});
    resized();
}

template <typename Skin>
void SkinSettings::choose(const Skin& skin)
{
    if constexpr (std::is_same_v<Skin, look::OwnSkinWithFile>)
        if (isSame(look::chosenOwnSkin(context.settings), skin))
            return;
    leaveSkin([this, skin] {
        look::choose(skin, context.settings, *getTopLevelComponent());
        context.ownSkins.changes.sendChangeMessage(); // The old one can lose its card. Not now, during a click on one.
    });
}

void SkinSettings::leaveSkin(std::function<void()> then)
{
    // The section can have closed before the answer or the end of saving.
    beforeLeavingSkin(context, [then = std::move(then), section = SafePointer<SkinSettings>{this}] {
        if (section != nullptr)
            then();
    });
}

void SkinSettings::makeOwn()
{
    const auto chosen = look::chosenSkin(context.settings).name;
    const auto isTaken = [this](const juce::String& name) { return context.ownSkins.isTaken(name); };
    look::OwnSkinWithFile copy{.skin{.madeFrom = chosen}};
    if (const auto own = look::chosenOwnSkin(context.settings)) {
        copy.skin = own->skin;
        if (context.ownSkins.wouldLose(own->skin)) { // The answer was that the changes are not wanted.
            const auto* kept = context.ownSkins.find(own->file);
            copy.skin = kept != nullptr ? kept->skin : look::OwnSkin{.madeFrom = own->skin.madeFrom};
        }
    }
    copy.skin.name = isTaken(chosen) ? nextFreeName(chosen, isTaken) : chosen;
    look::choose(copy, context.settings, *getTopLevelComponent());
    openPage();
}

void SkinSettings::openPage()
{
    // Later, because it deletes this section and the button.
    juce::MessageManager::callAsync([section = SafePointer<SkinSettings>{this}, &app = context] {
        if (section != nullptr)
            app.panels.openPanel("Skin", std::make_unique<SkinPage>(app));
    });
}

#endif

void SkinSettings::placeCards()
{
    row.setSize(cards.size() * (cardWidth + gapBetweenCards) + (make->isVisible() ? cardWidth : -gapBetweenCards),
                cardHeight);
    auto area = row.getLocalBounds();
    for (auto* card : cards) {
        card->setBounds(area.removeFromLeft(cardWidth));
        area.removeFromLeft(gapBetweenCards);
    }
    make->setBounds(area);
    for (const auto* card : cards)
        if (card->getToggleState())
            scrollTo(*card);
}

void SkinSettings::scrollTo(const juce::Component& card)
{
    const auto place = card.getBounds();
    const auto view = rowInView.getViewArea();
    const auto furthest = place.getX(), least = place.getRight() - view.getWidth();
    rowInView.setViewPosition(juce::jlimit(least, std::max(least, furthest), view.getX()), 0);
}

void SkinSettings::resized()
{
    auto area = getLocalBounds().reduced(spaceAround, 0).withTrimmedTop(spaceAboveCards);
    rowInView.setBounds(area.removeFromTop(cardHeight + spaceAboveScrollBar + scrollBarHeight));
    area = area.withTrimmedTop(spaceAboveNote).removeFromTop(look::size::touchTarget);
    instrumentInNotes.setBounds(area.removeFromLeft(switchWidth));
    area.removeFromLeft(gapBetweenCards);
    if (change.isVisible()) {
        change.setBounds(area.removeFromLeft(changeWidth));
        area.removeFromLeft(gapBetweenCards);
    }
    if (showFile.isVisible()) {
        showFile.setBounds(area.removeFromRight(showFileWidth));
        area.removeFromRight(gapBetweenCards);
    }
    note->setBounds(area);
    placeCards();
}

} // namespace iconsequence
