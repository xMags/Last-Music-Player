// Decodes every file under a folder the way the player does, one line per file:
//
//   sound_files <folder> [<folder for the decoded sound>]
//
// Prints: file, "ok" or "failed", then the reason or codec, rate, channels,
// the length the file claims, the length that came out, the loudest sample,
// and how long opening and one jump took in milliseconds. With a second
// folder the first twenty seconds are written there as raw 32-bit floats.

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <optional>

#include "core/decoding/OwnFormats.h"
#include "core/decoding/SoundFile.h"

namespace {

using lmp::core::decoding::SoundBlock;
using lmp::core::decoding::SoundFile;

constexpr double LongestSeconds = 20.0;

[[nodiscard]] QString describe(const QString& path, const QString& soundPath)
{
    QElapsedTimer clock;
    clock.start();
    const auto opened = SoundFile::open(path);
    const qint64 openMs = clock.restart();
    if (!opened) {
        return QStringLiteral("failed\t") + opened.failure().detail;
    }
    SoundFile& file = *opened.value();
    QFile out(soundPath);
    const bool isWritten = !soundPath.isEmpty() && out.open(QIODevice::WriteOnly);

    double seconds = 0;
    float peak = 0;
    while (seconds < LongestSeconds) {
        const std::optional<SoundBlock> block = file.read();
        if (!block) {
            break;
        }
        const double frames = static_cast<double>(block->samples.size()) / file.channels();
        seconds = block->startSeconds + frames / file.sampleRateHz();
        for (const float sample : block->samples) {
            peak = std::max(peak, std::abs(sample));
        }
        if (isWritten) {
            out.write(reinterpret_cast<const char*>(block->samples.data()),
                      static_cast<qint64>(block->samples.size() * sizeof(float)));
        }
    }

    clock.restart();
    const bool canJump = file.seek(file.durationSeconds() / 2) && file.read().has_value();
    return QStringLiteral("ok\t%1\t%2\t%3\t%4\t%5\t%6\t%7\t%8\t%9")
        .arg(static_cast<int>(file.storedFormat().codec))
        .arg(file.sampleRateHz())
        .arg(file.channels())
        .arg(file.durationSeconds(), 0, 'f', 3)
        .arg(seconds, 0, 'f', 3)
        .arg(peak, 0, 'f', 4)
        .arg(openMs)
        .arg(clock.elapsed())
        .arg(canJump ? QStringLiteral("jumps") : QStringLiteral("no jump"))
        + (lmp::core::decoding::isOwnFormat(path) ? QString() : QStringLiteral("\tunlisted"));
}

} // namespace

int main(int argc, char* argv[])
{
    const QCoreApplication app(argc, argv);
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.size() < 2) {
        return 1;
    }
    QTextStream print(stdout);
    print.setEncoding(QStringConverter::Utf8);
    const QDir folder(arguments.at(1));
    QDirIterator files(folder.path(), QDir::Files, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString path = files.next();
        const QString name = folder.relativeFilePath(path);
        const QString soundPath = arguments.size() < 3
            ? QString()
            : QDir(arguments.at(2)).filePath(QString(name).replace(QLatin1Char('/'), QLatin1String("__")) + QStringLiteral(".f32"));
        print << name << '\t' << Qt::flush << describe(path, soundPath) << Qt::endl;
    }
    return 0;
}
