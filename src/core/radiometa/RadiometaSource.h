#pragma once

#include "core/async/Result.h"
#include "core/model/Track.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"
#include "core/net/StoredAnswers.h"
#include "core/playback/TrackSourceResolver.h"
#include "core/radiometa/DirectoryServers.h"

#include <QByteArray>
#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

namespace lmp::core::radiometa {

// Radiometa, the built-in addon for live radio: finds stations in the public
// directory Radio Browser and plays them straight from the broadcaster.
//
// GUI thread only, where futures finish.
class RadiometaSource final : public QObject, public TrackSourceResolver {
    Q_OBJECT

public:
    using Stations = Result<QList<Track>>;

    struct Dependencies {
        net::IHttpTransport& transport;
        QByteArray userAgent;
        // Kept answers go here.
        QString answersFolder;
    };

    // The transport outlives this.
    explicit RadiometaSource(const Dependencies& dependencies, QObject* parent = nullptr);

    // Those with a name like `name`; without one, what a country listens to,
    // or the whole world with an empty country too.
    [[nodiscard]] QFuture<Stations> stations(const QString& name, const QString& country);

    // Where a station can be heard now. The directory counts the listener,
    // which is how it knows what is popular.
    [[nodiscard]] QFuture<Result<TrackSource>> resolve(const Track& station) override;

private:
    DirectoryServers m_directory;
    net::StoredAnswers m_storedLists;
    net::StoredAnswers m_storedAddresses;
};

} // namespace lmp::core::radiometa
