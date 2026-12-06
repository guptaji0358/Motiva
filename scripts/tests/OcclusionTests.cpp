// Occlusion handling: pure region/policy logic, and window classification and
// coverage against real windows on the desktop (skipped without one).
#include <QtTest>
#include <windows.h>
#include "OcclusionMonitor.h"
#include "OcclusionRegion.h"

using Occlusion::choosePlaybackMode;
using Occlusion::PlaybackMode;
using Occlusion::visibleParts;

namespace {
// A topmost, non-activating popup, so the test never steals keyboard focus.
struct TestWindow {
    HWND hwnd;
    explicit TestWindow(const QRect& r, DWORD ex = 0) {
        hwnd = CreateWindowExW(ex | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP,
                               r.x(), r.y(), r.width(), r.height(), nullptr, nullptr, nullptr, nullptr);
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    }
    ~TestWindow() { DestroyWindow(hwnd); }
};

QRect workArea() {
    RECT r{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    return QRect(r.left, r.top, r.right - r.left, r.bottom - r.top);
}
} // namespace

class OcclusionTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        // Motiva is per-monitor DPI aware; window rects must be physical here too.
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }
    void uncoveredTargetIsVisible() {
        const QRect t(0, 0, 100, 100);
        QCOMPARE(visibleParts(t, {}), QVector<QRect>{t});
        QCOMPARE(visibleParts(t, {QRect(200, 0, 50, 50)}), QVector<QRect>{t});
    }
    void smallWindowLeavesExactRemainder() {
        const QRect t(0, 0, 100, 100);
        const QVector<QRect> parts = visibleParts(t, {QRect(10, 20, 30, 40)});
        int area = 0;
        for (const QRect& p : parts) {
            QVERIFY(!p.intersects(QRect(10, 20, 30, 40)));
            area += p.width() * p.height();
        }
        QCOMPARE(parts.size(), 4);
        QCOMPARE(area, 100 * 100 - 30 * 40);
    }
    void severalOverlappingWindowsCoverEverything() {
        const QRect t(-1920, 0, 1920, 1080); // monitor left of the primary
        QVERIFY(visibleParts(t, {QRect(-1920, 0, 1000, 1080), QRect(-1000, 0, 1000, 600),
                                 QRect(-1000, 500, 1000, 580)}).isEmpty());
        QVERIFY(!visibleParts(t, {QRect(-1920, 0, 1000, 1080), QRect(-919, 0, 919, 1080)}).isEmpty()); // 1 px gap
    }
    void clipRectsAreSurfaceLocalAndBounded() {
        const QRect surface(1920, 0, 1000, 1000); // second monitor
        QVERIFY(Occlusion::clipRects(surface, {}).isEmpty()); // nothing hidden: draw all
        QCOMPARE(Occlusion::clipRects(surface, {QRect(1920, 0, 500, 1000)}), QVector<QRect>{QRect(500, 0, 500, 1000)});
        QVector<QRect> many;
        for (int i = 0; i < 12; ++i) {
            many.append(QRect(1920 + 10 + i * 80, 10 + i * 80, 20, 20));
        }
        const QVector<QRect> clip = Occlusion::clipRects(surface, many);
        QVERIFY(clip.size() <= Occlusion::kMaxClipRects);
    }
    void draggedWindowAndWindowsBelowDesktopDoNotCover() {
        const QRect work = workArea();
        OcclusionMonitor::coverFilter = [](HWND h) {
            DWORD pid = 0;
            GetWindowThreadProcessId(h, &pid);
            return pid == GetCurrentProcessId();
        };
        const auto restore = qScopeGuard([] { OcclusionMonitor::coverFilter = nullptr; });
        TestWindow cover(work.adjusted(-200, -200, 200, 200));
        if (!IsWindowVisible(cover.hwnd)) {
            QSKIP("no interactive desktop");
        }
        QVERIFY(OcclusionMonitor::compute({work}).covered[0]);
        QVERIFY(!OcclusionMonitor::compute({work}, {cover.hwnd}).covered[0]);
        // A desktop icon host raised above the window (what Win+D does):
        // a local stand-in with the shell's class names.
        for (const wchar_t* name : {L"WorkerW", L"SHELLDLL_DefView"}) {
            WNDCLASSW wc{};
            wc.lpfnWndProc = DefWindowProcW;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpszClassName = name;
            RegisterClassW(&wc);
        }
        HWND host = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"WorkerW", L"", WS_POPUP, 0,
                                    0, 8, 8, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        CreateWindowExW(0, L"SHELLDLL_DefView", L"", WS_CHILD, 0, 0, 1, 1, host, nullptr, GetModuleHandleW(nullptr),
                        nullptr);
        SetWindowPos(host, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        QVERIFY(!OcclusionMonitor::compute({work}).covered[0]);
        DestroyWindow(host);
    }
    void policy() {
        QVERIFY(choosePlaybackMode(false, false, false) == PlaybackMode::Normal);
        QVERIFY(choosePlaybackMode(true, true, false) == PlaybackMode::Normal);
        QVERIFY(choosePlaybackMode(true, false, true) == PlaybackMode::HoldFrames);
        QVERIFY(choosePlaybackMode(true, false, false) == PlaybackMode::Suspended);
    }
    void windowClassification() {
        const QRect r(40, 40, 400, 300);
        QRect got;
        TestWindow plain(r);
        if (!IsWindowVisible(plain.hwnd)) {
            QSKIP("no interactive desktop");
        }
        QVERIFY(OcclusionMonitor::opaqueCover(plain.hwnd, &got));
        QVERIFY(r.contains(got));

        TestWindow clickThrough(r, WS_EX_TRANSPARENT);
        QVERIFY(!OcclusionMonitor::opaqueCover(clickThrough.hwnd, &got));
        TestWindow layered(r, WS_EX_LAYERED);
        SetLayeredWindowAttributes(layered.hwnd, 0, 128, LWA_ALPHA);
        QVERIFY(!OcclusionMonitor::opaqueCover(layered.hwnd, &got));
        SetLayeredWindowAttributes(layered.hwnd, 0, 255, LWA_ALPHA);
        QVERIFY(OcclusionMonitor::opaqueCover(layered.hwnd, &got));
        TestWindow shaped(r);
        SetWindowRgn(shaped.hwnd, CreateEllipticRgn(0, 0, 400, 300), FALSE);
        QVERIFY(!OcclusionMonitor::opaqueCover(shaped.hwnd, &got));
        ShowWindow(plain.hwnd, SW_HIDE);
        QVERIFY(!OcclusionMonitor::opaqueCover(plain.hwnd, &got));
    }
    void monitorFollowsCoverMoveAndClose() {
        const QRect work = workArea();
        // Only this test's windows count, whatever else the user has open.
        OcclusionMonitor::coverFilter = [](HWND h) {
            DWORD pid = 0;
            GetWindowThreadProcessId(h, &pid);
            return pid == GetCurrentProcessId();
        };
        const auto restore = qScopeGuard([] { OcclusionMonitor::coverFilter = nullptr; });
        OcclusionMonitor monitor;
        QSignalSpy changed(&monitor, &OcclusionMonitor::stateChanged);
        monitor.start([work] { return QVector<QRect>{work}; });
        QVERIFY(monitor.isRunning());
        QVERIFY(changed.wait(2000));
        auto covered = [&monitor] { return !monitor.state().covered.empty() && monitor.state().covered[0]; };
        QVERIFY(!covered());
        QElapsedTimer t;
        {
            // Larger than the work area, like a fullscreen application.
            TestWindow cover(work.adjusted(-200, -200, 200, 200));
            if (!IsWindowVisible(cover.hwnd)) {
                QSKIP("no interactive desktop");
            }
            t.start();
            QTRY_VERIFY_WITH_TIMEOUT(covered(), 2000);
            qInfo() << "cover detected after ms:" << t.elapsed();

            t.restart();
            SetWindowPos(cover.hwnd, nullptr, work.x() + work.width() / 2, work.y(), 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            QTRY_VERIFY_WITH_TIMEOUT(!covered(), 2000);
            qInfo() << "reveal by move detected after ms:" << t.elapsed();

            SetWindowPos(cover.hwnd, nullptr, work.x() - 200, work.y() - 200, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            QTRY_VERIFY_WITH_TIMEOUT(covered(), 2000);
            t.restart();
        }
        QTRY_VERIFY_WITH_TIMEOUT(!covered(), 2000);
        qInfo() << "reveal by close detected after ms:" << t.elapsed();
        monitor.stop();
        QVERIFY(!monitor.isRunning());
    }
    void evaluationCost() {
        const QRect work = workArea();
        QBENCHMARK {
            OcclusionMonitor::compute({work});
        }
    }
};

QTEST_MAIN(OcclusionTests)
#include "OcclusionTests.moc"
