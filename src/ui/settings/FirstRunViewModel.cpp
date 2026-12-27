#include "ui/settings/FirstRunViewModel.h"

#include "core/mode/ModeService.h"
#include "core/mode/SourceMode.h"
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
        if (m_mode.addonsOffered()) {
            // Picked for the user; if that fails, Offline stays picked.
            [[maybe_unused]] const bool picked = m_mode.setMode(core::mode::SourceMode::Addons);
        }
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
    // Offline and the addons end the page with "Continue".
    if (m_shown && !core::mode::keepsLibraryOnThisPc(m_mode.mode())) {
        finish();
    }
}

} // namespace lmp::ui
