#pragma once

#include <QString>
#include <QtGlobal>

namespace lmp::core::radiometa {

// A station as Radio Browser lists it, a public directory that anyone can add
// to. Nothing in it can be trusted.
struct StationEntry {
    QString id;
    QString name;
    QString address;
    QString codec;
    QString pictureUrl;
    QString countryCode;
    // Both with commas between them.
    QString languages;
    QString tags;
    // Sent as many small files (HLS).
    bool isInPieces = false;
    // How often it was listened to on one day.
    int clicks = 0;
};

} // namespace lmp::core::radiometa
