#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogParser.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaItems.h"
#include "core/net/HttpMessage.h"

#include <QFuture>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

#include <chrono>
#include <functional>

namespace lmp::core::melometa {

class SongListStore;
struct ListFindings;

struct MelometaResults {
    // Everything found so far. Later results come after earlier ones, which
    // keep their places.
    catalog::SearchAll found;
    Progress songs = Progress::Waiting;
    Progress artists = Progress::Waiting;
    Progress albums = Progress::Waiting;
};

// Melometa's search: the song list on this PC answers first, then the online
// services add what it does not have. One search at a time: a newer one
// cancels the older, whose callback is never called again.
//
// GUI thread only. `list` and `client` outlive this object.
class MelometaSearch final : public QObject {
    Q_OBJECT

public:
    using OnResults = std::function<void(const MelometaResults&)>;

    // How long a query stays before the online services are asked, so that
    // half-typed words are not sent to them.
    static constexpr std::chrono::milliseconds OnlineDelay{400};
    // Songs the online search may add.
    static constexpr qsizetype OnlineSongLimit = 20;

    MelometaSearch(SongListStore& list, MelometaClient& client,
                   std::chrono::milliseconds onlineDelay = OnlineDelay, QObject* parent = nullptr);
    ~MelometaSearch() override;

    // `onResults` is called when the list has answered, which may be before
    // start() returns, and after every online answer.
    void start(const QString& query, OnResults onResults);
    void cancel();
    // Asks the album service again after it failed.
    void retryAlbums();

private:
    using Answer = Result<net::HttpResponse>;

    void addFromList(const ListFindings& findings);
    void chooseTop();
    void askOnline();
    void askForAlbums();
    void addSongs(const Answer& answer);
    void addArtists(const Answer& answer);
    void addAlbums(const Answer& answer);
    void addSong(const Track& track);
    void addArtist(const catalog::CatalogItem& artist);
    void addAlbum(const catalog::CatalogItem& album);
    void report();

    SongListStore& m_list;
    MelometaClient& m_client;
    QTimer m_onlineDelay;

    QString m_query;
    OnResults m_onResults;
    MelometaResults m_results;
    // What is shown already, by its words: the same song has many ids.
    QSet<QString> m_shown;
    // Counts searches; a list answer for an older one is dropped.
    quint64 m_search = 0;
    MelometaClient::Answer m_songAnswer;
    MelometaClient::Answer m_artistAnswer;
    MelometaClient::Answer m_albumAnswer;
};

} // namespace lmp::core::melometa
