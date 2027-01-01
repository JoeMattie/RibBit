# Standalone manifest. The desktop app and web beta never include this file.
set(sources
    app/browser/backends.cpp app/browser/core.cpp app/browser/data.cpp app/browser/extra.cpp
    app/browser/graphics.cpp app/browser/host.cpp app/browser/platform.cpp app/browser/surface.cpp
    app/browser/trial.cpp app/browser/workspace.cpp app/app_grid.cpp app/app_look.cpp)
set(modules external/JUCE/modules)
list(APPEND sources
    ${modules}/juce_core/juce_core_CompilationTime.cpp ${modules}/juce_core/juce_core_zlib.c
    ${modules}/juce_events/juce_events.cpp ${modules}/juce_graphics/juce_graphics_Harfbuzz.cpp)
foreach(part RANGE 2 5)
    list(APPEND sources ${modules}/juce_gui_basics/juce_gui_basics_${part}.cpp)
endforeach()
file(GLOB codecs RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${modules}/juce_graphics/*.c")
list(FILTER codecs EXCLUDE REGEX "(avx2|sse41)[.]c$")
set(units ${sources} ${codecs})
foreach(folder core/support core/model core/edit core/playback synth/instruments synth/voices synth/mix synth/engine)
    include("${folder}/sources.cmake")
    list(TRANSFORM sources PREPEND "${folder}/")
    list(APPEND units ${sources})
endforeach()
list(JOIN units "\n" manifest)
file(WRITE "${output}" "${manifest}\n")
