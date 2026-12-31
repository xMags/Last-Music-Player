#pragma once

#include "core/library/SearchEntry.h"

#include <QList>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::core {

class SettingsStore;

// What was searched for, and played or opened from a search, newest first. Kept in the
// settings together with the music source each entry is from: another source could not open
// it, so it is only listed while its own is in use.
//
// GUI thread only.
class RecentSearches final : public QObject {
    Q_OBJECT

public:
    static constexpr qsizetype Limit = 12;

    // `source` names the music source in use. The settings outlive this object.
    RecentSearches(SettingsStore& settings, std::function<QString()> source, QObject* parent = nullptr);

    // The entries of the source in use, and those that need none.
    [[nodiscard]] QList<SearchEntry> entries() const;
    // Puts the entry first, once. Blank words are not kept.
    void add(const SearchEntry& entry);
    // By its key.
    void remove(const QString& key);
    // Every source's.
    void clear();

signals:
    void changed();

private:
    struct Kept {
        SearchEntry entry;
        QString source;
    };

    // Without a list yet: the words an earlier version kept.
    [[nodiscard]] QList<Kept> load() const;
    void save(const QList<Kept>& kept);
    [[nodiscard]] bool isListed(const Kept& kept) const;

    SettingsStore& m_settings;
    const std::function<QString()> m_source;
};

} // namespace lmp::core
