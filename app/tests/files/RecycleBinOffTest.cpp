#include "FileToDelete.h"

// Only for Windows. It switches recycling off for the drive, as a person can in the properties of the Recycle Bin.
// So it runs only on a computer of GitHub, which is thrown away afterwards. Windows may ask for the setting once for
// each program, so this test has a run of its own.

using namespace iconsequence;
using test::FileToDelete;

namespace {
class RecyclingOff {
public:
    explicit RecyclingOff(const juce::String& drive) : settings(settingsOf(drive))
    {
        REQUIRE(juce::WindowsRegistry::setValue(settings + "MaxCapacity", juce::uint32{1000}));
        REQUIRE(juce::WindowsRegistry::setValue(settings + "NukeOnDelete", juce::uint32{1}));
    }
    ~RecyclingOff() { juce::WindowsRegistry::setValue(settings + "NukeOnDelete", juce::uint32{0}); }
    RecyclingOff(const RecyclingOff&) = delete;
    RecyclingOff& operator=(const RecyclingOff&) = delete;

private:
    static juce::String settingsOf(const juce::String& drive)
    {
        juce::ChildProcess mountvol; // Answers with \\?\Volume{...}\.
        REQUIRE(mountvol.start(juce::StringArray{"mountvol", drive, "/L"}));
        const auto volume = mountvol.readAllProcessOutput().fromFirstOccurrenceOf("{", true, false);
        REQUIRE(volume.containsChar('}'));
        return "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\BitBucket\\Volume\\" +
               volume.upToFirstOccurrenceOf("}", true, false) + "\\";
    }

    const juce::String settings;
};
} // namespace

TEST_CASE("a song is not deleted when recycling is switched off, and the app says so")
{
    if (juce::SystemStats::getEnvironmentVariable("GITHUB_ACTIONS", {}).isEmpty()) {
        MESSAGE("Not tested, because it changes a setting of Windows");
        return;
    }
    const FileToDelete lost;
    const FileToDelete kept;
    const RecyclingOff setting{lost.drive()};
    REQUIRE(lost.file.moveToTrash());
    REQUIRE_FALSE(lost.file.exists());
    REQUIRE(lost.inTheBin().isEmpty()); // So this is what Windows does by itself now.

    test::DeskRig rig;
    rig.realRecycleBin = SongFiles::ofThisUser().moveToRecycleBin;
    rig.desk.deleteSong(kept.file);
    rig.answer("Delete");
    CHECK(rig.asked().contains("was not deleted"));
    CHECK(rig.askedText().contains("The file is still there."));
    CHECK(kept.isThere());
}
