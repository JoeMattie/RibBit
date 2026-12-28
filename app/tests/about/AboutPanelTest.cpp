#include "../HiddenWindow.h"
#include "../Messages.h"
#include "app.h"

#include "about/AboutPanel.h"
#include "about/Build.h"
#include "shell/LargePanel.h"

#include <BuildInfo.h>
#include <doctest/doctest.h>

#if JUCE_MAC || JUCE_LINUX
#include <csignal>
#include <sys/resource.h>
#endif

using namespace iconsequence;

namespace {
juce::Label* findLabel(const juce::Component& parent)
{
    for (auto* child : parent.getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
            return label;
    return nullptr;
}

juce::ListBox* findList(const juce::Component& about)
{
    juce::ListBox* list = nullptr;
    for (auto* child : about.getChildren())
        if (auto* found = dynamic_cast<juce::ListBox*>(child))
            list = found;
    REQUIRE(list != nullptr);
    return list;
}

#if JUCE_MAC || JUCE_LINUX
struct FileSizeLimit
{
    rlimit previous{};
    void (*previousHandler)(int) = SIG_DFL;
    bool changed = false;

    bool limitTo(rlim_t bytes)
    {
        if (getrlimit(RLIMIT_FSIZE, &previous) != 0)
            return false;
        previousHandler = std::signal(SIGXFSZ, SIG_IGN);
        auto next = previous;
        next.rlim_cur = bytes;
        if (setrlimit(RLIMIT_FSIZE, &next) != 0)
        {
            std::signal(SIGXFSZ, previousHandler);
            return false;
        }
        changed = true;
        return true;
    }

    void restore()
    {
        if (! changed)
            return;
        changed = false;
        setrlimit(RLIMIT_FSIZE, &previous);
        std::signal(SIGXFSZ, previousHandler);
    }

    ~FileSizeLimit() { restore(); }
};
#endif
} // namespace

TEST_CASE("About says which version and commit this is, with room for all of it")
{
    auto content = std::make_unique<AboutPanel>();
    const auto& about = *content;
    LargePanel panel{"About", std::move(content)};
    panel.place(layout::areaBounds().panelTitle, layout::areaBounds().largePanel);

    const auto* build = findLabel(about);
    REQUIRE(build != nullptr);
    CHECK(build->getText() == describe({CONFIGURED_VERSION, buildinfo::commit, buildinfo::hasChanges}));

    const auto longest = describe({"10.10.10-test.99", "1234567890", true});
    const auto room = build->getBorderSize().subtractedFrom(build->getLocalBounds()).getWidth();
    CHECK(juce::GlyphArrangement::getStringWidth(build->getFont(), longest) < static_cast<float>(room));
    CHECK(about.getLocalBounds().contains(build->getBounds()));
    for (const auto* other : about.getChildren())
        CHECK((other == build || !other->getBounds().intersects(build->getBounds())));
}

TEST_CASE("in the text of About, each press of an arrow key scrolls by a line, and a frame shows the keyboard")
{
    AboutPanel about;
    about.setSize(layout::areaBounds().largePanel.getWidth(), layout::areaBounds().largePanel.getHeight());
    test::HiddenWindow window{about};
    auto& list = *findList(about);
    const auto lineAtTop = [&list] {
        test::deliverMessages();
        return list.getRowContainingPosition(1, 1);
    };
    const auto colourOfFrame = [&list] {
        return list.createComponentSnapshot(list.getLocalBounds()).getPixelAt(1, list.getHeight() / 2);
    };
    const auto press = [&window](int key) { return window.getPeer()->handleKeyPress(juce::KeyPress{key}); };

    CHECK(colourOfFrame() != look::colour::focus);
    list.grabKeyboardFocus();
    CHECK(colourOfFrame() == look::colour::focus);
    REQUIRE(lineAtTop() == 0);
    for (const int line : {1, 2, 3}) {
        press(juce::KeyPress::downKey);
        CHECK(lineAtTop() == line);
    }
    press(juce::KeyPress::upKey);
    CHECK(lineAtTop() == 2);
    press(juce::KeyPress::pageDownKey);
    CHECK(lineAtTop() > 10);
    press(juce::KeyPress::endKey);
    const auto last = lineAtTop();
    CHECK(press(juce::KeyPress::downKey)); // It does not go on to the grid.
    CHECK(lineAtTop() == last);
    press(juce::KeyPress::homeKey);
    CHECK(lineAtTop() == 0);
    juce::Component::unfocusAllComponents();
    CHECK(colourOfFrame() != look::colour::focus);
}

TEST_CASE("the texts in About call the app RibBit, and say that its name and its pictures are not under Apache-2.0")
{
    AboutPanel about;
    auto* list = findList(about);

    const auto textOf = [&](const juce::String& title) {
        for (auto* child : about.getChildren())
            if (auto* button = dynamic_cast<juce::TextButton*>(child);
                button != nullptr && button->getButtonText() == title)
                button->setToggleState(true, juce::sendNotificationSync);
        juce::StringArray rows;
        for (int row = 0; row < list->getListBoxModel()->getNumRows(); ++row)
            rows.add(list->getListBoxModel()->getNameForRow(row));
        return rows;
    };
    const auto notice = textOf("Notice");
    CHECK(notice[0] == "RibBit");
    CHECK(notice[1] == "Copyright 2026 Joe Mattie and the RibBit contributors");
    CHECK(notice.contains("This product includes software developed for the RibBit project."));
    CHECK(notice.joinIntoString(" ").contains(
        "Apache-2.0 covers only the code in this repository. The name RibBit, the frog and the RibBit logo are not "
        "covered by that licence. They belong to Joe Mattie. An unchanged copy of RibBit may carry them. A changed "
        "version needs its own name and its own picture."));
    CHECK(textOf("Other people's code").joinIntoString("\n").contains("RibBit contains code made by other people."));
}

TEST_CASE("a build is described in one way for people and in another for scripts")
{
    const Build build{.version = "0.1.0-test.2", .commit = "0123456789012345678901234567890123456789"};
    CHECK(describe(build) == "Version 0.1.0-test.2, commit 0123456");
    CHECK(describe({"1.0.0-test.1", "0123456789"}) == "Version 1.0.0-test.1, commit 0123456");
    CHECK(describe({"0.1.0", "unknown"}) == "Version 0.1.0, commit unknown");
    CHECK(describe({"0.1.0", "0123456789", true}) == "Version 0.1.0, commit 0123456 with changes");

    const juce::TemporaryFile file{".txt"};
    REQUIRE(save(build, file.getFile()).wasOk());
    CHECK(file.getFile().loadFileAsString() ==
          "version=0.1.0-test.2\ncommit=0123456789012345678901234567890123456789\nchanged=no\n");
    REQUIRE(save({"1.0.0", "0123456789", true}, file.getFile()).wasOk());
    CHECK(file.getFile().loadFileAsString() == "version=1.0.0\ncommit=0123456789\nchanged=yes\n");
    CHECK(save(build, file.getFile().getChildFile("not a folder/build.txt")).failed());
}

TEST_CASE("saving a build report refuses a folder in its place")
{
    juce::TemporaryFile folder{".folder"};
    REQUIRE(folder.getFile().createDirectory());

    CHECK(save({}, folder.getFile()).failed());
    CHECK(folder.getFile().isDirectory());
}

TEST_CASE("saving a build report fails when its folder is missing")
{
    const juce::TemporaryFile root{".txt"};
    const auto report = root.getFile().getChildFile("missing").getChildFile("build.txt");

    CHECK(save({}, report).failed());
    CHECK(!report.exists());
}

TEST_CASE("saving a build report keeps the old report when its folder cannot be written")
{
    juce::TemporaryFile folder{".folder"};
    REQUIRE(folder.getFile().createDirectory());
    const auto report = folder.getFile().getChildFile("build.txt");
    const Build oldBuild{.version = "0.1.0", .commit = "0123456789"};
    REQUIRE(save(oldBuild, report).wasOk());
    const auto oldText = report.loadFileAsString();

    struct RestorePermissions
    {
        juce::File folder;
        ~RestorePermissions() { folder.setReadOnly(false, true); }
    } restore{folder.getFile()};

    if (!folder.getFile().setReadOnly(true))
        return;

    const auto probe = folder.getFile().getChildFile("probe.txt");
    if (probe.create().wasOk())
    {
        probe.deleteFile();
        return;
    }

    const Build newBuild{.version = "1.0.0", .commit = "abcdef0123", .hasChanges = true};
    CHECK(save(newBuild, report).failed());
    CHECK(report.loadFileAsString() == oldText);
}

#if JUCE_MAC || JUCE_LINUX
TEST_CASE("saving a build report fails and keeps the old report when the file size limit cuts it short")
{
    const juce::TemporaryFile file{".txt"};
    const Build oldBuild{.version = "0.1.0", .commit = "0123456789"};
    REQUIRE(save(oldBuild, file.getFile()).wasOk());
    const auto oldText = file.getFile().loadFileAsString();

    FileSizeLimit limit;
    REQUIRE(limit.limitTo(12));
    const auto result = save({.version = "1.0.0", .commit = "abcdef0123"}, file.getFile());
    limit.restore();

    CHECK(result.failed());
    CHECK(file.getFile().loadFileAsString() == oldText);
}
#endif
