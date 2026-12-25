#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "app.h"
#include "shell/LastInput.h"

int main(int argumentCount, char** arguments)
{
    const juce::ScopedJuceInitialiser_GUI juceIsReady;
    iconsequence::LastInput::isAppInFront = [] { return true; };
    return doctest::Context(argumentCount, arguments).run();
}
