#pragma once

#include <array>
#include <cstddef>

namespace iconsequence::mixer {

// What the screen of a pumper shows.
enum class ViewOfPumper { pump, spectrum, frogs };

struct ViewInTurn {
    ViewOfPumper view;
    const char* id;      // In the settings of this computer.
    const char* tooltip; // Of the key View, when a press on it shows this one next.
};

// In the order of the key View, which begins again after the last one. The first one is there until somebody presses
// it.
inline constexpr std::array viewsOfPumper{
    ViewInTurn{ViewOfPumper::pump, "pump", "Shows on the screen what the pumping does to the sound."},
    ViewInTurn{ViewOfPumper::spectrum, "spectrum", "Shows on the screen how loud the low and high tones are."},
    ViewInTurn{ViewOfPumper::frogs, "frogs", "Shows the frogs on the screen."}};

constexpr const ViewInTurn& viewAfter(ViewOfPumper shown)
{
    for (std::size_t place = 0; place + 1 < viewsOfPumper.size(); ++place)
        if (viewsOfPumper[place].view == shown)
            return viewsOfPumper[place + 1];
    return viewsOfPumper.front();
}

} // namespace iconsequence::mixer
