#include "core/support/Text.h"

#include <doctest/doctest.h>

using namespace iconsequence;

TEST_CASE("characters are counted, not bytes")
{
    CHECK(characterCount("") == 0);
    CHECK(characterCount("Bass 1") == 6);
    CHECK(characterCount("Caf\xc3\xa9") == 4);             // An e with an accent takes two bytes.
    CHECK(characterCount("\xe2\x99\xaa\xf0\x9f\x8e\xb9") == 2); // A note takes three and a keyboard four.
}
