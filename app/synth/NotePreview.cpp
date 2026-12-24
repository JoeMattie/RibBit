#include "NotePreview.h"

namespace iconsequence {

namespace {
constexpr int shortNoteMilliseconds = 500;
const Pitch middleC{60};
} // namespace

NotePreview::NotePreview(AppContext& context) : workspace(context.workspace) {}

NotePreview::~NotePreview()
{
    stop();
}

void NotePreview::hold()
{
    stop();
    auto note = workspace.noteAtCursor().value_or(Note{.pitch = middleC});
    note.instrument = workspace.instrument();
    note.glide = false;
    press = workspace.pressNote(note);
}

void NotePreview::playShortNote()
{
    hold();
    startTimer(shortNoteMilliseconds);
}

void NotePreview::stop()
{
    stopTimer();
    workspace.letGo(std::exchange(press, Press::none));
}

} // namespace iconsequence
