#include "../app.h"

#include "../about/Build.h"
#include "../synth/ToText.h"
#include "songfile/format/FileKind.h"

#include <iostream>

namespace iconsequence {

class Application final : public juce::JUCEApplication, private juce::Timer {
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }

    // Checks must be able to run while the owner has the app open.
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String&) override
    {
        const auto options = LaunchOptions::parse(getCommandLineParameterArray());
        if (options.error.isNotEmpty())
            return finish(juce::Result::fail(options.error));

#if JUCE_MAC
        // Keeps checks out of the Dock and away from the keyboard focus.
        if (options.isCheck())
            juce::Process::setDockIconVisible(false);
#endif

        if (options.buildInfoFile)
            return finish(save(thisBuild(), *options.buildInfoFile));

        juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);
        model = std::make_unique<AppModel>(options.isCheck() ? std::make_unique<juce::PropertySet>() : userSettings());
        auto page = std::make_unique<PageView>(*model);

        if (options.pictureFile) {
            page->setSize(options.pictureSize.x, options.pictureSize.y);
            return finish(savePicture(*page, *options.pictureFile));
        }

        model->openSound();
        window = std::make_unique<MainWindow>(std::move(page));
        window->setVisible(true);

        if (options.openAndClose)
            startTimer(openAndCloseMilliseconds);
    }

    void systemRequestedQuit() override { quit(); }

    void shutdown() override
    {
        stopTimer();
        window.reset();
        model.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }

private:
    static constexpr int openAndCloseMilliseconds = 1500;

    // Ends a check by the same route as a person closing the window.
    void timerCallback() override
    {
        stopTimer();
        window->closeButtonPressed();
    }

    void finish(const juce::Result& result)
    {
        if (result.failed()) {
            std::cerr << result.getErrorMessage() << std::endl;
            setApplicationReturnValue(1);
        }

        quit();
    }

    // Kept in the usual place for each system, and saved a moment after every change.
    static std::unique_ptr<juce::PropertySet> userSettings()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = toText(neutralName);
        options.folderName = toText(neutralName);
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        options.millisecondsBeforeSaving = 1000;
        return std::make_unique<juce::PropertiesFile>(options);
    }

    look::AppLookAndFeel lookAndFeel;
    std::unique_ptr<AppModel> model;
    std::unique_ptr<MainWindow> window;
};

} // namespace iconsequence

START_JUCE_APPLICATION(iconsequence::Application)
