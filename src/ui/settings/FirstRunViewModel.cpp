#include "ui/settings/FirstRunViewModel.h"

#include "core/mode/ModeService.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

namespace lmp::ui {

namespace keys = core::settings::keys;

FirstRunViewModel::FirstRunViewModel(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_settings(parts.settings)
    , m_mode(parts.mode)
{
    connect(&m_mode, &core::mode::ModeService::changed, this, &FirstRunViewModel::onModeChanged);
}

void FirstRunViewModel::decide(const core::mode::SourceChoiceInputs& inputs)
{
    const bool show = core::mode::shouldOfferSourceChoice(inputs);
    if (show && !inputs.choiceSeenStored) {
        // Shown but not finished yet: a launch that ends here shows it again.
        m_settings.setBoolean(keys::SourceChoiceSeen, false);
        m_mode.setOnlyThisPc(false);
    }
    if (show == m_shown) {
        return;
    }
    m_shown = show;
    emit shownChanged();
}

void FirstRunViewModel::finish()
{
    if (!m_shown) {
        return;
    }
    m_settings.setBoolean(keys::SourceChoiceSeen, true);
    m_shown = false;
    emit shownChanged();
}

void FirstRunViewModel::onModeChanged()
{
    if (m_shown && m_mode.accountSelected()) {
        finish();
    }
}

} // namespace lmp::ui
