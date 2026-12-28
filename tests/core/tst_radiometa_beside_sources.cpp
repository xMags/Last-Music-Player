#include <QList>
#include <QPair>
#include <QTest>

#include "ModeServiceFixture.h"
#include "core/radiometa/BroadcastsWithRadiometa.h"
#include "core/radiometa/StationOwner.h"

using lmp::core::Failure;
using lmp::core::FailureKind;
using lmp::core::Track;
using lmp::core::addon::AddonAbility;
using lmp::core::catalog::BroadcastSource;
using lmp::core::mode::SourceMode;
using lmp::core::radiometa::BroadcastsWithRadiometa;
using lmp::core::radiometa::isForRadiometa;
using lmp::test::ModeServiceFixture;

namespace {

const QString kUuid = QStringLiteral("960cf833-0601-11e8-ae97-52543be04c81");
const QString kRadiometas = QStringLiteral("https://radiometa.addon.invalid/stations/") + kUuid;
const QString kAddons = QStringLiteral("https://music.addon.invalid/stations/st-") + kUuid;

[[nodiscard]] Track station(const QString& title, const QString& sourceUrl)
{
    Track track;
    track.title = title;
    track.sourceKind = QStringLiteral("remote");
    track.sourceUrl = sourceUrl;
    return track;
}

// The addons, or an account's server.
class FakeSource final : public BroadcastSource {
public:
    QFuture<PopularPodcasts> popularPodcasts(const QString&, const QString&) override
    {
        return QtFuture::makeReadyValueFuture(PopularPodcasts(lmp::core::catalog::PodcastChart{}));
    }
    QFuture<Podcasts> podcastsNamed(const QString&) override
    {
        return QtFuture::makeReadyValueFuture(Podcasts(QList<lmp::core::catalog::CatalogItem>()));
    }
    QFuture<Stations> popularStations(const QString&) override { return answered(); }
    QFuture<Stations> stationsNamed(const QString&) override { return answered(); }

    Stations answer{QList<Track>()};
    int asked = 0;

private:
    [[nodiscard]] QFuture<Stations> answered()
    {
        ++asked;
        return QtFuture::makeReadyValueFuture(answer);
    }
};

} // namespace

// Radiometa beside the addons and beside an account's server: whose stations
// are shown, and who plays them.
class RadiometaBesideSourcesTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void addonsWithStationsComeFirst();
    void aServerWithoutStationsLeavesThemToRadiometa();
    void aServersOwnStationsComeFirst();
    void theBuiltInServiceHasStationsOfItsOwn();
    void anAddonsOldStationsPlayThroughRadiometa();

private:
    [[nodiscard]] BroadcastSource::Stations found(const QString& name = {});
    // Signed in to a server that lists `features`; none is the built-in service.
    void signIn(const std::optional<QStringList>& features);
    [[nodiscard]] bool isRadiometas(const QString& sourceUrl) const
    {
        return isForRadiometa(station(QStringLiteral("Example FM"), sourceUrl), m_fixture->modes);
    }

    std::unique_ptr<ModeServiceFixture> m_fixture;
    std::unique_ptr<BroadcastsWithRadiometa> m_broadcasts;
    FakeSource m_source;
    // What Radiometa was asked: a name and a country.
    QList<QPair<QString, QString>> m_asked;
};

void RadiometaBesideSourcesTest::init()
{
    m_broadcasts.reset();
    m_fixture = std::make_unique<ModeServiceFixture>();
    m_fixture->modes.start();
    QVERIFY(m_fixture->modes.setMode(SourceMode::Addons));
    m_source = {};
    m_asked.clear();
    m_broadcasts = std::make_unique<BroadcastsWithRadiometa>(BroadcastsWithRadiometa::Dependencies{
        .sourceInUse = [this]() -> BroadcastSource& { return m_source; },
        .radiometa =
            [this](const QString& name, const QString& country) {
                m_asked.append({name, country});
                return QtFuture::makeReadyValueFuture(
                    BroadcastSource::Stations(QList<Track>{station(QStringLiteral("Radiometa FM"), kRadiometas)}));
            },
        .mode = m_fixture->modes});
}

BroadcastSource::Stations RadiometaBesideSourcesTest::found(const QString& name)
{
    const auto answer = ModeServiceFixture::outcomeOf(name.isEmpty()
                                                          ? m_broadcasts->popularStations(QStringLiteral("in"))
                                                          : m_broadcasts->stationsNamed(name));
    return answer.value_or(Failure::of(FailureKind::Timeout, QStringLiteral("no answer")));
}

void RadiometaBesideSourcesTest::signIn(const std::optional<QStringList>& features)
{
    QVERIFY(m_fixture->validate(QStringLiteral("owner-a")));
    m_fixture->modes.setAccountServerFeatures(features);
    QVERIFY(m_fixture->modes.setMode(SourceMode::Account));
}

void RadiometaBesideSourcesTest::addonsWithStationsComeFirst()
{
    // No addon has any, so none is asked.
    QCOMPARE(found().value().constFirst().title, QStringLiteral("Radiometa FM"));
    QCOMPARE(m_source.asked, 0);
    QCOMPARE(m_asked, (QList<QPair<QString, QString>>{{QString(), QStringLiteral("in")}}));

    m_fixture->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | AddonAbility::Stations);
    m_source.answer = QList<Track>{station(QStringLiteral("Addon FM"), kAddons)};
    QCOMPARE(found().value().constFirst().title, QStringLiteral("Addon FM"));
    QCOMPARE(m_asked.size(), 1);

    // Finding nothing and not answering are the same here.
    m_source.answer = QList<Track>();
    const BroadcastSource::Stations named = found(QStringLiteral("jazz"));
    QCOMPARE(named.value().constFirst().title, QStringLiteral("Radiometa FM"));
    QCOMPARE(named.value().constFirst().remoteId, QString());
    QCOMPARE(m_asked.last(), qMakePair(QStringLiteral("jazz"), QString()));
    m_source.answer = Failure::of(FailureKind::Network, QStringLiteral("gone"));
    QVERIFY(found());

    m_fixture->modes.setRadiometaEnabled(false);
    QVERIFY(!found());
    m_fixture->modes.setAddonAbilities({});
    QVERIFY(found().value().isEmpty());
}

void RadiometaBesideSourcesTest::aServerWithoutStationsLeavesThemToRadiometa()
{
    signIn(QStringList{QStringLiteral("catalog")});
    QVERIFY(m_fixture->modes.radiometaInUse());
    const BroadcastSource::Stations stations = found();
    QCOMPARE(m_source.asked, 0);
    // The account keeps likes and history by an id.
    QCOMPARE(stations.value().constFirst().remoteId, QStringLiteral("radiometa-") + kUuid);
    QVERIFY(isRadiometas(kRadiometas));

    // Switched off, the station still waits for Radiometa.
    m_fixture->modes.setRadiometaEnabled(false);
    QVERIFY(!m_fixture->modes.radiometaInUse());
    QVERIFY(found().value().isEmpty());
    QVERIFY(isRadiometas(kRadiometas));
}

void RadiometaBesideSourcesTest::aServersOwnStationsComeFirst()
{
    signIn(QStringList{QStringLiteral("stations")});
    m_source.answer = QList<Track>{station(QStringLiteral("Server FM"), kAddons)};
    QCOMPARE(found().value().constFirst().title, QStringLiteral("Server FM"));
    QVERIFY(m_asked.isEmpty());
    QVERIFY(!isRadiometas(kAddons));
    // Liked before the server had any.
    QVERIFY(isRadiometas(kRadiometas));
}

void RadiometaBesideSourcesTest::theBuiltInServiceHasStationsOfItsOwn()
{
    signIn(std::nullopt);
    QVERIFY(!m_fixture->modes.radiometaOffered());
    QVERIFY(!m_fixture->modes.radiometaInUse());
    m_source.answer = QList<Track>{station(QStringLiteral("Service FM"), kRadiometas)};
    QCOMPARE(found().value().constFirst().title, QStringLiteral("Service FM"));
    m_source.answer = QList<Track>();
    QVERIFY(found().value().isEmpty());
    QVERIFY(m_asked.isEmpty());
    QVERIFY(!isRadiometas(kRadiometas));
}

void RadiometaBesideSourcesTest::anAddonsOldStationsPlayThroughRadiometa()
{
    m_fixture->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | AddonAbility::Search);
    QVERIFY(isRadiometas(kAddons));
    m_fixture->modes.setAddonAbilities(lmp::core::addon::PlaysAnySong | AddonAbility::Search | AddonAbility::Stations);
    QVERIFY(!isRadiometas(kAddons));
    QVERIFY(!isRadiometas(QStringLiteral("https://music.addon.invalid/stations/st-1")));

    signIn(QStringList{QStringLiteral("catalog")});
    QVERIFY(isRadiometas(kAddons));
    QVERIFY(m_fixture->modes.setMode(SourceMode::LocalOnly));
    QVERIFY(!isRadiometas(kAddons));
    QVERIFY(!isRadiometas(kRadiometas));
}

QTEST_GUILESS_MAIN(RadiometaBesideSourcesTest)
#include "tst_radiometa_beside_sources.moc"
