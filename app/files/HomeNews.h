#pragma once

#include "AppFolders.h"
#include "Question.h"

namespace iconsequence {

// What the app has to say at its start about where the songs are: why they are not beside it, or that it cannot write
// there. Nothing on a Mac, where they are always in Documents.
struct HomeNews {
    Question message;
    juce::String onceAs; // Give this to rememberTold() once it was read. Empty for what is told at each start.
};

std::vector<HomeNews> newsAboutHome(const AppFolders&, const juce::PropertySet&);
void rememberTold(juce::PropertySet&, const HomeNews&);

} // namespace iconsequence
