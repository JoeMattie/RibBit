#include "songfile/format/tests/Environment.h"

#include <cstdlib>

namespace iconsequence::test {

std::string environmentText(const char* name)
{
#ifdef _WIN32
    // Microsoft's compiler refuses std::getenv.
    char* found = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&found, &size, name) != 0 || !found)
        return {};
    const std::string text(found);
    std::free(found);
    return text;
#else
    const char* const found = std::getenv(name);
    return found ? found : "";
#endif
}

double fromEnvironment(const char* name, double normal)
{
    const std::string text = environmentText(name);
    return text.empty() ? normal : std::atof(text.c_str());
}

bool showsProgress()
{
#ifdef _WIN32
    return true;
#else
    return fromEnvironment("ICONSEQUENCE_PROGRESS", 0) > 0;
#endif
}

} // namespace iconsequence::test
