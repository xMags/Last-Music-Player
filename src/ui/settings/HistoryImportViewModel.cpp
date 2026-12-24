#include "ui/settings/HistoryImportViewModel.h"

#include "core/account/HistoryImportService.h"

namespace lmp::ui {

HistoryImportViewModel::HistoryImportViewModel(core::account::HistoryImportService& service, QObject* parent)
    : QObject(parent)
    , m_service(service)
{
    connect(&m_service, &core::account::HistoryImportService::offerChanged, this,
            &HistoryImportViewModel::offeringChanged);
    connect(&m_service, &core::account::HistoryImportService::finished, this,
            [this](int imported, int skipped) { emit message(summary(imported, skipped)); });
    connect(&m_service, &core::account::HistoryImportService::paused, this, &HistoryImportViewModel::message);
}

bool HistoryImportViewModel::offering() const
{
    return m_service.offering();
}

void HistoryImportViewModel::accept()
{
    m_service.accept();
}

void HistoryImportViewModel::decline()
{
    m_service.decline();
}

QString HistoryImportViewModel::summary(int imported, int skipped)
{
    const QString first = tr("%n compatible track(s) queued for account history.", nullptr, imported);
    const QString second = tr("%n local or unresolved entries left on this PC.", nullptr, skipped);
    return first + QLatin1Char(' ') + second;
}

} // namespace lmp::ui
