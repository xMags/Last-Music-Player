#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "ui/catalog/CatalogCardModel.h"
#include "ui/search/SearchRowModel.h"
#include "ui/search/SearchSuggester.h"

namespace lmp::core {
class RecentSearches;
class TrackActions;
} // namespace lmp::core

namespace lmp::ui {

class Navigator;
class SearchViewModel;
class TrackMenuController;

// The search box over Browse and the panel under it (`App.searchBox`): what was searched for
// lately while the box is empty, and suggestions while somebody types. Typing never touches
// the results behind the panel; Enter, or picking a suggested search, gives the words to
// SearchViewModel.
//
// GUI thread only.
class SearchBoxViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.searchBox")

    // What is in the box.
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
    // Only the library is looked through. Always so while nothing else can be.
    Q_PROPERTY(bool inLibrary READ inLibrary WRITE setInLibrary NOTIFY placeChanged FINAL)
    Q_PROPERTY(bool canLookOnline READ canLookOnline NOTIFY placeChanged FINAL)
    // "" (nothing to show), "recent", "looking", "found", "nothing" or "failed".
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    Q_PROPERTY(lmp::ui::SearchRowModel* rows READ rows CONSTANT FINAL)
    // The row that Enter picks; -1 for none.
    Q_PROPERTY(int current READ current NOTIFY currentChanged FINAL)

public:
    struct Parts {
        SearchSuggester& suggester;
        core::RecentSearches& recent;
        SearchViewModel& results;
        core::TrackActions& actions;
        TrackMenuController& trackMenu;
        Navigator& navigator;
    };

    // The pause in typing before somebody is asked.
    static constexpr int TypingDelayMs = 200;

    // Everything in `parts` outlives this.
    explicit SearchBoxViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString text() const { return m_text; }
    void setText(const QString& text);
    [[nodiscard]] bool inLibrary() const { return m_wantsLibrary || !canLookOnline(); }
    void setInLibrary(bool inLibrary);
    [[nodiscard]] bool canLookOnline() const { return m_parts.suggester.canLookOnline(); }
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] SearchRowModel* rows() { return &m_rows; }
    [[nodiscard]] int current() const { return m_current; }

    // Ctrl+K: the box takes the caret, with its text selected.
    Q_INVOKABLE void requestFocus() { emit focusRequested(); }
    // Up and Down: from the last row to none, and from there to the first.
    Q_INVOKABLE void moveCurrent(int step);
    // Enter: the current row, or a search for the text.
    Q_INVOKABLE void submit();
    // Searches for words, plays a song, opens anything else.
    Q_INVOKABLE void open(int row);
    // Takes a row of the recent searches off the list, or all of them.
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void clearRecent();
    // The panel opens, for what is in the box.
    Q_INVOKABLE void enter() { refresh(); }
    // The panel has closed: the box shows again what the results are of, and nobody is asked.
    Q_INVOKABLE void leave();

    // For a row's menu. True for a song, whose menu is then in App.trackMenu.
    Q_INVOKABLE bool prepareSongMenu(int row);
    // The one card of something found online, null for anything else. The next call replaces it.
    Q_INVOKABLE lmp::ui::CatalogCardModel* onlineCard(int row);
    // What names a page of the library: "kind", "key" and "title".
    Q_INVOKABLE QVariantMap libraryPage(int row) const;

    // Another source is in use: its recent searches, and nothing of the last one's.
    void reloadForSource();

signals:
    void textChanged();
    void placeChanged();
    void stateChanged();
    void currentChanged();
    void focusRequested();
    // A row or Enter did something: the panel closes.
    void picked();

private:
    void refresh();
    void showRecent();
    void look();
    void take(const SearchSuggester::Answer& answer);
    void setState(const QString& state);
    void setCurrent(int row);

    Parts m_parts;
    QTimer m_typing;
    SearchRowModel m_rows;
    // Owned here, not by the page it is handed to.
    CatalogCardModel m_menuCard{this};
    QString m_text;
    QString m_state;
    int m_current = -1;
    bool m_wantsLibrary = false;
};

} // namespace lmp::ui
