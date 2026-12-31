#include "core/addon/AddonHomeRows.h"

#include "core/addon/AddonItems.h"
#include "core/mode/ModeService.h"
#include "core/playback/PlaybackClock.h"

#include <QSet>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace lmp::core::addon {

namespace {

// Tells rows of the same title apart: by the addon's name, or by its address
// when the name is the same too.
void nameTwins(QList<AddonHomeRow>& rows, const QHash<QString, QString>& addressOfRow)
{
    const QList<AddonHomeRow> given = rows;
    for (AddonHomeRow& row : rows) {
        const QString& address = addressOfRow[row.key];
        const auto isTwin = [&](const AddonHomeRow& other) {
            return addressOfRow[other.key] != address && other.title.compare(row.title, Qt::CaseInsensitive) == 0;
        };
        if (std::none_of(given.cbegin(), given.cend(), isTwin)) {
            continue;
        }
        const bool sameName = std::any_of(given.cbegin(), given.cend(), [&](const AddonHomeRow& other) {
            return isTwin(other) && other.addonName == row.addonName;
        });
        row.title += QStringLiteral(" · ") + (sameName ? QUrl(address).authority() : row.addonName);
    }
}

[[nodiscard]] bool hasRows(const PlaybackAddon& addon)
{
    return addon.enabled && (addon.abilities.testFlag(AddonAbility::HomeRows) || addon.abilities.testFlag(AddonAbility::Moods));
}

// A row's one list, whatever it holds.
[[nodiscard]] catalog::Shelf shelfOf(const AddonRow& row, const QString& key)
{
    catalog::Shelf shelf;
    shelf.id = key;
    shelf.title = row.title;
    shelf.type = row.songs.isEmpty() ? row.cardType : catalog::ResourceType::Song;
    shelf.items = row.songs.isEmpty() ? row.cards : songCards(row.songs);
    return shelf;
}

} // namespace

AddonHomeRows::AddonHomeRows(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(dependencies)
    , m_retry(m_deps.clock.createTimer([this]() { load(); }))
{
    connect(&m_deps.addons, &AddonList::changed, this, &AddonHomeRows::followList);
    connect(&m_deps.mode, &mode::ModeService::changed, this, &AddonHomeRows::followMode);
}

AddonHomeRows::~AddonHomeRows() = default;

void AddonHomeRows::followAudience()
{
    emit changed();
    load();
}

void AddonHomeRows::load(const QString& country)
{
    ask(country, Ask::WhenOld);
}

bool AddonHomeRows::isWaiting(const QString& country) const
{
    return std::any_of(m_known.keyValueBegin(), m_known.keyValueEnd(), [&country](const auto& entry) {
        return entry.first.second == country && entry.second.answersToCome > 0;
    });
}

QList<AddonHomeRow> AddonHomeRows::rows() const
{
    QList<AddonHomeRow> rows;
    QHash<QString, QString> addressOfRow;
    const QString country = audience().country;
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        int ownRows = 0;
        for (const AddonRow& row : m_known.value({addon.id, country}).rows) {
            if (!row.category.isEmpty()) {
                continue;
            }
            if (++ownRows > home::MaxOwnRows) {
                break;
            }
            const QString key = KeyPrefix + addon.id + QLatin1Char(':') + row.id;
            rows.append({key, row.title, addon.name, shelfOf(row, key)});
            addressOfRow.insert(key, addon.baseUrl);
        }
    }
    nameTwins(rows, addressOfRow);
    return rows;
}

std::optional<AddonHomeRow> AddonHomeRows::row(const QString& key) const
{
    const QList<AddonHomeRow> all = rows();
    const auto found =
        std::find_if(all.cbegin(), all.cend(), [&key](const AddonHomeRow& row) { return row.key == key; });
    return found == all.cend() ? std::nullopt : std::optional(*found);
}

std::optional<AddonRow> AddonHomeRows::category(const QString& category, catalog::ResourceType type,
                                                const QString& country) const
{
    const auto isWanted = [&category, type](const AddonRow& row) {
        const bool holdsType = type == catalog::ResourceType::Song ? !row.songs.isEmpty()
            : type == catalog::ResourceType::Unknown               ? !row.countries.isEmpty()
                                                                   : row.cardType == type;
        return row.category == category && holdsType;
    };
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        const QList<AddonRow> rows = m_known.value({addon.id, country}).rows;
        const auto found = std::find_if(rows.cbegin(), rows.cend(), isWanted);
        if (found != rows.cend()) {
            return *found;
        }
    }
    return std::nullopt;
}

QList<catalog::Shelf> AddonHomeRows::tiles(QList<AddonMood> AddonMoods::*kind) const
{
    const QString country = audience().country;
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        const AddonMoods moods = m_known.value({addon.id, country}).moods;
        const QList<AddonMood>& found = moods.*kind;
        if (found.isEmpty()) {
            continue;
        }
        QList<catalog::Shelf> tiles;
        for (const AddonMood& mood : found) {
            catalog::Shelf tile;
            tile.id = TilePrefix + addon.id + QLatin1Char(':') + mood.id;
            tile.title = mood.title;
            tile.type = catalog::ResourceType::Playlist;
            tiles.append(std::move(tile));
        }
        return tiles;
    }
    return {};
}

QFuture<Result<AddonMoodPage>> AddonHomeRows::moodPage(const QString& tileId)
{
    const QString address = tileId.mid(TilePrefix.size());
    const QString addonId = address.section(QLatin1Char(':'), 0, 0);
    const QString moodId = address.section(QLatin1Char(':'), 1);
    for (const AddonConnection& connection : m_deps.addons.connections(AddonAbility::Moods)) {
        if (connection.addonId == addonId) {
            return m_deps.client.moodPage(connection, moodId, audience());
        }
    }
    return QtFuture::makeReadyValueFuture(
        Result<AddonMoodPage>(Failure::of(FailureKind::NotFound, QStringLiteral("the addon is gone"))));
}

void AddonHomeRows::ask(const QString& country, Ask when)
{
    if (!inUse()) {
        return;
    }
    QSet<QString> due;
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        if (hasRows(addon) && (when == Ask::Now || isOld({addon.id, country}))) {
            due.insert(addon.id);
        }
    }
    if (due.isEmpty()) {
        return;
    }
    for (const AddonConnection& connection : m_deps.addons.connections()) {
        if (due.contains(connection.addonId)) {
            askAddon(connection, country);
        }
    }
}

void AddonHomeRows::askAddon(const AddonConnection& connection, const QString& country)
{
    const AddonAbilities abilities = m_deps.addons.abilitiesOf(connection.addonId);
    const AddonAudience listeners = audience();
    // Only Home has tiles, not a country's page.
    const bool wantsMoods = abilities.testFlag(AddonAbility::Moods) && country == listeners.country;
    const bool wantsRows = abilities.testFlag(AddonAbility::HomeRows);
    const Key key{connection.addonId, country};
    const std::uint64_t request = ++m_lastRequest;
    Known& known = m_known[key];
    known.askedAt = m_deps.clock.nowMilliseconds();
    known.request = request;
    known.answersToCome = (wantsRows ? 1 : 0) + (wantsMoods ? 1 : 0);
    known.hasFailure = false;

    if (wantsRows) {
        m_deps.client.homeRows(connection, country)
            .then(this, [this, key, request](const Result<QList<AddonRow>>& rows) {
                takeAnswer(key, request, rows, &Known::rows);
            });
    }
    if (wantsMoods) {
        m_deps.client.moods(connection, listeners).then(this, [this, key, request](const Result<AddonMoods>& moods) {
            takeAnswer(key, request, moods, &Known::moods);
        });
    }
}

template <typename T>
void AddonHomeRows::takeAnswer(const Key& key, std::uint64_t request, const Result<T>& answer, T Known::*part)
{
    const auto known = m_known.find(key);
    if (known == m_known.end() || known->request != request) {
        return;
    }
    if (answer) {
        (*known).*part = answer.value();
    } else {
        known->hasFailure = true;
    }

    const bool isLast = --known->answersToCome == 0;
    const bool isBack = isLast && !known->hasFailure && known->failures > 0;
    if (isLast) {
        finishRequest(*known);
    }
    emit changed();
    if (isBack) {
        emit recovered();
    }
}

void AddonHomeRows::finishRequest(Known& known)
{
    known.failures = known.hasFailure ? known.failures + 1 : 0;
    planRetry();
}

void AddonHomeRows::planRetry()
{
    const QString country = audience().country;
    const std::uint64_t now = m_deps.clock.nowMilliseconds();
    std::optional<std::chrono::milliseconds> soonest;
    for (auto known = m_known.cbegin(); known != m_known.cend(); ++known) {
        if (known.key().second != country || known->failures == 0 || known->answersToCome > 0) {
            continue;
        }
        const std::chrono::milliseconds passed(now - known->askedAt);
        const std::chrono::milliseconds left = std::max(waitAfter(*known) - passed, std::chrono::milliseconds(0));
        soonest = std::min(soonest.value_or(left), left);
    }

    m_retry->stop();
    if (soonest) {
        m_retry->start(*soonest);
    }
}

void AddonHomeRows::followList()
{
    QSet<QString> asked;
    for (const PlaybackAddon& addon : m_deps.addons.addons()) {
        if (hasRows(addon)) {
            asked.insert(addon.id);
        }
    }
    m_known.removeIf([&asked](const QHash<Key, Known>::iterator& entry) { return !asked.contains(entry.key().first); });
    planRetry();
    // Also after a mere change of order.
    emit changed();
    ask(audience().country, Ask::Now);
}

void AddonHomeRows::followMode()
{
    if (inUse() || m_known.isEmpty()) {
        return;
    }
    m_known.clear();
    m_retry->stop();
    emit changed();
}

bool AddonHomeRows::inUse() const
{
    return m_deps.mode.mode() == mode::SourceMode::Addons;
}

bool AddonHomeRows::isOld(const Key& key) const
{
    const auto known = m_known.constFind(key);
    if (known == m_known.cend()) {
        return true;
    }
    const std::chrono::milliseconds passed(m_deps.clock.nowMilliseconds() - known->askedAt);
    return known->answersToCome == 0 && passed >= waitAfter(*known);
}

std::chrono::milliseconds AddonHomeRows::waitAfter(const Known& known)
{
    if (known.failures == 0) {
        return RefreshInterval;
    }
    std::chrono::milliseconds wait = FirstRetryAfter;
    for (int failure = 1; failure < known.failures && wait < RefreshInterval; ++failure) {
        wait *= 2;
    }
    return std::min(wait, RefreshInterval);
}

} // namespace lmp::core::addon
