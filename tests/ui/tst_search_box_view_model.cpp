#include <QObject>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>
#include <utility>

#include "../core/CatalogFixtures.h"
#include "../core/FakePlaybackClock.h"
#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "core/catalog/OnlineSearch.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"
#include "core/library/RecentSearches.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/model/CatalogSourceKey.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/search/SearchBoxViewModel.h"
#include "ui/search/SearchSource.h"
#include "ui/search/SearchSuggester.h"
#include "ui/search/SearchViewModel.h"
#include "ui/shell/AppRoot.h"
#include "ui/tracks/TrackMenuController.h"

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

using lmp::core::SearchEntry;
using lmp::core::Track;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::OnlineResults;
using lmp::core::catalog::Progress;
using lmp::core::catalog::ResourceType;
using lmp::test::FakeHttpTransport;
using lmp::ui::Route;
using lmp::ui::SearchBoxViewModel;
using lmp::ui::SearchRowModel;

namespace {

// The bar over a page that counts its clicks, and something else to focus.
constexpr char BarQml[] = R"(
import QtQuick
import LastMusicPlayer

Window {
    property int clicksBehind: 0

    width: 900
    height: 700
    visible: true

    Item {
        anchors.fill: parent

        SearchBar {
            z: 1
            width: parent.width
            backdrop: page
        }

        Flickable {
            id: page

            anchors.fill: parent

            MouseArea {
                anchors.fill: parent
                onClicked: clicksBehind++
            }
        }
    }

    Item {
        objectName: "elsewhere"
        focus: false
    }

    Component.onCompleted: Motion.reduced = true
}
)";

class FakeOnlineSearch final : public lmp::core::catalog::OnlineSearch {
public:
    void start(const QString& query, OnResults onResults) override
    {
        asked.append(query);
        m_onResults = std::move(onResults);
    }
    void cancel() override { m_onResults = {}; }
    void retryAlbums() override {}

    [[nodiscard]] bool isAsked() const { return static_cast<bool>(m_onResults); }
    void answer(const OnlineResults& results) { m_onResults(results); }

    QStringList asked;

private:
    OnResults m_onResults;
};

CatalogItem artistNamed(const QString& name)
{
    CatalogItem item;
    item.type = ResourceType::Artist;
    item.title = name;
    item.catalogId = name;
    return item;
}

Track onlineSong(const QString& title, const QString& artist)
{
    Track song;
    song.title = title;
    song.artist = artist;
    song.sourceKind = QStringLiteral("remote");
    song.sourceUrl = QStringLiteral("https://songs.example.test/") + title;
    return song;
}

} // namespace

// What the box lists while it is empty and while somebody types, and what picking a row does.
class SearchBoxViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void anEmptyBoxListsTheRecentSearches();
    void typingSuggestsWithoutTouchingTheResults();
    void theLibraryHasItsBestMatchesFirst();
    void theArrowsAndEnterPickARow();
    void pickingARowPlaysOrOpensIt();
    void theLibrarysLeadWhatTheAddonsFind();
    void theAccountSuggestsSearchesAndMatches();
    void withoutSuggestionsTheAccountsSearchAnswers();
    void leavingShowsWhatTheResultsAreOf();
    void thePanelOpensWithTheBoxAndClosesBesideIt();
    void aClickElsewhereTakesTheCaretOut();
    void theKeyboardWorksThePanelFromTheBox();

private:
    void makeBox();
    void addSong(const QString& title, const QString& artist, const QString& album);
    [[nodiscard]] QStringList titles();
    [[nodiscard]] QString at(int row, SearchRowModel::Role role);
    void showBar();
    // The visible item made from this QML file.
    [[nodiscard]] QQuickItem* shown(const QByteArray& file, QQuickItem* root = nullptr) const;
    void clickBox();
    void type(const QByteArray& letters);

    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_queries;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::ui::LocalSearchSource> m_library;
    std::unique_ptr<lmp::ui::TrackMenuController> m_menu;
    std::unique_ptr<lmp::ui::Navigator> m_navigator;
    std::unique_ptr<lmp::core::RecentSearches> m_recent;
    std::unique_ptr<FakePlaybackClock> m_clock;
    std::unique_ptr<lmp::core::catalog::CatalogClient> m_client;
    std::unique_ptr<lmp::core::catalog::CatalogService> m_catalog;
    std::unique_ptr<lmp::ui::SearchViewModel> m_results;
    std::unique_ptr<lmp::ui::SearchSuggester> m_suggester;
    std::unique_ptr<SearchBoxViewModel> m_box;
    std::unique_ptr<lmp::ui::AppRoot> m_app;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    FakeOnlineSearch m_addons;
    bool m_usesAddons = false;
    bool m_usesAccount = false;
};

void SearchBoxViewModelTest::init()
{
    m_usesAddons = false;
    m_usesAccount = false;
    m_addons = {};
    m_player = std::make_unique<PlayerFixture>();
    QVERIFY(m_player->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_controller = m_player->makeController();
    lmp::core::db::Database& database = m_player->library.database();
    m_queries = std::make_unique<lmp::core::db::LibraryQueries>(database);
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_controller, m_player->tracks, *m_collections, *m_groups, m_modes->modes, *m_gate});
    m_library = std::make_unique<lmp::ui::LocalSearchSource>(*m_queries, *m_groups,
                                                             lmp::ui::LocalSearchSource::Playlists::All);
    m_menu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_navigator = std::make_unique<lmp::ui::Navigator>();
    m_recent = std::make_unique<lmp::core::RecentSearches>(m_player->settings, [] { return QStringLiteral("here"); });
    m_clock = std::make_unique<FakePlaybackClock>();
    m_client = std::make_unique<lmp::core::catalog::CatalogClient>(m_modes->session.client);
    m_catalog = std::make_unique<lmp::core::catalog::CatalogService>(lmp::core::catalog::CatalogService::Dependencies{
        *m_client, m_modes->session.service, m_modes->accounts, m_modes->session.settings, *m_clock,
        lmp::test::testTags()});
    m_results = std::make_unique<lmp::ui::SearchViewModel>(lmp::ui::SearchViewModel::Parts{
        *m_library, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator});
    m_suggester = std::make_unique<lmp::ui::SearchSuggester>(
        lmp::ui::SearchSuggester::Parts{.library = *m_library,
                                        .catalog = m_catalog.get(),
                                        .usesAccount = [this] { return m_usesAccount; },
                                        .addonSearch = &m_addons,
                                        .usesAddons = [this] { return m_usesAddons; }});
    makeBox();

    addSong(QStringLiteral("Night Drive"), QStringLiteral("Night Owls"), QStringLiteral("Late Hours"));
    addSong(QStringLiteral("City Glow"), QStringLiteral("Night Owls"), QStringLiteral("City Lights"));
    addSong(QStringLiteral("Night"), QStringLiteral("Canyon"), QStringLiteral("Valleys"));
}

void SearchBoxViewModelTest::cleanup()
{
    m_window.reset();
    m_engine.reset();
    m_app.reset();
    m_box.reset();
    m_suggester.reset();
    m_results.reset();
    m_catalog.reset();
    m_client.reset();
    m_clock.reset();
    m_recent.reset();
    m_navigator.reset();
    m_menu.reset();
    m_library.reset();
    m_actions.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_queries.reset();
    m_controller.reset();
    m_modes.reset();
    m_player.reset();
}

void SearchBoxViewModelTest::makeBox()
{
    m_box = std::make_unique<SearchBoxViewModel>(SearchBoxViewModel::Parts{
        *m_suggester, *m_recent, *m_results, *m_actions, *m_menu, *m_navigator});
}

void SearchBoxViewModelTest::addSong(const QString& title, const QString& artist, const QString& album)
{
    Track track = m_player->song(title);
    track.artist = artist;
    track.album = album;
    QVERIFY(m_player->tracks.upsertLocalTrack(track, lmp::core::catalogSourceKey(track)).isOk());
}

QStringList SearchBoxViewModelTest::titles()
{
    QStringList titles;
    for (int row = 0; row < m_box->rows()->count(); ++row) {
        titles.append(at(row, SearchRowModel::TitleRole));
    }
    return titles;
}

QString SearchBoxViewModelTest::at(int row, SearchRowModel::Role role)
{
    return m_box->rows()->data(m_box->rows()->index(row), role).toString();
}

void SearchBoxViewModelTest::anEmptyBoxListsTheRecentSearches()
{
    QCOMPARE(m_box->state(), QString());
    m_recent->add(SearchEntry::ofItem(artistNamed(QStringLiteral("Canyon"))));
    m_recent->add(SearchEntry::ofWords(QStringLiteral("rain")));
    QCOMPARE(m_box->state(), QStringLiteral("recent"));
    QCOMPARE(titles(), (QStringList{QStringLiteral("rain"), QStringLiteral("Canyon")}));
    QCOMPARE(at(0, SearchRowModel::KindRole), QStringLiteral("words"));
    QCOMPARE(at(1, SearchRowModel::DetailRole), QStringLiteral("Artist"));

    m_box->remove(0);
    QCOMPARE(titles(), QStringList{QStringLiteral("Canyon")});
    m_box->clearRecent();
    QCOMPARE(m_box->state(), QString());
}

void SearchBoxViewModelTest::typingSuggestsWithoutTouchingTheResults()
{
    m_results->search(QStringLiteral("city"));
    QCOMPARE(m_box->text(), QStringLiteral("city"));

    m_box->setText(QStringLiteral("nig"));
    QCOMPARE(m_box->state(), QStringLiteral("looking"));
    QTRY_COMPARE(m_box->state(), QStringLiteral("found"));
    QCOMPARE(m_results->query(), QStringLiteral("city"));

    m_box->setText(QStringLiteral("zzz"));
    QTRY_COMPARE(m_box->state(), QStringLiteral("nothing"));

    // Emptying the box leads back to the landing.
    m_box->setText({});
    QCOMPARE(m_results->state(), QStringLiteral("landing"));
}

void SearchBoxViewModelTest::theLibraryHasItsBestMatchesFirst()
{
    Track listed = m_player->song(QStringLiteral("Night"));
    listed.artist = QStringLiteral("Canyon");
    QVERIFY(m_actions->addToNewPlaylist(listed, QStringLiteral("Late night")));
    m_box->setText(QStringLiteral("night"));
    QTRY_COMPARE(m_box->state(), QStringLiteral("found"));
    // Then what only its artist answers to.
    QCOMPARE(titles().mid(0, 5),
             (QStringList{QStringLiteral("Night"), QStringLiteral("Night Owls"), QStringLiteral("Night Drive"),
                          QStringLiteral("Late night"), QStringLiteral("City Glow")}));
    QCOMPARE(at(0, SearchRowModel::DetailRole), QStringLiteral("Song · Canyon"));
    QVERIFY(m_box->inLibrary());
    QVERIFY(!m_box->canLookOnline());
}

void SearchBoxViewModelTest::theArrowsAndEnterPickARow()
{
    m_box->setText(QStringLiteral("night"));
    QTRY_COMPARE(m_box->state(), QStringLiteral("found"));
    QCOMPARE(m_box->current(), -1);
    m_box->moveCurrent(-1);
    QCOMPARE(m_box->current(), m_box->rows()->count() - 1);
    m_box->moveCurrent(1);
    QCOMPARE(m_box->current(), -1);

    // Enter without a row searches for the words.
    const QSignalSpy picked(m_box.get(), &SearchBoxViewModel::picked);
    m_box->submit();
    QCOMPARE(m_results->query(), QStringLiteral("night"));
    QCOMPARE(picked.count(), 1);

    // With one it opens that.
    m_box->enter();
    QTRY_COMPARE(m_box->state(), QStringLiteral("found"));
    m_box->moveCurrent(1);
    m_box->moveCurrent(1);
    m_box->submit();
    QCOMPARE(m_navigator->current().param(QStringLiteral("title")), QStringLiteral("Night Owls"));
    QCOMPARE(picked.count(), 2);
}

void SearchBoxViewModelTest::pickingARowPlaysOrOpensIt()
{
    m_box->setText(QStringLiteral("night"));
    QTRY_COMPARE(m_box->state(), QStringLiteral("found"));
    QVERIFY(m_box->prepareSongMenu(0));
    QVERIFY(!m_box->prepareSongMenu(1));
    QCOMPARE(m_box->libraryPage(1).value(QStringLiteral("kind")).toString(), QStringLiteral("artist"));
    QCOMPARE(m_box->onlineCard(1), nullptr);
    m_box->open(0);
    settle();
    QCOMPARE(lastOpenedTitle(m_player->audio), QStringLiteral("Night"));
    QCOMPARE(m_recent->entries().constFirst().song.title, QStringLiteral("Night"));
}

void SearchBoxViewModelTest::theLibrarysLeadWhatTheAddonsFind()
{
    m_usesAddons = true;
    m_box->setText(QStringLiteral("night"));
    QTRY_VERIFY(m_addons.isAsked());
    OnlineResults results;
    m_addons.answer(results);
    // Its own library meanwhile.
    QCOMPARE(titles().constFirst(), QStringLiteral("Night"));

    results.found.artists = {artistNamed(QStringLiteral("Night Owls")), artistNamed(QStringLiteral("Night Birds"))};
    results.found.songs = {onlineSong(QStringLiteral("Night"), QStringLiteral("Canyon")),
                           onlineSong(QStringLiteral("Night Train"), QStringLiteral("Mira Sol"))};
    results.songs = results.artists = results.albums = Progress::Done;
    m_addons.answer(results);
    // What both have is listed once.
    QCOMPARE(titles(), (QStringList{QStringLiteral("Night"), QStringLiteral("Night Owls"), QStringLiteral("Night Drive"),
                                    QStringLiteral("Night Birds"), QStringLiteral("Night Train")}));
    QVERIFY(m_box->onlineCard(3) != nullptr);

    // Only the library: nobody else is asked.
    const qsizetype asked = m_addons.asked.size();
    m_box->setInLibrary(true);
    QVERIFY(titles().contains(QStringLiteral("City Glow")));
    QCOMPARE(m_addons.asked.size(), asked);
    QVERIFY(!m_addons.isAsked());
}

void SearchBoxViewModelTest::theAccountSuggestsSearchesAndMatches()
{
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    m_usesAccount = true;
    m_modes->session.transport.script(
        QStringLiteral("/v1/music/catalog/suggestions"),
        FakeHttpTransport::ok(lmp::test::json(
            "{'suggestions':[{'kind':'terms','searchTerm':'night & day','displayTerm':'Night & Day'},"
            "{'kind':'topResults','content':{'resourceType':'album','provider':'tag-a','catalogId':'8','title':'Rails',"
            "'artistName':'Mira Sol'}}]}")));
    m_box->setText(QStringLiteral("nigh"));
    QTRY_COMPARE(m_box->state(), QStringLiteral("found"));
    QCOMPARE(titles(), (QStringList{QStringLiteral("Night & Day"), QStringLiteral("Rails")}));
    QCOMPARE(at(0, SearchRowModel::StyledTitleRole), QStringLiteral("<b>Nigh</b>t &amp; Day"));
    QCOMPARE(at(1, SearchRowModel::DetailRole), QStringLiteral("Album · Mira Sol"));

    // A suggested search is searched for.
    m_box->open(0);
    QCOMPARE(m_results->query(), QStringLiteral("night & day"));
    QCOMPARE(m_box->text(), QStringLiteral("night & day"));
}

void SearchBoxViewModelTest::withoutSuggestionsTheAccountsSearchAnswers()
{
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    m_usesAccount = true;
    FakeHttpTransport& network = m_modes->session.transport;
    network.script(QStringLiteral("/v1/music/catalog/suggestions"),
                   FakeHttpTransport::failed(lmp::core::FailureKind::Network));
    network.script(QStringLiteral("/v1/music/search/all"),
                   FakeHttpTransport::ok(lmp::test::json(
                       "{'songs':[],'artists':[{'resourceType':'artist','provider':'tag-a','catalogId':'7',"
                       "'name':'Mira Sol'}]}")));
    m_box->setText(QStringLiteral("mira"));
    QTRY_COMPARE(m_box->state(), QStringLiteral("found"));
    QCOMPARE(titles(), QStringList{QStringLiteral("Mira Sol")});
}

void SearchBoxViewModelTest::leavingShowsWhatTheResultsAreOf()
{
    m_usesAddons = true;
    m_results->search(QStringLiteral("city"));
    m_box->setText(QStringLiteral("night"));
    QTRY_VERIFY(m_addons.isAsked());
    m_box->leave();
    QCOMPARE(m_box->text(), QStringLiteral("city"));
    QVERIFY(!m_addons.isAsked());

    // Left before anybody was asked.
    const qsizetype asked = m_addons.asked.size();
    m_box->setText(QStringLiteral("nig"));
    m_box->leave();
    QTest::qWait(2 * SearchBoxViewModel::TypingDelayMs);
    QCOMPARE(m_addons.asked.size(), asked);
}

void SearchBoxViewModelTest::showBar()
{
    m_navigator->openView(static_cast<int>(Route::Kind::Browse));
    m_app = std::make_unique<lmp::ui::AppRoot>(lmp::ui::AppRoot::Parts{.navigator = m_navigator.get(),
                                                                       .trackMenu = m_menu.get(),
                                                                       .search = m_results.get(),
                                                                       .searchBox = m_box.get()});
    lmp::ui::AppRoot::registerInstance(m_app.get());
    m_engine = std::make_unique<QQmlEngine>();
    QQmlComponent component(m_engine.get());
    component.setData(BarQml, QUrl());
    m_window.reset(qobject_cast<QQuickWindow*>(component.create()));
    QVERIFY2(m_window, qPrintable(component.errorString()));
    QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
}

QQuickItem* SearchBoxViewModelTest::shown(const QByteArray& file, QQuickItem* root) const
{
    QQuickItem* const from = root != nullptr ? root : m_window->contentItem();
    if (!from->isVisible()) {
        return nullptr;
    }
    if (QByteArray(from->metaObject()->className()).startsWith(file + "_QMLTYPE")) {
        return from;
    }
    for (QQuickItem* child : from->childItems()) {
        if (QQuickItem* found = shown(file, child)) {
            return found;
        }
    }
    return nullptr;
}

void SearchBoxViewModelTest::clickBox()
{
    const QQuickItem* box = shown("SearchField");
    QVERIFY(box != nullptr);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier,
                      box->mapToScene(QPointF(box->width() / 2, box->height() / 2)).toPoint());
}

void SearchBoxViewModelTest::type(const QByteArray& letters)
{
    for (const char letter : letters) {
        QTest::keyClick(m_window.get(), letter);
    }
}

void SearchBoxViewModelTest::thePanelOpensWithTheBoxAndClosesBesideIt()
{
    showBar();
    // Nothing to show yet.
    clickBox();
    QVERIFY(shown("SearchPanel") == nullptr);

    m_recent->add(SearchEntry::ofWords(QStringLiteral("rain")));
    QTRY_VERIFY(shown("SearchPanel") != nullptr);

    // The click beside it closes it, and reaches nothing.
    const QPoint beside(20, 600);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, beside);
    QTRY_VERIFY(shown("SearchPanel") == nullptr);
    QCOMPARE(m_window->property("clicksBehind").toInt(), 0);
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, beside);
    QCOMPARE(m_window->property("clicksBehind").toInt(), 1);

    // So does going elsewhere by keyboard.
    clickBox();
    QTRY_VERIFY(shown("SearchPanel") != nullptr);
    m_window->findChild<QQuickItem*>(QStringLiteral("elsewhere"))->forceActiveFocus();
    QTRY_VERIFY(shown("SearchPanel") == nullptr);

    // A row searches for its words.
    clickBox();
    QTRY_VERIFY(shown("SearchPanelRow") != nullptr);
    const QQuickItem* row = shown("SearchPanelRow");
    QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier,
                      row->mapToScene(QPointF(row->width() / 2, row->height() / 2)).toPoint());
    QTRY_VERIFY(shown("SearchPanel") == nullptr);
    QCOMPARE(m_results->query(), QStringLiteral("rain"));
}

void SearchBoxViewModelTest::aClickElsewhereTakesTheCaretOut()
{
    showBar();
    const auto hasCaret = [this] {
        const QQuickItem* focused = m_window->activeFocusItem();
        return focused != nullptr && focused->inherits("QQuickTextInput");
    };
    const auto clickPage = [this] {
        QTest::mouseClick(m_window.get(), Qt::LeftButton, Qt::NoModifier, QPoint(20, 600));
    };

    // With no panel open, the click also does its own work.
    clickBox();
    QVERIFY(hasCaret());
    clickPage();
    QTRY_VERIFY(!hasCaret());
    QCOMPARE(m_window->property("clicksBehind").toInt(), 1);

    m_recent->add(SearchEntry::ofWords(QStringLiteral("rain")));
    clickBox();
    QTRY_VERIFY(shown("SearchPanel") != nullptr);
    clickBox();
    QCoreApplication::processEvents();
    QVERIFY(hasCaret());
    clickPage();
    QTRY_VERIFY(!hasCaret());

    // A search that has started needs no caret either.
    clickBox();
    type("night");
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(!hasCaret());
    QCOMPARE(m_results->query(), QStringLiteral("night"));

    // Asked for again, it is back.
    m_box->requestFocus();
    QTRY_VERIFY(hasCaret());
}

void SearchBoxViewModelTest::theKeyboardWorksThePanelFromTheBox()
{
    showBar();
    m_box->requestFocus();
    type("night");
    QCOMPARE(m_box->text(), QStringLiteral("night"));
    QTRY_VERIFY(shown("SearchPanel") != nullptr);
    QCOMPARE(m_results->state(), QStringLiteral("landing"));

    QTest::keyClick(m_window.get(), Qt::Key_Escape);
    QTRY_VERIFY(shown("SearchPanel") == nullptr);
    QCOMPARE(m_box->text(), QString());

    type("night");
    QTRY_VERIFY(shown("SearchPanel") != nullptr);
    QTest::keyClick(m_window.get(), Qt::Key_Down);
    QCOMPARE(m_box->current(), 0);
    QTest::keyClick(m_window.get(), Qt::Key_Up);
    QCOMPARE(m_box->current(), -1);
    QTest::keyClick(m_window.get(), Qt::Key_Return);
    QTRY_VERIFY(shown("SearchPanel") == nullptr);
    QCOMPARE(m_results->state(), QStringLiteral("results"));
    QTRY_VERIFY(shown("ResultTabs") != nullptr);
}

QTEST_MAIN(SearchBoxViewModelTest)
#include "tst_search_box_view_model.moc"
