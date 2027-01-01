#include "app.h"
#include "song.h"
#if __has_include("export.h")
#include "export.h"
#endif
#include "browser/Browser.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"

namespace iconsequence {
namespace {
enum class Request { none, open, download };
Request request = Request::none;
std::string bytes;
std::string filename;
std::weak_ptr<const Song> beforeOpen;
int shown = 0;

void pickFile()
{
    auto& context = desktopContext();
    beforeOpen = context.editor.snapshot();
    shown = context.workspace.songsShown();
    request = Request::open;
}

void askToOpen()
{
    auto& desk = desktopContext().desk;
    if (!desk.hasUnsavedChanges())
        return pickFile();
    desk.ask({.title = "Open another song?",
              .text = "Opening a file will replace your unsaved changes to " + desk.title() + ".",
              .answers = {{"Open", true}, {"Cancel"}}, .escape = 1},
             {pickFile});
}

void download()
{
    request = Request::download;
}

#if __has_include("export.h")
void chooseDownload()
{
    desktopContext().desk.ask({.title = "Download", .text = "Choose what to download.",
                               .answers = {{"Project"}, {"Export"}, {"Cancel"}}, .escape = 2},
                              {download, offerExport});
}
#else
constexpr auto chooseDownload = download;
#endif

const SoundRules& rules()
{
    static const auto value = soundRulesOf(controlTable());
    return value;
}
} // namespace

void offerSongFiles()
{
    desktopContext().desk.ask({.title = "Song", .text = "Open a .rib file or download a copy of this song.",
                               .answers = {{"Open"}, {"Download"}, {"Cancel"}}, .escape = 2},
                              {askToOpen, chooseDownload});
}

extern "C" {
[[clang::export_name("songRequest")]] int songRequest()
{
    return static_cast<int>(std::exchange(request, Request::none));
}

[[clang::export_name("songUnchanged")]] int songUnchanged()
{
    auto& context = desktopContext();
    return shown == context.workspace.songsShown() && beforeOpen.lock() == context.editor.snapshot()
           && context.desk.canChangeSongs();
}

[[clang::export_name("songName")]] const char* songName()
{
    filename = juce::File::createLegalFileName(desktopContext().desk.title()).toStdString();
    return filename.c_str();
}

[[clang::export_name("songFailure")]] void songFailure(int reading)
{
    desktopContext().desk.ask({.title = reading ? "Could not open the song." : "Could not download the song.",
                               .text = reading ? "Choose a valid .rib file up to 8 MiB. Your song is unchanged."
                                               : "Your song is still open. Try downloading again.",
                               .answers = {{"OK"}}}, {});
}

[[clang::export_name("songBytes")]] const char* songBytes()
{
    auto& context = desktopContext();
    auto song = context.editor.snapshot();
    if (context.desk.asWritten)
        song = context.desk.asWritten(song);
    auto result = songToText(*song, rules());
    if (!result) {
        bytes.clear();
        return nullptr;
    }
    bytes = std::move(result).value();
    return bytes.data();
}

[[clang::export_name("songSize")]] size_t songSize()
{
    return bytes.size();
}

[[clang::export_name("loadSong")]] int loadSong(const char* data, size_t size)
{
    auto opened = songFromText({data, size}, rules());
    if (!opened)
        return 0;
    auto& context = desktopContext();
    auto [song, report] = std::move(opened).value();
    if (!context.workspace.openSong(std::move(song)))
        return 0;
    context.workspace.setWriting(false);
    if (questions::hasSomethingToSay(report))
        context.desk.ask(questions::openedWithReport(context.desk.title(), report), {});
    return 1;
}
}
} // namespace iconsequence
