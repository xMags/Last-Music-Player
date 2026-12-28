#include "ui/addons/AddonsViewModel.h"

#include "core/addon/AddonStatusCheck.h"
#include "core/mode/ModeService.h"
#include "ui/addons/AddonAbilityTexts.h"
#include "ui/addons/AddonCardPictures.h"

#include <algorithm>

namespace lmp::ui {

using core::mode::SourceMode;

AddonsViewModel::AddonsViewModel(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_mode(parts.mode)
    , m_addons(parts.addons)
    , m_status(parts.status)
    , m_colours(parts.fetchPicture)
    , m_adding(parts.mode, parts.addons)
{
    showCards();
    connect(&m_addons, &core::addon::AddonList::changed, this, &AddonsViewModel::showCards);
    connect(&m_addons, &core::addon::AddonList::changed, this, &AddonsViewModel::changed);
    connect(&m_status, &core::addon::AddonStatusCheck::changed, this, &AddonsViewModel::showCards);
    connect(&m_colours, &AddonCardColours::changed, this, &AddonsViewModel::showCards);
    connect(&m_mode, &core::mode::ModeService::changed, this, &AddonsViewModel::followMode);
}

bool AddonsViewModel::melometaOn() const
{
    return m_mode.melometaInUse();
}

bool AddonsViewModel::radiometaOn() const
{
    return m_mode.radiometaInUse();
}

bool AddonsViewModel::paused() const
{
    return m_mode.mode() != SourceMode::Addons;
}

bool AddonsViewModel::radiometaPaused() const
{
    return !m_mode.radiometaOffered();
}

qsizetype AddonsViewModel::countOn() const
{
    const qsizetype builtIn = qsizetype{melometaOn()} + qsizetype{radiometaOn()};
    if (paused()) {
        return builtIn;
    }
    return builtIn + std::ranges::count_if(m_addons.addons(), &core::addon::PlaybackAddon::enabled);
}

QString AddonsViewModel::summary() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Paused");
    case SourceMode::Account:
        return radiometaOn() ? tr("Only Radiometa while you're signed in") : pausedTitle();
    case SourceMode::Addons:
        break;
    }
    //: How many addons are switched on.
    return anyOn() ? tr("%1 on").arg(countOn()) : tr("All off");
}

QString AddonsViewModel::pausedTitle() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Paused while only this PC's music plays");
    case SourceMode::Account:
        return tr("Paused while you're signed in");
    case SourceMode::Addons:
        break;
    }
    return {};
}

QString AddonsViewModel::pausedText() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Addons come back when you turn off This PC only.");
    case SourceMode::Account:
        return radiometaPaused()
            ? tr("Your account brings the music now. Addons come back when you sign out.")
            : tr("Your account brings the music now. Only Radiometa works beside it, for live radio. "
                 "The other addons come back when you sign out.");
    case SourceMode::Addons:
        break;
    }
    return {};
}

void AddonsViewModel::openPage()
{
    m_pageOpen = true;
    m_status.setActive(!paused());
    lookAtLogos();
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

void AddonsViewModel::setRadiometaOn(bool on)
{
    if (!radiometaPaused()) {
        m_mode.setRadiometaEnabled(on);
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
    emit changed();
}

void AddonsViewModel::showCards()
{
    const QList<core::addon::PlaybackAddon>& addons = m_addons.addons();
    QStringList ids;
    for (const core::addon::PlaybackAddon& addon : addons) {
        ids.append(addon.id);
    }
    const QHash<QString, QStringList> pictures = addonCardPictures(ids);

    QList<PlaybackAddonModel::Card> cards;
    for (const core::addon::PlaybackAddon& addon : addons) {
        cards.append({.addon = addon,
                      .status = statusOf(addon),
                      .sentence = sentenceOf(addon),
                      .colour = m_colours.colourFor(addon.logoUrl),
                      .pictures = pictures.value(addon.id)});
    }
    m_playbackAddons.show(cards);
    lookAtLogos();
}

void AddonsViewModel::lookAtLogos()
{
    if (!m_pageOpen) {
        return;
    }
    for (const core::addon::PlaybackAddon& addon : m_addons.addons()) {
        m_colours.lookAt(addon.logoUrl);
    }
}

// Addons that find songs are asked one after another, so theirs says when.
QString AddonsViewModel::sentenceOf(const core::addon::PlaybackAddon& addon) const
{
    const QList<core::addon::PlaybackAddon>& addons = m_addons.addons();
    const auto findsSongs = [](const core::addon::PlaybackAddon& each) {
        return each.abilities.testFlag(core::addon::AddonAbility::Match);
    };
    const bool haveAnOrder = std::ranges::count_if(addons, findsSongs) > 1;
    if (!haveAnOrder || !findsSongs(addon)) {
        const QStringList sentences = addonAbilitySentences(addon.abilities);
        //: A sentence and its full stop.
        return sentences.isEmpty() ? QString() : tr("%1.").arg(sentences.first());
    }
    return std::ranges::find_if(addons, findsSongs)->id == addon.id
        ? tr("Asked first when you play a song.")
        : tr("Asked when the ones above don't have a song.");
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

} // namespace lmp::ui
