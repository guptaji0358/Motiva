#pragma once

#include <QObject>
#include <QRect>
#include <QTimer>
#include <QVector>
#include <functional>
#include <set>
#include <vector>
#include <windows.h>

// Event-driven detection of which wallpaper surfaces are fully covered by
// other windows. SetWinEventHook (out of context, delivered on the GUI
// thread) wakes a coalescing timer; only then are top-level windows
// enumerated. A slow safety timer runs only while something is covered, so a
// missed event cannot leave the wallpaper frozen.
//
// Fails visible: any doubt about a window (transparent, layered with unknown
// alpha, shaped, cloaked) means it does not count as covering, and a failed
// enumeration reports every surface as visible.
class OcclusionMonitor : public QObject {
    Q_OBJECT
public:
    struct State {
        std::vector<bool> covered; // one entry per surface, same order
        bool ownUiVisible = false; // one of this process's windows is on screen
        // Per surface: surface-local rects still visible while partly covered;
        // empty = redraw everything (or nothing, when `covered`).
        std::vector<QVector<QRect>> clip;
        bool operator==(const State& o) const {
            return covered == o.covered && ownUiVisible == o.ownUiVisible && clip == o.clip;
        }
    };
    // Screen rects of the wallpaper surfaces, queried at every evaluation so
    // moved/resized/replaced monitors are never cached.
    using SurfaceProvider = std::function<QVector<QRect>()>;

    explicit OcclusionMonitor(QObject* parent = nullptr);
    ~OcclusionMonitor() override;

    void start(SurfaceProvider provider);
    // Unhooks and forgets state without emitting; the caller restores
    // everything to visible itself.
    void stop();
    bool isRunning() const { return !m_hooks.empty(); }
    const State& state() const { return m_state; }
    // Coalesced re-evaluation (display change etc.). No-op when stopped.
    void schedule();

    // One immediate evaluation, no hooks - used by evaluate() and tests.
    // Windows in `moving` (being dragged or resized) do not count as covering.
    static State compute(const QVector<QRect>& surfaces, const std::set<HWND>& moving = {});
    // Whether `hwnd` can be trusted to hide what is behind its frame rect;
    // writes that rect when true.
    static bool opaqueCover(HWND hwnd, QRect* rect);
    // Test seam: when set, only windows it accepts can cover.
    static std::function<bool(HWND)> coverFilter;

signals:
    void stateChanged();

private:
    void evaluate();
    void evaluateSoon(); // reveal events: next event-loop turn, no coalescing delay
    static void CALLBACK winEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG idChild,
                                      DWORD, DWORD);

    SurfaceProvider m_provider;
    std::vector<HWINEVENTHOOK> m_hooks;
    State m_state;
    // A window being moved uncovers pixels faster than events arrive, so it is
    // ignored from move/size start to end and nothing stale is exposed.
    std::set<HWND> m_moving;
    QTimer m_coalesce;
    QTimer m_safety;
    static OcclusionMonitor* s_instance; // hook callbacks carry no context
};
