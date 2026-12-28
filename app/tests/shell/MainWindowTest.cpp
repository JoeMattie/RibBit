#include "../Messages.h"
#include "about/Build.h"

#include <doctest/doctest.h>

#include <array>

using namespace iconsequence;

// The windows are never shown, so the tests do not get in anyone's way.
TEST_CASE("the title of the window is the name of the app and the version that About shows")
{
    const MainWindow window{std::make_unique<juce::Component>()};
    const juce::String name = "RibBit ", title = window.getName();
    CAPTURE(title);
    REQUIRE(title.startsWith(name));
    const auto version = title.substring(name.length());
    CHECK(version.isNotEmpty());
    CHECK(describe(thisBuild()).startsWith("Version " + version + ","));
}

#if JUCE_WINDOWS
TEST_CASE("Windows has the title that the page asks for")
{
    const MainWindow window{std::make_unique<juce::Component>()};
    REQUIRE(window.getPeer() != nullptr);
    std::array<wchar_t, 100> shown{};
    GetWindowTextW(static_cast<HWND>(window.getWindowHandle()), shown.data(), static_cast<int>(shown.size()));
    CHECK(juce::String(shown.data()) == window.getName());
}
#endif

TEST_CASE("several fingers on a touch screen come through, or only one key could be held")
{
    const MainWindow window{std::make_unique<juce::Component>()};
    REQUIRE(window.getPeer() != nullptr);
    CHECK(window.isUsingWindowsMultiTouch());
#if JUCE_WINDOWS
    CHECK(window.getPeer()->canWindowsUseMultiTouch());
#endif
}

TEST_CASE("the window takes the keyboard itself, or nobody would hear that another window comes in front")
{
    const MainWindow window{std::make_unique<juce::Component>()};
    CHECK(window.getWantsKeyboardFocus());
}

TEST_CASE("the page fills its window, whatever the title bar takes")
{
    auto content = std::make_unique<juce::Component>();
    content->setSize(layout::pageWidth, layout::pageHeight);
    const auto& page = *content;
    MainWindow window{std::move(content)};
    REQUIRE(window.getPeer() != nullptr);
    REQUIRE(window.getPeer()->getFrameSize().getTop() > 0);

    const auto fills = [&page] {
        return std::abs(page.getWidth() * layout::pageHeight - page.getHeight() * layout::pageWidth) <=
               layout::pageWidth;
    };
    CHECK(fills());

    // What the system does when it shows, moves or resizes the window.
    window.setBoundsConstrained(window.getBounds());
    CAPTURE(page.getWidth());
    CAPTURE(page.getHeight());
    CHECK(fills());

    window.setBoundsConstrained(window.getBounds().withSize(1000, 700));
    CHECK(fills());
}
