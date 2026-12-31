#include <QTest>

#include "CatalogFixtures.h"
#include "core/catalog/SearchSuggestions.h"

namespace catalog = lmp::core::catalog;
using catalog::CatalogItem;
using catalog::ResourceType;
using lmp::test::json;
using lmp::test::testTags;

namespace {

CatalogItem page(ResourceType type, const QString& id)
{
    CatalogItem item;
    item.type = type;
    item.catalogId = id;
    item.title = QStringLiteral("Page ") + id;
    return item;
}

QStringList idsOf(const QList<CatalogItem>& items)
{
    QStringList ids;
    for (const CatalogItem& item : items) {
        ids.append(item.catalogId);
    }
    return ids;
}

} // namespace

class SearchSuggestionsTest : public QObject {
    Q_OBJECT

private slots:
    void searchesAndMatchesAreRead();
    void whatCannotBeShownIsLeftOut();
    void anAnswerWithoutTheListFails();
    void bestMatchesStartWithTheTopResult();
};

void SearchSuggestionsTest::searchesAndMatchesAreRead()
{
    const auto parsed = catalog::parseSearchSuggestions(
        json("{'suggestions':["
             "{'kind':'terms','searchTerm':'night drive','displayTerm':'Night Drive','content':null},"
             "{'kind':'terms','searchTerm':'night train'},"
             "{'kind':'topResults','content':{'resourceType':'artist','provider':'tag-a','catalogId':'7','name':'Mira Sol'}},"
             "{'kind':'topResults','content':{'resourceType':'album','provider':'tag-a','catalogId':'8','title':'Rails',"
             "'artistName':'Mira Sol'}}]}"),
        testTags());
    QVERIFY(parsed);
    QCOMPARE(parsed.value().searches,
             (QList<catalog::SuggestedSearch>{{QStringLiteral("night drive"), QStringLiteral("Night Drive")},
                                              {QStringLiteral("night train"), QStringLiteral("night train")}}));
    QCOMPARE(idsOf(parsed.value().matches), (QStringList{QStringLiteral("7"), QStringLiteral("8")}));
    QCOMPARE(parsed.value().matches.constFirst().type, ResourceType::Artist);
}

void SearchSuggestionsTest::whatCannotBeShownIsLeftOut()
{
    const auto parsed = catalog::parseSearchSuggestions(
        json("{'suggestions':[7,{'kind':'later','content':{}},{'kind':'terms','displayTerm':'No words'},"
             "{'kind':'terms','searchTerm':'rain'},{'kind':'terms','searchTerm':'RAIN'},"
             "{'kind':'topResults','content':null},"
             "{'kind':'topResults','content':{'resourceType':'album','provider':'tag-a','title':'No id'}},"
             "{'kind':'topResults','content':{'resourceType':'album','provider':'tag-a','catalogId':'9'}},"
             "{'kind':'topResults','content':{'resourceType':'album','provider':'tag-a','catalogId':'8','title':'Rails'}},"
             "{'kind':'topResults','content':{'resourceType':'album','provider':'tag-a','catalogId':'8','title':'Rails'}}]}"),
        testTags());
    QVERIFY(parsed);
    QCOMPARE(parsed.value().searches.size(), 1);
    QCOMPARE(idsOf(parsed.value().matches), QStringList{QStringLiteral("8")});
}

void SearchSuggestionsTest::anAnswerWithoutTheListFails()
{
    QVERIFY(!catalog::parseSearchSuggestions(json("{'album':{}}"), testTags()));
    QVERIFY(!catalog::parseSearchSuggestions("not json", testTags()));
}

void SearchSuggestionsTest::bestMatchesStartWithTheTopResult()
{
    catalog::SearchAll found;
    for (const char* id : {"a1", "a2", "a3"}) {
        found.artists.append(page(ResourceType::Artist, QString::fromLatin1(id)));
    }
    for (const char* id : {"b1", "b2", "b3"}) {
        found.albums.append(page(ResourceType::Album, QString::fromLatin1(id)));
    }
    found.playlists.append(page(ResourceType::Playlist, QStringLiteral("p1")));
    found.topKind = QStringLiteral("album");
    found.topItem = found.albums.at(1);
    QCOMPARE(idsOf(catalog::bestMatches(found)),
             (QStringList{QStringLiteral("b2"), QStringLiteral("a1"), QStringLiteral("a2"), QStringLiteral("b1"),
                          QStringLiteral("p1")}));
    QVERIFY(catalog::bestMatches({}).isEmpty());
}

QTEST_GUILESS_MAIN(SearchSuggestionsTest)
#include "tst_search_suggestions.moc"
