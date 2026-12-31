#include "ui/search/SearchBoxViewModel.h"

#include <optional>
#include <utility>

#include "core/library/RecentSearches.h"
#include "core/library/TrackActions.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/search/SearchViewModel.h"
#include "ui/tracks/TrackMenuController.h"

namespace lmp::ui {

using core::SearchEntry;

SearchBoxViewModel::SearchBoxViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(parts)
{
    m_typing.setSingleShot(true);
    m_typing.setInterval(TypingDelayMs);
    connect(&m_typing, &QTimer::timeout, this, &SearchBoxViewModel::look);
    connect(&m_parts.results, &SearchViewModel::queryChanged, this, &SearchBoxViewModel::leave);
    connect(&m_parts.recent, &core::RecentSearches::changed, this, [this] {
        if (m_text.trimmed().isEmpty()) {
            showRecent();
        }
    });
    leave();
}

void SearchBoxViewModel::setText(const QString& text)
{
    if (text == m_text) {
        return;
    }
    m_text = text;
    emit textChanged();
    if (m_text.isEmpty()) {
        m_parts.results.clear();
    }
    refresh();
}

void SearchBoxViewModel::setInLibrary(bool inLibrary)
{
    if (inLibrary == m_wantsLibrary) {
        return;
    }
    m_wantsLibrary = inLibrary;
    emit placeChanged();
    if (!m_text.trimmed().isEmpty()) {
        look();
    }
}

void SearchBoxViewModel::refresh()
{
    setCurrent(-1);
    if (m_text.trimmed().isEmpty()) {
        showRecent();
        return;
    }
    // The last suggestions stay until there are new ones.
    if (m_state != QLatin1StringView("found")) {
        m_rows.setEntries({});
        setState(QStringLiteral("looking"));
    }
    m_typing.start();
}

void SearchBoxViewModel::showRecent()
{
    m_typing.stop();
    m_parts.suggester.cancel();
    const QList<SearchEntry> entries = m_parts.recent.entries();
    m_rows.setEntries(entries);
    setState(entries.isEmpty() ? QString() : QStringLiteral("recent"));
}

void SearchBoxViewModel::look()
{
    m_typing.stop();
    const auto place = inLibrary() ? SearchSuggester::Place::Library : SearchSuggester::Place::Everywhere;
    m_parts.suggester.look(m_text.trimmed(), place, [this](const SearchSuggester::Answer& answer) { take(answer); });
}

void SearchBoxViewModel::take(const SearchSuggester::Answer& answer)
{
    if (answer.matches.isEmpty() && answer.searches.isEmpty() && answer.isWaiting) {
        return;
    }
    QList<SearchEntry> entries;
    for (const core::catalog::SuggestedSearch& search : answer.searches) {
        entries.append(SearchEntry::ofWords(search.words, search.shown));
    }
    entries.append(answer.matches);

    const SearchEntry* chosen = m_rows.entryAt(m_current);
    const QString chosenKey = chosen != nullptr ? chosen->key() : QString();
    m_rows.setEntries(entries, m_text.trimmed());
    // The row that was chosen may have moved.
    int current = -1;
    for (int row = 0; row < m_rows.count() && !chosenKey.isEmpty(); ++row) {
        if (m_rows.entryAt(row)->key() == chosenKey) {
            current = row;
            break;
        }
    }
    setCurrent(current);
    if (!entries.isEmpty()) {
        setState(QStringLiteral("found"));
    } else {
        setState(answer.hasFailed ? QStringLiteral("failed") : QStringLiteral("nothing"));
    }
}

void SearchBoxViewModel::moveCurrent(int step)
{
    // None is one more place, before the first row.
    const int places = m_rows.count() + 1;
    setCurrent((m_current + 1 + step + places) % places - 1);
}

void SearchBoxViewModel::submit()
{
    if (m_current >= 0) {
        open(m_current);
        return;
    }
    if (!m_text.trimmed().isEmpty()) {
        m_parts.results.search(m_text);
        emit picked();
    }
}

void SearchBoxViewModel::open(int row)
{
    const SearchEntry* chosen = m_rows.entryAt(row);
    if (chosen == nullptr) {
        return;
    }
    // A copy: what follows changes the rows.
    const SearchEntry entry = *chosen;
    if (entry.kind == SearchEntry::Kind::Words) {
        m_parts.results.search(entry.words);
        emit picked();
        return;
    }

    m_parts.recent.add(entry);
    emit picked();
    if (entry.kind == SearchEntry::Kind::Song) {
        m_parts.actions.play(entry.song);
    } else if (entry.kind == SearchEntry::Kind::Library) {
        m_parts.navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), entry.page.kind},
                                                               {QStringLiteral("key"), entry.page.key},
                                                               {QStringLiteral("title"), entry.page.title}}));
    } else if (const std::optional<Route> route = catalog_routes::routeForItem(entry.item)) {
        m_parts.navigator.push(*route);
    }
}

void SearchBoxViewModel::remove(int row)
{
    if (const SearchEntry* entry = m_rows.entryAt(row)) {
        m_parts.recent.remove(entry->key());
    }
}

void SearchBoxViewModel::clearRecent()
{
    m_parts.recent.clear();
}

void SearchBoxViewModel::leave()
{
    if (m_text != m_parts.results.query()) {
        m_text = m_parts.results.query();
        emit textChanged();
    }
    setCurrent(-1);
    if (m_text.isEmpty()) {
        showRecent();
        return;
    }
    m_typing.stop();
    m_parts.suggester.cancel();
    m_rows.setEntries({});
    setState({});
}

bool SearchBoxViewModel::prepareSongMenu(int row)
{
    const SearchEntry* entry = m_rows.entryAt(row);
    if (entry == nullptr || entry->kind != SearchEntry::Kind::Song) {
        return false;
    }
    const QList<core::Track> songs = m_parts.actions.withLikes({entry->song});
    m_parts.trackMenu.prepare(songs.constFirst(), songs);
    return true;
}

CatalogCardModel* SearchBoxViewModel::onlineCard(int row)
{
    const SearchEntry* entry = m_rows.entryAt(row);
    if (entry == nullptr || entry->kind != SearchEntry::Kind::Online) {
        return nullptr;
    }
    m_menuCard.setItems({entry->item});
    return &m_menuCard;
}

QVariantMap SearchBoxViewModel::libraryPage(int row) const
{
    const SearchEntry* entry = m_rows.entryAt(row);
    if (entry == nullptr || entry->kind != SearchEntry::Kind::Library) {
        return {};
    }
    return {{QStringLiteral("kind"), entry->page.kind},
            {QStringLiteral("key"), entry->page.key},
            {QStringLiteral("title"), entry->page.title}};
}

void SearchBoxViewModel::reloadForSource()
{
    leave();
    emit placeChanged();
}

void SearchBoxViewModel::setState(const QString& state)
{
    if (state != m_state) {
        m_state = state;
        emit stateChanged();
    }
}

void SearchBoxViewModel::setCurrent(int row)
{
    if (row != m_current) {
        m_current = row;
        emit currentChanged();
    }
}

} // namespace lmp::ui
