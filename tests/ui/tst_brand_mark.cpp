#include <QImage>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr char MarkQml[] = R"(
import LastMusicPlayer
BrandMark {}
)";

constexpr int WindowSize = 80;

} // namespace

// The application logo: five bars that ripple while music plays.
class BrandMarkTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        m_engine = std::make_unique<QQmlEngine>();
        QQmlComponent component(m_engine.get());
        component.setData(MarkQml, QUrl());
        m_mark.reset(qobject_cast<QQuickItem*>(component.create()));
        QVERIFY2(m_mark, qPrintable(component.errorString()));

        m_window = std::make_unique<QQuickWindow>();
        m_window->resize(WindowSize, WindowSize);
        m_mark->setParentItem(m_window->contentItem());
    }

    void cleanup()
    {
        m_mark.reset();
        m_window.reset();
        m_engine.reset();
    }

    void barsMoveOnlyWhileMusicPlays()
    {
        const QImage still = m_window->grabWindow();
        QVERIFY(!still.isNull());

        m_mark->setProperty("playing", true);
        QTRY_VERIFY(m_window->grabWindow() != still);

        m_mark->setProperty("playing", false);
        QTRY_COMPARE(m_window->grabWindow(), still);
    }

private:
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QQuickWindow> m_window;
    std::unique_ptr<QQuickItem> m_mark;
};

QTEST_MAIN(BrandMarkTest)
#include "tst_brand_mark.moc"
