#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace iconsequence {
class AppModel;
struct AppContext;
}

juce::Component& desktopRoot();
iconsequence::AppModel& desktopModel();
iconsequence::AppContext& desktopContext();
void attachPeer(juce::Component&);
void refreshDesktop();
