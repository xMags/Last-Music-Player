#include "core/account/LoopbackCallback.h"

#include "core/account/LoopbackRequest.h"
#include "core/app/AppIdentity.h"
#include "core/language/AppLanguage.h"

#include <QAbstractSocket>
#include <QByteArrayView>
#include <QCoreApplication>
#include <QHostAddress>
#include <QTcpSocket>

#include <utility>

namespace lmp::core::account {

namespace {

// After this many refused requests the wait ends, so a local process cannot
// keep the sign-in open by probing it.
constexpr int kMaxRefusedRequests = 8;

// The headers every page is sent with. The address still holds the one-time
// code, so nothing is cached or sent on as a referrer; the page is
// self-contained (its own style and one inline script), and nothing is
// loaded, framed or submitted.
constexpr QByteArrayView kPageHeaders{
    "Content-Type: text/html; charset=utf-8\r\n"
    "Cache-Control: no-store\r\n"
    "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
    "base-uri 'none'; form-action 'none'; frame-ancestors 'none'\r\n"
    "Referrer-Policy: no-referrer\r\n"
    "X-Content-Type-Options: nosniff\r\n"
    "Connection: close\r\n\r\n"};

// The look of the page: the Last Music record sleeve from the sign-in screen,
// small, as the cross-platform desktop app shows it. Only fonts Windows ships,
// so the page needs no network.
constexpr QByteArrayView kPageStyle{
    "html,body{height:100%;margin:0}"
    "body{display:grid;place-items:center;padding:24px;box-sizing:border-box;overflow:hidden;"
    "background:#0e1416 radial-gradient(60% 55% at 50% 45%,#15262a 0%,#0e1416 70%);color:#f4f1ea;"
    "font-family:'Segoe UI Variable Text','Segoe UI',system-ui,sans-serif}"
    ".deck{position:relative;width:min(380px,100%);padding-top:120px}"
    ".slot{position:absolute;left:50%;top:0;width:240px;height:240px;margin-left:-120px;"
    "animation:rise 1.1s cubic-bezier(.2,.8,.2,1) .2s both}"
    ".rec{width:100%;height:100%;border-radius:50%;"
    "background:repeating-radial-gradient(circle,#171717 0 1px,#0f0f0f 1px 2.5px);"
    "box-shadow:0 24px 50px rgba(0,0,0,.6),0 0 0 1px rgba(255,255,255,.04);"
    "animation:spin 8s linear infinite}"
    ".rec::after{content:\"\";position:absolute;inset:33%;border-radius:50%;"
    "background:radial-gradient(circle,#0e1416 0 8%,#f0806a 9% 86%,#0b0b0b 87%)}"
    ".sleeve{position:relative;padding:26px 24px 24px;background:#00505e;"
    "box-shadow:0 1px 0 rgba(255,255,255,.08) inset,0 40px 70px -20px rgba(0,0,0,.7),"
    "0 14px 28px rgba(0,0,0,.35);animation:fade .6s cubic-bezier(.2,.8,.2,1) both}"
    ".meta{display:flex;justify-content:space-between;align-items:center;gap:12px;"
    "font:500 11px/1 'Cascadia Mono',Consolas,monospace;letter-spacing:.16em;color:#cde7ec}"
    ".status{display:flex;align-items:center;gap:8px}"
    ".dot{width:7px;height:7px;border-radius:50%}"
    ".ok .dot{background:#6ee7b7}.bad .dot{background:#ff9f87}"
    "h1{margin:26px 0 0;font:900 34px/1 'Arial Black','Segoe UI Black',sans-serif;"
    "letter-spacing:-.01em;white-space:nowrap}"
    "h1 span{color:#f0806a}"
    "h2{margin:22px 0 6px;font-size:18px;font-weight:600}"
    "p{margin:0;font-size:14px;line-height:1.5;color:#dcebee}"
    ".foot{margin-top:26px;font-size:10px;letter-spacing:.14em}"
    "@keyframes spin{to{transform:rotate(360deg)}}"
    "@keyframes rise{from{transform:translateY(90px) rotate(-60deg)}to{transform:none}}"
    "@keyframes fade{from{opacity:0;transform:translateY(14px)}to{opacity:1;transform:none}}"
    // Letters that join or form clusters stay together.
    ":lang(ar),:lang(hi){letter-spacing:0!important}"
    "@media (prefers-reduced-motion:reduce){*{animation:none!important}}"};

struct PageTexts {
    Q_DECLARE_TR_FUNCTIONS(SignInPage)
};

// What one page says. Every field is a text from this file, never request
// data.
struct PageText {
    QByteArrayView statusLine;
    bool signedIn = false;
    QString heading;
    QString message;
};

[[nodiscard]] QByteArray html(const QString& text)
{
    return text.toHtmlEscaped().toUtf8();
}

// The page's language and, for one read from the right, its direction.
[[nodiscard]] QByteArray languageAttributes()
{
    const language::AppLanguage& shown = language::currentLanguage();
    QString code = shown.code;
    const QByteArray lang = "lang=\"" + code.replace(QLatin1Char('_'), QLatin1Char('-')).toLatin1() + '"';
    return shown.direction == Qt::RightToLeft ? lang + " dir=\"rtl\"" : lang;
}

QByteArray buildPage(const PageText& text)
{
    QByteArray page;
    page.reserve(4096);
    page += text.statusLine;
    page += "\r\n";
    page += kPageHeaders;
    page += "<!doctype html><html ";
    page += languageAttributes();
    page += "><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
            "<meta name=\"color-scheme\" content=\"dark\"><title>";
    page += html(text.signedIn ? PageTexts::tr("Signed in") : PageTexts::tr("Sign-in failed"));
    page += " - Last Music Player";
    page += "</title><style>";
    page += kPageStyle;
    page += "</style></head><body><div class=\"deck\"><div class=\"slot\" aria-hidden=\"true\">"
            "<div class=\"rec\"></div></div><main class=\"sleeve ";
    page += text.signedIn ? "ok" : "bad";
    page += "\"><div class=\"meta\"><span class=\"status\"><span class=\"dot\"></span>";
    page += html(text.signedIn ? PageTexts::tr("SIGNED IN") : PageTexts::tr("SIGN-IN FAILED"));
    page += "</span><span>VOL. 01</span></div><h1>LAST <span>MUSIC</span></h1><h2>";
    page += html(text.heading);
    page += "</h2><p>";
    page += html(text.message);
    page += "</p><div class=\"meta foot\"><span>";
    page += html(PageTexts::tr("INVITE ONLY"));
    page += "</span><span>&copy; LAST PROJECTS 2026</span></div>"
            "</main></div>"
            // Takes the one-time code out of the address bar and the tab's
            // history entry. Nothing is requested: the listener has closed.
            "<script>try{history.replaceState(null,\"\",\"";
    page += text.signedIn ? "/signed-in" : "/sign-in-failed";
    page += "\")}catch(e){}</script></body></html>";
    return page;
}

// The answer to each outcome, built once.
const QByteArray& pageFor(LoopbackRequestOutcome outcome)
{
    static const QByteArray signedIn = buildPage({
        .statusLine = "HTTP/1.1 200 OK",
        .signedIn = true,
        .heading = PageTexts::tr("You're signed in"),
        .message = PageTexts::tr("You can close this tab and go back to Last Music Player."),
    });
    static const QByteArray cancelled = buildPage({
        .statusLine = "HTTP/1.1 400 Bad Request",
        .heading = PageTexts::tr("Sign-in failed"),
        .message = PageTexts::tr("Sign-in was cancelled in the browser. Nothing was changed on your account."),
    });
    static const QByteArray refused = buildPage({
        .statusLine = "HTTP/1.1 400 Bad Request",
        .heading = PageTexts::tr("Sign-in failed"),
        .message = PageTexts::tr("This sign-in did not match the request that started it. "
                                 "Go back to Last Music Player and try again."),
    });
    switch (outcome) {
    case LoopbackRequestOutcome::Code:
        return signedIn;
    case LoopbackRequestOutcome::Cancelled:
        return cancelled;
    case LoopbackRequestOutcome::Invalid:
        break;
    }
    return refused;
}

// Text that must travel as single bytes; empty when a character is outside
// ASCII.
QByteArray asciiBytes(const QString& text)
{
    QByteArray bytes;
    bytes.reserve(text.size());
    for (const QChar character : text) {
        if (character.unicode() > 0x7f) {
            return {};
        }
        bytes.append(static_cast<char>(character.unicode()));
    }
    return bytes;
}

void closeWithoutAnswer(QTcpSocket* socket)
{
    socket->abort();
    socket->deleteLater();
}

} // namespace

LoopbackCallback::LoopbackCallback(QObject* parent)
    : LoopbackCallback(Limits{}, parent)
{
}

LoopbackCallback::LoopbackCallback(Limits limits, QObject* parent)
    : QObject(parent)
    , m_limits(limits)
{
    m_waitTimer.setSingleShot(true);
    m_readTimer.setSingleShot(true);
    // One connection waits in the system backlog at a time, as before.
    m_server.setListenBacklogSize(1);
    connect(&m_server, &QTcpServer::newConnection, this, [this]() { takeNextConnection(); });
    connect(&m_server, &QTcpServer::acceptError, this, [this](QAbstractSocket::SocketError) {
        finish(Failure::of(FailureKind::Network, QStringLiteral("sign-in callback could not accept a connection")));
    });
    connect(&m_waitTimer, &QTimer::timeout, this,
            [this]() { finish(Failure::of(FailureKind::Timeout, QStringLiteral("sign-in callback timed out"))); });
    // A connection that does not deliver its request in time is answered
    // with what it sent so far.
    connect(&m_readTimer, &QTimer::timeout, this, [this]() { answerRequest(); });
}

LoopbackCallback::~LoopbackCallback()
{
    finish(Failure::of(FailureKind::Cancelled, QStringLiteral("sign-in callback was destroyed")));
}

QFuture<Result<QString>> LoopbackCallback::start(const QString& expectedState)
{
    finish(Failure::of(FailureKind::Cancelled, QStringLiteral("a newer sign-in callback started")));

    m_promise.emplace();
    m_promise->start();
    QFuture<Result<QString>> future = m_promise->future();
    m_refusedRequests = 0;
    m_redirectUri.clear();
    m_expectedState = asciiBytes(expectedState);
    m_expectedPath = asciiBytes(AppIdentity::accountCallbackPath());
    if (m_expectedState.isEmpty() || m_expectedPath.isEmpty()) {
        finish(Failure::of(FailureKind::InvalidResponse, QStringLiteral("sign-in callback state is not usable")));
        return future;
    }
    if (!listenOnLoopback()) {
        finish(Failure::of(FailureKind::Network, QStringLiteral("sign-in callback could not listen")));
        return future;
    }
    m_waitTimer.start(m_limits.wholeWait);
    return future;
}

QString LoopbackCallback::redirectUri() const
{
    return m_redirectUri;
}

void LoopbackCallback::cancel()
{
    finish(Failure::of(FailureKind::Cancelled, QStringLiteral("sign-in callback was cancelled")));
}

bool LoopbackCallback::listenOnLoopback()
{
    // Port 0: the operating system picks a free port.
    bool ipv6 = false;
    if (!m_server.listen(QHostAddress(QHostAddress::LocalHost), 0)) {
        if (!m_server.listen(QHostAddress(QHostAddress::LocalHostIPv6), 0)) {
            return false;
        }
        ipv6 = true;
    }
    const QByteArray port = QByteArray::number(m_server.serverPort());
    m_authority = (ipv6 ? QByteArrayLiteral("[::1]:") : QByteArrayLiteral("127.0.0.1:")) + port;
    m_redirectUri =
        QStringLiteral("http://") + QString::fromLatin1(m_authority) + QString::fromLatin1(m_expectedPath);
    return true;
}

void LoopbackCallback::takeNextConnection()
{
    // Requests are answered one at a time, as they arrive.
    if (!m_promise || m_connection || !m_server.hasPendingConnections()) {
        return;
    }
    QTcpSocket* socket = m_server.nextPendingConnection();
    if (socket == nullptr) {
        return;
    }
    // Qt keeps no more unread bytes than one request may have.
    socket->setReadBufferSize(kMaxLoopbackRequestBytes);
    m_connection = socket;
    m_request.clear();
    connect(socket, &QTcpSocket::readyRead, this, [this]() { readRequest(); });
    connect(socket, &QTcpSocket::disconnected, this, [this]() { readRequest(); answerRequest(); });
    connect(socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        readRequest();
        answerRequest();
    });
    m_readTimer.start(m_limits.requestRead);
    readRequest();
}

void LoopbackCallback::readRequest()
{
    if (!m_connection) {
        return;
    }
    const qint64 room = kMaxLoopbackRequestBytes - m_request.size();
    if (room > 0) {
        m_request += m_connection->read(room);
    }
    // The request ends at the blank line after the headers; a body is never
    // expected. A full buffer is answered as it is.
    if (m_request.contains("\r\n\r\n") || m_request.size() >= kMaxLoopbackRequestBytes) {
        answerRequest();
    }
}

void LoopbackCallback::answerRequest()
{
    if (!m_connection || !m_promise) {
        return;
    }
    m_readTimer.stop();
    QTcpSocket* socket = m_connection.data();
    m_connection.clear();
    socket->disconnect(this);

    const LoopbackRequestResult request = parseLoopbackRequest(m_request, m_authority, m_expectedPath, m_expectedState);
    m_request.clear();
    const QByteArray& page = pageFor(request.outcome);
    if (socket->state() == QAbstractSocket::ConnectedState) {
        // The socket closes itself once the page is written.
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        socket->write(page.data(), page.size());
        socket->disconnectFromHost();
    } else {
        closeWithoutAnswer(socket);
    }

    switch (request.outcome) {
    case LoopbackRequestOutcome::Code:
        finish(request.code);
        return;
    case LoopbackRequestOutcome::Cancelled:
        finish(Failure::of(FailureKind::Cancelled, QStringLiteral("sign-in was stopped in the browser")));
        return;
    case LoopbackRequestOutcome::Invalid:
        break;
    }
    ++m_refusedRequests;
    if (m_refusedRequests >= kMaxRefusedRequests) {
        finish(Failure::of(FailureKind::InvalidResponse, QStringLiteral("sign-in callback refused too many requests")));
        return;
    }
    takeNextConnection();
}

void LoopbackCallback::finish(Result<QString> result)
{
    if (!m_promise) {
        return;
    }
    // Everything is closed before the result is published, because a
    // continuation may start a new wait or destroy this object.
    QPromise<Result<QString>> promise = std::move(*m_promise);
    m_promise.reset();
    m_waitTimer.stop();
    m_readTimer.stop();
    if (m_connection) {
        QTcpSocket* socket = m_connection.data();
        m_connection.clear();
        socket->disconnect(this);
        closeWithoutAnswer(socket);
    }
    while (m_server.hasPendingConnections()) {
        if (QTcpSocket* pending = m_server.nextPendingConnection(); pending != nullptr) {
            closeWithoutAnswer(pending);
        }
    }
    m_server.close();
    m_request.clear();

    promise.addResult(std::move(result));
    promise.finish();
}

} // namespace lmp::core::account
