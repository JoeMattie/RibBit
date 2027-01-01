// The whole app as one JUCE module, so that CMake (Windows, Mac, iPad) and the
// Projucer (Android, later) build exactly the same files. See app/README.md.

/*
BEGIN_JUCE_MODULE_DECLARATION

  ID:                 app
  vendor:             iconsequence
  version:            0.1.0
  name:               iConsequence app
  description:        Screens and sound device code for iConsequence
  license:            Apache-2.0
  minimumCppStandard: 20

  dependencies:       juce_audio_basics, juce_audio_devices, juce_audio_formats, juce_core, juce_data_structures,
juce_events, juce_graphics, juce_gui_basics

END_JUCE_MODULE_DECLARATION
*/

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "shell/OtherPrograms.h"

#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/Selection.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/playback/PlayOrder.h"
#include "synth/engine/LiveEngine.h"

#include "grid/HeardPlayhead.h"
#include "options/Toggles.h"
#include "controls/Workspace.h"
#include "files/SongDesk.h"
#include "look/Look.h"
#include "sound/SoundSource.h"
#include "sound/ListeningVolume.h"
#include "sound/EngineSource.h"
#include "sound/SoundOutput.h"
#include "sound/SoundAheadThread.h"
#include "midi/MidiKeyboards.h"
#if !defined(__EMSCRIPTEN__)
#include "mcp/McpServer.h"
#endif
#include "shell/PanelHost.h"
#include "shell/AppContext.h"
#include "shell/AppModel.h"
#include "shell/PageLayout.h"
#include "shell/LaunchOptions.h"
#include "shell/DoubleClickTime.h"
#include "shell/WindowSize.h"
#include "shell/MainWindow.h"
#include "shell/PageView.h"
#include "shell/Picture.h"
