#include "SongsArea.h"

#include "core/edit/SongCommands.h"

namespace iconsequence {

SongsArea::SongsArea(AppContext& contextToUse) : context(contextToUse), workspace(contextToUse.workspace)
{
    setTitle("Songs");
    setFocusContainerType(FocusContainerType::focusContainer);

    strip.onTap = [this](int place) {
        if (stripIsUpToDate())
            tapPlace(place);
        refresh();
    };
    strip.onMove = [this](int from, int to) {
        if (stripIsUpToDate())
            arranger.move(from, to);
        refresh();
    };
    addAndMakeVisible(strip);

    connect(addNew, Action::addNew);
    connect(clone, Action::clone);
    connect(repeat, Action::repeat);
    connect(remove, Action::remove);
    connect(numberDown, Action::numberDown);
    connect(numberUp, Action::numberUp);
    connect(copy, Action::copyGroup);
    connect(pasteClones, Action::pasteClones);
    connect(pasteRepeats, Action::pasteRepeats);
    for (auto* button : {&numberDown, &numberUp}) { // Held down, they go through the numbers.
        button->setTriggeredOnMouseDown(true);
        button->setRepeatSpeed(400, 120);
    }

    group.onClick = [this] { pressGroup(); };
    group.setToggleable(true);
    addAndMakeVisible(group);

    places.onMessage = [this](const juce::String& text) { say(text); };
    message.setColour(juce::Label::backgroundColourId, look::colour::panel);
    message.setColour(juce::Label::outlineColourId, look::colour::warning);
    message.setFont(look::font::body());
    message.addMouseListener(this, false);
    addChildComponent(message);

    workspace.addListener(this);
    context.songChanges.addChangeListener(this);
    refresh();
}

SongsArea::~SongsArea()
{
    context.songChanges.removeChangeListener(this);
    workspace.removeListener(this);
}

void SongsArea::connect(SongButton& button, Action action)
{
    button.onClick = [this, action, &button] {
        arranger.perform(action, button.isDown() ? &button : nullptr);
        refresh();
    };
    button.onStateChange = [this, &button] {
        if (!button.isDown())
            workspace.letGoOfSlider(&button);
    };
    button.onRefusedTap = [this](const juce::String& reason) { say(reason); };
    actionButtons.emplace_back(action, &button);
    addAndMakeVisible(button);
}

void SongsArea::pressGroup()
{
    isChoosingGroup = !isChoosingGroup && !places.group();
    setFirstOfNewGroup(std::nullopt);
    places.setGroup(std::nullopt);
    refresh();
}

void SongsArea::tapPlace(int place)
{
    if (!isChoosingGroup) {
        places.goToPlace(place);
    } else if (const auto first = firstOfNewGroup()) {
        isChoosingGroup = false;
        setFirstOfNewGroup(std::nullopt);
        places.setGroup(songs::PlaceRange::between(first->first, place));
    } else {
        setFirstOfNewGroup(songs::PlaceRange{place, place});
    }
}

// The strip hears about a change to the song a moment later. Until then, its places can mean other positions.
bool SongsArea::stripIsUpToDate() const
{
    return strip.order() == context.editor.song().order;
}

std::optional<songs::PlaceRange> SongsArea::firstOfNewGroup() const
{
    return chosenFirst.in(context.editor.song().order);
}

void SongsArea::setFirstOfNewGroup(std::optional<songs::PlaceRange> place)
{
    chosenFirst = {place, context.editor.song().order};
}

// Following one change at a time is exact. Several at once would have to be guessed.
void SongsArea::followOrder()
{
    places.setGroup(places.group());
    setFirstOfNewGroup(firstOfNewGroup());
}

void SongsArea::say(const juce::String& text)
{
    constexpr int shownMilliseconds = 5000;
    message.setText(text, juce::dontSendNotification);
    message.setVisible(true);
    startTimer(shownMilliseconds);
}

// A tap on the message puts it away, so that it never keeps a button from being used.
void SongsArea::mouseDown(const juce::MouseEvent& event)
{
    if (event.eventComponent == &message)
        timerCallback();
}

void SongsArea::timerCallback()
{
    stopTimer();
    message.setVisible(false);
}

void SongsArea::changeListenerCallback(juce::ChangeBroadcaster*)
{
    arranger.songChanged();
    refresh();
}

void SongsArea::refresh()
{
    followOrder();
    refreshButtons();
    refreshGroupButton();
    refreshStrip();
}

void SongsArea::refreshButtons()
{
    remove.setButtonText(places.group() ? "DELETE GROUP" : "DELETE");
    remove.explain(places.group() ? "Takes the selected positions out of the song. The patterns keep their notes."
                                  : "Takes this position out of the song. The pattern keeps its notes.");

    const int number = shownNumber(workspace.shownPatternId());
    numberDown.setButtonText(songs::patternName(number - 1));
    numberDown.explain("Plays pattern " + songs::patternName(number - 1) + " at this position instead.");
    numberUp.setButtonText(songs::patternName(number + 1));
    numberUp.explain("Plays pattern " + songs::patternName(number + 1) + " at this position instead.");

    for (const auto& [action, button] : actionButtons) {
        const auto reason = arranger.whyNot(action);
        button->allowUnless(reason);
        if (reason && (action == Action::numberDown || action == Action::numberUp))
            button->setButtonText({});
    }
}

void SongsArea::refreshGroupButton()
{
    const auto selected = places.group();
    group.setToggleState(isChoosingGroup || selected, juce::dontSendNotification);
    if (firstOfNewGroup()) {
        group.setButtonText("Tap the last one");
        group.explain("Now tap the last position of the group. Press again to cancel.");
    } else if (isChoosingGroup) {
        group.setButtonText("Tap the first one");
        group.explain("Now tap the first position of the group. Press again to cancel.");
    } else if (selected) {
        const auto range = juce::String(selected->first + 1) + " to " + juce::String(selected->last + 1);
        group.setButtonText("GROUP " + range);
        group.explain("Positions " + range + " are selected. Press to end the selection.");
    } else {
        group.setButtonText("GROUP");
        group.explain("Selects several positions. Press this, then tap the first and the last one.");
    }
}

void SongsArea::refreshStrip()
{
    strip.show(stripState());
}

songs::StripState SongsArea::stripState() const
{
    const auto& song = context.editor.song();
    songs::StripState state{.order = song.order,
                            .shownPlace = workspace.shownOrderIndex(),
                            .playing = std::nullopt,
                            .group = firstOfNewGroup() ? firstOfNewGroup() : places.group(),
                            .looped = places.looped()};
    if (const auto place = places.playingPlace()) {
        const auto playhead = workspace.playhead();
        const int steps = std::max(playedStepCount(*song.findPattern(playhead.pattern)), playhead.step + 1);
        const auto soFar = static_cast<float>(playhead.step + 1) / static_cast<float>(steps);
        state.playing = {.place = *place, .soFar = soFar};
    }
    return state;
}

void SongsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void SongsArea::resized()
{
    auto area = getLocalBounds().reduced(look::size::gap, 0);
    strip.setBounds(area.removeFromTop(look::size::touchTarget));
    message.setBounds(area);

    constexpr int gapInGroup = 4;
    constexpr int gapBetweenGroups = 32;
    const auto place = [&](SongButton& button, int width) {
        button.setBounds(area.removeFromLeft(width));
        area.removeFromLeft(gapInGroup);
    };
    place(addNew, 80);
    place(clone, 80);
    place(repeat, 84);
    place(remove, 88);
    area.removeFromLeft(gapBetweenGroups);
    place(numberDown, 60);
    place(numberUp, 60);
    area.removeFromLeft(gapBetweenGroups);
    place(group, 112);
    place(copy, 72);
    place(pasteClones, 104);
    place(pasteRepeats, 104);
}

} // namespace iconsequence
