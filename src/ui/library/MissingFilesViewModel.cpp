#include "ui/library/MissingFilesViewModel.h"

#include "core/library/MissingFiles.h"

namespace lmp::ui {

MissingFilesViewModel::MissingFilesViewModel(core::MissingFiles& files, QObject* parent)
    : QObject(parent)
    , m_files(files)
{
    connect(&m_files, &core::MissingFiles::changed, this, [this]() {
        ++m_revision;
        emit changed();
    });
}

QString MissingFilesViewModel::reason() const
{
    return tr("File is missing");
}

bool MissingFilesViewModel::contains(const QString& sourceKey) const
{
    return m_files.contains(sourceKey);
}

} // namespace lmp::ui
