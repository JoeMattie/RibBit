#include "app.h"

#include <doctest/doctest.h>

using namespace iconsequence;

// The window is never shown, so the test does not get in anyone's way.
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
