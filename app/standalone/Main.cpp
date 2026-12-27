#include "../app.h"

#include "../about/Build.h"
#include "../files/EmptyDrives.h"
#include "../files/LastSeconds.h"
#include "../files/SharedSettings.h"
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

        keepEmptyDrivesQuiet();
        juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);
        // Checks never read or write anything that belongs to the person.
        if (options.isCheck()) {
            model = std::make_unique<AppModel>(std::make_unique<juce::PropertySet>());
        } else {
            auto ofThisUser = userSettings();
            settings = ofThisUser.get();
            model = std::make_unique<AppModel>(std::move(ofThisUser), SongFiles::ofThisUser());
        }
        auto page = std::make_unique<PageView>(*model);

        if (options.pictureFile) {
            page->setSize(options.pictureSize.x, options.pictureSize.y);
            return finish(savePicture(*page, *options.pictureFile));
        }

        model->openSound();
        window = std::make_unique<MainWindow>(std::move(page));
        window->setVisible(true);
        model->songDesk().start();
        if (options.songFile)
            model->songDesk().open(*options.songFile);

        if (options.openAndClose)
            startTimer(openAndCloseMilliseconds);
        else
            juce::Timer::callAfterDelay(midiDelayMilliseconds, [this] {
                if (model != nullptr)
                    model->openMidi(midiInputsOfSystem());
            });
    }

    // A song file that was opened while the app runs. On a Mac also the one that started it.
    void anotherInstanceStarted(const juce::String& commandLine) override
    {
        const auto options = LaunchOptions::parse(juce::StringArray::fromTokens(commandLine, true));
        if (model != nullptr && options.songFile)
            model->songDesk().open(*options.songFile);
    }

    // Also comes from the window's close button. The desk asks about unsaved changes and waits for saves first.
    void systemRequestedQuit() override
    {
        if (model != nullptr)
            model->songDesk().close([this] { // The button that somebody has just pressed goes with the window.
                juce::MessageManager::callAsync([this] { closeWindowAndEnd(); });
            });
        else
            quit();
    }

    void shutdown() override
    {
        stopTimer();
        window.reset();
        settings = nullptr;
        model.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }

private:
    static constexpr int openAndCloseMilliseconds = 1500;
    static constexpr int midiDelayMilliseconds = 200; // By then, the page is drawn. A driver can take its time.

    // Nothing is left to ask. The files may need a little longer than the window.
    void closeWindowAndEnd()
    {
        if (window == nullptr || model == nullptr)
            return;
        endAtTheLatestIn(timeForLastFiles);
        window.reset();
        if (settings != nullptr)
            settings->writeNow(); // They come after the files otherwise, and one of those can take all the time.
        model->songDesk().finishFiles([] { quit(); });
    }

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
    static std::unique_ptr<SharedSettings> userSettings()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = toText(neutralName);
        options.folderName = toText(neutralName);
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        return std::make_unique<SharedSettings>(options.getDefaultFile());
    }

    look::AppLookAndFeel lookAndFeel;
    SharedSettings* settings = nullptr; // The model has them. None in a check.
    std::unique_ptr<AppModel> model;
    std::unique_ptr<MainWindow> window;
};

} // namespace iconsequence

START_JUCE_APPLICATION(iconsequence::Application)
