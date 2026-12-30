#pragma once

#include <QFuture>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <functional>

#include "core/async/Result.h"
#include "core/lyrics/Pronunciation.h"
#include "ui/menus/MenuItemListModel.h"

namespace lmp::core {
class PlayerController;
class SettingsStore;
struct Track;
} // namespace lmp::core

namespace lmp::ui {

class LyricsViewModel;

// What stands with the lyrics in the side panel (`App.lyricsNotes`): who wrote
// the song, and below each line how it is said, when the user wants that and
// the lyrics are in a script that can be read. Works only while `shown`, so
// that nobody is asked about a song whose lyrics are not looked at.
//
// Lives on the GUI thread; answers for a song no longer playing are dropped.
class LyricsNotesViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.lyricsNotes")

    Q_PROPERTY(bool shown READ shown WRITE setShown NOTIFY shownChanged FINAL)
    // "Name, Name"; empty while unknown.
    Q_PROPERTY(QString writers READ writers NOTIFY writersChanged FINAL)
    // Whether these lyrics can be read in Latin letters.
    Q_PROPERTY(bool canPronounce READ canPronounce NOTIFY linesChanged FINAL)
    Q_PROPERTY(bool pronounces READ pronounces NOTIFY linesChanged FINAL)
    // The lyrics' lines, timed or not, and how each is said; the second is
    // empty while that is off, and until it is worked out.
    Q_PROPERTY(QStringList lines READ lines NOTIFY linesChanged FINAL)
    Q_PROPERTY(QStringList spokenLines READ spokenLines NOTIFY linesChanged FINAL)
    Q_PROPERTY(lmp::ui::MenuItemListModel* menu READ menu CONSTANT FINAL)

public:
    using Writers = core::Result<QStringList>;
    // Asks who wrote a song; nobody for one that may not be asked about.
    using FindWriters = std::function<QFuture<Writers>(const core::Track&)>;

    struct Parts {
        core::PlayerController& player;
        LyricsViewModel& lyrics;
        core::SettingsStore& settings;
        core::lyrics::Pronunciation pronunciation;
        FindWriters findWriters;
    };

    // Everything in `parts` outlives the view model.
    explicit LyricsNotesViewModel(const Parts& parts, QObject* parent = nullptr);

    [[nodiscard]] bool shown() const { return m_shown; }
    void setShown(bool shown);
    [[nodiscard]] QString writers() const { return m_writers; }
    [[nodiscard]] bool canPronounce() const { return m_canPronounce; }
    [[nodiscard]] bool pronounces() const { return m_wantsPronunciation && m_canPronounce; }
    [[nodiscard]] QStringList lines() const { return m_lines; }
    [[nodiscard]] QStringList spokenLines() const { return m_spokenLines; }
    [[nodiscard]] MenuItemListModel* menu() { return &m_menu; }

    // Fills the menu before it opens.
    Q_INVOKABLE void prepareMenu();
    Q_INVOKABLE void choose(const QString& id);

signals:
    void shownChanged();
    void writersChanged();
    void linesChanged();

private:
    void refresh();
    void readLines();
    void pronounce();
    void askForWriters();
    void setWriters(const QString& writers);

    core::PlayerController& m_player;
    LyricsViewModel& m_lyrics;
    core::SettingsStore& m_settings;
    core::lyrics::Pronunciation m_pronunciation;
    FindWriters m_findWriters;

    bool m_shown = false;
    bool m_wantsPronunciation = false;
    bool m_canPronounce = false;
    QStringList m_lines;
    QStringList m_spokenLines;
    std::uint64_t m_linesRequest = 0;

    // The song the writers were asked for.
    QString m_songKey;
    QString m_writers;
    std::uint64_t m_writersRequest = 0;
    MenuItemListModel m_menu;
};

} // namespace lmp::ui
