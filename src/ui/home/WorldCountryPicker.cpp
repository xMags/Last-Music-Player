#include "ui/home/WorldCountryPicker.h"

#include "core/catalog/ContentLanguages.h"
#include "core/melometa/HomeCountry.h"

#include <QVariantMap>

#include <algorithm>

namespace lmp::ui {

using core::catalog::regionDisplayName;

WorldCountryPicker::WorldCountryPicker(core::melometa::HomeCountry& country, QObject* parent)
    : QObject(parent)
    , m_country(country)
{
}

QString WorldCountryPicker::label() const
{
    return m_shown.isEmpty() ? tr("Worldwide") : tr("Music from: %1").arg(regionDisplayName(m_shown));
}

void WorldCountryPicker::setSearch(const QString& search)
{
    if (search != m_search) {
        m_search = search;
        emit changed();
    }
}

QVariantList WorldCountryPicker::choices() const
{
    const QString query = m_search.trimmed();
    QVariantList choices;
    const auto offer = [this, &query, &choices](const QString& name, const QString& code) {
        if (name.contains(query, Qt::CaseInsensitive)) {
            choices.append(QVariantMap{{QStringLiteral("name"), name},
                                       {QStringLiteral("code"), code},
                                       {QStringLiteral("selected"), code == m_shown}});
        }
    };
    offer(tr("Worldwide"), QString());
    for (const QString& country : m_countries) {
        offer(regionDisplayName(country), country);
    }
    return choices;
}

void WorldCountryPicker::show(const QString& country, const QStringList& countries)
{
    m_shown = country;
    m_countries = countries;
    std::sort(m_countries.begin(), m_countries.end(), [](const QString& left, const QString& right) {
        return regionDisplayName(left).localeAwareCompare(regionDisplayName(right)) < 0;
    });
    emit changed();
}

void WorldCountryPicker::choose(const QString& country)
{
    if (country == m_shown) {
        return;
    }
    m_country.choose(country);
    emit chosen();
}

} // namespace lmp::ui
