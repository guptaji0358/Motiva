// M06-T03 scale benchmark for the Living Workspace. See new-feature/research/m06-t03-scale.md.
//
//   WorkspaceScaleBench [--sizes 500,5000] [--no-shell] [--no-pure]
//
// Two parts per size:
//   1. pure code, fake shell port, temp layout files (PureBench.h);
//   2. the production NativeDesktopPort + NativeIconPositionController against a real Explorer
//      folder view of a temp folder holding N empty files, hosted in a child process (ShellHost.h).
//
// The desktop is never read or written. NativeDesktopPort acquires the desktop view only while
// its m_view is null, so this file injects the temp-folder view and aborts if it is ever gone.

#include <string>
#include <vector>
#include <shtypes.h>
#define private public
#include "workspace/NativeDesktopPort.h"
#undef private

#include "PureBench.h"
#include "ShellHost.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QEventLoop>
#include <QFile>
#include <QProcess>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <map>
#include <memory>
#include <thread>

using namespace scalebench;

namespace {

// Longest wait for the hosting UI thread to answer WM_NULL: how long that "Explorer" was deaf.
class HostProbe {
public:
    explicit HostProbe(HWND hwnd)
        : m_thread([this, hwnd] {
              while (!m_stop) {
                  QElapsedTimer t;
                  t.start();
                  DWORD_PTR out = 0;
                  SendMessageTimeoutW(hwnd, WM_NULL, 0, 0, SMTO_NORMAL, 600000, &out);
                  m_max = std::max(m_max, t.nsecsElapsed() / 1e6);
                  Sleep(5);
              }
          })
    {
    }
    double stop()
    {
        m_stop = true;
        m_thread.join();
        return m_max;
    }

private:
    std::atomic<bool> m_stop{false};
    double m_max = 0;
    std::thread m_thread;
};

// Longest gap between ticks of a 10 ms timer on the main ("UI") thread while `job` runs on the
// worker thread. blocking = the call pattern of ShellWorker::snapshot today.
double uiStallMs(QObject* worker, const std::function<void()>& job, bool blocking)
{
    QEventLoop loop;
    QElapsedTimer clock;
    clock.start();
    qint64 last = 0, worst = 0;
    QTimer tick;
    tick.setTimerType(Qt::PreciseTimer);
    QObject::connect(&tick, &QTimer::timeout, [&] {
        const qint64 now = clock.nsecsElapsed();
        worst = std::max(worst, now - last);
        last = now;
    });
    tick.start(10);
    QTimer::singleShot(400, &loop, [&] {
        if (blocking) {
            QMetaObject::invokeMethod(worker, job, Qt::BlockingQueuedConnection);
            QTimer::singleShot(400, &loop, &QEventLoop::quit);
        } else {
            QMetaObject::invokeMethod(worker, [&] {
                job();
                QMetaObject::invokeMethod(&loop, [&] { QTimer::singleShot(400, &loop, &QEventLoop::quit); },
                                          Qt::QueuedConnection);
            }, Qt::QueuedConnection);
        }
    });
    loop.exec();
    return worst / 1e6;
}

void runShell(int n)
{
    QTemporaryDir dir(QDir::tempPath() + QStringLiteral("/motiva-scale-XXXXXX"));
    check(dir.isValid(), "temp folder");
    QDir root(dir.path());
    check(root.mkdir(QStringLiteral("items")), "items folder");
    const QString items = QDir::toNativeSeparators(root.filePath(QStringLiteral("items")));
    for (int i = 0; i < n; ++i) {
        QFile f(items + QStringLiteral("\\item-%1.txt").arg(i, 5, 10, QLatin1Char('0')));
        check(f.open(QIODevice::WriteOnly), "create synthetic item");
    }
    const QString handoff = QDir::toNativeSeparators(root.filePath(QStringLiteral("handoff.bin")));

    QProcess host;
    QElapsedTimer startup;
    startup.start();
    host.start(QCoreApplication::applicationFilePath(),
               {QStringLiteral("--host"), items, QString::number(n), handoff,
                QString::number(QCoreApplication::applicationPid())});
    check(host.waitForStarted(), "start host");
    while (!QFile::exists(handoff)) {
        if (host.waitForFinished(100)) {
            std::fprintf(stderr, "host exited with code %d\n", host.exitCode());
            fail("host failed before handoff");
        }
        if (startup.elapsed() > 240000) { host.kill(); fail("host timeout"); }
    }
    std::fprintf(stderr, "  n=%d folder view ready after %lld ms (includes a fixed 3 s settle)\n",
                 n, static_cast<long long>(startup.elapsed()));

    QFile hf(handoff);
    check(hf.open(QIODevice::ReadOnly), "read handoff");
    const QByteArray blob = hf.readAll();
    hf.close();
    long long h = 0;
    memcpy(&h, blob.constData(), sizeof h);
    const HWND hwnd = reinterpret_cast<HWND>(h);

    QThread thread;
    QObject worker;
    worker.moveToThread(&thread);
    thread.start();
    auto onWorker = [&](const std::function<void()>& fn) {
        QMetaObject::invokeMethod(&worker, fn, Qt::BlockingQueuedConnection);
    };

    NativeDesktopPort* port = nullptr;
    IFolderView* injected = nullptr;
    onWorker([&] {
        check(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "CoInitializeEx");
        IStream* stream = SHCreateMemStream(reinterpret_cast<const BYTE*>(blob.constData() + sizeof h),
                                            UINT(blob.size() - sizeof h));
        check(stream != nullptr, "mem stream");
        check(SUCCEEDED(CoUnmarshalInterface(stream, IID_PPV_ARGS(&injected))) && injected, "unmarshal view");
        stream->Release();
        port = new NativeDesktopPort;
        port->m_view = injected;
        check(SUCCEEDED(injected->QueryInterface(IID_PPV_ARGS(&port->m_view2))), "IFolderView2");
    });
    auto guard = [&] { check(port->m_view == injected, "temp view lost; refusing to continue"); };

    std::vector<ShellItemSnapshot> snap;
    auto snapshotJob = [&] {
        guard();
        check(port->snapshot(snap).status == ShellStatus::Ok, "snapshot status");
        guard();
        check(snap.size() == std::size_t(n), "snapshot item count");
    };

    const int snapReps = n > 1000 ? 5 : 15;
    const int batchReps = n > 1000 ? 3 : 7;

    HostProbe idle(hwnd);
    Sleep(1500);
    std::vector<double> idleMs{idle.stop()};
    report(n, "host UI max stall: idle baseline", idleMs);

    {
        std::vector<double> first, warm, deaf;
        onWorker([&] { first.push_back(timeMs(snapshotJob)); });
        report(n, "snapshot, REAL view, first call", first);
        for (int i = 0; i < snapReps; ++i) {
            HostProbe probe(hwnd);
            onWorker([&] { warm.push_back(timeMs(snapshotJob)); });
            deaf.push_back(probe.stop());
        }
        report(n, "snapshot, REAL view, warm", warm);
        report(n, "host UI max stall during snapshot", deaf);
    }

    {
        std::map<std::string, int> outcomes;
        std::vector<double> ms, deaf;
        NativeIconPositionController controller(*port);
        ApplyOptions apply;
        apply.featureEnabled = true;  // temp-folder view only
        for (int rep = 0; rep < batchReps; ++rep) {
            std::vector<ReconcileWrite> batch;
            for (int i = 0; i < n; ++i)
                batch.push_back({snap[i].key, {40 + (i % 100) * 13 + rep * 5, 40 + (i / 100) * 13 + rep * 5}});
            std::vector<WriteResult> results;
            HostProbe probe(hwnd);
            onWorker([&] {
                guard();
                ms.push_back(timeMs([&] { results = controller.apply(batch, apply); }));
                guard();
            });
            deaf.push_back(probe.stop());
            if (qEnvironmentVariableIsSet("MOTIVA_SCALE_DEBUG")) {
                for (std::size_t i : {std::size_t(0), std::size_t(1), results.size() - 1})
                    std::fprintf(stderr, "  rep %d item %zu target %d,%d observed %d,%d known %d hr %08x\n", rep, i,
                                 results[i].target.x, results[i].target.y, results[i].observed.x,
                                 results[i].observed.y, int(results[i].observedKnown), unsigned(results[i].hr));
            }
            for (const auto& r : results) ++outcomes[toString(r.outcome)];
        }
        report(n, "batch write+verify, REAL view", ms);
        report(n, "host UI max stall during batch", deaf);
        std::fprintf(stderr, "  n=%d batch outcomes over %d runs:", n, batchReps);
        for (const auto& [name, count] : outcomes) std::fprintf(stderr, " %s=%d", name.c_str(), count);
        std::fprintf(stderr, "\n");
    }

    {
        std::vector<double> blocking, async;
        for (int i = 0; i < 3; ++i) {
            blocking.push_back(uiStallMs(&worker, snapshotJob, true));
            async.push_back(uiStallMs(&worker, snapshotJob, false));
        }
        report(n, "client UI max stall, blocking call (as ShellWorker)", blocking);
        report(n, "client UI max stall, queued call", async);
    }

    onWorker([&] {
        delete port;  // releases the proxies
        CoUninitialize();
    });
    thread.quit();
    thread.wait();
    PostMessageW(hwnd, WM_APP + 77, 0, 0);
    if (!host.waitForFinished(15000)) {
        host.kill();  // our own child process
        host.waitForFinished();
    }
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() == 6 && args[1] == QLatin1String("--host")) {
        return scalehost::runHost(args[2].toStdWString().c_str(), args[3].toInt(),
                                  args[4].toStdWString().c_str(), args[5].toULong());
    }

    QList<int> sizes{500, 5000};
    bool pure = true, shell = true;
    for (int i = 1; i < args.size(); ++i) {
        if (args[i] == QLatin1String("--no-shell")) shell = false;
        else if (args[i] == QLatin1String("--no-pure")) pure = false;
        else if (args[i] == QLatin1String("--sizes") && i + 1 < args.size()) {
            sizes.clear();
            for (const QString& s : args[++i].split(QLatin1Char(','))) sizes.push_back(s.toInt());
        } else fail("unknown argument");
    }

    std::printf("| items | measurement | runs | min ms | median ms | max ms |\n");
    std::printf("|---:|---|---:|---:|---:|---:|\n");
    for (int n : sizes) {
        check(n > 0 && n <= 20000, "size out of range");
        if (pure) runPure(n, n > 1000 ? 7 : 25);
        if (shell) runShell(n);
    }
    return 0;
}
