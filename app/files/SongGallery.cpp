#include "SongGallery.h"
#include "../controls/Icons.h"
#include "PathText.h"
#include "SharpSquare.h"

namespace iconsequence {

namespace {
using Kind = SongBrowser::Row::Kind;

constexpr int inRow = 4;
constexpr int margin = 13; // At the left, above and below
constexpr int squareSize = 168;
constexpr int pictureSize = 156;
constexpr int entryHeight = 214;
constexpr int stepAcross = 180;
constexpr int stepDown = 228;
constexpr int nameHeight = 22;
constexpr int detailHeight = 16;
constexpr int spaceAboveName = 4;
constexpr int signSize = 64;

juce::Rectangle<int> placeOnBoard(int entry)
{
    return {margin + entry % inRow * stepAcross, margin + entry / inRow * stepDown, squareSize, entryHeight};
}

Icon signFor(Kind kind)
{
    switch (kind) {
    case Kind::above:
    case Kind::folder:
        return Icon::folder;
    case Kind::drive:
        return Icon::drive;
    case Kind::song:
        break;
    }
    return Icon::song;
}

// Icons are drawn for buttons, and never larger than there.
void drawLargeSign(juce::Graphics& g, Icon sign, juce::Rectangle<int> area)
{
    constexpr float larger = 2;
    const juce::Graphics::ScopedSaveState before{g};
    g.addTransform(juce::AffineTransform::scale(larger));
    drawIcon(g, sign, area.withSizeKeepingCentre(signSize, signSize).toFloat() / larger);
}

// The small line below the name of a song.
juce::String detailOf(const SongBrowser& browser, const SongBrowser::Row& song)
{
    const auto mark = openMark(browser, song);
    const auto open = browser.openFileIn(song), other = browser.otherFileIn(song);
    const auto isNewestAlone = (open.empty() || other.empty()) && (open.empty() ? other : open) == song.path;
    if (mark.isNotEmpty() && !isNewestAlone) // It says which version is open, and there is no room for more.
        return mark;
    const auto detail = mark.isNotEmpty() ? mark : daySaved(song);
    const auto versions = versionsOf(song);
    return versions.isEmpty() ? detail : detail + juce::String::fromUTF8(" \xc2\xb7 ") + versions;
}
} // namespace

// All of them on one plate, which the view moves. It takes the mouse for all of them.
class SongGallery::Board final : public juce::Component, public juce::TooltipClient {
public:
    explicit Board(SongGallery& ownerToUse) : owner(ownerToUse) {}

    void mouseDown(const juce::MouseEvent& event) override { owner.clicked(entryAt(event.getPosition()), event); }
    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        owner.doubleClicked(entryAt(event.getPosition()));
    }
    juce::String getTooltip() override { return owner.tooltipOf(entryAt(getMouseXYRelative())); }

    int entryAt(juce::Point<int> place) const // -1 beside them.
    {
        const auto column = (place.x - margin) / stepAcross;
        const auto entry = (place.y - margin) / stepDown * inRow + column;
        const auto isOnOne = column < inRow && entry < owner.size() && placeOnBoard(entry).contains(place);
        return isOnOne ? entry : -1;
    }

private:
    SongGallery& owner;
};

class SongGallery::Entry final : public juce::Component {
public:
    explicit Entry(SongGallery& ownerToUse) : owner(ownerToUse) { setInterceptsMouseClicks(false, false); }

    void show(int newNumber)
    {
        entry = newNumber;
        setBounds(placeOnBoard(entry));
        repaint();
    }
    int number() const { return entry; }

    void paint(juce::Graphics& g) override { owner.paintEntry(g, *this); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    class Handler;

    SongGallery& owner;
    int entry = 0;
};

class SongGallery::Entry::Handler final : public juce::AccessibilityHandler {
public:
    explicit Handler(Entry& entryToUse)
        : AccessibilityHandler(entryToUse, juce::AccessibilityRole::listItem,
                               juce::AccessibilityActions{}
                                   .addAction(juce::AccessibilityActionType::focus,
                                              [&entryToUse] { entryToUse.owner.choose(entryToUse.entry); })
                                   .addAction(juce::AccessibilityActionType::press,
                                              [&entryToUse] { entryToUse.owner.openChosen(entryToUse.entry); })),
          shown(entryToUse)
    {
    }

    juce::String getTitle() const override
    {
        const auto* row = shown.owner.rowAt(shown.entry);
        return row != nullptr ? textForScreenReader(shown.owner.browser, *row) : juce::String{};
    }
    juce::AccessibleState getCurrentState() const override
    {
        const auto state = AccessibilityHandler::getCurrentState().withSelectable();
        return shown.owner.chosenEntry() == shown.entry ? state.withSelected() : state;
    }

private:
    Entry& shown;
};

std::unique_ptr<juce::AccessibilityHandler> SongGallery::Entry::createAccessibilityHandler()
{
    return std::make_unique<Handler>(*this);
}

class SongGallery::View final : public juce::Viewport {
public:
    std::function<void()> onMove;

private:
    void visibleAreaChanged(const juce::Rectangle<int>&) override { onMove(); }
};

SongGallery::SongGallery(SongBrowser& songBrowser, Disk& disk)
    : browser(songBrowser), icons(disk), board(std::make_unique<Board>(*this)), view(std::make_unique<View>()),
      drag(*view, *view,
           {.entryOn = [this](auto& press) { return songOn(press); },
            .targetAt = [this](auto place) -> std::optional<std::filesystem::path> {
                const auto* row = rowAt(folderAt(place));
                return row != nullptr ? std::optional{row->path} : std::nullopt;
            },
            .areaAt = [this](auto place) -> std::optional<juce::Rectangle<int>> {
                const auto entry = folderAt(place);
                return entry < 0 ? std::nullopt : std::optional{view->getLocalArea(board.get(), placeOnBoard(entry))};
            }})
{
    drag.changed = [this] { repaint(); };
    drag.dropped = [this](const auto& song, const auto& folder) {
        if (const auto* onto = entryOf(rows, folder))
            if (const auto* moved = entryOf(rows, song)) // With the files that the entry has now, as it is seen.
                browser.moveSong(*moved, *onto);
    };
    setTitle("Folders and songs");
    setWantsKeyboardFocus(true);
    view->setWantsKeyboardFocus(false); // The gallery takes the keys.
    view->setScrollBarsShown(true, false);
    view->setScrollBarThickness(scrollBarOfSongs);
    view->setViewedComponent(board.get(), false);
    view->onMove = [this] { placeEntries(); };
    icons.onNewIcon = [this] { repaint(); };
    addAndMakeVisible(*view);
}

SongGallery::~SongGallery()
{
    view->onMove = [] {};
}

const SongGallery::Row* SongGallery::rowAt(int entry) const
{
    return juce::isPositiveAndBelow(entry, size()) ? &rows[static_cast<size_t>(entry)] : nullptr;
}

int SongGallery::chosenEntry() const
{
    const auto* chosen = browser.chosen();
    const auto found = chosen != nullptr ? std::ranges::find(rows, chosen->path, &Row::path) : rows.end();
    return found == rows.end() ? -1 : static_cast<int>(found - rows.begin());
}

std::optional<SongDrag::Entry> SongGallery::songOn(const juce::MouseEvent& press) const
{
    const auto* row = rowAt(board->entryAt(press.getEventRelativeTo(board.get()).getPosition()));
    if (row == nullptr || row->kind != Kind::song)
        return std::nullopt;
    return SongDrag::Entry{row->path, row->name};
}

int SongGallery::folderAt(juce::Point<int> placeInView) const
{
    const auto entry = board->entryAt(board->getLocalPoint(view.get(), placeInView));
    const auto* row = rowAt(entry);
    return row != nullptr && !browser.folderBehind(*row).empty() ? entry : -1;
}

void SongGallery::refresh()
{
    // Somebody who has scrolled away from the chosen song stays there while the folder is the same.
    const auto isElsewhere = std::exchange(visit, browser.visits()) != browser.visits();
    const auto [first, end] = entriesInView();
    const auto before = chosenEntry();
    const auto wasInView = before >= first && before < end;
    const auto isNew = isElsewhere || rows.empty();
    if (isElsewhere) {
        icons.startAgain();
        view->setViewPosition(0, 0);
    }
    rows = browser.rows();
    if (const auto* carried = drag.carried(); carried != nullptr && entryOf(rows, *carried) == nullptr)
        drag.stop();
    resized();
    placeEntries();
    if (isNew || (wasInView && chosenEntry() != before && drag.carried() == nullptr))
        showChosen();
    message = browser.message();
    tellScreenReader(*this, message);
    repaint();
}

void SongGallery::showChosen()
{
    const auto entry = chosenEntry();
    if (entry < 0)
        return;
    const auto place = placeOnBoard(entry).expanded(0, margin);
    const auto top = view->getViewPositionY();
    const auto lowest = place.getBottom() - view->getViewHeight();
    view->setViewPosition(0, juce::jmax(lowest, juce::jmin(top, place.getY())));
}

juce::Rectangle<int> SongGallery::placeOf(int entry) const
{
    return getLocalArea(board.get(), placeOnBoard(entry));
}

// Clicks and keys

void SongGallery::choose(int entry)
{
    const auto* row = rowAt(entry);
    browser.choose(row != nullptr ? row->path : std::filesystem::path{});
    showChosen();
    repaint();
    if (auto* handler = getAccessibilityHandler())
        handler->notifyAccessibilityEvent(juce::AccessibilityEvent::rowSelectionChanged);
}

void SongGallery::openChosen(int entry)
{
    choose(entry);
    browser.openChosen();
}

void SongGallery::clicked(int entry, const juce::MouseEvent& click)
{
    const auto* row = rowAt(entry);
    const auto mayChoose = clicks.mayChoose(click, row != nullptr ? row->path : std::filesystem::path{}, visit);
    if (row != nullptr)
        choose(mayChoose ? entry : -1);
}

void SongGallery::doubleClicked(int entry)
{
    const auto* row = rowAt(entry);
    if (row != nullptr && clicks.isDoubleClickOn(row->path))
        openChosen(entry);
}

bool SongGallery::keyPressed(const juce::KeyPress& key)
{
    using juce::KeyPress;
    const auto chosen = chosenEntry();
    if (chosen >= 0 && key.isKeyCode(KeyPress::returnKey))
        return browser.openChosen(), true;
    if (chosen >= 0 && (key.isKeyCode(KeyPress::deleteKey) || key.isKeyCode(KeyPress::backspaceKey)))
        return browser.deleteChosen(), true;

    const auto last = size() - 1;
    const auto rowsInView = juce::jmax(1, view->getViewHeight() / stepDown);
    // Up and down stay in their column, but the last row can be shorter.
    const auto byRows = [&](int count) {
        const auto row = juce::jlimit(0, last / inRow, chosen / inRow + count);
        return juce::jmin(last, row * inRow + chosen % inRow);
    };
    const std::pair<int, std::function<int()>> targets[] = {
        {KeyPress::leftKey, [&] { return juce::jmax(0, chosen - 1); }},
        {KeyPress::rightKey, [&] { return juce::jmin(last, chosen + 1); }},
        {KeyPress::upKey, [&] { return byRows(-1); }},
        {KeyPress::downKey, [&] { return byRows(1); }},
        {KeyPress::pageUpKey, [&] { return byRows(-rowsInView); }},
        {KeyPress::pageDownKey, [&] { return byRows(rowsInView); }},
        {KeyPress::homeKey, [] { return 0; }},
        {KeyPress::endKey, [&] { return last; }},
    };
    const auto isPressed = [&key](const auto& target) { return key.isKeyCode(target.first); };
    const auto target = std::ranges::find_if(targets, isPressed);
    if (target == std::end(targets))
        return false;
    if (!rows.empty())
        choose(chosen < 0 && !key.isKeyCode(KeyPress::endKey) ? 0 : target->second());
    return true;
}

juce::String SongGallery::tooltipOf(int entry) const
{
    const auto* row = rowAt(entry);
    if (row == nullptr)
        return {};
    if (row->where.isNotEmpty())
        return row->where;
    return juce::GlyphArrangement::getStringWidthInt(look::font::body(), row->name) > squareSize ? row->name
                                                                                               : juce::String{};
}

// What is in view

std::pair<int, int> SongGallery::entriesInView() const
{
    const auto area = view->getViewArea();
    const auto first = juce::jmax(0, area.getY() - margin) / stepDown * inRow;
    const auto end = (juce::jmax(0, area.getBottom() - margin - 1) / stepDown + 1) * inRow;
    return {juce::jmin(first, size()), juce::jmin(end, size())};
}

// Those in view first, and then one page on each side of them.
std::vector<SongGallery::Row> SongGallery::songsToDraw() const
{
    const auto [first, end] = entriesInView();
    const auto page = end - first;
    std::vector<Row> songs;
    const auto add = [&](int from, int to) {
        for (int entry = juce::jmax(0, from); entry < juce::jmin(to, size()); ++entry)
            if (const auto& row = rows[static_cast<size_t>(entry)]; row.kind == Kind::song)
                songs.push_back(row);
    };
    add(first, end);
    add(end, end + page);
    add(first - page, first);
    return songs;
}

void SongGallery::placeEntries()
{
    const auto [first, end] = entriesInView();
    entries.resize(static_cast<size_t>(end - first));
    for (int entry = first; auto& shown : entries) {
        if (shown == nullptr) {
            shown = std::make_unique<Entry>(*this);
            board->addAndMakeVisible(*shown);
        }
        shown->show(entry++);
    }
}

void SongGallery::resized()
{
    view->setBounds(getLocalBounds().reduced(1));
    const auto rowsOfEntries = (size() + inRow - 1) / inRow;
    const auto height = rowsOfEntries == 0 ? 0 : 2 * margin + (rowsOfEntries - 1) * stepDown + entryHeight;
    board->setSize(view->getWidth() - scrollBarOfSongs, juce::jmax(height, view->getHeight()));
}

void SongGallery::paint(juce::Graphics& g)
{
    g.fillAll(look::colour::page);
    g.setColour(look::colour::divider);
    g.drawRect(getLocalBounds());
    // Before the entries paint themselves, because only now the size of a pixel is known.
    const SharpSquare square{*this, g, {pictureSize, pictureSize}};
    icons.want(songsToDraw(), square.side, square.pixelsInUnit);
}

void SongGallery::paintOverChildren(juce::Graphics& g)
{
    const auto waysOut = rows.empty() ? 0 : placeOnBoard(size() - 1).getRight(); // Nothing else is there then.
    drawMessage(g, getLocalBounds().withTrimmedLeft(waysOut), message);
}

void SongGallery::paintEntry(juce::Graphics& g, const Entry& entry)
{
    const auto* row = rowAt(entry.number());
    if (row == nullptr)
        return;
    auto area = entry.getLocalBounds();
    const auto isChosen = chosenEntry() == entry.number();
    if (isChosen) {
        g.setColour(look::colour::active);
        g.fillRoundedRectangle(area.toFloat(), look::size::corner);
    } else if (row->path == drag.target()) {
        g.setColour(look::colour::control);
        g.fillRoundedRectangle(area.toFloat(), look::size::corner);
        g.setColour(look::colour::active);
        g.drawRoundedRectangle(area.toFloat().reduced(1), look::size::corner, 2);
    }
    paintIcon(g, entry, *row, area.removeFromTop(squareSize));
    area.removeFromTop(spaceAboveName);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::text);
    g.setFont(look::font::body());
    g.drawText(row->name, area.removeFromTop(nameHeight), juce::Justification::centred);
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::textQuiet);
    g.setFont(look::font::label());
    const auto detail = row->kind == Kind::song ? detailOf(browser, *row)
                                                : endThatFits(row->where, look::font::label(), area.getWidth());
    g.drawText(detail, area.removeFromTop(detailHeight), juce::Justification::centred);
}

void SongGallery::paintIcon(juce::Graphics& g, const Entry& entry, const Row& row, juce::Rectangle<int> area) const
{
    const auto isChosen = chosenEntry() == entry.number();
    if (!isChosen) {
        g.setColour(look::colour::divider);
        g.drawRect(area);
    }
    const auto place = area.withSizeKeepingCentre(pictureSize, pictureSize);
    const auto* picture = row.kind == Kind::song ? icons.find(row) : nullptr;
    if (picture != nullptr && picture->isValid())
        return SharpSquare{entry, g, place}.draw(g, *picture);
    if (row.kind == Kind::song && picture == nullptr) { // It is on its way.
        g.setColour(look::colour::behindSongPicture);
        return g.fillRect(place);
    }
    g.setColour(isChosen ? look::colour::textOnActive : look::colour::textQuiet);
    drawLargeSign(g, signFor(row.kind), area);
}

// For screen readers

class SongGallery::Table final : public juce::AccessibilityTableInterface {
public:
    explicit Table(const SongGallery& ownerToUse) : owner(ownerToUse) {}

    int getNumRows() const override { return owner.size(); }
    int getNumColumns() const override { return 1; }
    const juce::AccessibilityHandler* getHeaderHandler() const override { return nullptr; }
    const juce::AccessibilityHandler* getRowHandler(int row) const override
    {
        const auto isIt = [row](const auto& entry) { return entry->number() == row; };
        const auto found = std::ranges::find_if(owner.entries, isIt);
        return found != owner.entries.end() ? (*found)->getAccessibilityHandler() : nullptr;
    }
    const juce::AccessibilityHandler* getCellHandler(int, int) const override { return nullptr; }
    juce::Optional<Span> getRowSpan(const juce::AccessibilityHandler& handler) const override
    {
        const auto* entry = dynamic_cast<const Entry*>(&handler.getComponent());
        return entry != nullptr ? juce::makeOptional(Span{entry->number(), 1}) : juce::nullopt;
    }
    juce::Optional<Span> getColumnSpan(const juce::AccessibilityHandler&) const override { return Span{0, 1}; }
    void showCell(const juce::AccessibilityHandler&) const override {} // Only those in view have one.

private:
    const SongGallery& owner;
};

std::unique_ptr<juce::AccessibilityHandler> SongGallery::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::list, juce::AccessibilityActions{},
        juce::AccessibilityHandler::Interfaces{std::make_unique<Table>(*this)});
}

} // namespace iconsequence
