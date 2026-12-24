#include "core/melometa/ListsIndex.h"

#include "core/melometa/DailyLists.h"
#include "core/melometa/HomeCountry.h"
#include "core/melometa/SongList.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1StringView>
#include <QRegularExpression>

#include <optional>
#include <utility>

namespace lmp::core::melometa {

namespace {

constexpr int kFormat = 1;

// A file's path is `name`, a dash, twelve hex digits and `suffix`.
struct FileRule {
    QString name;
    QString suffix;
    qint64 maxBytes = 0;
};

[[nodiscard]] Failure invalid(const QString& what)
{
    return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the lists index has %1").arg(what));
}

[[nodiscard]] bool matchesWhole(const QString& pattern, const QString& text)
{
    return QRegularExpression(QRegularExpression::anchoredPattern(pattern)).match(text).hasMatch();
}

[[nodiscard]] std::optional<ListsIndex::File> fileIn(const QJsonValue& value, const FileRule& rule)
{
    const QJsonObject object = value.toObject();
    const QString path = object.value(QLatin1StringView("path")).toString();
    const QString sha256 = object.value(QLatin1StringView("sha256")).toString();
    const qint64 bytes = object.value(QLatin1StringView("bytes")).toInteger();

    const QString pathPattern = QRegularExpression::escape(rule.name) + QStringLiteral("-[0-9a-f]{12}")
        + QRegularExpression::escape(rule.suffix);
    if (!matchesWhole(pathPattern, path) || !matchesWhole(QStringLiteral("[0-9a-fA-F]{64}"), sha256)) {
        return std::nullopt;
    }
    if (bytes <= 0 || bytes > rule.maxBytes) {
        return std::nullopt;
    }
    return ListsIndex::File{.path = path, .sha256 = sha256.toLatin1().toLower(), .bytes = bytes};
}

} // namespace

Result<ListsIndex> parseListsIndex(const QByteArray& payload)
{
    const QJsonObject root = QJsonDocument::fromJson(payload).object();
    if (root.value(QLatin1StringView("format")).toInt() != kFormat) {
        return invalid(QStringLiteral("an unknown format"));
    }

    const QString json = QStringLiteral(".json");
    const std::optional<ListsIndex::File> daily =
        fileIn(root.value(QLatin1StringView("daily")),
               {.name = QStringLiteral("daily"), .suffix = json, .maxBytes = DailyListsStore::MaxFileBytes});
    const std::optional<ListsIndex::File> songs =
        fileIn(root.value(QLatin1StringView("songs")),
               {.name = QStringLiteral("songs"), .suffix = QStringLiteral(".bin"), .maxBytes = SongList::MaxPackedBytes});
    const QJsonValue countries = root.value(QLatin1StringView("countries"));
    if (!daily || !songs || !countries.isObject()) {
        return invalid(QStringLiteral("no usable daily lists, song list or countries"));
    }

    ListsIndex index{.daily = *daily, .songs = *songs, .countries = {}};
    const QJsonObject countryFiles = countries.toObject();
    for (auto entry = countryFiles.begin(); entry != countryFiles.end(); ++entry) {
        const QString code = entry.key();
        if (!isCountryCode(code)) {
            return invalid(QStringLiteral("something that is no country"));
        }
        const std::optional<ListsIndex::File> file =
            fileIn(entry.value(), {.name = QStringLiteral("countries/") + code,
                                   .suffix = json,
                                   .maxBytes = DailyListsStore::MaxFileBytes});
        if (!file) {
            return invalid(QStringLiteral("an unusable country file"));
        }
        index.countries.insert(code, *file);
    }
    return index;
}

} // namespace lmp::core::melometa
