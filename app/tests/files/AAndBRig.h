#pragma once

#include "DeskRig.h"
#include "files/Paths.h"

namespace iconsequence::test {

constexpr auto a = WhichSong::a, b = WhichSong::b;

// Bus is open in A, with a tempo of 97.
struct AAndBRig : DeskRig {
    explicit AAndBRig(const BrowsedDisk& browsed = {})
        : DeskRig(std::make_unique<juce::PropertySet>(), std::nullopt, browsed)
    {
        edit(97);
        saveOpenSongAs("Bus");
    }

    void show(WhichSong song)
    {
        REQUIRE(desk.canChangeSongs());
        desk.show(song);
        settle();
        REQUIRE(desk.songInView() == song);
    }
    void open(const juce::File& file)
    {
        desk.open(file);
        settle();
    }
    // The save goes on until the test ends it.
    void beginSave()
    {
        keeper->holdsSavesBack = true;
        desk.save();
        settle();
        keeper->holdsSavesBack = false;
        REQUIRE(keeper->isSaving());
    }
    void beginSaveAs(const juce::String& name)
    {
        keeper->holdsSavesBack = true;
        desk.saveAs();
        settle();
        windows->choose(song(name));
        settle();
        keeper->holdsSavesBack = false;
        REQUIRE(keeper->isSaving());
    }
    int tempo() const { return app.editor.song().tempo.value(); }
    int tempoIn(const juce::String& name) const { return keeper->files.at(pathTo(song(name))).song.tempo.value(); }
};

} // namespace iconsequence::test
