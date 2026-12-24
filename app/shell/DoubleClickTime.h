#pragma once

namespace iconsequence {

// The longest time between two presses that belong together, in milliseconds. A person can set it in
// the system. Each system has a small file for this: app_shell_mac.mm and app_shell_windows.cpp.
double systemDoubleClickTime();

// Makes JUCE go by that time instead of by its own, which is the same for everyone.
void useSystemDoubleClickTime(double (*ask)() = systemDoubleClickTime);

} // namespace iconsequence
