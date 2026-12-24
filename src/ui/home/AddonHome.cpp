#include "ui/home/AddonHome.h"

#include "core/addon/AddonHomeRows.h"
#include "core/library/TrackActions.h"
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

AddonHome::AddonHome(core::addon::AddonHomeRows& rows, core::TrackActions& actions, qsizetype shelfLength,
                     QObject* parent)
    : QObject(parent)
    , m_rows(rows)
    , m_actions(actions)
    , m_shelfLength(shelfLength)
{
    connect(&m_rows, &core::addon::AddonHomeRows::changed, this, &AddonHome::readRows);
}

void AddonHome::load()
{
    m_rows.load();
}

QList<HomeSectionListModel::Section> AddonHome::sections() const
{
    QList<HomeSectionListModel::Section> sections;
    for (const core::addon::AddonHomeRow& row : m_rows.rows()) {
        if (m_shelves.contains(row.key)) {
            sections.append({.key = row.key, .title = row.title, .tier = {}, .capability = QStringLiteral("addons"),
                             .kind = QStringLiteral("songs"), .link = true});
        }
    }
    return sections;
}

void AddonHome::readRows()
{
    QHash<QString, TrackListModel*> gone = std::exchange(m_shelves, {});
    for (const core::addon::AddonHomeRow& row : m_rows.rows()) {
        TrackListModel* shelf = gone.take(row.key);
        if (shelf == nullptr) {
            shelf = new TrackListModel(this);
        }
        // Only when its songs changed: a reset scrolls the shelf back to its
        // start.
        const QList<core::Track> songs = row.songs.mid(0, m_shelfLength);
        if (!showsSameSongs(shelf->tracks(), songs)) {
            shelf->setTracks(m_actions.withLikes(songs));
        }
        m_shelves.insert(row.key, shelf);
    }
    // Home lets go of the shelves in its answer to changed().
    emit changed();
    for (TrackListModel* shelf : std::as_const(gone)) {
        shelf->deleteLater();
    }
}

} // namespace lmp::ui
