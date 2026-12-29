#pragma once

#include <QColor>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QQuickImageResponse>
#include <QString>
#include <QThreadPool>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <optional>

#include "core/async/RequestScope.h"
#include "core/playback/ArtworkAccent.h"
#include "ui/home/SilkLook.h"

namespace lmp::ui {

// What a cover's strongest colour gives to draw a card in: two shades, light in
// the middle and dark at the edge, or silk. White text is easy to read on all of
// it. A cover without a colour of its own, or none at all, gives a quiet slate.
//
// It reads the picture the engine's image providers give for `source`, or for `standIn`
// when there is none. GUI thread only;
// a provider that answers at once is asked on a thread of its own, which the destructor
// waits for, and an answer for an earlier source is dropped.
class CoverShades : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    // Shown in the cover's place when it is missing or does not load.
    Q_PROPERTY(QUrl standIn READ standIn WRITE setStandIn NOTIFY standInChanged FINAL)
    Q_PROPERTY(QColor middle READ middle NOTIFY shadesChanged FINAL)
    Q_PROPERTY(QColor edge READ edge NOTIFY shadesChanged FINAL)
    Q_PROPERTY(lmp::ui::SilkLook silk READ silk NOTIFY shadesChanged FINAL)

public:
    explicit CoverShades(QObject* parent = nullptr);
    ~CoverShades() override;

    CoverShades(const CoverShades&) = delete;
    CoverShades& operator=(const CoverShades&) = delete;

    [[nodiscard]] QUrl source() const { return m_source; }
    void setSource(const QUrl& source);
    [[nodiscard]] QUrl standIn() const { return m_standIn; }
    void setStandIn(const QUrl& standIn);
    [[nodiscard]] QColor middle() const { return m_middle; }
    [[nodiscard]] QColor edge() const { return m_edge; }
    [[nodiscard]] SilkLook silk() const { return m_silk; }

signals:
    void sourceChanged();
    void standInChanged();
    void shadesChanged();

private:
    // What a picture showed; `loaded` is false without one.
    struct Sample {
        bool loaded = false;
        std::optional<core::AccentRgb> accent;
    };

    [[nodiscard]] static Sample sampleOf(const QImage& picture);
    void askAgain();
    void ask(const QUrl& address);
    void forgetRequest();
    void askInBackground(QQuickImageProvider& pictures, const QString& id);
    void takePicture();
    void take(const Sample& sample);
    void setAccent(const std::optional<core::AccentRgb>& accent);
    void setShades(const QColor& middle, const QColor& edge, const SilkLook& silk);
    void setSlate();

    QUrl m_source;
    QUrl m_standIn;
    // The one of the two that was asked for last.
    QUrl m_asked;
    // The last one asked for has no picture.
    bool m_isMissing = false;
    QColor m_middle;
    QColor m_edge;
    SilkLook m_silk;
    // Deletes itself once it has finished.
    QPointer<QQuickImageResponse> m_request;
    core::RequestScope m_requests;
    QThreadPool m_pool;
};

} // namespace lmp::ui
