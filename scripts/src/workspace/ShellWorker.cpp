#include "workspace/ShellWorker.h"

#include "workspace/NativeDesktopPort.h"
#include "workspace/PositionRestorer.h"

#include <QMetaObject>
#include <QObject>
#include <QTimer>

#include <objbase.h>

namespace motiva::workspace {

namespace {
constexpr int kTickMs = 2000;  // no shell call is made while nothing is recorded
}

ShellWorker::ShellWorker(QString recordRoot) : m_recordRoot(std::move(recordRoot)) {}

ShellWorker::~ShellWorker()
{
    stopAndJoin();
}

bool ShellWorker::startAndWait()
{
    if (isRunning()) return m_comOk.load();
    start();
    m_ready.acquire();  // released by run() once COM init was attempted
    return m_comOk.load();
}

void ShellWorker::stopAndJoin()
{
    if (isRunning() && m_running.load() && m_context) {
        // Queued onto the STA thread so it runs after exec() has started; a plain
        // quit() issued before exec() would be lost.
        QMetaObject::invokeMethod(
            m_context, [] { QThread::currentThread()->quit(); }, Qt::QueuedConnection);
    }
    wait();
}

ShellCallResult ShellWorker::snapshot(std::vector<ShellItemSnapshot>& out)
{
    ShellCallResult result;
    if (!m_running.load() || !m_context) {
        result.status = ShellStatus::NotReady;
        return result;
    }
    // Blocking marshal: the lambda runs on the STA thread, where the port was created.
    QMetaObject::invokeMethod(
        m_context,
        [this, &out, &result] { result = m_port->snapshot(out); },
        Qt::BlockingQueuedConnection);
    return result;
}

std::vector<WriteResult> ShellWorker::applyPositions(const std::vector<ReconcileWrite>& batch)
{
    std::vector<WriteResult> results;
    if (!m_running.load() || !m_context) return results;
    QMetaObject::invokeMethod(
        m_context, [this, &batch, &results] { results = m_restorer->apply(batch); },
        Qt::BlockingQueuedConnection);
    return results;
}

void ShellWorker::notifyExplorerRestarted()
{
    if (!m_running.load() || !m_context) return;
    QMetaObject::invokeMethod(
        m_context,
        [this] {
            m_port->invalidate();  // the old view belongs to the dead Explorer
            m_restorer->onExplorerRestarted(m_clock.elapsed());
        },
        Qt::QueuedConnection);
}

void ShellWorker::run()
{
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    // S_OK and S_FALSE both mean this thread now holds an apartment reference.
    const bool comOk = SUCCEEDED(hr);
    m_comOk.store(comOk);

    if (comOk) {
        QObject context;
        m_context = &context;
        NativeDesktopPort port;
        m_port = &port;
        RecoveryPositionStore store(m_recordRoot);
        RestoreOptions options;
        options.featureEnabled = true;  // the worker exists only with workspace/enabled on
        PositionRestorer restorer(port, store, options);
        m_restorer = &restorer;
        m_clock.start();
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, &context,
                         [this, &restorer] { restorer.tick(m_clock.elapsed()); });
        timer.start(kTickMs);
        m_running.store(true);
        m_ready.release();

        exec();  // serves marshalled calls and the restore timer until stopAndJoin()

        m_running.store(false);
        timer.stop();
        m_restorer = nullptr;
        m_port = nullptr;
        m_context = nullptr;
        CoUninitialize();
    } else {
        m_ready.release();
    }
}

}  // namespace motiva::workspace
