#include "../HiddenWindow.h"
#include "SynthRig.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;
using test::undoStepsIn;

namespace {
// Whether a field is open so many milliseconds from now, on a real clock. JUCE's timers can all be late on a busy
// computer, or a little early, but they always end in their order.
class FieldAfter final : private juce::Timer {
public:
    FieldAfter(const ControlTile& tile, int milliseconds) : watched(tile) { startTimer(milliseconds); }

    bool isOpen()
    {
        while (isTimerRunning())
            test::waitInRealTime(5);
        return wasOpen;
    }

private:
    void timerCallback() override
    {
        stopTimer();
        wasOpen = watched.isTyping();
    }

    const ControlTile& watched;
    bool wasOpen = false;
};
} // namespace

TEST_CASE("a tap types, but the first half of a double tap does not")
{
    SynthRig rig;
    rig.instrument.load(test::smallPresets()[1].sound); // Tune is -12.
    rig.openPage();
    auto* tile = rig.tile("tune");
    rig.instrument.set(tile->control(), 7);

    Pointer{*tile}.doubleTap();
    CHECK(rig.valueOf("tune") == -12);
    CHECK_FALSE(FieldAfter{*tile, 400}.isOpen());

    FieldAfter early{*tile, 250}; // Until 280 ms a second tap can still come.
    Pointer{*tile}.tap();
    FieldAfter late{*tile, 400};
    CHECK_FALSE(tile->isTyping());
    CHECK_FALSE(early.isOpen());
    CHECK(late.isOpen());
}

namespace {
// Tune is 7 and would go back to -12. The mouse clicks go the whole way through JUCE.
struct ClickedPage : SynthRig {
    explicit ClickedPage(double (*systemTime)() = [] { return 500.0; })
    {
        instrument.load(test::smallPresets()[1].sound);
        openPage();
        window = std::make_unique<test::HiddenWindow>(*page);
        tune = tile("tune");
        instrument.set(tune->control(), 7);
        settle();
        useSystemDoubleClickTime(systemTime);
    }
    ~ClickedPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    void clickTuneUntilFieldOpens()
    {
        window->click(*tune, start);
        REQUIRE(test::fieldOpens(*tune));
    }
    juce::TextEditor& field() { return test::find<juce::TextEditor>(*tune, tune->getTitle()); }

    static constexpr juce::int64 start = 1'000'000;
    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    std::unique_ptr<test::HiddenWindow> window;
    ControlTile* tune = nullptr;
};
} // namespace

TEST_CASE("a slow double click goes back to the preset within the double-click time of the system")
{
    struct Case {
        double (*systemTime)();
        int waited; // From press to press, in milliseconds.
        bool goesBack;
    };
    constexpr auto usual = [] { return 500.0; };
    constexpr auto quick = [] { return 250.0; };
    for (const auto& [systemTime, waited, goesBack] :
         {Case{usual, 200, true}, Case{usual, 300, true}, Case{usual, 350, true}, Case{usual, 400, true},
          Case{usual, 480, true}, Case{usual, 600, false}, Case{quick, 200, true}, Case{quick, 350, false},
          Case{quick, 600, false}}) {
        CAPTURE(systemTime());
        CAPTURE(waited);
        ClickedPage rig{systemTime};
        if (waited > 280)
            rig.clickTuneUntilFieldOpens();
        else
            rig.window->click(*rig.tune, rig.start);
        rig.window->click(*rig.tune, rig.start + waited);
        test::letTimeGoBy(400);
        CHECK(rig.valueOf("tune") == (goesBack ? -12 : 7));
        CHECK(rig.tune->isTyping() == !goesBack);
        CHECK(rig.tune->hasKeyboardFocus(true));
        CHECK(undoStepsIn(rig.app.editor) == (goesBack ? 3 : 2));
    }
}

TEST_CASE("a slow second click beside the open field goes back to the preset too")
{
    ClickedPage rig;
    const juce::Point<int> name{0, -rig.tune->getHeight() / 2 + 8};
    rig.window->click(*rig.tune, rig.start, name);
    REQUIRE(test::fieldOpens(*rig.tune));
    rig.window->click(*rig.tune, rig.start + 350, name);
    test::letTimeGoBy(400);
    CHECK(rig.valueOf("tune") == -12);
    CHECK_FALSE(rig.tune->isTyping());
}

TEST_CASE("a click into the field after typing is for the field")
{
    ClickedPage rig;
    juce::int64 waited = 200;
    SUBCASE("typed before the field was open")
    {
        rig.window->click(*rig.tune, rig.start);
        REQUIRE(rig.tune->keyPressed(juce::KeyPress{'5', {}, '5'}));
    }
    SUBCASE("typed in the open field")
    {
        rig.clickTuneUntilFieldOpens();
        rig.field().insertTextAtCaret("5");
        rig.settle();
        waited = 350;
    }
    REQUIRE(rig.tune->isTyping());
    rig.window->click(*rig.tune, rig.start + waited);
    test::letTimeGoBy(400);
    REQUIRE(rig.tune->isTyping());
    CHECK(rig.field().getText() == "5");
    CHECK(rig.valueOf("tune") == 7);
}

TEST_CASE("a click on another control in between ends a double click")
{
    ClickedPage rig;
    int time = 0;
    for (const auto* id : {"tune", "fade", "tune"})
        rig.window->click(*rig.tile(id), rig.start + 100 * time++);
    CHECK(rig.valueOf("tune") == 7);
    test::letTimeGoBy(400); // The tap on Fade must not close the field of Tune again.
    CHECK(test::fieldOpens(*rig.tune));
}

TEST_CASE("a second press that becomes a drag does not go back to the preset")
{
    ClickedPage rig;
    const juce::Point<int> above{0, -60};
    SUBCASE("before the field opens it turns the control")
    {
        rig.window->click(*rig.tune, rig.start);
        rig.window->press(*rig.tune, rig.start + 100);
        rig.window->press(*rig.tune, rig.start + 150, above);
        rig.window->release(*rig.tune, rig.start + 200, above);
        CHECK(rig.valueOf("tune") > 7);
    }
    SUBCASE("in the open field it marks text")
    {
        const juce::Point<int> right{20, 0};
        const juce::Point<int> left{-20, 0};
        rig.window->click(*rig.tune, rig.start, right);
        REQUIRE(test::fieldOpens(*rig.tune));
        rig.window->press(*rig.tune, rig.start + 350, right);
        CHECK(rig.valueOf("tune") == 7);
        rig.window->press(*rig.tune, rig.start + 400, left);
        rig.window->release(*rig.tune, rig.start + 450, left);
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.tune->isTyping());
        CHECK_FALSE(rig.field().getHighlightedRegion().isEmpty());
    }
    SUBCASE("in the open field when the movement arrives with the release only")
    {
        rig.clickTuneUntilFieldOpens();
        rig.window->press(*rig.tune, rig.start + 350);
        rig.window->release(*rig.tune, rig.start + 450, above);
        test::letTimeGoBy(400);
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.tune->isTyping());
    }
}

TEST_CASE("a double click in a field that was open for longer marks a word as usual")
{
    ClickedPage rig;
    rig.clickTuneUntilFieldOpens();
    rig.window->click(*rig.tune, rig.start + 2000);
    rig.window->click(*rig.tune, rig.start + 2200);
    CHECK(rig.tune->isTyping());
    CHECK(rig.valueOf("tune") == 7);
    CHECK_FALSE(rig.field().getHighlightedRegion().isEmpty());
}

TEST_CASE("typing while the second press is held keeps the field and the value")
{
    for (const auto& key : {juce::KeyPress{'5', {}, '5'}, juce::KeyPress{juce::KeyPress::leftKey}}) {
        CAPTURE(key.getKeyCode());
        ClickedPage rig;
        rig.window->press(*rig.tune, rig.start);
        rig.window->release(*rig.tune, rig.start + 80);
        REQUIRE(test::fieldOpens(*rig.tune));

        rig.window->press(*rig.tune, rig.start + 455);
        REQUIRE(test::typeKey(rig.field(), key));
        rig.window->release(*rig.tune, rig.start + 645);
        rig.settle();

        CHECK(rig.valueOf("tune") == 7);
        REQUIRE(rig.tune->isTyping());
        if (key.getTextCharacter() == '5')
            CHECK(rig.field().getText().contains("5"));
        else
            CHECK(rig.field().getText() == "+7 st");
    }
}

TEST_CASE("a third quick click after a slow double click changes nothing more")
{
    ClickedPage rig;
    rig.clickTuneUntilFieldOpens();
    rig.window->click(*rig.tune, rig.start + 350);
    REQUIRE(rig.valueOf("tune") == -12);
    rig.window->click(*rig.tune, rig.start + 550);
    test::letTimeGoBy(400);
    CHECK(rig.valueOf("tune") == -12);
    CHECK_FALSE(rig.tune->isTyping());
}

// The page loses clicks that follow another one and would press something else. The field is not something else.
namespace {
// The synth over the whole page. Clicks go the whole way through JUCE, in real time.
struct WholePage {
    WholePage()
    {
        juce::MouseEvent::setDoubleClickTimeout(600);
        window.setWantsKeyboardFocus(true); // As the real one does.
        test::press(page, "Instrument Edit");
        test::press(test::find<SoundList>(page, "Sounds"), "Edit");
        test::letTimeGoBy(20);
    }
    ~WholePage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    ControlTile& tile(const juce::String& title) { return test::find<ControlTile>(page, title); }
    double valueOf(const ControlTile& tile) const
    {
        const auto& stored = rig.app.editor.song().instruments.front().controls;
        const auto found = stored.find(std::string{tile.control().id});
        return found != stored.end() ? std::get<double>(found->second) : tile.control().defaultValue;
    }

    void change(ControlTile& tile)
    {
        const auto preset = valueOf(tile);
        REQUIRE(tile.keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
        test::letTimeGoBy(20);
        REQUIRE(valueOf(tile) != preset);
    }

    void clickTwice(ControlTile& tile, int waited)
    {
        const auto pressed = juce::Time::getMillisecondCounter();
        window.click(tile, time);
        if (waited > 300)
            REQUIRE(test::fieldOpens(tile));
        test::letTimeGoBy(waited - static_cast<int>(juce::Time::getMillisecondCounter() - pressed));
        window.click(tile, time + waited);
        test::letTimeGoBy(20);
        CHECK_FALSE(tile.isTyping());
    }

    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    juce::int64 time = 1'000'000;
    test::Rig rig;
    PageView page{rig.model};
    test::HiddenWindow window{page};
};
} // namespace

TEST_CASE("a slow double click on a number goes back to the preset in the whole window too")
{
    for (const int waited : {100, 280, 300, 320, 360, 450, 500}) {
        CAPTURE(waited);
        WholePage all;
        auto& tune = all.tile("Sound Tune");
        const auto preset = all.valueOf(tune);
        all.change(tune);
        all.clickTwice(tune, waited);
        CHECK(all.valueOf(tune) == preset);
    }
}

TEST_CASE("a slow double click goes back to the preset in the whole window too when another value was just clicked")
{
    for (const int waited : {300, 450}) {
        CAPTURE(waited);
        WholePage all;
        auto& attack = all.tile("Envelope Attack");
        const auto preset = all.valueOf(attack);
        all.change(attack);
        auto& tune = all.tile("Sound Tune");
        all.window.click(tune, all.time);
        REQUIRE(test::fieldOpens(tune));
        all.time += 5000;
        all.clickTwice(attack, waited);
        CHECK(all.valueOf(attack) == preset);
    }
}
