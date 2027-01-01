#include "EffectCard.h"
#include "EffectNames.h"
#include "PlaceOfEffect.h"
#include "pedals/EightBitHero.h"
#include "pedals/HotRodDrive.h"
#include "pedals/StereoPumper.h"
#include "pedals/TheBlack.h"

#include <cmath>
#include <numbers>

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

int widthOfName(const juce::String& name)
{
    constexpr int spaceBehind = 4;
    return juce::GlyphArrangement::getStringWidthInt(look::font::heading(), name) + spaceBehind;
}

// Nobody sees a smaller difference, and the pedal is drawn again for each.
float roundedLight(float light)
{
    constexpr float kinds = 64;
    return std::round(light * kinds) / kinds;
}

// The name and the kind side by side, in the middle of the room for both.
std::pair<juce::Rectangle<int>, juce::Rectangle<int>> placesInMiddle(juce::Rectangle<int> room,
                                                                     const juce::String& name, const juce::String& kind)
{
    constexpr int between = 6;
    const int nameWidth = juce::GlyphArrangement::getStringWidthInt(look::font::heading(), name) + between;
    const int kindWidth = juce::GlyphArrangement::getStringWidthInt(look::font::label(), kind);
    auto words = room.withSizeKeepingCentre(std::min(room.getWidth(), nameWidth + kindWidth), room.getHeight());
    const auto place = words.removeFromLeft(nameWidth);
    return {place, words};
}
} // namespace

EffectCard::PlusButton::PlusButton(int place) : Button(shortNameOfPlace(place))
{
    setTitle("Add an effect to " + nameOfPlace(place));
    setTooltip(tooltipOfLink(place, NoEffect{}));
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

void EffectCard::LiveButton::standOn(std::shared_ptr<const PedalDesign> pedalToUse,
                                     const PedalDesign::Button* buttonToUse)
{
    pedal = std::move(pedalToUse);
    button = buttonToUse;
    repaint();
}

void EffectCard::LiveButton::paintButton(juce::Graphics& g, bool isHovered, bool isPressed)
{
    if (pedal == nullptr || button == nullptr)
        return TextButton::paintButton(g, isHovered, isPressed);
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-button->field.getPosition());
        const bool isOn = getToggleState();
        const auto& letters = pedal->lettersOfButton(isOn);
        const auto inside = button->face.getSmallestIntegerContainer();
        if (isHovered)
            drawTouched(g, letters, inside, isPressed);
        g.setFont(pedal->fontOf(*button, isOn));
        g.addTransform(juce::AffineTransform::translation(0, isOn ? -pedal->litWordHigher : 0));
        drawOnPedal(g, letters, getButtonText(), inside, juce::Justification::centred);
    }
    drawEdgesOnPedal(g, getLocalBounds(), {.hasKeyboard = hasKeyboardFocus(false)});
}

EffectCard::EffectCard(int place)
    : number(place),
      rack(rackOf(place)),
      shortName(shortNameOfPlace(place)),
      whatGoesThrough(rack == Rack::tracks ? juce::String{} : howToHear(place, "this effect").trimCharactersAtEnd(".")),
      on(onButton().text, onButton().explanation),
      plus(place)
{
    constexpr double secondsApart = 3.7;
    sound.swum = secondsApart * (place + 1); // Two seas side by side do not look the same.
    setName(nameOfPlace(place));
    setTitle(getName());
    setFocusContainerType(FocusContainerType::focusContainer);

    addChildComponent(takeOut); // Where a control of a pedal reaches over it, that has the press.
    for (const auto& kind : effectKinds()) {
        auto* each = controls.add(new EffectControls(kind, getName() + " " + kind.name));
        each->setNote(whatGoesThrough);
        each->onChooseBand = [this](int band) { onChooseBand(band); };
        addChildComponent(each);
    }
    for (const auto* each : controls)
        if (auto* parts = each->partsOfPedal()) {
            parts->switchWith(on, [this] { return showsLessMovement(); });
            parts->onView = [this] { onView(); };
            parts->nameWith(getName());
        }
    on.setTitle(getName() + " " + onButton().name);
    on.showsLessMovement = [this] { return showsLessMovement(); };
    addChildComponent(on);
    takeOut.setTitle("Remove " + getName());
    takeOut.onClick = [this] { onReplace(NoEffect{}); };
    edit.onClick = glass.onClick = [this] { onEdit(); };
    solo.onClick = [this] {
        if (onSolo)
            onSolo();
    };
    solo.setTitle(getName() + " Solo");
    solo.setToggleable(true);
    solo.setTooltip("You hear only the band that is chosen, before its Gain. Never saved or exported.");
    compare.onClick = [this] {
        if (onCompare)
            onCompare();
    };
    compare.setTitle(getName() + " Compare");
    compare.setToggleable(true);
    compare.setTooltip("Hear the dry sound at matched loudness to judge what Chick changes. Live only: never saved, "
                       "undone, automated or exported.");
    edit.rightClick.action = [this] { return edit.isInNote() && onRightClickEdit(); };
    glass.setMouseClickGrabsKeyboardFocus(false);
    glass.setViewportIgnoreDragFlag(true);
    glass.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    nameEdit();
    for (auto* button : std::initializer_list<juce::TextButton*>{&edit, &solo, &compare, &takeOut}) {
        look::setSmallWords(*button);
        button->setMouseClickGrabsKeyboardFocus(false);
    }
    for (auto* button : std::initializer_list<juce::Component*>{&on, &edit, &solo, &compare, &takeOut})
        button->setViewportIgnoreDragFlag(true); // Only the empty parts of the card are for the shelf.
    plus.onClick = [this, place] {
        const auto isStillEmpty = [this] {
            beforePress();
            return isEmpty();
        };
        list.open(plus, place, isStillEmpty, [this](const EffectKind& kind) { onReplace(kind.usual); });
    };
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

std::vector<SliderBox*> EffectCard::allSliders() const
{
    std::vector<SliderBox*> all;
    for (const auto* each : controls)
        for (auto* slider : each->allSliders())
            all.push_back(slider);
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

void EffectCard::show(const Effect& effect)
{
    const auto before = std::exchange(shown, effect);
    if (std::holds_alternative<RingMod>(before) && !hasFight()) {
        fight = {};
        sound.fight = {};
    }
    if (isEmpty())
        plus.setVisible(true);
    on.setVisible(!isEmpty());
    on.show(isLit(onButton(), effect));
    takeOut.setVisible(!isEmpty());
    for (auto* each : controls)
        each->show(effect);
    const bool showsNoPump = hasStereo() && sound.view != ViewOfPumper::pump;
    const bool hasSameDoors = hasDoors() && juce::exactlyEqual(leastOpening(before), leastOpening(effect));
    const bool showsNoSettings =
        hasNeedle() || showsNoPump || hasSameDoors || hasRacer() || std::holds_alternative<Fuzz>(shown);
    const bool isCrushedAlike =
        std::holds_alternative<Crusher>(effect) && crushedScreenOf(before) == crushedScreenOf(effect);
    const bool hasSameBumpers = std::holds_alternative<Distortion>(before) && std::holds_alternative<Distortion>(effect)
        && std::get<Distortion>(before).isOn == std::get<Distortion>(effect).isOn
        && std::get<Distortion>(before).ball == std::get<Distortion>(effect).ball;
    const bool isSamePicture =
        isCrushedAlike || hasSameBumpers || (showsNoSettings && isSwitchedOn(before) == isSwitchedOn(effect));
    if (before.index() != effect.index())
        changeKind();
    else if (pedal != nullptr && before != effect && !isSamePicture) {
        repaint(pedal->screen);
        if (pedal->slideSwitch)
            repaint(pedal->slideSwitch->lampField);
    }
    if (pedal != nullptr && isSwitchedOn(before) != isSwitchedOn(effect)) {
        if (pedal->neon)
            repaint(pedal->neon->place);
        if (!pedal->light.isEmpty())
            repaint(pedal->light);
        if (!pedal->readout.isEmpty())
            repaint(pedal->readout);
    }
    pointsOfBands.show(effect);
    showOrTakeAway(pointsOfBands.picture(), hasFrog() && isSwitchedOn(effect)); // Else the screen is dark.
    // Last, when the controls of a new effect are there. JUCE gives the keyboard from the plus to the first of them, or
    // else to one in another place, and the shelf would slide there.
    plus.setVisible(isEmpty());
}

void EffectCard::explainWith(const char* whatTracksDo)
{
    if (whatGoesThrough == whatTracksDo)
        return;
    whatGoesThrough = whatTracksDo;
    for (auto* each : controls)
        each->setNote(whatGoesThrough);
    explain();
}

void EffectCard::changeKind()
{
    pedal = nullptr;
    for (const auto* each : controls)
        if (each->isVisible())
            pedal = each->design();
    on.standOn(pedal);
    const bool hasOtherSwitch = pedal != nullptr && pedal->hasSwitchInParts;
    on.setTitle(getName() + " " + (hasOtherSwitch ? bothNamesOf(*kindOf(shown)) : juce::String{onButton().name}));
    takeOut.standOn(pedal);
    const bool hasHatch = pedal != nullptr && pedal->hatch;
    edit.standOn(hasHatch ? pedal : nullptr);
    const bool hasSolo = pedal != nullptr && pedal->solo.has_value();
    solo.standOn(hasSolo ? pedal : nullptr, hasSolo ? &*pedal->solo : nullptr);
    const bool hasCompare = pedal != nullptr && pedal->compare.has_value();
    compare.standOn(hasCompare ? pedal : nullptr, hasCompare ? &*pedal->compare : nullptr);
    clearSlice();
    sound.lufs = lufsSilent;
    speakerPeak = sound.speakerBars = sound.speakerSag = 0;
    sound.flanger = {};
    sound.chorus = {};
    sound.hero = {};
    sound.record = {};
    glass.standOn(pedal);
    showOrTakeAway(edit, hasLargeView() && (hasHatch || pedal == nullptr));
    showOrTakeAway(solo, hasSolo);
    showOrTakeAway(compare, hasCompare);
    showOrTakeAway(glass, hasLargeView() && pedal != nullptr);
    glass.setWantsKeyboardFocus(!hasHatch); // Or the keyboard and a screen reader would find the same thing twice.
    glass.setAccessible(!hasHatch);
    nameEdit();
    explain();
    resized();
    repaint();
}

void EffectCard::showOrTakeAway(juce::Component& part, bool isHere)
{
    if (isHere)
        addAndMakeVisible(part);
    else
        removeChildComponent(&part); // Not only hidden, because the page has another button that says Edit.
}

void EffectCard::explain()
{
    const auto* kind = kindOf(shown);
    const auto withNames = [this, kind](const juce::String& text) { return tooltipAt(number, kind, text); };
    const bool isSentTo = rack == Rack::tracks;
    on.explain(withNames(isSentTo ? onButton().explanation
                                  : "Off, the sound stays as it is without the effect. Its settings stay."));
    takeOut.setTooltip(withNames(isSentTo ? "Takes the effect out. What the tracks send here stays as it is."
                                          : "Takes the effect out."));
    if (pedal == nullptr) // A box shows all of this itself.
        return setTooltip({});
    // Most pedals have their names on them.
    setTooltip(pedal->place.isEmpty() ? withNames(whatGoesThrough) : whatGoesThrough);
}

void EffectCard::showSquashed(float decibels)
{
    const auto seen = std::round(decibels * 10) / 10; // Less than that is less than a pixel, also on a sharp screen.
    const int level = stereoLevel(decibels);
    const bool hasOtherRadar = std::exchange(sound.squashed, seen) != seen;
    const bool hasOtherLevel = std::exchange(sound.stereoLevel, level) != level;
    if ((hasStereo() ? hasOtherLevel : hasOtherRadar && hasRadar()) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::danceTo(std::optional<int> halfSteps)
{
    const bool isNew = std::exchange(sound.halfSteps, halfSteps) != halfSteps;
    if (isNew && hasStereo() && sound.view == ViewOfPumper::frogs && isSwitchedOn(shown) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showView(ViewOfPumper view)
{
    sound.view = view;
    for (const auto* each : controls)
        if (auto* parts = each->partsOfPedal())
            parts->showView(view);
    if (hasStereo() && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::glow(float strength)
{
    for (const auto* each : controls)
        if (auto* parts = each->partsOfPedal())
            parts->glow(roundedLight(strength));
}

void EffectCard::flash(float strength)
{
    for (const auto* each : controls)
        if (auto* parts = each->partsOfPedal())
            parts->flash(roundedLight(strength));
}

void EffectCard::showRound(const HeardRound::Picture& round)
{
    const bool isNew = std::exchange(sound.round, round) != round;
    if (isNew && hasStereo() && sound.view == ViewOfPumper::pump && isSwitchedOn(shown) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showSurf(const SurfWave& wave)
{
    if (std::exchange(sound.surf, wave) != wave && showsSurf() && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showBars(const FallingBars::Picture& bars)
{
    if (std::exchange(sound.bars, bars) != bars && showsSpectrum() && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showSpeaker(std::optional<float> peak, LiveEngine::Clock::time_point now)
{
    const auto* settings = speaker();
    if (settings == nullptr || pedal == nullptr)
        return;

    if (!settings->isOn)
        peak.reset();
    if (!peak)
        speakerPeak = 0;
    const int incoming = peak && *peak > 0.001f
        ? juce::jlimit(1, 16, juce::roundToInt(32 * std::sqrt(*peak)))
        : 0;
    if (incoming == 0 && speakerPeak == 0 && sound.speakerBars == 0)
        return;

    // Hold across rapid hits, then drop two rows per picture at 20 Hz.
    const double age = std::chrono::duration<double>(now - lastSpeakerSound).count();
    const int falling = age >= 0.75 ? 0 : speakerPeak - juce::roundToInt(std::max(0.0, age - 0.334) * 40);
    if (incoming >= falling) {
        speakerPeak = incoming;
        lastSpeakerSound = now;
    }
    const int height = std::max(incoming, falling);
    int sag = 0;
    if (height > 0 && settings->battery.value() < 100) {
        const double t = std::chrono::duration<double>(now.time_since_epoch()).count();
        const double drain = 1 - settings->battery.value() / 100.0;
        sag = juce::roundToInt(drain * drain * (6 + 4 * std::sin(4 * t) + 2 * std::sin(7 * t)));
    }
    if (sound.speakerBars == height && sound.speakerSag == sag)
        return;
    sound.speakerBars = height;
    sound.speakerSag = sag;
    repaint(pedal->screen);
}

void EffectCard::showNeedle(float decibels)
{
    if (!juce::exactlyEqual(std::exchange(sound.needle, decibels), decibels) && hasNeedle())
        repaint(pedal->gauge);
}

void EffectCard::showHeldBack(float decibels)
{
    if (!juce::exactlyEqual(std::exchange(sound.heldBack, decibels), decibels) && hasRacer() && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showLufs(float lufs)
{
    const float seen = std::isfinite(lufs) && lufs >= static_cast<float>(lufsAbsoluteGate)
                           ? std::round(lufs * 10.0f) / 10.0f
                           : lufsSilent;
    if (!juce::exactlyEqual(std::exchange(sound.lufs, seen), seen) && hasRacer() && pedal != nullptr &&
        !pedal->readout.isEmpty())
        repaint(pedal->readout);
}

void EffectCard::showCompare(bool isComparing)
{
    if (compare.getToggleState() == isComparing)
        return;
    compare.setToggleState(isComparing, juce::dontSendNotification);
    if (pedal != nullptr && pedal->compare)
        repaint(pedal->compare->field.expanded(8));
}

void EffectCard::clearSlice()
{
    slices.reset();
    if (sound.stutter && pedal != nullptr)
        repaint(pedal->screen);
    sound.stutter.reset();
}

void EffectCard::showSlice(std::optional<StutterPicture> slice, LiveEngine::Clock::time_point now, double delaySeconds)
{
    if (!slices && slice)
        slices.emplace();
    if (!slices)
        return;
    const auto* pending = slices->newest();
    if (slice || sound.stutter || (pending && *pending))
        slices->add(slice, now, delaySeconds);
    const auto before = sound.stutter;
    while (auto heard = slices->next(now)) {
        if (*heard) {
            sound.stutter = *heard;
            litUntil = now + std::chrono::milliseconds{334};
        } else if (now >= litUntil) {
            sound.stutter.reset();
        } else if (sound.stutter) {
            // Keep the glow between quick bursts, without a moving head.
            sound.stutter->head.reset();
        }
    }
    if (before != sound.stutter && pedal != nullptr)
        repaint(pedal->screen);
}

bool EffectCard::holdsSound() const
{
    if (const auto* stutter = std::get_if<Stutter>(&shown))
        return stutter->hold;
    const auto* reverb = std::get_if<Reverb>(&shown);
    return reverb != nullptr && reverb->isFrozen;
}

void EffectCard::swimOn(double seconds)
{
    if (!hasOcean() || !isSwitchedOn(shown) || holdsSound() || pedal == nullptr)
        return;
    sound.swum += seconds;
    repaint(pedal->screen);
}

void EffectCard::shine(float light)
{
    const auto seen = roundedLight(light);
    const bool isNew = !juce::exactlyEqual(std::exchange(sound.neon, seen), seen);
    if (isNew && isSwitchedOn(shown) && pedal != nullptr && pedal->neon)
        repaint(pedal->neon->glow);
}

void EffectCard::showTremoloStep(std::optional<int> step)
{
    const auto* tremolo = std::get_if<Tremolo>(&shown);
    const bool changed = std::exchange(sound.tremoloStep, step) != step;
    if (changed && tremolo != nullptr && tremolo->isOn && tremolo->useSteps && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showOpening(float share)
{
    constexpr float placesOfDoor = 68; // Half a page unit from one to the next, so a pixel on a sharp screen.
    const auto seen = std::round(share * placesOfDoor) / placesOfDoor;
    if (!juce::exactlyEqual(std::exchange(sound.opened, seen), seen) && hasDoors() && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showFight(std::optional<float> level, Fight::Clock::time_point now)
{
    if (!level)
        fight = {};
    const auto before = std::exchange(sound.fight, level ? fight.follow(*level, now) : FightFrame{});
    if (before.punch != sound.fight.punch || before.jump != sound.fight.jump)
        repaint(bellRing);
    if (before.glow != sound.fight.glow)
        repaint(bellMarquee);
}

void EffectCard::showFlanger(FlangerPicture picture)
{
    const auto before = std::exchange(sound.flanger, picture);
    if (before == picture || pedal == nullptr)
        return;
    repaint(pedal->screen);
    if (before.sweep != picture.sweep || (before.level == 0) != (picture.level == 0))
        repaint(pedal->readout);
}

void EffectCard::rideWaves(std::optional<float> level, double step, LiveEngine::Clock::time_point now)
{
    const auto* settings = chorus();
    if (settings == nullptr || pedal == nullptr)
        return;

    auto& ride = sound.chorus;
    if (!level) {
        if (ride.lift > 0) {
            ride = {};
            repaint(pedal->screen);
        }
        return;
    }

    const double seconds = std::chrono::duration<double>(now - std::exchange(lastRide, now)).count();
    const float peak = *level > 0.001f ? std::sqrt(std::min(*level, 1.0f)) : 0;
    if (peak <= 0 && ride.lift <= 0)
        return;

    if (peak > 0)
        lastChorusSound = now;
    // Hold the lit display across quick hits, even when they are quiet.
    const float glow = now - lastChorusSound < std::chrono::milliseconds{334} ? 0.05f : 0;
    ride.lift = std::max({peak, glow, ride.lift - static_cast<float>(seconds) * 2});
    const double speed = settings->sync ? 1 / settings->steps.of(step) : settings->speed.value() / 100.0;
    // At twenty pictures per second a fast sweep would flicker or appear to run backwards.
    ride.phase += 2 * std::numbers::pi * std::min(speed, 2.5) * std::min(seconds, 0.1);
    repaint(pedal->screen);
}

void EffectCard::jump(float hit)
{
    if (pedal == nullptr)
        return;
    auto& frame = sound.hero;
    const bool resting = frame.scroll == 0 && frame.lift == 0;
    if (hit <= 0) {
        if (resting)
            return;
        frame = {};
    } else {
        const auto screen = crushedScreenOf(shown);
        if (!screen)
            return;
        // The same Rate steps that double the pixel size halve the frame rate.
        if (!resting && ++heldFrames < screen->square)
            return;
        heldFrames = 0;
        frame.scroll = (frame.scroll + 2) % pedal->screen.getWidth();
        frame.lift = juce::roundToInt(4 * hit);
    }
    repaint(pedal->screen);
}

void EffectCard::spinRecord(float hit, LiveEngine::Clock::time_point now)
{
    auto& record = sound.record;
    const auto* settings = vinyl();
    if (settings == nullptr || pedal == nullptr)
        return;
    const double elapsed = std::chrono::duration<double>(now - std::exchange(lastTurn, now)).count();
    if (hit <= 0) {
        if (record.glow > 0)
            repaint(pedal->screen);
        record.glow = 0;
        record.speed = settings->stop ? 0 : 1;
        return;
    }

    // Match VinylEffect's 0.8 second brake and 1.8 second revolution.
    const double seconds = std::clamp(elapsed, 0.0, 0.1);
    const double speed = std::clamp(record.speed + (settings->stop ? -seconds : seconds) / 0.8, 0.0, 1.0);
    if (speed <= 0 && record.speed <= 0)
        return;
    const double turn = std::numbers::pi * (record.speed + speed) * seconds / 1.8;
    record.angle = std::fmod(record.angle + turn, 2 * std::numbers::pi);
    record.speed = speed;
    record.glow = roundedLight(hit * static_cast<float>(speed));
    repaint(pedal->screen);
}

void EffectCard::showHit(std::optional<float> share)
{
    const auto before = std::exchange(sound.hit, share);
    const auto* drive = std::get_if<TubeDrive>(&shown);
    if (drive != nullptr && pedal != nullptr && flapFor(*drive, share) != flapFor(*drive, before))
        repaint(pedal->screen);
}

void EffectCard::showTones(const HeardTones::Levels& levels, bool isHeard)
{
    const auto seen = tonesOnPedal(levels);
    const bool hasOtherTones = std::exchange(sound.tones, seen) != seen;
    const bool hasBegunOrEnded = std::exchange(sound.isHeard, isHeard) != isHeard;
    if ((hasOtherTones || hasBegunOrEnded) && showsTones() && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showEqReaction(const EqBandReactions& reactions)
{
    EqBandReactions seen{};
    constexpr float steps = 64;
    for (size_t band = 0; band < seen.size(); ++band)
        seen[band] = std::round(reactions[band] * steps) / steps;
    if (std::exchange(sound.eqReactions, seen) != seen && hasFrog() && isSwitchedOn(shown) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showSolo(bool isSolo)
{
    if (solo.getToggleState() == isSolo)
        return;
    solo.setToggleState(isSolo, juce::dontSendNotification);
    if (pedal != nullptr && pedal->solo)
        repaint(pedal->solo->field.expanded(8));
}

void EffectCard::showCutoff(std::optional<Cutoff> cutoff)
{
    const bool isNew = std::exchange(sound.cutoff, cutoff) != cutoff;
    if (isNew && std::holds_alternative<TrackFilter>(shown) && pedal != nullptr)
        repaint(pedal->screen);
}
void EffectCard::openMouth(bool isOpen)
{
    if (std::exchange(sound.hasOpenMouth, isOpen) != isOpen && hasFrog() && pedal != nullptr)
        repaint(pedal->frog);
}

void EffectCard::showEchoes(std::optional<EchoLights> lights)
{
    const auto before = std::exchange(sound.echoes, std::move(lights));
    if (before != sound.echoes && delay() != nullptr && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showBumpers(const BumperGlow& glow, const BallPositions& balls)
{
    BumperGlow seen{};
    for (size_t i = 0; i < seen.size(); ++i)
        seen[i] = roundedLight(glow[i]);
    if (!hasBumpers() || pedal == nullptr)
        return;
    if (sound.bumpers != seen || sound.balls != balls) {
        sound.bumpers = seen;
        sound.balls = balls;
        repaint(pedal->screen);
    }
}

void EffectCard::setSampleRate(double rate)
{
    if (!juce::exactlyEqual(std::exchange(sound.sampleRate, rate), rate) && pedal != nullptr)
        repaint(pedal->screen);
}

void EffectCard::showLargeViewOpen(bool isOpen)
{
    isLargeViewOpen = isOpen;
    nameEdit();
}

void EffectCard::chooseBand(int band)
{
    for (auto* each : controls)
        each->chooseBand(band);
    pointsOfBands.chooseBand(band);
}

void EffectCard::showEditInNote(bool isInNote)
{
    if (std::exchange(isEditInNote, isInNote) != isInNote)
        nameEdit();
}

void EffectCard::nameEdit()
{
    edit.setButtonText("Edit");
    edit.showInNote(isEditInNote);
    edit.setTitle("Edit " + getName() + (isEditInNote ? ", another band changed by the note" : ""));
    const bool hasHatch = pedal != nullptr && pedal->hatch;
    glass.setTitle((hasFrog() ? "Frog of " : hasHatch ? "Glass of " : "Edit ") + getName());
    for (auto* button : std::initializer_list<juce::Button*>{&edit, &glass}) {
        button->setTooltip(isLargeViewOpen ? juce::String{"Return to the previous view."}
                                           : "Shows the sound in " + getName() + " large.");
        button->setToggleable(true);
        button->setToggleState(isLargeViewOpen, juce::dontSendNotification);
    }
    if (isEditInNote)
        edit.setTooltip(edit.getTooltip() + "\nThe note changes bands that the pedal does not show. A right click "
                                            "takes them out of the note.");
}

void EffectCard::focusEdit()
{
    juce::Button& button = edit.getParentComponent() != nullptr ? static_cast<juce::Button&>(edit) : glass;
    button.grabKeyboardFocus();
}

void EffectCard::focusNearby()
{
    if (plus.isVisible())
        return plus.grabKeyboardFocus();
    for (auto* slider : allSliders())
        if (slider->isShowing())
            return slider->grabKeyboardFocus();
    focusEdit();
}

void EffectCard::forgetInput()
{
    list.close();
    for (auto* each : controls)
        each->forgetInput();
    pointsOfBands.forgetInput();
}

EffectCard::Title EffectCard::titleNow() const
{
    auto title = wholeTitle();
    // Half a word says less than none, and the place above the fader names the kind as well.
    if (juce::GlyphArrangement::getStringWidthInt(look::font::label(), title.nameOfKind) > title.kind.getWidth())
        title.nameOfKind.clear();
    return title;
}

EffectCard::Title EffectCard::wholeTitle() const
{
    const int widthOfPlace = widthOfName(shortName);
    if (pedal == nullptr) {
        auto words = on.getBounds().withLeft(on.getRight() + besideName).withRight(takeOut.getX());
        const auto place = words.removeFromLeft(std::max(placeNameWidth, widthOfPlace));
        return {place, words, shortNameOf(shown)};
    }
    if (pedal->place.isEmpty())
        return {};
    const auto kind = pedal->saysWholeName ? juce::String(kindOf(shown)->name) : shortNameOf(shown);
    if (pedal->hasTitleInMiddle) {
        const auto [place, besidePlace] = placesInMiddle(pedal->place.getUnion(pedal->kind), shortName, kind);
        return {place, besidePlace, kind};
    }
    // There is room for FX 1. For a longer name, a kind beside it moves on. Above a kind, the name begins further left.
    const int more = std::max(0, widthOfPlace - pedal->place.getWidth());
    if (pedal->kind.getX() >= pedal->place.getRight())
        return {pedal->place.withTrimmedRight(-more), pedal->kind.withTrimmedLeft(more), kind};
    return {pedal->place.withTrimmedLeft(-more), pedal->kind, kind};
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
    const auto title = titleNow();
    g.drawText(shortName, title.place, juce::Justification::centredLeft, false);
    g.setFont(look::font::label());
    g.drawText(title.nameOfKind, title.kind, juce::Justification::centredLeft, false);
}

void EffectCard::showDrag(const DraggedEffect* dragged)
{
    const auto roleNow = dragged != nullptr ? dragged->roleOf(number) : DraggedEffect::Role::none;
    if (std::exchange(role, roleNow) == roleNow)
        return;
    constexpr int besideNames = 8;
    namesOfDragged = dragged != nullptr ? dragged->namesInRoom(getWidth() - 2 * besideNames) : juce::String{};
    setAlpha(role == DraggedEffect::Role::old ? alphaOfOldPlace : 1.0f);
    repaint();
}

void EffectCard::lightUp()
{
    constexpr int milliseconds = 500;
    greenEdge.startTimer(milliseconds);
    repaint();
}

void EffectCard::putOutLight()
{
    greenEdge.stopTimer();
    repaint();
}

void EffectCard::paintOverChildren(juce::Graphics& g)
{
    using Role = DraggedEffect::Role;
    if (role != Role::canTake && role != Role::below && !greenEdge.isTimerRunning())
        return;
    const float thickness = greenEdge.isTimerRunning() ? 2 * look::size::outline : look::size::outline;
    const auto edge = getLocalBounds().toFloat().reduced(thickness / 2);
    if (role == Role::below) {
        g.setColour(look::colour::boxFill.withAlpha(0.9f));
        g.fillRoundedRectangle(edge, look::size::corner);
        g.setColour(look::colour::text);
        g.setFont(look::font::readout());
        g.drawFittedText(namesOfDragged, getLocalBounds(), juce::Justification::centred, 2);
    }
    g.setColour(look::colour::active);
    g.drawRoundedRectangle(edge, look::size::corner, thickness);
}

void EffectCard::paintPedal(juce::Graphics& g)
{
    if (pedal->shadow)
        pedal->shadow->draw(g, {});
    pedal->body.draw(g, {});
    for (const auto* each : controls)
        if (const auto* parts = each->partsOfPedal(); parts != nullptr && each->isVisible())
            parts->paintBelowScreen(g);
    if (pedal->neon && isSwitchedOn(shown) && g.clipRegionIntersects(pedal->neon->place))
        pedal->neon->lit.draw(g, pedal->neon->place.getPosition().toFloat(), sound.neon);
    if (g.clipRegionIntersects(pedal->screen)) {
        sound.pixels = grid::Pixels::under(*this, g);
        pedal->paintScreen(g, shown, sound);
    }
    if (g.clipRegionIntersects(pedal->light))
        drawLamp(g, *pedal, isSwitchedOn(shown));
    if (pedal->slideSwitch)
        drawLampApart(g, *pedal, isSwitchedOn(shown));
    if (!pedal->place.isEmpty()) {
        const auto title = titleNow();
        g.setFont(look::font::heading());
        drawOnPedal(g, pedal->lettersOfTitle(), shortName, title.place, juce::Justification::centredLeft);
        g.setFont(look::font::label());
        drawOnPedal(g, pedal->lettersOfTitle(), title.nameOfKind, title.kind, juce::Justification::centredLeft);
    }
    pedal->paintName(g);
    if (pedal->paintFrog != nullptr)
        pedal->paintFrog(g, sound);
    if (pedal->paintReadout != nullptr && g.clipRegionIntersects(pedal->readout))
        pedal->paintReadout(g, shown, sound);
    if (pedal->solo && g.clipRegionIntersects(pedal->solo->field.expanded(8)))
        pedal->pictureOf(*pedal->solo, solo.getToggleState()).draw(g, pedal->solo->face.getPosition());
    if (pedal->compare && g.clipRegionIntersects(pedal->compare->field.expanded(8)))
        pedal->pictureOf(*pedal->compare, compare.getToggleState()).draw(g, pedal->compare->face.getPosition());
}

void EffectCard::resized()
{
    plus.setBounds(getLocalBounds());
    if (pedal != nullptr) {
        on.setBounds(pedal->onField);
        takeOut.setBounds(pedal->remove);
        glass.setBounds(glass.placeOnPedal());
        pointsOfBands.picture().setBounds(pedal->screen);
        if (pedal->hatch)
            edit.setBounds(pedal->hatch->field);
        if (pedal->solo)
            solo.setBounds(pedal->solo->field);
        if (pedal->compare)
            compare.setBounds(pedal->compare->field);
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
