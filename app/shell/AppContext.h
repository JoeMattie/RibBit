#pragma once

namespace iconsequence {

class PanelHost;

// Everything an area may use from the rest of the app. The shell owns it and it
// outlives every area.
struct AppContext {
    PanelHost& panels;
};

} // namespace iconsequence
