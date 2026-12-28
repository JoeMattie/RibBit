#include "LessMovement.h"

namespace iconsequence {

#if !JUCE_MAC && !JUCE_WINDOWS
bool systemShowsLessMovement()
{
    return false; // Unknown.
}
#endif

} // namespace iconsequence
