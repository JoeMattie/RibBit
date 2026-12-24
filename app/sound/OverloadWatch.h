#pragma once

namespace iconsequence {

// How well the computer keeps up with making the sound.
enum class Overload { none, closeToLimit, droppingOut };

// Judges that from what each check of the sound device finds. Coming needs more than going away, so that nothing
// flickers while the load moves around a limit.
class OverloadWatch {
public:
    static constexpr int checksPerSecond = 2;

    // Since the check before.
    struct Check {
        double secondsTaken = 0; // To make the blocks of sound.
        double secondsMade = 0;  // How long those blocks play.
        int dropouts = 0;
    };

    void update(const Check&);

    Overload state() const;
    // Over the last second. 1 when making the sound takes as long as playing it.
    double averageLoad() const { return averageLoad(0); }

private:
    static constexpr int secondsWithoutDropouts = 5;

    double averageLoad(int secondsAgo) const;

    std::array<Check, secondsWithoutDropouts * checksPerSecond> latest; // The newest first.
    bool isClose = false;
    bool isDroppingOut = false;
};

} // namespace iconsequence
