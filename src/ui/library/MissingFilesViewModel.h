#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace lmp::core {
class MissingFiles;
}

namespace lmp::ui {

// App.missingFiles: which songs of this PC have lost their file, for the rows and cards.
class MissingFilesViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.missingFiles")

    // Counts the changes: a binding on contains() reads it to stay current.
    Q_PROPERTY(int revision READ revision NOTIFY changed FINAL)
    // What a row says instead of its artist.
    Q_PROPERTY(QString reason READ reason CONSTANT FINAL)

public:
    // `files` must outlive this object.
    explicit MissingFilesViewModel(core::MissingFiles& files, QObject* parent = nullptr);

    [[nodiscard]] int revision() const { return m_revision; }
    [[nodiscard]] QString reason() const;
    [[nodiscard]] Q_INVOKABLE bool contains(const QString& sourceKey) const;

signals:
    void changed();

private:
    core::MissingFiles& m_files;
    int m_revision = 0;
};

} // namespace lmp::ui
