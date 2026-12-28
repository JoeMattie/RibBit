#pragma once

#include "../controls/DragOnto.h"

#include <filesystem>

namespace iconsequence {

// A song, and an entry of the same view that leads to the folder it goes into.
using SongDrag = DragOnto<std::filesystem::path, std::filesystem::path>;

} // namespace iconsequence
