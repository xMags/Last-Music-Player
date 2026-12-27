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
{
    connect(&m_deps.addons, &AddonList::changed, this, &AddonHomeRows::followList);
    connect(&m_deps.mode, &mode::ModeService::changed, this, &AddonHomeRows::followMode);
}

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

std::optional<AddonRow> AddonHomeRows::category(QLatin1StringView category, catalog::ResourceType type,
                                                const QString& country) const
{
    const auto isWanted = [category, type](const AddonRow& row) {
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

    if (wantsRows) {
        m_deps.client.homeRows(connection, country)
            .then(this, [this, key, request](const Result<QList<AddonRow>>& rows) {
                if (Known* answered = takeAnswer(key, request)) {
                    // A failure keeps the rows of the answer before.
                    answered->rows = rows.valueOr(std::move(answered->rows));
                    emit changed();
                }
            });
    }
    if (wantsMoods) {
        m_deps.client.moods(connection, listeners).then(this, [this, key, request](const Result<AddonMoods>& moods) {
            if (Known* answered = takeAnswer(key, request)) {
                answered->moods = moods.valueOr(std::move(answered->moods));
                emit changed();
            }
        });
    }
}

AddonHomeRows::Known* AddonHomeRows::takeAnswer(const Key& key, std::uint64_t request)
{
    const auto known = m_known.find(key);
    if (known == m_known.end() || known->request != request) {
        return nullptr;
    }
    --known->answersToCome;
    return &known.value();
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
    emit changed();
}

bool AddonHomeRows::inUse() const
{
    return m_deps.mode.mode() == mode::SourceMode::Addons;
}

bool AddonHomeRows::isOld(const Key& key) const
{
    const auto known = m_known.constFind(key);
    const auto interval = static_cast<std::uint64_t>(RefreshInterval.count());
    return known == m_known.cend() || m_deps.clock.nowMilliseconds() - known->askedAt >= interval;
}

} // namespace lmp::core::addon
