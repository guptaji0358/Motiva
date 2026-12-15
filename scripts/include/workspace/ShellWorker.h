#pragma once

// Owns the STA thread that runs NativeDesktopPort (M02-T07). COM is initialised
// here with CoInitializeEx(COINIT_APARTMENTTHREADED) before the port is created,
// which fixes the NotReady result seen in the I1 read-only run. Every shell call
// is marshalled onto this thread with a blocking queued call.
//
// Read-only: only snapshot() is exposed. Position writes need explicit user
// approval (D-018) and are deliberately not wired here.

#include "workspace/ShellPort.h"

#include <QSemaphore>
#include <QThread>

#include <atomic>
#include <vector>

class QObject;

namespace motiva::workspace {

class NativeDesktopPort;

class ShellWorker final : public QThread {
public:
    ShellWorker();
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

    bool comInitialised() const { return m_comOk.load(); }

protected:
    void run() override;

private:
    QSemaphore m_ready{0};
    std::atomic<bool> m_comOk{false};
    std::atomic<bool> m_running{false};
    QObject* m_context = nullptr;      // lives on this thread; target of marshalled calls
    NativeDesktopPort* m_port = nullptr;
};

}  // namespace motiva::workspace
