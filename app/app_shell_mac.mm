// Built only for the Mac: JUCE goes by the end of this file's name.
#include "shell/DoubleClickTime.h"
#include "shell/KeyRepeat.h"

#import <AppKit/AppKit.h>

double iconsequence::systemDoubleClickTime()
{
    return NSEvent.doubleClickInterval * 1000.0;
}

bool iconsequence::systemRepeatsKey()
{
    const NSEvent* event = NSApp.currentEvent;
    return event != nil && event.type == NSEventTypeKeyDown && event.isARepeat;
}
