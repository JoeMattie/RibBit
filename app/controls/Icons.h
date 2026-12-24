#pragma once

namespace iconsequence {

/// Our own pictures. Each is a pair of SVG paths in Icons.cpp.
enum class Icon {
    // Playing
    play,
    stop,
    toStart,
    loop,
    record,
    recordReady,
    // Editing
    undo,
    redo,
    stepBack,
    stepForward,
    glide,
    stopNote,
    patternBreak,
    clear,
    cut,
    copy,
    paste,
    rotateLeft,
    rotateRight,
    selectTrack,
    selectAll,
    dragMoves,
    dragCopies,
    // Keyboard
    write,
    computerKeys,
    // Toggles
    cursorMovesOn,
    gapsErase,
    fromPatternStart,
    hearTap,
    hearStep,
    velocityToAll,
    tapJumps,
    recordingWipes,
    playheadBox,
    playheadLineBehind,
    playheadLineInFront,
    playheadDash
};

/// Draws a picture in the middle of an area, in the colour that is set.
void drawIcon(juce::Graphics&, Icon, juce::Rectangle<float> area);

} // namespace iconsequence
