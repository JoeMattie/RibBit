#include "export/render/NoTinyNumbers.h"

#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#elif defined(_M_ARM64)
#include <intrin.h>
#endif

namespace iconsequence {

namespace {

// Each processor has a register that says how it calculates.
#if defined(__x86_64__) || defined(_M_X64)
constexpr std::uint64_t tinyIsZero = 0x8040; // For what comes out, and for what goes in.

std::uint64_t mode()
{
    return _mm_getcsr();
}

void setMode(std::uint64_t wanted)
{
    _mm_setcsr(static_cast<unsigned>(wanted));
}
#elif defined(_M_ARM64)
constexpr std::uint64_t tinyIsZero = 1U << 24U;
constexpr int modeRegister = 0x5A20; // FPCR. Only the large header of Windows has a name for it.

std::uint64_t mode()
{
    return static_cast<std::uint64_t>(_ReadStatusReg(modeRegister));
}

void setMode(std::uint64_t wanted)
{
    _WriteStatusReg(modeRegister, static_cast<__int64>(wanted));
}
#elif defined(__aarch64__)
constexpr std::uint64_t tinyIsZero = 1U << 24U;

std::uint64_t mode()
{
    std::uint64_t now = 0;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(now));
    return now;
}

void setMode(std::uint64_t wanted)
{
    __asm__ __volatile__("msr fpcr, %0" : : "r"(wanted));
}
#else
constexpr std::uint64_t tinyIsZero = 0; // Only slower.

std::uint64_t mode()
{
    return 0;
}

void setMode(std::uint64_t) {}
#endif

} // namespace

NoTinyNumbers::NoTinyNumbers() noexcept : before(mode())
{
    setMode(before | tinyIsZero);
}

NoTinyNumbers::~NoTinyNumbers()
{
    setMode(before);
}

} // namespace iconsequence
