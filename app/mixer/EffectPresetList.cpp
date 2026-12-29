#include "EffectPresetList.h"
#include "../synth/ToText.h"

namespace iconsequence::mixer {

class EffectPresetList::FolderButton final : public juce::TextButton {
public:
    FolderButton(EffectPresetList& list, const SoundFolder& folderToOpen, const juce::String& name)
        : TextButton(name, folderToOpen.kind == SoundFolder::Kind::defaults ? "The presets that come with RibBit"
                                                                            : "Shows the presets in " + name),
          folder(folderToOpen)
    {
        onClick = [this, &list] {
            if (!list.folders.isScrolling())
                list.choose(SoundFolder{folder}); // The button can be gone before the list is done.
        };
    }

    const SoundFolder folder;
};

class EffectPresetList::PresetButton final : public juce::TextButton {
public:
    PresetButton(EffectPresetList& list, const EffectPreset& toChoose)
        : TextButton(toText(toChoose.name)), preset(toChoose)
    {
        setTooltip(toText(preset.isOwn() ? preset.name : preset.purpose)); // A long name does not fit on the button.
        onClick = [this, &list] {
            if (list.presets.isScrolling())
                return;
            const auto wanted = preset; // The button can be gone before the list is done.
            auto& owner = list;
            owner.wasFolderPressed = false;
            owner.effect.choose(wanted);
            owner.onChange();
        };
    }

    bool shows(const EffectPreset& other) const
    {
        return preset.id == other.id && preset.name == other.name && preset.settings == other.settings;
    }

    const EffectPreset preset;
};

EffectPresetList::EffectPresetList(OpenEffect& openEffect)
    : effect(openEffect),
      side({.noun = openEffect.noun(),
            .done = "Back to the pedals",
            .whereDoneLeads = "Shows the effects again",
            .afterDelete = "Effects that have it keep their settings.",
            .afterDeleteFolder = "Effects that have them keep their settings."})
{
    setTitle("Presets");
    setFocusContainerType(FocusContainerType::focusContainer);
    side.inHand = [this] { return inHand(); };
    side.onDone = [this] { onDone(); };
    side.onNewFolder = [this] { onNewFolder(); };
    side.onRename = [this](const ListSide::Owned& owned) {
        if (owned.isFolder())
            onRenameFolder(owned.folder);
        else
            onRename();
    };
    side.onDelete = [this](const ListSide::Owned& owned) { return deleteOwned(owned); };
    folders.setWords("FOLDERS", {});
    for (auto* part : std::initializer_list<juce::Component*>{&folders, &presets, &side})
        addAndMakeVisible(part);
}

void EffectPresetList::refresh(const std::optional<SoundFolder>& folderToSaveIn)
{
    const auto now = effect.inUse();
    const auto inUse = now.preset ? std::optional{now.preset->id} : std::nullopt;
    const auto here = effect.here();
    const bool isOther = shownFor != here || inUse != lastInUse;
    const bool wasSaving = std::exchange(isSaving, folderToSaveIn.has_value());
    if (isSaving)
        chosen = *folderToSaveIn;
    else if (now.preset && (wasSaving || isOther))
        chosen = now.preset->folder;
    else if (shownFor != here)
        chosen = SoundFolder{};
    if (isSaving || isOther)
        wasFolderPressed = false;
    showFolders();
    showPresets(now);
    shownFor = here;
    lastInUse = inUse;
    const auto usual = "Preset for " + nameOfPlace(here.place) + " " + kindOf(effect.effect())->name;
    side.refresh(isSaving ? juce::String{"Choose a folder for the preset"} : usual, isSaving, true);
}

void EffectPresetList::choose(const SoundFolder& folder)
{
    if (isSaving)
        return onSaveInto(folder);
    chosen = folder;
    wasFolderPressed = true;
    onChange();
}

void EffectPresetList::showFolders()
{
    const auto all = effect.folders();
    if (std::ranges::find(all, chosen) == all.end())
        chosen = SoundFolder{};
    const auto folderOn = [](const auto& button) { return static_cast<const FolderButton&>(*button).folder; };
    if (!std::ranges::equal(folders.all(), all, {}, folderOn)) {
        ButtonShelf::Buttons buttons;
        for (const auto& folder : all)
            buttons.push_back(std::make_unique<FolderButton>(*this, folder, effect.shownName(folder)));
        folders.fill(std::move(buttons));
    }
    for (const auto& button : folders.all()) {
        button->setToggleState(folderOn(button) == chosen, juce::dontSendNotification);
        button->setEnabled(!isSaving || folderOn(button).kind != SoundFolder::Kind::defaults);
    }
    if (chosen != shown)
        folders.showChosen();
}

void EffectPresetList::showPresets(const PresetInUse& now)
{
    const auto all = effect.presets().in(chosen);
    const auto isShown = [](const auto& button, const EffectPreset& preset) {
        return static_cast<const PresetButton&>(*button).shows(preset);
    };
    if (!std::ranges::equal(presets.all(), all, isShown)) {
        ButtonShelf::Buttons buttons;
        for (const auto& preset : all)
            buttons.push_back(std::make_unique<PresetButton>(*this, preset));
        presets.fill(std::move(buttons));
    }
    // Large letters would only come out right from A to Z, so the name of an own folder stays as it was typed.
    const auto name = effect.shownName(chosen);
    const auto count = juce::String(all.size()) + (all.size() == 1 ? " PRESET" : " PRESETS");
    presets.setWords((chosen.kind == SoundFolder::Kind::own ? name : name.toUpperCase()) + ", " + count + " FOR THE " +
                         juce::String(kindOf(effect.effect())->name).toUpperCase(),
                     "No presets in here yet. Save as can put one into this folder.");
    for (const auto& button : presets.all()) {
        const auto& preset = static_cast<const PresetButton&>(*button).preset;
        button->setToggleState(now.preset && preset.id == now.preset->id, juce::dontSendNotification);
        button->setEnabled(!isSaving);
    }
    const bool isOtherList = std::exchange(shown, chosen) != chosen || shownFor != effect.here();
    if (isOtherList)
        presets.scrollToTop();
    if (isOtherList || lastInUse != (now.preset ? std::optional{now.preset->id} : std::nullopt))
        presets.showChosen();
}

std::optional<ListSide::Owned> EffectPresetList::inHand() const
{
    if (wasFolderPressed && chosen.kind == SoundFolder::Kind::own)
        return ListSide::Owned{std::nullopt, chosen.name, effect.shownName(chosen), effect.presets().in(chosen).size(),
                               effect.effect().index()};
    const auto now = effect.inUse();
    if (!now.preset || !now.preset->isOwn())
        return std::nullopt;
    return ListSide::Owned{.sound = now.preset->id,
                           .shownName = nameWithFolder(toText(now.preset->name), effect.shownName(now.preset->folder)),
                           .list = effect.effect().index()};
}

Status EffectPresetList::deleteOwned(const ListSide::Owned& owned)
{
    const auto isGone = owned.isFolder() ? effect.deleteFolder(owned.folder) : effect.deletePreset();
    onChange();
    return isGone;
}

void EffectPresetList::resized()
{
    auto area = getLocalBounds();
    side.setBounds(area.removeFromRight(ButtonShelf::sideWidth));
    area.removeFromRight(2 * look::size::gap);
    folders.setBounds(area.removeFromLeft(ButtonShelf::foldersWidth));
    area.removeFromLeft(ButtonShelf::gapBetweenShelves);
    presets.setBounds(area);
}

} // namespace iconsequence::mixer
