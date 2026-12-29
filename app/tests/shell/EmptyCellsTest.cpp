// The empty cells of the Note Grid look like those of the Pattern Grid, in every skin.

#include "PageWithButtons.h"
#include "core/edit/SongCommands.h"
#include "look/Skins.h"
#include "songs/ColumnBox.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
using Pixels = juce::Image::BitmapData;

// The only colour in this part of the page, or nothing when there are more, such as that of an outline.
std::optional<juce::Colour> onlyColourIn(const Pixels& page, juce::Rectangle<int> area)
{
    const auto first = page.getPixelColour(area.getX(), area.getY());
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (page.getPixelColour(x, y) != first)
                return std::nullopt;
    return first;
}

struct BothGrids : PageWithButtons {
    ~BothGrids() { look::changeSkin({}); }

    // The colour of an empty cell without its round corners. The places where it could have an outline count.
    std::optional<juce::Colour> colourOfCell(const Pixels& pixels, const juce::Component& holder,
                                             juce::Rectangle<float> cell) const
    {
        const auto inPage = page.getLocalArea(&holder, cell).toNearestInt();
        const auto across = onlyColourIn(pixels, inPage.reduced(2, 6));
        const auto down = onlyColourIn(pixels, inPage.reduced(6, 2));
        return across == down ? across : std::nullopt;
    }

    static bool isNear(std::optional<juce::Colour> one, juce::Colour other)
    {
        constexpr int fromRounding = 1;
        return one && std::abs(one->getRed() - other.getRed()) <= fromRounding &&
               std::abs(one->getGreen() - other.getGreen()) <= fromRounding &&
               std::abs(one->getBlue() - other.getBlue()) <= fromRounding;
    }

    // Those of the silent tracks are at half strength over the panel.
    void checkEmptyCells()
    {
        const auto picture = page.createComponentSnapshot(page.getLocalBounds());
        const Pixels pixels{picture, Pixels::readOnly};
        const std::array shades{look::colour::slotBright, look::colour::slotDark};
        std::array<int, 2> inPatternGrid{}, inNoteGrid{};
        for (const auto* box : all<songs::SlotBox>())
            if (const auto& face = box->face(); box->isShowing() && !face.number && face.slot.place < 8) {
                CAPTURE(box->getTitle());
                const auto shade = static_cast<size_t>(face.slot.place / 4);
                CHECK(colourOfCell(pixels, *box, box->getLocalBounds().toFloat()) == shades.at(shade));
                ++inPatternGrid.at(shade);
            }
        for (int track = firstEmptyTrack; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step) {
                CAPTURE(track);
                CAPTURE(step);
                const auto shade = static_cast<size_t>(step / stepsPerBeat % 2);
                const auto isSilent = app.editor.song().tracks.at(static_cast<size_t>(track)).mute;
                const auto expected = shades.at(shade).interpolatedWith(look::colour::panel, isSilent ? 0.5f : 0.0f);
                CHECK(isNear(colourOfCell(pixels, grid, grid.slotPlaces().slot({track, step})), expected));
                ++inNoteGrid.at(shade);
            }
        CHECK(std::ranges::min(inPatternGrid) >= rowCount);
        CHECK(std::ranges::min(inNoteGrid) == (trackCount - firstEmptyTrack) * stepCount / 2);
    }

    static constexpr int firstEmptyTrack = 6; // The notes are above, and the frame of the cursor around one of them.
};
} // namespace

TEST_CASE("the empty cells of both grids have the same two shades, in every skin, also where a silent track fades")
{
    BothGrids rig;
    REQUIRE(rig.workspace.change(setMuted(7, true)));
    REQUIRE(rig.workspace.change(setMuted(12, true)));
    rig.deliverChanges();
    rig.checkEmptyCells();

    auto skins = look::readyMadeSkins();
    const auto own = [](const char* madeFrom, juce::uint32 panels, juce::uint32 buttons, juce::uint32 words) {
        return look::NamedSkin{juce::String{"Own, from "} + madeFrom,
                               look::skinOf({.madeFrom = madeFrom,
                                             .panels = juce::Colour{panels},
                                             .buttons = juce::Colour{buttons},
                                             .words = juce::Colour{words}})};
    };
    skins.push_back(own("RibBit", 0xff10241c, 0xff2c5a48, 0xffffd27a));
    skins.push_back(own("RibBit", 0xfff1efe8, 0xffd9d7cf, 0xff15120d));
    skins.push_back(own("Daylight", 0xff20242c, 0xff3a4250, 0xfff4f1ea));
    for (const auto& [name, skin] : skins) {
        CAPTURE(name);
        look::changeSkin(skin, rig.window); // With the page open, as when somebody chooses one.
        deliverMessages();
        rig.checkEmptyCells();
    }
}
