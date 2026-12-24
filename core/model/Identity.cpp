#include "core/model/Identity.h"

#include <atomic>

namespace iconsequence {

namespace {

std::atomic<std::uint64_t> lastNumber{0};

} // namespace

Identity::Identity() : number(lastNumber.fetch_add(1, std::memory_order_relaxed) + 1) {}

} // namespace iconsequence
