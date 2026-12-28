#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "app.h"
#include "shell/LastInput.h"
#include "tests/support/EndOfProgram.h"

namespace {

int runTests(int argumentCount, char** arguments)
{
    const juce::ScopedJuceInitialiser_GUI juceIsReady;
    iconsequence::LastInput::isAppInFront = [] { return true; };
    iconsequence::OtherPrograms::openPage = [](const juce::URL& page) {
        FAIL_CHECK("This would open a page in the browser: ", page.toString(true));
        return true;
    };
    iconsequence::OtherPrograms::isInNetwork = [] { return true; };
    iconsequence::OtherPrograms::showInFolder = [](const juce::File& file) {
        FAIL_CHECK("This would open a folder on the screen: ", file.getFullPathName());
    };
    return doctest::Context(argumentCount, arguments).run();
}

} // namespace

int main(int argumentCount, char** arguments)
{
    return iconsequence::test::endWith(runTests(argumentCount, arguments));
}
