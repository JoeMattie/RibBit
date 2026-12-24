// STUB: the core's Take from core/edit/RecordCommands.h takes this one's place once it is there.
// What is missing: this one finds no place for stops, and does not know old notes from new ones.
#pragma once

#include "core/edit/Editor.h"
#include "core/edit/RecordCommands.h"
#include "core/playback/PlayOrder.h"

#include <vector>

namespace iconsequence {

class Take {
public:
    explicit Take(Editor& songEditor, RecordOptions recordOptions = {}) : editor(songEditor), options(recordOptions)
    {
        editor.beginGroup();
    }
    ~Take() { editor.endGroup(); }
    Take(const Take&) = delete;
    Take& operator=(const Take&) = delete;

    Status add(const std::vector<RecordedSlot>& recorded, PlayOptions)
    {
        return recorded.empty() ? Status{Done{}} : editor.apply(recordSlots(recorded, options));
    }

    void setOptions(RecordOptions newOptions) { options = newOptions; }

private:
    Editor& editor;
    RecordOptions options;
};

} // namespace iconsequence
