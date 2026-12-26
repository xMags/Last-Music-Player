#include "core/addon/HomeLists.h"

#include "core/addon/AddonItems.h"

#include <QCoreApplication>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace lmp::core::addon {

namespace {

using catalog::ResourceType;
using melometa::DailyLists;

// The countries Melometa knows lead: their cards show who is popular there.
void addCountries(QList<DailyLists::Country>& countries, const QStringList& codes)
{
    for (const QString& code : codes) {
        const bool isKnown = std::ranges::any_of(
            countries, [&code](const DailyLists::Country& country) { return country.code == code; });
        if (!isKnown) {
            countries.append({.code = code, .artists = {}});
        }
    }
}

} // namespace

HomeLists::HomeLists(Dependencies dependencies, std::chrono::milliseconds answerWait, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
    , m_answerWait(answerWait)
{
    connect(&m_deps.addons, &AddonHomeRows::changed, this, &HomeLists::releaseWaiting);
}

QFuture<HomeLists::Lists> HomeLists::load()
{
    return load(m_deps.country(), Missing::IsTheWorlds);
}

QFuture<HomeLists::Lists> HomeLists::load(const QString& country)
{
    return load(country, Missing::IsEmpty);
}

QFuture<HomeLists::Lists> HomeLists::load(const QString& country, Missing missing)
{
    m_deps.addons.load(country);
    return addonsAnswer(country)
        .then(this,
              [this, country]() {
                  return m_deps.melometaOn() ? m_deps.melometa.load(country)
                                             : QtFuture::makeReadyValueFuture(Lists(DailyLists::named()));
              })
        .unwrap()
        .then(this, [this, country, missing](const Lists& lists) { return Lists(blend(lists, country, missing)); });
}

QFuture<void> HomeLists::addonsAnswer(const QString& country)
{
    if (!m_deps.addons.isWaiting(country)) {
        return QtFuture::makeReadyVoidFuture();
    }
    const auto answered = std::make_shared<QPromise<void>>();
    answered->start();
    m_waiting.append({country, answered});
    QTimer::singleShot(m_answerWait, this, [this, answered]() {
        const qsizetype removed = m_waiting.removeIf([&](const Waiting& each) { return each.answered == answered; });
        if (removed > 0) {
            answered->finish();
        }
    });
    return answered->future();
}

void HomeLists::releaseWaiting()
{
    QList<Waiting> released;
    m_waiting.removeIf([this, &released](const Waiting& each) {
        if (m_deps.addons.isWaiting(each.country)) {
            return false;
        }
        released.append(each);
        return true;
    });
    for (const Waiting& each : std::as_const(released)) {
        each.answered->finish();
    }
}

DailyLists HomeLists::blend(const Lists& fromMelometa, const QString& country, Missing missing) const
{
    DailyLists lists = fromMelometa.valueOr(DailyLists::named());
    if (missing == Missing::IsEmpty && lists.country != country) {
        const QList<DailyLists::Country> countries = lists.countries;
        lists = DailyLists::named();
        lists.countries = countries;
    }

    const auto fill = [this, &country, &lists](catalog::Shelf& shelf, QLatin1StringView category) {
        const std::optional<AddonRow> row = m_deps.addons.category(category, shelf.type, country);
        if (!row) {
            return;
        }
        shelf.items = shelf.type == ResourceType::Song ? songCards(row->songs) : row->cards;
        if (!row->country.isEmpty()) {
            lists.country = country;
        }
        if (category == categories::TopSongs) {
            shelf.title = row->country.isEmpty() ? DailyLists::named().topSongs.title
                                                 : QCoreApplication::translate("Melometa", "Top songs");
        }
    };
    fill(lists.topSongs, categories::TopSongs);
    fill(lists.newReleases, categories::NewReleases);
    fill(lists.popularArtists, categories::PopularArtists);
    fill(lists.popularAlbums, categories::PopularAlbums);

    if (const std::optional<AddonRow> row =
            m_deps.addons.category(categories::Countries, ResourceType::Unknown, country)) {
        addCountries(lists.countries, row->countries);
    }
    lists.moods = m_deps.addons.tiles(&AddonMoods::moods);
    if (const QList<catalog::Shelf> genres = m_deps.addons.tiles(&AddonMoods::genres); !genres.isEmpty()) {
        lists.genres = genres;
    }
    if (const QList<catalog::Shelf> decades = m_deps.addons.tiles(&AddonMoods::decades); !decades.isEmpty()) {
        lists.decades = decades;
    }
    return lists;
}

} // namespace lmp::core::addon
