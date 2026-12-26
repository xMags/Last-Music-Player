#include "core/addon/AddonLyricsFinder.h"

#include "core/addon/AddonAbility.h"
#include "core/addon/AddonAnswers.h"
#include "core/addon/AddonAsk.h"
#include "core/addon/AddonList.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/model/Track.h"

#include <optional>
#include <utility>

namespace lmp::core::addon {

namespace {

using lyrics::LyricsQuery;
using lyrics::LyricsResult;

[[nodiscard]] Track songOf(const LyricsQuery& query)
{
    Track song;
    song.title = query.title;
    song.artist = query.artist;
    song.album = query.album;
    song.durationSeconds = static_cast<double>(query.durationMs) / 1000.0;
    song.sourceUrl = query.addonSongUrl;
    return song;
}

[[nodiscard]] AddonLyricsFinder::Outcome wordsOf(const Result<AddonLyrics>& answer)
{
    if (!answer) {
        // The song is known, its words are not.
        return answer.failure().kind == FailureKind::NotFound ? AddonLyricsFinder::Outcome(LyricsResult())
                                                              : AddonLyricsFinder::Outcome(answer.failure());
    }
    LyricsResult words;
    words.found = true;
    words.source = answer.value().source;
    words.plain = answer.value().text;
    return words;
}

[[nodiscard]] bool isAnswer(const LyricsResult& lyrics)
{
    return lyrics.found || lyrics.instrumental;
}

} // namespace

AddonLyricsFinder::AddonLyricsFinder(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
}

QFuture<AddonLyricsFinder::Outcome> AddonLyricsFinder::find(const LyricsQuery& query)
{
    const std::optional<AddonSongIdentity> own = addonSongIdentity(songOf(query));
    if (own && own->kind != AddonSongKind::Song) {
        // An episode or a station.
        return QtFuture::makeReadyValueFuture(Outcome(LyricsResult()));
    }
    if (!m_deps.builtInOn()) {
        return askAddons(query);
    }
    return m_deps.builtIn(query)
        .then(this,
              [this, query](const Outcome& builtIn) {
                  if (builtIn && isAnswer(builtIn.value())) {
                      return QtFuture::makeReadyValueFuture(builtIn);
                  }
                  return askAddons(query).then([builtIn](const Outcome& words) {
                      const bool hasWords = words && isAnswer(words.value());
                      return hasWords ? words : builtIn;
                  });
              })
        .unwrap();
}

QFuture<AddonLyricsFinder::Outcome> AddonLyricsFinder::askAddons(const LyricsQuery& query)
{
    const Track song = songOf(query);
    const std::optional<AddonSongIdentity> own = addonSongIdentity(song);
    const QList<AddonConnection> addons = m_deps.addons.connections(AddonAbility::Lyrics);
    if (addons.isEmpty() || song.title.isEmpty()) {
        return QtFuture::makeReadyValueFuture(Outcome(LyricsResult()));
    }
    const auto ask = [this, song, own](const AddonConnection& addon) {
        const QString songId = own && own->addonId == addon.addonId ? own->songId : QString();
        return m_deps.client.lyrics(addon, song, songId).then(&wordsOf);
    };
    return askInOrder<LyricsResult>(this, addons, ask, &isAnswer);
}

} // namespace lmp::core::addon
