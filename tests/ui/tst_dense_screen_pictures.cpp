#include <QImage>
#include <QMutex>
#include <QMutexLocker>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSize>
#include <QTemporaryDir>
#include <QTest>
#include <QtQml/qqmlextensionplugin.h>

#include <memory>

Q_IMPORT_QML_PLUGIN(LastMusicPlayerPlugin)

namespace {

constexpr int kSide = 100;
constexpr int kScreenScale = 2;
constexpr QSize kSideInPixels(kSide * kScreenScale, kSide * kScreenScale);

// Remembers the size a picture was last asked for at.
class RecordingProvider final : public QQuickImageProvider {
public:
    RecordingProvider()
        : QQuickImageProvider(QQuickImageProvider::Image)
    {
    }

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override
    {
        Q_UNUSED(id)
        const QMutexLocker locker(&m_lock);
        m_asked = requestedSize;
        QImage image(QSize(8, 8), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::darkCyan);
        *size = image.size();
        return image;
    }

    [[nodiscard]] QSize asked() const
    {
        const QMutexLocker locker(&m_lock);
        return m_asked;
    }

private:
    mutable QMutex m_lock;
    QSize m_asked;
};

} // namespace

// On a screen with small pixels a picture has one pixel for each of the screen's: with
// fewer it is soft, with more it takes memory for nothing.
class DenseScreenPicturesTest : public QObject {
    Q_OBJECT

public:
    static void initMain() { qputenv("QT_SCALE_FACTOR", QByteArray::number(kScreenScale)); }

private slots:
    void init()
    {
        m_window = std::make_unique<QQuickWindow>(); // never shown
        QCOMPARE(m_window->devicePixelRatio(), qreal{kScreenScale});
    }

    void aCoverFromAProviderHasTheScreensPixels()
    {
        QQmlEngine engine;
        auto* provider = new RecordingProvider(); // the engine owns it
        engine.addImageProvider(QStringLiteral("recording"), provider);
        const std::unique_ptr<QQuickItem> tile = makeTile(engine, QUrl(QStringLiteral("image://recording/cover")));
        QTRY_VERIFY(tile->property("loaded").toBool());
        QCOMPARE(provider->asked(), kSideInPixels);
    }

    void aCoverFromAFileHasTheScreensPixels()
    {
        const QTemporaryDir folder;
        const QString file = folder.filePath(QStringLiteral("cover.png"));
        QImage cover(QSize(900, 900), QImage::Format_RGB32);
        cover.fill(Qt::darkCyan);
        QVERIFY(cover.save(file));

        QQmlEngine engine;
        const std::unique_ptr<QQuickItem> tile = makeTile(engine, QUrl::fromLocalFile(file));
        QTRY_VERIFY(tile->property("loaded").toBool());
        const auto* picture = tile->findChild<QQuickItem*>(QStringLiteral("currentPicture"));
        QVERIFY(picture);
        QCOMPARE(QSizeF(picture->implicitWidth(), picture->implicitHeight()).toSize(), kSideInPixels);
    }

private:
    [[nodiscard]] std::unique_ptr<QQuickItem> makeTile(QQmlEngine& engine, const QUrl& source)
    {
        QQmlComponent component(&engine);
        component.setData("import LastMusicPlayer\nArtTile {}", QUrl());
        std::unique_ptr<QQuickItem> tile(qobject_cast<QQuickItem*>(component.create()));
        tile->setParentItem(m_window->contentItem());
        tile->setSize(QSizeF(kSide, kSide));
        tile->setProperty("source", source);
        return tile;
    }

    std::unique_ptr<QQuickWindow> m_window;
};

QTEST_MAIN(DenseScreenPicturesTest)
#include "tst_dense_screen_pictures.moc"
