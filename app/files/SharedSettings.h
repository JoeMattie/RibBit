#pragma once

namespace iconsequence {

// The app's settings, in a file that all its running copies share. A moment after a change it reads the file again and
// writes only what this copy has changed. So the rest stays as another copy has left it.
//
// What another copy changes shows here only after the next start.
class SharedSettings final : public juce::PropertySet, private juce::Timer {
public:
    explicit SharedSettings(const juce::File&);
    ~SharedSettings() override;

    // At once, instead of a moment after the last change. It waits a moment for another copy that is writing.
    void writeNow();

    // The name of the lock that a copy holds while it writes into this file.
    static juce::String lockFor(const juce::File&);

private:
    void propertyChanged() override;
    void timerCallback() override;
    void write();

    const juce::File file;
    juce::InterProcessLock lock; // Two copies may write in the same moment.
    // What this copy has found in the file, or put there itself. Like there, names can differ only in case.
    juce::StringPairArray known{false};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SharedSettings)
};

} // namespace iconsequence
