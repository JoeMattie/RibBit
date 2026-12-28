#pragma once

#include <cstdio>
#include <cstdlib>
#include <iostream>

namespace iconsequence::test {

/// Ends a test program with the result of its tests. On Windows, the global objects stay as they are. Windows can start
/// one more thread while a program ends, for example after its MP3 encoder was used. At the start of each thread, the
/// thread_local streams of doctest are made, and they need global objects of the standard library.
inline int endWith(int result)
{
#ifdef _WIN32
    std::cout.flush();
    std::cerr.flush();
    std::fflush(nullptr);
    std::_Exit(result);
#else
    return result;
#endif
}

} // namespace iconsequence::test
