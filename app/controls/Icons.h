#pragma once

namespace iconsequence {

/// Our own pictures. Each is a pair of SVG paths in Icons.cpp.
enum class Icon {
    // Playing
    play,
    playBackwards,
    stop,
    toStart,
    loop,
    record,
    metronome,
    // Editing
    patternGrid,
    noteGrid,
    undo,
    redo,
    stepBack,
    stepForward,
    glide,
    stopNote,
    patternBreak,
    automationNote,
    clear,
    clone,
    cloneToTheRight,
    selectBetween,
    cut,
    copy,
    paste,
    rotate,
    selectAll,
    dragMoves,
    dragCopies,
    options,
    // Keyboard
    write,
    computerKeys,
    pads,
    // Toggles
    cursorMovesOn,
    gapsErase,
    fromPatternStart,
    hearTap,
    hearStep,
    noteToInstrument,
    velocityToAll,
    tapJumps,
    twoRowsOfKeys,
    recordingWipes,
    trackLock,
    playheadLine,
    playheadBox,
    playheadDash,
    // Panels
    settings,
    help,
    about,
    // Songs
    folder,
    drive,
    song
};

juce::Colour gridArrowColour(bool patterns);

/// Draws a picture in the middle of an area, in the current colour. Grid icons have a coloured arrow.
void drawIcon(juce::Graphics&, Icon, juce::Rectangle<float> area, bool enabled = true);

} // namespace iconsequence
