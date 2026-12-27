#pragma once

#include <QString>
#include <QStringList>

namespace lmp::ui {

// The rules by which items without a picture of their own get one, read once from
// ":/placeholderart/artwork.json". The other clients use the same file, so an item looks
// the same everywhere: the order of its lists decides which item gets which picture.
class ArtworkList {
public:
    [[nodiscard]] static const ArtworkList& shared();

    // The covers of all the artwork gradients in turn, as many for each.
    [[nodiscard]] const QStringList& covers() const { return m_covers; }
    [[nodiscard]] const QStringList& artists() const { return m_artists; }

    // The cover of the item with this id, always the same one.
    [[nodiscard]] QString coverFor(const QString& id) const;
    // The portrait of an artist by name, however it is written, because each catalogue has
    // its own id for the same artist. Takes the name or the artwork id "artist:<name>".
    [[nodiscard]] QString artistFor(const QString& nameOrArtworkId) const;

private:
    ArtworkList();

    QStringList m_covers;
    QStringList m_artists;
};

} // namespace lmp::ui
