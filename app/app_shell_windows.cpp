// Built only for Windows: JUCE goes by the end of this file's name.
#include "shell/DoubleClickTime.h"
#include "shell/KeyRepeat.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

double iconsequence::systemDoubleClickTime()
{
    return GetDoubleClickTime();
}

bool iconsequence::systemRepeatsKey()
{
    return false;
}
