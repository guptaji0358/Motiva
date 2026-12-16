#include "workspace/organization/IconInteractionBridge.h"
#include "workspace/ShellPort.h"
#include "workspace/ShellStateReconciler.h"
#include "workspace/WorkspaceModel.h"

#include <QtTest>

#include <string>
#include <vector>

using namespace motiva::workspace;
using namespace motiva::workspace::organization;

// Fake shell port. It returns scripted snapshots and counts every call, so the tests can assert that
// the bridge's input path never reaches a write. The bridge itself takes snapshots only; the port is
// used here to produce the snapshots and to prove that no write happened.
class FakeShellPort final : public IShellPort {
public:
    std::vector<ShellItemSnapshot> script;
    int snapshotCalls = 0;
    int readCalls = 0;
    int writeCalls = 0;

    ShellCallResult snapshot(std::vector<ShellItemSnapshot>& out) override
    {
        ++snapshotCalls;
        out = script;
        return ShellCallResult{};
    }
    ShellCallResult readPosition(const std::string&, ShellPoint&, bool& known) override
    {
        ++readCalls;
        known = false;
        return ShellCallResult{};
    }
    ShellCallResult writePosition(const std::string&, ShellPoint) override
    {
        ++writeCalls;
        return ShellCallResult{};
    }
    bool autoArrangeEnabled() override { return false; }
    bool alignToGridEnabled() override { return false; }
    DesktopMetrics desktopMetrics() override { return DesktopMetrics{}; }
};

// Unit tests for M04-T07 IconInteractionBridge. Pure logic: no Qt GUI, no Win32, no shell writes.
// Snapshots are the test inputs. Config: origin (100, 50), scale 1, bounds (0,0)-(1000,1000),
// so workspace (x, y) is shell (x + 100, y + 50).
class WorkspaceInteractionTests : public QObject {
    Q_OBJECT

private:
    static WorkspaceConfig config()
    {
        WorkspaceConfig c;
        c.origin = ShellPoint{100, 50};
        c.scale = 1.0;
        c.bounds = WorkspaceBounds{0, 0, 1000, 1000};
        return c;
    }

    static ShellItemSnapshot item(const std::string& key, int x, int y)
    {
        ShellItemSnapshot s;
        s.key = key;
        s.position = ShellPoint{x, y};
        s.positionKnown = true;
        return s;
    }

    // Model with one known item "a.lnk" at workspace (10, 20) = shell (110, 70).
    struct Fixture {
        WorkspaceModel model{config()};
        ItemId aId = 0;
        Fixture()
        {
            model.addItem("a.lnk", WorkspacePoint{10, 20}, aId);
        }
    };

private slots:
    // A moved known item produces exactly one placed update, with the converted workspace position.
    void movedKnownItemOneUpdate()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);
        FakeShellPort port;

        port.script = {item("a.lnk", 110, 70)};
        std::vector<ShellItemSnapshot> snap;
        port.snapshot(snap);
        QCOMPARE(bridge.observe(snap).placed.size(), std::size_t(0));

        port.script = {item("a.lnk", 150, 70)};
        port.snapshot(snap);
        InteractionResult moved = bridge.observe(snap);
        QCOMPARE(moved.placed.size(), std::size_t(1));
        QCOMPARE(moved.placed[0].id, f.aId);
        QCOMPARE(moved.placed[0].position.x, 50);
        QCOMPARE(moved.placed[0].position.y, 20);
        QCOMPARE(moved.unknown.size(), std::size_t(0));
    }

    // An unchanged item produces no update, on the first sighting or on later ones.
    void unchangedItemNoUpdate()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);
        const std::vector<ShellItemSnapshot> snap = {item("a.lnk", 110, 70)};

        QCOMPARE(bridge.observe(snap).placed.size(), std::size_t(0));
        QCOMPARE(bridge.observe(snap).placed.size(), std::size_t(0));
        QCOMPARE(bridge.observe(snap).placed.size(), std::size_t(0));
    }

    // A move that returns to the model's own position produces no update.
    void movedBackToModelPositionNoUpdate()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);

        QCOMPARE(bridge.observe({item("a.lnk", 110, 70)}).placed.size(), std::size_t(0));
        QCOMPARE(bridge.observe({item("a.lnk", 300, 300)}).placed.size(), std::size_t(1));
        // Back at the model's position: changed from the last observation, but equal to the model.
        QCOMPARE(bridge.observe({item("a.lnk", 110, 70)}).placed.size(), std::size_t(0));
    }

    // A shell item the model does not know is reported, is not added, and is reported once per change.
    void unknownItemReportedNotAdded()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);
        const std::size_t before = f.model.itemCount();

        InteractionResult r1 = bridge.observe({item("z.lnk", 5, 5), item("a.lnk", 110, 70)});
        QCOMPARE(r1.unknown.size(), std::size_t(1));
        QCOMPARE(r1.unknown[0].key, std::string("z.lnk"));
        QCOMPARE(r1.unknown[0].observed.x, 5);
        QCOMPARE(r1.placed.size(), std::size_t(0));
        QCOMPARE(f.model.itemCount(), before);
        QVERIFY(!f.model.hasItem(f.aId + 1));

        // Same position again: not reported a second time.
        InteractionResult r2 = bridge.observe({item("z.lnk", 5, 5)});
        QCOMPARE(r2.unknown.size(), std::size_t(0));

        // Moved: reported again, still not added.
        InteractionResult r3 = bridge.observe({item("z.lnk", 9, 9)});
        QCOMPARE(r3.unknown.size(), std::size_t(1));
        QCOMPARE(f.model.itemCount(), before);
    }

    // A known item that leaves the shell is not an update and does not remove the model item.
    void missingFromShellIsNotRemoved()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);

        bridge.observe({item("a.lnk", 110, 70)});
        InteractionResult r = bridge.observe({});
        QCOMPARE(r.placed.size(), std::size_t(0));
        QVERIFY(f.model.hasItem(f.aId));
    }

    // A target outside the configured bounds is clamped by the model's engine before it is reported.
    void updateIsClampedToBounds()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);

        bridge.observe({item("a.lnk", 110, 70)});
        InteractionResult r = bridge.observe({item("a.lnk", -5000, 9000)});
        QCOMPARE(r.placed.size(), std::size_t(1));
        QCOMPARE(r.placed[0].position.x, 0);
        QCOMPARE(r.placed[0].position.y, 1000);
    }

    // Snapshot items with no key, no known position, or a duplicate key are counted and skipped.
    void skippedItemsAreCounted()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);

        ShellItemSnapshot noKey = item("", 1, 1);
        ShellItemSnapshot noPos = item("a.lnk", 0, 0);
        noPos.positionKnown = false;

        InteractionResult r = bridge.observe({noKey, noPos, item("a.lnk", 110, 70), item("a.lnk", 400, 400)});
        QCOMPARE(r.skippedNoKey, std::size_t(1));
        QCOMPARE(r.skippedNoPosition, std::size_t(1));
        QCOMPARE(r.skippedDuplicate, std::size_t(1));
        QCOMPARE(r.placed.size(), std::size_t(0));
    }

    // reset() forgets the last observations, so the next sighting is compared with the model again.
    void resetForgetsLastObservations()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);

        QCOMPARE(bridge.observe({item("a.lnk", 300, 300)}).placed.size(), std::size_t(1));
        QCOMPARE(bridge.trackedKeyCount(), std::size_t(1));

        bridge.reset();
        QCOMPARE(bridge.trackedKeyCount(), std::size_t(0));
        // Still at (300, 300): after reset the model (110, 70) is the reference, so it is reported again.
        QCOMPARE(bridge.observe({item("a.lnk", 300, 300)}).placed.size(), std::size_t(1));
    }

    // The bridge has no write path. The fake port counts every call; after several observations the
    // counts must be zero for reads and writes, and the snapshot source is the only port call.
    void bridgeNeverCallsWriteInterface()
    {
        Fixture f;
        IconInteractionBridge bridge(f.model);
        FakeShellPort port;

        port.script = {item("a.lnk", 110, 70), item("z.lnk", 5, 5)};
        for (int step = 0; step < 3; ++step) {
            std::vector<ShellItemSnapshot> snap;
            QCOMPARE(port.snapshot(snap).status, ShellStatus::Ok);
            bridge.observe(snap);

            port.script[0].position = ShellPoint{110 + 10 * (step + 1), 70};
            port.script[1].position = ShellPoint{5 + step, 5};
        }

        QCOMPARE(port.snapshotCalls, 3);
        QCOMPARE(port.writeCalls, 0);
        QCOMPARE(port.readCalls, 0);
    }
};

QTEST_APPLESS_MAIN(WorkspaceInteractionTests)
#include "WorkspaceInteractionTests.moc"
