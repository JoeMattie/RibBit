#include "OverloadWatch.h"

#include <algorithm>
#include <numeric>

namespace iconsequence {

namespace {
// Measured on a Mac with songs made heavier step by step. The first dropouts came at average loads between 63% for a
// song whose notes all begin together and 97% for a perfectly even one. A full song is near 6% there.
constexpr double closeFrom = 0.6;
constexpr double closeUntil = 0.5;

// One dropout alone can come from opening a device. At a low load, another program is the likely cause.
constexpr int dropoutsThatCount = 3;
constexpr double heavyFrom = 0.5;
} // namespace

void OverloadWatch::update(const Check& newest)
{
    std::rotate(latest.begin(), latest.end() - 1, latest.end());
    latest.front() = newest;

    const auto load = averageLoad();
    const auto twoSecondsOfHistory =
        std::all_of(latest.begin(), latest.begin() + checksPerSecond * 2,
                    [](const Check& check) { return check.secondsMade > 0; });
    const auto staysClose = [this] {
        for (int checks = 0; checks <= 2 * checksPerSecond; ++checks)
            if (averageLoad(checks) >= closeUntil)
                return true;
        return false;
    };
    isClose = isClose ? staysClose()
                      : load >= closeFrom && averageLoad(1) >= closeFrom && averageLoad(2) >= closeFrom &&
                            twoSecondsOfHistory;

    const auto dropouts = std::accumulate(latest.begin(), latest.end(), 0,
                                          [](int sum, const Check& check) { return sum + check.dropouts; });
    isDroppingOut = isDroppingOut ? dropouts > 0 : dropouts >= dropoutsThatCount && load >= heavyFrom;
}

Overload OverloadWatch::state() const
{
    if (isDroppingOut)
        return Overload::droppingOut;
    return isClose ? Overload::closeToLimit : Overload::none;
}

double OverloadWatch::averageLoad(int checks) const
{
    const auto first = latest.begin() + checks;
    double taken = 0;
    double made = 0;
    for (auto check = first; check != first + checksPerSecond; ++check) {
        taken += check->secondsTaken;
        made += check->secondsMade;
    }
    return made > 0 ? taken / made : 0;
}

} // namespace iconsequence
