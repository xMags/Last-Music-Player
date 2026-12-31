#include "ui/search/SearchRowModel.h"

#include "core/model/DisplayTitle.h"
#include "core/text/StoredTexts.h"
#include "ui/player/CoverSource.h"

namespace lmp::ui {

namespace {

using core::SearchEntry;

// "Song · Artist", or only what it is.
[[nodiscard]] QString withKind(const QString& kind, const QString& rest)
{
    return rest.isEmpty() ? kind : kind + QStringLiteral(" · ") + rest;
}

[[nodiscard]] QString kindLabel(const QString& kind)
{
    if (kind == QLatin1StringView("artist")) {
        return SearchRowModel::tr("Artist");
    }
    if (kind == QLatin1StringView("album")) {
        return SearchRowModel::tr("Album");
    }
    return SearchRowModel::tr("Playlist");
}

[[nodiscard]] QString detailOf(const core::catalog::CatalogItem& item, const QString& kind)
{
    if (kind == QLatin1StringView("artist")) {
        return kindLabel(kind);
    }
    // "Single · Artist" says what it is by itself.
    const bool namesItsKind = item.releaseKind != core::catalog::ReleaseKind::None && !item.subtitle.isEmpty();
    return namesItsKind ? item.subtitle : withKind(kindLabel(kind), item.subtitle);
}

[[nodiscard]] QUrl coverOf(const core::catalog::CatalogItem& item)
{
    core::Track cover;
    cover.artworkUrl = item.artworkUrl;
    cover.sourceKind = QStringLiteral("remote");
    return CoverSource::forTrack(cover).displayUrl();
}

[[nodiscard]] QString withTypedInBold(const QString& words, const QString& typed)
{
    const qsizetype start = typed.isEmpty() ? -1 : words.indexOf(typed, 0, Qt::CaseInsensitive);
    if (start < 0) {
        return words.toHtmlEscaped();
    }
    const qsizetype end = start + typed.size();
    return words.first(start).toHtmlEscaped() + QStringLiteral("<b>") + words.sliced(start, typed.size()).toHtmlEscaped()
        + QStringLiteral("</b>") + words.sliced(end).toHtmlEscaped();
}

} // namespace

SearchRowModel::SearchRowModel(QObject* parent)
    : KeyedListModel(parent)
{
}

int SearchRowModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : count();
}

QVariant SearchRowModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
        return {};
    }
    const Row& row = m_rows.at(index.row());
    switch (role) {
    case KindRole:
        return row.kind;
    case TitleRole:
        return row.title;
    case StyledTitleRole:
        return row.styledTitle;
    case DetailRole:
        return row.detail;
    case ArtworkUrlRole:
        return row.artworkUrl;
    case ArtworkIdRole:
        return row.artworkId;
    case RoundRole:
        return row.kind == QLatin1StringView("artist");
    default:
        return {};
    }
}

QHash<int, QByteArray> SearchRowModel::roleNames() const
{
    return {{KindRole, "kind"},
            {TitleRole, "title"},
            {StyledTitleRole, "styledTitle"},
            {DetailRole, "detail"},
            {ArtworkUrlRole, "artworkUrl"},
            {ArtworkIdRole, "artworkId"},
            {RoundRole, "round"}};
}

const core::SearchEntry* SearchRowModel::entryAt(int row) const
{
    return row >= 0 && row < count() ? &m_rows.at(row).entry : nullptr;
}

void SearchRowModel::setEntries(const QList<SearchEntry>& entries, const QString& typed)
{
    QList<Row> rows;
    for (const SearchEntry& entry : entries) {
        rows.append(rowOf(entry, typed));
    }
    const int before = count();
    replaceRows(m_rows, rows, [](const Row& row) { return row.entry.key(); });
    if (count() != before) {
        emit countChanged();
    }
}

SearchRowModel::Row SearchRowModel::rowOf(const SearchEntry& entry, const QString& typed)
{
    Row row{.entry = entry, .kind = {}, .title = {}, .styledTitle = {}, .detail = {}, .artworkUrl = {}, .artworkId = {}};
    switch (entry.kind) {
    case SearchEntry::Kind::Words:
        row.kind = QStringLiteral("words");
        row.title = entry.shownWords;
        break;
    case SearchEntry::Kind::Song:
        row.kind = QStringLiteral("song");
        row.title = core::displayTitle(entry.song.title);
        row.detail = withKind(tr("Song"), core::text::shownText(entry.song.artist));
        row.artworkUrl = CoverSource::forTrack(entry.song).displayUrl();
        row.artworkId = CoverSource::placeholderIdFor(entry.song);
        break;
    case SearchEntry::Kind::Online:
        row.kind = core::catalog::resourceTypeName(entry.item.type);
        row.title = entry.item.title;
        row.detail = detailOf(entry.item, row.kind);
        row.artworkUrl = coverOf(entry.item);
        // As its card and its page name it, so all draw the same placeholder.
        row.artworkId = row.kind + QLatin1Char(':') + entry.item.title;
        break;
    case SearchEntry::Kind::Library:
        row.kind = entry.page.kind;
        row.title = entry.page.title;
        row.detail = entry.page.kind == QLatin1StringView("artist")
            ? kindLabel(entry.page.kind)
            : withKind(kindLabel(entry.page.kind), entry.page.subtitle);
        row.artworkUrl = QUrl(entry.page.artworkUrl);
        row.artworkId = entry.page.artworkId.isEmpty() ? entry.page.kind + QLatin1Char(':') + entry.page.key
                                                       : entry.page.artworkId;
        break;
    }
    row.styledTitle = entry.kind == SearchEntry::Kind::Words ? withTypedInBold(row.title, typed) : QString();
    return row;
}

} // namespace lmp::ui
