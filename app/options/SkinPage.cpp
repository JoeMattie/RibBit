#include "SkinPage.h"
#include "../files/OwnSkins.h"
#include "../look/Oklab.h"
#include "../look/Skins.h"
#include "AskingButton.h"
#include "SettingsPage.h"
#include "SkinColourPicker.h"
#include "SkinNameEntry.h"
#include "SkinTile.h"

namespace iconsequence {

namespace {
using look::OwnSkin;

constexpr int headingHeight = 18, fieldWidth = 152, tileWidth = 148, fieldHeight = 46, gapBesideField = 6,
              gapBelowField = 4;
constexpr int heightOfGroup = 2 * fieldHeight + gapBelowField;
constexpr int leftOfColours = 8, leftOfNotes = 482, leftOfInstruments = 798, leftOfAllNotes = 940;
constexpr int strengthWidth = 128, allNotesWidth = 302;

// There is room for three rows. The last one is for two colours and the hint.
juce::Rectangle<int> placeInGroup(int left, int width, int column, int row)
{
    return {left + column * (width + gapBesideField), headingHeight + row * (fieldHeight + gapBelowField), width,
            fieldHeight};
}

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
    PickedField{"Record, Clear", "Record, Clear and what they mark", &OwnSkin::record},
    PickedField{"Automation", "Automation notes, and the edges of the controls that a note changes",
                &OwnSkin::automation},
    PickedField{"Automation page", "What is behind the automation notes of a pattern", &OwnSkin::automationPage}};

const look::NamedSkin& firstOf(const OwnSkin& skin)
{
    const auto* first = look::readyMadeSkin(skin.madeFrom);
    return first != nullptr ? *first : look::readyMadeSkins().front();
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
        save.setPartForFocus(back);
        remove.setPartForFocus(back);
        naming.onClose = [this] { showNaming(false); };
        addAndMakeVisible(back);
        for (auto* part : partsBesideBack())
            addAndMakeVisible(part);
        addChildComponent(naming);
    }

    void showNaming(bool isNaming)
    {
        naming.setVisible(isNaming);
        for (auto* part : partsBesideBack())
            part->setVisible(!isNaming);
    }

    void resized() override
    {
        constexpr int backWidth = 90, nameWidth = 250, askingWidth = 146, renameWidth = 84, backToFirstWidth = 156;
        auto area = getLocalBounds();
        const auto place = [&area](juce::Component& part, int width) {
            part.setBounds(area.removeFromLeft(width));
            area.removeFromLeft(look::size::gap);
        };
        place(back, backWidth);
        naming.setBounds(area);
        place(name, nameWidth);
        place(save, askingWidth);
        place(rename, renameWidth);
        place(remove, askingWidth);
        place(backToFirst, backToFirstWidth);
    }

    juce::TextButton back{juce::String::charToString(0x2039) + "  Skins", "Shows all skins"};
    juce::Label name;
    AskingButton save{"Save", "Keeps this skin as a file in the folder Skins, which you can give to others",
                      "Really replace?", "Press again to replace the state that you saved before"};
    juce::TextButton rename{"Rename", "Gives your skin and its file another name"};
    AskingButton remove{"Delete", "Deletes this skin and its file", "Really delete?",
                        "Press again to delete this skin and its file"};
    juce::TextButton backToFirst;
    SkinNameEntry naming;

private:
    std::array<juce::Component*, 5> partsBesideBack() { return {&name, &save, &rename, &remove, &backToFirst}; }
};

// Opens the picker for a colour.
class SkinPage::ColourField final : public juce::Button {
public:
    explicit ColourField(const PickedField& pickedField) : Button(pickedField.name), field(pickedField)
    {
        setTitle(juce::String{"Colour: "} + field.name); // Automation is also the name of a button beside the grid.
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
        constexpr float spaceAround = 7.0f, besidePatch = 9.0f, spaceOnTheRight = 3.0f, neverSquashed = 1.0f;
        constexpr int mostLines = 2;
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
        area = area.withTrimmedLeft(besidePatch).withRight(static_cast<float>(getWidth()) - spaceOnTheRight);
        g.drawFittedText(getName(), area.toNearestInt(), juce::Justification::centredLeft, mostLines, neverSquashed);
    }

    juce::Colour colour;
};

// Every note that there is, in three rows, as the grid draws them now with the instrument that new notes get.
class SkinPage::AllNotes final : public juce::Component {
public:
    AllNotes() { setInterceptsMouseClicks(false, false); }

    void show(juce::Colour ofInstrument)
    {
        if (std::exchange(instrument, ofInstrument) != ofInstrument)
            repaint();
    }

    void paint(juce::Graphics& g) override
    {
        constexpr int rows = 3, notesInRow = 29;
        const auto width = static_cast<float>(getWidth()) / notesInRow, height = static_cast<float>(getHeight()) / rows;
        for (int note = 0; note <= Pitch::highest - Pitch::lowest; ++note) {
            const juce::Rectangle<float> place{static_cast<float>(note % notesInRow) * width,
                                               static_cast<float>(note / notesInRow) * height, width, height};
            g.setColour(look::noteFill(Pitch{Pitch::lowest + note}, instrument));
            g.fillRoundedRectangle(place.withTrimmedRight(1.0f).withTrimmedBottom(3.0f), 2.0f);
        }
    }

private:
    juce::Colour instrument;
};

SkinPage::SkinPage(AppContext& appContext)
    : context(appContext),
      skin{.name = "Own skin", .madeFrom = look::readyMadeSkins().front().name},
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

    title->back.onClick = [this] { openAllSkins(); };
    title->save.mustAsk = [this] { return context.ownSkins.wouldReplace(withFile()); };
    title->save.onAgreed = [this] { save(); };
    title->remove.onAgreed = [this] { remove(); };
    title->backToFirst.onClick = [this] { goBackToFirst(); };
    title->rename.onClick = [this] {
        title->showNaming(true);
        title->naming.open(skin.name);
    };
    title->naming.isTaken = [this](const juce::String& name) { return context.ownSkins.isTaken(name); };
    title->naming.onRename = [this](const juce::String& newName) { rename(newName); };
    context.ownSkins.changes.addChangeListener(this);
    context.songChanges.addChangeListener(this);
    context.workspace.addListener(this);
    takeChosen();
}

SkinPage::~SkinPage()
{
    context.workspace.removeListener(this);
    context.songChanges.removeChangeListener(this);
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

void SkinPage::change(OwnSkin wanted)
{
    wanted.name = skin.name; // A new name or a save can have ended since somebody began with this change.
    if (wanted != skin) {
        skin = wanted;
        beforeGoingBack.reset();
        title->save.stopAsking();
        look::choose(withFile(), context.settings, *getTopLevelComponent());
    }
    refresh();
}

// Somebody can have dropped the file of another skin on the window. What was begun with the old one must not go on with
// that file.
void SkinPage::takeChosen()
{
    const auto chosen = look::chosenOwnSkin(context.settings);
    if (chosen && chosen != withFile()) {
        skin = beforeDrag = chosen->skin;
        file = chosen->file;
        beforeGoingBack.reset();
        title->save.stopAsking();
        title->remove.stopAsking();
        title->showNaming(false);
        if (context.panels.isDrawerOpen())
            context.panels.closeDrawer();
    }
    refresh();
}

void SkinPage::changeListenerCallback(juce::ChangeBroadcaster* changed)
{
    if (changed == &context.songChanges)
        showNotes();
    else
        takeChosen();
}

// Somebody can choose another instrument in the grid while the page is open, and Undo can change its colour.
void SkinPage::showNotes()
{
    const auto instrument = context.workspace.instrument();
    allNotes->show(look::instrumentColour(context.editor.song(), instrument));
    const auto heading = look::isInstrumentInNotes(context.settings)
                             ? "NOTES OF INSTRUMENT " + juce::String{instrument.value()} + ", LOW TO HIGH"
                             : juce::String{"ALL NOTES, FROM LOW TO HIGH"};
    if (std::exchange(headingOfNotes, heading) != heading)
        repaint();
}

void SkinPage::refresh()
{
    showNotes();
    const auto shown = look::filledIn(skin);
    for (auto* field : colourFields)
        field->show(shown);
    for (const auto& [values, colours, tile] : tiles) {
        std::vector<int> numbers;
        for (const auto value : values)
            numbers.push_back(*(shown.*value));
        tile->show(numbers, colours);
    }

    const auto isSaved = context.ownSkins.isSaved(withFile());
    const auto* remark = isSaved ? "" : context.ownSkins.find(file) != nullptr ? " (changed)" : " (not saved)";
    title->name.setText(skin.name + remark, juce::dontSendNotification);
    title->save.setEnabled(!isSaved);
    title->backToFirst.setButtonText(beforeGoingBack ? "Take that back" : "Back to " + firstOf(skin).name);
    title->backToFirst.setTooltip(beforeGoingBack
                                      ? "Brings back your changes"
                                      : "Takes back everything that is different from " + firstOf(skin).name);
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
    if (!context.ownSkins.isWorking()) // Such as with the save that a double click has begun.
        context.ownSkins.save(withFile(), [page = SafePointer<SkinPage>{this}](const look::OwnSkinWithFile& saved) {
            if (page != nullptr)
                page->takeNameAndFile(saved);
        });
}

void SkinPage::rename(const juce::String& newName)
{
    context.ownSkins.rename(withFile(), newName,
                            [page = SafePointer<SkinPage>{this}](const look::OwnSkinWithFile& renamed) {
                                if (page != nullptr)
                                    page->takeNameAndFile(renamed);
                            });
}

// They are in the settings already. The colours can have changed since the file was written.
void SkinPage::takeNameAndFile(const look::OwnSkinWithFile& now)
{
    skin.name = now.skin.name;
    file = now.file;
    title->save.stopAsking();
    refresh();
}

void SkinPage::remove()
{
    context.ownSkins.remove(withFile(), [page = SafePointer<SkinPage>{this}] {
        if (page == nullptr)
            return;
        look::choose(firstOf(page->skin), page->context.settings, *page->getTopLevelComponent());
        page->openAllSkins();
    });
}

void SkinPage::openAllSkins()
{
    // Later, because it deletes this page and the button.
    juce::MessageManager::callAsync([page = SafePointer<SkinPage>{this}, &app = context] {
        if (page != nullptr)
            app.panels.openPanel("Settings", std::make_unique<SettingsPage>(app, "Skins"));
    });
}

void SkinPage::paint(juce::Graphics& g)
{
    const auto heading = [&](const juce::String& text, int left, int width) {
        g.drawText(text, left, 0, width, headingHeight - gapBelowField, juce::Justification::centredLeft);
    };
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    heading("APP", leftOfColours, fieldWidth);
    heading("NOTES", leftOfNotes, fieldWidth);
    heading("INSTRUMENTS", leftOfInstruments, fieldWidth);
    heading(headingOfNotes, leftOfAllNotes, allNotesWidth);
    g.drawText("Click a colour to pick another one. Reset to default in the picker, or a double click on a slider, "
               "takes back what you changed there.",
               placeInGroup(leftOfColours, fieldWidth, 2, 2).withRight(getWidth()), juce::Justification::centredLeft);
}

void SkinPage::resized()
{
    for (int index = 0; index < colourFields.size(); ++index)
        colourFields[index]->setBounds(placeInGroup(leftOfColours, fieldWidth, index % 3, index / 3));
    tiles[0].tile->setBounds(placeInGroup(leftOfNotes, tileWidth, 0, 0));
    tiles[1].tile->setBounds(placeInGroup(leftOfNotes, tileWidth, 1, 0));
    tiles[2].tile->setBounds(placeInGroup(leftOfNotes, tileWidth, 0, 1));
    tiles[3].tile->setBounds(placeInGroup(leftOfInstruments, strengthWidth, 0, 0));
    allNotes->setBounds(leftOfAllNotes, headingHeight, allNotesWidth, heightOfGroup);
}

} // namespace iconsequence
