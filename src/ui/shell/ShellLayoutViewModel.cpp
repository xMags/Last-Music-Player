#include "ui/shell/ShellLayoutViewModel.h"

#include <QLatin1StringView>
#include <QString>

#include <algorithm>

#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

namespace lmp::ui {

namespace keys = core::settings::keys;

namespace {

constexpr QLatin1StringView kQueue{"queue"};
constexpr QLatin1StringView kLyrics{"lyrics"};
constexpr QLatin1StringView kHistory{"history"};

constexpr qreal kWidestPanel = 380;
constexpr qreal kPanelShareOfWindow = 0.88;

[[nodiscard]] ShellLayoutViewModel::Panel savedPanel(const core::SettingsStore& settings)
{
    const QString name = settings.string(keys::SidePanel);
    if (name == kQueue) {
        return ShellLayoutViewModel::Panel::Queue;
    }
    return name == kLyrics ? ShellLayoutViewModel::Panel::Lyrics : ShellLayoutViewModel::Panel::Closed;
}

} // namespace

ShellLayoutViewModel::ShellLayoutViewModel(core::SettingsStore* settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
{
    if (m_settings != nullptr && m_settings->string(keys::QueueRailTab) == kHistory) {
        m_queueTab = QueueTab::History;
    }
}

void ShellLayoutViewModel::setWindowWidth(qreal width)
{
    if (m_isWidthKnown && width == m_width) {
        return;
    }
    const bool isFirst = !m_isWidthKnown;
    m_width = width;
    m_isWidthKnown = true;
    emit changed();

    if (isFirst && m_settings != nullptr && panelBesidePage()) {
        show(savedPanel(*m_settings));
    }
}

int ShellLayoutViewModel::sidebarWidth() const
{
    if (sidebarCollapsed()) {
        return 64;
    }
    return m_width >= kWideMinWidth ? 300 : 240;
}

qreal ShellLayoutViewModel::panelWidth() const
{
    return std::min(kWidestPanel, m_width * kPanelShareOfWindow);
}

void ShellLayoutViewModel::openPanel(Panel panel)
{
    show(panel);
    savePanel();
}

void ShellLayoutViewModel::closePanel()
{
    openPanel(Panel::Closed);
}

void ShellLayoutViewModel::openHistory()
{
    setQueueTab(QueueTab::History);
    openPanel(Panel::Queue);
}

void ShellLayoutViewModel::toggleConnect()
{
    if (m_panel == Panel::Connect) {
        closeConnect();
        return;
    }
    m_beforeConnect = m_panel;
    show(Panel::Connect);
}

void ShellLayoutViewModel::closeConnect()
{
    if (m_panel == Panel::Connect) {
        show(m_beforeConnect);
    }
}

void ShellLayoutViewModel::setQueueTab(QueueTab tab)
{
    if (tab == m_queueTab) {
        return;
    }
    m_queueTab = tab;
    if (m_settings != nullptr) {
        m_settings->setString(keys::QueueRailTab, tab == QueueTab::History ? kHistory : kQueue);
    }
    emit queueTabChanged();
}

void ShellLayoutViewModel::show(Panel panel)
{
    if (panel == m_panel) {
        return;
    }
    m_panel = panel;
    emit panelChanged();
}

void ShellLayoutViewModel::savePanel()
{
    if (m_settings == nullptr) {
        return;
    }
    const QLatin1StringView name = m_panel == Panel::Queue ? kQueue
        : m_panel == Panel::Lyrics                         ? kLyrics
                                                           : QLatin1StringView();
    m_settings->setString(keys::SidePanel, name);
}

} // namespace lmp::ui
