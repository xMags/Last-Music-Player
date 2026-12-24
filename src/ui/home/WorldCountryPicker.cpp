#include "ui/home/WorldCountryPicker.h"

#include "core/catalog/ContentLanguages.h"
#include "core/melometa/HomeCountry.h"

#include <QVariantMap>

#include <algorithm>

namespace lmp::ui {

using core::catalog::regionDisplayName;
using core::melometa::HomeCountry;

WorldCountryPicker::WorldCountryPicker(core::melometa::HomeCountry& country, QObject* parent)
    : QObject(parent)
    , m_country(country)
{
    connect(&m_country, &HomeCountry::changed, this, &WorldCountryPicker::changed);
}

QString WorldCountryPicker::label() const
{
    const QString shown = m_shown.isEmpty() ? tr("Worldwide") : regionDisplayName(m_shown);
    return m_country.choice() == HomeCountry::Automatic ? tr("Automatic (%1)").arg(shown) : shown;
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
    const QString current = m_country.choice();
    QVariantList choices;
    const auto offer = [&query, &current, &choices](const QString& name, const QString& code) {
        if (name.contains(query, Qt::CaseInsensitive)) {
            choices.append(QVariantMap{{QStringLiteral("name"), name},
                                       {QStringLiteral("code"), code},
                                       {QStringLiteral("selected"), code == current}});
        }
    };
    offer(tr("Automatic"), HomeCountry::Automatic);
    offer(tr("Worldwide"), HomeCountry::Worldwide);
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

void WorldCountryPicker::choose(const QString& choice)
{
    m_country.choose(choice);
}

} // namespace lmp::ui
