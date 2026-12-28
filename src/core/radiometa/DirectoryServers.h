#pragma once

#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QByteArray>
#include <QFuture>
#include <QObject>
#include <QString>
#include <QStringList>

namespace lmp::core::radiometa {

// Sends questions for Radio Browser to one of its servers. Volunteers run
// them; they come and go, so the directory asks every app to fetch the list,
// to choose at random and to go on to the next when one doesn't answer.
//
// Questions are addressed to DirectoryHost, whichever server gets them.
//
// GUI thread only, where futures finish.
class DirectoryServers final : public QObject, public net::IHttpTransport {
    Q_OBJECT

public:
    // Leads to all of them.
    static constexpr QLatin1StringView DirectoryHost{"all.api.radio-browser.info"};

    // The transport outlives this. The directory wants to know which app asks.
    DirectoryServers(net::IHttpTransport& transport, QByteArray userAgent, QObject* parent = nullptr);

    [[nodiscard]] QFuture<Result<net::HttpResponse>> send(const net::HttpRequest& request) override;

private:
    [[nodiscard]] QFuture<Result<net::HttpResponse>> askOneOf(QStringList servers, const net::HttpRequest& request);
    void takeList(const Result<net::HttpResponse>& answer);

    net::IHttpTransport& m_transport;
    const QByteArray m_userAgent;
    // In the order they are asked; empty until the list was fetched.
    QStringList m_servers;
};

} // namespace lmp::core::radiometa
