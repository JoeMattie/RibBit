#pragma once

namespace iconsequence {

// Whether the person has asked the system for less movement on the screen, so that what only looks nice rests. Each
// system has a small file for this: app_shell_mac.mm and app_shell_windows.cpp.
bool systemShowsLessMovement();

} // namespace iconsequence
