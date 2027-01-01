#include "../app.h"

#include "../about/Build.h"
#include "../files/EmptyDrives.h"
#include "../files/SharedSettings.h"
#include "../mcp/McpStdioBridge.h"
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

        if (options.mcpStdio) {
            const auto stored = userSettings();
            const int storedPort = stored->getIntValue(McpServer::portSettingKey, mcp::defaultPort);
            const int port = options.mcpPort.value_or(
                (storedPort >= mcp::lowestUserPort && storedPort <= mcp::highestPort) ? storedPort : mcp::defaultPort);
            setApplicationReturnValue(mcp::runStdioBridge(port, std::cin, std::cout));
            return quit();
        }

        keepEmptyDrivesQuiet();
        juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);
        // Checks never read or write anything that belongs to the person.
        model = options.isCheck() ? std::make_unique<AppModel>(std::make_unique<juce::PropertySet>())
                                  : std::make_unique<AppModel>(userSettings(), SongFiles::ofThisUser());
        model->useChosenSkin();
        auto page = std::make_unique<PageView>(*model);

        if (options.pictureFile) {
            page->setSize(options.pictureSize.x, options.pictureSize.y);
            return finish(savePicture(*page, *options.pictureFile));
        }

        model->openSound();
        window = std::make_unique<MainWindow>(std::move(page));
        window->setVisible(true);
        model->songDesk().start();
        if (!options.isCheck())
            model->mcp().startIfEnabled();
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
            model->songDesk().close([] { quit(); });
        else
            quit();
    }

    void shutdown() override
    {
        stopTimer();
        window.reset();
        model.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }

private:
    static constexpr int openAndCloseMilliseconds = 1500;
    static constexpr int midiDelayMilliseconds = 200; // By then, the page is drawn. A driver can take its time.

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
        return std::make_unique<SharedSettings>(options.getDefaultFile());
    }

    look::AppLookAndFeel lookAndFeel;
    std::unique_ptr<AppModel> model;
    std::unique_ptr<MainWindow> window;
};

} // namespace iconsequence

START_JUCE_APPLICATION(iconsequence::Application)
