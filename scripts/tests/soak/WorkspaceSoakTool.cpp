// M06-T01 Explorer restart soak tool.
//
//   WorkspaceSoakTool --dry-run [--restarts N] [--items N] [--inject <list>] [--out <file>]
//       In-memory desktop only (SoakFakes.h). Touches nothing. Default mode.
//       --inject: comma list of drift@C, notready@C, restartfail@C, lose@C, foreign@C, autoarrange,
//                 grid, writefail, stop@C  (C = 1-based cycle)
//
//   WorkspaceSoakTool --live --run-dir <dir> --approval "<who/when>" [--restarts N] [--items N]
//       REAL desktop: kills explorer.exe N times, creates N test files on the Desktop. D-018: run
//       only after explicit user approval for this run. Also needs env MOTIVA_SOAK_LIVE=I_HAVE_APPROVAL.
//       Writes <dir>/original-positions.json before anything changes, <dir>/report.json at the end.
//       Create <dir>/STOP to abort after the current cycle (restore + cleanup still run).
//
//   WorkspaceSoakTool --restore-only --run-dir <dir> --approval "..."      (same env guard)
//       Crash recovery: writes <dir>/original-positions.json back, then removes the files listed in
//       <dir>/test-items-manifest.json (same ownership rules). No restart.

#include "ExplorerRestartSoak.h"
#include "SoakFakes.h"
#include "NativeSoakEnvironment.h"

#include "workspace/NativeDesktopPort.h"
#include "workspace/NativeIconPositionController.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdio>

using namespace motiva::workspace;
using namespace motiva::workspace::soak;

namespace {

QString arg(const QStringList& a, const QString& name, const QString& def = QString())
{
    const int i = a.indexOf(name);
    return (i >= 0 && i + 1 < a.size()) ? a.at(i + 1) : def;
}

bool writeFile(const QString& path, const QByteArray& data)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(data) == data.size();
}

void applyInjections(const QString& list, FakeDesktop& d, FakeSoakEnvironment& env)
{
    for (const QString& tok : list.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString name = tok.section(QLatin1Char('@'), 0, 0);
        const int c = tok.section(QLatin1Char('@'), 1, 1).toInt();
        if (name == QLatin1String("drift")) d.resetTestPositionsOn.insert(c);
        else if (name == QLatin1String("notready")) d.neverReadyOn.insert(c);
        else if (name == QLatin1String("restartfail")) d.restartFailsOn.insert(c);
        else if (name == QLatin1String("lose")) d.loseTestItemOn.insert(c);
        else if (name == QLatin1String("foreign")) d.moveForeignOn.insert(c);
        else if (name == QLatin1String("autoarrange")) d.autoArrange = true;
        else if (name == QLatin1String("grid")) { d.alignToGrid = true; d.gridPx = 75; }
        else if (name == QLatin1String("writefail")) d.writeRejected.insert("soak-test-0");
        else if (name == QLatin1String("stop")) env.stopAtCycle = c;
    }
}

QByteArray snapshotJson(const std::vector<ShellItemSnapshot>& snap, const DesktopMetrics& m)
{
    QJsonArray items;
    for (const ShellItemSnapshot& s : snap) {
        QJsonObject o;
        o.insert(QStringLiteral("key"), QString::fromStdString(s.key));
        o.insert(QStringLiteral("x"), s.position.x);
        o.insert(QStringLiteral("y"), s.position.y);
        o.insert(QStringLiteral("known"), s.positionKnown);
        items.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("takenUtc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    root.insert(QStringLiteral("metrics"), QJsonObject{{QStringLiteral("x"), m.origin.x}, {QStringLiteral("y"), m.origin.y},
                                                       {QStringLiteral("w"), m.width}, {QStringLiteral("h"), m.height}});
    root.insert(QStringLiteral("items"), items);
    return QJsonDocument(root).toJson();
}

int dryRun(const QStringList& a)
{
    FakeDesktop d;
    seedUserItems(d, 10);
    FakeSoakEnvironment env(d);
    applyInjections(arg(a, QStringLiteral("--inject")), d, env);
    FakeShellPort port(d);
    SoakConfig cfg;
    cfg.restarts = arg(a, QStringLiteral("--restarts"), QStringLiteral("100")).toInt();
    cfg.testItems = arg(a, QStringLiteral("--items"), QStringLiteral("50")).toInt();
    const SoakReport r = ExplorerRestartSoak(port, env, cfg).run();
    const QByteArray json = QByteArray::fromStdString(r.toJson());
    const QString out = arg(a, QStringLiteral("--out"));
    if (!out.isEmpty()) writeFile(out, json);
    std::printf("DRY-RUN (in-memory desktop, nothing touched)\n%s\n", json.constData());
    std::printf("fake restarts=%d writes=%d deletes=%d leftoverTestItems=%d\n", d.restarts, d.writes, d.deletes,
                static_cast<int>(std::count_if(d.items.begin(), d.items.end(),
                                               [](const auto& p) { return p.second.ownedByRun; })));
    return r.abortReason.empty() && r.zeroDataLoss() ? 0 : 1;
}

bool liveGuard(const QStringList& a, QString& runDir)
{
    runDir = arg(a, QStringLiteral("--run-dir"));
    const QString approval = arg(a, QStringLiteral("--approval"));
    if (qEnvironmentVariable("MOTIVA_SOAK_LIVE") != QLatin1String("I_HAVE_APPROVAL") || approval.isEmpty() ||
        runDir.isEmpty()) {
        std::fprintf(stderr, "refused: live mode needs --run-dir, --approval and MOTIVA_SOAK_LIVE=I_HAVE_APPROVAL (D-018)\n");
        return false;
    }
    QDir().mkpath(runDir);
    writeFile(runDir + QStringLiteral("/approval.txt"), approval.toUtf8());
    return true;
}

int restoreOnly(const QStringList& a)
{
    QString runDir;
    if (!liveGuard(a, runDir)) return 2;
    QFile f(runDir + QStringLiteral("/original-positions.json"));
    if (!f.open(QIODevice::ReadOnly)) { std::fprintf(stderr, "no original-positions.json\n"); return 2; }
    const QJsonArray items = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("items")).toArray();

    NativeDesktopPort port;
    std::vector<ShellItemSnapshot> now;
    if (port.snapshot(now).status != ShellStatus::Ok) { std::fprintf(stderr, "shell not ready\n"); return 2; }
    std::vector<ReconcileWrite> writes;
    int gone = 0;
    for (const QJsonValue& v : items) {
        const QJsonObject o = v.toObject();
        if (!o.value(QStringLiteral("known")).toBool()) continue;
        const std::string key = o.value(QStringLiteral("key")).toString().toStdString();
        const bool present = std::any_of(now.begin(), now.end(), [&](const ShellItemSnapshot& s) { return s.key == key; });
        if (!present) { ++gone; continue; }
        writes.push_back({key, ShellPoint{o.value(QStringLiteral("x")).toInt(), o.value(QStringLiteral("y")).toInt()}});
    }
    ApplyOptions opt;
    opt.featureEnabled = true;
    int ok = 0;
    for (const WriteResult& r : NativeIconPositionController(port).apply(writes, opt)) {
        if (r.outcome == WriteOutcome::Ok || r.outcome == WriteOutcome::GridSnapped) ++ok;
    }
    NativeSoakEnvironment env(port, runDir, QString());
    std::vector<std::string> failures;
    int removed = 0;
    if (env.loadManifest(runDir + QStringLiteral("/test-items-manifest.json"))) removed = env.removeTestItems(failures);
    std::printf("{\"restored\":%d,\"writes\":%d,\"gone\":%d,\"testItemsRemoved\":%d,\"cleanupFailures\":%d}\n",
                ok, static_cast<int>(writes.size()), gone, removed, static_cast<int>(failures.size()));
    return ok == static_cast<int>(writes.size()) && failures.empty() ? 0 : 1;
}

int live(const QStringList& a)
{
    QString runDir;
    if (!liveGuard(a, runDir)) return 2;
    NativeDesktopPort port;

    // original-positions.json first, so a crash mid-run can still be restored (--restore-only).
    std::vector<ShellItemSnapshot> baseline;
    if (port.snapshot(baseline).status != ShellStatus::Ok ||
        !writeFile(runDir + QStringLiteral("/original-positions.json"), snapshotJson(baseline, port.desktopMetrics()))) {
        std::fprintf(stderr, "refused: could not record original positions\n");
        return 2;
    }

    const QString runId = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMddHHmmss"));
    NativeSoakEnvironment env(port, runDir, runId);
    SoakConfig cfg;
    cfg.restarts = arg(a, QStringLiteral("--restarts"), QStringLiteral("100")).toInt();
    cfg.testItems = arg(a, QStringLiteral("--items"), QStringLiteral("50")).toInt();
    const SoakReport r = ExplorerRestartSoak(port, env, cfg).run();
    const QByteArray json = QByteArray::fromStdString(r.toJson());
    writeFile(runDir + QStringLiteral("/report.json"), json);
    std::printf("%s\n", json.constData());
    return r.abortReason.empty() && r.zeroDataLoss() ? 0 : 1;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const QStringList a = app.arguments();
    if (a.contains(QStringLiteral("--live")) || a.contains(QStringLiteral("--restore-only"))) {
        if (a.contains(QStringLiteral("--dry-run"))) { std::fprintf(stderr, "refused: --dry-run with a live mode\n"); return 2; }
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 2;  // NativeDesktopPort needs an STA
        const int rc = a.contains(QStringLiteral("--live")) ? live(a) : restoreOnly(a);
        CoUninitialize();
        return rc;
    }
    return dryRun(a);
}
