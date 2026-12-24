#include "ui/addons/AddonsViewModel.h"

#include "core/addon/AddonStatusCheck.h"
#include "core/melometa/DailyLists.h"
#include "core/mode/ModeService.h"
#include "ui/home/WorldHome.h"
#include "ui/player/CoverSource.h"

namespace lmp::ui {

using core::melometa::DailyLists;
using core::mode::SourceMode;

AddonsViewModel::AddonsViewModel(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_mode(parts.mode)
    , m_addons(parts.addons)
    , m_status(parts.status)
    , m_dailyLists(parts.dailyLists)
    , m_adding(parts.mode, parts.addons)
{
    showCards();
    connect(&m_addons, &core::addon::AddonList::changed, this, &AddonsViewModel::showCards);
    connect(&m_status, &core::addon::AddonStatusCheck::changed, this, &AddonsViewModel::showCards);
    connect(&m_mode, &core::mode::ModeService::changed, this, &AddonsViewModel::followMode);
}

bool AddonsViewModel::melometaOn() const
{
    return m_mode.capabilities().discoverMusic;
}

bool AddonsViewModel::paused() const
{
    return m_mode.mode() != SourceMode::Addons;
}

QString AddonsViewModel::pausedTitle() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Paused while Offline is in use");
    case SourceMode::Account:
        return tr("Paused while you're signed in");
    case SourceMode::ApiKey:
        return tr("Paused while your API key is in use");
    case SourceMode::Addons:
        break;
    }
    return {};
}

QString AddonsViewModel::pausedText() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Only the music on this PC plays. Addons come back when you turn Offline off in Settings.");
    case SourceMode::Account:
        return tr("Your account finds and plays the music. Addons come back when you sign out.");
    case SourceMode::ApiKey:
        return tr("Your API key finds and plays the music. Addons come back when you turn it off in Settings.");
    case SourceMode::Addons:
        break;
    }
    return {};
}

void AddonsViewModel::openPage()
{
    m_pageOpen = true;
    m_status.setActive(!paused());
    loadCovers();
}

void AddonsViewModel::closePage()
{
    m_pageOpen = false;
    m_status.setActive(false);
}

void AddonsViewModel::setMelometaOn(bool on)
{
    if (!paused()) {
        m_mode.setMelometaEnabled(on);
    }
}

void AddonsViewModel::removePlaybackAddon(const QString& id)
{
    if (!m_addons.remove(id)) {
        emit removeFailed(tr("The addon could not be removed. Try again."));
    }
}

void AddonsViewModel::movePlaybackAddonUp(const QString& id)
{
    m_addons.moveUp(id);
}

void AddonsViewModel::movePlaybackAddonDown(const QString& id)
{
    m_addons.moveDown(id);
}

void AddonsViewModel::setPlaybackAddonOn(const QString& id, bool on)
{
    if (!paused()) {
        m_addons.setEnabled(id, on);
    }
}

void AddonsViewModel::retryPlaybackAddon(const QString& id)
{
    m_status.askAgain(id);
}

void AddonsViewModel::followMode()
{
    m_status.setActive(m_pageOpen && !paused());
    showCards();
    loadCovers();
    emit changed();
}

void AddonsViewModel::showCards()
{
    QList<PlaybackAddonModel::Card> cards;
    for (const core::addon::PlaybackAddon& addon : m_addons.addons()) {
        cards.append({addon, statusOf(addon)});
    }
    m_playbackAddons.show(cards);
}

PlaybackAddonModel::Status AddonsViewModel::statusOf(const core::addon::PlaybackAddon& addon) const
{
    using Status = PlaybackAddonModel::Status;
    if (paused() || !addon.enabled) {
        return Status::Off;
    }
    switch (m_status.status(addon.id)) {
    case core::addon::AddonStatus::Unknown:
        break;
    case core::addon::AddonStatus::Checking:
        return Status::Checking;
    case core::addon::AddonStatus::Ready:
        return Status::Ready;
    case core::addon::AddonStatus::Unreachable:
        return Status::Unreachable;
    case core::addon::AddonStatus::WrongKey:
        return Status::WrongKey;
    }
    return Status::Unknown;
}

void AddonsViewModel::loadCovers()
{
    const core::RequestScope::Token request = m_coverRequests.next();
    if (!melometaOn()) {
        showCovers({});
        return;
    }
    if (!m_pageOpen) {
        return;
    }
    m_dailyLists.load().then(this, [this, request](const core::Result<DailyLists>& lists) {
        if (lists && m_coverRequests.isCurrent(request)) {
            showCovers(coversIn(lists.value()));
        }
    });
}

void AddonsViewModel::showCovers(const QList<QUrl>& covers)
{
    if (m_covers == covers) {
        return;
    }
    m_covers = covers;
    emit coversChanged();
}

QList<QUrl> AddonsViewModel::coversIn(const DailyLists& lists)
{
    QList<QUrl> covers;
    // Only what Home shows as well, so its pictures serve both.
    for (const core::catalog::Shelf* shelf : {&lists.popularAlbums, &lists.newReleases}) {
        for (const core::catalog::CatalogItem& item : shelf->items.mid(0, WorldHome::CardLimit)) {
            const CoverSource cover{.kind = CoverSource::Kind::Remote, .path = {}, .url = QUrl(item.artworkUrl)};
            const QUrl shown = item.artworkUrl.isEmpty() ? QUrl() : cover.displayUrl();
            if (shown.isEmpty() || covers.contains(shown)) {
                continue;
            }
            covers.append(shown);
            if (covers.size() == CoverLimit) {
                return covers;
            }
        }
    }
    return covers;
}

} // namespace lmp::ui
