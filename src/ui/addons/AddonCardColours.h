#pragma once

#include "core/async/Result.h"

#include <QByteArray>
#include <QColor>
#include <QFuture>
#include <QHash>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::ui {

// The colour of each playback addon's card: a dark shade of the strongest
// colour in the addon's logo, so that white words read well on every one.
//
// GUI thread only; logos are looked at on a worker thread.
class AddonCardColours final : public QObject {
    Q_OBJECT

public:
    using FetchPicture = std::function<QFuture<core::Result<QByteArray>>(const QString& url)>;

    explicit AddonCardColours(FetchPicture fetch, QObject* parent = nullptr);

    // A plain colour for an addon without a logo, or until its logo was looked at.
    [[nodiscard]] QColor colourFor(const QString& logoUrl) const;
    // Looks at the logo, once unless it could not be loaded.
    void lookAt(const QString& logoUrl);

    // The colour of a card for this picture: the plain one when it is black, white or grey.
    [[nodiscard]] static QColor cardColour(const QByteArray& logo);

signals:
    void changed();

private:
    const FetchPicture m_fetch;
    // By the logo's address; plain while it is on its way.
    QHash<QString, QColor> m_colours;
};

} // namespace lmp::ui
