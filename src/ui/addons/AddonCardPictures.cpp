#include "ui/addons/AddonCardPictures.h"

#include "ui/images/PlaceholderArtImageProvider.h"

#include <algorithm>
#include <array>

namespace lmp::ui {

namespace {

struct ObjectSet {
    const char* first;
    const char* large;
    const char* last;
};

// Things that play music.
constexpr std::array ObjectSets{
    ObjectSet{"compact-disc", "soul", "earbuds"},
    ObjectSet{"lo-fi", "jukebox", "smartphone"},
    ObjectSet{"earbuds", "hip-hop", "lo-fi"},
    ObjectSet{"smartphone", "reggae", "compact-disc"},
};

// The same on every run, which qHash does not promise.
[[nodiscard]] std::size_t preferredSet(const QString& addonId)
{
    return qChecksum(addonId.toUtf8()) % ObjectSets.size();
}

[[nodiscard]] QStringList sourcesOf(const ObjectSet& set)
{
    return {PlaceholderArtImageProvider::cutOutSource(QString::fromLatin1(set.first)),
            PlaceholderArtImageProvider::cutOutSource(QString::fromLatin1(set.large)),
            PlaceholderArtImageProvider::cutOutSource(QString::fromLatin1(set.last))};
}

} // namespace

QHash<QString, QStringList> addonCardPictures(QStringList addonIds)
{
    // The order of the list may change without a change of pictures.
    addonIds.sort();

    QHash<QString, QStringList> pictures;
    std::array<bool, ObjectSets.size()> isTaken{};
    for (const QString& id : std::as_const(addonIds)) {
        if (std::ranges::find(isTaken, false) == isTaken.end()) {
            isTaken.fill(false);
        }
        std::size_t set = preferredSet(id);
        while (isTaken[set]) {
            set = (set + 1) % ObjectSets.size();
        }
        isTaken[set] = true;
        pictures.insert(id, sourcesOf(ObjectSets[set]));
    }
    return pictures;
}

} // namespace lmp::ui
