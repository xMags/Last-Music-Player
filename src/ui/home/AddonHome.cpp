#include "ui/home/AddonHome.h"

#include "core/addon/AddonHomeRows.h"
#include "core/library/TrackActions.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/home/WorldSongs.h"
#include "ui/tracks/TrackListModel.h"

#include <algorithm>
#include <utility>

namespace lmp::ui {

namespace {

// Hearts aside: they follow likes on their own.
[[nodiscard]] bool showsSameSongs(const QList<core::Track>& shown, const QList<core::Track>& wanted)
{
    return std::equal(shown.cbegin(), shown.cend(), wanted.cbegin(), wanted.cend(),
                      [](const core::Track& left, const core::Track& right) {
                          return left.sourceUrl == right.sourceUrl && left.title == right.title
                              && left.artist == right.artist && left.artworkUrl == right.artworkUrl;
                      });
}

} // namespace

AddonHome::AddonHome(Rows rows, core::TrackActions& actions, qsizetype shelfLength, QObject* parent)
    : QObject(parent)
    , m_rows(std::move(rows))
    , m_actions(actions)
    , m_shelfLength(shelfLength)
{
}

QList<HomeSectionListModel::Section> AddonHome::sections() const
{
    QList<HomeSectionListModel::Section> sections;
    for (const core::addon::AddonHomeRow& row : m_rows()) {
        if (row.isToCome || m_shelves.contains(row.key)) {
            const bool holdsSongs = row.shelf.type == core::catalog::ResourceType::Song;
            sections.append({.key = row.key, .title = row.title, .tier = {}, .capability = QStringLiteral("addons"),
                             .kind = holdsSongs ? QStringLiteral("songs") : QStringLiteral("catalog"),
                             .link = !row.isToCome, .pending = row.isToCome});
        }
    }
    return sections;
}

QList<TrackListModel*> AddonHome::songShelves() const
{
    QList<TrackListModel*> shelves;
    for (const Models& models : m_shelves) {
        if (models.songs != nullptr) {
            shelves.append(models.songs);
        }
    }
    return shelves;
}

void AddonHome::readRows()
{
    QHash<QString, Models> gone = std::exchange(m_shelves, {});
    for (const core::addon::AddonHomeRow& row : m_rows()) {
        if (row.isToCome) {
            continue;
        }
        const Models models = modelsFor(row, gone.value(row.key));
        m_shelves.insert(row.key, models);
        Models& left = gone[row.key];
        left.songs = left.songs == models.songs ? nullptr : left.songs;
        left.cards = left.cards == models.cards ? nullptr : left.cards;
    }
    // Home lets go of the shelves in its answer to changed().
    emit changed();
    for (const Models& models : std::as_const(gone)) {
        if (models.songs != nullptr) {
            models.songs->deleteLater();
        }
        if (models.cards != nullptr) {
            models.cards->deleteLater();
        }
    }
}

AddonHome::Models AddonHome::modelsFor(const core::addon::AddonHomeRow& row, const Models& shown)
{
    if (row.shelf.type != core::catalog::ResourceType::Song) {
        CatalogCardModel* cards = shown.cards != nullptr ? shown.cards : new CatalogCardModel(this);
        cards->setItems(row.shelf.items.mid(0, m_shelfLength));
        return {.songs = nullptr, .cards = cards};
    }
    TrackListModel* shelf = shown.songs != nullptr ? shown.songs : new TrackListModel(this);
    // Only when its songs changed: a reset scrolls the shelf back to its
    // start.
    const QList<core::Track> songs = songsOf(row.shelf, m_shelfLength);
    if (!showsSameSongs(shelf->tracks(), songs)) {
        shelf->setTracks(m_actions.withLikes(songs));
    }
    return {.songs = shelf, .cards = nullptr};
}

} // namespace lmp::ui
