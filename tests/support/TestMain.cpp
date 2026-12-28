#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "tests/support/EndOfProgram.h"

int main(int argumentCount, char** arguments)
{
    return iconsequence::test::endWith(doctest::Context(argumentCount, arguments).run());
}
