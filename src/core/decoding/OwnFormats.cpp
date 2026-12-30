#include "core/decoding/OwnFormats.h"

#include <QFileInfo>

#include "core/text/CaseFold.h"

namespace lmp::core::decoding {

const QStringList& ownExtensions()
{
    static const QStringList extensions = QStringLiteral(
        // Lossless.
        ".aif,.aiff,.aifc,.ape,.wv,.tta,.tak,.shn,.caf,.w64,.au,.osq,.bonk,.rka,"
        // Direct Stream Digital.
        ".dsf,.dff,"
        // Discs and films.
        ".ac3,.eac3,.ec3,.dts,.dtshd,.thd,.truehd,.mlp,"
        // Compressed.
        ".mpc,.mp+,.mpp,.mp1,.mp2,.mka,.m4b,.oga,.spx,.weba,.qoa,.ra,.oma,.aa3,.at3,.vqf,"
        // Speech.
        ".amr,.awb,.gsm,.qcp,.voc,"
        // Games.
        ".adx,.hca,.brstm,.bfstm,.xwma")
                                              .split(QLatin1Char(','));
    return extensions;
}

bool isOwnFormat(const QString& filePath)
{
    return ownExtensions().contains(foldCaseAscii(QStringLiteral(".") + QFileInfo(filePath).suffix()));
}

} // namespace lmp::core::decoding
