#pragma once

namespace iconsequence {

// Whether the key that the app gets right now has been down for a while, as far as the system tells. It also knows of
// keys that went down in a window of the system. Windows tells no program: there, LastInput looks for itself.
// See app_shell_mac.mm and app_shell_windows.cpp.
bool systemRepeatsKey();

} // namespace iconsequence
