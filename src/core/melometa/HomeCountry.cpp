#include "core/melometa/HomeCountry.h"

#include "core/net/IHttpTransport.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QFuture>
#include <QList>

#include <algorithm>
#include <chrono>
#include <utility>

namespace lmp::core::melometa {

namespace {

// Free and without a key. Any site on Cloudflare answers at this path with
// the country the question came from.
constexpr QLatin1StringView kLocationPath{"/cdn-cgi/trace"};
constexpr QLatin1StringView kPublicLocationHost{"https://www.cloudflare.com"};
constexpr std::chrono::seconds kLocationTimeout{8};
constexpr qint64 kLargestLocationAnswer = 16 * 1024;

[[nodiscard]] net::HttpRequest locationRequest(const QUrl& address)
{
    net::HttpRequest request;
    request.url = address;
    request.timeout = kLocationTimeout;
    request.maxResponseBytes = kLargestLocationAnswer;
    return request;
}

} // namespace

bool isCountryCode(const QString& code)
{
    return code.size() == 2 && std::all_of(code.cbegin(), code.cend(), [](QChar letter) {
        return letter >= QLatin1Char('a') && letter <= QLatin1Char('z');
    });
}

QString countryInLocationAnswer(const QByteArray& answer)
{
    const QByteArray name = QByteArrayLiteral("loc=");
    const QByteArray unknownCountry = QByteArrayLiteral("xx");
    for (const QByteArray& line : answer.split('\n')) {
        if (!line.startsWith(name)) {
            continue;
        }
        const QByteArray country = line.mid(name.size()).trimmed().toLower();
        const QString code = QString::fromLatin1(country);
        return isCountryCode(code) && country != unknownCountry ? code : QString();
    }
    return {};
}

QUrl locationAddress(const QUrl& listsAddress)
{
    const QUrl host = listsAddress.isEmpty() ? QUrl(kPublicLocationHost, QUrl::StrictMode) : listsAddress;
    return host.resolved(QUrl(kLocationPath));
}

HomeCountry::HomeCountry(SettingsStore& settings, net::IHttpTransport& transport, const QUrl& listsAddress,
                         std::function<bool()> mayAsk, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_transport(transport)
    , m_locationAddress(locationAddress(listsAddress))
    , m_mayAsk(std::move(mayAsk))
{
}

QString HomeCountry::choice() const
{
    const QString stored = m_settings.string(settings::keys::MelometaCountry);
    return stored == Worldwide || isCountryCode(stored) ? stored : QString(Automatic);
}

void HomeCountry::choose(const QString& choice)
{
    const QString before = this->choice();
    m_settings.setString(settings::keys::MelometaCountry, choice);
    if (this->choice() != before) {
        emit changed();
    }
}

QString HomeCountry::wanted() const
{
    const QString chosen = choice();
    if (chosen == Worldwide) {
        return {};
    }
    const QString country = chosen == Automatic ? m_settings.string(settings::keys::MelometaLocation) : chosen;
    return isCountryCode(country) ? country : QString();
}

void HomeCountry::locate()
{
    if (m_located || choice() != Automatic || (m_mayAsk && !m_mayAsk())) {
        return;
    }
    m_located = true;
    m_transport.send(locationRequest(m_locationAddress)).then(this, [this](const Result<net::HttpResponse>& answer) {
        if (!answer) {
            m_located = false;
            return;
        }
        const QString before = wanted();
        m_settings.setString(settings::keys::MelometaLocation, countryInLocationAnswer(answer.value().body));
        if (wanted() != before) {
            emit changed();
        }
    });
}

} // namespace lmp::core::melometa
