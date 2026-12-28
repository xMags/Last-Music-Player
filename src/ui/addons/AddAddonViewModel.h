#pragma once

#include "core/addon/AddonList.h"

#include <QObject>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::ui {

// The dialog that adds a playback addon (App.addons.adding), step by step:
// its address, then its key once something answered there, then done. A link
// that holds both goes straight to done. It also gives an addon already in
// the list another key, starting at that step.
//
// GUI thread only.
class AddAddonViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.addons")

    Q_PROPERTY(Step step READ step NOTIFY changed FINAL)
    // The addon is being asked.
    Q_PROPERTY(bool busy READ busy NOTIFY changed FINAL)
    // Why the step didn't work, in words for the user; else empty.
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    Q_PROPERTY(bool changesKey READ changesKey NOTIFY changed FINAL)
    // The addon found, or whose key changes.
    Q_PROPERTY(QString addonName READ addonName NOTIFY changed FINAL)
    Q_PROPERTY(QString addonAddress READ addonAddress NOTIFY changed FINAL)
    // What it can do, a short sentence each.
    Q_PROPERTY(QStringList addonAbilities READ addonAbilities NOTIFY changed FINAL)
    Q_PROPERTY(QUrl addonLogo READ addonLogo NOTIFY changed FINAL)
    // False for an addon that anybody may use: there is nothing to type.
    Q_PROPERTY(bool needsKey READ needsKey NOTIFY changed FINAL)
    // What to do with the addon once it is added.
    Q_PROPERTY(QString readyText READ readyText NOTIFY changed FINAL)

public:
    enum class Step { Address, Key, Done };
    Q_ENUM(Step)

    // Both outlive this.
    AddAddonViewModel(core::mode::ModeService& mode, core::addon::AddonList& addons, QObject* parent = nullptr);

    [[nodiscard]] Step step() const { return m_step; }
    [[nodiscard]] bool busy() const { return m_busy; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] bool changesKey() const { return !m_changedAddonId.isEmpty(); }
    [[nodiscard]] QString addonName() const { return m_addon.name; }
    [[nodiscard]] QString addonAddress() const;
    [[nodiscard]] QStringList addonAbilities() const;
    [[nodiscard]] QUrl addonLogo() const;
    [[nodiscard]] bool needsKey() const { return m_addon.needsKey; }
    [[nodiscard]] QString readyText() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void startKeyChange(const QString& addonId);
    // Asks what answers at this address, or adds the addon this link leads to.
    Q_INVOKABLE void lookUp(const QString& addressOrLink);
    // Adds the addon with this key, or gives it the key. An addon that needs
    // none is added whatever it is.
    Q_INVOKABLE void submitKey(const QString& key);
    // To the address again.
    Q_INVOKABLE void back();
    Q_INVOKABLE void clearError();
    // The dialog closed: a request still under way changes nothing any more.
    Q_INVOKABLE void cancel();

signals:
    void changed();
    void keyChanged();

private:
    void reset(Step step);
    void beginAsking();
    void lookUpAddress(const QString& address);
    void addFromLink(const core::addon::AddonLink& link);
    void addFromLinkWithKey(const core::addon::AddonLink& link);
    void addFound(const core::addon::FoundAddon& addon, const QString& key);
    void finishLink(core::addon::AddOutcome outcome);
    void finishAdding(core::addon::AddOutcome outcome);
    void finishKeyChange(core::addon::AddOutcome outcome);
    void fail(core::addon::AddOutcome outcome);
    void showError(const QString& text);
    [[nodiscard]] static QString failureText(core::addon::AddOutcome outcome);

    core::mode::ModeService& m_mode;
    core::addon::AddonList& m_addons;
    Step m_step = Step::Address;
    bool m_busy = false;
    QString m_error;
    core::addon::FoundAddon m_addon;
    // Empty while an addon is being added.
    QString m_changedAddonId;
};

} // namespace lmp::ui
