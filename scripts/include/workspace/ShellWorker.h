#pragma once

// Owns the STA thread that runs NativeDesktopPort (M02-T07). COM is initialised
// here with CoInitializeEx(COINIT_APARTMENTTHREADED) before the port is created,
// which fixes the NotReady result seen in the I1 read-only run. Every shell call
// is marshalled onto this thread with a blocking queued call.
//
// Also runs PositionRestorer (TASK-032) on that thread: positions written through
// applyPositions() are put back after an Explorer restart. Nothing calls
// applyPositions() yet, so the worker writes nothing on its own.

#include "workspace/NativeIconPositionController.h"
#include "workspace/ShellPort.h"

#include <QElapsedTimer>
#include <QSemaphore>
#include <QString>
#include <QThread>

#include <atomic>
#include <vector>

class QObject;

namespace motiva::workspace {

class NativeDesktopPort;
class PositionRestorer;

class ShellWorker final : public QThread {
public:
    // `recordRoot`: folder of the written-position record.
    explicit ShellWorker(QString recordRoot);
    ~ShellWorker() override;

    ShellWorker(const ShellWorker&) = delete;
    ShellWorker& operator=(const ShellWorker&) = delete;

    // Starts the thread and waits until COM is initialised and the port exists.
    // Returns false when CoInitializeEx fails; the thread then exits.
    bool startAndWait();

    // Leaves the event loop, releases the port, uninitialises COM and joins.
    void stopAndJoin();

    // Blocking, read-only. Returns NotReady if the worker was never started.
    ShellCallResult snapshot(std::vector<ShellItemSnapshot>& out);

    // Blocking. Writes and remembers positions. Empty result if the worker is not running.
    std::vector<WriteResult> applyPositions(const std::vector<ReconcileWrite>& batch);

    // Call on TaskbarCreated. Returns at once.
    void notifyExplorerRestarted();

    bool comInitialised() const { return m_comOk.load(); }

protected:
    void run() override;

private:
    const QString m_recordRoot;
    QElapsedTimer m_clock;
    QSemaphore m_ready{0};
    std::atomic<bool> m_comOk{false};
    std::atomic<bool> m_running{false};
    QObject* m_context = nullptr;      // lives on this thread; target of marshalled calls
    NativeDesktopPort* m_port = nullptr;
    PositionRestorer* m_restorer = nullptr;
};

}  // namespace motiva::workspace
