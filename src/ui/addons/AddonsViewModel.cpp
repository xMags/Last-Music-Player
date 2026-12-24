#include "ui/addons/AddonsViewModel.h"

#include "core/mode/ModeService.h"

namespace lmp::ui {

using core::mode::SourceMode;

AddonsViewModel::AddonsViewModel(core::mode::ModeService& mode, QObject* parent)
    : QObject(parent)
    , m_mode(mode)
{
    connect(&m_mode, &core::mode::ModeService::changed, this, &AddonsViewModel::changed);
}

bool AddonsViewModel::melometaOn() const
{
    return m_mode.capabilities().discoverMusic;
}

bool AddonsViewModel::paused() const
{
    return m_mode.mode() != SourceMode::Addons;
}

QString AddonsViewModel::pausedText() const
{
    switch (m_mode.mode()) {
    case SourceMode::LocalOnly:
        return tr("Paused while Offline is in use");
    case SourceMode::Account:
        return tr("Paused while your account is in use");
    case SourceMode::ApiKey:
        return tr("Paused while your API key is in use");
    case SourceMode::Addons:
        break;
    }
    return {};
}

void AddonsViewModel::setMelometaOn(bool on)
{
    if (!paused()) {
        m_mode.setMelometaEnabled(on);
    }
}

} // namespace lmp::ui
