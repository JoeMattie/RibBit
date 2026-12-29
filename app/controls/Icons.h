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
    rotateLeft,
    rotateRight,
    selectTrack,
    selectAll,
    dragMoves,
    dragCopies,
    options,
    // Keyboard
    write,
    computerKeys,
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

/// Draws a picture in the middle of an area, in the colour that is set.
void drawIcon(juce::Graphics&, Icon, juce::Rectangle<float> area);

} // namespace iconsequence
