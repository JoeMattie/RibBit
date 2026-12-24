#include "SongsArea.h"

#include "core/edit/SongCommands.h"
#include "core/playback/SongNames.h"

namespace iconsequence {

SongsArea::SongsArea(AppContext& contextToUse) : context(contextToUse), workspace(contextToUse.workspace)
{
    setTitle("Songs");
    setFocusContainerType(FocusContainerType::focusContainer);

    strip.onTap = [this](int place) {
        if (canUseStrip())
            tapPlace(place);
        refresh();
    };
    strip.onMove = [this](int from, int to) {
        if (canUseStrip())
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
        if (!workspace.isDragging()) // While a finger holds the grid, a second one must not change what it holds.
        {
            if (!button.isDown()) {
                arranger.perform(action, nullptr);
            } else {
                if (arrowInUse != &button) {
                    if (arrowInUse)
                        stopHoldingArrow();
                    arrowInUse = &button;
                    arrowPlace = shownPlaceIdentity();
                }
                if (arrowPlace && arrowPlace == shownPlaceIdentity())
                    arranger.perform(action, &button);
                else
                    stopHoldingArrow();
            }
        }
        refresh();
    };
    button.onStateChange = [this, &button] {
        if (!button.isDown()) {
            if (arrowInUse == &button) {
                stopHoldingArrow();
                if (button.isEnabled())
                    arrowInUse = nullptr;
            }
            workspace.letGoOfSlider(&button);
        }
    };
    button.onRelease = [this, &button] {
        if (arrowInUse != &button)
            return;
        stopHoldingArrow();
        arrowInUse = nullptr;
    };
    button.onRefusedTap = [this](const juce::String& reason) { workspace.say(reason); };
    actionButtons.emplace_back(action, &button);
    addAndMakeVisible(button);
}

void SongsArea::pressGroup()
{
    isChoosingGroup = !isChoosingGroup && !workspace.group();
    chosenFirst.reset();
    workspace.setGroup(std::nullopt);
    refresh();
}

void SongsArea::tapPlace(int place)
{
    if (!isChoosingGroup) {
        workspace.goToPlace(place);
    } else if (const auto first = firstOfNewGroup()) {
        isChoosingGroup = false;
        chosenFirst.reset();
        workspace.setGroup(PlaceRange{std::min(*first, place), std::max(*first, place)});
    } else {
        chosenFirst = namePlace(context.editor.song(), place);
    }
}

// The strip hears about a change to the song a moment later. Until then, its places can mean other positions.
bool SongsArea::canUseStrip() const
{
    const auto& song = context.editor.song();
    const auto& identities = strip.identities();
    if (!workspace.isDragging() && strip.order() == patternsInOrder(song) && identities.size() == song.order.size()) {
        for (size_t place = 0; place < identities.size(); ++place)
            if (identities[place] != song.order[place].identity)
                return false;
        return true;
    }
    return false;
}

std::optional<int> SongsArea::firstOfNewGroup() const
{
    return chosenFirst ? findPlace(context.editor.song().order, *chosenFirst) : std::nullopt;
}

std::optional<Identity> SongsArea::shownPlaceIdentity() const
{
    const auto place = workspace.shownOrderIndex();
    const auto& order = context.editor.song().order;
    if (!place || *place < 0 || *place >= std::ssize(order))
        return std::nullopt;
    return order[static_cast<size_t>(*place)].identity;
}

void SongsArea::stopHoldingArrow()
{
    if (!arrowInUse)
        return;
    workspace.letGoOfSlider(arrowInUse);
    arrowPlace.reset();
}

void SongsArea::changeListenerCallback(juce::ChangeBroadcaster*)
{
    arranger.songChanged();
    refresh();
}

void SongsArea::refresh()
{
    if (arrowPlace && arrowPlace != shownPlaceIdentity())
        stopHoldingArrow();
    refreshButtons();
    refreshGroupButton();
    refreshStrip();
}

void SongsArea::refreshButtons()
{
    remove.setButtonText(workspace.group() ? "DELETE GROUP" : "DELETE");
    remove.explain(workspace.group() ? "Takes the selected positions out of the song. The patterns keep their notes."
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
    const auto selected = workspace.group();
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
    std::vector<Identity> identities;
    identities.reserve(song.order.size());
    for (const auto& place : song.order)
        identities.push_back(place.identity);
    songs::StripState state{.order = patternsInOrder(song),
                            .identities = std::move(identities),
                            .shownPlace = workspace.shownOrderIndex(),
                            .playing = std::nullopt,
                            .group = workspace.group(),
                            .looped = workspace.loopedPlaces()};
    if (const auto first = firstOfNewGroup())
        state.group = PlaceRange{*first, *first};
    if (const auto place = playingPlace()) {
        const auto playhead = workspace.playhead();
        const int steps = std::max(playedStepCount(*song.findPattern(playhead.pattern)), playhead.step + 1);
        const auto soFar = static_cast<float>(playhead.step + 1) / static_cast<float>(steps);
        state.playing = {.place = *place, .soFar = soFar};
    }
    return state;
}

// The place that is heard now. Empty when nothing plays, or when what plays is no longer in the song.
std::optional<int> SongsArea::playingPlace() const
{
    const auto playhead = workspace.playhead();
    const auto& order = context.editor.song().order;
    if (!workspace.isPlaying() || !playhead.orderIndex || *playhead.orderIndex >= std::ssize(order))
        return std::nullopt;
    // The order may have changed a moment ago. The engine finds the place again at its next step.
    const bool isStillThere = order[static_cast<size_t>(*playhead.orderIndex)] == playhead.pattern;
    return isStillThere ? playhead.orderIndex : std::nullopt;
}

void SongsArea::paint(juce::Graphics& g)
{
    look::drawPanel(g, getLocalBounds());
}

void SongsArea::resized()
{
    auto area = getLocalBounds().reduced(look::size::gap, 0);
    strip.setBounds(area.removeFromTop(look::size::touchTarget));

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
