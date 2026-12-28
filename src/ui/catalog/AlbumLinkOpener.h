#pragma once

#include "core/links/AlbumLink.h"

#include <QObject>

#include <functional>
#include <optional>

namespace lmp::ui {

class CatalogPageViewModel;
class Navigator;
class Route;

// Follows the links other apps open the player with (core/links/AlbumLink.h).
// The album is the account's, so a link that arrives while the session is
// still being restored waits for it. GUI thread only.
class AlbumLinkOpener final : public QObject {
    Q_OBJECT

public:
    struct Dependencies {
        Navigator& navigator;
        CatalogPageViewModel& page;
        // The account's catalogue can be opened now.
        std::function<bool()> catalogueReady;
        // The account is the music source, signed in or still signing in.
        std::function<bool()> accountSelected;
    };

    // Every dependency must outlive this object.
    explicit AlbumLinkOpener(Dependencies dependencies, QObject* parent = nullptr);

    // Follows `text`; anything that is not a link of ours is ignored. The
    // latest link replaces one still under way.
    void open(const QString& text);
    // The account or the music source changed: a waiting link may go on.
    void followWaiting();

signals:
    // The link was dropped; `message` says why, for the user.
    void refused(const QString& message);

private:
    [[nodiscard]] bool shows(const core::links::AlbumLink& link) const;
    void playWhenLoaded();

    Dependencies m_deps;
    // Arrived, and not followed yet.
    std::optional<core::links::AlbumLink> m_waiting;
    // Its page is loading, to play once it is there.
    std::optional<core::links::AlbumLink> m_loading;
};

} // namespace lmp::ui
