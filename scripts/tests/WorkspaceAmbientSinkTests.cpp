// M05-T02: sink interface and null sink unit tests (pure data, no drawing, no Win32).
// The key property: a pipeline wired to NullAmbientSceneSink behaves exactly like a pipeline
// with no sink (same engine output, same calls to the other component).

#include "workspace/ambient/AmbientSceneEngine.h"
#include "workspace/ambient/IAmbientSceneSink.h"
#include "workspace/ambient/NullAmbientSceneSink.h"

#include <QtTest>

#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace motiva::workspace;
using namespace motiva::workspace::ambient;
using namespace motiva::workspace::organization;
using namespace motiva::workspace::viewport;

namespace {

CameraConfig makeConfig()
{
    CameraConfig c;
    c.bounds = WorkspaceBounds{0, 0, 999, 499}; // 1000 x 500 workspace units
    c.minZoom = 0.5;
    c.maxZoom = 2.0;
    return c;
}

ScreenInfo screen(const std::string& id, int w, int h, bool primary = false)
{
    ScreenInfo s;
    s.id = id;
    s.width = w;
    s.height = h;
    s.primary = primary;
    return s;
}

WorkspaceBounds rect(int minX, int minY, int maxX, int maxY)
{
    return WorkspaceBounds{minX, minY, maxX, maxY};
}

// Counting fake: records how often each sink method was called, and which monitors.
class CountingSink final : public IAmbientSceneSink {
public:
    void setScene(const AmbientScene& scene) override
    {
        ++sets;
        setIds.push_back(scene.monitorId);
    }

    void removeScene(const std::string& monitorId) override
    {
        ++removes;
        removedIds.push_back(monitorId);
    }

    int sets = 0;
    int removes = 0;
    std::vector<std::string> setIds;
    std::vector<std::string> removedIds;
};

// Full, field-by-field text of one scene, including every region outline. Two scenes are the
// same engine output exactly when their descriptions are equal.
std::string describe(const AmbientScene& s)
{
    std::ostringstream o;
    o << s.monitorId << '|' << s.widthPx << 'x' << s.heightPx << '|' << s.hasViewport << '|'
      << s.visible.x << ',' << s.visible.y << ',' << s.visible.w << ',' << s.visible.h << '|';
    for (const AmbientRegion& r : s.regions) {
        o << '[' << r.id << ':' << r.label << ':' << r.outline.x << ',' << r.outline.y << ','
          << r.outline.width << ',' << r.outline.height << ']';
    }
    return o.str();
}

// What one run produced: the engine output it fed, and the calls it made to the "other
// component" (a stand-in for the coordinator/icon side that must not change with the sink).
struct RunResult {
    std::vector<std::string> engineOutput; // describe() of every scene, in tick order
    std::vector<std::string> otherCalls;   // ordered calls made to the other component
    bool setupOk = true;                   // false if the fixture regions could not be created
};

// Pipeline: engine -> optional sink, plus the other component which is always notified.
// Monitors that were fed on the previous tick and are missing now are removed from the sink.
class AmbientPipeline {
public:
    explicit AmbientPipeline(IAmbientSceneSink* sink) : sink_(sink) {}

    void tick(const MonitorViewportManager& viewports,
              const SpatialRegionManager& regions,
              const std::vector<ScreenInfo>& screens)
    {
        const std::vector<AmbientScene> scenes = AmbientSceneEngine::buildScenes(viewports, regions, screens);
        std::set<std::string> present;
        for (const AmbientScene& scene : scenes) {
            present.insert(scene.monitorId);
            engineOutput_.push_back(describe(scene));
            if (sink_ != nullptr) {
                sink_->setScene(scene);
            }
            otherCalls_.push_back("scene " + describe(scene));
        }
        for (const std::string& id : fed_) {
            if (present.count(id) == 0) {
                if (sink_ != nullptr) {
                    sink_->removeScene(id);
                }
                otherCalls_.push_back("remove " + id);
            }
        }
        fed_ = present;
    }

    RunResult result() const { return RunResult{engineOutput_, otherCalls_}; }

private:
    IAmbientSceneSink* sink_;
    std::set<std::string> fed_;
    std::vector<std::string> engineOutput_;
    std::vector<std::string> otherCalls_;
};

// Fixed sequence used by the comparison tests. Fresh state on every call.
// tick 1: two monitors, two regions. tick 2: pan and zoom monitor A.
// tick 3: monitor B unplugged. tick 4: monitor B back.
RunResult runSequence(IAmbientSceneSink* sink)
{
    MonitorViewportManager viewports(makeConfig());
    SpatialRegionManager regions;
    const bool regionsOk = regions.create("Inside", rect(100, 100, 200, 200)).ok()
                           && regions.create("Wide", rect(700, 300, 900, 450)).ok();

    AmbientPipeline pipeline(sink);
    const std::vector<ScreenInfo> both{screen("A", 1000, 500, true), screen("B", 800, 600)};
    const std::vector<ScreenInfo> onlyA{screen("A", 1000, 500, true)};

    viewports.sync(both);
    pipeline.tick(viewports, regions, both);

    MonitorViewportRecord* a = viewports.record("A");
    a->camera.setZoom(2.0);
    a->camera.setCenter(300.0, 200.0);
    pipeline.tick(viewports, regions, both);

    viewports.sync(onlyA);
    pipeline.tick(viewports, regions, onlyA);

    viewports.sync(both);
    pipeline.tick(viewports, regions, both);

    RunResult result = pipeline.result();
    result.setupOk = regionsOk;
    return result;
}

} // namespace

class WorkspaceAmbientSinkTests : public QObject {
    Q_OBJECT
private slots:
    // The null sink is usable through the interface and accepts every call without error.
    void nullSinkAcceptsEveryCall()
    {
        NullAmbientSceneSink nullSink;
        IAmbientSceneSink* sink = &nullSink;

        MonitorViewportManager viewports(makeConfig());
        viewports.sync({screen("A", 800, 400, true)});
        SpatialRegionManager regions;
        QVERIFY(regions.create("R", rect(0, 0, 100, 100)).ok());
        const AmbientScene scene = AmbientSceneEngine::buildScene(viewports, regions, screen("A", 800, 400, true));

        sink->setScene(scene);
        sink->setScene(scene);             // replacing is accepted
        sink->removeScene("A");
        sink->removeScene("never-existed"); // unknown monitor is harmless
        QVERIFY(true);
    }

    // The null sink discards what it is given: a scene passed to it is left unchanged.
    void nullSinkDoesNotChangeTheScene()
    {
        MonitorViewportManager viewports(makeConfig());
        viewports.sync({screen("A", 800, 400, true)});
        SpatialRegionManager regions;
        QVERIFY(regions.create("R", rect(10, 10, 50, 50)).ok());
        AmbientScene scene = AmbientSceneEngine::buildScene(viewports, regions, screen("A", 800, 400, true));
        const std::string before = describe(scene);

        NullAmbientSceneSink nullSink;
        nullSink.setScene(scene);
        QCOMPARE(describe(scene), before);
    }

    // The counting fake records calls exactly, so it can serve as the comparison reference.
    void countingFakeCountsCalls()
    {
        CountingSink fake;
        IAmbientSceneSink* sink = &fake;

        AmbientScene scene;
        scene.monitorId = "A";
        sink->setScene(scene);
        scene.monitorId = "B";
        sink->setScene(scene);
        sink->removeScene("A");

        QCOMPARE(fake.sets, 2);
        QCOMPARE(fake.removes, 1);
        QCOMPARE(fake.setIds.size(), std::size_t(2));
        QCOMPARE(fake.setIds[1], std::string("B"));
        QCOMPARE(fake.removedIds[0], std::string("A"));
    }

    // Engine output is identical with a null sink and with no sink, tick by tick.
    void nullSinkGivesSameEngineOutputAsNoSink()
    {
        const RunResult none = runSequence(nullptr);
        NullAmbientSceneSink nullSink;
        const RunResult withNull = runSequence(&nullSink);

        QVERIFY(none.setupOk && withNull.setupOk);
        QVERIFY(!none.engineOutput.empty());
        QCOMPARE(withNull.engineOutput.size(), none.engineOutput.size());
        for (std::size_t i = 0; i < none.engineOutput.size(); ++i) {
            QCOMPARE(withNull.engineOutput[i], none.engineOutput[i]);
        }
    }

    // The other component sees the same ordered calls with a null sink and with no sink.
    void nullSinkGivesSameCallsToOtherComponentsAsNoSink()
    {
        const RunResult none = runSequence(nullptr);
        NullAmbientSceneSink nullSink;
        const RunResult withNull = runSequence(&nullSink);

        QVERIFY(none.setupOk && withNull.setupOk);
        QVERIFY(!none.otherCalls.empty());
        QCOMPARE(withNull.otherCalls.size(), none.otherCalls.size());
        QCOMPARE(withNull.otherCalls, none.otherCalls);
    }

    // The sequence includes an unplug, so the remove path is exercised with the null sink too.
    void sequenceContainsAnUnplugRemoval()
    {
        const RunResult none = runSequence(nullptr);
        QVERIFY(none.setupOk);
        int removals = 0;
        for (const std::string& call : none.otherCalls) {
            if (call.rfind("remove ", 0) == 0) {
                ++removals;
                QCOMPARE(call, std::string("remove B"));
            }
        }
        QCOMPARE(removals, 1);
    }

    // The counting fake sees the expected number of calls for the same sequence:
    // scenes per tick are 2, 2, 1, 2 (7 setScene calls); one removal for monitor B.
    void countingFakeSeesExpectedCallsForSequence()
    {
        CountingSink fake;
        const RunResult withFake = runSequence(&fake);
        QVERIFY(withFake.setupOk);

        QCOMPARE(fake.sets, 7);
        QCOMPARE(fake.removes, 1);
        QCOMPARE(fake.removedIds.size(), std::size_t(1));
        QCOMPARE(fake.removedIds[0], std::string("B"));

        // Engine output is the same as the no-sink run.
        const RunResult none = runSequence(nullptr);
        QCOMPARE(withFake.engineOutput, none.engineOutput);
    }
};

QTEST_APPLESS_MAIN(WorkspaceAmbientSinkTests)
#include "WorkspaceAmbientSinkTests.moc"
