#include "tests/support/AllocationCount.h"

#include "core/support/MapCount.h"

#include <cstdlib>
#include <new>

namespace {

thread_local std::size_t allocations = 0;
thread_local std::size_t releases = 0;

void release(void* memory) noexcept
{
    if (memory)
        ++releases;
    std::free(memory);
}

} // namespace

std::size_t iconsequence::allocationsOnThisThread() noexcept
{
    return allocations + mapsMadeOnThisThread;
}

std::size_t iconsequence::releasesOnThisThread() noexcept
{
    return releases;
}

void* operator new(std::size_t size)
{
    ++allocations;
    if (void* memory = std::malloc(size == 0 ? 1 : size))
        return memory;
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept
{
    release(memory);
}

void operator delete(void* memory, std::size_t) noexcept
{
    release(memory);
}
