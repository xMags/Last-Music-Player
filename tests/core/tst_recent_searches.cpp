#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "core/library/RecentSearches.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

using lmp::core::LibraryPage;
using lmp::core::RecentSearches;
using lmp::core::SearchEntry;
using lmp::core::SettingsStore;
using lmp::core::Track;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::ResourceType;
namespace keys = lmp::core::settings::keys;

namespace {

SearchEntry words(const QString& text)
{
    return SearchEntry::ofWords(text);
}

Track localSong()
{
    Track song;
    song.title = QStringLiteral("Night Drive");
    song.artist = QStringLiteral("Mira Sol");
    song.filePath = QStringLiteral("C:/music/night.flac");
    return song;
}

Track remoteSong()
{
    Track song;
    song.title = QStringLiteral("Night Train");
    song.sourceKind = QStringLiteral("remote");
    song.remoteId = QStringLiteral("tag-b:r1");
    song.sourceUrl = QStringLiteral("https://music.example.test/r1");
    return song;
}

CatalogItem artist()
{
    CatalogItem item;
    item.type = ResourceType::Artist;
    item.catalogId = QStringLiteral("77");
    item.title = QStringLiteral("Mira Sol");
    item.artworkUrl = QStringLiteral("https://cdn.example.test/77.jpg");
    item.artistTarget = lmp::core::catalog::ArtistPageTarget{
        .identity = {.catalogId = QStringLiteral("77"), .sourceUrl = {}, .name = QStringLiteral("Mira Sol"), .provider = {}},
        .catalogArtistId = QStringLiteral("77")};
    return item;
}

} // namespace

class RecentSearchesTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void theNewestIsFirstAndOnlyOnce();
    void onlySoManyAreKept();
    void everyKindComesBackAfterARestart();
    void anotherSourcesPagesWait();
    void anEarlierVersionsWordsAreRead();
    void unreadableEntriesAreLeftOut();

private:
    [[nodiscard]] QStringList shownWords() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<SettingsStore> m_settings;
    QString m_source;
    std::unique_ptr<RecentSearches> m_recent;
};

void RecentSearchesTest::init()
{
    m_recent.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    m_settings = std::make_unique<SettingsStore>(QDir(m_folder->path()).filePath(QStringLiteral("Settings.json")));
    m_source = QStringLiteral("first");
    m_recent = std::make_unique<RecentSearches>(*m_settings, [this] { return m_source; });
}

QStringList RecentSearchesTest::shownWords() const
{
    QStringList shown;
    for (const SearchEntry& entry : m_recent->entries()) {
        shown.append(entry.words);
    }
    return shown;
}

void RecentSearchesTest::theNewestIsFirstAndOnlyOnce()
{
    const QSignalSpy changes(m_recent.get(), &RecentSearches::changed);
    m_recent->add(words(QStringLiteral("rain")));
    m_recent->add(words(QStringLiteral("sun")));
    m_recent->add(words(QStringLiteral(" Rain ")));
    m_recent->add(words(QStringLiteral("  ")));
    QCOMPARE(shownWords(), (QStringList{QStringLiteral("Rain"), QStringLiteral("sun")}));
    QCOMPARE(changes.count(), 3);

    m_recent->remove(words(QStringLiteral("rain")).key());
    QCOMPARE(shownWords(), QStringList{QStringLiteral("sun")});
    m_recent->clear();
    QVERIFY(m_recent->entries().isEmpty());
}

void RecentSearchesTest::onlySoManyAreKept()
{
    for (int number = 0; number <= RecentSearches::Limit; ++number) {
        m_recent->add(words(QString::number(number)));
    }
    QCOMPARE(m_recent->entries().size(), RecentSearches::Limit);
    QCOMPARE(m_recent->entries().constLast().words, QStringLiteral("1"));
}

void RecentSearchesTest::everyKindComesBackAfterARestart()
{
    const LibraryPage page{.kind = QStringLiteral("album"),
                           .key = QStringLiteral("rails"),
                           .title = QStringLiteral("Rails"),
                           .subtitle = QStringLiteral("Mira Sol"),
                           .artworkUrl = {},
                           .artworkId = {}};
    m_recent->add(SearchEntry::ofPage(page));
    m_recent->add(SearchEntry::ofItem(artist()));
    m_recent->add(SearchEntry::ofSong(localSong()));
    m_recent->add(words(QStringLiteral("two\nlines \\")));

    SettingsStore reloaded(m_settings->filePath());
    const QList<SearchEntry> entries = RecentSearches(reloaded, [] { return QStringLiteral("first"); }).entries();
    QCOMPARE(entries.size(), 4);
    QCOMPARE(entries.at(0).words, QStringLiteral("two\nlines \\"));
    QCOMPARE(entries.at(1).song.filePath, localSong().filePath);
    QCOMPARE(entries.at(2).item, artist());
    QCOMPARE(entries.at(3).page, page);
}

void RecentSearchesTest::anotherSourcesPagesWait()
{
    m_recent->add(words(QStringLiteral("rain")));
    m_recent->add(SearchEntry::ofSong(localSong()));
    m_recent->add(SearchEntry::ofSong(remoteSong()));
    m_recent->add(SearchEntry::ofItem(artist()));

    m_source = QStringLiteral("second");
    QCOMPARE(m_recent->entries().size(), 2);
    // Adding one here loses none of the others.
    m_recent->add(words(QStringLiteral("sun")));
    m_source = QStringLiteral("first");
    QCOMPARE(m_recent->entries().size(), 5);
}

void RecentSearchesTest::anEarlierVersionsWordsAreRead()
{
    m_settings->setString(keys::RecentSearches, QStringLiteral("first\nsecond\\\\line\n  \ntwo\\nlines"));
    QCOMPARE(shownWords(),
             (QStringList{QStringLiteral("first"), QStringLiteral("second\\line"), QStringLiteral("two lines")}));

    m_recent->add(words(QStringLiteral("third")));
    QCOMPARE(m_recent->entries().size(), 4);
    m_recent->clear();
    QVERIFY(m_recent->entries().isEmpty());
}

void RecentSearchesTest::unreadableEntriesAreLeftOut()
{
    m_settings->setString(keys::RecentlySearched, QStringLiteral("not a list"));
    QVERIFY(m_recent->entries().isEmpty());
    m_settings->setString(
        keys::RecentlySearched,
        QStringLiteral(R"([1,{"kind":"later"},{"kind":"words","words":" "},{"kind":"song","song":{}},)"
                       R"({"kind":"online","online":{"type":"artist"}},{"kind":"library","library":{}},)"
                       R"({"kind":"words","words":"rain"}])"));
    QCOMPARE(shownWords(), QStringList{QStringLiteral("rain")});
}

QTEST_GUILESS_MAIN(RecentSearchesTest)
#include "tst_recent_searches.moc"
