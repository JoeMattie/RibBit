#include "app.h"
#include "browser/Browser.h"
#include "files/Card.cpp"
#include "files/ExportChoices.cpp"
#include "files/FilesArea.cpp"
#include "files/NewProject.h"
#include "files/Question.cpp"
#include "files/QuestionBox.cpp"
#include "files/SongSwitch.cpp"
#include "synth/ToText.h"

namespace iconsequence {
SongDesk::SongDesk(Editor& song, Workspace& view) : editor(song), workspace(view), originalA(editor.snapshot())
{
    workspace.addListener(this);
}

SongDesk::~SongDesk()
{
    workspace.removeListener(this);
}

juce::String SongDesk::title() const
{
    auto name = toText(editor.song().name).trim();
    return name.isEmpty() ? juce::String{"Untitled song"} : name;
}

bool SongDesk::hasUnsavedChanges(WhichSong song) const
{
    auto current = song == inView ? editor.snapshot() : songNotInView();
    return current != (song == WhichSong::a ? originalA : originalB);
}

void SongDesk::show(WhichSong song)
{
    if (song == inView || !canChangeSongs())
        return;
    if (!aside) {
        aside = std::make_unique<SongAside>(makeNewProject(), 0);
        originalB = aside->snapshot();
    }
    const juce::ScopedValueSetter<bool> duringSwap(switching, true);
    workspace.swapSong(*aside);
    inView = song;
    changes.sendChangeMessage();
}

std::optional<WhichSong> SongDesk::songPlaying() const
{
    if (workspace.isPlayingInBackground())
        return inView == WhichSong::a ? WhichSong::b : WhichSong::a;
    return workspace.isPlaying() ? std::optional{inView} : std::nullopt;
}

void SongDesk::ask(Question prompt, std::vector<Then> actions)
{
    actions.resize(prompt.answers.size());
    pending.push_back({std::move(prompt), std::move(actions), ++serial});
    changes.sendChangeMessage();
}

void SongDesk::answer(int index, int number)
{
    if (pending.empty() || number != questionNumber())
        return;
    auto action = std::move(pending.front().actions.at(static_cast<size_t>(index)));
    pending.pop_front();
    changes.sendChangeMessage();
    if (action)
        action();
}

void SongDesk::showFileLimits()
{
    workspace.say("Use Song to open or download a project. Changes are saved in this browser.");
}

void SongDesk::savedInBrowser()
{
    (inView == WhichSong::a ? originalA : originalB) = editor.snapshot();
    changes.sendChangeMessage();
}

extern "C" {
[[clang::export_name("songRevision")]] unsigned songRevision()
{
    return desktopContext().desk.songRevision();
}

[[clang::export_name("saveRequested")]] bool saveRequested()
{
    return desktopContext().desk.takeSaveRequest();
}

[[clang::export_name("savedInBrowser")]] void savedInBrowser()
{
    desktopContext().desk.savedInBrowser();
}

[[clang::export_name("visibleSong")]] int visibleSong()
{
    return desktopContext().desk.songInView() == WhichSong::a ? 0 : 1;
}

[[clang::export_name("showSong")]] void showSong(int index)
{
    desktopContext().desk.show(index == 0 ? WhichSong::a : WhichSong::b);
}
}
} // namespace iconsequence
