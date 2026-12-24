#pragma once

#include <QByteArray>
#include <QLatin1StringView>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

namespace lmp::core {
class SettingsStore;
namespace net {
class IHttpTransport;
}
} // namespace lmp::core

namespace lmp::core::melometa {

// Two lowercase letters, as the country files are named.
[[nodiscard]] bool isCountryCode(const QString& code);

// The country in a location answer, lines of name=value with one "loc=IN":
// lowercase, or empty when it names none.
[[nodiscard]] QString countryInLocationAnswer(const QByteArray& answer);

// Who is asked where the connection is: the host of the lists, or a public
// one while there is none.
[[nodiscard]] QUrl locationAddress(const QUrl& listsAddress);

// The country whose artists Melometa's Home shows: the one the user picked,
// or, until they pick, the one their internet connection is in. GUI thread
// only.
class HomeCountry final : public QObject {
    Q_OBJECT

public:
    // The choices beside a country's code.
    static constexpr QLatin1StringView Automatic{""};
    static constexpr QLatin1StringView Worldwide{"world"};

    // `settings` and `transport` outlive this. `listsAddress` is where the
    // lists are published (listsAddress()), if they are. While `mayAsk` says
    // no, locate() asks nobody; without it, it always may.
    HomeCountry(SettingsStore& settings, net::IHttpTransport& transport, const QUrl& listsAddress = {},
                std::function<bool()> mayAsk = {}, QObject* parent = nullptr);

    // Automatic, Worldwide or a country's code.
    [[nodiscard]] QString choice() const;
    // Keeps the choice; anything unknown is Automatic.
    void choose(const QString& choice);

    // The country to show: lowercase, or empty for the whole world, which is
    // also the answer while the connection's country is not known.
    [[nodiscard]] QString wanted() const;

    // Asks where the connection is, if the choice is Automatic and this run
    // has not found out yet. The last answer is kept for the next start and
    // for when nobody answers.
    void locate();

signals:
    // choice() or wanted() is another.
    void changed();

private:
    SettingsStore& m_settings;
    net::IHttpTransport& m_transport;
    const QUrl m_locationAddress;
    const std::function<bool()> m_mayAsk;
    // Asked and not refused, so there is nothing to ask again.
    bool m_located = false;
};

} // namespace lmp::core::melometa
