#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace lmp::core {
class SettingsStore;
}

namespace lmp::ui {

// The App language row of Settings (App.language): the language of the
// app's own texts, from Windows until one is picked. Many texts are made
// once, at the start, so a pick shows after a restart.
//
// GUI thread only.
class AppLanguageViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.language")

    // The choice's name: "Automatic (English)", "Español".
    Q_PROPERTY(QString label READ label NOTIFY changed FINAL)
    // Maps of name, code and selected, for CountryPicker.
    Q_PROPERTY(QVariantList choices READ choices NOTIFY changed FINAL)
    // The choice asks for another language than the one on screen.
    Q_PROPERTY(bool needsRestart READ needsRestart NOTIFY changed FINAL)

public:
    // `settings` is owned by the composition root and outlives this.
    explicit AppLanguageViewModel(core::SettingsStore& settings, QObject* parent = nullptr);

    [[nodiscard]] QString label() const;
    [[nodiscard]] QVariantList choices() const;
    [[nodiscard]] bool needsRestart() const;

    // A code of language::appLanguages, or language::Automatic.
    Q_INVOKABLE void choose(const QString& code);

signals:
    void changed();
    // Restart now was pressed.
    void restartRequested();

private:
    core::SettingsStore& m_settings;
};

} // namespace lmp::ui
