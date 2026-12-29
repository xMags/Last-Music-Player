#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QtGlobal>

namespace lmp::core {

class AccountTrackSourceResolver;
class PlayerController;

// Tells the account service which songs come next, so they start sooner: each time a song
// starts, and again when the queue changes while it plays.
//
// GUI thread only.
class AccountSongPreparer final : public QObject {
    Q_OBJECT

public:
    static constexpr qsizetype Lookahead = 2;

    // Both must outlive this object.
    AccountSongPreparer(PlayerController& player, AccountTrackSourceResolver& resolver, QObject* parent = nullptr);

private:
    void prepareUpcoming();

    PlayerController& m_player;
    AccountTrackSourceResolver& m_resolver;
    // A skip changes the queue before the state: only what it settles on counts.
    QTimer m_settled;
    // The links already told of while the current song plays.
    QSet<QString> m_told;
};

} // namespace lmp::core
