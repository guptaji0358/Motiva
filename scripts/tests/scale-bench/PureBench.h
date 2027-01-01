#pragma once
// Scale measurements that need no shell: pure workspace code, a fake shell port, and layout
// files in a QTemporaryDir.

#include "workspace/IdentityResolver.h"
#include "workspace/LayoutPersistence.h"
#include "workspace/NativeIconPositionController.h"
#include "workspace/WorkspaceRecoveryManager.h"
#include "workspace/organization/IconInteractionBridge.h"
#include "workspace/organization/IconSpatialLayoutEngine.h"

#include <QFileInfo>
#include <QElapsedTimer>
#include <QTemporaryDir>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <unordered_map>

namespace scalebench {

using namespace motiva::workspace;

inline void fail(const char* what)
{
    std::fprintf(stderr, "FATAL: %s\n", what);
    std::fflush(stderr);
    std::exit(2);
}

inline void check(bool ok, const char* what)
{
    if (!ok) fail(what);
}

inline void report(int n, const char* name, std::vector<double> ms)
{
    std::sort(ms.begin(), ms.end());
    std::printf("| %d | %s | %zu | %.2f | %.2f | %.2f |\n",
                n, name, ms.size(), ms.front(), ms[ms.size() / 2], ms.back());
    std::fflush(stdout);
}

inline double timeMs(const std::function<void()>& fn)
{
    QElapsedTimer t;
    t.start();
    fn();
    return t.nsecsElapsed() / 1e6;
}

inline void measure(int n, int reps, const char* name, const std::function<void()>& fn)
{
    std::vector<double> ms;
    for (int i = 0; i < reps; ++i) ms.push_back(timeMs(fn));
    report(n, name, ms);
}

// Instant in-memory shell: isolates the controller's own cost.
class FakePort final : public IShellPort {
public:
    std::unordered_map<std::string, ShellPoint> pos;
    ShellCallResult snapshot(std::vector<ShellItemSnapshot>& out) override
    {
        out.clear();
        for (const auto& [k, p] : pos) out.push_back({k, p, true});
        return {};
    }
    ShellCallResult readPosition(const std::string& key, ShellPoint& out, bool& known) override
    {
        const auto it = pos.find(key);
        known = it != pos.end();
        if (known) out = it->second;
        return {};
    }
    ShellCallResult writePosition(const std::string& key, ShellPoint target) override
    {
        pos[key] = target;
        return {};
    }
    bool autoArrangeEnabled() override { return false; }
    bool alignToGridEnabled() override { return false; }
    DesktopMetrics desktopMetrics() override { return {{0, 0}, 1920, 1080}; }
};

inline void runPure(int n, int reps)
{
    WorkspaceConfig cfg;
    cfg.bounds = {0, 0, 100000, 100000};

    std::vector<std::string> keys(n);
    measure(n, reps, "identity keys", [&] {
        for (int i = 0; i < n; ++i) {
            ShellItemIdentity id{QStringLiteral("C:\\synthetic\\item-%1.txt").arg(i, 5, 10, QLatin1Char('0')),
                                 QString(), ItemType::File};
            keys[i] = identityKey(id).toStdString();
        }
    });

    LayoutSnapshot layout;
    std::vector<ShellItemSnapshot> shell;
    FakePort fake;
    for (int i = 0; i < n; ++i) {
        const ShellPoint p{(i % 100) * 14, (i / 100) * 14};
        layout.items.push_back({keys[i], {p.x, p.y}});
        shell.push_back({keys[i], {p.x + 7, p.y + 7}, true});
        fake.pos[keys[i]] = shell.back().position;
    }

    WorkspaceModel model(cfg);
    measure(n, reps, "model build (applySnapshot)", [&] {
        model = WorkspaceModel(cfg);
        check(applySnapshot(layout, model) == ModelError::None, "applySnapshot");
    });

    ReconcileOptions opt;
    opt.applySavedLayout = true;
    ReconcilePlan plan;
    measure(n, reps, "reconcile, all diverged", [&] { plan = reconcile(model, shell, opt); });
    check(plan.toPosition.size() == std::size_t(n), "reconcile write count");

    NativeIconPositionController controller(fake);
    ApplyOptions apply;
    apply.featureEnabled = true;  // fake port only
    std::vector<WriteResult> results;
    measure(n, reps, "batch write+verify, FAKE port", [&] { results = controller.apply(plan.toPosition, apply); });
    for (const auto& r : results) check(r.outcome == WriteOutcome::Ok, "fake batch outcome");

    {
        organization::IconInteractionBridge bridge(model);
        int flip = 0;
        measure(n, reps, "interaction bridge, all moved", [&] {
            ++flip;
            for (int i = 0; i < n; ++i) shell[i].position = {(i % 100) * 14 + 20 + flip, (i / 100) * 14 + 20};
            check(bridge.observe(shell).placed.size() == std::size_t(n), "bridge placed count");
        });
    }

    {
        using namespace organization;
        IconLayoutConfig lc;
        lc.visible = cfg.bounds;
        lc.snap.gridStep = 14;
        IconSpatialLayoutEngine engine(lc);
        int notFound = 0;
        measure(n, std::min(reps, 5), "place all items (spiral engine)", [&] {
            std::vector<WorkspacePoint> occupied;
            notFound = 0;
            for (int i = 0; i < n; ++i) {
                const auto r = engine.place(layout.items[i].position, occupied);
                if (!r.found) ++notFound;
                occupied.push_back(r.position);
            }
        });
        std::fprintf(stderr, "  n=%d spiral placements without a free cell: %d\n", n, notFound);
    }

    QByteArray bytes;
    measure(n, reps, "layout checksum", [&] { bytes = layoutChecksum(layout); });
    LayoutSnapshot parsed;
    measure(n, reps, "layout validate", [&] { check(validateSnapshot(layout) == LoadStatus::Ok, "validate"); });

    QTemporaryDir dir;
    check(dir.isValid(), "temp dir");
    const QString path = dir.filePath(QStringLiteral("layout.db"));
    measure(n, reps, "layout save to disk", [&] { check(saveLayoutFile(path, layout) == SaveStatus::Ok, "save"); });
    std::fprintf(stderr, "  n=%d layout file size: %lld bytes\n", n, static_cast<long long>(QFileInfo(path).size()));
    measure(n, reps, "layout load from disk", [&] { check(loadLayoutFile(path, parsed) == LoadStatus::Ok, "load"); });

    WorkspaceRecoveryManager recovery(dir.filePath(QStringLiteral("store")));
    for (int i = 0; i < kKeepBackups; ++i) check(recovery.save(layout) == SaveStatus::Ok, "recovery prefill");
    measure(n, reps, "recovery save (verify + backup + LKG)", [&] { check(recovery.save(layout) == SaveStatus::Ok, "recovery save"); });
    measure(n, reps, "recovery load", [&] { check(recovery.load().source == LoadSource::Current, "recovery load"); });
}

} // namespace scalebench
