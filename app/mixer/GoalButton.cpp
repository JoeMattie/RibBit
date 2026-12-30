#include "GoalButton.h"
#include "../synth/SmallButtons.h"
#include "../synth/ToText.h"
#include "EffectNames.h"
#include "core/edit/EffectGoalCommands.h"

namespace iconsequence::mixer {

namespace {
juce::String nameOfGoal(const EffectGoal& goal)
{
    if (const auto* group = std::get_if<ToGroup>(&goal))
        return look::tracksInRow(group->group);
    const auto place = placeOf(goal);
    return place ? nameOfPlace(*place) : juce::String{"Master"};
}

WayToGoal wayTo(const Song& song, int place, const EffectGoal& goal)
{
    WayToGoal way{.goal = goal, .name = "Send to " + nameOfGoal(goal)};
    if (const auto other = placeOf(goal))
        way.effect = " - " + bothNamesOf(*kindOf(effectIn(song, *other)));
    else if (std::holds_alternative<ToMaster>(goal))
        way.note = "the tracks stay whole, a copy goes in";
    if (const auto allowed = checkEffectGoal(song, place, goal); !allowed) {
        way.canBeChosen = false;
        way.note = toText(allowed.error().message);
    }
    return way;
}

juce::String whereItsSoundGoes(const Song& song, int place)
{
    if (rackOf(place) != Rack::tracks) {
        const auto& effect = effectIn(song, place);
        if (std::holds_alternative<Maximizer>(effect))
            return "Everything here goes through one after the other. Maximizer has no Mix so peaks cannot pass above "
                   "Ceiling.";
        if (std::holds_alternative<Delay>(effect) || std::holds_alternative<Reverb>(effect))
            return "Everything here goes through one after the other. Use Volume on this pedal to blend it.";
        return "Everything here goes through one after the other.";
    }
    if (kindOf(effectIn(song, place)) == nullptr)
        return "There is no effect here yet.";
    juce::String now{"The tracks go through it, in order"};
    if (const auto goal = goalOf(song, place)) {
        const auto way = wayTo(song, place, *goal);
        now = way.name + way.effect;
        if (std::holds_alternative<ToGroup>(*goal))
            now << ", through the effects and the fader of these four tracks";
    }
    return now + ". Click to choose where its sound goes.";
}

// The list has a line between these: Insert, Master and four tracks, and other effects.
int partOfList(const WayToGoal& way)
{
    if (!way.goal)
        return 0;
    return placeOf(*way.goal) ? 2 : 1;
}

class LineOfWay final : public juce::PopupMenu::CustomComponent {
public:
    explicit LineOfWay(const WayToGoal& itsWay) : way(itsWay) {}

    void getIdealSize(int& width, int& height) override
    {
        constexpr int atTheRight = 14;
        height = look::size::touchTarget;
        width = besideTheTick + look::widthOf(wordsIn({}, {})) + atTheRight;
    }
    void paint(juce::Graphics& g) override
    {
        const bool isChosen = getItem()->isTicked, isLit = isItemHighlighted();
        if (isChosen) {
            g.setColour(look::colour::active.withMultipliedAlpha(0.3f));
            g.fillRect(getLocalBounds().reduced(1));
        }
        getLookAndFeel().drawPopupMenuItem(g, getLocalBounds(), false, way.canBeChosen, isLit, isChosen, false, {}, {},
                                           nullptr, nullptr);
        const auto words = look::colour::text.withMultipliedAlpha(way.canBeChosen ? 1.0f : 0.5f);
        wordsIn(isLit ? look::colour::textOnActive : words,
                isLit      ? look::colour::textOnActive
                : isChosen ? look::colour::text
                           : look::colour::textQuiet)
            .draw(g, getLocalBounds().withTrimmedLeft(besideTheTick).toFloat());
    }

private:
    juce::AttributedString wordsIn(juce::Colour colour, juce::Colour colourOfNote) const
    {
        juce::AttributedString words;
        words.setWordWrap(juce::AttributedString::none);
        words.setJustification(juce::Justification::centredLeft);
        words.append(way.name, look::font::body().boldened(), colour);
        words.append(way.effect, look::font::body(), colour);
        if (way.note.isNotEmpty())
            words.append("    " + way.note, look::font::label(), colourOfNote);
        return words;
    }

    static constexpr int besideTheTick = 42;
    const WayToGoal way;
};
} // namespace

std::vector<WayToGoal> waysFor(const Song& song, int place)
{
    if (rackOf(place) != Rack::tracks || kindOf(effectIn(song, place)) == nullptr)
        return {};
    std::vector<WayToGoal> ways;
    if (checkInsert(song, place))
        ways.push_back({.name = "Insert", .note = "the tracks go through it, in order"});
    ways.push_back(wayTo(song, place, ToMaster{}));
    for (int group = 0; group < rowCount; ++group)
        ways.push_back(wayTo(song, place, ToGroup{group}));
    for (int other = 0; other < effectPlaceCount; ++other)
        if (other != place && isOnSend(song, other))
            ways.push_back(wayTo(song, place, ToEffect{other}));
    return ways;
}

GoalButton::GoalButton() : Button({})
{
    onClick = [this] { openList(); };
}

void GoalButton::show(const Song& song, int place)
{
    Shown now{.song = song.identity.value, .place = place, .goal = goalOf(song, place), .ways = waysFor(song, place)};
    if (now != shown)
        closeList(); // It was for something else.
    shown = std::move(now);
    const auto* kind = kindOf(effectIn(song, place));
    if (shown.goal) {
        above = "Send to";
        words = nameOfGoal(*shown.goal);
        setTitle("Routing: " + above + " " + words);
    } else {
        above = "";
        words = kind == nullptr && rackOf(place) == Rack::tracks ? "-" : "Insert";
        setTitle("Routing: " + words);
    }
    setTooltip(tooltipAt(place, kind, whereItsSoundGoes(song, place)));
    repaint();
}

void GoalButton::openList()
{
    juce::PopupMenu menu;
    const WayToGoal* before = nullptr;
    int number = 0;
    for (const auto& way : shown.ways) {
        if (before != nullptr && partOfList(*before) != partOfList(way))
            menu.addSeparator();
        before = &way;
        juce::PopupMenu::Item line{way.name + way.effect};
        line.setID(++number).setEnabled(way.canBeChosen).setTicked(way.goal == shown.goal);
        line.setCustomComponent(new LineOfWay{way});
        menu.addItem(std::move(line));
    }
    list = std::make_shared<OpenList>();
    menu.showMenuAsync(
        juce::PopupMenu::Options{}.withTargetComponent(this).withStandardItemHeight(look::size::touchTarget),
        [this, opened = std::weak_ptr{list}](int chosen) {
            if (!opened.expired() && chosen != 0)
                beforeChoice();
            if (opened.expired()) // The list was for something else, or the button has gone.
                return;
            list.reset();
            repaint();
            if (chosen != 0 && shown.ways.at(static_cast<size_t>(chosen - 1)).goal != shown.goal)
                onChoose(shown.place, shown.ways[static_cast<size_t>(chosen - 1)].goal);
        });
    repaint();
}

void GoalButton::closeList()
{
    if (std::exchange(list, nullptr) != nullptr)
        juce::PopupMenu::dismissAllActiveMenus(); // Only one can be open at a time.
}

void GoalButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    const bool isOpen = list != nullptr;
    const auto fill = look::colour::control.interpolatedWith(look::colour::text, isOpen ? 0.15f : 0.0f);
    look::drawButtonBody(g, *this, look::drawnPart(*this), fill, isOpen ? look::colour::active : look::colour::outline,
                         isHovered, isPressed);
    constexpr int margin = 6, aboveAndBelow = 4, heightAbove = 15;
    const float strength = isEnabled() ? 1.0f : 0.6f;
    g.setColour(look::colour::text.withMultipliedAlpha(strength));
    ArrowOfList::draw(g, *this);
    auto area = getLocalBounds().withTrimmedLeft(margin).withTrimmedRight(ArrowOfList::room);
    g.setFont(look::font::body());
    if (above.isEmpty())
        return g.drawText(words, area, juce::Justification::centred, false);
    area.reduce(0, aboveAndBelow);
    const auto top = area.removeFromTop(heightAbove);
    g.setFont(look::font::body().boldened());
    g.drawText(words, area, juce::Justification::centred, false);
    g.setColour(look::colour::textQuiet.withMultipliedAlpha(strength));
    g.setFont(look::font::label());
    g.drawText(above, top, juce::Justification::centred, false);
}

} // namespace iconsequence::mixer
