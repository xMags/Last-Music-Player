#include "ui/images/CountryPictures.h"

#include <QLatin1StringView>

#include <algorithm>
#include <array>

namespace lmp::ui {

namespace {

struct CountryPicture {
    QLatin1StringView code;
    QLatin1StringView picture;
};
constexpr std::array kCountryPictures{
    CountryPicture{QLatin1StringView("ae"), QLatin1StringView("cities/dubai")},
    CountryPicture{QLatin1StringView("ar"), QLatin1StringView("cities/buenos-aires")},
    CountryPicture{QLatin1StringView("at"), QLatin1StringView("cities/vienna")},
    CountryPicture{QLatin1StringView("au"), QLatin1StringView("cities/sydney")},
    CountryPicture{QLatin1StringView("br"), QLatin1StringView("cities/rio-de-janeiro")},
    CountryPicture{QLatin1StringView("ca"), QLatin1StringView("cities/toronto")},
    CountryPicture{QLatin1StringView("ch"), QLatin1StringView("cities/zurich")},
    CountryPicture{QLatin1StringView("cl"), QLatin1StringView("cities/santiago")},
    CountryPicture{QLatin1StringView("cn"), QLatin1StringView("cities/beijing")},
    CountryPicture{QLatin1StringView("co"), QLatin1StringView("cities/bogota")},
    CountryPicture{QLatin1StringView("cr"), QLatin1StringView("cities/san-jose")},
    CountryPicture{QLatin1StringView("cz"), QLatin1StringView("cities/prague")},
    CountryPicture{QLatin1StringView("de"), QLatin1StringView("cities/berlin")},
    CountryPicture{QLatin1StringView("dk"), QLatin1StringView("cities/copenhagen")},
    CountryPicture{QLatin1StringView("do"), QLatin1StringView("cities/santo-domingo")},
    CountryPicture{QLatin1StringView("eg"), QLatin1StringView("cities/cairo")},
    CountryPicture{QLatin1StringView("es"), QLatin1StringView("cities/barcelona")},
    CountryPicture{QLatin1StringView("fr"), QLatin1StringView("cities/paris")},
    CountryPicture{QLatin1StringView("gb"), QLatin1StringView("cities/london")},
    CountryPicture{QLatin1StringView("gh"), QLatin1StringView("cities/accra")},
    CountryPicture{QLatin1StringView("gt"), QLatin1StringView("cities/guatemala-city")},
    CountryPicture{QLatin1StringView("hk"), QLatin1StringView("cities/hong-kong")},
    CountryPicture{QLatin1StringView("hu"), QLatin1StringView("cities/budapest")},
    CountryPicture{QLatin1StringView("id"), QLatin1StringView("cities/jakarta")},
    CountryPicture{QLatin1StringView("ie"), QLatin1StringView("cities/dublin")},
    CountryPicture{QLatin1StringView("il"), QLatin1StringView("cities/tel-aviv")},
    CountryPicture{QLatin1StringView("in"), QLatin1StringView("cities/mumbai")},
    CountryPicture{QLatin1StringView("it"), QLatin1StringView("cities/rome")},
    CountryPicture{QLatin1StringView("jm"), QLatin1StringView("cities/kingston")},
    CountryPicture{QLatin1StringView("jp"), QLatin1StringView("cities/tokyo")},
    CountryPicture{QLatin1StringView("ke"), QLatin1StringView("cities/nairobi")},
    CountryPicture{QLatin1StringView("kr"), QLatin1StringView("cities/seoul")},
    CountryPicture{QLatin1StringView("kz"), QLatin1StringView("cities/almaty")},
    CountryPicture{QLatin1StringView("mx"), QLatin1StringView("cities/mexico-city")},
    CountryPicture{QLatin1StringView("my"), QLatin1StringView("cities/kuala-lumpur")},
    CountryPicture{QLatin1StringView("ng"), QLatin1StringView("cities/lagos")},
    CountryPicture{QLatin1StringView("nl"), QLatin1StringView("cities/amsterdam")},
    CountryPicture{QLatin1StringView("nz"), QLatin1StringView("cities/auckland")},
    CountryPicture{QLatin1StringView("pe"), QLatin1StringView("cities/lima")},
    CountryPicture{QLatin1StringView("ph"), QLatin1StringView("cities/manila")},
    CountryPicture{QLatin1StringView("pl"), QLatin1StringView("cities/warsaw")},
    CountryPicture{QLatin1StringView("pr"), QLatin1StringView("cities/san-juan")},
    CountryPicture{QLatin1StringView("sa"), QLatin1StringView("cities/riyadh")},
    CountryPicture{QLatin1StringView("sg"), QLatin1StringView("cities/singapore")},
    CountryPicture{QLatin1StringView("th"), QLatin1StringView("cities/bangkok")},
    CountryPicture{QLatin1StringView("tr"), QLatin1StringView("cities/istanbul")},
    CountryPicture{QLatin1StringView("tw"), QLatin1StringView("cities/taipei")},
    CountryPicture{QLatin1StringView("ua"), QLatin1StringView("cities/kyiv")},
    CountryPicture{QLatin1StringView("us"), QLatin1StringView("cities/new-york")},
    CountryPicture{QLatin1StringView("za"), QLatin1StringView("cities/cape-town")},
};

} // namespace

QString countryPicture(const QString& code)
{
    const auto country = std::ranges::find(kCountryPictures, code, &CountryPicture::code);
    return country != kCountryPictures.end() ? QString(country->picture) : QString();
}

QStringList countriesWithPicture()
{
    QStringList codes;
    for (const CountryPicture& country : kCountryPictures) {
        codes.append(country.code);
    }
    return codes;
}

} // namespace lmp::ui
