#pragma once

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QQuickImageResponse>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

namespace lmp::ui {

// The two shades of a cover that a lead episode's card is drawn in, light in
// the middle and dark at the edge. White text is easy to read on both. A cover
// without a colour of its own, or none at all, gives a quiet slate.
//
// It reads the picture the engine's image providers give for `source`.
class CoverShades : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged FINAL)
    Q_PROPERTY(QColor middle READ middle NOTIFY shadesChanged FINAL)
    Q_PROPERTY(QColor edge READ edge NOTIFY shadesChanged FINAL)

public:
    explicit CoverShades(QObject* parent = nullptr);
    ~CoverShades() override;

    CoverShades(const CoverShades&) = delete;
    CoverShades& operator=(const CoverShades&) = delete;

    [[nodiscard]] QUrl source() const { return m_source; }
    void setSource(const QUrl& source);
    [[nodiscard]] QColor middle() const { return m_middle; }
    [[nodiscard]] QColor edge() const { return m_edge; }

signals:
    void sourceChanged();
    void shadesChanged();

private:
    void ask();
    void forgetRequest();
    void takePicture();
    void setShades(const QColor& middle, const QColor& edge);

    QUrl m_source;
    QColor m_middle;
    QColor m_edge;
    // Deletes itself once it has finished.
    QPointer<QQuickImageResponse> m_request;
};

} // namespace lmp::ui
