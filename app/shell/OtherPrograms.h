#pragma once

#include "Network.h"

namespace iconsequence {

// The only way from the app to the browser and to Finder or Explorer. In the tests, opening either makes the test fail
// instead. TestMain.cpp sees to that. A test that is about one of them puts a function of its own here.
struct OtherPrograms {
    // Tells whether the system has found a browser. Whether the page is there, nobody here knows.
    static inline std::function<bool(const juce::URL&)> openPage = [](const juce::URL& page) {
        return page.launchInDefaultBrowser();
    };
    // Whether a page can come at all. In the tests, it always can.
    static inline std::function<bool()> isInNetwork = [] {
        return canLeadOutside(juce::IPAddress::getAllAddresses(true));
    };
    static inline std::function<void(const juce::File&)> showInFolder = [](const juce::File& file) {
        file.revealToUser();
    };
};

} // namespace iconsequence

// From here on, the build stops at the ways around it.
#if JUCE_MSVC
#pragma deprecated(launchInDefaultBrowser, revealToUser, startAsProcess, openDocument, HyperlinkButton)
#else
#pragma GCC poison launchInDefaultBrowser revealToUser startAsProcess openDocument HyperlinkButton
#endif
