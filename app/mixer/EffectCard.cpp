#include "EffectCard.h"
#include "LargeView.h"
#include "pedals/OceanReverb.h"
#include "pedals/StereoPumper.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr int insideEdge = 6;
constexpr int headerHeight = 24;
constexpr int spaceUnderHeader = 5;
constexpr int onWidth = 30;
constexpr int removeWidth = 22;
constexpr int besideName = 6;
constexpr int placeNameWidth = 34;
constexpr int editHeight = 36;
} // namespace

EffectCard::PlusButton::PlusButton(const juce::String& placeName) : Button(placeName)
{
    setTitle("Add an effect to " + placeName);
    setTooltip("Adds an effect to " + placeName + ". Turn up " + placeName + " on a track to hear it.");
}

void EffectCard::PlusButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    look::drawButtonBody(g, *this, getLocalBounds(), look::colour::panel, look::colour::divider, isHovered, isPressed);
    g.setColour(look::colour::textQuiet);
    const auto words = getLocalBounds().withSizeKeepingCentre(getWidth(), 48);
    g.setFont(look::font::readout());
    g.drawText("+", words.withHeight(24), juce::Justification::centred, false);
    g.setFont(look::font::label());
    g.drawText(getName(), words.withTrimmedTop(24), juce::Justification::centred, false);
}

void EffectCard::RemoveButton::standOn(std::shared_ptr<const PedalDesign> pedalToUse)
{
    pedal = std::move(pedalToUse);
    repaint();
}

void EffectCard::RemoveButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (pedal == nullptr)
        return TextButton::paintButton(g, isHovered, isPressed);
    if (isHovered)
        drawTouched(g, pedal->lettersOfCross(), getLocalBounds(), isPressed);
    g.setFont(look::font::heading());
    drawOnPedal(g, pedal->lettersOfCross(), getButtonText(), getLocalBounds(), juce::Justification::centred);
    if (hasKeyboardFocus(false))
        drawFocusOnPedal(g, getLocalBounds());
}

EffectCard::EffectCard(int number) : plus("FX " + juce::String(number))
{
    constexpr double secondsApart = 3.7;
    sound.swum = secondsApart * number; // Two seas side by side do not look the same.
    setName("FX " + juce::String(number));
    setTitle(getName());
    setFocusContainerType(FocusContainerType::focusContainer);

    addChildComponent(takeOut); // Where a control of a pedal reaches over it, that has the press.
    for (const auto& kind : effectKinds()) {
        auto* each = controls.add(new EffectControls(kind, getName() + " " + kind.name));
        addChildComponent(each);
    }
    on.setTitle(getName() + " " + onButton().name);
    addChildComponent(on);
    takeOut.setTitle("Remove " + getName());
    takeOut.setTooltip("Takes the effect out. What the tracks send here stays as it is.");
    takeOut.onClick = [this] { onReplace(NoEffect{}); };
    edit.onClick = glass.onClick = [this] { onEdit(); };
    edit.rightClick.action = [this] { return edit.isInNote() && onRightClickEdit(); };
    glass.setMouseClickGrabsKeyboardFocus(false);
    glass.setViewportIgnoreDragFlag(true);
    glass.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    nameEdit();
    for (auto* button : std::initializer_list<juce::TextButton*>{&edit, &takeOut}) {
        look::setSmallWords(*button);
        button->setMouseClickGrabsKeyboardFocus(false);
    }
    for (auto* button : std::initializer_list<juce::Component*>{&on, &edit, &takeOut})
        button->setViewportIgnoreDragFlag(true); // Only the empty parts of the card slide the shelf.
    plus.onClick = [this] { openListOfKinds(); };
    addAndMakeVisible(plus);
}

std::vector<BoxOfSetting> EffectCard::boxes() const
{
    std::vector<BoxOfSetting> all;
    for (const auto* each : controls)
        for (const auto& box : each->boxes())
            all.push_back(box);
    return all;
}

std::vector<ButtonOfSetting> EffectCard::rackButtons()
{
    std::vector<ButtonOfSetting> all{{on, onButton()}};
    for (const auto* each : controls)
        for (const auto& button : each->rackButtons())
            all.push_back(button);
    return all;
}

void EffectCard::openListOfKinds()
{
    juce::PopupMenu menu;
    int item = 0;
    for (const auto& kind : effectKinds())
        menu.addItem(++item, kind.name);
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(plus).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(options, [card = SafePointer<EffectCard>{this}](int chosen) {
        if (card == nullptr || chosen == 0)
            return;
        card->beforePress();
        if (card->isEmpty()) // Undo may have brought an effect back while the list was open.
            card->onReplace(effectKinds()[static_cast<size_t>(chosen - 1)].usual);
    });
}

void EffectCard::show(const Effect& effect)
{
    const auto before = std::exchange(shown, effect);
    if (isEmpty())
        plus.setVisible(true);
    on.setVisible(!isEmpty());
    on.setToggleState(isLit(onButton(), effect), juce::dontSendNotification);
    takeOut.setVisible(!isEmpty());
    for (auto* each : controls)
        each->show(effect);
    const bool showsNoSettings = hasOcean() || hasStereo();
    const bool isSamePicture = showsNoSettings && isSwitchedOn(before) == isSwitchedOn(effect);
    if (before.index() != effect.index())
        changeKind();
    else if (pedal != nullptr && before != effect && !isSamePicture)
        repaint(pedal->screen);
    // Last, when the controls of a new effect are there. JUCE gives the keyboard from the plus to the first of them, or
    // else to one in another place, and the shelf would slide there.
    plus.setVisible(isEmpty());
}

void EffectCard::changeKind()
{
    pedal = nullptr;
    for (const auto* each : controls)
        if (each->isVisible())
            pedal = each->design();
    on.standOn(pedal);
    takeOut.standOn(pedal);
    const bool hasHatch = pedal != nullptr && pedal->hatch;
    edit.standOn(hasHatch ? pedal : nullptr);
    glass.standOn(pedal);
    const auto showOrTakeAway = [this](juce::Component& button, bool isHere) {
        if (isHere)
            addAndMakeVisible(button);
        else
            removeChildComponent(&button); // Not only hidden, because the page has another button that says Edit.
    };
    showOrTakeAway(edit, hasLargeView() && (hasHatch || pedal == nullptr));
    showOrTakeAway(glass, hasLargeView() && pedal != nullptr);
    glass.setWantsKeyboardFocus(!hasHatch); // Or the keyboard and a screen reader would find the same thing twice.
    glass.setAccessible(!hasHatch);
    nameEdit();
    setTooltip(pedal != nullptr ? kindOf(shown)->note : ""); // A box shows this itself.
    resized();
    repaint();
}

void EffectCard::showSquashed(float decibels)
{
    const auto seen = std::round(decibels * 10) / 10; // Less than that is less than a pixel, also on a sharp screen.
    const int level = stereoLevel(decibels);
    const bool hasOtherRadar = std::exchange(sound.squashed, seen) != seen;
    const bool hasOtherLevel = std::exchange(sound.stereoLevel, level) != level;
    if ((hasStereo() ? hasOtherLevel : hasOtherRadar) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::danceTo(std::optional<int> halfSteps)
{
    const bool isNew = std::exchange(sound.halfSteps, halfSteps) != halfSteps;
    if (isNew && hasStereo() && isSwitchedOn(shown) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showNeedle(float decibels)
{
    if (!juce::exactlyEqual(std::exchange(sound.needle, decibels), decibels) && hasOcean() && pedal != nullptr)
        repaint(oceanGauge);
}

void EffectCard::swimOn(double seconds)
{
    if (!hasOcean() || !isSwitchedOn(shown) || pedal == nullptr)
        return;
    sound.swum += seconds;
    repaint(pedal->screen);
}

void EffectCard::setSampleRate(double rate)
{
    if (!juce::exactlyEqual(std::exchange(sound.sampleRate, rate), rate) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showLargeViewOpen(bool isOpen, const juce::String& hint)
{
    for (auto* each : controls)
        each->showHint(hint);
    isLargeViewOpen = isOpen;
    nameEdit();
}

void EffectCard::standAsBox(bool isBox)
{
    for (auto* each : controls)
        each->standAsBox(isBox);
    changeKind();
}

void EffectCard::showEditInNote(bool isInNote)
{
    if (std::exchange(isEditInNote, isInNote) != isInNote)
        nameEdit();
}

void EffectCard::nameEdit()
{
    const bool isOnPedal = pedal != nullptr;
    const bool leadsBack = isLargeViewOpen && !isOnPedal; // On a pedal it keeps its name and shows that it is on.
    edit.setButtonText(leadsBack ? wordsOfWayBack() : "Edit");
    edit.showInNote(isEditInNote && !leadsBack); // The sliders beside the way back have the edge themselves.
    edit.setTitle(leadsBack ? "Back to all effects"
                            : "Edit " + getName() + (edit.isInNote() ? ", changed by the note" : ""));
    glass.setTitle(isOnPedal && pedal->hatch ? "Glass of " + getName() : "Edit " + getName());
    const juce::String opens = isOnPedal && controlsBehindEdit(shown).empty()
                                   ? "Shows the sound in " + getName() + " large, over the sends."
                                   : "Shows all settings of " + getName() + ".";
    const juce::String closes = isOnPedal ? "Shows the sends again." : "Shows the sends and all effects again.";
    for (auto* button : std::initializer_list<juce::Button*>{&edit, &glass}) {
        button->setTooltip(isLargeViewOpen ? closes : opens);
        button->setToggleable(isOnPedal);
        button->setToggleState(isLargeViewOpen && isOnPedal, juce::dontSendNotification);
    }
    // Another effect or none can stand here already, and what the note changes of it comes a moment later.
    const auto* kind = kindOf(shown);
    if (edit.isInNote() && kind != nullptr && kind->behindEdit != nullptr)
        edit.setTooltip(edit.getTooltip() + "\nA right click takes " + kind->behindEdit + " out of the note.");
}

void EffectCard::focusEdit()
{
    juce::Button& button = edit.getParentComponent() != nullptr ? static_cast<juce::Button&>(edit) : glass;
    button.grabKeyboardFocus();
}

void EffectCard::forgetInput()
{
    for (auto* each : controls)
        each->forgetInput();
}

void EffectCard::paint(juce::Graphics& g)
{
    if (plus.isVisible())
        return;
    if (pedal != nullptr)
        return paintPedal(g);
    g.setColour(look::colour::divider);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), look::size::corner, 1.0f);
    g.setColour(look::colour::text);
    g.setFont(look::font::heading());
    auto words = on.getBounds().withLeft(on.getRight() + besideName).withRight(takeOut.getX());
    g.drawText(getName(), words.removeFromLeft(placeNameWidth), juce::Justification::centredLeft, false);
    g.setFont(look::font::label());
    g.drawText(shortNameOf(shown), words, juce::Justification::centredLeft, false);
}

void EffectCard::paintPedal(juce::Graphics& g)
{
    pedal->body.draw(g, {});
    if (g.clipRegionIntersects(pedal->screen))
        pedal->paintScreen(g, shown, sound);
    g.setFont(look::font::heading());
    drawOnPedal(g, pedal->lettersOfTitle(), getName(), pedal->place, juce::Justification::centredLeft);
    g.setFont(look::font::label());
    drawOnPedal(g, pedal->lettersOfTitle(), shortNameOf(shown), pedal->kind, juce::Justification::centredLeft);
    pedal->paintName(g);
}

void EffectCard::resized()
{
    plus.setBounds(getLocalBounds());
    if (pedal != nullptr) {
        on.setBounds(pedal->onField);
        takeOut.setBounds(pedal->remove);
        glass.setBounds(glass.placeOnPedal());
        if (pedal->hatch)
            edit.setBounds(pedal->hatch->field);
        for (auto* each : controls)
            each->setBounds(getLocalBounds());
        return;
    }
    auto area = getLocalBounds().reduced(insideEdge, 5);
    auto header = area.removeFromTop(headerHeight);
    on.setBounds(header.removeFromLeft(onWidth));
    takeOut.setBounds(header.removeFromRight(removeWidth));
    edit.setBounds(area.withTrimmedTop(spaceUnderHeader).withHeight(editHeight));
    for (int kind = 0; kind < controls.size(); ++kind) {
        const bool isUnderEdit = effectKinds()[static_cast<size_t>(kind)].makeLargeView != nullptr;
        controls[kind]->setBounds(isUnderEdit ? area.withTop(edit.getBottom()) : area);
    }
}

} // namespace iconsequence::mixer
