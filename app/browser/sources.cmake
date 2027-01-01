# Standalone manifest. The desktop app and web beta never include this file.
set(sources
    app/browser/backends.cpp app/browser/core.cpp app/browser/data.cpp app/browser/events.cpp
    app/browser/graphics.cpp app/browser/host.cpp app/browser/platform.cpp app/browser/surface.cpp
    app/browser/desktop/song.cpp
    app/browser/desktop.cpp app/browser/audio.cpp app/browser/names.cpp app/files/SynthRules.cpp
    songfile/storage/Disk.cpp songfile/storage/FileNames.cpp songfile/storage/SoundState.cpp
    app/browser/desktop/export.cpp export/render/SongRender.cpp
    export/render/NoTinyNumbers.cpp export/render/Dither.cpp export/render/RenderForExport.cpp
    export/render/RenderedSong.cpp export/wav/WavExport.cpp export/mp3/Id3Tag.cpp
    app/browser/desktop/files.cpp app/browser/desktop/options.cpp app/browser/desktop/midi.cpp
    app/browser/desktop/shell.cpp app/app_controls.cpp app/app_grid.cpp app/app_keyboard.cpp
    app/browser/desktop/exportMidi.cpp export/midi/MidiFile.cpp export/midi/MidiNotes.cpp
    export/render/HeardSong.cpp
    app/app_look.cpp app/app_mixer.cpp app/app_patterns.cpp app/app_songs.cpp app/app_synth.cpp)
set(modules external/JUCE/modules)
list(APPEND sources
    ${modules}/juce_core/juce_core_CompilationTime.cpp ${modules}/juce_core/juce_core_zlib.c
    ${modules}/juce_audio_basics/juce_audio_basics.cpp ${modules}/juce_graphics/juce_graphics_Harfbuzz.cpp)
foreach(part RANGE 2 5)
    list(APPEND sources ${modules}/juce_gui_basics/juce_gui_basics_${part}.cpp)
endforeach()
file(GLOB codecs RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${modules}/juce_graphics/*.c")
list(FILTER codecs EXCLUDE REGEX "(avx2|sse41)[.]c$")
set(units ${sources} ${codecs})
foreach(folder core/support core/model core/edit core/playback synth/instruments synth/voices synth/mix synth/engine songfile/format)
    include("${folder}/sources.cmake")
    list(TRANSFORM sources PREPEND "${folder}/")
    list(APPEND units ${sources})
endforeach()
list(JOIN units "\n" manifest)
file(WRITE "${output}" "${manifest}\n")
