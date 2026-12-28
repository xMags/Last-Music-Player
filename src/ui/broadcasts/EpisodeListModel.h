#pragma once

#include "core/model/Track.h"
#include "core/podcasts/EpisodePlace.h"
#include "ui/models/KeyedListModel.h"

#include <QHash>
#include <QList>
#include <QtQml/qqmlregistration.h>

namespace lmp::core {
class PlayerController;
namespace podcasts {
class EpisodePlaces;
} // namespace podcasts
} // namespace lmp::core

namespace lmp::ui {

// Podcast episodes for QML, each with how much of it was heard and whether it
// plays. Both are followed while the list shows.
//
// GUI thread only.
class EpisodeListModel final : public KeyedListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by the podcast pages")

    Q_PROPERTY(int count READ count NOTIFY countChanged FINAL)

public:
    enum Role {
        TitleRole = Qt::UserRole + 1,
        PodcastRole,
        NotesRole,
        // The notes as one line.
        NotesLineRole,
        ArtworkUrlRole,
        ArtworkIdRole,
        // "28 Dec".
        DateTextRole,
        // "38 min", "23 min left" or "Played".
        TimeTextRole,
        // How much was heard, from 0 to 1.
        ProgressRole,
        StartedRole,
        PlayedRole,
        // The player holds it, playing or paused.
        CurrentRole,
        PlayingRole,
        // What its download goes by.
        RemoteUrlRole,
    };
    Q_ENUM(Role)

    // Both outlive this.
    EpisodeListModel(const core::podcasts::EpisodePlaces& places, const core::PlayerController& player,
                     QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }
    [[nodiscard]] bool has(int row) const { return row >= 0 && row < m_rows.size(); }
    [[nodiscard]] const core::Track& episodeAt(int row) const { return m_rows.at(row).episode; }
    // The player holds it, playing or paused.
    [[nodiscard]] bool isCurrent(int row) const { return has(row) && m_rows.at(row).isCurrent; }
    [[nodiscard]] QList<core::Track> episodes() const;
    // Those already in the list keep their rows.
    void setEpisodes(const QList<core::Track>& episodes);

signals:
    void countChanged();

private:
    struct Row {
        core::Track episode;
        core::podcasts::EpisodePlace place;
        bool isCurrent = false;
        bool isPlaying = false;

        friend bool operator==(const Row&, const Row&) = default;
    };

    // Reads anew what was heard and what plays.
    void refresh();
    void show(const QList<core::Track>& episodes);
    [[nodiscard]] static QString timeText(const Row& row);

    const core::podcasts::EpisodePlaces& m_places;
    const core::PlayerController& m_player;
    QList<Row> m_rows;
};

} // namespace lmp::ui
