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

// Puts other screens in the place of the real ones. The first one is the main one.
class OtherScreens {
public:
    struct Screen {
        juce::Rectangle<int> all, room; // With and without the taskbar or the Dock.
    };

    OtherScreens(std::initializer_list<Screen> screens)
    {
        list.clear();
        for (const auto& screen : screens) {
            juce::Displays::Display display;
            display.isMain = list.isEmpty();
            display.logicalBounds = screen.all.toFloat();
            display.userBounds = screen.room.toFloat();
            display.physicalBounds = screen.all;
            display.scale = 1;
            display.dpi = 96;
            list.add(display);
        }
    }
    ~OtherScreens() { list = real; }
    OtherScreens(const OtherScreens&) = delete;
    OtherScreens& operator=(const OtherScreens&) = delete;

private:
    juce::Array<juce::Displays::Display>& list =
        const_cast<juce::Displays&>(juce::Desktop::getInstance().getDisplays()).displays;
    const juce::Array<juce::Displays::Display> real = list;
};

// The window with its title bar.
juce::Rectangle<int> wholeWindow(const MainWindow& window)
{
    return window.getPeer()->getFrameSize().addedTo(window.getBounds());
}

struct Edges {
    bool top = false, left = false, bottom = false, right = false;
};

const std::vector<Edges> edgesAndCorners{
    {.top = true},
    {.left = true},
    {.bottom = true},
    {.right = true},
    {.top = true, .left = true},
    {.top = true, .right = true},
    {.left = true, .bottom = true},
    {.bottom = true, .right = true},
};

// What becomes of the window when somebody pulls these edges outwards by so many pixels, or inwards by fewer than 0.
juce::Rectangle<int> pulled(MainWindow& window, Edges edges, int pixelsAcross, int pixelsUpOrDown)
{
    const auto old = wholeWindow(window);
    auto wanted = old;
    if (edges.top)
        wanted.setTop(old.getY() - pixelsUpOrDown);
    if (edges.left)
        wanted.setLeft(old.getX() - pixelsAcross);
    if (edges.bottom)
        wanted.setBottom(old.getBottom() + pixelsUpOrDown);
    if (edges.right)
        wanted.setRight(old.getRight() + pixelsAcross);
    window.getConstrainer()->checkBounds(wanted, old, juce::Desktop::getInstance().getDisplays().getTotalBounds(true),
                                         edges.top, edges.left, edges.bottom, edges.right);
    return wanted;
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

TEST_CASE("the window opens in the free part of the main screen")
{
    const juce::Rectangle<int> room{0, 40, 1200, 700};
    const OtherScreens screens{{{0, 0, 1300, 900}, room}, {{1300, 0, 2560, 1440}, {1300, 0, 2560, 1400}}};
    const MainWindow window{std::make_unique<juce::Component>()};
    CHECK(room.contains(wholeWindow(window)));
    CHECK(window.getBounds() == windowSize::atStart(room, window.getPeer()->getFrameSize()));
}

TEST_CASE("the free part of the screen that the window is on decides how small it may get")
{
    const juce::Rectangle<int> smallRoom{2560, 0, 1100, 520};
    const OtherScreens screens{{{0, 0, 2560, 1440}, {0, 0, 2560, 1400}}, {{2560, 0, 1100, 620}, smallRoom}};
    MainWindow window{std::make_unique<juce::Component>()};
    REQUIRE(sizeOf(window.getBounds()) == juce::Point{1280, 800});
    const auto smallestAt = [&](juce::Point<int> place) {
        window.setBounds(juce::Rectangle{1280, 800}.withPosition(place));
        window.setBoundsConstrained(window.getBounds().withSize(100, 100));
        return sizeOf(window.getBounds());
    };
    const auto onSmallScreen = windowSize::smallest(smallRoom, window.getPeer()->getFrameSize());
    REQUIRE(onSmallScreen.x < 960);
    CHECK(smallestAt({200, 100}) == juce::Point{960, 600});
    CHECK(smallestAt({2580, 40}) == onSmallScreen);
}

TEST_CASE("a window that opened on a very small screen does not jump when somebody pulls it on a larger one")
{
    const OtherScreens screens{{{0, 0, 910, 512}, {0, 0, 910, 472}}, {{910, 0, 2560, 1440}, {910, 0, 2560, 1400}}};
    MainWindow window{std::make_unique<juce::Component>()};
    const auto small = sizeOf(window.getBounds());
    REQUIRE(small.x < 960);
    window.setBounds(juce::Rectangle{small.x, small.y}.withPosition(1400, 50));

    const auto old = wholeWindow(window);
    for (const auto& edges : edgesAndCorners) {
        for (const int pixels : {-30, -1, 0, 1, 10, 30}) {
            CAPTURE(edges.top);
            CAPTURE(edges.left);
            CAPTURE(edges.bottom);
            CAPTURE(edges.right);
            CAPTURE(pixels);
            const auto now = pulled(window, edges, pixels, pixels);
            const int most = juce::jmax(0, pixels) * 2 + 1; // The other direction follows, because the shape stays.
            CHECK(now.getWidth() >= old.getWidth());
            CHECK(now.getWidth() <= old.getWidth() + most);
            CHECK(now.getHeight() >= old.getHeight());
            CHECK(now.getHeight() <= old.getHeight() + most);
            CHECK(now.getY() >= old.getY() - most);
        }
    }

    window.setBounds(juce::Rectangle{1040, 650}.withPosition(1400, 50));
    window.setBoundsConstrained(window.getBounds().withSize(100, 100));
    CHECK(sizeOf(window.getBounds()) == juce::Point{960, 600}); // From there on, everything is as usual.
}

TEST_CASE("a window that opened on a very small screen keeps its title bar on the larger one that it is moved to")
{
    const OtherScreens screens{{{0, 0, 910, 512}, {0, 0, 910, 472}}, {{910, 0, 2560, 1440}, {910, 25, 2560, 1375}}};
    MainWindow window{std::make_unique<juce::Component>()};
    const auto opened = wholeWindow(window);
    REQUIRE(window.getWidth() < 960);

    for (const int y : {25, 26, 75, 400}) {
        CAPTURE(y);
        auto moved = opened.withPosition(1400, y);
        window.getConstrainer()->checkBounds(moved, opened, {0, 0, 3470, 1440}, false, false, false, false);
        CHECK(moved == opened.withPosition(1400, y));
        window.setBounds(window.getPeer()->getFrameSize().subtractedFrom(moved));

        for (const auto& edges : edgesAndCorners)
            for (const int across : {-30, 0, 1, 30, 400, 1300})
                for (const int up : {-30, 0, 1, 50, 375}) {
                    if (edges.top && y - up < 25)
                        continue; // The mouse cannot leave the screen either.
                    CAPTURE(edges.top);
                    CAPTURE(edges.left);
                    CAPTURE(edges.right);
                    CAPTURE(across);
                    CAPTURE(up);
                    // The system takes the size only. It leaves the edge alone that nobody pulls.
                    const int height = pulled(window, edges, across, up).getHeight();
                    CHECK((edges.top ? moved.getBottom() - height : y) >= 25);
                    CHECK(height >= moved.getHeight());
                }
    }
}

TEST_CASE("a small window across two screens keeps its size while somebody pulls an edge to and fro")
{
    const OtherScreens screens{{{0, 0, 910, 512}, {0, 0, 910, 472}}, {{910, 0, 2560, 1440}, {910, 0, 2560, 1400}}};
    MainWindow window{std::make_unique<juce::Component>()};
    const auto small = sizeOf(window.getBounds());
    for (int x = 910 - small.x; x <= 910; x += 7) {
        CAPTURE(x);
        window.setBounds(juce::Rectangle{small.x, small.y}.withPosition(x, 40));
        for (const int pixels : {1, -1, 2, -2}) {
            const auto now = pulled(window, {.left = true}, pixels, 0);
            CHECK(std::abs(now.getWidth() - wholeWindow(window).getWidth()) <= 2);
        }
    }
}

TEST_CASE("the limit is never larger than the window, and otherwise that of the screen")
{
    for (const auto& frame : {onWindows, onMac})
        for (const juce::Rectangle<int> screen : {juce::Rectangle{0, 0, 910, 472}, {0, 0, 2560, 1400}}) {
            const auto usual = windowSize::smallest(screen, frame);
            for (int width = 100; width <= 1300; ++width) {
                const juce::Rectangle page{width, juce::roundToInt(width / 1.6)};
                const auto smallest = windowSize::smallest(screen, frame, page);
                const bool isRight = smallest.x <= page.getWidth() && smallest.y <= page.getHeight() &&
                                     smallest.x > juce::jmin(usual.x, page.getWidth()) - 16 && smallest.x <= usual.x &&
                                     hasShapeOfPage(smallest) && (page.getWidth() < usual.x + 1 || smallest == usual);
                if (!isRight)
                    FAIL_CHECK(page.toString(), " on ", screen.toString(), " gives ", smallest.toString());
            }
        }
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
