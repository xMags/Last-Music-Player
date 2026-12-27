#pragma once

#include <QDate>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

#include "core/home/HomeModel.h"
#include "core/library/HomeMixBuilder.h"

namespace lmp::core::db {
class GroupQueries;
class LibraryQueries;
} // namespace lmp::core::db

namespace lmp::core {

// Today's generated mixes, shared by Home, Library and the mix pages. They
// are made from the library (HomeMixBuilder) and kept until the day changes
// or a library without music gets some, so they do not reshuffle after
// every song (home-model.ts homeMixKey). `today` is injected for tests.
//
// GUI thread only (the database's owner).
class HomeMixService : public QObject {
    Q_OBJECT

public:
    using Clock = std::function<QDate()>;

    // Both queries outlive this object.
    HomeMixService(db::LibraryQueries& library, db::GroupQueries& groups, Clock today, QObject* parent = nullptr);

    // Where Account mode's mixes come from: the account library as the
    // reference client's home model reads it, or nothing outside Account
    // mode (then the mixes come from the library queries).
    using AccountSource = std::function<std::optional<home::HomeLibrary>()>;
    void setAccountSource(AccountSource source);

    // Makes the mixes again when their day is over, their source changed (or
    // `force`), reading the library; emits mixesChanged when it did.
    void refresh(bool force = false);

    // Mixes made elsewhere, which come before the library's own.
    void setPersonalMixes(QList<HomeMix> mixes);

    [[nodiscard]] QList<HomeMix> mixes() const { return m_personalMixes + m_mixes; }
    [[nodiscard]] std::optional<HomeMix> mix(const QString& id) const;

signals:
    void mixesChanged();

private:
    [[nodiscard]] HomeMixInputs readInputs();

    db::LibraryQueries& m_library;
    db::GroupQueries& m_groups;
    Clock m_today;
    AccountSource m_accountSource;
    QString m_key;
    // The account songs the current mixes were derived from (none for the
    // library's own mixes).
    std::optional<home::HomeLibrary> m_derivedFrom;
    QList<HomeMix> m_mixes;
    QList<HomeMix> m_personalMixes;
};

} // namespace lmp::core
