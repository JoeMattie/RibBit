#pragma once

#include "controls/SongAside.h"
#include "files/Question.h"
#include "songfile/storage/WhichSong.h"

namespace iconsequence {

// The desktop file service starts disk workers even for an empty folder.
// Keep the two live editors and modal questions in the browser tab.
class SongDesk final : private Workspace::Listener {
    using Then = std::function<void()>;
public:
    SongDesk(Editor&, Workspace&);
    ~SongDesk() override;

    juce::ChangeBroadcaster changes;
    std::function<SongState(const SongState&)> asWritten;
    void songChanged() { ++revision; changes.sendChangeMessage(); }
    unsigned songRevision() const { return revision; }
    bool takeSaveRequest() { return std::exchange(saveRequested, false); }
    void savedInBrowser();
    juce::String title() const;
    bool hasUnsavedChanges(WhichSong) const;
    bool hasUnsavedChanges() const { return hasUnsavedChanges(inView); }
    bool isSaving() const { return false; }
    bool isClosingHeldUp() const { return false; }
    WhichSong songInView() const { return inView; }
    SongState songNotInView() const { return aside ? aside->snapshot() : nullptr; }
    bool hasOpen(Identity id) const
    {
        return editor.song().identity.value == id || (aside && aside->snapshot()->identity.value == id);
    }
    bool canChangeSongs() const { return pending.empty(); }
    void show(WhichSong);
    std::optional<WhichSong> songPlaying() const;

    void showFileLimits();
    void save() { saveRequested = true; changes.sendChangeMessage(); }
    void saveAs() { showFileLimits(); }
    void newSong() { showFileLimits(); }

    void ask(Question, std::vector<Then>);
    void askAboutSong(Question prompt, std::vector<Then> actions) { ask(std::move(prompt), std::move(actions)); }
    const Question* question() const { return pending.empty() ? nullptr : &pending.front().prompt; }
    int questionNumber() const { return pending.empty() ? 0 : pending.front().number; }
    void answer(int index, int number);

private:
    void letGoOfSong() override
    {
        if (!switching)
            (inView == WhichSong::a ? originalA : originalB) = editor.snapshot();
    }
    void modeChanged() override { changes.sendChangeMessage(); }
    Editor& editor;
    Workspace& workspace;
    SongState originalA, originalB;
    unsigned revision = 0;
    bool saveRequested = false;
    bool switching = false;
    WhichSong inView = WhichSong::a;
    std::unique_ptr<SongAside> aside;
    struct Pending {
        Question prompt;
        std::vector<Then> actions;
        int number;
    };
    std::deque<Pending> pending;
    int serial = 0;
};
} // namespace iconsequence
