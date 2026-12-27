#include "core/model/TrackKeys.h"

#include "core/playback/LastTrackIdentity.h"
#include "core/text/CaseFold.h"

#include <QLatin1Char>
#include <QLatin1StringView>
#include <QStringList>

#include <algorithm>
#include <optional>

namespace lmp::core::track_keys {

QString downloadScopeKey(const DownloadScope& scope)
{
    const QString mode = mode::sourceModeName(scope.mode);
    if (scope.mode != mode::SourceMode::Account) {
        return mode;
    }
    return scope.ownerId.isEmpty() ? QString() : mode + QLatin1Char(':') + scope.ownerId;
}

namespace {

constexpr QLatin1StringView kDownloadPrefix{"download|"};

struct StoredScope {
    QString mode;
    // Written with run counters by earlier versions (no account named).
    bool counted = false;
};

[[nodiscard]] bool allDigits(const QString& text)
{
    return !text.isEmpty() && std::all_of(text.cbegin(), text.cend(), [](QChar c) { return c.isDigit(); });
}

// The scope part of a download key ("download|<scope>\n...").
[[nodiscard]] std::optional<StoredScope> storedScopeOf(const QString& stableKey)
{
    if (!stableKey.startsWith(kDownloadPrefix)) {
        return std::nullopt;
    }
    const qsizetype end = stableKey.indexOf(QLatin1Char('\n'));
    if (end < 0) {
        return std::nullopt;
    }
    const QStringList parts = stableKey.mid(kDownloadPrefix.size(), end - kDownloadPrefix.size()).split(QLatin1Char(':'));
    // "Account:<generation>:<account generation>"
    const bool counted = parts.size() == 3 && allDigits(parts.at(1)) && allDigits(parts.at(2));
    return StoredScope{.mode = parts.value(0), .counted = counted};
}

[[nodiscard]] QString downloadKey(const QString& scopeKey, const QString& trackKey)
{
    return kDownloadPrefix + scopeKey + QLatin1Char('\n') + trackKey;
}

} // namespace

QString downloadMatchKey(const QString& stableKey)
{
    const std::optional<StoredScope> scope = storedScopeOf(stableKey);
    return scope ? downloadKey(scope->mode, stableKey.mid(stableKey.indexOf(QLatin1Char('\n')) + 1)) : stableKey;
}

bool downloadInScope(const QString& stableKey, const QString& scopePrefix)
{
    if (scopePrefix.isEmpty()) {
        return false;
    }
    if (stableKey.startsWith(scopePrefix)) {
        return true;
    }
    const std::optional<StoredScope> stored = storedScopeOf(stableKey);
    const std::optional<StoredScope> current = storedScopeOf(scopePrefix);
    return stored && current && stored->counted && stored->mode == current->mode;
}

QStringList downloadKeysOfEverySource(const QString& ownerId, const Track& track)
{
    const QString trackKey = legacyCatalogSourceKey(track);
    if (trackKey.isEmpty()) {
        return {};
    }
    QStringList keys;
    if (!ownerId.isEmpty()) {
        keys.append(downloadKey(downloadScopeKey({mode::SourceMode::Account, ownerId}), trackKey));
    }
    keys.append(downloadKey(mode::AddonsModeName, trackKey));
    // Which server it was is not known any more; downloadMatchKey ignores it.
    keys.append(downloadKey(mode::RetiredApiKeyModeName, trackKey));
    return keys;
}

QString downloadStableKey(const DownloadScope& scope, const Track& track)
{
    const QString trackKey = legacyCatalogSourceKey(track);
    if (trackKey.isEmpty()) {
        return {};
    }
    // Only the stored kind counts here, as before: a song with an http(s)
    // path but kind "local" keeps its plain key.
    if (foldCaseAscii(track.sourceKind) != QLatin1StringView("remote")) {
        return trackKey;
    }
    if (scope.mode == mode::SourceMode::LocalOnly) {
        return {};
    }
    const QString scopeKey = downloadScopeKey(scope);
    return scopeKey.isEmpty() ? QString() : downloadKey(scopeKey, trackKey);
}

} // namespace lmp::core::track_keys
