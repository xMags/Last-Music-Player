#pragma once

#include "core/catalog/BroadcastSource.h"
#include "ui/catalog/CatalogCardModel.h"

#include <QColor>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

namespace lmp::ui {

class Navigator;

// The page of one podcast topic (App.podcastTopic): its name, its picture and the
// podcasts people in the listener's country hear. Follows the navigator: a PodcastTopic
// route loads here, and one returned to shows what it held while it asks again.
//
// GUI thread only.
class PodcastTopicViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.podcastTopic")

    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    // The object on the topic's tile, and the colour its glow fades into.
    Q_PROPERTY(QString tileObject READ tileObject NOTIFY changed FINAL)
    Q_PROPERTY(QColor tileColor READ tileColor NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::CatalogCardModel* podcasts READ podcasts CONSTANT FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    // Why `podcasts` is empty; empty otherwise.
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    // Asking again may help.
    Q_PROPERTY(bool canRetry READ canRetry NOTIFY changed FINAL)

public:
    struct Parts {
        // Who is asked now.
        std::function<core::catalog::BroadcastSource&()> broadcasts;
        Navigator& navigator;
        // Whose listeners to answer for (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    // Everything in `parts` outlives this.
    explicit PodcastTopicViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString title() const;
    [[nodiscard]] QString tileObject() const;
    [[nodiscard]] QColor tileColor() const;
    [[nodiscard]] CatalogCardModel* podcasts() { return &m_podcasts; }
    [[nodiscard]] bool loading() const { return m_isAsking && m_podcasts.count() == 0; }
    [[nodiscard]] QString error() const { return m_podcasts.count() == 0 ? m_error : QString(); }
    [[nodiscard]] bool canRetry() const { return m_canRetry; }

    // Asks again, when the page is open.
    Q_INVOKABLE void refresh();

signals:
    void changed();
    // The podcasts are here, where there were none.
    void arrived();

private:
    void followNavigator();
    void take(const core::catalog::BroadcastSource::PopularPodcasts& answer);
    void takeFailure(const core::Failure& failure);

    Parts m_parts;
    core::catalog::PodcastTopic m_topic;
    CatalogCardModel m_podcasts;
    QString m_error;
    // Where the last answer came from: another source cannot open its podcasts.
    const core::catalog::BroadcastSource* m_source = nullptr;
    // An answer to an older question is dropped.
    std::uint64_t m_request = 0;
    bool m_isAsking = false;
    bool m_canRetry = false;
};

} // namespace lmp::ui
