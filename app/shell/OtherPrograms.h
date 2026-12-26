#pragma once

namespace iconsequence {

// The only way from the app to the browser and to Finder or Explorer. In the tests, both of these make the test fail
// instead. TestMain.cpp sees to that. A test that is about one of them puts a function of its own here.
struct OtherPrograms {
    static inline std::function<void(const juce::URL&)> openPage = [](const juce::URL& page) {
        page.launchInDefaultBrowser();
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
