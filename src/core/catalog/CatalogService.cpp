#include "core/catalog/CatalogService.h"
#include "core/app/PerfLog.h"

#include "core/account/AccountSessionService.h"
#include "core/account/PortablePreferenceSettings.h"
#include "core/addon/AddonItems.h"
#include "core/catalog/CatalogDetailParser.h"
#include "core/catalog/CatalogParser.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/db/AccountRepository.h"
#include "core/playback/PlaybackClock.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "core/text/CaseFold.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QPromise>

#include <memory>
#include <utility>

namespace lmp::core::catalog {

namespace {

[[nodiscard]] Failure signedOut()
{
    return Failure::of(FailureKind::Unauthorized, QStringLiteral("Sign in to see the music catalog."));
}

[[nodiscard]] Failure cancelled()
{
    return Failure::of(FailureKind::Cancelled, QStringLiteral("The account or region changed."));
}

template <typename T>
[[nodiscard]] QFuture<Result<T>> ready(Result<T> value)
{
    return QtFuture::makeReadyValueFuture(std::move(value));
}

[[nodiscard]] bool hasContent(const Discovery& discovery)
{
    return !discovery.shelves.isEmpty() || !discovery.charts.isEmpty() || discovery.newReleasesShelf
        || discovery.newReleaseSongsShelf || discovery.hitsShelf || discovery.popularArtistsShelf;
}

const QString kRegionsKey = QStringLiteral("storefronts");

// Small in number, and read by the other pages too.
[[nodiscard]] bool isAlwaysKept(const QString& key)
{
    return key == kRegionsKey || key.startsWith(discoveryKey({}));
}

[[nodiscard]] QString identityKey(const account::LibraryArtistIdentity& identity)
{
    return identity.provider + QLatin1Char('\n') + identity.catalogId + QLatin1Char('\n') + identity.sourceUrl
        + QLatin1Char('\n') + identity.name;
}

} // namespace

CatalogAge catalogAge(std::uint64_t savedAtMs, std::uint64_t nowMs, std::chrono::milliseconds fresh)
{
    if (nowMs < savedAtMs) {
        return CatalogAge::Stale;
    }
    const auto age = std::chrono::milliseconds(static_cast<qint64>(nowMs - savedAtMs));
    if (age <= fresh) {
        return CatalogAge::Fresh;
    }
    return age <= CatalogMaxAge ? CatalogAge::Stale : CatalogAge::Expired;
}

QString discoveryKey(const QString& region)
{
    return QStringLiteral("discovery:") + region;
}

CatalogService::CatalogService(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    connect(&m_deps.session, &account::AccountSessionService::ownerChanged, this, &CatalogService::followScope);
    connect(&m_deps.settings, &SettingsStore::changed, this, [this](const QString& key) {
        if (key.isEmpty() || key == settings::keys::CatalogStorefront) {
            followScope();
        }
    });
    const std::optional<account::AccountOperationContext> context = m_deps.session.captureOperation();
    m_scopeOwner = context ? context->ownerId : QString();
    m_scopeRegion = region();
}

QString CatalogService::region() const
{
    const QString stored = m_deps.settings.string(settings::keys::CatalogStorefront,
                                                  QString(account::DefaultCatalogStorefront));
    return normalizeRegionCode(stored).value_or(QString(account::DefaultCatalogStorefront));
}

void CatalogService::followScope()
{
    const std::optional<account::AccountOperationContext> context = m_deps.session.captureOperation();
    const QString owner = context ? context->ownerId : QString();
    const QString currentRegion = region();
    const std::optional<QString> country = m_deps.client.country();
    if (owner == m_scopeOwner && currentRegion == m_scopeRegion && country == m_scopeCountry) {
        return;
    }
    m_scopeOwner = owner;
    m_scopeRegion = currentRegion;
    m_scopeCountry = country;
    clear();
}

void CatalogService::clear()
{
    ++m_generation;
    m_entries.clear();
    m_loading.clear();
    m_revalidating.clear();
    m_artistMisses.clear();
    m_lastUploads.reset();
    emit cleared();
}

template <typename T>
QFuture<Result<T>> CatalogService::uncached(Loader load, Parser<T> parse)
{
    const std::optional<account::AccountOperationContext> context = m_deps.session.captureOperation();
    if (!context) {
        return ready<T>(signedOut());
    }
    const std::uint64_t generation = m_generation;
    return load(context->bearerSession)
        .then(this, [this, context = *context, generation, parse = std::move(parse)](
                        const Result<QByteArray>& answer) -> Result<T> {
            if (!m_deps.session.isCurrent(context) || generation != m_generation) {
                return cancelled();
            }
            if (!answer) {
                if (answer.failure().kind == FailureKind::Unauthorized) {
                    m_deps.session.handleUnauthorized(context);
                }
                return answer.failure();
            }
            core::PerfScope perf("catalogue answer parsed");
            Result<T> parsed = parse(answer.value());
            if (perf.enabled()) {
                perf.done(QStringLiteral("%1 bytes").arg(answer.value().size()));
            }
            return parsed;
        });
}

template <typename T>
QFuture<Result<T>> CatalogService::cached(const QString& key, Loader load, Parser<T> parse, bool force,
                                          std::chrono::milliseconds fresh)
{
    if (force) {
        m_entries.remove(key);
        m_loading.remove(key);
    }
    std::optional<T> fallback;
    const auto found = m_entries.find(key);
    if (found != m_entries.end()) {
        found->lastUse = ++m_lastUse;
        const CatalogAge age = catalogAge(found->savedAtMs, m_deps.clock.nowMilliseconds(), fresh);
        // Too old to show once expired, unless the network fails. Copied now:
        // a refresh can end at once and change the entries.
        fallback = std::any_cast<T>(found->value);
        if (age != CatalogAge::Expired) {
            if (age == CatalogAge::Stale) {
                qCDebug(lcPerf) << "catalogue entry stale: served from memory, refreshing";
                revalidate<T>(key, load, parse);
            }
            return ready<T>(*std::move(fallback));
        }
    }
    // A QFuture holds one continuation: callers that join a load under way
    // each get a future of their own, all answered when the load ends.
    using Waiters = QList<std::shared_ptr<QPromise<Result<T>>>>;
    const auto join = [](const std::shared_ptr<Waiters>& waiters) {
        auto promise = std::make_shared<QPromise<Result<T>>>();
        promise->start();
        waiters->append(promise);
        return promise->future();
    };
    const auto loading = m_loading.constFind(key);
    if (loading != m_loading.cend() && loading->second.has_value()) {
        return join(std::any_cast<std::shared_ptr<Waiters>>(loading->second));
    }
    const std::uint64_t generation = m_generation;
    const std::uint64_t token = ++m_loadToken;
    auto waiters = std::make_shared<Waiters>();
    QFuture<Result<T>> mine = join(waiters);
    // Registered before the load starts: an answer can arrive (and its
    // continuation run) at once, and callers that ask meanwhile join it.
    m_loading.insert(key, {token, std::any(waiters)});
    (void)uncached<T>(std::move(load), std::move(parse))
        .then(this, [this, key, generation, token, fallback, waiters](const Result<T>& loaded) {
            const Result<T> result = [&]() -> Result<T> {
                if (generation != m_generation) {
                    return cancelled();
                }
                const auto current = m_loading.constFind(key);
                const bool newest = current != m_loading.cend() && current->first == token;
                if (newest) {
                    m_loading.remove(key);
                }
                if (!loaded) {
                    // Offline or failing: an old page beats an error.
                    if (fallback && loaded.failure().kind != FailureKind::Cancelled) {
                        return *fallback;
                    }
                    return loaded;
                }
                if (newest) {
                    keepCopy(key, loaded.value());
                }
                return loaded;
            }();
            for (const std::shared_ptr<QPromise<Result<T>>>& waiter : std::as_const(*waiters)) {
                waiter->addResult(result);
                waiter->finish();
            }
        });
    return mine;
}

void CatalogService::keepCopy(const QString& key, std::any value)
{
    m_entries.insert(key, Entry{std::move(value), m_deps.clock.nowMilliseconds(), ++m_lastUse});

    int count = 0;
    auto oldest = m_entries.end();
    for (auto entry = m_entries.begin(); entry != m_entries.end(); ++entry) {
        if (isAlwaysKept(entry.key())) {
            continue;
        }
        ++count;
        if (oldest == m_entries.end() || entry->lastUse < oldest->lastUse) {
            oldest = entry;
        }
    }
    if (count > CatalogMaxCopies) {
        m_entries.erase(oldest);
    }
}

template <typename T>
void CatalogService::revalidate(const QString& key, const Loader& load, const Parser<T>& parse)
{
    if (m_revalidating.contains(key)) {
        return;
    }
    m_revalidating.insert(key);
    const std::uint64_t generation = m_generation;
    (void)uncached<T>(load, parse).then(this, [this, key, generation](const Result<T>& result) {
        if (generation != m_generation) {
            return;
        }
        m_revalidating.remove(key);
        if (!result) {
            return; // the copy on screen stays; the next visit tries again
        }
        keepCopy(key, result.value());
        emit refreshed(key);
    });
}

QFuture<Result<QList<Region>>> CatalogService::regions(bool force)
{
    return cached<QList<Region>>(
        kRegionsKey, [this](const QString& bearer) { return m_deps.client.regions(bearer); },
        [](const QByteArray& payload) -> Result<QList<Region>> { return parseRegions(payload); }, force, CatalogFresh);
}

QString CatalogService::storedRegion() const
{
    const std::optional<QString> country = m_deps.client.country();
    return country ? region() + QLatin1Char('-') + *country : region();
}

QFuture<Result<Discovery>> CatalogService::discovery(bool force)
{
    const QString code = region();
    const QString stored = storedRegion();
    const std::optional<account::AccountOperationContext> context = m_deps.session.captureOperation();
    const QString owner = context ? context->ownerId : QString();
    const auto found = m_entries.constFind(kRegionsKey);
    const QList<Region> known = found != m_entries.cend() ? std::any_cast<QList<Region>>(found->value) : QList<Region>();
    return cached<Discovery>(
        discoveryKey(code), [this, code](const QString& bearer) { return m_deps.client.discovery(bearer, code); },
        [this, code, stored, known, owner](const QByteArray& payload) -> Result<Discovery> {
            Result<Discovery> parsed = parseDiscovery(payload, code, known, m_deps.tags);
            if (parsed && hasContent(parsed.value()) && !owner.isEmpty()) {
                // Kept for the next launch; losing it only costs a cold start.
                (void)m_deps.accounts.saveCatalogDiscoveryPayload(owner, stored, QString::fromUtf8(payload));
            }
            return parsed;
        },
        force, DiscoveryFresh);
}

std::optional<Discovery> CatalogService::storedDiscovery() const
{
    const std::optional<account::AccountOperationContext> context = m_deps.session.captureOperation();
    if (!context) {
        return std::nullopt;
    }
    const QString code = region();
    const QString payload = m_deps.accounts.loadCatalogDiscoveryPayload(context->ownerId, storedRegion());
    if (payload.isEmpty()) {
        return std::nullopt;
    }
    Result<Discovery> parsed = parseDiscovery(payload.toUtf8(), code, {}, m_deps.tags);
    if (!parsed || !hasContent(parsed.value())) {
        return std::nullopt;
    }
    return std::move(parsed).value();
}

std::optional<ChartDescriptor> CatalogService::knownDescriptor(const ChartRef& chart) const
{
    const auto found = m_entries.constFind(discoveryKey(chart.region));
    if (found == m_entries.cend()) {
        return std::nullopt;
    }
    const Discovery& discovery = std::any_cast<const Discovery&>(found->value);
    QList<ChartDescriptor> charts = discovery.charts;
    if (discovery.cityChartGroups) {
        charts += discovery.cityChartGroups->indian.charts + discovery.cityChartGroups->international.charts;
    }
    for (const ChartDescriptor& descriptor : charts) {
        if (descriptor.ref == chart) {
            return descriptor;
        }
    }
    return std::nullopt;
}

QFuture<Result<Chart>> CatalogService::chart(const ChartRef& chart, bool force)
{
    if (!isValidChartRef(chart)) {
        return ready<Chart>(Failure::of(FailureKind::Unknown, QStringLiteral("Invalid catalog chart.")));
    }
    const QString key = QStringLiteral("chart:") + chart.region + QLatin1Char(':') + resourceTypeName(chart.resourceType)
        + QLatin1Char(':') + chartKindName(chart.kind) + QLatin1Char(':') + chart.id;
    const std::optional<ChartDescriptor> known = knownDescriptor(chart);
    return cached<Chart>(
        key, [this, chart](const QString& bearer) { return m_deps.client.chart(bearer, chart, 0, ChartFirstPage); },
        [this, chart, known](const QByteArray& payload) { return parseChart(payload, chart, known, m_deps.tags); },
        force, CatalogFresh);
}

QFuture<Result<ItemPage>> CatalogService::chartPage(const ChartRef& chart, int offset)
{
    if (!isValidChartRef(chart) || offset <= 0) {
        return ready<ItemPage>(Failure::of(FailureKind::Unknown, QStringLiteral("Invalid catalog chart page.")));
    }
    return uncached<ItemPage>(
        [this, chart, offset](const QString& bearer) {
            return m_deps.client.chart(bearer, chart, offset, CatalogMorePage);
        },
        [this, chart](const QByteArray& payload) { return parseChartPage(payload, chart, m_deps.tags); });
}

QFuture<Result<Detail>> CatalogService::detail(ResourceType type, const QString& catalogId, bool force)
{
    const QString code = region();
    const QString id = catalogId.trimmed();
    // Artist pages carry single and EP marks; the "v2" keeps them apart from
    // copies without.
    const QString key = QStringLiteral("detail:") + (type == ResourceType::Artist ? QStringLiteral("v2:") : QString())
        + code + QLatin1Char(':') + resourceTypeName(type) + QLatin1Char(':') + id;
    return cached<Detail>(
        key, [this, code, type, id](const QString& bearer) { return m_deps.client.detail(bearer, code, type, id); },
        [this, type](const QByteArray& payload) { return parseCatalogDetail(payload, type, m_deps.tags); }, force,
        CatalogFresh);
}

QFuture<Result<Shelf>> CatalogService::artistSection(const QString& artistId, ArtistSection section,
                                                     const QString& title, bool force)
{
    const QString code = region();
    const QString id = artistId.trimmed();
    const QString key = QStringLiteral("artist-section:v2:") + code + QLatin1Char(':') + id + QLatin1Char(':')
        + artistSectionId(section);
    return cached<Shelf>(
        key,
        [this, code, id, section](const QString& bearer) {
            return m_deps.client.catalogArtistSection(bearer, code, id, section, 0, ChartFirstPage);
        },
        [this, section, title](const QByteArray& payload) -> Result<Shelf> {
            const QJsonDocument document = QJsonDocument::fromJson(payload);
            if (!document.isObject()) {
                return Failure::of(FailureKind::InvalidResponse,
                                   QStringLiteral("This artist section could not be loaded. Try again."));
            }
            const QJsonObject root = document.object();
            Shelf shelf;
            shelf.id = artistSectionId(section);
            shelf.title = title;
            for (const QJsonValue& entry : root.value(QLatin1StringView("items")).toArray()) {
                if (std::optional<CatalogItem> item = parseCatalogItem(entry, m_deps.tags)) {
                    shelf.items.append(std::move(*item));
                }
            }
            if (section == ArtistSection::Singles) {
                shelf.items = asSinglesAndEps(std::move(shelf.items));
            }
            shelf.type = parseResourceType(root.value(QLatin1StringView("resourceType")).toString());
            if (shelf.type == ResourceType::Unknown) {
                shelf.type = shelf.items.isEmpty() ? ResourceType::Song : shelf.items.first().type;
            }
            shelf.nextOffset = parseNextOffset(root.value(QLatin1StringView("nextOffset")));
            return shelf;
        },
        force, CatalogFresh);
}

QFuture<Result<ItemPage>> CatalogService::artistSectionPage(const QString& artistId, ArtistSection section, int offset)
{
    const QString code = region();
    const QString id = artistId.trimmed();
    if (id.isEmpty() || offset <= 0) {
        return ready<ItemPage>(Failure::of(FailureKind::Unknown, QStringLiteral("Invalid artist section page.")));
    }
    return uncached<ItemPage>(
        [this, code, id, section, offset](const QString& bearer) {
            return m_deps.client.catalogArtistSection(bearer, code, id, section, offset, CatalogMorePage);
        },
        [this, section](const QByteArray& payload) -> Result<ItemPage> {
            const QJsonObject root = QJsonDocument::fromJson(payload).object();
            ItemPage page;
            for (const QJsonValue& entry : root.value(QLatin1StringView("items")).toArray()) {
                if (std::optional<CatalogItem> item = parseCatalogItem(entry, m_deps.tags)) {
                    page.items.append(std::move(*item));
                }
            }
            if (section == ArtistSection::Singles) {
                page.items = asSinglesAndEps(std::move(page.items));
            }
            page.nextOffset = parseNextOffset(root.value(QLatin1StringView("nextOffset")));
            return page;
        });
}

QFuture<Result<Detail>> CatalogService::providerArtist(const account::LibraryArtistIdentity& identity, bool force)
{
    return cached<Detail>(
        QStringLiteral("provider-artist:") + identityKey(identity),
        [this, identity](const QString& bearer) { return m_deps.client.providerArtist(bearer, identity); },
        [this, identity](const QByteArray& payload) {
            return parseProviderArtistDetail(payload, identity, m_deps.tags);
        },
        force, CatalogFresh);
}

QFuture<Result<Shelf>> CatalogService::providerArtistSection(const account::LibraryArtistIdentity& identity,
                                                             ArtistSection section, const QString& title, bool force)
{
    return cached<Shelf>(
        QStringLiteral("provider-artist-section:") + artistSectionId(section) + QLatin1Char('\n') + identityKey(identity),
        [this, identity, section](const QString& bearer) {
            return m_deps.client.providerArtistSection(bearer, identity, section);
        },
        [section, title](const QByteArray& payload) { return parseProviderArtistSection(payload, section, title); },
        force, CatalogFresh);
}

QFuture<Result<Detail>> CatalogService::providerAlbum(const account::LibraryArtistIdentity& identity,
                                                      const QString& artist, bool force)
{
    if (const std::optional<QString> podcast = servicePodcastId(identity)) {
        if (!m_deps.client.asksBuiltInService()) {
            return serverPodcast(identity, *podcast, force);
        }
        return cached<Detail>(
            QStringLiteral("podcast:") + *podcast,
            [this, id = *podcast](const QString& bearer) { return m_deps.client.podcast(bearer, id, 0, EpisodesPage); },
            &parseServicePodcast, force, CatalogFresh);
    }
    return cached<Detail>(
        QStringLiteral("provider-album:") + identityKey(identity) + QLatin1Char('\n') + artist,
        [this, identity, artist](const QString& bearer) { return m_deps.client.providerAlbum(bearer, identity, artist); },
        [identity](const QByteArray& payload) { return parseProviderAlbumDetail(payload, identity); }, force,
        CatalogFresh);
}

QFuture<Result<Detail>> CatalogService::serverPodcast(const account::LibraryArtistIdentity& podcast,
                                                      const QString& id, bool force)
{
    return detail(ResourceType::Playlist, id, force).then([podcast](Result<Detail> page) {
        if (page) {
            page.value().item.collectionTarget = podcast;
            page.value().item.sourceUrl = podcast.sourceUrl;
        }
        return page;
    });
}

QFuture<Result<QList<CatalogItem>>> CatalogService::relatedAlbums(const account::LibraryArtistIdentity& identity,
                                                                  const QString& artist)
{
    if (!m_deps.client.asksBuiltInService()) {
        return ready<QList<CatalogItem>>(
            Failure::of(FailureKind::NotAvailable, QStringLiteral("This server has no related albums.")));
    }
    const QString code = region();
    return cached<QList<CatalogItem>>(
        QStringLiteral("related-albums:") + code + QLatin1Char('\n') + identityKey(identity) + QLatin1Char('\n') + artist,
        [this, code, identity, artist](const QString& bearer) {
            return m_deps.client.relatedAlbums(bearer, code, identity, artist);
        },
        [this](const QByteArray& payload) { return parseRelatedAlbums(payload, m_deps.tags); }, false, CatalogFresh);
}

QFuture<Result<Detail>> CatalogService::externalPlaylist(const QString& id, bool force)
{
    if (!m_deps.tags.isPlaylistPageId(id)) {
        return ready<Detail>(Failure::of(FailureKind::Unknown, QStringLiteral("Invalid playlist.")));
    }
    return cached<Detail>(
        QStringLiteral("external-playlist:") + id,
        [this, id](const QString& bearer) { return m_deps.client.externalPlaylist(bearer, id, m_deps.tags); },
        [this, id](const QByteArray& payload) { return parseExternalPlaylistDetail(payload, id, m_deps.tags); }, force,
        CatalogFresh);
}

QFuture<Result<ItemPage>> CatalogService::newReleasesPage(NewReleasesKind kind, int offset)
{
    const QString code = region();
    if (offset < 0) {
        return ready<ItemPage>(Failure::of(FailureKind::Unknown, QStringLiteral("Invalid new releases page.")));
    }
    return uncached<ItemPage>(
        [this, code, kind, offset](const QString& bearer) {
            return m_deps.client.newReleases(bearer, code, kind, offset);
        },
        [this, kind](const QByteArray& payload) -> Result<ItemPage> {
            const QJsonObject root = QJsonDocument::fromJson(payload).object();
            const QJsonObject wrapped{{QStringLiteral("items"), root.value(QLatin1StringView("items"))}};
            const std::optional<Shelf> shelf = kind == NewReleasesKind::Songs
                ? parseNewReleaseSongsShelf(wrapped, m_deps.tags)
                : parseNewReleasesShelf(wrapped, m_deps.tags);
            return ItemPage{shelf ? shelf->items : QList<CatalogItem>(),
                            parseNextOffset(root.value(QLatin1StringView("nextOffset")))};
        });
}

QFuture<Result<ItemPage>> CatalogService::shelfPage(const QString& shelfId, int offset)
{
    const QString code = region();
    if (offset < 0 || !isValidShelfId(shelfId)) {
        return ready<ItemPage>(Failure::of(FailureKind::Unknown, QStringLiteral("Invalid shelf page.")));
    }
    return uncached<ItemPage>(
        [this, code, shelfId, offset](const QString& bearer) {
            return m_deps.client.shelf(bearer, code, shelfId, offset, CatalogMorePage);
        },
        [this](const QByteArray& payload) -> Result<ItemPage> {
            const QJsonDocument document = QJsonDocument::fromJson(payload);
            if (!document.isObject()) {
                return Failure::of(FailureKind::InvalidResponse, QStringLiteral("This list could not be loaded."));
            }
            const QJsonObject root = document.object();
            ItemPage page;
            for (const QJsonValue& entry : root.value(QLatin1StringView("items")).toArray()) {
                if (std::optional<CatalogItem> item = parseCatalogItem(entry, m_deps.tags)) {
                    page.items.append(std::move(*item));
                }
            }
            page.nextOffset = parseNextOffset(root.value(QLatin1StringView("nextOffset")));
            return page;
        });
}

QFuture<Result<SearchAll>> CatalogService::searchAll(const QString& query)
{
    const QString trimmed = query.trimmed();
    return uncached<SearchAll>(
        [this, trimmed](const QString& bearer) { return m_deps.client.searchAll(bearer, trimmed, m_deps.tags); },
        [this, trimmed](const QByteArray& payload) -> Result<SearchAll> {
            if (!QJsonDocument::fromJson(payload).isObject()) {
                return Failure::of(FailureKind::InvalidResponse, QStringLiteral("Search is unavailable right now."));
            }
            SearchAll found = parseSearchAll(payload, m_deps.tags);
            m_lastUploads = FoundUploads{trimmed, found.uploads};
            return found;
        });
}

QFuture<Result<SearchSuggestions>> CatalogService::suggestions(const QString& words)
{
    if (!m_deps.client.asksBuiltInService()) {
        return ready<SearchSuggestions>(
            Failure::of(FailureKind::NotAvailable, QStringLiteral("This server suggests nothing.")));
    }
    return uncached<SearchSuggestions>(
        [this, code = region(), words](const QString& bearer) { return m_deps.client.suggestions(bearer, code, words); },
        [this](const QByteArray& payload) { return parseSearchSuggestions(payload, m_deps.tags); });
}

QFuture<Result<Uploads>> CatalogService::uploads(const QString& query, bool force)
{
    if (!force && m_lastUploads && m_lastUploads->query == query.trimmed()) {
        return ready<Uploads>(m_lastUploads->uploads);
    }
    return searchAll(query).then([](const Result<SearchAll>& found) -> Result<Uploads> {
        return found ? Result<Uploads>(found.value().uploads) : Result<Uploads>(found.failure());
    });
}

QFuture<BroadcastSource::PopularPodcasts> CatalogService::popularPodcasts(const QString& country,
                                                                          const QString& topic)
{
    if (m_deps.client.asksBuiltInService()) {
        // It has no list of the whole world.
        const QString wanted = country.isEmpty() ? region() : country;
        return cached<PodcastChart>(
            QStringLiteral("podcasts:") + wanted + QLatin1Char(':') + topic,
            [this, wanted, topic](const QString& bearer) { return m_deps.client.podcasts(bearer, wanted, topic); },
            &parseServicePodcastChart, false, CatalogFresh);
    }
    return cached<PodcastChart>(
        QStringLiteral("podcasts:") + country,
        [this, country](const QString& bearer) { return m_deps.client.podcasts(bearer, country, {}); },
        [this](const QByteArray& payload) -> Result<PodcastChart> {
            const Result<QList<CatalogItem>> podcasts = parsePodcasts(payload, m_deps.tags);
            return podcasts ? Result<PodcastChart>(PodcastChart{.podcasts = podcasts.value()}) : podcasts.failure();
        },
        false, CatalogFresh);
}

QFuture<BroadcastSource::Stations> CatalogService::popularStations(const QString& country)
{
    return cached<QList<Track>>(
        QStringLiteral("stations:") + country,
        [this, country](const QString& bearer) { return m_deps.client.stations(bearer, country); }, stationsParser(),
        false, CatalogFresh);
}

QFuture<BroadcastSource::Stations> CatalogService::stationsNamed(const QString& name)
{
    return uncached<QList<Track>>(
        [this, name](const QString& bearer) { return m_deps.client.stationsNamed(bearer, name); }, stationsParser());
}

CatalogService::Parser<QList<Track>> CatalogService::stationsParser() const
{
    return m_deps.client.asksBuiltInService() ? &parseServiceStations : &parseStations;
}

QFuture<BroadcastSource::Podcasts> CatalogService::podcastsNamed(const QString& name)
{
    if (!findsPodcastsApart()) {
        return searchAll(name).then(this, [](const Result<SearchAll>& found) -> Podcasts {
            return found ? Podcasts(found.value().podcasts) : found.failure();
        });
    }
    return uncached<QList<CatalogItem>>(
        [this, name](const QString& bearer) { return m_deps.client.podcastsNamed(bearer, name, region()); },
        &parseServicePodcasts);
}

bool CatalogService::findsPodcastsApart() const
{
    return m_deps.client.asksBuiltInService();
}

QFuture<Result<Detail>> CatalogService::podcastEpisodes(const account::LibraryArtistIdentity& podcast, int offset,
                                                        int limit)
{
    const std::optional<QString> id = servicePodcastId(podcast);
    if (!id || offset < 0 || limit <= 0) {
        return ready<Detail>(Failure::of(FailureKind::Unknown, QStringLiteral("Invalid podcast page.")));
    }
    // The first page is kept, and a chosen server sends them all at once.
    if (offset == 0 || !m_deps.client.asksBuiltInService()) {
        return providerAlbum(podcast, {});
    }
    return uncached<Detail>(
        [this, id = *id, offset, limit](const QString& bearer) {
            return m_deps.client.podcast(bearer, id, offset, limit);
        },
        &parseServicePodcast);
}

QFuture<Result<QList<Track>>> CatalogService::newEpisodes()
{
    return uncached<QList<Track>>([this](const QString& bearer) { return m_deps.client.newEpisodes(bearer); },
                                  &parseServiceEpisodes);
}

QFuture<Result<QByteArray>> CatalogService::podcastLibrary()
{
    return unread([this](const QString& bearer) { return m_deps.client.podcastLibrary(bearer); });
}

QFuture<Result<QByteArray>> CatalogService::followPodcast(const QString& id, const QByteArray& jsonBody)
{
    return unread(
        [this, id, jsonBody](const QString& bearer) { return m_deps.client.followPodcast(bearer, id, jsonBody); });
}

QFuture<Result<QByteArray>> CatalogService::unfollowPodcast(const QString& id)
{
    return unread([this, id](const QString& bearer) { return m_deps.client.unfollowPodcast(bearer, id); });
}

QFuture<Result<QByteArray>> CatalogService::saveEpisodePlace(const QString& id, const QByteArray& jsonBody)
{
    return unread(
        [this, id, jsonBody](const QString& bearer) { return m_deps.client.saveEpisodePlace(bearer, id, jsonBody); });
}

QFuture<Result<QByteArray>> CatalogService::unread(Loader load)
{
    return uncached<QByteArray>(std::move(load),
                                [](const QByteArray& payload) -> Result<QByteArray> { return payload; });
}

QFuture<Result<Shelf>> CatalogService::moodPlaylists(const QString& id)
{
    const QString code = region();
    return cached<Shelf>(
        QStringLiteral("mood:") + code + QLatin1Char(':') + id,
        [this, code, id](const QString& bearer) { return m_deps.client.mood(bearer, code, id); },
        [this](const QByteArray& payload) { return parseMoodPlaylists(payload, m_deps.tags); }, false, CatalogFresh);
}

QFuture<Result<Shelf>> CatalogService::decadePlaylists(const QString& firstYear)
{
    const QString code = region();
    return cached<Shelf>(
        QStringLiteral("decade:") + code + QLatin1Char(':') + firstYear,
        [this, code, firstYear](const QString& bearer) { return m_deps.client.decade(bearer, code, firstYear); },
        [this](const QByteArray& payload) { return parseDecadePlaylists(payload, m_deps.tags); }, false, CatalogFresh);
}

QFuture<Result<QList<CountryArtists>>> CatalogService::countries()
{
    return cached<QList<CountryArtists>>(
        QStringLiteral("countries"), [this](const QString& bearer) { return m_deps.client.countries(bearer); },
        &parseCountries, false, DiscoveryFresh);
}

QFuture<Result<CountryMusic>> CatalogService::countryMusic(const QString& country)
{
    return cached<CountryMusic>(
        QStringLiteral("country:") + country,
        [this, country](const QString& bearer) { return m_deps.client.countryMusic(bearer, country); },
        [this, country](const QByteArray& payload) { return parseCountryMusic(payload, country, m_deps.tags); }, false,
        CatalogFresh);
}

QFuture<Result<QByteArray>> CatalogService::skips(const QString& sourceUrl)
{
    return unread([this, sourceUrl](const QString& bearer) { return m_deps.client.skips(bearer, sourceUrl); });
}

QFuture<Result<share::SharedItem>> CatalogService::sharedItem(const QString& code)
{
    return uncached<share::SharedItem>(
        [this, code](const QString& bearer) { return m_deps.client.sharedItem(bearer, code); },
        [code](const QByteArray& payload) -> Result<share::SharedItem> {
            std::optional<share::SharedItem> item = share::parseSharedItem(payload, code);
            if (!item) {
                return Failure::of(FailureKind::NotFound, QStringLiteral("This share link is not available."));
            }
            return std::move(*item);
        });
}

QFuture<std::optional<AlbumTarget>> CatalogService::songAlbum(const Track& track)
{
    const PageSource source = m_deps.tags.pageSource(track.sourceTag, track.albumCatalogId);
    if (source == PageSource::Other) {
        return matchedAlbum(track);
    }
    const AlbumTarget own{.identity = {track.albumCatalogId, {}, track.album, track.sourceTag}, .artist = track.artist};
    if (source == PageSource::Upload) {
        return QtFuture::makeReadyValueFuture(std::optional(own));
    }
    // Its own album comes last, as not every plan opens it.
    return matchedAlbum(track).then(
        [own](const std::optional<AlbumTarget>& matched) { return std::optional(matched.value_or(own)); });
}

QFuture<std::optional<AlbumTarget>> CatalogService::matchedAlbum(const Track& track)
{
    QUrlQuery fields;
    const auto add = [&fields](const char* key, const QString& value) {
        if (!value.trimmed().isEmpty()) {
            fields.addQueryItem(QString::fromLatin1(key), value.trimmed());
        }
    };
    add("provider", track.sourceTag);
    add("catalogId", track.catalogId);
    add("sourceUrl", track.sourceUrl);
    add("title", track.title);
    add("artist", track.artist == QLatin1StringView("Unknown artist") ? QString() : track.artist);
    add("album", track.album);
    add("albumCatalogId", track.albumCatalogId);
    add("durationMs", track.durationSeconds > 0 ? QString::number(qRound64(track.durationSeconds * 1000)) : QString());
    if (!fields.hasQueryItem(QStringLiteral("title")) && !fields.hasQueryItem(QStringLiteral("catalogId"))
        && !fields.hasQueryItem(QStringLiteral("sourceUrl"))) {
        return QtFuture::makeReadyValueFuture(std::optional<AlbumTarget>());
    }
    const QString code = region();
    // Bump the version when the service changes which album it picks.
    const QString key = QStringLiteral("song-album:v2:") + code + QLatin1Char(':') + fields.toString(QUrl::FullyEncoded);
    return cached<AlbumTarget>(
               key, [this, code, fields](const QString& bearer) { return m_deps.client.songAlbum(bearer, code, fields); },
               [this](const QByteArray& payload) -> Result<AlbumTarget> {
                   std::optional<AlbumTarget> target = parseSongAlbum(payload, m_deps.tags);
                   if (!target) {
                       return Failure::of(FailureKind::NotFound, QStringLiteral("No album for that song."));
                   }
                   return std::move(*target);
               },
               false, CatalogFresh)
        .then([](const Result<AlbumTarget>& result) {
            return result ? std::optional<AlbumTarget>(result.value()) : std::nullopt;
        });
}

QFuture<Result<std::optional<CatalogItem>>> CatalogService::resolveArtist(const QString& name)
{
    using Answer = Result<std::optional<CatalogItem>>;
    const QString code = region();
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return ready<std::optional<CatalogItem>>(std::optional<CatalogItem>());
    }
    const QString key = QStringLiteral("artist-resolve:v2:") + code + QLatin1Char(':') + trimmed.toLower();
    const auto miss = m_artistMisses.constFind(key);
    if (miss != m_artistMisses.cend()) {
        if (*miss > m_deps.clock.nowMilliseconds()) {
            return ready<std::optional<CatalogItem>>(std::optional<CatalogItem>());
        }
        m_artistMisses.remove(key);
    }
    const std::uint64_t generation = m_generation;
    return cached<CatalogItem>(
               key, [this, code, trimmed](const QString& bearer) {
                   return m_deps.client.resolveArtist(bearer, code, trimmed);
               },
               [this](const QByteArray& payload) -> Result<CatalogItem> {
                   std::optional<CatalogItem> item = parseCatalogItem(
                       QJsonDocument::fromJson(payload).object().value(QLatin1StringView("artist")), m_deps.tags);
                   if (!item) {
                       return Failure::of(FailureKind::NotFound, QStringLiteral("No catalogue artist by that name."));
                   }
                   return std::move(*item);
               },
               false, CatalogFresh)
        .then(this, [this, key, generation](const Result<CatalogItem>& result) -> Answer {
            if (result) {
                return std::optional<CatalogItem>(result.value());
            }
            if (result.failure().kind != FailureKind::NotFound) {
                return result.failure();
            }
            if (generation == m_generation) {
                m_artistMisses.insert(key, m_deps.clock.nowMilliseconds()
                                               + static_cast<std::uint64_t>(
                                                   std::chrono::milliseconds(ArtistResolveMissMemory).count()));
            }
            return std::optional<CatalogItem>();
        });
}

} // namespace lmp::core::catalog
