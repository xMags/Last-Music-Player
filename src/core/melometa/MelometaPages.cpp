#include "core/melometa/MelometaPages.h"

#include "core/melometa/MelometaIds.h"
#include "core/melometa/SongListStore.h"

#include <QCoreApplication>
#include <QLatin1StringView>

#include <utility>

namespace lmp::core::melometa {

namespace {

struct ShelfTexts {
    Q_DECLARE_TR_FUNCTIONS(Catalog)
};

[[nodiscard]] catalog::Shelf songShelf(const QList<ListedSong>& songs)
{
    catalog::Shelf shelf;
    shelf.id = catalog::artistSectionId(catalog::ArtistSection::TopSongs);
    shelf.title = ShelfTexts::tr("Top Songs");
    shelf.type = catalog::ResourceType::Song;
    for (const ListedSong& song : songs) {
        shelf.items.append(songItem(trackOf(song)));
    }
    return shelf;
}

// The albums, or the singles and EPs, among an artist's releases.
[[nodiscard]] catalog::Shelf releaseShelf(const QList<ReleaseGroup>& releases, catalog::ArtistSection section)
{
    const bool singles = section == catalog::ArtistSection::Singles;
    catalog::Shelf shelf;
    shelf.id = catalog::artistSectionId(section);
    shelf.title = singles ? ShelfTexts::tr("Singles & EPs") : ShelfTexts::tr("Albums");
    shelf.type = catalog::ResourceType::Album;
    for (const ReleaseGroup& release : releases) {
        if ((release.kind != catalog::ReleaseKind::None) == singles) {
            shelf.items.append(releaseGroupItem(release));
        }
    }
    return shelf;
}

[[nodiscard]] catalog::Shelf similarShelf(const QList<catalog::CatalogItem>& artists)
{
    catalog::Shelf shelf;
    shelf.id = catalog::artistSectionId(catalog::ArtistSection::SimilarArtists);
    shelf.title = ShelfTexts::tr("Similar Artists");
    shelf.type = catalog::ResourceType::Artist;
    shelf.items = artists;
    return shelf;
}

[[nodiscard]] bool isReleaseGroup(const account::LibraryArtistIdentity& identity)
{
    return identity.sourceUrl == releaseGroupUrl(identity.catalogId);
}

[[nodiscard]] Failure notMelometa()
{
    return Failure::of(FailureKind::NotFound, QStringLiteral("not something Melometa knows"));
}

} // namespace

struct MelometaPages::OpenArtist {
    account::LibraryArtistIdentity identity;
    OnArtist onArtist;
    QList<MelometaClient::Answer> asked;

    Progress songs = Progress::Waiting;
    Progress facts = Progress::Waiting;
    Progress releases = Progress::Waiting;
    QList<ListedSong> topSongs;
    ArtistFacts known;
    QList<ReleaseGroup> releaseGroups;
    QList<catalog::CatalogItem> similar;
    Article article;
    Photo photo;
    // Until it is there, or known not to be.
    bool isArticleToCome = true;
    bool isPhotoToCome = true;
};

MelometaPages::MelometaPages(SongListStore& list, MelometaClient& client, QStringList languages, QObject* parent)
    : QObject(parent)
    , m_list(list)
    , m_client(client)
    , m_languages(std::move(languages))
{
}

MelometaPages::~MelometaPages()
{
    closeArtist();
}

void MelometaPages::openArtist(const account::LibraryArtistIdentity& identity, OnArtist onArtist)
{
    closeArtist();
    if (!isMelometa(identity) || !isMusicBrainzId(identity.catalogId)) {
        onArtist(notMelometa());
        return;
    }
    m_artist = std::make_shared<OpenArtist>();
    m_artist->identity = identity;
    m_artist->onArtist = std::move(onArtist);

    m_list.songsBy(identity.catalogId, TopSongLimit)
        .then(this, [this, artist = std::weak_ptr(m_artist)](const QList<ListedSong>& songs) {
            if (m_artist == nullptr || artist.lock() != m_artist) {
                return;
            }
            m_artist->songs = Progress::Done;
            m_artist->topSongs = songs;
            reportArtist();
        });
    // The albums before the facts: they are what the page is opened for, and
    // the service takes one question a second.
    ask(m_client.artistReleases(identity.catalogId), &MelometaPages::addReleases);
    ask(m_client.artist(identity.catalogId), &MelometaPages::addFacts);
    ask(m_client.similarArtists(identity.catalogId), &MelometaPages::addSimilar);
}

void MelometaPages::closeArtist()
{
    if (m_artist == nullptr) {
        return;
    }
    const std::shared_ptr<OpenArtist> closed = std::exchange(m_artist, nullptr);
    for (MelometaClient::Answer& answer : closed->asked) {
        answer.cancel();
    }
}

void MelometaPages::ask(MelometaClient::Answer answer, void (MelometaPages::*then)(const Answer&))
{
    m_artist->asked.append(answer);
    answer.then(this, [this, then, artist = std::weak_ptr(m_artist)](const Answer& result) {
        if (m_artist != nullptr && artist.lock() == m_artist) {
            (this->*then)(result);
        }
    });
}

void MelometaPages::addFacts(const Answer& answer)
{
    const Result<ArtistFacts> facts = answer ? parseArtistFacts(answer.value().body) : answer.failure();
    m_artist->facts = facts ? Progress::Done : Progress::Failed;
    if (facts) {
        m_artist->known = facts.value();
    }
    const bool hasSources = !m_artist->known.wikidataId.isEmpty();
    m_artist->isPhotoToCome = hasSources;
    m_artist->isArticleToCome = hasSources;
    if (hasSources) {
        ask(m_client.artistSources(m_artist->known.wikidataId, m_languages), &MelometaPages::addSources);
    }
    reportArtist();
}

void MelometaPages::addReleases(const Answer& answer)
{
    const Result<QList<ReleaseGroup>> releases = answer ? parseArtistReleases(answer.value().body) : answer.failure();
    m_artist->releases = releases ? Progress::Done : Progress::Failed;
    if (releases) {
        m_artist->releaseGroups = releases.value();
    }
    reportArtist();
}

void MelometaPages::addSimilar(const Answer& answer)
{
    const Result<QList<catalog::CatalogItem>> similar =
        answer ? parseSimilarArtists(answer.value().body, SimilarArtistLimit) : answer.failure();
    if (similar) {
        m_artist->similar = similar.value();
        reportArtist();
    }
}

void MelometaPages::addSources(const Answer& answer)
{
    const Result<ArtistSources> sources = answer
        ? parseArtistSources(answer.value().body, m_artist->known.wikidataId, m_languages)
        : answer.failure();
    // The picture and the words are extras: without them the page is whole.
    m_artist->isPhotoToCome = sources && !sources.value().photoFile.isEmpty();
    m_artist->isArticleToCome = sources && !sources.value().articleTitle.isEmpty();
    if (m_artist->isPhotoToCome) {
        ask(m_client.photo(sources.value().photoFile), &MelometaPages::addPhoto);
    }
    if (m_artist->isArticleToCome) {
        ask(m_client.article(sources.value().articleLanguage, sources.value().articleTitle),
            &MelometaPages::addArticle);
    }
    reportArtist();
}

void MelometaPages::addArticle(const Answer& answer)
{
    const Result<Article> article = answer ? parseArticle(answer.value().body) : answer.failure();
    m_artist->isArticleToCome = false;
    if (article) {
        m_artist->article = article.value();
    }
    reportArtist();
}

void MelometaPages::addPhoto(const Answer& answer)
{
    const Result<Photo> photo = answer ? parsePhoto(answer.value().body) : answer.failure();
    m_artist->isPhotoToCome = false;
    if (photo) {
        m_artist->photo = photo.value();
    }
    reportArtist();
}

void MelometaPages::reportArtist()
{
    const OpenArtist& artist = *m_artist;
    const bool hasContent = !artist.topSongs.isEmpty() || artist.releases == Progress::Done;
    const bool settled =
        artist.songs == Progress::Done && artist.facts != Progress::Waiting && artist.releases != Progress::Waiting;
    if (!hasContent && !settled) {
        return;
    }
    // A copy: the callback may open another artist.
    const OnArtist onArtist = artist.onArtist;
    if (!hasContent) {
        closeArtist();
        onArtist(Failure::of(FailureKind::Network, QStringLiteral("no service answered about the artist")));
        return;
    }

    ArtistPage page;
    const QString name = artist.known.name.isEmpty() ? artist.identity.name : artist.known.name;
    page.detail.item = artistItem(artist.identity.catalogId, name);
    page.detail.item.genreNames = artist.known.genres;
    page.detail.item.description = artist.article.text;
    page.detail.item.artworkUrl = artist.photo.url;
    page.articleUrl = artist.article.url;
    if (!artist.photo.url.isEmpty()) {
        const QStringList credit{artist.photo.author, artist.photo.license, QStringLiteral("Wikimedia Commons")};
        page.photoCredit = QStringList(credit.cbegin() + (artist.photo.author.isEmpty() ? 1 : 0), credit.cend())
                               .join(QStringLiteral(", "));
    }
    page.releases = artist.releases;
    page.isPhotoToCome = artist.isPhotoToCome;
    page.isTextToCome = artist.isArticleToCome;
    for (const catalog::Shelf& shelf : {songShelf(artist.topSongs),
                                        releaseShelf(artist.releaseGroups, catalog::ArtistSection::Albums),
                                        releaseShelf(artist.releaseGroups, catalog::ArtistSection::Singles),
                                        similarShelf(artist.similar)}) {
        if (!shelf.items.isEmpty()) {
            page.detail.sections.append(shelf);
        }
    }
    onArtist(page);
}

QFuture<Result<catalog::Shelf>> MelometaPages::artistSection(const account::LibraryArtistIdentity& identity,
                                                             catalog::ArtistSection section, const QString& title)
{
    using ShelfResult = Result<catalog::Shelf>;
    if (!isMelometa(identity) || !isMusicBrainzId(identity.catalogId)) {
        return QtFuture::makeReadyValueFuture(ShelfResult(notMelometa()));
    }
    const auto titled = [title](catalog::Shelf shelf) {
        shelf.title = title;
        return shelf;
    };
    if (section == catalog::ArtistSection::TopSongs) {
        return m_list.songsBy(identity.catalogId, TopSongLimit).then(this, [titled](const QList<ListedSong>& songs) {
            return ShelfResult(titled(songShelf(songs)));
        });
    }
    if (section == catalog::ArtistSection::SimilarArtists) {
        return m_client.similarArtists(identity.catalogId).then(this, [titled](const Answer& answer) -> ShelfResult {
            const auto artists =
                answer ? parseSimilarArtists(answer.value().body, SimilarArtistLimit) : answer.failure();
            return artists ? ShelfResult(titled(similarShelf(artists.value()))) : ShelfResult(artists.failure());
        });
    }
    return m_client.artistReleases(identity.catalogId).then(this, [titled, section](const Answer& answer) -> ShelfResult {
        const auto releases = answer ? parseArtistReleases(answer.value().body) : answer.failure();
        return releases ? ShelfResult(titled(releaseShelf(releases.value(), section))) : ShelfResult(releases.failure());
    });
}

QFuture<Result<catalog::Detail>> MelometaPages::album(const account::LibraryArtistIdentity& identity)
{
    using DetailResult = Result<catalog::Detail>;
    if (!isMelometa(identity) || !isMusicBrainzId(identity.catalogId)) {
        return QtFuture::makeReadyValueFuture(DetailResult(notMelometa()));
    }
    if (isReleaseGroup(identity)) {
        return m_client.releasesOfGroup(identity.catalogId).then(this, [](const Answer& answer) -> DetailResult {
            return answer ? parseReleasesOfGroup(answer.value().body) : DetailResult(answer.failure());
        });
    }
    return m_client.release(identity.catalogId).then(this, [](const Answer& answer) -> DetailResult {
        return answer ? parseRelease(answer.value().body) : DetailResult(answer.failure());
    });
}

} // namespace lmp::core::melometa
