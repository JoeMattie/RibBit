#pragma once

namespace iconsequence::songs {

// Gives a slot another pattern number by dragging up or down: the next one for each small piece of the way, or the
// tenth with Shift. As with the pitch of a note, the pieces are smaller than a slot.
class NumberDrag {
public:
    NumberDrag(int number, float y) : before(number), turnedAt(number), reached(number), turnedAtY(y), lastY(y) {}

    void moveTo(float y, bool byTens)
    {
        if (std::exchange(isByTens, byTens) != byTens) {
            turnedAt = reached;
            turnedAtY = lastY;
        }
        lastY = y;
        const int steps = static_cast<int>((turnedAtY - y) / wayForOneStep);
        reached = std::clamp(turnedAt + steps * (isByTens ? 10 : 1), 0, static_cast<int>(mostPatterns) - 1);
    }

    int number() const { return reached; }
    bool isOther() const { return reached != before; }

private:
    static constexpr float wayForOneStep = 8.0f;

    int before;
    int turnedAt; // Where Shift was last pressed or let go, so that this changes only what comes after it
    int reached;
    float turnedAtY;
    float lastY;
    bool isByTens = false;
};

} // namespace iconsequence::songs
