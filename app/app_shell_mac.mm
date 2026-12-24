// Built only for the Mac: JUCE goes by the end of this file's name.
#include "shell/DoubleClickTime.h"

#import <AppKit/AppKit.h>

double iconsequence::systemDoubleClickTime()
{
    return NSEvent.doubleClickInterval * 1000.0;
}
