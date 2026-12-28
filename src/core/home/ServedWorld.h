#pragma once

#include "core/async/Result.h"
#include "core/melometa/DailyLists.h"

#include <QFuture>
#include <QString>

namespace lmp::core::catalog {
class CatalogService;
} // namespace lmp::core::catalog

namespace lmp::core::home {

// What an account server knows of other countries, for the pages behind Home's
// "Around the world": all of them with their artists, and the artists and
// songs of one. It has nothing of the world as a whole.
//
// GUI thread only.
class ServedWorld final : public melometa::DailyListsSource {
public:
    // `catalog` outlives this.
    explicit ServedWorld(catalog::CatalogService& catalog);

    // The countries.
    [[nodiscard]] QFuture<Result<melometa::DailyLists>> load() override;
    // One country's; the countries with an empty code.
    [[nodiscard]] QFuture<Result<melometa::DailyLists>> load(const QString& country) override;

private:
    catalog::CatalogService& m_catalog;
};

} // namespace lmp::core::home
