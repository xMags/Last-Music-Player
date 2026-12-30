#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointF>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <algorithm>
#include <chrono>

namespace lmp::ui {

// The mouse gesture of the Up Next rows, one per list: a press that does not
// move is a tap (the row plays); a press held for HoldDelay, or one that
// moves SlopPixels mostly up or down, lifts the row, which then follows the
// pointer until release drops it into the slot under the pointer. Near the
// list's top or bottom edge (AutoScrollEdge) the list scrolls by
// AutoScrollStep each frame while lifted.
//
// A press that moves SlopPixels mostly to the left, straight away or once
// held and lifted but before it has been carried up or down, swipes the row
// instead: it follows the pointer sideways (never right of its place), and a
// release at least swipeThreshold to the left removes it (swiped); an
// earlier release lets it slide back. A start mostly to the right ends the
// gesture with nothing done.
//
// Rows stand rowHeight apart. Above the row `gapRow` there may be a gap of
// gapHeight (a heading between two parts of the list); -1 for none.
//
// Positions are in the list content's coordinates (they do not change while
// the list scrolls), the viewport position in the list's own. Lives
// on the GUI thread; its timer is a child.
class QueueRowDrag : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(qreal rowHeight READ rowHeight WRITE setRowHeight NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int rowCount READ rowCount WRITE setRowCount NOTIFY layoutChanged FINAL)
    Q_PROPERTY(int gapRow READ gapRow WRITE setGapRow NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal gapHeight READ gapHeight WRITE setGapHeight NOTIFY layoutChanged FINAL)
    Q_PROPERTY(qreal viewportHeight READ viewportHeight WRITE setViewportHeight NOTIFY layoutChanged FINAL)
    Q_PROPERTY(bool dragging READ dragging NOTIFY dragChanged FINAL)
    // The lifted row and the slot it would land in; -1 while nothing is lifted.
    Q_PROPERTY(int liftedRow READ liftedRow NOTIFY dragChanged FINAL)
    Q_PROPERTY(int targetRow READ targetRow NOTIFY dragChanged FINAL)
    // How far the lifted row has been carried from its place.
    Q_PROPERTY(qreal liftOffset READ liftOffset NOTIFY dragChanged FINAL)
    // The scroll step each frame while lifted: negative up, 0 for none.
    Q_PROPERTY(int scrollStep READ scrollStep NOTIFY dragChanged FINAL)
    // How far left a swipe must go to remove the row; set from the row width.
    Q_PROPERTY(qreal swipeThreshold READ swipeThreshold WRITE setSwipeThreshold NOTIFY layoutChanged FINAL)
    Q_PROPERTY(bool swiping READ swiping NOTIFY dragChanged FINAL)
    // The swiped row, -1 while none.
    Q_PROPERTY(int swipedRow READ swipedRow NOTIFY dragChanged FINAL)
    // How far the swiped row has moved: 0 or negative (left).
    Q_PROPERTY(qreal swipeOffset READ swipeOffset NOTIFY dragChanged FINAL)
    // A release now would remove the row.
    Q_PROPERTY(bool swipeArmed READ swipeArmed NOTIFY dragChanged FINAL)

public:
    static constexpr qreal SlopPixels = 8;
    static constexpr qreal AutoScrollEdge = 36;
    static constexpr int AutoScrollStep = 8;
    static constexpr std::chrono::milliseconds HoldDelay{220};

    struct Gap {
        int row = -1;
        qreal height = 0;
    };

    explicit QueueRowDrag(QObject* parent = nullptr);

    [[nodiscard]] qreal rowHeight() const { return m_rowHeight; }
    void setRowHeight(qreal height);
    [[nodiscard]] int rowCount() const { return m_rowCount; }
    void setRowCount(int count);
    [[nodiscard]] int gapRow() const { return m_gap.row; }
    void setGapRow(int row);
    [[nodiscard]] qreal gapHeight() const { return m_gap.height; }
    void setGapHeight(qreal height);
    [[nodiscard]] qreal viewportHeight() const { return m_viewportHeight; }
    void setViewportHeight(qreal height);
    [[nodiscard]] bool dragging() const { return m_mode == Mode::Dragging; }
    [[nodiscard]] int liftedRow() const { return dragging() ? m_row : -1; }
    [[nodiscard]] int targetRow() const { return dragging() ? m_target : -1; }
    [[nodiscard]] qreal liftOffset() const { return dragging() ? m_pointerY - m_startY : 0; }
    [[nodiscard]] int scrollStep() const;
    [[nodiscard]] qreal swipeThreshold() const { return m_swipeThreshold; }
    void setSwipeThreshold(qreal threshold);
    [[nodiscard]] bool swiping() const { return m_mode == Mode::Swiping; }
    [[nodiscard]] int swipedRow() const { return swiping() ? m_row : -1; }
    [[nodiscard]] qreal swipeOffset() const { return swiping() ? std::min<qreal>(0, m_pointerX - m_startX) : 0; }
    [[nodiscard]] bool swipeArmed() const { return swiping() && -swipeOffset() >= m_swipeThreshold; }

    // A left press on `row` (its model key, and its top in the content,
    // without the gap) at
    // `point`; `viewportY` is the same point in the list's own coordinates.
    Q_INVOKABLE void press(int row, const QString& rowKey, qreal rowTop, QPointF point, qreal viewportY);
    Q_INVOKABLE void move(QPointF point, qreal viewportY);
    // Ends the gesture: reports a tap, a drop (only when the row moved) or a
    // swipe past the threshold.
    Q_INVOKABLE void release();
    Q_INVOKABLE void cancel();
    // One auto-scroll frame: the list's next contentY, kept within
    // [minimum, maximum]; the lifted row and its slot follow the scroll.
    Q_INVOKABLE qreal scrolledContentY(qreal contentY, qreal minimum, qreal maximum);

    // The slot a row lifted from `from` lands in with the pointer at `y`:
    // before the first other row whose middle is below the pointer, else the
    // last slot. Rows start at 0.
    [[nodiscard]] static int dropSlot(int from, qreal y, qreal rowHeight, int rowCount, Gap gap);

signals:
    void layoutChanged();
    void dragChanged();
    // `rowKey` is the key the row had when pressed.
    void tapped(int row, const QString& rowKey);
    void dropped(int from, int to, const QString& rowKey);
    void swiped(int row, const QString& rowKey);

private:
    enum class Mode { Idle, Pressing, Dragging, Swiping };

    void startDrag();
    void startSwipe();
    void updateTarget();
    void reset();

    QTimer m_hold;
    // When the last tap was reported: the second press of a double click is
    // not a second tap (the first may already have changed the rows).
    QElapsedTimer m_lastTap;
    Mode m_mode = Mode::Idle;
    qreal m_rowHeight = 0;
    int m_rowCount = 0;
    Gap m_gap;
    qreal m_viewportHeight = 0;
    int m_row = -1;
    QString m_key;
    int m_target = -1;
    // Where rows start in the content: the pressed row's top less its rows.
    qreal m_origin = 0;
    qreal m_swipeThreshold = 96;
    qreal m_startX = 0;
    qreal m_startY = 0;
    qreal m_pointerX = 0;
    qreal m_pointerY = 0;
    qreal m_viewportY = 0;
    // The lifted row travelled far enough to count as a drag, not a hold.
    bool m_moved = false;
};

} // namespace lmp::ui
