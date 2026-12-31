#include "core/library/RecentSearches.h"

#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <optional>
#include <utility>

namespace lmp::core {

namespace {

namespace keys = settings::keys;

constexpr QLatin1StringView kSource{"source"};

// An earlier version's list: one search in each line, with a backslash written as two and a
// line break as a backslash and an "n".
[[nodiscard]] QStringList earlierSearches(const QString& stored)
{
    QStringList searches;
    for (const QString& line : stored.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        QString words;
        bool isEscaped = false;
        for (const QChar character : line) {
            if (!isEscaped && character == QLatin1Char('\\')) {
                isEscaped = true;
                continue;
            }
            words.append(isEscaped && character == QLatin1Char('n') ? QChar(u' ') : character);
            isEscaped = false;
        }
        searches.append(words);
    }
    return searches;
}

} // namespace

RecentSearches::RecentSearches(SettingsStore& settings, std::function<QString()> source, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_source(std::move(source))
{
}

QList<SearchEntry> RecentSearches::entries() const
{
    QList<SearchEntry> listed;
    for (const Kept& kept : load()) {
        if (isListed(kept)) {
            listed.append(kept.entry);
        }
    }
    return listed;
}

void RecentSearches::add(const SearchEntry& entry)
{
    if (entry.kind == SearchEntry::Kind::Words && entry.words.isEmpty()) {
        return;
    }
    QList<Kept> kept = load();
    const QString key = entry.key();
    kept.removeIf([&key](const Kept& other) { return other.entry.key() == key; });
    kept.prepend({.entry = entry, .source = m_source()});
    save(kept.mid(0, Limit));
}

void RecentSearches::remove(const QString& key)
{
    QList<Kept> kept = load();
    if (kept.removeIf([&key](const Kept& other) { return other.entry.key() == key; }) > 0) {
        save(kept);
    }
}

void RecentSearches::clear()
{
    save({});
}

QList<RecentSearches::Kept> RecentSearches::load() const
{
    QList<Kept> kept;
    if (!m_settings.contains(keys::RecentlySearched)) {
        for (const QString& words : earlierSearches(m_settings.string(keys::RecentSearches))) {
            const SearchEntry entry = SearchEntry::ofWords(words);
            if (!entry.words.isEmpty()) {
                kept.append({.entry = entry, .source = {}});
            }
        }
        return kept;
    }

    const QByteArray stored = m_settings.string(keys::RecentlySearched).toUtf8();
    for (const QJsonValue& value : QJsonDocument::fromJson(stored).array()) {
        const QJsonObject object = value.toObject();
        if (const std::optional<SearchEntry> entry = SearchEntry::fromJson(object)) {
            kept.append({.entry = *entry, .source = object.value(kSource).toString()});
        }
    }
    return kept;
}

void RecentSearches::save(const QList<Kept>& kept)
{
    QJsonArray list;
    for (const Kept& one : kept) {
        QJsonObject object = one.entry.toJson();
        object.insert(kSource, one.source);
        list.append(object);
    }
    const QByteArray text = QJsonDocument(list).toJson(QJsonDocument::Compact);
    m_settings.setString(keys::RecentlySearched, QString::fromUtf8(text));
    emit changed();
}

bool RecentSearches::isListed(const Kept& kept) const
{
    return kept.entry.isOnThisPc() || kept.source == m_source();
}

} // namespace lmp::core
