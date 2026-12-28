#include "SkinPage.h"
#include "../controls/DeliberatePress.h"
#include "../files/OwnSkins.h"
#include "../look/Oklab.h"
#include "../look/Skins.h"
#include "SettingsPage.h"
#include "SkinColourPicker.h"
#include "SkinTile.h"

namespace iconsequence {

namespace {
using look::OwnSkin;

constexpr int secondsToAgree = 4;
constexpr int headingHeight = 18, fieldWidth = 152, tileWidth = 148, fieldHeight = 46, gapBesideField = 6,
              gapBelowField = 4;
constexpr int heightOfGroup = 2 * fieldHeight + gapBelowField;
constexpr int leftOfColours = 8, leftOfNotes = 482, leftOfInstruments = 798, leftOfAllNotes = 940;
constexpr int strengthWidth = 128, allNotesWidth = 302, hintHeight = 20, spaceAboveHint = 12;

struct PickedField {
    const char *name, *explanation;
    SkinColourPicker::Picked value;
};
constexpr std::array pickedFields{
    PickedField{"Background", "What is behind everything", &OwnSkin::background},
    PickedField{"Panels", "The areas on the background", &OwnSkin::panels},
    PickedField{"Buttons", "Buttons and fields. Their edges and the quiet words go along", &OwnSkin::buttons},
    PickedField{"Words", "Words. The edges of buttons and the quiet words go along", &OwnSkin::words},
    PickedField{"On and chosen", "Whatever is on, chosen or filled", &OwnSkin::on},
    PickedField{"Record, Clear", "Record, Clear and what they mark", &OwnSkin::record}};

juce::String nameOfFirst(const OwnSkin& skin)
{
    return look::readyMadeSkin(skin.madeFrom) != nullptr ? skin.madeFrom : look::readyMadeSkins().front().name;
}

OwnSkin withoutChanges(const OwnSkin& skin)
{
    return {.name = skin.name, .madeFrom = skin.madeFrom};
}

std::vector<juce::Colour> allHues()
{
    constexpr int steps = 24;
    constexpr double lightness = 0.7, saturation = 0.15;
    std::vector<juce::Colour> colours;
    for (int step = 0; step <= steps; ++step) {
        const auto angle = juce::MathConstants<double>::twoPi * step / steps;
        colours.push_back(look::onScreen(
            look::lightOf(look::Oklab{lightness, saturation * std::cos(angle), saturation * std::sin(angle)})));
    }
    return colours;
}

// The ends of the brightness can meet, but not pass each other.
int withinReach(const OwnSkin& skin, std::optional<int> OwnSkin::* value, int wanted)
{
    if (value == &OwnSkin::darkest)
        return std::min(wanted, *look::filledIn(skin).brightest);
    if (value == &OwnSkin::brightest)
        return std::max(wanted, *look::filledIn(skin).darkest);
    return wanted;
}
} // namespace

class SkinPage::TitleRow final : public juce::Component {
public:
    TitleRow()
    {
        setTitle("Skin");
        back.setTitle("Back to the skins");
        name.setFont(look::font::body());
        name.setMinimumHorizontalScale(1.0f);
        look::setColour(name, juce::Label::backgroundColourId, &look::Skin::page);
        look::setColour(name, juce::Label::outlineColourId, &look::Skin::outline);
        look::setColour(name, juce::Label::textColourId, &look::Skin::text);
        for (auto* part : std::initializer_list<juce::Component*>{&back, &name, &save, &backToFirst})
            addAndMakeVisible(part);
    }

    void resized() override
    {
        constexpr int backWidth = 90, nameWidth = 262, saveWidth = 152, backToFirstWidth = 160;
        auto area = getLocalBounds();
        const auto place = [&area](juce::Component& part, int width) {
            part.setBounds(area.removeFromLeft(width));
            area.removeFromLeft(look::size::gap);
        };
        place(back, backWidth);
        place(name, nameWidth);
        place(save, saveWidth);
        place(backToFirst, backToFirstWidth);
    }

    juce::TextButton back{juce::String::charToString(0x2039) + "  Skins", "Shows all skins"};
    juce::Label name;
    juce::TextButton save, backToFirst;
    DeliberatePress saving{save};
};

// Opens the picker for a colour.
class SkinPage::ColourField final : public juce::Button {
public:
    explicit ColourField(const PickedField& pickedField) : Button(pickedField.name), field(pickedField)
    {
        setTitle(field.name);
        setTooltip(field.explanation);
    }

    void show(const OwnSkin& filledIn)
    {
        colour = *(filledIn.*field.value);
        repaint();
    }

    const PickedField& field;

private:
    void paintButton(juce::Graphics& g, bool isHovered, bool isPressed) override
    {
        constexpr float spaceAround = 7.0f, besidePatch = 9.0f, spaceOnTheRight = 3.0f;
        look::drawButtonBody(g, *this, getLocalBounds(), look::colour::control,
                             getToggleState() ? look::colour::active : look::colour::outline, isHovered, isPressed);
        auto area = getLocalBounds().toFloat().reduced(spaceAround);
        const auto patch = area.removeFromLeft(area.getHeight());
        g.setColour(colour);
        g.fillRoundedRectangle(patch, look::size::corner);
        g.setColour(look::colour::outline);
        g.drawRoundedRectangle(patch, look::size::corner, 1.0f);
        g.setColour(look::colour::text);
        g.setFont(look::font::body());
        g.drawText(getName(),
                   area.withTrimmedLeft(besidePatch).withRight(static_cast<float>(getWidth()) - spaceOnTheRight),
                   juce::Justification::centredLeft);
    }

    juce::Colour colour;
};

// Every note that there is, in three rows, as the grid draws them now.
class SkinPage::AllNotes final : public juce::Component {
public:
    AllNotes() { setInterceptsMouseClicks(false, false); }

    void paint(juce::Graphics& g) override
    {
        constexpr int rows = 3, notesInRow = 29;
        const auto width = static_cast<float>(getWidth()) / notesInRow, height = static_cast<float>(getHeight()) / rows;
        for (int note = 0; note <= Pitch::highest - Pitch::lowest; ++note) {
            const juce::Rectangle<float> place{static_cast<float>(note % notesInRow) * width,
                                               static_cast<float>(note / notesInRow) * height, width, height};
            g.setColour(look::noteFill(Pitch{Pitch::lowest + note}));
            g.fillRoundedRectangle(place.withTrimmedRight(1.0f).withTrimmedBottom(3.0f), 2.0f);
        }
    }
};

SkinPage::SkinPage(AppContext& appContext)
    : context(appContext),
      skin(look::chosenOwnSkin(appContext.settings)
               .value_or(OwnSkin{.name = "Own skin", .madeFrom = look::readyMadeSkins().front().name})),
      title(std::make_unique<TitleRow>()),
      allNotes(std::make_unique<AllNotes>())
{
    for (const auto& picked : pickedFields) {
        auto* field = colourFields.add(new ColourField(picked));
        field->onClick = [this, field] { openPicker(*field); };
        addAndMakeVisible(field);
    }
    const auto degrees = juce::String::charToString(0xb0);
    addTile({&OwnSkin::firstHue, &OwnSkin::lastHue}, allHues(),
            std::make_unique<SkinTile>("Hues", "From the hue of each C to that of the B two octaves higher",
                                       juce::StringArray{"First hue", "Last hue"}, 359, degrees));
    addTile({&OwnSkin::darkest, &OwnSkin::brightest}, {juce::Colours::black, juce::Colours::white},
            std::make_unique<SkinTile>(
                "Brightness", "Of the lowest and of the highest notes",
                juce::StringArray{"Brightness of the lowest notes", "Brightness of the highest notes"}, 100, ""));
    addTile({&OwnSkin::saturation}, {},
            std::make_unique<SkinTile>("Saturation", "From grey notes to the full colours",
                                       juce::StringArray{"Saturation of the notes"}, 100, "%"));
    addTile({&OwnSkin::strength}, {},
            std::make_unique<SkinTile>("Strength", "How saturated the colours are that instruments have at first",
                                       juce::StringArray{"Strength of the instrument colours"}, 100, "%"));
    addAndMakeVisible(*allNotes);

    title->back.onClick = [this] {
        // Later, because it deletes this page and the button.
        juce::MessageManager::callAsync([page = SafePointer<SkinPage>{this}, &app = context] {
            if (page != nullptr)
                app.panels.openPanel("Settings", std::make_unique<SettingsPage>(app, "Skins"));
        });
    };
    title->save.onClick = [this] { save(); };
    title->backToFirst.onClick = [this] { goBackToFirst(); };
    context.ownSkins.changes.addChangeListener(this);
    askBeforeReplacing(false);
    refresh();
}

SkinPage::~SkinPage()
{
    context.ownSkins.changes.removeChangeListener(this);
}

juce::Component& SkinPage::titleRow()
{
    return *title;
}

void SkinPage::addTile(const Numbers& values, const std::vector<juce::Colour>& colours, std::unique_ptr<SkinTile> tile)
{
    tile->onGrab = [this] { beforeDrag = skin; };
    tile->onTakeBack = [this] { change(beforeDrag); };
    tile->onMove = [this, values](size_t end, int wanted) {
        auto changed = skin;
        changed.*values[end] = withinReach(skin, values[end], wanted);
        change(changed);
    };
    tile->onReset = [this, values] {
        auto changed = skin;
        for (const auto value : values)
            changed.*value = std::nullopt;
        change(changed);
    };
    addAndMakeVisible(*tile);
    tiles.push_back({values, colours, std::move(tile)});
}

void SkinPage::change(const OwnSkin& wanted)
{
    if (wanted != skin) {
        skin = wanted;
        beforeGoingBack.reset();
        askBeforeReplacing(false);
        look::choose(skin, context.settings, *getTopLevelComponent());
    }
    refresh();
}

void SkinPage::refresh()
{
    const auto shown = look::filledIn(skin);
    for (auto* field : colourFields)
        field->show(shown);
    for (const auto& [values, colours, tile] : tiles) {
        std::vector<int> numbers;
        for (const auto value : values)
            numbers.push_back(*(shown.*value));
        tile->show(numbers, colours);
    }

    const auto isSaved = context.ownSkins.isSaved(skin);
    const auto* remark = isSaved ? "" : context.ownSkins.find(skin.name) != nullptr ? " (changed)" : " (not saved)";
    title->name.setText(skin.name + remark, juce::dontSendNotification);
    title->save.setEnabled(!isSaved);
    title->backToFirst.setButtonText(beforeGoingBack ? "Take that back" : "Back to " + nameOfFirst(skin));
    title->backToFirst.setTooltip(beforeGoingBack
                                      ? "Brings back your changes"
                                      : "Takes back everything that is different from " + nameOfFirst(skin));
    title->backToFirst.setEnabled(beforeGoingBack || skin != withoutChanges(skin));
}

void SkinPage::openPicker(ColourField& field)
{
    if (context.panels.isDrawerOpen()) // The open one leaves only its own button in reach.
        return context.panels.closeDrawer();
    context.panels.openDrawer(field,
                              std::make_unique<SkinColourPicker>(field.field.name, field.field.value, skin,
                                                                 [this](const OwnSkin& changed) { change(changed); }));
}

void SkinPage::goBackToFirst()
{
    if (beforeGoingBack)
        return change(OwnSkin{*beforeGoingBack});
    const auto before = skin;
    change(withoutChanges(skin));
    beforeGoingBack = before;
    refresh();
}

void SkinPage::save()
{
    const auto wasMeant = title->saving.wasMeant();
    if (context.ownSkins.isWorking()) // Such as with the save that a double click has begun.
        return;
    if (context.ownSkins.wouldReplace(skin.name)) {
        if (!isAskingToReplace)
            return askBeforeReplacing(true);
        if (!wasMeant)
            return;
    }
    askBeforeReplacing(false);
    context.ownSkins.save(skin, [page = SafePointer<SkinPage>{this}](const OwnSkin& saved) {
        if (page == nullptr)
            return;
        auto withItsName = page->skin; // It can have changed since.
        withItsName.name = saved.name;
        page->change(withItsName);
    });
}

void SkinPage::askBeforeReplacing(bool isAsking)
{
    auto& save = title->save;
    if (std::exchange(isAskingToReplace, isAsking) != isAsking)
        title->saving.warningAppears();
    save.setButtonText(isAsking ? "Really replace?" : "Save");
    save.setTitle(isAsking ? "Replace the saved state of " + questions::quoted(skin.name) + "?" : juce::String{});
    save.setTooltip(isAsking ? "Press again to replace the state that you saved before"
                             : "Keeps this skin as a file in the folder Skins, which you can give to others");
    look::setWarning(save, isAsking);
    save.setMouseClickGrabsKeyboardFocus(!isAsking);
    if (isAsking) {
        title->saving.moveOldFocusTo(title->back); // So that Return does not answer when it is pressed once more.
        startTimer(1000 * secondsToAgree);
    } else {
        stopTimer();
    }
}

void SkinPage::paint(juce::Graphics& g)
{
    const auto heading = [&](const char* text, int left, int width) {
        g.drawText(text, left, 0, width, headingHeight - gapBelowField, juce::Justification::centredLeft);
    };
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    heading("APP", leftOfColours, fieldWidth);
    heading("NOTES", leftOfNotes, fieldWidth);
    heading("INSTRUMENTS", leftOfInstruments, fieldWidth);
    heading("ALL NOTES, FROM LOW TO HIGH", leftOfAllNotes, allNotesWidth);
    g.drawText(
        "Click a colour to pick another one. Reset to default in the picker, or a double click on a slider, brings "
        "back what " +
            nameOfFirst(skin) + " has.",
        getLocalBounds()
            .withTrimmedTop(headingHeight + heightOfGroup + spaceAboveHint)
            .withLeft(leftOfColours)
            .removeFromTop(hintHeight),
        juce::Justification::centredLeft);
}

void SkinPage::resized()
{
    const auto place = [](int left, int width, int column, int row) {
        return juce::Rectangle<int>{left + column * (width + gapBesideField),
                                    headingHeight + row * (fieldHeight + gapBelowField), width, fieldHeight};
    };
    for (int index = 0; index < colourFields.size(); ++index)
        colourFields[index]->setBounds(place(leftOfColours, fieldWidth, index % 3, index / 3));
    tiles[0].tile->setBounds(place(leftOfNotes, tileWidth, 0, 0));
    tiles[1].tile->setBounds(place(leftOfNotes, tileWidth, 1, 0));
    tiles[2].tile->setBounds(place(leftOfNotes, tileWidth, 0, 1));
    tiles[3].tile->setBounds(place(leftOfInstruments, strengthWidth, 0, 0));
    allNotes->setBounds(leftOfAllNotes, headingHeight, allNotesWidth, heightOfGroup);
}

} // namespace iconsequence
