#pragma once

#include "core/addon/AddonHomeRows.h"
#include "core/melometa/DailyLists.h"

#include <QList>
#include <QObject>
#include <QPromise>
#include <QString>

#include <chrono>
#include <functional>
#include <memory>

namespace lmp::core::addon {

// The lists Home shows in Addons mode. Each comes from the highest addon that
// has it, and from Melometa when no addon does.
//
// GUI thread only.
class HomeLists final : public QObject, public melometa::DailyListsSource {
    Q_OBJECT

public:
    using Lists = Result<melometa::DailyLists>;

    struct Dependencies {
        melometa::DailyListsSource& melometa;
        std::function<bool()> melometaOn;
        AddonHomeRows& addons;
        // The listener's country (HomeCountry::wanted()).
        std::function<QString()> country;
    };

    // How long addons may hold up the lists. What answers later is there at
    // the next load().
    static constexpr std::chrono::milliseconds AnswerWait{2500};

    // Everything in `dependencies` outlives this object.
    explicit HomeLists(Dependencies dependencies, std::chrono::milliseconds answerWait = AnswerWait,
                       QObject* parent = nullptr);

    [[nodiscard]] QFuture<Lists> load() override;
    [[nodiscard]] QFuture<Lists> load(const QString& country) override;

private:
    // Whether the world's lists stand in for those a country lacks.
    enum class Missing { IsTheWorlds, IsEmpty };

    struct Waiting {
        QString country;
        std::shared_ptr<QPromise<void>> answered;
    };

    [[nodiscard]] QFuture<Lists> load(const QString& country, Missing missing);
    [[nodiscard]] QFuture<void> addonsAnswer(const QString& country);
    void releaseWaiting();
    [[nodiscard]] melometa::DailyLists blend(const Lists& fromMelometa, const QString& country, Missing missing) const;

    Dependencies m_deps;
    std::chrono::milliseconds m_answerWait;
    QList<Waiting> m_waiting;
};

} // namespace lmp::core::addon
