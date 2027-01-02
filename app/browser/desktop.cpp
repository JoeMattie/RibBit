#include "app.h"
#include "Browser.h"
#include "grid/GridArea.h"
#include "songs/SongStrip.h"

namespace {
class BrowserSettings final : public juce::PropertySet {
public:
    void propertyChanged() override { changed = true; }
    bool changed = false;
};

auto preferences = std::make_unique<BrowserSettings>();

struct BrowserDesktop {
    juce::ScopedJuceInitialiser_GUI gui;
    iconsequence::look::AppLookAndFeel look;
    std::unique_ptr<iconsequence::AppModel> model;
    std::unique_ptr<iconsequence::PageView> page;

    BrowserDesktop()
    {
        juce::LookAndFeel::setDefaultLookAndFeel(&look);
        model = std::make_unique<iconsequence::AppModel>(std::move(preferences));
        model->useChosenSkin();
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

// The model reads preferences during construction, before there is a page.
extern "C" [[clang::export_name("restoreSettings")]] void restoreSettings(const char* bytes, int size)
{
    const auto saved = juce::JSON::parse(juce::String::fromUTF8(bytes, size));
    if (auto* object = saved.getDynamicObject()) {
        for (const auto& [name, value] : object->getProperties())
            if (value.isString())
                preferences->setValue(name.toString(), value);
        preferences->changed = false;
    }
}

extern "C" [[clang::export_name("modifiedRotatePress")]] bool modifiedRotatePress()
{
    auto* target = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (auto* grid = dynamic_cast<iconsequence::GridArea*>(target))
        return grid->hasModifiedRotatePress();
    if (auto* strip = target ? target->findParentComponentOfClass<iconsequence::songs::SongStrip>() : nullptr)
        return strip->hasModifiedRotatePress();
    return false;
}

extern "C" [[clang::export_name("cancelGridPress")]] void cancelGridPress()
{
    auto* target = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (auto* grid = dynamic_cast<iconsequence::GridArea*>(target))
        grid->globalFocusChanged(nullptr);
    else if (auto* strip = target ? target->findParentComponentOfClass<iconsequence::songs::SongStrip>() : nullptr)
        strip->letGo();
}

extern "C" [[clang::export_name("changedSettings")]] const char* changedSettings()
{
    auto& settings = static_cast<BrowserSettings&>(desktopContext().settings);
    if (!std::exchange(settings.changed, false))
        return nullptr;
    juce::DynamicObject::Ptr saved = new juce::DynamicObject();
    const auto& values = settings.getAllProperties();
    for (const auto& key : values.getAllKeys())
        saved->setProperty(key, values[key]);
    static juce::String json;
    json = juce::JSON::toString(juce::var{saved.get()}, true);
    return json.toRawUTF8();
}
