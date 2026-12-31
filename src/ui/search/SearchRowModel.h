#pragma once

#include <QList>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "core/library/SearchEntry.h"
#include "ui/models/KeyedListModel.h"

namespace lmp::ui {

// The lines under the search box: words to search for, and songs, artists, albums and
// playlists with their covers.
//
// GUI thread only.
class SearchRowModel : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.searchBox")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        // "words", "song", "artist", "album" or "playlist".
        KindRole = Qt::UserRole + 1,
        TitleRole,
        // The title as styled text, with what was typed in bold.
        StyledTitleRole,
        // "Song · Artist"; empty for words.
        DetailRole,
        ArtworkUrlRole,
        ArtworkIdRole,
        RoundRole,
    };
    Q_ENUM(Role)

    explicit SearchRowModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }
    // Null past the end.
    [[nodiscard]] const core::SearchEntry* entryAt(int row) const;
    // `typed` is what the searches among them were suggested for.
    void setEntries(const QList<core::SearchEntry>& entries, const QString& typed = {});

signals:
    void countChanged();

private:
    struct Row {
        core::SearchEntry entry;
        QString kind;
        QString title;
        QString styledTitle;
        QString detail;
        QUrl artworkUrl;
        QString artworkId;

        friend bool operator==(const Row&, const Row&) = default;
    };

    [[nodiscard]] static Row rowOf(const core::SearchEntry& entry, const QString& typed);

    QList<Row> m_rows;
};

} // namespace lmp::ui
