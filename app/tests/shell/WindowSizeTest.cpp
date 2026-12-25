#include "app.h"

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

using namespace iconsequence;

namespace {
struct Screen {
    const char* name;
    juce::Rectangle<int> room; // Without the taskbar or the Dock.
    juce::Point<int> smallest, atStart;
};

const juce::BorderSize<int> onWindows{31, 8, 8, 8};
const juce::BorderSize<int> onMac{28, 0, 0, 0};

juce::Point<int> sizeOf(juce::Rectangle<int> area)
{
    return {area.getWidth(), area.getHeight()};
}

bool hasShapeOfPage(juce::Point<int> size)
{
    return size.x * layout::pageHeight == size.y * layout::pageWidth;
}

// Where everything on the page is, as a share of its width and height.
void addShares(std::vector<juce::Rectangle<float>>& shares, const juce::Component& page, const juce::Component& parent)
{
    for (const auto* part : parent.getChildren()) {
        const auto place = page.getLocalArea(part, part->getLocalBounds().toFloat());
        const auto width = static_cast<float>(page.getWidth());
        const auto height = static_cast<float>(page.getHeight());
        shares.emplace_back(place.getX() / width, place.getY() / height, place.getWidth() / width,
                            place.getHeight() / height);
        addShares(shares, page, *part);
    }
}

std::vector<juce::Rectangle<float>> sharesOfPage(const juce::Component& page)
{
    std::vector<juce::Rectangle<float>> shares;
    addShares(shares, page, page);
    return shares;
}
} // namespace

TEST_CASE("the window opens on the screen as a whole, and 960 x 600 is the smallest where there is room for it")
{
    const auto frame = onWindows;
    for (const auto& [name, room, smallest, atStart] :
         {Screen{"a large screen", {0, 0, 2560, 1400}, {960, 600}, {1280, 800}},
          Screen{"a full HD screen", {0, 0, 1920, 1040}, {960, 600}, {1280, 800}},
          Screen{"a full HD laptop with text at 150%", {0, 0, 1280, 680}, {960, 600}, {960, 600}},
          Screen{"the same with the taskbar at the left", {60, 0, 1220, 720}, {960, 600}, {992, 620}},
          Screen{"exactly enough", {0, 0, 976, 639}, {960, 600}, {960, 600}},
          Screen{"one row too low", {0, 0, 976, 638}, {952, 595}, {952, 595}},
          Screen{"one column too narrow", {0, 0, 975, 639}, {952, 595}, {952, 595}},
          Screen{"a full HD laptop with text at 175%", {0, 0, 1097, 577}, {856, 535}, {856, 535}},
          Screen{"a small laptop with text at 150%", {0, 0, 910, 472}, {688, 430}, {688, 430}},
          Screen{"a second screen above and to the left", {-1366, -900, 1366, 728}, {960, 600}, {1008, 630}}}) {
        CAPTURE(name);
        const auto page = windowSize::atStart(room, frame);
        CHECK(windowSize::smallest(room, frame) == smallest);
        CHECK(sizeOf(page) == atStart);
        CHECK(room.contains(frame.addedTo(page)));
        CHECK(hasShapeOfPage(smallest));
        CHECK(hasShapeOfPage(atStart));
    }
}

TEST_CASE("the window is never smaller at the start than it may be, and always on the screen, whatever its size")
{
    for (const auto& frame : {onWindows, onMac}) {
        for (int width = 300; width <= 1700; width += 7) {
            for (int height = 200; height <= 1100; height += 9) {
                const juce::Rectangle<int> screen{-40, 25, width, height};
                const auto page = windowSize::atStart(screen, frame);
                const auto smallest = windowSize::smallest(screen, frame);
                const bool isRight = page.getWidth() >= smallest.x && page.getWidth() <= layout::pageWidth &&
                                     hasShapeOfPage(sizeOf(page)) && screen.contains(frame.addedTo(page));
                if (!isRight)
                    FAIL_CHECK(screen.toString(), " gives ", page.toString());
            }
        }
    }
}

TEST_CASE("somebody makes the window as small as they can: it stops at the smallest size and keeps its shape")
{
    MainWindow window{std::make_unique<juce::Component>()};
    REQUIRE(window.getPeer() != nullptr);
    const auto frame = window.getPeer()->getFrameSize();
    const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    REQUIRE(screen != nullptr);
    const auto room = screen->userBounds.getLargestIntegerWithin();
    CHECK(room.contains(frame.addedTo(window.getBounds())));

    const auto smallest = windowSize::smallest(room, frame);
    window.setBoundsConstrained(window.getBounds().withSize(100, 100));
    CHECK(sizeOf(window.getBounds()) == smallest);
    window.setBoundsConstrained(window.getBounds().withSize(768, 480));
    CHECK(sizeOf(window.getBounds()) == smallest);

    // What the system asks while somebody drags the lower right corner.
    auto dragged = frame.addedTo(window.getBounds()).withSize(300, 300);
    window.getConstrainer()->checkBounds(dragged, frame.addedTo(window.getBounds()), room, false, false, true, true);
    CHECK(sizeOf(frame.subtractedFrom(dragged)) == smallest);
}

TEST_CASE("on a screen without the room for 960 x 600, the page shrinks as a whole")
{
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView page{model};
    page.setSize(1280, 800);
    const auto usual = sharesOfPage(page);
    REQUIRE(usual.size() > 100);

    const auto size = windowSize::smallest({0, 0, 910, 472}, onWindows);
    page.setSize(size.x, size.y);
    const auto small = sharesOfPage(page);
    REQUIRE(small.size() == usual.size());
    for (size_t i = 0; i < usual.size(); ++i) {
        CAPTURE(i);
        constexpr float rounding = 1.5f / 430; // Some parts lie on whole pixels.
        CHECK(std::abs(small[i].getX() - usual[i].getX()) < rounding);
        CHECK(std::abs(small[i].getY() - usual[i].getY()) < rounding);
        CHECK(std::abs(small[i].getRight() - usual[i].getRight()) < rounding);
        CHECK(std::abs(small[i].getBottom() - usual[i].getBottom()) < rounding);
    }
}
