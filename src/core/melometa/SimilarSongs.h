#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/SongListStore.h"
#include "core/model/Track.h"

#include <QLatin1StringView>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <cstdint>

namespace lmp::core::melometa {

// The artists of the listener's songs, the best loved first: those with the
// most liked songs, then those played most.
[[nodiscard]] QStringList favouriteArtists(const QList<Track>& liked, const QList<Track>& played);

// Songs by artists who are like one the listener loves ("Because you like
// ..."), each artist's best known one. Asks the free service about one artist
// at a time and moves on to the next favourite when too little comes of it.
//
// GUI thread only, where futures finish. `list` and `client` outlive this.
class SimilarSongs final : public QObject {
    Q_OBJECT

public:
    static constexpr QLatin1StringView ShelfId{"because-you-like"};
    // Artists asked about before giving up, and the shortest list shown.
    static constexpr qsizetype MostAsked = 5;
    static constexpr qsizetype FewestSongs = 5;
    static constexpr qsizetype MostSongs = 50;

    SimilarSongs(SongListStore& list, MelometaClient& client, QObject* parent = nullptr);
    ~SimilarSongs() override;

    // Finds songs for the listener's favourites (favouriteArtists); the ones
    // already there stay until others are found. The same favourites again do
    // nothing, unless the service did not answer.
    void find(const QStringList& artists);
    void clear();
    // The song list was replaced: the next find() looks again, also for the
    // same favourites. What is shown stays until then.
    void lookAgain();

    // Empty while there are none.
    [[nodiscard]] const catalog::Shelf& shelf() const { return m_shelf; }
    [[nodiscard]] bool isLooking() const { return m_isLooking; }

signals:
    // Other songs, or the search for them is over.
    void changed();

private:
    void askAboutNext();
    void askWhoIsLike(const QString& artistId);
    void findSongs(const QList<catalog::CatalogItem>& artists);
    void show(catalog::Shelf shelf);

    SongListStore& m_list;
    MelometaClient& m_client;
    QStringList m_artists;
    qsizetype m_asking = -1;
    bool m_isLooking = false;
    // Answers to an earlier find() are dropped.
    std::uint64_t m_request = 0;
    MelometaClient::Answer m_answer;
    catalog::Shelf m_shelf;
};

} // namespace lmp::core::melometa
