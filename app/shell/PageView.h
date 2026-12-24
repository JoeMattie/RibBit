#pragma once

namespace iconsequence
{

struct AppContext;

// The one page: every area at its fixed place, scaled as a whole to fit the window.
class PageView final : public juce::Component
{
public:
    explicit PageView (AppContext&);
    ~PageView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Page;
    std::unique_ptr<Page> page;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PageView)
};

} // namespace iconsequence
