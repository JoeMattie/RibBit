#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "app.h"

int main(int argumentCount, char** arguments)
{
    const juce::ScopedJuceInitialiser_GUI juceIsReady;
    return doctest::Context(argumentCount, arguments).run();
}
