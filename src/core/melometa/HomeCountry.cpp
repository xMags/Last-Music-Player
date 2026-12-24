#include "core/melometa/HomeCountry.h"

#include "core/net/IHttpTransport.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <QFuture>
#include <QList>
#include <QUrl>

#include <algorithm>
#include <chrono>

namespace lmp::core::melometa {

namespace {

// Free and without a key. Any site on Cloudflare answers at this path with
// the country the question came from.
constexpr QLatin1StringView kLocationAddress{"https://www.cloudflare.com/cdn-cgi/trace"};
constexpr std::chrono::seconds kLocationTimeout{8};
constexpr qint64 kLargestLocationAnswer = 16 * 1024;

[[nodiscard]] net::HttpRequest locationRequest()
{
    net::HttpRequest request;
    request.url = QUrl(kLocationAddress, QUrl::StrictMode);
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

HomeCountry::HomeCountry(SettingsStore& settings, net::IHttpTransport& transport, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
    , m_transport(transport)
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
    if (m_located || choice() != Automatic) {
        return;
    }
    m_located = true;
    m_transport.send(locationRequest()).then(this, [this](const Result<net::HttpResponse>& answer) {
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
