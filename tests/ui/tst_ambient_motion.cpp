#include <QEasingCurve>
#include <QSignalSpy>
#include <QTest>
#include <QThread>

#include "ui/motion/AmbientBounce.h"
#include "ui/motion/AmbientPhase.h"
#include "ui/theme/Motion.h"

#include <chrono>
#include <cmath>
#include <cstdlib>

using lmp::ui::AmbientBounce;
using lmp::ui::AmbientPhase;

namespace {

constexpr qint64 NsPerMs = 1000000;

// A clock the test moves by hand, in milliseconds.
struct ManualClock {
    qint64 ms = 0;

    void attach(AmbientPhase& phase)
    {
        phase.setClock([this]() { return ms * NsPerMs; });
    }
};

} // namespace

// The clock of the endless ambient motions, and what the bouncing bars show
// at each moment.
class AmbientMotionTest : public QObject {
    Q_OBJECT

private slots:
    void theTimerRunsOnlyWhileRunningWithAPeriod()
    {
        AmbientPhase phase;
        QVERIFY(!phase.stepping());
        phase.setRunning(true);
        // No period yet: nothing to step.
        QVERIFY(!phase.stepping());
        QVERIFY(!phase.active());
        phase.setPeriod(1000);
        QVERIFY(phase.stepping());
        QVERIFY(phase.active());
        phase.setRunning(false);
        QVERIFY(!phase.stepping());
        QVERIFY(!phase.active());
    }

    void thePhaseFollowsElapsedTimeAndWraps()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        phase.setPeriod(1000);
        phase.setRunning(true);
        QSignalSpy changes(&phase, &AmbientPhase::phaseChanged);

        clock.ms = 250;
        phase.step();
        QCOMPARE(phase.phase(), 0.25);
        // A late step lands where real time says, not one step further.
        clock.ms = 1100;
        phase.step();
        QCOMPARE(phase.elapsed(), 1100.0);
        QVERIFY(std::abs(phase.phase() - 0.1) < 1e-9);
        QCOMPARE(changes.count(), 2);
        // Without time passing nothing changes.
        phase.step();
        QCOMPARE(changes.count(), 2);
    }

    void aStoppedPhaseHoldsAndNoStepMovesIt()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        phase.setPeriod(1000);
        phase.setRunning(true);
        clock.ms = 400;
        phase.step();
        phase.setRunning(false);
        clock.ms = 900;
        phase.step();
        QCOMPARE(phase.phase(), 0.4);
    }

    void aRestartBeginsAtZero()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        phase.setPeriod(1000);
        phase.setRunning(true);
        clock.ms = 400;
        phase.step();
        phase.setRunning(false);

        // The reset is announced before the start, while still inactive.
        bool activeAtReset = true;
        connect(&phase, &AmbientPhase::phaseChanged, this, [&phase, &activeAtReset]() {
            activeAtReset = phase.active();
        });
        clock.ms = 5000;
        phase.setRunning(true);
        QVERIFY(!activeAtReset);
        QCOMPARE(phase.phase(), 0.0);
        clock.ms = 5100;
        phase.step();
        QCOMPARE(phase.phase(), 0.1);
    }

    void aResumingPhaseGoesOnWhereItStopped()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        phase.setResume(true);
        phase.setPeriod(1000);
        phase.setRunning(true);
        clock.ms = 400;
        phase.step();
        phase.setRunning(false);
        // The pause does not count.
        clock.ms = 7000;
        phase.setRunning(true);
        QCOMPARE(phase.phase(), 0.4);
        clock.ms = 7300;
        phase.step();
        QVERIFY(std::abs(phase.phase() - 0.7) < 1e-9);
    }

    void aHeldPhaseFreezesAndGoesOnWhereItWasHeld()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        phase.setPeriod(1000);
        phase.setRunning(true);
        clock.ms = 300;
        phase.step();

        QSignalSpy activeChanges(&phase, &AmbientPhase::activeChanged);
        phase.setHeld(true);
        // Still under way, but nothing steps it.
        QVERIFY(phase.active());
        QVERIFY(!phase.stepping());
        clock.ms = 5000;
        phase.step();
        QCOMPARE(phase.phase(), 0.3);

        // Released, it neither restarts nor jumps by the held time, even
        // without `resume`.
        phase.setHeld(false);
        QVERIFY(phase.stepping());
        QCOMPARE(phase.phase(), 0.3);
        clock.ms = 5200;
        phase.step();
        QVERIFY(std::abs(phase.phase() - 0.5) < 1e-9);
        QCOMPARE(activeChanges.count(), 0);
    }

    void aPhaseStartedWhileHeldWaitsForTheRelease()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        phase.setPeriod(1000);
        phase.setHeld(true);
        phase.setRunning(true);
        QVERIFY(phase.active());
        QVERIFY(!phase.stepping());
        clock.ms = 800;
        phase.setHeld(false);
        QCOMPARE(phase.phase(), 0.0);
        clock.ms = 900;
        phase.step();
        QVERIFY(std::abs(phase.phase() - 0.1) < 1e-9);
        // Stopping while held still stops.
        phase.setHeld(true);
        phase.setRunning(false);
        QVERIFY(!phase.active());
        phase.setHeld(false);
        QVERIFY(!phase.stepping());
    }

    void aSlowerStepKeepsThePace()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        QCOMPARE(phase.stepInterval(), AmbientPhase::StepIntervalMs);
        phase.setPeriod(1000);
        phase.setRunning(true);
        QSignalSpy changes(&phase, &AmbientPhase::stepIntervalChanged);
        phase.setStepInterval(32);
        QCOMPARE(phase.stepInterval(), 32);
        QCOMPARE(changes.count(), 1);
        QVERIFY(phase.stepping());
        // Fewer steps, same time: each lands where real time says.
        clock.ms = 660;
        phase.step();
        QVERIFY(std::abs(phase.phase() - 0.66) < 1e-9);
        // No interval below a millisecond.
        phase.setStepInterval(0);
        QCOMPARE(phase.stepInterval(), 1);
    }

    void motionsStartedApartStepTogether()
    {
        // Each next step lands on the shared grid of the steady clock (a
        // whole multiple of its interval), whenever the motion started, so
        // motions started apart step in the same frames.
        const auto onGrid = [](const AmbientPhase& phase) {
            const qint64 nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::steady_clock::now().time_since_epoch())
                                     .count();
            const qint64 off = (nowMs + phase.nextStepInMs()) % phase.stepInterval();
            return off <= 1 || off >= phase.stepInterval() - 1;
        };
        AmbientPhase first;
        first.setPeriod(1000);
        first.setRunning(true);
        QVERIFY(onGrid(first));
        QThread::msleep(7);
        AmbientPhase second;
        second.setPeriod(1000);
        second.setStepInterval(2 * AmbientPhase::StepIntervalMs);
        second.setRunning(true);
        QVERIFY(onGrid(second));
        // Released from a hold, it rejoins the grid.
        QThread::msleep(5);
        second.setHeld(true);
        second.setHeld(false);
        QVERIFY(onGrid(second));
    }

    void theMotionsHoldWhileDraggedOrBehindAnotherWindow()
    {
        lmp::ui::Motion motion;
        QSignalSpy changes(&motion, &lmp::ui::Motion::ambientHeldChanged);
        QVERIFY(!motion.ambientHeld());
        motion.setWindowMoving(true);
        QVERIFY(motion.ambientHeld());
        // Still held: one reason is enough, and no change is announced.
        motion.setWindowActive(false);
        QVERIFY(motion.ambientHeld());
        motion.setWindowMoving(false);
        QVERIFY(motion.ambientHeld());
        QCOMPARE(changes.count(), 1);
        motion.setWindowActive(true);
        QVERIFY(!motion.ambientHeld());
        QCOMPARE(changes.count(), 2);
    }

    void aBounceHoldsDuringItsDelayThenGoesUpAndDown()
    {
        ManualClock clock;
        AmbientPhase phase;
        clock.attach(phase);
        phase.setPeriod(900);
        AmbientBounce bounce;
        bounce.setClock(&phase);
        bounce.setDelay(200);
        bounce.setHalfPeriod(450);
        bounce.setFrom(0.4);
        bounce.setTo(1);
        const QEasingCurve quad(QEasingCurve::InOutQuad);
        bounce.setEasing(quad);
        QVERIFY(bounce.holding());

        phase.setRunning(true);
        QVERIFY(bounce.holding());
        clock.ms = 199;
        phase.step();
        QVERIFY(bounce.holding());

        QSignalSpy values(&bounce, &AmbientBounce::valueChanged);
        clock.ms = 200;
        phase.step();
        QVERIFY(!bounce.holding());
        QCOMPARE(bounce.value(), 0.4);
        QCOMPARE(values.count(), 1);

        clock.ms = 200 + 225;
        phase.step();
        QCOMPARE(bounce.value(), 0.4 + 0.6 * quad.valueForProgress(0.5));
        clock.ms = 200 + 450;
        phase.step();
        QCOMPARE(bounce.value(), 1.0);
        clock.ms = 200 + 450 + 100;
        phase.step();
        QCOMPARE(bounce.value(), 1.0 - 0.6 * quad.valueForProgress(100.0 / 450));
        // The next bounce, a whole loop later.
        clock.ms = 200 + 900 + 100;
        phase.step();
        QCOMPARE(bounce.value(), 0.4 + 0.6 * quad.valueForProgress(100.0 / 450));

        phase.setRunning(false);
        QVERIFY(bounce.holding());
    }

    void aBounceWithoutDelayStartsAtItsFirstValue()
    {
        AmbientPhase phase;
        phase.setPeriod(900);
        AmbientBounce bounce;
        bounce.setClock(&phase);
        bounce.setHalfPeriod(450);
        bounce.setFrom(1);
        bounce.setTo(0.7);
        QSignalSpy values(&bounce, &AmbientBounce::valueChanged);
        phase.setRunning(true);
        QVERIFY(!bounce.holding());
        QCOMPARE(bounce.value(), 1.0);
        // Announced although the number did not change from its default.
        QCOMPARE(values.count(), 1);
    }
};

QTEST_GUILESS_MAIN(AmbientMotionTest)
#include "tst_ambient_motion.moc"
