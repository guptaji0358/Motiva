// M05-T04: pure tests for WorkspaceVisualCoordinator. Fake sinks record calls; scenes are plain
// data. No Qt GUI, no Win32, no wallpaper code.

#include <QtTest/QtTest>

#include "workspace/ambient/NullAmbientSceneSink.h"
#include "workspace/ambient/WorkspaceVisualCoordinator.h"

#include <string>
#include <vector>

using namespace motiva::workspace::ambient;

namespace {

class CountingSink final : public IAmbientSceneSink {
public:
    void setScene(const AmbientScene& scene) override
    {
        ++setCalls;
        lastSetId = scene.monitorId;
        ids.push_back(scene.monitorId);
    }
    void removeScene(const std::string& monitorId) override
    {
        ++removeCalls;
        lastRemovedId = monitorId;
    }

    int setCalls = 0;
    int removeCalls = 0;
    std::string lastSetId;
    std::string lastRemovedId;
    std::vector<std::string> ids; // every setScene monitor ID, in call order
};

AmbientScene sceneFor(const std::string& id)
{
    AmbientScene s;
    s.monitorId = id;
    s.widthPx = 1920;
    s.heightPx = 1080;
    s.hasViewport = true;
    return s;
}

} // namespace

class WorkspaceVisualCoordinatorTests : public QObject {
    Q_OBJECT

private slots:
    void noSinkBoundMakesNoCalls();
    void nullSinkBoundMatchesNoSink();
    void routesEachSceneToItsMonitor();
    void routingIgnoresListOrder();
    void unmatchedMonitorIsSkipped();
    void unboundSinkGetsNoFurtherCalls();
    void matchingIsExactAndCaseSensitive();
    void rebindingReplacesSink();
    void nullSinkBindingIsUnbinding();
    void monitorLeavingListGetsRemoveSceneOnce();
    void removeSceneNotSentForUnboundMonitor();
    void duplicateSceneInOnePassDeliveredOnce();
    void repeatedPassesReplaceNotDuplicate();
    void emptyPassRemovesEveryPreviouslyDeliveredMonitor();
};

void WorkspaceVisualCoordinatorTests::noSinkBoundMakesNoCalls()
{
    WorkspaceVisualCoordinator c;
    const auto r = c.deliver({sceneFor("A"), sceneFor("B")});
    QCOMPARE(r.delivered, 0);
    QCOMPARE(r.unmatched, 2);
    QCOMPARE(r.removed, 0);
    QVERIFY(!c.isBound("A"));
}

void WorkspaceVisualCoordinatorTests::nullSinkBoundMatchesNoSink()
{
    // The null sink is a real bound sink: calls are made but discarded, so the outcome must
    // match a coordinator with no sink. Compare counts with a no-sink coordinator.
    NullAmbientSceneSink nullSink;
    WorkspaceVisualCoordinator withNull;
    withNull.bindSink("A", &nullSink);
    WorkspaceVisualCoordinator withNone;

    const std::vector<AmbientScene> pass1 = {sceneFor("A"), sceneFor("B")};
    const std::vector<AmbientScene> pass2 = {sceneFor("A")};

    const auto a1 = withNull.deliver(pass1);
    const auto b1 = withNone.deliver(pass1);
    QCOMPARE(a1.delivered, 1);
    QCOMPARE(a1.unmatched, 1);
    QCOMPARE(b1.delivered, 0);
    QCOMPARE(b1.unmatched, 2);

    const auto a2 = withNull.deliver(pass2);
    const auto b2 = withNone.deliver(pass2);
    QCOMPARE(a2.removed, 0);
    QCOMPARE(b2.removed, 0);
}

void WorkspaceVisualCoordinatorTests::routesEachSceneToItsMonitor()
{
    CountingSink sa;
    CountingSink sb;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);
    c.bindSink("B", &sb);

    const auto r = c.deliver({sceneFor("A"), sceneFor("B")});
    QCOMPARE(r.delivered, 2);
    QCOMPARE(r.unmatched, 0);
    QCOMPARE(sa.setCalls, 1);
    QCOMPARE(sb.setCalls, 1);
    QCOMPARE(sa.lastSetId, std::string("A"));
    QCOMPARE(sb.lastSetId, std::string("B"));
}

void WorkspaceVisualCoordinatorTests::routingIgnoresListOrder()
{
    CountingSink sa;
    CountingSink sb;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);
    c.bindSink("B", &sb);

    c.deliver({sceneFor("B"), sceneFor("A")});
    QCOMPARE(sa.lastSetId, std::string("A"));
    QCOMPARE(sb.lastSetId, std::string("B"));
    QCOMPARE(sa.setCalls, 1);
    QCOMPARE(sb.setCalls, 1);
}

void WorkspaceVisualCoordinatorTests::unmatchedMonitorIsSkipped()
{
    CountingSink sa;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);

    const auto r = c.deliver({sceneFor("A"), sceneFor("C")});
    QCOMPARE(r.delivered, 1);
    QCOMPARE(r.unmatched, 1);
    QCOMPARE(sa.setCalls, 1);
    QCOMPARE(sa.lastSetId, std::string("A"));
}

void WorkspaceVisualCoordinatorTests::unboundSinkGetsNoFurtherCalls()
{
    CountingSink sa;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);
    c.deliver({sceneFor("A")});
    QCOMPARE(sa.setCalls, 1);

    c.unbindSink("A");
    QVERIFY(!c.isBound("A"));
    const auto r = c.deliver({sceneFor("A")});
    QCOMPARE(r.delivered, 0);
    QCOMPARE(r.unmatched, 1);
    QCOMPARE(sa.setCalls, 1);
    QCOMPARE(sa.removeCalls, 0);

    c.unbindSink("never-bound"); // unknown IDs are ignored
}

void WorkspaceVisualCoordinatorTests::matchingIsExactAndCaseSensitive()
{
    CountingSink sa;
    WorkspaceVisualCoordinator c;
    c.bindSink("DISPLAY1", &sa);

    const auto r = c.deliver({sceneFor("display1"), sceneFor("DISPLAY10")});
    QCOMPARE(r.delivered, 0);
    QCOMPARE(r.unmatched, 2);
    QCOMPARE(sa.setCalls, 0);
}

void WorkspaceVisualCoordinatorTests::rebindingReplacesSink()
{
    CountingSink first;
    CountingSink second;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &first);
    c.bindSink("A", &second);

    c.deliver({sceneFor("A")});
    QCOMPARE(first.setCalls, 0);
    QCOMPARE(second.setCalls, 1);
}

void WorkspaceVisualCoordinatorTests::nullSinkBindingIsUnbinding()
{
    CountingSink sa;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);
    c.bindSink("A", nullptr);
    QVERIFY(!c.isBound("A"));

    const auto r = c.deliver({sceneFor("A")});
    QCOMPARE(r.delivered, 0);
    QCOMPARE(sa.setCalls, 0);
}

void WorkspaceVisualCoordinatorTests::monitorLeavingListGetsRemoveSceneOnce()
{
    CountingSink sa;
    CountingSink sb;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);
    c.bindSink("B", &sb);

    c.deliver({sceneFor("A"), sceneFor("B")}); // pass 1: both present
    const auto r2 = c.deliver({sceneFor("A")}); // pass 2: B unplugged
    QCOMPARE(r2.removed, 1);
    QCOMPARE(sb.removeCalls, 1);
    QCOMPARE(sb.lastRemovedId, std::string("B"));
    QCOMPARE(sa.removeCalls, 0);

    const auto r3 = c.deliver({sceneFor("A")}); // pass 3: B still absent, nothing new to remove
    QCOMPARE(r3.removed, 0);
    QCOMPARE(sb.removeCalls, 1);
    QCOMPARE(sa.setCalls, 3);
}

void WorkspaceVisualCoordinatorTests::removeSceneNotSentForUnboundMonitor()
{
    CountingSink sa;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);
    c.deliver({sceneFor("A"), sceneFor("B")}); // B has no sink
    c.unbindSink("A");

    const auto r = c.deliver({}); // A now unbound: no removeScene, B has no sink
    QCOMPARE(r.removed, 0);
    QCOMPARE(sa.removeCalls, 0);
}

void WorkspaceVisualCoordinatorTests::duplicateSceneInOnePassDeliveredOnce()
{
    CountingSink sa;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);

    const auto r = c.deliver({sceneFor("A"), sceneFor("A")});
    QCOMPARE(r.delivered, 1);
    QCOMPARE(sa.setCalls, 1);
}

void WorkspaceVisualCoordinatorTests::repeatedPassesReplaceNotDuplicate()
{
    CountingSink sa;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);

    c.deliver({sceneFor("A")});
    c.deliver({sceneFor("A")});
    QCOMPARE(sa.setCalls, 2); // each pass sends the latest scene for A once
    QCOMPARE(sa.removeCalls, 0);
}

void WorkspaceVisualCoordinatorTests::emptyPassRemovesEveryPreviouslyDeliveredMonitor()
{
    CountingSink sa;
    CountingSink sb;
    WorkspaceVisualCoordinator c;
    c.bindSink("A", &sa);
    c.bindSink("B", &sb);
    c.deliver({sceneFor("A"), sceneFor("B")});

    const auto r = c.deliver({});
    QCOMPARE(r.removed, 2);
    QCOMPARE(sa.removeCalls, 1);
    QCOMPARE(sb.removeCalls, 1);
    QCOMPARE(sa.setCalls, 1);
    QCOMPARE(sb.setCalls, 1);
}

QTEST_APPLESS_MAIN(WorkspaceVisualCoordinatorTests)
#include "WorkspaceVisualCoordinatorTests.moc"
