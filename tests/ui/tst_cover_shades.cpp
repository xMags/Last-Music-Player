#include <QtTest/QtTest>

#include <QImage>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <memory>

#include "ui/broadcasts/CoverShades.h"

using lmp::ui::CoverShades;

namespace {

// "red" and "blue" are pictures of that colour, "grey" has none; nothing else loads.
class Covers final : public QQuickImageProvider {
public:
    Covers()
        : QQuickImageProvider(QQmlImageProviderBase::Image)
    {
    }

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override
    {
        const QColor colour = id == QLatin1StringView("red") ? QColor(200, 30, 30)
            : id == QLatin1StringView("blue")                ? QColor(30, 60, 200)
            : id == QLatin1StringView("grey")                ? QColor(120, 120, 120)
                                                             : QColor();
        if (!colour.isValid()) {
            return {};
        }
        QImage picture(requestedSize, QImage::Format_RGB32);
        picture.fill(colour);
        *size = picture.size();
        return picture;
    }
};

[[nodiscard]] QUrl cover(const char* name)
{
    return QUrl(QStringLiteral("image://covers/") + QLatin1StringView(name));
}

} // namespace

class CoverShadesTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_engine = std::make_unique<QQmlEngine>();
        m_engine->addImageProvider(QStringLiteral("covers"), new Covers);
        m_shades = std::make_unique<CoverShades>();
        QQmlEngine::setContextForObject(m_shades.get(), m_engine->rootContext());
        m_slate = m_shades->middle();
    }

    void cleanup()
    {
        m_shades.reset();
        m_engine.reset();
    }

    void aCoverGivesItsColour()
    {
        m_shades->setStandIn(cover("blue"));
        m_shades->setSource(cover("red"));
        QTRY_VERIFY(isRed(m_shades->middle()));
    }

    void aCoverInAFileGivesItsColour()
    {
        const QTemporaryDir folder;
        const QString path = folder.filePath(QStringLiteral("cover.png"));
        QImage picture(300, 300, QImage::Format_RGB32);
        picture.fill(QColor(200, 30, 30));
        QVERIFY(picture.save(path));

        m_shades->setStandIn(cover("blue"));
        m_shades->setSource(QUrl::fromLocalFile(path));
        QTRY_VERIFY(isRed(m_shades->middle()));
        QCOMPARE(m_shades->rim(), QColor(200, 30, 30));

        m_shades->setSource(QUrl::fromLocalFile(folder.filePath(QStringLiteral("gone.png"))));
        QTRY_VERIFY(isBlue(m_shades->middle()));
    }

    void theStandInGivesItsColourWithoutACover()
    {
        m_shades->setStandIn(cover("blue"));
        QTRY_VERIFY(isBlue(m_shades->middle()));
    }

    void theStandInGivesItsColourWhenTheCoverDoesNotLoad()
    {
        m_shades->setSource(cover("gone"));
        m_shades->setStandIn(cover("blue"));
        QTRY_VERIFY(isBlue(m_shades->middle()));

        m_shades->setSource(cover("red"));
        QTRY_VERIFY(isRed(m_shades->middle()));
    }

    void aStandInThatComesAfterTheCoverFailedStillHelps()
    {
        m_shades->setSource(cover("red"));
        QTRY_VERIFY(isRed(m_shades->middle()));
        m_shades->setSource(cover("gone"));
        QTRY_COMPARE(m_shades->middle(), m_slate);

        m_shades->setStandIn(cover("blue"));
        QTRY_VERIFY(isBlue(m_shades->middle()));
    }

    void aCoverWithoutAColourKeepsItsSlate()
    {
        m_shades->setStandIn(cover("blue"));
        m_shades->setSource(cover("red"));
        QTRY_VERIFY(isRed(m_shades->middle()));

        m_shades->setSource(cover("grey"));
        QTRY_COMPARE(m_shades->middle(), m_slate);
    }

    void theRimIsTheColourOfTheSides()
    {
        QVERIFY(!m_shades->rim().isValid());

        m_shades->setSource(cover("grey"));
        QTRY_COMPARE(m_shades->rim(), QColor(120, 120, 120));

        m_shades->setSource(cover("gone"));
        QTRY_VERIFY(!m_shades->rim().isValid());
    }

    void withoutAnyPictureItIsSlate()
    {
        m_shades->setSource(cover("red"));
        QTRY_VERIFY(isRed(m_shades->middle()));

        m_shades->setStandIn(cover("gone-too"));
        m_shades->setSource(cover("gone"));
        QTRY_COMPARE(m_shades->middle(), m_slate);
    }

    void anOrangeCoverGivesNoOliveSilk()
    {
        const lmp::ui::SilkLook silk = lmp::ui::SilkLook::inColour({168, 100, 56});
        for (const QColor& shade : {silk.deep, silk.body, silk.warm, silk.light}) {
            // Olive is as green as it is red.
            QVERIFY2(shade.green() < 0.7 * shade.red(), qPrintable(shade.name()));
        }
    }

private:
    static bool isRed(const QColor& colour) { return colour.red() > 2 * colour.blue(); }
    static bool isBlue(const QColor& colour) { return colour.blue() > 2 * colour.red(); }

    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<CoverShades> m_shades;
    QColor m_slate;
};

QTEST_MAIN(CoverShadesTest)
#include "tst_cover_shades.moc"
