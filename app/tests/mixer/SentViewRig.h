#pragma once

#include "../HiddenWindow.h"
#include "EqRig.h"
#include "PurpleEdge.h"
#include "core/edit/AutomationCommands.h"

namespace iconsequence::test {

inline juce::Image drawn(juce::Component& picture)
{
    return picture.createComponentSnapshot(picture.getLocalBounds());
}

// Null while no large view with such a picture is open.
template <typename Picture>
Picture* pictureIfOpenIn(MixerRig& rig)
{
    for (auto* child : rig.board().getChildren())
        if (auto* found = dynamic_cast<Picture*>(child))
            return found;
    return nullptr;
}

template <typename Picture>
Picture& pictureIn(MixerRig& rig)
{
    REQUIRE(pictureIfOpenIn<Picture>(rig) != nullptr);
    return *pictureIfOpenIn<Picture>(rig);
}

// The mixer with one effect in FX 4 that tracks send to. Its large view shows a picture of this kind.
template <typename Picture>
struct SentViewRig : MixerRig {
    using Kind = typename Picture::Kind;
    static constexpr SlotPosition slot{5, 0};

    SentViewRig() { change(Kind{}); } // Nothing is open yet.
    explicit SentViewRig(const Kind& effect) : SentViewRig()
    {
        change(effect);
        open();
    }
    // An automation note is selected, too.
    SentViewRig(const Kind& effect, const ControlChanges& inNote, bool isArmed) : SentViewRig()
    {
        change(effect);
        app.workspace.showSide(PatternSide::automation);
        REQUIRE(app.workspace.change(setAutomationNote(app.workspace.shownPlace(), slot, {.changes = inNote})));
        deliverChanges();
        app.workspace.tapSlot(slot);
        app.workspace.setArmed(isArmed);
        REQUIRE(app.workspace.isArmed() == isArmed);
        open();
        before = app.editor.song();
    }

    Kind effect() const { return std::get<Kind>(app.editor.song().effects[3]); }
    ControlChanges changes() const { return app.workspace.shownAutomation().at(slot).changes; }
    void change(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(3, effect)));
        deliverChanges();
    }
    void undo()
    {
        app.workspace.undo();
        deliverChanges();
    }
    void open() // The same button closes it.
    {
        find(*panel, "Edit FX 4").onClick();
        deliverChanges();
    }

    Picture* pictureIfOpen() { return pictureIfOpenIn<Picture>(*this); }
    Picture& picture() { return pictureIn<Picture>(*this); }
    juce::Point<float> at(typename Picture::Point point) { return picture().placeOf(point); }
    bool isRingAt(typename Picture::Point point) // That of the keyboard.
    {
        const auto place = (at(point) - juce::Point{14.0f, 0.0f}).toInt();
        return isNear(drawn(picture()).getPixelAt(place.x, place.y), look::colour::focus);
    }

    Song before; // With the note.
};

inline std::vector<std::string> namesIn(const ControlChanges& changes)
{
    std::vector<std::string> names;
    for (const auto& [name, value] : changes)
        names.push_back(name);
    return names;
}

inline bool isSameIn(juce::Rectangle<int> pixels, const juce::Image& one, const juce::Image& other)
{
    for (int y = pixels.getY(); y < pixels.getBottom(); ++y)
        for (int x = pixels.getX(); x < pixels.getRight(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

} // namespace iconsequence::test
