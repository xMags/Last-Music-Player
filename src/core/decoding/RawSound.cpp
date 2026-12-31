#include "core/decoding/RawSound.h"

#include <QFileInfo>
#include <QHash>

#include "core/text/CaseFold.h"

namespace lmp::core::decoding {

namespace {

// Music is stored the way a CD is, and the two laws come from telephones.
constexpr int DiscRateHz = 44100;
constexpr int PhoneRateHz = 8000;

QHash<QString, RawSound> makeKinds()
{
    QHash<QString, RawSound> kinds;
    for (const char* name : {"s8", "s16le", "s16be", "s24le", "s24be", "s32le", "s32be", "u8", "u16le", "u16be",
                             "u24le", "u24be", "u32le", "u32be", "f32le", "f32be", "f64le", "f64be"}) {
        kinds.insert(QLatin1Char('.') + QLatin1StringView(name), {name, DiscRateHz, 2});
    }
    kinds.insert(QStringLiteral(".pcm"), {"s16le", DiscRateHz, 2});
    for (const char* extension : {".al", ".alaw"}) {
        kinds.insert(QLatin1StringView(extension), {"alaw", PhoneRateHz, 1});
    }
    for (const char* extension : {".ul", ".ulaw", ".mulaw"}) {
        kinds.insert(QLatin1StringView(extension), {"mulaw", PhoneRateHz, 1});
    }
    return kinds;
}

const QHash<QString, RawSound>& kindsByExtension()
{
    static const QHash<QString, RawSound> kinds = makeKinds();
    return kinds;
}

} // namespace

const QStringList& rawExtensions()
{
    static const QStringList extensions = kindsByExtension().keys();
    return extensions;
}

std::optional<RawSound> rawSoundOf(const QString& filePath)
{
    const QString extension = foldCaseAscii(QStringLiteral(".") + QFileInfo(filePath).suffix());
    const auto kind = kindsByExtension().constFind(extension);
    return kind == kindsByExtension().constEnd() ? std::nullopt : std::optional(*kind);
}

} // namespace lmp::core::decoding
