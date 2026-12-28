#include "ui/tracks/TrackMenuBuilder.h"

#include <QCoreApplication>

#include "core/addon/AddonSongIdentity.h"
#include "core/model/SingleRelease.h"

namespace lmp::ui {

namespace {

struct MenuTexts {
    Q_DECLARE_TR_FUNCTIONS(TrackMenu)
};

[[nodiscard]] QString heartLabel(const core::Track& track)
{
    if (core::addon::isStation(track)) {
        return track.liked ? MenuTexts::tr("Remove from your stations") : MenuTexts::tr("Save to your stations");
    }
    return track.liked ? MenuTexts::tr("Remove from Liked Songs") : MenuTexts::tr("Add to Liked Songs");
}

} // namespace

QList<MenuItemListModel::Item> TrackMenuBuilder::songMenu(const core::Track& track, const Abilities& abilities,
                                                          const QString& playlistKey)
{
    QList<MenuItemListModel::Item> items;
    if (abilities.play) {
        items.append({.id = QString(Play), .label = MenuTexts::tr("Play now"), .iconName = QStringLiteral("play")});
        items.append({.id = QString(PlayNext), .label = MenuTexts::tr("Play next"), .iconName = QStringLiteral("play-next")});
        items.append({.id = QString(Queue), .label = MenuTexts::tr("Add to queue"), .iconName = QStringLiteral("queue-add")});
    }
    if (abilities.isPlayed) {
        items.append({.id = QString(*abilities.isPlayed ? MarkNotPlayed : MarkPlayed),
                      .label = *abilities.isPlayed ? MenuTexts::tr("Mark as not played")
                                                   : MenuTexts::tr("Mark as played"),
                      .iconName = QStringLiteral("check"),
                      .separatorBefore = true});
    }
    if (abilities.isDescriptionOpen) {
        items.append({.id = QString(Description),
                      .label = *abilities.isDescriptionOpen ? MenuTexts::tr("Hide description")
                                                            : MenuTexts::tr("Show description"),
                      .iconName = QStringLiteral("info"),
                      .separatorBefore = !abilities.isPlayed});
    }
    if (abilities.keep) {
        items.append({.id = QString(AddToPlaylist),
                      .label = MenuTexts::tr("Add to playlist"),
                      .iconName = QStringLiteral("playlist-add"),
                      .separatorBefore = true});
    }
    // A station can be saved in every mode.
    if (abilities.keep || core::addon::isStation(track)) {
        items.append({.id = QString(Like),
                      .label = heartLabel(track),
                      .iconName = track.liked ? QStringLiteral("heart-fill") : QStringLiteral("heart"),
                      .separatorBefore = !abilities.keep});
    }
    // Download, Remove download, Cancel download or Retry, in a group of
    // its own.
    if (abilities.download == QLatin1StringView("offer")) {
        items.append({.id = QString(Download),
                      .label = MenuTexts::tr("Download"),
                      .iconName = QStringLiteral("download"),
                      .separatorBefore = true});
    } else if (abilities.download == QLatin1StringView("done")) {
        items.append({.id = QString(RemoveDownload),
                      .label = MenuTexts::tr("Remove download"),
                      .iconName = QStringLiteral("trash"),
                      .separatorBefore = true});
    } else if (abilities.download == QLatin1StringView("failed")) {
        items.append({.id = QString(RetryDownload),
                      .label = MenuTexts::tr("Download failed · Retry"),
                      .iconName = QStringLiteral("alert"),
                      .separatorBefore = true});
    } else if (abilities.download == QLatin1StringView("pending")) {
        items.append({.id = QString(RemoveDownload),
                      .label = MenuTexts::tr("Cancel download"),
                      .iconName = QStringLiteral("download"),
                      .separatorBefore = true});
    }
    if (!playlistKey.isEmpty() && abilities.keep && abilities.moveUp) {
        items.append({.id = QString(MoveUp), .label = MenuTexts::tr("Move up"), .iconName = QStringLiteral("arrow-up")});
    }
    if (!playlistKey.isEmpty() && abilities.keep && abilities.moveDown) {
        items.append({.id = QString(MoveDown), .label = MenuTexts::tr("Move down"), .iconName = QStringLiteral("arrow-down")});
    }
    if (!playlistKey.isEmpty() && abilities.keep) {
        items.append({.id = QString(RemoveFromPlaylist),
                      .label = MenuTexts::tr("Remove from playlist"),
                      .iconName = QStringLiteral("trash"),
                      .danger = true});
    }
    if (abilities.mix) {
        items.append({.id = QString(Mix),
                      .label = MenuTexts::tr("Start mix"),
                      .iconName = QStringLiteral("radio"),
                      .separatorBefore = true});
    }
    if (abilities.share) {
        items.append({.id = QString(Share),
                      .label = MenuTexts::tr("Share"),
                      .iconName = QStringLiteral("share"),
                      .separatorBefore = !abilities.mix});
    }
    if (abilities.artist) {
        items.append({.id = QString(Artist),
                      .label = MenuTexts::tr("Go to artist"),
                      .iconName = QStringLiteral("person"),
                      .separatorBefore = true});
    }
    if (abilities.album && !core::looksLikeSingle(track)) {
        const bool isEpisode = core::addon::isEpisode(track);
        items.append({.id = QString(Album),
                      .label = isEpisode ? MenuTexts::tr("Go to podcast") : MenuTexts::tr("Go to album"),
                      .iconName = isEpisode ? QStringLiteral("nav-podcasts") : QStringLiteral("album"),
                      .separatorBefore = !abilities.artist});
    }
    return items;
}

} // namespace lmp::ui
