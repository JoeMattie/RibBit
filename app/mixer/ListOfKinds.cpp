#include "ListOfKinds.h"
#include "EffectNames.h"
#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

namespace {
class NamesInMenu final : public juce::PopupMenu::CustomComponent {
public:
    explicit NamesInMenu(const juce::String& bothNames) : names(bothNames) {}

    void getIdealSize(int& width, int& height) override
    {
        height = look::size::touchTarget;
        width = look::widthOf(namesIn({})) + 2 * besideNames;
    }
    void paint(juce::Graphics& g) override
    {
        getLookAndFeel().drawPopupMenuItem(g, getLocalBounds(), false, true, isItemHighlighted(), false, false, {}, {},
                                           nullptr, nullptr);
        namesIn(isItemHighlighted() ? look::colour::textOnActive : look::colour::text)
            .draw(g, getLocalBounds().withTrimmedLeft(besideNames).toFloat());
    }

private:
    juce::AttributedString namesIn(juce::Colour colour) const
    {
        return look::strongBeforeBracket(names, look::font::body(), colour);
    }

    static constexpr int besideNames = 18;
    const juce::String names;
};
} // namespace

void ListOfKinds::open(juce::Component& button, int place, std::function<bool()> isStillEmpty,
                       std::function<void(const EffectKind&)> onChoose)
{
    juce::PopupMenu menu;
    const auto section = [&](const char* heading, std::initializer_list<Effect> effects) {
        menu.addSectionHeader(heading);
        for (const auto& effect : effects) {
            if (!canStandIn(effect, rackOf(place)))
                continue;
            const auto* kind = kindOf(effect);
            const int item = static_cast<int>(kind - effectKinds().data()) + 1;
            const auto names = bothNamesOf(*kind);
            menu.addCustomItem(item, std::make_unique<NamesInMenu>(names), nullptr, names);
        }
    };
    section("Space & Movement", {Delay{}, Reverb{}, Chorus{}, Flanger{}, Tremolo{}});
    section("Drive & Tone", {TubeDrive{}, Distortion{}, Fuzz{}, Amp{}});
    menu.addColumnBreak();
    section("Sound Tools", {Eq{}, TrackFilter{}, Compressor{}, Pumper{}, Gate{}, Maximizer{}});
    section("Lo-Fi & Special FX", {Crusher{}, TinySpeaker{}, Vinyl{}, RingMod{}, Stutter{}});
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(button).withStandardItemHeight(look::size::touchTarget);
    opened = std::make_shared<Opened>();
    menu.showMenuAsync(options, [list = std::weak_ptr{opened}, isEmpty = std::move(isStillEmpty),
                                 choose = std::move(onChoose)](int chosen) {
        if (const auto stillThere = list.lock())
            stillThere->isOnScreen = false;
        // The news of another song may come only with the question, and closes the list then.
        if (chosen != 0 && !list.expired() && isEmpty() && !list.expired())
            choose(effectKinds()[static_cast<size_t>(chosen - 1)]);
    });
}

void ListOfKinds::close()
{
    const auto closing = std::exchange(opened, nullptr);
    if (closing != nullptr && closing->isOnScreen)
        juce::PopupMenu::dismissAllActiveMenus(); // Only one can be open at a time.
}

} // namespace iconsequence::mixer
