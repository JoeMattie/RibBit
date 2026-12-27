#include "Scrolling.h"

namespace iconsequence::songs {

namespace {
constexpr int columnWidth = look::size::slotWidth;

int firstWholeAt(int position)
{
    return (position + columnWidth - 1) / columnWidth;
}
} // namespace

int Scrolling::wholeInWindow() const
{
    return window / columnWidth;
}

int Scrolling::restWith(int firstWhole) const
{
    const int end = std::max(places * columnWidth - window, 0);
    const int cutOffBefore = window % columnWidth / 2;
    return std::clamp(firstWhole * columnWidth - cutOffBefore, 0, end);
}

int Scrolling::restAfter(int position, int way) const
{
    const int first = firstWholeAt(position), nearest = restWith(first);
    if (way > 0 && nearest < position)
        return restWith(first + 1);
    if (way < 0 && nearest > position)
        return restWith(first - 1);
    if (way != 0)
        return nearest;

    const int before = nearest <= position ? nearest : restWith(first - 1);
    const int after = nearest >= position ? nearest : restWith(first + 1);
    const int lastWhole = (position + window) / columnWidth - 1;
    const auto keepsWhole = [&](int rest) {
        return first > lastWhole || (isWhole(first, rest) && isWhole(lastWhole, rest));
    };
    const bool beforeKeeps = keepsWhole(before), afterKeeps = keepsWhole(after);
    if (beforeKeeps != afterKeeps)
        return beforeKeeps ? before : after;
    // Equally near goes on to the later rest.
    return position - before < after - position ? before : after;
}

int Scrolling::restAfterPage(int position, int way) const
{
    return restWith(firstWholeAt(position) + way * (wholeInWindow() - 1));
}

int Scrolling::restToShow(int place, int position, bool withWhatComesNext) const
{
    const bool showNext = withWhatComesNext && place + 1 < places && wholeInWindow() > 1;
    if (isWhole(place, position) && (!showNext || isWhole(place + 1, position)))
        return position;
    const bool isToTheLeft = place * columnWidth < position;
    const int wholeBefore = showNext && wholeInWindow() == 2 ? 0 : 1;
    return restWith(isToTheLeft || withWhatComesNext ? place - wholeBefore : place + 2 - wholeInWindow());
}

bool Scrolling::isWhole(int place, int position) const
{
    return place * columnWidth >= position && (place + 1) * columnWidth <= position + window;
}

} // namespace iconsequence::songs
