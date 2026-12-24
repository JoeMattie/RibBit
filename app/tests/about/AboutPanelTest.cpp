#include "app.h"

#include "about/AboutPanel.h"
#include "shell/LargePanel.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
juce::Label* findLabel(const juce::Component& parent)
{
    for (auto* child : parent.getChildren())
        if (auto* label = dynamic_cast<juce::Label*>(child))
            return label;
    return nullptr;
}
} // namespace

TEST_CASE("About says which version and commit this is, with room for all of it")
{
    auto content = std::make_unique<AboutPanel>();
    const auto& about = *content;
    LargePanel panel{"About", std::move(content)};
    panel.setBounds(layout::areaBounds().largePanel.withZeroOrigin());

    const auto* build = findLabel(about);
    REQUIRE(build != nullptr);
    CHECK(build->getText().startsWith("Version 0."));
    CHECK(build->getText().contains(", commit "));

    const auto longest = juce::String{"Version 10.10.10, commit 1234567 with changes"};
    CHECK(juce::GlyphArrangement::getStringWidth(build->getFont(), longest) < static_cast<float>(build->getWidth()));
    CHECK(about.getLocalBounds().contains(build->getBounds()));
    for (const auto* other : about.getChildren())
        CHECK((other == build || !other->getBounds().intersects(build->getBounds())));
}
