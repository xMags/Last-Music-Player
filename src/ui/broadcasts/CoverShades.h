#pragma once

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QQuickImageResponse>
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
// It reads the picture the engine's image providers give for `source`. GUI thread only;
// a provider that answers at once is asked on a thread of its own, which the destructor
// waits for, and an answer for an earlier source is dropped.
class CoverShades : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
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
    [[nodiscard]] QColor middle() const { return m_middle; }
    [[nodiscard]] QColor edge() const { return m_edge; }
    [[nodiscard]] SilkLook silk() const { return m_silk; }

signals:
    void sourceChanged();
    void shadesChanged();

private:
    void ask();
    void forgetRequest();
    void askInBackground(QQuickImageProvider& pictures);
    void takePicture();
    void setAccent(const std::optional<core::AccentRgb>& accent);
    void setShades(const QColor& middle, const QColor& edge, const SilkLook& silk);
    void setSlate();

    QUrl m_source;
    QColor m_middle;
    QColor m_edge;
    SilkLook m_silk;
    // Deletes itself once it has finished.
    QPointer<QQuickImageResponse> m_request;
    core::RequestScope m_requests;
    QThreadPool m_pool;
};

} // namespace lmp::ui
