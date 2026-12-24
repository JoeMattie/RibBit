#include "app.h"

#include <doctest/doctest.h>

#include <limits>

using namespace iconsequence;

namespace {

// Other tests go by JUCE's time too, so it is put back.
class KeptTime {
public:
    ~KeptTime() { juce::MouseEvent::setDoubleClickTimeout(before); }

private:
    const int before = juce::MouseEvent::getDoubleClickTimeout();
};

int timeAfter(double (*answer)())
{
    useSystemDoubleClickTime(answer);
    return juce::MouseEvent::getDoubleClickTimeout();
}

} // namespace

TEST_CASE("the double-click time of the system reaches JUCE")
{
    const KeptTime kept;
    CHECK(timeAfter([] { return 500.0; }) == 500);
    CHECK(timeAfter([] { return 899.6; }) == 900);
    CHECK(timeAfter([] { return 200.0; }) == 200);
}

TEST_CASE("a double-click time that makes no sense counts as 400 ms")
{
    const KeptTime kept;
    juce::MouseEvent::setDoubleClickTimeout(500);
    CHECK(timeAfter([] { return 0.0; }) == 400);
    CHECK(timeAfter([] { return -500.0; }) == 400);
    CHECK(timeAfter([] { return 1.0e12; }) == 400);
    CHECK(timeAfter([] { return std::numeric_limits<double>::quiet_NaN(); }) == 400);
}

TEST_CASE("this system gives a double-click time that makes sense")
{
    const auto time = systemDoubleClickTime();
    CAPTURE(time);
    CHECK(time >= 100.0);
    CHECK(time <= 5000.0);
}

TEST_CASE("the window takes the double-click time when it opens and whenever it becomes active")
{
    const KeptTime kept;
    useSystemDoubleClickTime();
    const auto expected = juce::MouseEvent::getDoubleClickTimeout();
    constexpr int another = 1234;

    juce::MouseEvent::setDoubleClickTimeout(another);
    MainWindow window{std::make_unique<juce::Component>()};
    CHECK(juce::MouseEvent::getDoubleClickTimeout() == expected);

    juce::MouseEvent::setDoubleClickTimeout(another);
    window.activeWindowStatusChanged();
    CHECK(juce::MouseEvent::getDoubleClickTimeout() == expected);
}
