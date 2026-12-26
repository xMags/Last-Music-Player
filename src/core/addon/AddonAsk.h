#pragma once

#include "core/addon/AddonClient.h"
#include "core/async/Result.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::core::addon {

// Asks the addons one after the other until one has something, and gives the
// last one's answer when none has: NotFound when there is nobody to ask.
// Answers arrive on `context`'s thread; once it is gone, nobody is asked any
// more.
template <typename T>
[[nodiscard]] QFuture<Result<T>> askInOrder(QObject* context, QList<AddonConnection> addons,
                                            std::function<QFuture<Result<T>>(const AddonConnection&)> ask,
                                            std::function<bool(const T&)> hasSomething)
{
    if (addons.isEmpty()) {
        return QtFuture::makeReadyValueFuture(
            Result<T>(Failure::of(FailureKind::NotFound, QStringLiteral("no addon to ask"))));
    }
    const AddonConnection first = addons.takeFirst();
    return ask(first)
        .then(context,
              [context, addons, ask, hasSomething](const Result<T>& answer) {
                  const bool isGood = answer && hasSomething(answer.value());
                  return isGood || addons.isEmpty() ? QtFuture::makeReadyValueFuture(answer)
                                                    : askInOrder<T>(context, addons, ask, hasSomething);
              })
        .unwrap();
}

} // namespace lmp::core::addon
