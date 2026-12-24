#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace lmp::core::melometa {
class HomeCountry;
}

namespace lmp::ui {

// The country button on Melometa's Home (App.home.worldCountry): whose
// artists Home shows, and the countries to choose from.
//
// GUI thread only.
class WorldCountryPicker final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.home.worldCountry")

    // There are countries to choose from.
    Q_PROPERTY(bool offered READ offered NOTIFY changed FINAL)
    Q_PROPERTY(QString label READ label NOTIFY changed FINAL)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed FINAL)
    // "Worldwide" first, then the countries `search` matches by name: maps
    // of name, code (empty for the world) and selected.
    Q_PROPERTY(QVariantList choices READ choices NOTIFY changed FINAL)

public:
    // `country` outlives this.
    explicit WorldCountryPicker(core::melometa::HomeCountry& country, QObject* parent = nullptr);

    [[nodiscard]] bool offered() const { return !m_countries.isEmpty(); }
    [[nodiscard]] QString label() const;
    [[nodiscard]] QString search() const { return m_search; }
    void setSearch(const QString& search);
    [[nodiscard]] QVariantList choices() const;

    // What Home shows now (empty for the world), and what it could show.
    void show(const QString& country, const QStringList& countries);

    Q_INVOKABLE void choose(const QString& country);

signals:
    void changed();
    // Another country was chosen and stored.
    void chosen();

private:
    core::melometa::HomeCountry& m_country;
    QString m_shown;
    QStringList m_countries;
    QString m_search;
};

} // namespace lmp::ui
