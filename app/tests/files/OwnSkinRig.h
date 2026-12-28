#pragma once

#include "../OtherSkin.h"
#include "QuickPage.h"
#include "files/OwnSkins.h"
#include "look/Skins.h"
#include "options/SkinPage.h"
#include "options/SkinSettings.h"

namespace iconsequence::test {

inline look::OwnSkin skinCalled(const juce::String& name, juce::Colour panels = juce::Colours::navy)
{
    return {.name = name, .madeFrom = "Candy", .panels = panels};
}

struct OwnSkinRig : QuickPage {
    explicit OwnSkinRig(std::optional<AppFolders> otherFolders = std::nullopt, const juce::PropertySet& settings = {})
        : QuickPage({}, std::move(otherFolders), settings)
    {
    }

    look::OwnSkin inFile(const juce::String& name) const
    {
        const auto opened = look::skinFromText(file(name).loadFileAsString().toStdString());
        REQUIRE(opened);
        return opened.value().skin;
    }
    juce::StringArray files() const
    {
        juce::StringArray names;
        for (const auto& found : folders.skins.findChildFiles(juce::File::findFilesAndDirectories, true))
            names.add(found.getFileName());
        names.sort(true);
        return names;
    }
    void read()
    {
        app.ownSkins.lookAgain();
        settle();
    }
    juce::String textOf(const juce::String& name) const { return file(name).loadFileAsString(); }
    // Returns the name under which it is saved, or nothing when it is not.
    juce::String save(const look::OwnSkin& skin)
    {
        juce::String name;
        app.ownSkins.save(withFile(skin), [&](const look::OwnSkinWithFile& saved) { name = saved.skin.name; });
        settle();
        return name;
    }
    // As after a click on the card with its name, or without a file when there is none.
    look::OwnSkinWithFile withFile(const look::OwnSkin& skin) const
    {
        for (const auto& kept : app.ownSkins.all())
            if (kept.skin.name == skin.name)
                return {skin, kept.withFile().file};
        return {skin, std::nullopt};
    }

    juce::File file(const juce::String& name) const { return folders.skins.getChildFile(name + ".skin"); }
    void put(const juce::String& name, const look::OwnSkin& skin) const
    {
        putOnDisk(file(name), juce::String{skinToText(skin)});
    }

    void openSection()
    {
        for (const auto* text : {"Options", "Settings", "Skins"}) {
            button(text).onClick();
            settle();
        }
    }
    SkinSettings& section() { return *partOf<SkinSettings>(page); }
    juce::Component& row() { return *partOf<juce::Viewport>(section())->getViewedComponent(); }

    // In the order in which they stand there, without those of the app.
    juce::StringArray ownCards()
    {
        juce::StringArray names;
        for (auto* card : row().getChildren())
            if (look::readyMadeSkin(card->getName()) == nullptr && card->getName() != makeOwn)
                names.add(card->getName());
        return names;
    }
    juce::Button& card(const juce::String& name) { return find(row(), name); }
    bool isInView(const juce::String& name)
    {
        return section().getLocalBounds().contains(section().getLocalArea(&card(name), card(name).getLocalBounds()));
    }
    // What stands below the cards, as a screen reader says it.
    juce::String note()
    {
        for (auto* part : section().getChildren())
            if (dynamic_cast<juce::Viewport*>(part) == nullptr && dynamic_cast<juce::Button*>(part) == nullptr)
                return part->getTitle();
        return {};
    }

    SkinPage& skinPage() { return *partOf<SkinPage>(page); }
    juce::Button& inTitle(const juce::String& text)
    {
        juce::Button* found = nullptr;
        const std::function<void(juce::Component&)> search = [&](juce::Component& parent) {
            for (auto* part : parent.getChildren()) {
                if (auto* match = dynamic_cast<juce::Button*>(part);
                    match != nullptr && match->isShowing() && match->getButtonText() == text)
                    found = match;
                search(*part);
            }
        };
        search(skinPage().titleRow());
        REQUIRE_MESSAGE(found != nullptr, "No button in the title is called ", text);
        return *found;
    }
    void clickInTitle(const juce::String& text) { click(placeOf(inTitle(text))); }
    void goBack() { click(placeOf(find(skinPage().titleRow(), "Back to the skins"))); }
    // As it stands there, with what the page says about saving.
    juce::String shownName() { return partOf<juce::Label>(skinPage().titleRow())->getText(); }
    void makeOwnFrom(const juce::String& skin)
    {
        openSection();
        click(placeOf(card(skin)));
        click(placeOf(card(makeOwn)));
        REQUIRE(partOf<SkinPage>(page) != nullptr);
    }

    juce::Slider& slider(const juce::String& name) { return find<juce::Slider>(page, name); }
    // Where a value stands on the bar of its slider.
    juce::Point<float> placeOn(juce::Slider& bar, double value)
    {
        return {bar.getPositionOfValue(value), static_cast<float>(bar.getHeight()) / 2};
    }
    void drag(const juce::String& name, double from, double to)
    {
        auto& bar = slider(name);
        window.pressAt(bar, placeOn(bar, from), time += 5000);
        window.dragTo(bar, placeOn(bar, to), time += 20);
        settle();
    }
    void release(const juce::String& name, double at)
    {
        auto& bar = slider(name);
        window.releaseAt(bar, placeOn(bar, at), time += 20);
        settle();
    }
    look::OwnSkin chosen() const
    {
        const auto own = look::chosenOwnSkin(app.settings);
        REQUIRE(own);
        return own->skin;
    }

    static constexpr auto makeOwn = "Make your own...";
    const SkinForATest usual{{}};
};

} // namespace iconsequence::test
