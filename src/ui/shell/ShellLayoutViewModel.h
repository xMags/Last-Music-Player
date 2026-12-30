#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace lmp::core {
class SettingsStore;
}

namespace lmp::ui {

// The shell's width steps and its side panel (`App.layout`). Pure logic; the
// shell reports its width.
//
//   width >= 1500: sidebar 300
//   width <=  899: the sidebar collapses to a 64px icon rail
//
//   width >= 1180: the page makes room for the side panel; in a narrower
//                  window the panel covers the page's end
//
// The side panel shows one thing at a time: the queue with the history beside
// it, the lyrics, or the devices. What was open is kept between runs, but a
// narrow window starts with the panel closed.
class ShellLayoutViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.layout")

    Q_PROPERTY(qreal windowWidth READ windowWidth WRITE setWindowWidth NOTIFY changed FINAL)
    Q_PROPERTY(int sidebarWidth READ sidebarWidth NOTIFY changed FINAL)
    Q_PROPERTY(bool sidebarCollapsed READ sidebarCollapsed NOTIFY changed FINAL)
    Q_PROPERTY(qreal panelWidth READ panelWidth NOTIFY changed FINAL)
    Q_PROPERTY(bool panelBesidePage READ panelBesidePage NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::ShellLayoutViewModel::Panel panel READ panel NOTIFY panelChanged FINAL)
    Q_PROPERTY(lmp::ui::ShellLayoutViewModel::QueueTab queueTab READ queueTab WRITE setQueueTab NOTIFY queueTabChanged FINAL)

public:
    // What the side panel shows.
    enum class Panel { Closed, Queue, Lyrics, Connect };
    Q_ENUM(Panel)

    enum class QueueTab { UpNext, History };
    Q_ENUM(QueueTab)

    static constexpr int kWideMinWidth = 1500;
    static constexpr int kPanelBesidePageMinWidth = 1180;
    static constexpr int kCollapsedMaxWidth = 899;

    // `settings`, when given, keeps the panel's state between runs and
    // outlives this object.
    explicit ShellLayoutViewModel(core::SettingsStore* settings = nullptr, QObject* parent = nullptr);

    [[nodiscard]] qreal windowWidth() const { return m_width; }
    void setWindowWidth(qreal width);

    [[nodiscard]] int sidebarWidth() const;
    [[nodiscard]] bool sidebarCollapsed() const { return m_width <= kCollapsedMaxWidth; }
    [[nodiscard]] qreal panelWidth() const;
    [[nodiscard]] bool panelBesidePage() const { return m_width >= kPanelBesidePageMinWidth; }

    [[nodiscard]] Panel panel() const { return m_panel; }
    Q_INVOKABLE void openPanel(lmp::ui::ShellLayoutViewModel::Panel panel);
    Q_INVOKABLE void closePanel();
    // Opens the queue's panel at the songs played.
    Q_INVOKABLE void openHistory();

    // The Devices button. Closing the devices gives back what they covered.
    Q_INVOKABLE void toggleConnect();
    Q_INVOKABLE void closeConnect();

    [[nodiscard]] QueueTab queueTab() const { return m_queueTab; }
    void setQueueTab(QueueTab tab);

signals:
    void changed();
    void panelChanged();
    void queueTabChanged();

private:
    void show(Panel panel);
    void savePanel();

    core::SettingsStore* m_settings = nullptr;
    qreal m_width = 0;
    bool m_isWidthKnown = false;
    Panel m_panel = Panel::Closed;
    Panel m_beforeConnect = Panel::Closed;
    QueueTab m_queueTab = QueueTab::UpNext;
};

} // namespace lmp::ui
