#include "app.h"
#include "Browser.h"

namespace {
struct BrowserDesktop {
    juce::ScopedJuceInitialiser_GUI gui;
    iconsequence::look::AppLookAndFeel look;
    std::unique_ptr<iconsequence::AppModel> model;
    std::unique_ptr<iconsequence::PageView> page;

    BrowserDesktop()
    {
        juce::LookAndFeel::setDefaultLookAndFeel(&look);
        model = std::make_unique<iconsequence::AppModel>(std::make_unique<juce::PropertySet>());
        page = std::make_unique<iconsequence::PageView>(*model);
    }

    ~BrowserDesktop()
    {
        page.reset();
        model.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }
};

BrowserDesktop& desktop()
{
    static BrowserDesktop instance;
    return instance;
}
} // namespace

juce::Component& desktopRoot() { return *desktop().page; }
iconsequence::AppModel& desktopModel() { return *desktop().model; }
iconsequence::AppContext& desktopContext() { return desktop().page->appContext(); }
