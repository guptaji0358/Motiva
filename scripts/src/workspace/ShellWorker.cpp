#include "workspace/ShellWorker.h"

#include "workspace/NativeDesktopPort.h"

#include <QMetaObject>
#include <QObject>

#include <objbase.h>

namespace motiva::workspace {

ShellWorker::ShellWorker() = default;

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
        m_running.store(true);
        m_ready.release();

        exec();  // serves marshalled snapshot() calls until stopAndJoin()

        m_running.store(false);
        m_port = nullptr;
        m_context = nullptr;
        CoUninitialize();
    } else {
        m_ready.release();
    }
}

}  // namespace motiva::workspace
