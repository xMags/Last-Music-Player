#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaItems.h"
#include "core/melometa/MelometaParser.h"
#include "core/net/HttpMessage.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

namespace lmp::core::melometa {

class SongListStore;

struct ArtistPage {
    catalog::Detail detail;
    // The article the description comes from; empty without one.
    QString articleUrl;
    // Who took the picture and its licence; empty without a picture.
    QString photoCredit;
    // The albums and singles.
    Progress releases = Progress::Waiting;
    // Still being asked for: the picture, and the genres and description.
    bool isPhotoToCome = false;
    bool isTextToCome = false;
};

// Artist and album pages from the free databases.
//
// GUI thread only, where futures finish. `list` and `client` outlive this
// object.
class MelometaPages final : public QObject {
    Q_OBJECT

public:
    using OnArtist = std::function<void(const Result<ArtistPage>&)>;

    static constexpr std::size_t TopSongLimit = 50;
    static constexpr qsizetype SimilarArtistLimit = 24;

    // `languages`: the Wikipedia languages to read about artists in, best
    // first.
    MelometaPages(SongListStore& list, MelometaClient& client, QStringList languages, QObject* parent = nullptr);
    ~MelometaPages() override;

    // Loads an artist part by part: `onArtist` is called with everything
    // there is so far each time more arrives, or once with a failure when
    // there is nothing to show. One artist at a time: opening another, or
    // closeArtist(), ends the calls for the one before.
    void openArtist(const account::LibraryArtistIdentity& identity, OnArtist onArtist);
    void closeArtist();

    // One of an artist's sections in full.
    [[nodiscard]] QFuture<Result<catalog::Shelf>> artistSection(const account::LibraryArtistIdentity& identity,
                                                                 catalog::ArtistSection section, const QString& title);
    [[nodiscard]] QFuture<Result<catalog::Detail>> album(const account::LibraryArtistIdentity& identity);

private:
    using Answer = Result<net::HttpResponse>;
    struct OpenArtist;

    // Runs `then` with the answer while the same artist is open.
    void ask(MelometaClient::Answer answer, void (MelometaPages::*then)(const Answer&));
    void addFacts(const Answer& answer);
    void addReleases(const Answer& answer);
    void addSimilar(const Answer& answer);
    void addSources(const Answer& answer);
    void addArticle(const Answer& answer);
    void addPhoto(const Answer& answer);
    void reportArtist();

    SongListStore& m_list;
    MelometaClient& m_client;
    const QStringList m_languages;
    std::shared_ptr<OpenArtist> m_artist;
};

} // namespace lmp::core::melometa
