#pragma once

#include "core/addon/AddonHomeRows.h"
#include "core/addon/AddonRadio.h"
#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/library/HomeMixBuilder.h"
#include "core/model/Track.h"

#include <QDate>
#include <QLatin1StringView>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <optional>

namespace lmp::core::addon {

class AddonList;
class AddonPages;

// What the listener's own music says about them.
struct ListenerTaste {
    std::optional<Track> lastPlayed;
    // Best loved first.
    QStringList artists;
    // The songs they like or play, the newest first.
    QList<Track> songs;
};

// Music chosen for the listener: songs like the last one played, what their
// favourite artists brought out lately, a mix for each of those artists and
// one of songs that are new to them. The choosing happens on this PC. An addon
// is asked about one song or one artist at a time, and never told whose music
// it is.
//
// The rows for a song change with it, the rest once a day. What nobody could
// answer, because an addon was not reachable, is asked again with the next
// load(). Kept in memory.
//
// GUI thread only.
class PersonalRows final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        AddonList& addons;
        AddonRadio& radio;
        AddonPages& pages;
        std::function<QDate()> today;
        // Every song of the library: these are not new to the listener.
        std::function<QList<Track>()> library;
    };

    static constexpr QLatin1StringView KeyPrefix{"personal:"};
    static constexpr qsizetype MixedArtists = 4;
    static constexpr qsizetype MixLength = 25;
    // Songs the discovery mix sets out from.
    static constexpr qsizetype DiscoverySeeds = 3;
    static constexpr qsizetype DiscoveryLength = 50;
    static constexpr qsizetype MostReleasesPerArtist = 3;

    // Everything in `dependencies` outlives this object.
    explicit PersonalRows(Dependencies dependencies, QObject* parent = nullptr);

    // Looks for what is due, one question after another; changed() and
    // mixesChanged() follow each find.
    void load(const ListenerTaste& taste);
    void clear();

    [[nodiscard]] QList<AddonHomeRow> rows() const;
    // The same with those that are still to come in their places.
    [[nodiscard]] QList<AddonHomeRow> rowsAndPlaces() const;
    [[nodiscard]] std::optional<AddonHomeRow> row(const QString& key) const;
    [[nodiscard]] QList<HomeMix> mixes() const;

signals:
    void changed();
    void mixesChanged();

private:
    // One question for the addons.
    struct Step {
        enum class Kind { SimilarSongs, ArtistMix, Discovery, Releases };
        Kind kind = Kind::SimilarSongs;
        Track song;
        QString artist;
    };

    void planSimilarSongs(const std::optional<Track>& lastPlayed);
    void planTheDay(const ListenerTaste& taste);
    // Puts the questions that failed back in line.
    void planFailedAgain();
    void askNext();
    void ask(const Step& step);
    void takeSongs(const Step& step, const AddonRadio::Songs& songs);
    void takeArtistPage(const Result<catalog::Detail>& page);
    void showSimilarSongs(const Track& song, const QList<Track>& songs);
    void addArtistMix(const QString& artist, const QList<Track>& songs);
    void mixDiscoveries();
    // Whether a question of the kind waits its turn.
    [[nodiscard]] bool isPlanned(Step::Kind kind) const;
    // The same, or it is out.
    [[nodiscard]] bool isToCome(Step::Kind kind) const;
    // The song whose similar songs are still being looked for.
    [[nodiscard]] std::optional<Track> songAskedAbout() const;

    Dependencies m_deps;
    QList<Step> m_steps;
    // Asked while no addon was reachable.
    QList<Step> m_failed;
    // The question that is out.
    std::optional<Step> m_asked;
    // An answer to a question from before clear() is dropped.
    std::uint64_t m_request = 0;

    // What the rows were last looked for with.
    QString m_similarTo;
    QString m_dayKey;

    catalog::Shelf m_similarSongs;
    catalog::Shelf m_releases;
    QList<HomeMix> m_artistMixes;
    std::optional<HomeMix> m_discoveryMix;
    // One list for each song set out from.
    QList<QList<Track>> m_discoveries;
};

} // namespace lmp::core::addon
