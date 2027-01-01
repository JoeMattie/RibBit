#include "NotePreview.h"

namespace iconsequence {

namespace {
constexpr int shortNoteMilliseconds = 500;
const Pitch middleC{60};
} // namespace

NotePreview::NotePreview(AppContext& context) : workspace(context.workspace) {}

NotePreview::~NotePreview()
{
    end(held);
    end(shortNote);
}

void NotePreview::hold()
{
    begin(held);
}

void NotePreview::letGo()
{
    end(held);
}

void NotePreview::playShortNote()
{
    begin(shortNote);
    startTimer(shortNoteMilliseconds);
}

void NotePreview::hearChosenWaveform()
{
    workspace.hearChosenWaveform(note());
}

void NotePreview::hearChosenPreset(bool isChosenAgain)
{
    workspace.hearChosenPreset(note(), isChosenAgain);
}

void NotePreview::timerCallback()
{
    stopTimer();
    end(shortNote);
}

Note NotePreview::note() const
{
    auto note = workspace.noteAtCursor().value_or(Note{.pitch = middleC});
    note.instrument = workspace.instrumentForEditing();
    note.glide = false;
    return note;
}

void NotePreview::begin(Press& press)
{
    end(press);
    press = workspace.pressNote(note());
}

void NotePreview::end(Press& press)
{
    workspace.letGo(std::exchange(press, Press::none));
}

} // namespace iconsequence
