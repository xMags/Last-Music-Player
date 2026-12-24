#include "core/melometa/MelometaIds.h"

#include <QLatin1StringView>
#include <QRegularExpression>

#include <algorithm>

namespace lmp::core::melometa {

namespace {

[[nodiscard]] QString pageUrl(QLatin1StringView kind, const QString& id)
{
    return isMusicBrainzId(id) ? QLatin1StringView("https://musicbrainz.org/") + kind + QLatin1Char('/') + id : QString();
}

[[nodiscard]] QString coverUrl(QLatin1StringView kind, const QString& id, const QString& picture)
{
    return isMusicBrainzId(id)
        ? QLatin1StringView("https://coverartarchive.org/") + kind + QLatin1Char('/') + id + QLatin1Char('/') + picture
            + QLatin1StringView("-500")
        : QString();
}

} // namespace

bool isMusicBrainzId(QStringView id)
{
    static const QRegularExpression pattern(
        QStringLiteral(R"(\A[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\z)"));
    return pattern.matchView(id).hasMatch();
}

QString releaseCoverUrl(const QString& releaseId)
{
    return coverUrl(QLatin1StringView("release"), releaseId, QStringLiteral("front"));
}

QString releaseGroupCoverUrl(const QString& releaseGroupId)
{
    return coverUrl(QLatin1StringView("release-group"), releaseGroupId, QStringLiteral("front"));
}

QString releaseCoverUrl(const QString& releaseId, const QString& pictureId)
{
    const bool isNumber = !pictureId.isEmpty() && std::all_of(pictureId.cbegin(), pictureId.cend(), [](QChar character) {
        return character >= QLatin1Char('0') && character <= QLatin1Char('9');
    });
    return isNumber ? coverUrl(QLatin1StringView("release"), releaseId, pictureId) : QString();
}

QString recordingUrl(const QString& id)
{
    return pageUrl(QLatin1StringView("recording"), id);
}

QString releaseGroupUrl(const QString& id)
{
    return pageUrl(QLatin1StringView("release-group"), id);
}

QString releaseUrl(const QString& id)
{
    return pageUrl(QLatin1StringView("release"), id);
}

QString artistUrl(const QString& id)
{
    return pageUrl(QLatin1StringView("artist"), id);
}

} // namespace lmp::core::melometa
